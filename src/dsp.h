// K7da Effect 1.3 - motor de audio
// Sin latencia, sin asignaciones ni bloqueos en el hilo de audio.
// Cadena: Input > Tune > Gate > EQ > Compressor > Saturation > Air > Doubler > Delay > Reverb > Output
#pragma once
#include <atomic>
#include <emmintrin.h>
#include <stdint.h>
#include "params.h"

typedef double v2 __attribute__((vector_size(16)));  // una muestra estereo
typedef float f4 __attribute__((vector_size(16)));
#define AI inline __attribute__((always_inline))

static AI v2 V(double x) { return (v2){x, x}; }
static AI v2 vmin(v2 a, v2 b) { return (v2)_mm_min_pd((__m128d)a, (__m128d)b); }
static AI v2 vmax(v2 a, v2 b) { return (v2)_mm_max_pd((__m128d)a, (__m128d)b); }
static AI v2 vabs(v2 a) { return (v2)_mm_andnot_pd(_mm_set1_pd(-0.0), (__m128d)a); }
static AI v2 vswap(v2 a) { return (v2)_mm_shuffle_pd((__m128d)a, (__m128d)a, 1); }
static AI double hmax(v2 a) { return a[0] > a[1] ? a[0] : a[1]; }
static AI f4 F(float x) { return (f4){x, x, x, x}; }
static AI f4 ld(const float* p) { return (f4)_mm_loadu_ps(p); }
static AI void st(float* p, f4 v) { _mm_storeu_ps(p, (__m128)v); }
static AI f4 fsq(f4 v) { return (f4)_mm_sqrt_ps((__m128)v); }
static AI f4 fab(f4 v) { return (f4)_mm_andnot_ps(_mm_set1_ps(-0.f), (__m128)v); }
#define SHUF(a, b, i, j, k, l) __builtin_shufflevector(a, b, i, j, k, l)

static const double PI = 3.14159265358979323846;
static AI double db2lin(double d) { return exp(d * 0.11512925464970229); }

// log2 / exp2 rapidos y sin saltos: el compilador los vectoriza
static AI float flog2(float x) {
  int i = __builtin_bit_cast(int, x), e = (i - 0x3f3504f3) >> 23;
  float m = __builtin_bit_cast(float, i - (e << 23)), t = (m - 1) / (m + 1), t2 = t * t;
  return e + t * (2.88539129f + t2 * (0.961800694f + t2 * (0.576584f + t2 * 0.4342f)));
}
static AI float fexp2(float x) {
  x = x < -120.f ? -120.f : x;
  int i = (int)(x + 1024.5f) - 1024;
  float f = (x - i) * 0.693147181f;
  return __builtin_bit_cast(float, (i + 127) << 23) * (1 + f * (1 + f * (0.5f + f * (0.166666667f + f * (0.0416666667f + f * 0.00833333f)))));
}

enum { SB = 32, GD = SB + 8 };  // sub-bloque interno y margen espejo de los buffers circulares

struct Ramp {  // interpolacion lineal dentro del sub-bloque
  double v = 0, s = 0, t = 0;
  AI void to(double x, double im) { t = x; s = (x - v) * im; }
  AI double next() { return v += s; }
  AI void end() { v = t; s = 0; }
  AI bool still() const { return v == t; }
  void snap(double x) { v = t = x; s = 0; }
};
static AI double toward(double v, double t, double st) { return t > v ? fmin(t, v + st) : fmax(t, v - st); }
static AI double onePole(double f, double fs) { return 1 - exp(-2 * PI * fmin(f, fs * 0.45) / fs); }
static AI double timeK(double sec, double fs) { return 1 - exp(-1 / (sec * fs)); }

// Buffer circular con margen: cualquier bloque de hasta SB+4 muestras se lee contiguo
static AI void ringPut(float* b, int mask, unsigned w, const float* s, int m) {
  int size = mask + 1, p = (int)(w & (unsigned)mask), a = size - p, k = m < a ? m : a;
  memcpy(b + p, s, k * sizeof(float));
  if (p < GD) memcpy(b + size + p, s, (k < GD - p ? k : GD - p) * sizeof(float));
  if (k < m) { memcpy(b, s + k, (m - k) * sizeof(float)); memcpy(b + size, s + k, (m - k) * sizeof(float)); }
}
alignas(16) static const float kZeros[GD + 8] = {};

static AI float fsinTurn(float t) {  // seno de una fase en vueltas [0,1); error < 0.1 %
  t = t * 4 - 2; float y = t * (2 - (t < 0 ? -t : t)); return -(0.775f * y + 0.225f * y * (y < 0 ? -y : y));
}
#include "tune.h"

// ---------------------------------------------------------------- Gate
// Dos umbrales (abre arriba, cierra 5 dB abajo), espera, detector filtrado y cierre en curva natural.
struct Gate {
  v2 s1 = {0, 0}, s2 = {0, 0}, s3 = {0, 0}, s4 = {0, 0};
  double a1 = 0, a2 = 0, a3 = 0, b1 = 0, b2 = 0, b3 = 0;
  static constexpr double K1 = 1.84775907, K2 = 0.76536686;  // Butterworth de 24 dB/oct
  float env = 0, gain = 0, ka = 1, kr = 0, tO = 1, tC = 1, gA = 1, gR = 0, fl = 0, up = 0;
  int hn = 0, cnt = 0;
  bool open = false, filt = true;
  float lv[SB];
  void reset() { s1 = s2 = s3 = s4 = V(0); env = gain = 0; cnt = 0; open = false; }
  void prime() { gain = 1; open = true; cnt = hn; }  // encenderlo a mitad de una frase no la corta
  void update(const double* p, double fs) {
    filt = p[P_GA_LOW] > 20.01;
    double g = tan(PI * fmin(p[P_GA_LOW], fs * 0.4) / fs);
    a1 = 1 / (1 + g * (g + K1)); a2 = g * a1; a3 = g * a2; b1 = 1 / (1 + g * (g + K2)); b2 = g * b1; b3 = g * b2;
    ka = (float)timeK(0.00015, fs); kr = (float)exp(-1 / (0.015 * fs)); up = (float)timeK(0.01, fs);
    tO = (float)db2lin(p[P_GA_THR]); tC = tO * 0.5623413f;
    gA = (float)(1 - exp(-2.3 / (p[P_GA_ATT] * 0.001 * fs)));
    gR = (float)exp(-6.907755 / (p[P_GA_REL] * 0.001 * fs));
    hn = (int)(p[P_GA_HOLD] * 0.001 * fs);
    fl = p[P_GA_RANGE] <= -79.9 ? 0 : (float)db2lin(p[P_GA_RANGE]);
  }
  void detect(const v2* x, int m) {
    float e = env;
    v2 z1 = s1, z2 = s2, z3 = s3, z4 = s4, c1 = V(a1), c2 = V(a2), c3 = V(a3), d1 = V(b1), d2 = V(b2), d3 = V(b3);
    for (int i = 0; i < m; i++) {
      v2 in = x[i];
      if (filt) {  // pasa-altos de 24 dB/oct: el zumbido, las "p" y los golpes de micro no lo abren
        v2 v3 = in - z2, u1 = c1 * z1 + c2 * v3, u2 = z2 + c2 * z1 + c3 * v3;
        z1 = u1 + u1 - z1; z2 = u2 + u2 - z2;
        in = in - V(K1) * u1 - u2;
        v3 = in - z4; u1 = d1 * z3 + d2 * v3; u2 = z4 + d2 * z3 + d3 * v3;
        z3 = u1 + u1 - z3; z4 = u2 + u2 - z4;
        in = in - V(K2) * u1 - u2;
      }
      float a = (float)hmax(vabs(in));
      if (a > e) e += (a - e) * ka; else { e *= kr; if (a > e) e = a; }
      lv[i] = e;
    }
    env = e; s1 = z1; s2 = z2; s3 = z3; s4 = z4;
  }
  // on0..on1: cuanto actua (fundido al encender o apagar)
  void run(v2* x, int m, double im, double on0, double on1) {
    float g = gain, o = (float)on0, os = (float)((on1 - on0) * im);
    for (int i = 0; i < m; i++) {
      float l = lv[i];
      if (l >= tO) { open = true; cnt = hn; }
      else if (open) { if (l >= tC) cnt = hn; else if (cnt > 0) cnt--; else open = false; }
      if (open) g += (1 - g) * gA;
      else { g *= gR; if (g < fl) g += (fl - g) * up; else if (g < 1e-5f) g = 0; }
      o += os;
      x[i] *= V(1 + o * (g - 1));
    }
    gain = g;
  }
};

// ------------------------------------------------------------------ EQ
// Biquads "matched": siguen la curva analogica hasta Nyquist (sin el estrechamiento
// tipico de la transformada bilineal en los agudos), sin oversampling ni latencia.
struct Coef { double b0, b1, b2, a1, a2; };

static inline double magSq(double n0, double n1, double n2, double d0, double d1, double d2, double w) {
  double w2 = w * w, nr = n0 - n2 * w2, ni = n1 * w, dr = d0 - d2 * w2, di = d1 * w;
  return (nr * nr + ni * ni) / (dr * dr + di * di);
}
enum BandType { BELL, LOSHELF, HISHELF };
// |H|^2 analogico a frecuencia relativa w = f/f0
static inline double bandMagSq(BandType t, double dB, double Q, double w) {
  double A = pow(10, dB / 40), r = sqrt(A) / Q;
  if (t == BELL) return magSq(1, A / Q, 1, 1, 1 / (A * Q), 1, w);
  if (t == LOSHELF) return A * A * magSq(A, r, 1, 1, r, A, w);
  return A * A * magSq(1, r, A, A, r, 1, w);
}
static inline void matchPoles(double w0, double Q, Coef& c) {
  double q = 0.5 / Q, e = exp(-q * w0);
  c.a1 = q <= 1 ? -2 * e * cos(sqrt(1 - q * q) * w0) : -2 * e * cosh(sqrt(q * q - 1) * w0);
  c.a2 = e * e;
}
// numerador que iguala |H|^2 en DC (g0), en w (gm) y en Nyquist (g1)
static inline void matchZeros(Coef& c, double g0, double gm, double g1, double w) {
  double sn = sin(w / 2), p1 = sn * sn, p0 = 1 - p1, p2 = 4 * p0 * p1;
  double x = 1 + c.a1 + c.a2, y = 1 - c.a1 + c.a2, A0 = x * x, A1 = y * y, A2 = -4 * c.a2;
  double B0 = A0 * g0, B1 = A1 * g1, B2 = ((A0 * p0 + A1 * p1 + A2 * p2) * gm - B0 * p0 - B1 * p1) / p2;
  double r0 = sqrt(B0), r1 = sqrt(B1), W = 0.5 * (r0 + r1), d = W * W + B2;
  c.b0 = 0.5 * (W + sqrt(d > 0 ? d : 0));
  c.b1 = 0.5 * (r0 - r1);
  c.b2 = -B2 / (4 * c.b0);
}
static inline Coef designBand(BandType t, double f0, double dB, double Q, double fs) {
  Coef c; f0 = fmin(f0, 0.47 * fs);
  if (dB < 0) {  // un corte es el inverso exacto del realce equivalente
    Coef u = designBand(t, f0, -dB, Q, fs);
    double k = 1 / u.b0;
    return Coef{k, u.a1 * k, u.a2 * k, u.b1 * k, u.b2 * k};
  }
  if (t == HISHELF) {  // H_agudos(+g) = G / H_graves(+g): polos lejos de Nyquist
    Coef u = designBand(LOSHELF, f0, dB, Q, fs);
    double G = db2lin(dB), k = 1 / u.b0;
    return Coef{G * k, u.a1 * G * k, u.a2 * G * k, u.b1 * k, u.b2 * k};
  }
  double A = pow(10, dB / 40), wp = 2 * PI * f0 / fs;
  matchPoles(t == BELL ? wp : wp / sqrt(A), t == BELL ? Q * A : Q, c);
  double fm = f0 < 0.42 * fs ? f0 : 0.42 * fs;
  matchZeros(c, bandMagSq(t, dB, Q, 0), bandMagSq(t, dB, Q, fm / f0), bandMagSq(t, dB, Q, 0.5 * fs / f0), 2 * PI * fm / fs);
  return c;
}
static inline Coef designCut(bool high, double f0, double Q, double fs) {
  Coef c;
  double w0 = 2 * PI * fmin(f0, 0.49 * fs) / fs;
  matchPoles(w0, Q, c);
  if (high) {
    double sn = sin(w0 / 2), p1 = sn * sn, p0 = 1 - p1, p2 = 4 * p0 * p1, x = 1 + c.a1 + c.a2, y = 1 - c.a1 + c.a2;
    c.b0 = Q * sqrt(x * x * p0 + y * y * p1 - 4 * c.a2 * p2) / (4 * p1); c.b1 = -2 * c.b0; c.b2 = c.b0;
  } else {
    double r = PI / w0, r2 = r * r;
    matchZeros(c, 1, Q * Q, 1 / ((1 - r2) * (1 - r2) + r2 / (Q * Q)), w0);
  }
  return c;
}
// Butterworth de 12, 24 y 48 dB/oct: 1, 2 y 4 secciones
static const double kBwQ[3][4] = {{0.70710678}, {0.54119610, 1.30656296}, {0.50979558, 0.60134489, 0.89997622, 2.56291545}};
static inline double cutMagSq(bool high, int slope, double w) {
  double r = high ? 1 / w : w; r *= r; r *= r;  // w^4
  for (int i = 0; i < slope; i++) r *= r;
  return 1 / (1 + r);
}

// La misma respuesta, realizada como filtro de estado TPT: se puede mover a cualquier
// velocidad (automatizaciones, barridos) sin saltos, y es mas precisa en graves.
struct Sv { double g, k, m0, m1, m2; };
static inline Sv toSv(const Coef& c) {
  double n = 1 / (1 - c.a1 + c.a2), g = sqrt((1 + c.a1 + c.a2) * n), k = 2 * (1 - c.a2) * n / g;
  double m0 = (c.b0 - c.b1 + c.b2) * n, dc = (c.b0 + c.b1 + c.b2) / (1 + c.a1 + c.a2);
  return {g, k, m0, 2 * n * (c.b0 - c.b2) / g - k * m0, dc - m0};
}
struct Filt {
  Sv c = {0.1, 1, 1, 0, 0}, t = c;
  double a1 = 1, a2 = 0, a3 = 0;
  v2 z1 = {0, 0}, z2 = {0, 0};
  bool ramp = false;
  void coefs() { a1 = 1 / (1 + c.g * (c.g + c.k)); a2 = c.g * a1; a3 = c.g * a2; }
  void set(const Sv& n, bool snap) { t = n; if (snap) { c = n; ramp = false; coefs(); } else ramp = true; }
  void flatFrom(const Sv& n) { c = {n.g, n.k, 1, 0, 0}; coefs(); }   // arranca sin efecto y crece desde ahi
  void toFlat() { t = {c.g, c.k, 1, 0, 0}; ramp = true; }
  void reset() { z1 = z2 = V(0); }
  void run(v2* x, int m) {  // con coeficientes en movimiento
    double q = 1.0 / m; Sv d = {(t.g - c.g) * q, (t.k - c.k) * q, (t.m0 - c.m0) * q, (t.m1 - c.m1) * q, (t.m2 - c.m2) * q};
    v2 s1 = z1, s2 = z2;
    for (int i = 0; i < m; i++) {
      c.g += d.g; c.k += d.k; c.m0 += d.m0; c.m1 += d.m1; c.m2 += d.m2;
      double b1 = 1 / (1 + c.g * (c.g + c.k)), b2 = c.g * b1, b3 = c.g * b2;
      v2 in = x[i], v3 = in - s2, u1 = V(b1) * s1 + V(b2) * v3, u2 = s2 + V(b2) * s1 + V(b3) * v3;
      s1 = u1 + u1 - s1; s2 = u2 + u2 - s2;
      x[i] = V(c.m0) * in + V(c.m1) * u1 + V(c.m2) * u2;
    }
    c = t; ramp = false; coefs(); z1 = s1; z2 = s2;
  }
};
// varias secciones en el mismo bucle: sus recursiones se solapan y rinden mucho mas
template <int N> static void cascade(Filt* const* q, v2* x, int m) {
  v2 a1[N], a2[N], a3[N], m0[N], m1[N], m2[N], s1[N], s2[N];
  for (int j = 0; j < N; j++) { const Filt& f = *q[j]; a1[j] = V(f.a1); a2[j] = V(f.a2); a3[j] = V(f.a3); m0[j] = V(f.c.m0); m1[j] = V(f.c.m1); m2[j] = V(f.c.m2); s1[j] = f.z1; s2[j] = f.z2; }
  for (int i = 0; i < m; i++) {
    v2 v = x[i];
#pragma GCC unroll 4
    for (int j = 0; j < N; j++) {
      v2 v3 = v - s2[j], u1 = a1[j] * s1[j] + a2[j] * v3, u2 = s2[j] + a2[j] * s1[j] + a3[j] * v3;
      s1[j] = u1 + u1 - s1[j]; s2[j] = u2 + u2 - s2[j];
      v = m0[j] * v + m1[j] * u1 + m2[j] * u2;
    }
    x[i] = v;
  }
  for (int j = 0; j < N; j++) { q[j]->z1 = s1[j]; q[j]->z2 = s2[j]; }
}
// El orden de las secciones nunca cambia: si cambiara al mover una banda, los estados de las
// demas dejarian de corresponder a su entrada y se oiria un chasquido.
static void runAll(Filt** q, int n, v2* x, int m) {
  for (int i = 0; i < n;) {
    if (q[i]->ramp) { q[i++]->run(x, m); continue; }
    int k = 1; while (k < 4 && i + k < n && !q[i + k]->ramp) k++;
    if (k == 4) cascade<4>(q + i, x, m); else if (k == 3) cascade<3>(q + i, x, m); else if (k == 2) cascade<2>(q + i, x, m); else cascade<1>(q + i, x, m);
    i += k;
  }
}

struct Cut {  // corte con pendiente variable; encender, apagar o cambiar pendiente va por cruce
  Filt b[2][4];
  int n[2] = {0, 0}, cur = 0, want = 0; double xf = 1, f0 = 1000; bool hi = true;
  static int slopeOf(int n) { return n == 1 ? 0 : n == 2 ? 1 : 2; }
  void design(int k, double fs, bool snap) { for (int i = 0; i < n[k]; i++) b[k][i].set(toSv(designCut(hi, f0, kBwQ[slopeOf(n[k])][i], fs)), snap); }
  void start(double fs) {
    if (xf < 1 || want == n[cur]) return;
    int k = 1 - cur; n[k] = want;
    for (auto& q : b[k]) q.reset();
    design(k, fs, true); cur = k; xf = 0;
  }
  void update(double f, int secs, double fs, bool snap) {
    f0 = f; want = secs;
    if (snap) { cur = 0; n[0] = secs; xf = 1; for (auto& q : b[0]) q.reset(); design(0, fs, true); return; }
    design(cur, fs, false);
    if (xf < 1) design(1 - cur, fs, false);
    start(fs);
  }
  void fade(v2* x, int m, double fs) {
    v2 t[SB]; memcpy(t, x, m * sizeof(v2));
    Filt* q[4];
    for (int i = 0; i < n[1 - cur]; i++) q[i] = &b[1 - cur][i];
    runAll(q, n[1 - cur], t, m);
    for (int i = 0; i < n[cur]; i++) q[i] = &b[cur][i];
    runAll(q, n[cur], x, m);
    double s = 1 / (0.025 * fs);
    for (int i = 0; i < m; i++) { xf = fmin(1, xf + s); x[i] = t[i] + (x[i] - t[i]) * V(xf); }
    if (xf >= 1) start(fs);
  }
};

struct Eq {
  Filt band[4]; Cut hp, lp;
  bool flat[4] = {true, true, true, true};
  double fs = 44100;
  void reset() { for (auto& b : band) b.reset(); for (auto& k : hp.b) for (auto& b : k) b.reset(); for (auto& k : lp.b) for (auto& b : k) b.reset(); }
  void update(const double* p, double rate, bool snap) {
    fs = rate; hp.hi = true; lp.hi = false;
    static const BandType ty[4] = {LOSHELF, BELL, BELL, HISHELF};
    const double f[4] = {p[P_LS_F], p[P_LM_F], p[P_HM_F], p[P_HS_F]}, g[4] = {p[P_LS_G], p[P_LM_G], p[P_HM_G], p[P_HS_G]};
    const double q[4] = {0.7071, p[P_LM_Q], p[P_HM_Q], 0.7071};
    for (int i = 0; i < 4; i++) {
      bool z = fabs(g[i]) < 0.01;
      if (snap) { band[i].reset(); band[i].ramp = false; }
      if (z) { if (!flat[i] && !snap) band[i].toFlat(); flat[i] = true; continue; }
      Sv n = toSv(designBand(ty[i], f[i], g[i], q[i], fs));
      if (flat[i] && !band[i].ramp) { band[i].reset(); band[i].flatFrom(n); }
      flat[i] = false; band[i].set(n, snap);
    }
    hp.update(p[P_HP_F], p[P_HP_F] > 20.01 ? 1 << (int)p[P_HP_S] : 0, fs, snap);
    lp.update(p[P_LP_F], p[P_LP_F] < 19999 ? 1 << (int)p[P_LP_S] : 0, fs, snap);
  }
  void run(v2* x, int m) {
    Filt* q[12]; int n = 0;
    if (hp.xf < 1) hp.fade(x, m, fs); else for (int i = 0; i < hp.n[hp.cur]; i++) q[n++] = &hp.b[hp.cur][i];
    for (int i = 0; i < 4; i++) if (!flat[i] || band[i].ramp) q[n++] = &band[i];
    const bool cross = lp.xf < 1;
    if (!cross) for (int i = 0; i < lp.n[lp.cur]; i++) q[n++] = &lp.b[lp.cur][i];
    runAll(q, n, x, m);
    if (cross) lp.fade(x, m, fs);
  }
};

// ---------------------------------------------------------- Compressor
// Clean: VCA transparente. Opto: detector RMS y soltado en dos fases, como los opticos de voz.
// FET: ataque muy rapido, rodilla dura y un poco de tercer armonico.
struct Comp {
  enum { CLEAN, OPTO, FET };
  v2 hp = {0, 0}, l1 = {0, 0}, l2 = {0, 0}, kh = {0, 0}, kc = {0, 0};
  float e1 = 0, e2 = 0, sl = 0, ms = 0, gr = 0, aA = 0, aR = 0, aM = 0, sA = 0, sR = 0, knee = 1;
  int mode = 0;
  double tMk = 0, tMix = 1, tThr = 0, tSl = 0, tCol = 0;
  Ramp mk, mix, thr, slope, col;
  void reset() { e1 = e2 = sl = ms = gr = 0; hp = l1 = l2 = V(0); }
  float curve(float lvl) const { float o = lvl - (float)tThr + knee * 0.5f; if (o < 0) o = 0; float t = o < knee ? o : knee; return (float)tSl * (t * t / (2 * knee) + (o > knee ? o - knee : 0)); }
  void update(const double* p, double fs, bool snap) {
    mode = (int)p[P_CO_MODE];
    double at = p[P_CO_ATT] * 0.001, re = p[P_CO_REL] * 0.001, k = p[P_CO_KNEE];
    if (mode == OPTO) { at = fmax(at * 1.5, 0.002); re *= 0.6; k += 8; }
    if (mode == FET) { at *= 0.3; re *= 0.7; k *= 0.4; }
    knee = (float)fmax(k, 0.05);
    aA = (float)timeK(at, fs); aR = (float)exp(-1 / (re * fs)); aM = (float)timeK(0.004, fs);
    sA = (float)timeK(0.25, fs); sR = (float)exp(-1 / (fmax(re * 9, 0.5) * fs));
    kh = V(onePole(70, fs)); kc = V(onePole(5500, fs));
    tThr = p[P_CO_THR]; tSl = 1 - 1 / p[P_CO_RATIO]; tMix = p[P_CO_MIX] * 0.01; tCol = mode == FET ? 1 : 0;
    // Auto gain: devuelve lo que la curva le quita a una señal en nivel de trabajo (-10 dB)
    tMk = p[P_CO_GAIN] + (p[P_CO_AUTO] > 0.5 ? fmin(12, mode == OPTO ? 0.58 * curve(-7) : 0.72 * curve(-10)) : 0);
    if (snap) { mk.snap(tMk); mix.snap(tMix); thr.snap(tThr); slope.snap(tSl); col.snap(tCol); }
  }
  void prime(double pk) { e1 = e2 = curve(pk > 1e-6 ? 6.0206f * flog2((float)pk) : -120.f); }  // sin golpe al encenderlo
  void run(v2* x, int m, double im) {
    mk.to(tMk, im); mix.to(tMix, im); thr.to(tThr, im); slope.to(tSl, im); col.to(tCol, im);
    alignas(16) float d[SB], g[SB];
    v2 z = hp;
    for (int i = 0; i < m; i++) { z += (x[i] - z) * kh; d[i] = (float)hmax(vabs(x[i] - z)); }  // ignora sub-graves: menos bombeo
    hp = z;
    if (mode == OPTO) { float q = ms; for (int i = 0; i < m; i++) { q += (d[i] * d[i] - q) * aM; d[i] = q * 4; } ms = q; }  // RMS + 6 dB: con voz real queda a la par de los otros modos
    {
      float sc = mode == OPTO ? 3.0103f : 6.0206f, t0 = (float)thr.v - knee * 0.5f, ts = (float)thr.s, s0 = (float)slope.v, ss = (float)slope.s, K = knee, ik = 1 / (2 * knee);
      for (int i = 0; i < SB; i++) d[i] = i < m ? d[i] : 0;
      for (int i = 0; i < SB; i++) {
        float n = (float)(i + 1), o = sc * flog2(d[i] + 1e-12f) - (t0 + ts * n);
        o = o > 0 ? o : 0;
        float t = o < K ? o : K;
        d[i] = (s0 + ss * n) * (t * t * ik + (o - t));
      }
    }
    float a = e1, b = e2, c = sl;
    if (mode == OPTO) for (int i = 0; i < m; i++) {
      float w = d[i], r = w + (a - w) * aR; a = w > r ? w : r;
      float q = a * 0.7f; c = q > c ? c + (q - c) * sA : c * sR;      // memoria: cuanto mas comprime, mas lento suelta
      b += ((a > c ? a : c) - b) * aA; g[i] = b;
    } else for (int i = 0; i < m; i++) { float w = d[i], r = w + (a - w) * aR; a = w > r ? w : r; b += (a - b) * aA; g[i] = b; }
    if (mode != OPTO) c = 0;
    e1 = a; e2 = b; sl = c; gr = b;
    const bool fet = col.v > 0 || col.t > 0;
    if (fet) for (int i = 0; i < SB; i++) { float q = (i < m ? g[i] : 0) * 0.06f + 0.075f; d[i] = q < 0.5f ? q : 0.5f; }  // mas color cuanto mas comprime
    {
      float m0 = (float)mk.v, ds = (float)mk.s, x0 = (float)mix.v, xs = (float)mix.s;
      for (int i = m; i < SB; i++) g[i] = 0;
      for (int i = 0; i < SB; i++) { float n = (float)(i + 1); g[i] = 1 + (x0 + xs * n) * (fexp2((m0 + ds * n - g[i]) * 0.166096405f) - 1); }
    }
    if (fet) {
      for (int i = 0; i < m; i++) {  // tercer armonico solo por debajo de 5.5 kHz (sin aliasing); la curva es suave y nunca se dobla
        v2 y = x[i] * V(g[i]);
        l1 += (y - l1) * kc; l2 += (l1 - l2) * kc;
        v2 h2 = l2 * l2;
        x[i] = y - l2 * h2 / (V(1) + h2) * V(d[i] * col.next() * (mix.v + mix.s * (i + 1)));
      }
    } else for (int i = 0; i < m; i++) x[i] *= V(g[i]);
    mk.end(); mix.end(); thr.end(); slope.end(); col.end();
  }
};

// ---------------------------------------------------------- Saturation
// 4x de oversampling + antialiasing por antiderivada (ADAA) con formulas exactas.
template <int NS> struct HalfBand {  // IIR polifasico; cada etapa procesa las dos ramas y los dos canales a la vez
  f4 c[NS], zu[NS + 1], zd[NS + 1];
  void design(double tr) {
    const int N = NS * 2, ord = N * 2 + 1;
    double k = tan((1 - tr * 2) * PI / 4); k *= k;
    double kk = pow(1 - k * k, 0.25), e = 0.5 * (1 - kk) / (1 + kk), e4 = e * e * e * e, q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4))), cf[N];
    for (int n = 0; n < N; n++) {
      double num = 0, den = 0.5; int j = 1;
      for (int i = 0; i < 12; i++, j = -j) num += pow(q, i * (i + 1)) * sin((i * 2 + 1) * (n + 1) * PI / ord) * j;
      j = -1;
      for (int i = 1; i < 12; i++, j = -j) den += pow(q, i * i) * cos(i * 2 * (n + 1) * PI / ord) * j;
      double w = num * pow(q, 0.25) / den, w2 = w * w, x = sqrt((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
      cf[n] = (1 - x) / (1 + x);
    }
    for (int i = 0; i < NS; i++) c[i] = (f4){(float)cf[2 * i], (float)cf[2 * i], (float)cf[2 * i + 1], (float)cf[2 * i + 1]};
    reset();
  }
  void reset() { for (int i = 0; i <= NS; i++) zu[i] = zd[i] = F(0); }
  AI f4 pass(f4 v, f4* z) {
#pragma GCC unroll 4
    for (int i = 0; i < NS; i++) { f4 t = (v - z[i + 1]) * c[i] + z[i]; z[i] = v; v = t; }
    z[NS] = v; return v;
  }
  AI f4 up(f4 lr) { return pass(SHUF(lr, lr, 0, 1, 0, 1), zu); }                          // {L,R,..} -> dos instantes
  AI f4 down(f4 t) { f4 v = pass(SHUF(t, t, 2, 3, 0, 1), zd); return (v + SHUF(v, v, 2, 3, 0, 1)) * F(0.5f); }
};

struct Sat {
  enum { TAPE, TUBE, EDGE };
  HalfBand<4> h1; HalfBand<2> h2; bool x4 = true;
  f4 pu, pv, pF, pb, pB;                // instantes anteriores para el ADAA
  v2 pe, de, cy, dx, dy, tl;
  double fs = 44100, ka = 0, cc = 0; v2 kt, kd;
  double tG = 1, tO = 1, tMix = 1, tLo = 1, tHi = 1, tBump = 0, em = 0; int type = 0;
  Ramp g, o, mix, lo, hi; double wt[3] = {1, 0, 0};
  Filt bump; bool bumpOn = false;
  static constexpr float kBias = 0.42f;
  void prepare(double r) { fs = r; x4 = fs < 60000; h1.design(0.045); h2.design(0.26); ka = onePole(3200, fs); kt = V(onePole(900, fs)); kd = V(1 - 2 * PI * 6 / fs);
    // compensa la leve caida de agudos del ADAA a 20 kHz
    double F0 = fs * (x4 ? 4 : 2), dr = 1 / cos(PI * fmin(20000, fs * 0.45) / F0), w = 2 * PI * fmin(20000, fs * 0.45) / fs;
    cc = 0; for (int i = 0; i < 40; i++) { double h = (1 + cc) / sqrt(1 + 2 * cc * cos(w) + cc * cc); cc += (dr - h) * 0.4; } reset(); }
  void reset() { h1.reset(); h2.reset(); pu = pv = pb = F(0); pF = pB = F(1); pe = de = cy = dx = dy = tl = V(0); bump.reset(); }
  static double shape(int t, double x) {  // curva estatica, para igualar volumen
    double s = x / sqrt(1 + x * x);
    if (t == TAPE) return s;
    if (t == TUBE) { double b = x + kBias; return (b / sqrt(1 + b * b) - kBias / sqrt(1 + kBias * kBias)) * pow(1 + kBias * kBias, 1.5); }
    return 0.65 * (x > 1 ? 1 : x < -1 ? -1 : x) + 0.35 * s;
  }
  void update(const double* p, bool snap) {
    double d = p[P_SA_DRIVE] * 0.01; type = (int)p[P_SA_TYPE]; tMix = p[P_SA_MIX] * 0.01;
    tG = db2lin(d * 32 - 2);
    double sq = 0, mean = 0;
    for (int i = 0; i < 24; i++) { double y = shape(type, 0.3 * tG * sin((i + 0.5) * PI / 12)); sq += y * y; mean += y; }
    mean /= 24; tO = 0.3 * 0.70710678 / sqrt(sq / 24 - mean * mean) * (1 - 0.12 * d);
    double tn = p[P_SA_TONE] * 0.06 * tMix; tLo = db2lin(-tn); tHi = db2lin(tn);
    tBump = type == TAPE ? 2.2 * d * tMix : 0;  // refuerzo de graves de la cinta
    if (snap) { g.snap(tG); o.snap(tO); mix.snap(tMix); lo.snap(tLo); hi.snap(tHi); for (int i = 0; i < 3; i++) wt[i] = i == type; em = emph(); }
    bool on = tBump > 0.05;
    if (on) { Sv n = toSv(designBand(BELL, 72, tBump, 0.8, fs)); if (!bumpOn && !bump.ramp) { bump.reset(); bump.flatFrom(n); } bump.set(n, snap); } else if (bumpOn && !snap) bump.toFlat();
    bumpOn = on;
  }
  double emph() const { return 0.8 * wt[0] + 0.25 * wt[1]; }
  static AI f4 aabs(f4 a, f4 b) {  // ADAA exacto de |x|
    f4 p = fab(a), q = fab(b), s = p + q, y = (a * a + b * b) / (s + s + F(1e-20f)), h = s * F(0.5f);
    __m128 same = _mm_cmpge_ps((__m128)(a * b), _mm_setzero_ps());
    return (f4)_mm_or_ps(_mm_and_ps(same, (__m128)h), _mm_andnot_ps(same, (__m128)y));
  }
  template <int T> void core(v2* x, int m, const double* w1) {
    HalfBand<4> A = h1; HalfBand<2> B = h2;
    f4 lu = pu, lv = pv, lF = pF, lb = pb, lB = pB, one = F(1);
    f4 vg = F((float)g.v), sg = F((float)g.s), vo = F((float)o.v), so = F((float)o.s), vm = F((float)mix.v), sm = F((float)mix.s);
    const float Sb = kBias / sqrtf(1 + kBias * kBias), Kb = powf(1 + kBias * kBias, 1.5f);
    f4 w[3], ws[3]; for (int i = 0; i < 3; i++) { w[i] = F((float)wt[i]); ws[i] = F((float)((w1[i] - wt[i]) / m)); }
    for (int i = 0; i < m; i++) {
      vg += sg; vo += so; vm += sm;
      if (T == 3) for (int k = 0; k < 3; k++) w[k] += ws[k];
      f4 in = (f4)_mm_cvtpd_ps((__m128d)x[i]), t = A.up(in), u[2];
      int n = 1;
      if (x4) { u[0] = B.up(t); u[1] = B.up(SHUF(t, t, 2, 3, 2, 3)); n = 2; } else u[0] = t;
      for (int j = 0; j < n; j++) {
        f4 a = u[j], ap = SHUF(lu, a, 2, 3, 4, 5), v = a * vg, vp = SHUF(lv, v, 2, 3, 4, 5), y = F(0), S = F(0);
        lu = a; lv = v;
        if (T != 1) { f4 Fv = fsq(one + v * v), Fp = SHUF(lF, Fv, 2, 3, 4, 5); lF = Fv; S = (v + vp) / (Fv + Fp); }
        if (T == 0) y = S;
        if (T == 3) y = S * w[0];
        if (T == 1 || T == 3) {
          f4 b = v + F(kBias), bp = SHUF(lb, b, 2, 3, 4, 5), Fv = fsq(one + b * b), Fp = SHUF(lB, Fv, 2, 3, 4, 5); lb = b; lB = Fv;
          f4 q = ((b + bp) / (Fv + Fp) - F(Sb)) * F(Kb); y = T == 1 ? q : y + q * w[1];
        }
        if (T == 2 || T == 3) { f4 q = (aabs(v + one, vp + one) - aabs(v - one, vp - one)) * F(0.325f) + S * F(0.35f); y = T == 2 ? q : y + q * w[2]; }
        f4 dry = (a + ap) * F(0.5f);
        u[j] = dry + (y * vo - dry) * vm;
      }
      f4 r = x4 ? A.down(SHUF(B.down(u[0]), B.down(u[1]), 0, 1, 4, 5)) : A.down(u[0]);
      x[i] = (v2)_mm_cvtps_pd((__m128)r);
    }
    h1 = A; h2 = B; pu = lu; pv = lv; pF = lF; pb = lb; pB = lB;
  }
  void run(v2* x, int m, double im) {
    g.to(tG, im); o.to(tO, im); mix.to(tMix, im); lo.to(tLo, im); hi.to(tHi, im);
    double w1[3], sp = m / (0.02 * fs); bool one = true;
    for (int i = 0; i < 3; i++) { w1[i] = toward(wt[i], i == type, sp); if (wt[i] != w1[i] || (wt[i] != 0 && wt[i] != 1)) one = false; }
    // pre-enfasis: los agudos saturan antes y salen mas suaves (inversa exacta despues)
    v2 k = V(ka), E = V(em), E1 = V(1 + em), dk = V(1 / (1 + em - em * ka)), q = V(em * (1 - ka));
    for (int i = 0; i < m; i++) { pe += (x[i] - pe) * k; x[i] = x[i] * E1 - pe * E; }
    if (!one) core<3>(x, m, w1); else if (type == TAPE) core<0>(x, m, w1); else if (type == TUBE) core<1>(x, m, w1); else core<2>(x, m, w1);
    v2 c = V(cc), c1 = V(1 + cc);
    for (int i = 0; i < m; i++) {
      cy = x[i] * c1 - cy * c;
      v2 z = (cy + q * de) * dk; de += (z - de) * k;
      v2 b = z - dx + kd * dy; dx = z; dy = b;
      tl += (b - tl) * kt;
      x[i] = tl * V(lo.next()) + (b - tl) * V(hi.next());
    }
    if (bumpOn || bump.ramp) { Filt* a = &bump; runAll(&a, 1, x, m); }
    for (int i = 0; i < 3; i++) wt[i] = w1[i];
    em = emph();
    g.end(); o.end(); mix.end(); lo.end(); hi.end();
  }
};

// ----------------------------------------------------------------- Air
// Brillo dinamico que se retira ante las "eses", mas un de-esser que las deja a una distancia fija del cuerpo de la voz:
// se adapta solo a cada voz y microfono (una "ese" suave no se toca, una muy filosa baja lo necesario).
struct Air {
  v2 s = {0, 0}, b1 = {0, 0}, b2 = {0, 0}, d1 = {0, 0}, d2 = {0, 0}, bl = {0, 0};
  double ea = 0, ep = 0; float es = 0, el = 0, body = 0, rd = 0, cut = 0;
  double tA = 0, tP = 0, G = 0, a1 = 0, a2 = 0, a3 = 0, c1 = 0, c2 = 0, c3 = 0, at = 0, re = 0, ra = 0, rp = 0, kb = 0;
  float sA = 0, sR = 0, lA = 0, lR = 0, bA = 0, bR = 0, rA = 0, rR = 0, thr = 0, mx = 0; bool ds = false;
  static constexpr double R = 1 / 0.65, RS = 1 / 0.7;
  Ramp a, p_;
  void reset() { s = b1 = b2 = d1 = d2 = bl = V(0); ea = ep = 0; es = el = body = rd = cut = 0; }
  void update(const double* p, double fs, bool snap) {
    tA = db2lin(p[P_AI_AIR] * 0.15) - 1; tP = db2lin(p[P_AI_PRES] * 0.09) - 1;
    double sm = p[P_AI_SMOOTH] * 0.01, g = tan(PI * fmin(11000, fs * 0.4) / fs); G = g / (1 + g);
    g = tan(PI * fmin(4300, fs * 0.4) / fs); a1 = 1 / (1 + g * (g + R)); a2 = g * a1; a3 = g * a2;
    g = tan(PI * fmin(3600, fs * 0.4) / fs); c1 = 1 / (1 + g * (g + RS)); c2 = g * c1; c3 = g * c2;
    at = timeK(0.0008, fs); re = timeK(0.07, fs); ra = sm * 26; rp = sm * 13;
    double d = p[P_AI_DEESS] * 0.01; ds = d > 0.005;
    kb = onePole(1500, fs);
    sA = (float)timeK(0.0004, fs); sR = (float)timeK(0.012, fs); lA = (float)timeK(0.002, fs); lR = (float)timeK(0.015, fs);
    bA = (float)timeK(0.04, fs); bR = (float)timeK(1.2, fs); rA = (float)timeK(0.001, fs); rR = (float)timeK(0.015, fs);
    thr = (float)(-5 - 14 * d); mx = (float)(8 + 14 * d);
    if (snap) { a.snap(tA); p_.snap(tP); }
  }
  void run(v2* x, int m, double im) {
    a.to(tA, im); p_.to(tP, im);
    double A = ea, B = ep; v2 vG = V(G), k1 = V(a1), k2 = V(a2), k3 = V(a3), vR = V(R);
    for (int i = 0; i < m; i++) {
      v2 in = x[i], v = (in - s) * vG, lp = v + s; s = lp + v;
      v2 hp = in - lp, v3 = in - b2, u1 = k1 * b1 + k2 * v3, u2 = b2 + k2 * b1 + k3 * v3;
      b1 = u1 + u1 - b1; b2 = u2 + u2 - b2;
      v2 bp = u1 * vR;
      double ha = hmax(vabs(hp)), hb = hmax(vabs(bp));
      A += (ha - A) * (ha > A ? at : re);
      B += (hb - B) * (hb > B ? at : re);
      x[i] = in + hp * V(a.next() / (1 + ra * A)) + bp * V(p_.next() / (1 + rp * B));
    }
    ea = A; ep = B;
    if (ds || rd > 0.01f) {
      v2 q1 = V(c1), q2 = V(c2), q3 = V(c3), vS = V(RS), vb = V(kb); float mxr = 0, T = thr, M = ds ? mx : 0;
      for (int i = 0; i < m; i++) {
        v2 in = x[i], v3 = in - d2, u1 = q1 * d1 + q2 * v3, u2 = d2 + q2 * d1 + q3 * v3;
        d1 = u1 + u1 - d1; d2 = u2 + u2 - d2; bl += (in - bl) * vb;
        v2 bp = u1 * vS, hp = in - bp - u2;
        float hs = (float)hmax(vabs(hp)), hl = (float)hmax(vabs(bl));
        es += (hs - es) * (hs > es ? sA : sR); el += (hl - el) * (hl > el ? lA : lR);
        if (el > body) body += (el - body) * bA; else if (el > body * 0.06f) body += (el - body) * bR;  // cuerpo de la voz: en las pausas se recuerda
        const float e2 = flog2(es + 1e-6f); float w = (6.0206f * (e2 - flog2(el + 3e-5f)) + 4) * 0.16667f; w = w < 0 ? 0 : w > 1 ? 1 : w;  // 1 = es una "ese", 0 = vocal
        float over = 6.0206f * (e2 - flog2(body > 3e-4f ? body : 0.18f)) - T, r = over < 0 ? 0 : (over > M ? M : over) * w;
        rd += (r - rd) * (r > rd ? rA : rR);
        if (rd > mxr) mxr = rd;
        const float g = fexp2(rd * -0.083048202f);  // raiz de la ganancia: repisa de agudos sin joroba en el corte
        x[i] = in - bp * V(1 - g) - hp * V(1 - g * g);
      }
      cut = mxr;
    } else { rd = 0; cut = 0; }
    a.end(); p_.end();
  }
};

static AI v2 vtanh(v2 x) {  // tanh racional, exacta a 1e-3 y saturada a +-1
  x = vmax(V(-4.97), vmin(V(4.97), x));
  v2 s = x * x;
  return x * (V(135135) + s * (V(17325) + s * (V(378) + s))) / (V(135135) + s * (V(62370) + s * (V(3150) + s * V(28))));
}

// --------------------------------------------------------------- Delay
struct DelayFx {
  float* b[2] = {0, 0}; int mask = 0; unsigned w = 0; int fill = 0;
  int dO[2] = {1, 1}, dN[2] = {1, 1}, want[2] = {1, 1}; double xf = 1, xs = 0;
  v2 lp = {0, 0}, hp = {0, 0}, lp2 = {0, 0}, kl = {0, 0}, kh = {0, 0};
  double env = 0, at = 0, re = 0, fs = 44100;
  double tDry = 1, tWet = 0, tFb = 0, tPp = 0, tWd = 1, tDk = 0, tTp = 0;
  Ramp dry, wet, fb, pp, wd, dk, tp;
  float ph[2] = {0, 0}, md[2] = {0, 0};
  void reset() { fill = 0; lp = hp = lp2 = V(0); env = 0; }
  static double timeMs(const double* p, double bpm) {
    if (p[P_DE_SYNC] < 0.5) return p[P_DE_TIME];
    double ms = kDivBeats[(int)p[P_DE_DIV]] * 60000 / (bpm > 10 ? bpm : 120);
    while (ms > 4000) ms *= 0.5;
    return ms;
  }
  void update(const double* p, double rate, double bpm, bool snap) {
    fs = rate;
    double t = timeMs(p, bpm) * 0.001 * fs + 0.5, mx = p[P_DE_MIX] * 0.01;
    // Width tambien abre las voces mono: el canal derecho repite unos milisegundos despues
    double off = p[P_DE_PING] > 0.5 ? 0 : p[P_DE_WIDTH] * 0.00011 * fs;
    for (int c = 0; c < 2; c++) { int d = (int)(t + (c ? off : 0)); want[c] = d < SB + 4 ? SB + 4 : d > mask - 512 ? mask - 512 : d; }
    tDry = fmin(1, 2 - 2 * mx); tWet = fmin(1, 2 * mx); tFb = p[P_DE_FB] * 0.0098; tPp = p[P_DE_PING]; tWd = p[P_DE_WIDTH] * 0.01; tDk = p[P_DE_DUCK] * 0.01; tTp = p[P_DE_TAPE];
    kl = V(onePole(p[P_DE_TONE] * (tTp > 0.5 ? 0.7 : 1), fs)); kh = V(onePole(p[P_DE_LOW], fs));
    xs = 1 / (0.045 * fs); at = timeK(0.004, fs); re = timeK(0.22, fs);
    if (snap) { for (int c = 0; c < 2; c++) dO[c] = dN[c] = want[c]; xf = 1; dry.snap(tDry); wet.snap(tWet); fb.snap(tFb); pp.snap(tPp); wd.snap(tWd); dk.snap(tDk); tp.snap(tTp); }
  }
  // lee m muestras con retardo d + (o0 -> o1); sin historia todavia = silencio
  void read(int c, int d, float o0, float o1, float* o, int m) const {
    const float* q = b[c]; float sl = (o1 - o0) / m;
    int top = d + (int)(o0 > o1 ? o0 : o1) + 2;
    if (o0 == 0 && o1 == 0) {
      const float* s = q + ((w - (unsigned)d) & (unsigned)mask); int z = d - fill; if (z < 0) z = 0; if (z > m) z = m;
      for (int i = 0; i < z; i++) o[i] = 0;
      memcpy(o + z, s + z, (m - z) * sizeof(float));
      return;
    }
    for (int i = 0; i < m; i++) {
      float t = o0 + sl * (i + 1); int k = (int)t; t -= k;
      if (top - i > fill) { o[i] = 0; continue; }
      const float* s = q + ((w + (unsigned)i - (unsigned)(d + k + 1)) & (unsigned)mask);
      o[i] = s[1] + (s[0] - s[1]) * t;
    }
  }
  void run(v2* x, int m, double im, double on) {
    if (xf >= 1 && (want[0] != dN[0] || want[1] != dN[1])) { for (int c = 0; c < 2; c++) { dO[c] = dN[c]; dN[c] = want[c]; } xf = 0; }  // cambio de tiempo por cruce, sin "pitch"
    dry.to(1 + (tDry - 1) * on, im); wet.to(tWet * on, im); fb.to(tFb, im); wd.to(tWd, im); dk.to(tDk, im);
    pp.to(toward(pp.v, tPp, m / (0.03 * fs)), im); tp.to(toward(tp.v, tTp, m / (0.25 * fs)), im);
    alignas(16) float r[2][SB], q[2][SB];
    float mo[2] = {0, 0};
    if (tp.v > 0 || tp.t > 0) {  // cinta: ondulacion lenta de tono (wow) y vibracion fina (flutter)
      ph[0] += (float)(0.63 * m / fs); ph[0] -= (int)ph[0]; ph[1] += (float)(5.3 * m / fs); ph[1] -= (int)ph[1];
      float D = (float)(0.0009 * fs * tp.t);
      for (int c = 0; c < 2; c++) { float a = ph[0] + c * 0.17f; a -= (int)a; mo[c] = D * (1.1f + fsinTurn(a) + 0.07f * fsinTurn(ph[1])); }
    }
    for (int c = 0; c < 2; c++) read(c, dN[c], md[c], mo[c], r[c], m);
    if (xf < 1) { for (int c = 0; c < 2; c++) read(c, dO[c], md[c], mo[c], q[c], m); for (int i = 0; i < m; i++) { xf = fmin(1, xf + xs); float k = (float)(xf * xf * (3 - 2 * xf)); for (int c = 0; c < 2; c++) r[c][i] = q[c][i] + (r[c][i] - q[c][i]) * k; } }
    md[0] = mo[0]; md[1] = mo[1];
    for (int i = 0; i < m; i++) {
      v2 in = x[i], t = {r[0][i], r[1][i]};
      lp += (t - lp) * kl; lp2 += (lp - lp2) * kl; hp += (lp2 - hp) * kh;
      v2 e = lp2 - hp;
      double pq = pp.next(), dr = 0.7 + 0.9 * tp.next();
      v2 fbk = vtanh(e * V(fb.next() * dr)) * V(1 / dr);  // retroalimentacion con techo suave
      fbk += (vswap(fbk) - fbk) * V(pq);
      v2 wr = in + ((v2){(in[0] + in[1]) * 0.6, 0} - in) * V(pq) + fbk;
      q[0][i] = (float)wr[0]; q[1][i] = (float)wr[1];
      double a = hmax(vabs(in)); env += (a - env) * (a > env ? at : re);
      v2 mid = V((e[0] + e[1]) * 0.5);
      e = mid + (e - mid) * V(wd.next());
      x[i] = in * V(dry.next()) + e * V(wet.next() / (1 + dk.next() * 14 * env));
    }
    for (int c = 0; c < 2; c++) ringPut(b[c], mask, w, q[c], m);
    w += (unsigned)m; if (fill < (1 << 28)) fill += m;
    dry.end(); wet.end(); fb.end(); pp.end(); wd.end(); dk.end(); tp.end();
  }
};

// -------------------------------------------------------------- Reverb
// 4 etapas de difusion de 8 canales + red de 16 lineas (Householder) con modulacion lenta.
// Trabaja por bloques, 4 muestras a la vez; los cambios de tamaño y tipo van por cruce, sin barridos de tono.
struct Reverb {
  enum { ND = 4, NL = 16 };
  struct Lens { int d[ND][8], l[NL], pre; };
  float *db[ND] = {}, *lb = 0, *pb = 0; int dm[ND] = {}, lm = 0, pm = 0;
  unsigned w = 0; int fill = 0;
  Lens A, B, want; double xf = 1, xs = 0, fs = 44100;
  f4 damp[4], g4[4], kd, k1; v2 lc1 = {0, 0}, lc2 = {0, 0}, klc = {0, 0};
  float ph[8], md[8]; float depth = 0, tL[3] = {0, 0, 0}, sL[3] = {0, 0, 0}, dL[3] = {0, 0, 0}; double wT = 0;
  double tDry = 1, tWet = 0, tWd = 1, tDuck = 0, env = 0, at = 0, re = 0;
  Ramp dry, wet, wd, dk;
  Reverb() { for (int i = 0; i < 8; i++) { ph[i] = i * 0.37f - (int)(i * 0.37f); md[i] = 0; } memset(&A, 0, sizeof A); B = want = A; for (auto& v : damp) v = F(0); }
  static AI float* ch(float* b, int mask, int c) { return b + (size_t)c * (mask + 1 + GD); }
  void reset() { fill = 0; lc1 = lc2 = V(0); env = 0; for (auto& v : damp) v = F(0); }
  void update(const double* p, double rate, bool snap) {
    static const float D[ND][8] = {
      {0.6f, 1.3f, 2.4f, 3.5f, 4.3f, 5.6f, 6.7f, 7.9f}, {1.1f, 3.9f, 5.2f, 8.1f, 9.4f, 12.3f, 14.9f, 16.6f},
      {2.3f, 6.8f, 11.1f, 13.7f, 18.9f, 22.4f, 27.7f, 30.6f}, {4.1f, 11.9f, 17.3f, 25.6f, 31.7f, 39.2f, 45.1f, 52.7f}};
    static const float L[NL] = {58.7f, 67.1f, 76.9f, 88.3f, 101.3f, 116.3f, 133.1f, 152.3f, 62.9f, 71.7f, 82.3f, 94.7f, 108.7f, 124.3f, 142.7f, 163.3f};
    //                             difusion lineas tempr. densa  cola   mod(ms) brillo nivel  tamaño (min, rango)
    static const float T[3][10] = {{0.50f, 0.52f, 0.95f, 0.45f, 0.80f, 0.16f, 0.70f, 1.04f, 0.42f, 0.70f},
                                   {0.38f, 0.66f, 0.30f, 0.80f, 1.00f, 0.28f, 1.60f, 0.91f, 0.30f, 0.90f},
                                   {1.00f, 1.00f, 0.45f, 0.40f, 1.00f, 0.24f, 1.00f, 1.f, 0.20f, 1.00f}};
    fs = rate;
    const float* t = T[(int)p[P_RE_TYPE]];
    double sz = t[8] + t[9] * p[P_RE_SIZE] * 0.01, k = sz * 0.001 * fs, rt = p[P_RE_DECAY] * 1.05, avg = 0;
    for (int s = 0; s < ND; s++) for (int c = 0; c < 8; c++) want.d[s][c] = (int)fmax(1, D[s][c] * t[0] * k);
    for (int c = 0; c < NL; c++) {
      want.l[c] = (int)fmax(SB + 8, L[c] * t[1] * k); avg += want.l[c] / (NL * fs);
      g4[c >> 2][c & 3] = (float)exp(-6.907755 * want.l[c] / (rt * fs));
    }
    want.pre = (int)(p[P_RE_PRE] * 0.001 * fs);
    double ga = exp(-6.907755 * avg / rt), mx = p[P_RE_MIX] * 0.01;
    tDry = fmin(1, 2 - 2 * mx); tWet = fmin(1, 2 * mx) * 1.5 * pow(1 - ga * ga, 0.40) * t[7]; tWd = p[P_RE_WIDTH] * 0.01; tDuck = p[P_RE_DUCK];
    tL[0] = t[2] * 0.5f; tL[1] = t[3] * 0.5f; tL[2] = t[4] * 0.35355339f; depth = (float)(t[5] * 0.001 * fs);
    float kq = (float)onePole(20000 * t[6] * pow(0.05, p[P_RE_DAMP] * 0.01), fs); kd = F(kq); k1 = F(1 - kq);
    klc = V(onePole(p[P_RE_LOW], fs)); xs = 1 / (0.07 * fs); at = timeK(0.008, fs); re = timeK(0.30, fs);
    if (snap) { A = B = want; xf = 1; dry.snap(tDry); wet.snap(wT = tWet); wd.snap(tWd); dk.snap(tDuck); memcpy(sL, tL, sizeof sL); }
  }
  // puntero a m muestras con retardo d; si aun no hay historia, ceros
  AI const float* rd(const float* b, int mask, int d, float* tmp) const {
    const float* s = b + ((w - (unsigned)d) & (unsigned)mask);
    if (d <= fill) return s;
    int z = d - fill; if (z >= SB) return kZeros;
    for (int i = 0; i < SB; i++) tmp[i] = i < z ? 0 : s[i];
    return tmp;
  }
  void rdMod(const float* b, int L, float m0, float m1, int m, float* o) const {
    float sl = (m1 - m0) / m; int top = L + (int)(m0 > m1 ? m0 : m1) + 4;
    if (top <= fill) {
      for (int i = 0; i < m; i += 4) {
        float a = m0 + sl * (i + 2.5f); int k = (int)a;
        const float* s = b + ((w + (unsigned)i - (unsigned)(L + k + 1)) & (unsigned)lm);
        f4 f = F(m0 + sl * i - k) + F(sl) * (f4){1, 2, 3, 4}, p = ld(s + 1);
        st(o + i, p + f * (ld(s) - p));
      }
    } else for (int i = 0; i < m; i++) {
      float a = m0 + sl * (i + 1); int k = (int)a; a -= k;
      if (L + k + 1 - i > fill) { o[i] = 0; continue; }
      const float* s = b + ((w + (unsigned)i - (unsigned)(L + k + 1)) & (unsigned)lm); o[i] = s[1] + (s[0] - s[1]) * a;
    }
  }
  template <bool XF> void core(float (*v)[SB], int m, const float* tx, float* oL, float* oR) {
    static const signed char P[ND][8] = {{3, 6, 1, 4, 7, 0, 5, 2}, {5, 2, 7, 0, 3, 6, 1, 4}, {6, 1, 4, 3, 0, 5, 2, 7}, {1, 4, 7, 2, 5, 0, 3, 6}};
    static const signed char Q[ND][8] = {{1, -1, 1, 1, -1, 1, -1, 1}, {-1, 1, 1, -1, 1, 1, 1, -1}, {1, 1, -1, 1, 1, -1, -1, 1}, {1, -1, -1, 1, 1, 1, -1, 1}};
    static const signed char M2[8] = {7, 2, 5, 0, 3, 6, 1, 4};
    alignas(16) float t1[NL][SB + 4], t0[NL][SB + 4], f[NL][SB], hh[SB];
    for (int s = 0; s < ND; s++) {
      const float *p1[8], *p0[8]; f4 q[8];
      for (int c = 0; c < 8; c++) ringPut(ch(db[s], dm[s], c), dm[s], w, v[c], m);
      for (int j = 0; j < 8; j++) {
        int c = P[s][j]; q[j] = F(Q[s][j] * 0.35355339f);
        p1[j] = rd(ch(db[s], dm[s], c), dm[s], B.d[s][c], t1[j]);
        if (XF) p0[j] = rd(ch(db[s], dm[s], c), dm[s], A.d[s][c], t0[j]);
      }
      for (int i = 0; i < m; i += 4) {
        f4 a[8];
        for (int j = 0; j < 8; j++) { a[j] = ld(p1[j] + i); if (XF) { f4 z = ld(p0[j] + i); a[j] = z + (a[j] - z) * ld(tx + i); } a[j] *= q[j]; }
#define BF(x, y) { f4 z_ = a[x]; a[x] = z_ + a[y]; a[y] = z_ - a[y]; }
        BF(0, 1) BF(2, 3) BF(4, 5) BF(6, 7) BF(0, 2) BF(1, 3) BF(4, 6) BF(5, 7) BF(0, 4) BF(1, 5) BF(2, 6) BF(3, 7)
#undef BF
        for (int j = 0; j < 8; j++) st(v[j] + i, a[j]);
      }
      if (s >= 2) { f4 k = F(sL[s - 2]) + F(dL[s - 2]) * (f4){1, 2, 3, 4}, dk = F(4 * dL[s - 2]); for (int i = 0; i < m; i += 4, k += dk) { st(oL + i, ld(oL + i) + k * (ld(v[0] + i) + ld(v[2] + i) - ld(v[4] + i) + ld(v[6] + i))); st(oR + i, ld(oR + i) + k * (ld(v[1] + i) - ld(v[3] + i) + ld(v[5] + i) + ld(v[7] + i))); } }
    }
    const float* y[NL]; float mn[8];
    for (int k = 0; k < 8; k++) { static const float R[8] = {0.27f, 0.353f, 0.436f, 0.519f, 0.602f, 0.311f, 0.394f, 0.477f}; ph[k] += (float)(R[k] * m / fs); ph[k] -= (int)ph[k]; mn[k] = depth * (1 + fsinTurn(ph[k])); }
    for (int c = 0; c < NL; c++) {
      const float* b = ch(lb, lm, c);
      bool mod = ((c ^ (c >> 3)) & 1) != 0;
      if (mod) { int k = c >> 1; rdMod(b, B.l[c], md[k], mn[k], m, t1[c]); y[c] = t1[c]; if (XF) rdMod(b, A.l[c], md[k], mn[k], m, t0[c]); }
      else { y[c] = rd(b, lm, B.l[c], t1[c]); if (XF) { const float* z = rd(b, lm, A.l[c], t0[c]); if (z != t0[c]) memcpy(t0[c], z, m * sizeof(float)); if (y[c] != t1[c]) { memcpy(t1[c], y[c], m * sizeof(float)); y[c] = t1[c]; } } }
      if (XF) for (int i = 0; i < m; i += 4) { f4 z = ld(t0[c] + i); st(t1[c] + i, z + (ld(t1[c] + i) - z) * ld(tx + i)); }
    }
    memcpy(md, mn, sizeof md);
    f4 d[4] = {damp[0], damp[1], damp[2], damp[3]}, k = F(sL[2]) + F(dL[2]) * (f4){1, 2, 3, 4};
    for (int i = 0; i < m; i += 4, k += F(4 * dL[2])) {
      f4 sum = F(0); int n = m - i < 4 ? m - i : 4;
      for (int g = 0; g < 4; g++) {
        __m128 a = _mm_loadu_ps(y[4 * g] + i), b = _mm_loadu_ps(y[4 * g + 1] + i), c = _mm_loadu_ps(y[4 * g + 2] + i), e = _mm_loadu_ps(y[4 * g + 3] + i);
        _MM_TRANSPOSE4_PS(a, b, c, e);
        f4 q = d[g], u0 = (f4)a * kd, u1 = (f4)b * kd, u2 = (f4)c * kd, u3 = (f4)e * kd;
        u0 = q * k1 + u0; u1 = u0 * k1 + u1; u2 = u1 * k1 + u2; u3 = u2 * k1 + u3;
        d[g] = n == 4 ? u3 : n == 3 ? u2 : n == 2 ? u1 : u0;
        a = (__m128)(u0 * g4[g]); b = (__m128)(u1 * g4[g]); c = (__m128)(u2 * g4[g]); e = (__m128)(u3 * g4[g]);
        _MM_TRANSPOSE4_PS(a, b, c, e);
        _mm_store_ps(f[4 * g] + i, a); _mm_store_ps(f[4 * g + 1] + i, b); _mm_store_ps(f[4 * g + 2] + i, c); _mm_store_ps(f[4 * g + 3] + i, e);
        sum += (f4)a + (f4)b + (f4)c + (f4)e;
      }
      st(hh + i, sum * F(0.125f));
#define Y(c) ld(y[c] + i)
      st(oL + i, ld(oL + i) + k * (Y(0) + Y(2) - Y(4) + Y(6) + Y(10) - Y(8) - Y(14) + Y(12)));
      st(oR + i, ld(oR + i) + k * (Y(1) - Y(3) + Y(5) + Y(7) + Y(11) - Y(9) - Y(15) + Y(13)));
#undef Y
    }
    for (int g = 0; g < 4; g++) damp[g] = d[g];
    for (int c = 0; c < NL; c++) {
      const float* in = v[c < 8 ? c : M2[c - 8]];
      for (int i = 0; i < m; i += 4) st(f[c] + i, ld(f[c] + i) - ld(hh + i) + ld(in + i));
      ringPut(ch(lb, lm, c), lm, w, f[c], m);
    }
  }
  void run(v2* x, int m, double im, double on) {
    if (xf >= 1 && memcmp(&want, &B, sizeof B)) { A = B; B = want; xf = 0; }
    alignas(16) float v[8][SB], oL[SB] = {}, oR[SB] = {}, pr[2][SB], tx[SB], ta[SB + 4], tb[SB + 4], tc[SB + 4], te[SB + 4], du[SB];
    bool cross = xf < 1;
    dk.to(toward(dk.v, tDuck, m / (0.03 * fs)), im);
    if (dk.v > 0 || dk.t > 0) for (int i = 0; i < m; i++) {  // Duck: la reverb se aparta mientras cantas y florece en los huecos
      double a = hmax(vabs(x[i])); env += (a - env) * (a > env ? at : re); du[i] = (float)(1 / (1 + dk.next() * 11 * env));
    } else { env = 0; for (int i = 0; i < m; i++) du[i] = 1; }
    dk.end();
    for (int i = 0; i < m; i++) {
      v2 s = x[i];
      lc1 += (s - lc1) * klc; s -= lc1; lc2 += (s - lc2) * klc; s -= lc2;
      pr[0][i] = (float)s[0]; pr[1][i] = (float)s[1];
    }
    if (cross) for (int i = 0; i < SB; i++) { if (i < m) xf = fmin(1, xf + xs); tx[i] = (float)xf; }
    for (int c = 0; c < 2; c++) ringPut(ch(pb, pm, c), pm, w, pr[c], m);
    const float *l = rd(ch(pb, pm, 0), pm, B.pre, ta), *r = rd(ch(pb, pm, 1), pm, B.pre, tb);
    const float *l0 = cross ? rd(ch(pb, pm, 0), pm, A.pre, tc) : l, *r0 = cross ? rd(ch(pb, pm, 1), pm, A.pre, te) : r;
    for (int i = 0; i < m; i++) {
      float a = l[i] * 0.5f, b = r[i] * 0.5f;
      if (cross) { a = l0[i] * 0.5f + (a - l0[i] * 0.5f) * tx[i]; b = r0[i] * 0.5f + (b - r0[i] * 0.5f) * tx[i]; }
      v[0][i] = a; v[1][i] = b; v[2][i] = a; v[3][i] = b; v[4][i] = -a; v[5][i] = b; v[6][i] = a; v[7][i] = -b;
    }
    const float kl = (float)fmin(1, m / (0.02 * fs)); wT += (tWet - wT) * kl;
    for (int i = 0; i < 3; i++) dL[i] = (tL[i] - sL[i]) * kl / m;
    if (cross) core<true>(v, m, tx, oL, oR); else core<false>(v, m, tx, oL, oR);
    for (int i = 0; i < 3; i++) sL[i] += dL[i] * m;
    w += (unsigned)m; if (fill < (1 << 28)) fill += m;
    dry.to(1 + (tDry - 1) * on, im); wet.to(wT * on, im); wd.to(tWd, im);
    for (int i = 0; i < m; i++) {
      double a = (oL[i] + oR[i]) * 0.5, b = (oL[i] - oR[i]) * 0.5 * wd.next();
      x[i] = x[i] * V(dry.next()) + (v2){a + b, a - b} * V(wet.next() * du[i]);
    }
    dry.end(); wet.end(); wd.end();
  }
};

// -------------------------------------------------------------- Engine
struct ParamEvent { int off, id; double v; };
struct HistFrame { float in, out, gr, note, tuned, v1, v2; };  // nivel que ve el gate, nivel despues del gate, reduccion del compresor; nota cantada, nota que sale y armonias (0 = sin tono)

enum ModId { M_TU, M_GA, M_EQ, M_CO, M_SA, M_AI, M_DB, M_DE, M_RE, NM };
static const short kModOn[NM] = {P_TU_ON, P_GA_ON, P_EQ_ON, P_CO_ON, P_SA_ON, P_AI_ON, P_DB_ON, P_DE_ON, P_RE_ON};
static inline int moduleOf(int id) {
  if (id >= P_TU_ON && id <= P_TU_HUMAN) return M_TU;
  if (id >= P_DB_ON && id <= P_DB_MIX) return M_DB;
  if (id >= P_GA_ON && id <= P_GA_LOW) return M_GA;
  if ((id >= P_EQ_ON && id <= P_LP_F) || id == P_HP_S || id == P_LP_S) return M_EQ;
  if ((id >= P_CO_ON && id <= P_CO_MIX) || id == P_CO_MODE || id == P_CO_AUTO) return M_CO;
  if (id >= P_SA_ON && id <= P_SA_MIX) return M_SA;
  if ((id >= P_AI_ON && id <= P_AI_SMOOTH) || id == P_AI_DEESS) return M_AI;
  if ((id >= P_DE_ON && id <= P_DE_MIX) || id == P_DE_TAPE) return M_DE;
  if ((id >= P_RE_ON && id <= P_RE_MIX) || id == P_RE_TYPE || id == P_RE_DUCK) return M_RE;
  return -1;
}

struct Engine {
  Tune tune; Gate gate; Eq eq; Comp comp; Sat sat; Air air; Doubler dbl; DelayFx dly; Reverb rev;
  long still = 0;                 // muestras seguidas de silencio digital en la entrada
  double fs = 0;
  double tgt[P_COUNT], cur[P_COUNT], pl[P_COUNT];
  uint64_t mov[2] = {0, 0};       // parametros en movimiento
  signed char mod[P_COUNT];
  unsigned dirty = ~0u;           // modulos con coeficientes por recalcular
  double onv[NM];
  bool fresh = true, asleep = false, stale = false;
  Ramp inG, outG, byp;
  double bpm = 120;
  long quiet = 0; int warm = 0;
  void* mem = 0; size_t memBytes = 0;

  // ---- datos para la interfaz (solo se llenan con la ventana abierta)
  std::atomic<bool> uiOpen{false};
  std::atomic<float> pkIn[2], pkOut[2], grDb, dsDb, load;
  std::atomic<bool> gateOpen{false};
  std::atomic<double> uiBpm{120};
  enum { SPN = 8192, HN = 2048, HB = 100 };
  float spec[SPN]; std::atomic<unsigned> specW{0};
  HistFrame hist[HN]; std::atomic<unsigned> histW{0};
  HistFrame hf = {}; int hc = 0;
  std::atomic<float> uiNote{0}, uiTuned{0}; std::atomic<int> uiTarget{-1};
  // Para el boton Auto: distribucion de niveles (1 dB por casilla) y de tramos estables de 60 ms.
  // La voz sube y baja; el ruido de fondo se queda quieto, y asi se distinguen.
  float gHist[HB], nHist[HB]; int gc = 0, nc = 0; float nMax = 0, nMin = 1, inLin = 1;  // niveles antes de la perilla Input: moverla no los desordena

  Engine() {
    for (int i = 0; i < P_COUNT; i++) { tgt[i] = cur[i] = defNorm(i); pl[i] = toPlain(i, cur[i]); mod[i] = (signed char)moduleOf(i); }
    for (auto& a : pkIn) a = 0;
    for (auto& a : pkOut) a = 0;
    grDb = 0; dsDb = 0; load = 0;
    memset(spec, 0, sizeof spec); memset(hist, 0, sizeof hist); memset(gHist, 0, sizeof gHist); memset(nHist, 0, sizeof nHist);
    for (auto& o : onv) o = -1;
  }
  ~Engine() { free(mem); }
  Engine(const Engine&) = delete;
  static int p2(double n) { int k = 256; while (k < n) k <<= 1; return k; }

  void setTarget(int id, double v) { v = clamp01(v); if (v != tgt[id]) { tgt[id] = v; mov[id >> 6] |= 1ull << (id & 63); } }
  bool prepare(double rate) {
    if (rate != fs || !mem) {
      int dn = p2(4.05 * rate + 600), pn = p2(0.202 * rate + 8), un = Tune::ringSize(rate), ln = p2(165 * 1.2 * 0.001 * rate + 0.001 * rate + 64), tn[Reverb::ND];
      static const double T[Reverb::ND] = {8, 17, 31, 53};
      size_t fl = 2 * (size_t)(dn + GD) + 2 * (size_t)(pn + GD) + Reverb::NL * (size_t)(ln + GD) + 8 * (size_t)un;
      for (int k = 0; k < Reverb::ND; k++) { tn[k] = p2(T[k] * 1.2 * 0.001 * rate + 8); fl += 8 * (size_t)(tn[k] + GD); }
      void* nm = calloc(fl * sizeof(float) + 64, 1);
      if (!nm) return false;
      free(mem); mem = nm; memBytes = fl * sizeof(float); fs = rate;
      float* q = (float*)(((size_t)mem + 63) & ~(size_t)63);
      for (int k = 0; k < Reverb::ND; k++) { rev.db[k] = q; rev.dm[k] = tn[k] - 1; q += 8 * (size_t)(tn[k] + GD); }
      rev.lb = q; rev.lm = ln - 1; q += Reverb::NL * (size_t)(ln + GD);
      rev.pb = q; rev.pm = pn - 1; q += 2 * (size_t)(pn + GD);
      dly.b[0] = q; dly.b[1] = q + dn + GD; dly.mask = dn - 1; q += 2 * (size_t)(dn + GD);
      tune.b[0] = q; tune.b[1] = q + 2 * (size_t)un; dbl.b = q + 4 * (size_t)un; dbl.e = q + 6 * (size_t)un; tune.mask = dbl.mask = un - 1;
      sat.prepare(fs); tune.prepare(fs); dbl.prepare(fs);
    }
    tune.reset(); still = 0; gate.reset(); resetChain(); fresh = true;
    return true;
  }
  void resetChain() {  // barato a proposito: delay y reverb no borran memoria, solo olvidan su historia
    eq.reset(); comp.reset(); sat.reset(); air.reset(); dly.reset(); rev.reset();
    for (int k = M_EQ; k < NM; k++) onv[k] = -1;
    dirty = ~0u; asleep = false; quiet = 0;
  }
  double tailSeconds() const {
    double t = 0.1;
    if (pl[P_RE_ON] > 0.5) t += pl[P_RE_DECAY] + 0.4;
    if (pl[P_DE_ON] > 0.5) t += DelayFx::timeMs(pl, bpm) * 0.001 * (1 + fmin(60, -6.9 / log(fmax(pl[P_DE_FB] * 0.0098, 0.01))));
    return t;
  }
  void smooth(int m) {
    double k = fmin(1, m / (0.012 * fs));
    for (int q = 0; q < 2; q++) for (uint64_t b = fresh ? ~0ull : mov[q]; b; b &= b - 1) {
      int i = q * 64 + __builtin_ctzll(b); if (i >= P_COUNT) break;
      double d = tgt[i] - cur[i];
      if (fresh || kParams[i].curve >= TOG || fabs(d) < 1e-5) { cur[i] = tgt[i]; mov[q] &= ~(1ull << (i & 63)); } else cur[i] += d * k;
      pl[i] = toPlain(i, cur[i]);
      if (mod[i] >= 0) dirty |= 1u << mod[i];
    }
  }

  template <class T> void process(const T* const* in, T* const* out, int ci, int co, int n, const ParamEvent* ev, int nev) {
    unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);  // sin denormales
    float pi[2] = {0, 0}, po[2] = {0, 0}, mGr = 0, mDs = 0;
    const bool ui = uiOpen.load(std::memory_order_relaxed);
    for (int pos = 0; pos < n; pos += SB) {
      const int m = n - pos < SB ? n - pos : SB; const double im = 1.0 / m;
      for (int e = 0; e < nev; e++) if (ev[e].off >= pos && (ev[e].off < pos + m || pos + m >= n)) setTarget(ev[e].id, ev[e].v);
      if (fresh || mov[0] || mov[1]) smooth(m);
      alignas(16) v2 x[SB], dry[SB], t[SB];
      const T *l = in[0] + pos, *r = (ci > 1 ? in[1] : in[0]) + pos;
      T *ol = out[0] + pos, *orr = co > 1 ? out[1] + pos : 0;
      double raw = 0;
      for (int i = 0; i < m; i++) {
        v2 v = {(double)l[i], (double)r[i]};
        v2 a = vabs(v); double h = hmax(a); if (!(a[0] < 1e6 && a[1] < 1e6)) { v = V(0); h = 0; }  // NaN / Inf de otro plugin
        x[i] = dry[i] = v; if (h > raw) raw = h;
      }
      const bool bt = pl[P_BYPASS] > 0.5;
      double gi = db2lin(pl[P_IN]), go = db2lin(pl[P_OUT]); inLin = (float)gi;
      if (fresh) { inG.snap(gi); outG.snap(go); byp.snap(bt); onv[M_TU] = onv[M_GA] = -1; fresh = false; }

      if (bt && byp.v >= 1) {  // bypass completo: la cadena no gasta CPU
        stale = true; warm = 0;
        for (int i = 0; i < m; i++) { if (orr) { ol[i] = (T)dry[i][0]; orr[i] = (T)dry[i][1]; } else ol[i] = (T)((dry[i][0] + dry[i][1]) * 0.5); }
        if (ui) { for (int i = 0; i < m; i++) { v2 a = vabs(dry[i]); for (int c = 0; c < 2; c++) if (a[c] > pi[c]) po[c] = pi[c] = (float)a[c]; } pushSpec(dry, m); pushHist(m, 0, 0, 0); }
        continue;
      }
      if (stale) { tune.reset(); gate.reset(); resetChain(); onv[M_TU] = onv[M_GA] = -1; stale = false; warm = (int)(0.03 * fs); inG.snap(gi); outG.snap(go); }
      // al salir de bypass la cadena se calienta 30 ms en silencio y luego entra por cruce
      byp.to(bt || warm > 0 ? toward(byp.v, 1, m / (0.015 * fs)) : toward(byp.v, 0, m / (0.015 * fs)), im); if (warm > 0) warm -= m;

      inG.to(gi, im); outG.to(go, im);
      if (inG.v != 1 || inG.t != 1) for (int i = 0; i < m; i++) x[i] *= V(inG.next());
      inG.end();
      if (ui) for (int i = 0; i < m; i++) { v2 a = vabs(x[i]); if (a[0] > pi[0]) pi[0] = (float)a[0]; if (a[1] > pi[1]) pi[1] = (float)a[1]; }

      // ---- Tune: primero en la cadena. Si solo lo necesita el Doubler (o la ventana), escucha sin tocar el sonido
      const bool gateOn = pl[P_GA_ON] > 0.5;
      {
        double a = onv[M_TU], tg = pl[P_TU_ON] > 0.5, b1 = a < 0 ? tg : toward(a, tg, m / (0.012 * fs)); if (a < 0) a = tg;
        const bool fix = a > 0 || b1 > 0, need = fix || pl[P_DB_ON] > 0.5 || onv[M_DB] > 0 || ui;
        if (raw > 1e-9) { if (still > 0.1 * fs) tune.reset(); still = 0; } else if (still < (1l << 30)) still += m;
        if (dirty & 1u << M_TU) { tune.update((int)pl[P_TU_KEY], (int)pl[P_TU_SCALE], pl[P_TU_SPEED], pl[P_TU_HUMAN] * 0.01); dirty &= ~(1u << M_TU); }
        if (need && still <= 0.1 * fs) {
          if (fix && onv[M_TU] <= 0) tune.wake();
          tune.on = fix; tune.pt.floor_ = gateOn && !gate.open && gate.tO * 0.15f > Pitch::kFloor ? gate.tO * 0.15f : Pitch::kFloor;
          const bool fade = fix && (a < 1 || b1 < 1); if (fade) memcpy(t, x, sizeof(v2) * m);
          if (gateOn && !gate.open && gate.gain <= 0) tune.rest();
          tune.run(x, m, fix);
          if (fade) { double s = (b1 - a) * im, g = a; for (int i = 0; i < m; i++) { g += s; x[i] = t[i] + (x[i] - t[i]) * V(g); } }
        } else { memset(tune.vox, 0, sizeof tune.vox); if (need) tune.pt.lost(); }
        onv[M_TU] = b1;
      }

      // ---- Gate: el detector tambien corre con la ventana abierta para el medidor y el boton Auto
      double g0 = onv[M_GA], g1, gt = gateOn; float hi = 0, ho = 0;
      if (g0 < 0) { g0 = g1 = gt; } else { if (g0 == 0 && gt) gate.prime(); g1 = toward(g0, gt, m / (0.012 * fs)); }
      onv[M_GA] = g1;
      const bool gOn = g0 > 0 || g1 > 0;
      if (gOn || ui) {
        if (dirty & 1u << M_GA) { gate.update(pl, fs); dirty &= ~(1u << M_GA); }
        if (raw > 1e-9 || gate.env > 1e-7f) gate.detect(x, m); else { for (int i = 0; i < m; i++) gate.lv[i] = 0; gate.env = 0; }
        for (int i = 0; i < m; i++) if (gate.lv[i] > hi) hi = gate.lv[i];
        if (gOn) { gate.run(x, m, im, g0, g1); ho = hi * (float)(1 + g1 * (gate.gain - 1)); } else ho = hi;
      }

      double pk = 0; for (int i = 0; i < m; i++) { double h = hmax(vabs(x[i])); if (h > pk) pk = h; }
      if (pk > 1e-7) { quiet = 0; asleep = false; }
      if (asleep) {  // silencio (o gate cerrado y colas agotadas): el resto de la cadena descansa
        const bool bp = byp.v > 0 || byp.t > 0;
        for (int i = 0; i < m; i++) { v2 v = bp ? dry[i] * V(byp.next()) : V(0); if (orr) { ol[i] = (T)v[0]; orr[i] = (T)v[1]; } else ol[i] = (T)((v[0] + v[1]) * 0.5); x[i] = v; }
        byp.end(); outG.end();
        if (ui) { pushSpec(x, m); pushHist(m, hi, ho, 0); }
        continue;
      }

      const double sp = m / (0.012 * fs), sl = m / (0.03 * fs); float gr = 0;
      for (int k = M_EQ; k < NM; k++) {
        double a = onv[k], tg = pl[kModOn[k]] > 0.5; const bool first = a < 0, off = first || a == 0;
        if (first) a = tg;
        double b = first ? tg : toward(a, tg, k >= M_DB ? sl : sp);
        onv[k] = b;
        if (a == 0 && b == 0) continue;
        const bool up = off || (dirty & 1u << k), fade = k < M_DB && (a < 1 || b < 1);
        dirty &= ~(1u << k);
        if (fade) memcpy(t, x, sizeof(v2) * m);
        switch (k) {
          case M_EQ: if (off) eq.reset(); if (up) eq.update(pl, fs, off); eq.run(x, m); break;
          case M_CO: if (off) comp.reset(); if (up) comp.update(pl, fs, off); if (off && !first) comp.prime(pk); comp.run(x, m, im); gr = comp.gr * (float)b; break;
          case M_SA: if (off) sat.reset(); if (up) sat.update(pl, off); sat.run(x, m, im); break;
          case M_AI: if (off) air.reset(); if (up) air.update(pl, fs, off); air.run(x, m, im); if (air.cut > mDs) mDs = air.cut; break;
          case M_DB: if (off) dbl.reset(); if (up) dbl.update((int)pl[P_DB_V1], (int)pl[P_DB_V2], pl[P_DB_DETUNE] * 0.01, off ? pl[P_DB_MIX] * 0.01 : -1, pl[P_DB_WIDTH] * 0.01); dbl.run(x, m, im, tune, pl[P_DB_MIX] * 0.01, pl[P_DB_WIDTH] * 0.01, b); break;
          case M_DE: if (off) dly.reset(); if (up) dly.update(pl, fs, bpm, off); dly.run(x, m, im, b); break;
          case M_RE: if (off) rev.reset(); if (up) rev.update(pl, fs, off); rev.run(x, m, im, b); break;
        }
        if (fade) { double s = (b - a) * im; for (int i = 0; i < m; i++) { a += s; x[i] = t[i] + (x[i] - t[i]) * V(a); } }
      }
      if (gr > mGr) mGr = gr;

      const bool bp = byp.v > 0 || byp.t > 0; double opk = 0; v2 acc = V(0);
      for (int i = 0; i < m; i++) {
        v2 v = x[i] * V(outG.next());
        v2 a = vabs(v); acc += a; double h = hmax(a); if (h > opk) opk = h;
        if (bp) v += (dry[i] - v) * V(byp.next());
        if (orr) { ol[i] = (T)v[0]; orr[i] = (T)v[1]; } else ol[i] = (T)((v[0] + v[1]) * 0.5);
        x[i] = v;
      }
      outG.end(); byp.end();
      if (!(acc[0] + acc[1] < 1e9)) { tune.reset(); gate.reset(); resetChain(); for (int i = 0; i < m; i++) { ol[i] = 0; if (orr) orr[i] = 0; x[i] = V(0); } }
      if (ui) {
        for (int i = 0; i < m; i++) { v2 a = vabs(x[i]); if (a[0] > po[0]) po[0] = (float)a[0]; if (a[1] > po[1]) po[1] = (float)a[1]; }
        pushSpec(x, m); pushHist(m, hi, ho, gr);
      }
      if (pk <= 1e-7 && opk < 1e-5) {
        quiet += m;
        double hold = 0.4 + (pl[P_DE_ON] > 0.5 ? DelayFx::timeMs(pl, bpm) * 0.001 : 0) + (pl[P_RE_ON] > 0.5 ? 0.35 : 0);
        if (quiet > hold * fs) { resetChain(); asleep = true; }
      } else quiet = 0;
    }
    if (ui) {
      for (int c = 0; c < 2; c++) {
        if (pi[c] > pkIn[c].load(std::memory_order_relaxed)) pkIn[c].store(pi[c], std::memory_order_relaxed);
        if (po[c] > pkOut[c].load(std::memory_order_relaxed)) pkOut[c].store(po[c], std::memory_order_relaxed);
      }
      grDb.store(mGr, std::memory_order_relaxed); dsDb.store(mDs, std::memory_order_relaxed);
      gateOpen.store(gate.open || pl[P_GA_ON] < 0.5, std::memory_order_relaxed);
      uiBpm.store(bpm, std::memory_order_relaxed);
      { const bool v = tune.pt.voiced && still == 0; uiNote.store(v ? tune.pt.midi : 0, std::memory_order_relaxed); uiTuned.store(v ? (tune.on ? tune.out : tune.pt.midi) : 0, std::memory_order_relaxed); uiTarget.store(v ? tune.note : -1, std::memory_order_relaxed); }
    }
    _mm_setcsr(csr);
  }
  void setBpm(double b) { if (b != bpm) { bpm = b; dirty |= 1u << M_DE; } }

  void pushSpec(const v2* x, int m) {
    unsigned q = specW.load(std::memory_order_relaxed);
    for (int i = 0; i < m; i++) spec[(q + i) & (SPN - 1)] = (float)((x[i][0] + x[i][1]) * 0.5);
    specW.store(q + m, std::memory_order_release);
  }
  void pushHist(int m, float in, float o, float gr) {
    if (in > hf.in) hf.in = in;
    if (o > hf.out) hf.out = o;
    if (gr > hf.gr) hf.gr = gr;
    if (tune.pt.voiced && still == 0) {
      hf.note = tune.pt.midi; hf.tuned = tune.on ? tune.out : tune.pt.midi;
      for (int k = 0; k < 2; k++) (k ? hf.v2 : hf.v1) = onv[M_DB] > 0.5 && dbl.v[k].iv && dbl.v[k].iv != IV_UNI ? hf.tuned + dbl.v[k].s : 0;
    }
    if ((hc += m) >= (int)(fs / 128)) { unsigned q = histW.load(std::memory_order_relaxed); hist[q & (HN - 1)] = hf; histW.store(q + 1, std::memory_order_release); hf = {}; hc = 0; }
    in /= inLin;
    if (in > 1.8e-5f) { gHist[bin(in)] += m; if ((gc += m) > fs * 0.25) { gc = 0; for (auto& h : gHist) h *= 0.985f; } }
    if (in > nMax) nMax = in;
    if (in < nMin) nMin = in;
    if ((nc += m) >= (int)(fs * 0.06)) {
      if (nMin > 1.8e-5f && nMax < nMin * 3) { for (auto& h : nHist) h *= 0.997f; nHist[bin(nMax)] += 1; }
      nc = 0; nMax = 0; nMin = 1;
    }
  }
  static int bin(float v) { int b = (int)(6.0206f * flog2(v) + HB); return b < 0 ? 0 : b >= HB ? HB - 1 : b; }
  // Volumen de entrada (dB) que deja la voz en el nivel para el que estan hechos los presets: lo fuerte cerca de -10 dB.
  // Asi un preset suena igual con un microfono muy bajito o muy fuerte. Devuelve false si todavia no hay voz para medir.
  bool autoInput(double* gain) const {
    float tot = 0, a = 0; int top = 0; for (int i = 0; i < HB; i++) tot += gHist[i];
    if (!(tot > fs * 0.8)) return false;
    for (int i = HB - 1; i >= 0; i--) if ((a += gHist[i]) >= 0.02f * tot) { top = i; break; }
    float v = 0; a = 0; for (int i = top > 26 ? top - 26 : 0; i < HB; i++) v += gHist[i];  // solo la voz: las pausas y el ruido no cuentan
    int k = top; for (int i = HB - 1; i >= 0; i--) if ((a += gHist[i]) >= 0.15f * v) { k = i; break; }
    if (k - HB < -66) return false;
    *gain = -10 - (k - HB + 0.5); return true;
  }
  // Umbral para el gate segun lo que ha sonado: justo encima del ruido, con margen bajo la voz.
  // Devuelve false si todavia no hay audio suficiente.
  bool autoThreshold(double* thr, double* noise, double inDb = 0) const {
    float h[HB], q[HB], tot = 0, tn = 0;
    for (int i = 0; i < HB; i++) { tot += h[i] = gHist[i]; tn += q[i] = nHist[i]; }
    if (!(tot > fs * 0.8)) return false;
    int voz = HB - 1; { float a = 0; for (int i = 0; i < HB; i++) if ((a += h[i]) >= 0.95f * tot) { voz = i; break; } }
    double t, r;
    if (tn < 3) { r = -90; t = voz - HB - 32; }  // sin ruido estable: solo limpia las colas
    else {
      float a = 0, need = fmaxf(1.6f, 0.015f * tn); int lo = 0; for (int i = 0; i < HB; i++) if ((a += q[i]) >= need) { lo = i; break; }
      int md = lo; float best = 0; for (int i = lo > 3 ? lo - 3 : 0; i <= lo + 6 && i < HB; i++) { float v = q[i] + 0.7f * ((i ? q[i - 1] : 0) + (i + 1 < HB ? q[i + 1] : 0)); if (v > best) { best = v; md = i; } }
      float sum = 0, c = 0; for (int i = md - 5 < 0 ? 0 : md - 5; i <= md + 5 && i < HB; i++) sum += q[i];
      int up = md; for (int i = md - 5 < 0 ? 0 : md - 5; i <= md + 5 && i < HB; i++) if ((c += q[i]) >= 0.93f * sum) { up = i; break; }
      float above = 0; for (int i = md + 5; i <= md + 13 && i < HB; i++) above += q[i];
      const bool clear = sum > 5 && sum > above;  // un fondo de verdad es un grupo separado de la voz, no su parte mas suave
      r = md - HB + 0.5;
      if (voz - up < 9) t = up - HB < -30 ? up - HB + 7 : up - HB - 25;  // solo ruido, o musica pareja
      else t = fmin(up - HB + 7, voz - HB - (clear ? 11 : sum > 0.3f * above ? 24 : 32));  // con poca evidencia, prudente con la voz
    }
    *noise = r > -89 ? r + inDb : r; *thr = fmax(-75, fmin(-10, t + inDb));
    return true;
  }
};
