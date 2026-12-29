// K7da Effect 1.3 - afinador en vivo (Tune)
// Se incluye desde dsp.h, que define v2, f4, F, ld, st, Ramp, ringPut...
#pragma once

// ------------------------------------------------------- lectura fina
// Interpolador sinc de 24 puntos: lee la señal "entre muestras" sin apagar los agudos.
struct Sinc {
  enum { K = 24, P = 256 };
  alignas(16) float h[P + 1][K];
  Sinc() {
    auto i0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 30; k++) { t *= x / (2 * k) * (x / (2 * k)); s += t; } return s; };
    for (int p = 0; p <= P; p++) {
      double c[K], sum = 0;
      for (int k = 0; k < K; k++) {
        double t = k - (K / 2 - 1) - (double)p / P, u = t / (K / 2);
        c[k] = (fabs(t) < 1e-9 ? 1 : sin(PI * t) / (PI * t)) * (fabs(u) < 1 ? i0(7.2 * sqrt(1 - u * u)) / i0(7.2) : 0); sum += c[k];
      }
      for (int k = 0; k < K; k++) h[p][k] = (float)(c[k] / sum);
    }
  }
};
static const Sinc kSinc;

// ---------------------------------------------------- detector de nota
// Correlacion normalizada (NSDF) sobre la voz filtrada y diezmada a ~11 kHz. La ventana crece con el
// periodo que se busca: las notas agudas se reconocen en pocos milisegundos y las graves en dos ciclos.
struct Pitch {
  enum { DN = 1024, LMAX = 240, HOP = 16 };
  struct Two { double a1 = 0, a2 = 0, a3 = 0, k = 1, z1 = 0, z2 = 0;
    void design(double f, double q, double fs) { double g = tan(PI * fmin(f, fs * 0.45) / fs); k = 1 / q; a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    AI double lp(double x) { double v = x - z2, u1 = a1 * z1 + a2 * v, u2 = z2 + a2 * z1 + a3 * v; z1 = u1 + u1 - z1; z2 = u2 + u2 - z2; return u2; }
    AI double hp(double x) { double v = x - z2, u1 = a1 * z1 + a2 * v, u2 = z2 + a2 * z1 + a3 * v; z1 = u1 + u1 - z1; z2 = u2 + u2 - z2; return x - k * u1 - u2; } };
  double fs = 0, fd = 0; int D = 4, dc = 0, hc = 0, lmin = 8, lmax = 180, w0 = 70;
  Two l1, l2, h1;
  float d[2 * DN]; double ce[2 * DN], sum = 0; unsigned dw = 0;  // voz diezmada y su energia acumulada (escritura doble: se lee contiguo)
  // resultado
  static constexpr float kFloor = 1.2e-4f;  // -78 dB: por debajo no hay voz, ni la de un microfono muy bajito
  float floor_ = kFloor;
  double T = 0, win = 0;  // periodo y ventana usada, en muestras (de fs)
  float midi = 0, conf = 0, lvl = 0; bool voiced = false;
  double Tp = 0, Tq = 0; int gone = 99, hold = 0, streak = 0, turn = 0; float peak = 0;  // ultimo periodo fiable, ultimo leido, coherencia

  void prepare(double r) {
    fs = r; D = (int)(fs / 11025 + 0.5); if (D < 1) D = 1; fd = fs / D;
    l1.design(1600, 0.54119610, fs); l2.design(1600, 1.30656296, fs); h1.design(62, 0.7071, fd);
    lmax = (int)(fd / 64) + 1; if (lmax > LMAX) lmax = LMAX;
    lmin = (int)(fd / 1250); if (lmin < 3) lmin = 3;
    w0 = (int)(0.0062 * fd); reset();
  }
  void reset() { l1.z1 = l1.z2 = l2.z1 = l2.z2 = h1.z1 = h1.z2 = 0; memset(d, 0, sizeof d); memset(ce, 0, sizeof ce); sum = 0; dw = 0; dc = hc = 0; T = Tp = 0; voiced = false; conf = lvl = peak = 0; gone = 99; hold = streak = 0; Tq = 0; }

  static AI float dot(const float* a, const float* b, int n) {
    f4 s = F(0), t = F(0); int i = 0;
    for (; i + 8 <= n; i += 8) { s += ld(a + i) * ld(b + i); t += ld(a + i + 4) * ld(b + i + 4); }
    s += t; float r = s[0] + s[1] + s[2] + s[3];
    for (; i < n; i++) r += a[i] * b[i];
    return r;
  }
  // entra una muestra mono; true cuando hay un analisis nuevo
  AI bool push(double x) {
    x = l2.lp(l1.lp(x));
    if (++dc < D) return false;
    dc = 0; float v = (float)h1.hp(x); unsigned i = dw++ & (DN - 1); d[i] = d[i + DN] = v; ce[i] = ce[i + DN] = sum += (double)v * v;
    if (++hc < HOP) return false;
    hc = 0; analyze(); return true;
  }
  void lost() { if (gone < 99) gone++; streak = 0; voiced = false; }

  // maximo exacto (entre muestras) de la correlacion cerca del retraso L, con ventana fija
  // energia de las muestras [a, b) de la ventana que termina en lo mas nuevo (cum[k] = suma hasta k, inclusive)
  double refine(const float* s, const double* cum, int N, int L, float& top) {
    const float eps = 1e-10f * w0; int W = (int)fmax(L * 1.15, w0 * 1.25); if (W > N - L - 4) W = N - L - 4;
    auto at = [&](int l) { float r = dot(s + N - W, s + N - W - l, W), e = (float)(cum[N] - cum[N - W] + cum[N - l] - cum[N - l - W]); return 2 * r / (e + eps); };
    int c0 = L < 4 ? 4 : L; float m[5]; for (int i = 0; i < 5; i++) m[i] = at(c0 - 2 + i);
    for (int g = 0; g < 3; g++) {
      if (m[1] > m[2] && c0 > 4) { c0--; memmove(m + 1, m, 16); m[0] = at(c0 - 2); }
      else if (m[3] > m[2] && c0 + 3 + W < N) { c0++; memmove(m, m + 1, 16); m[4] = at(c0 + 2); }
      else break;
    }
    top = m[2] >= m[1] && m[2] >= m[3] ? m[2] : 0; win = W * D;
    // polinomio de grado 4 por los 5 puntos y unos pasos de Newton
    double A = (m[0] - 4 * m[1] + 6 * m[2] - 4 * m[3] + m[4]) / 24, B = (-m[0] + 2 * m[1] - 2 * m[3] + m[4]) / 12, C = (-m[0] + 16 * m[1] - 30 * m[2] + 16 * m[3] - m[4]) / 24, E = (m[0] - 8 * m[1] + 8 * m[3] - m[4]) / 12, x = 0;
    for (int i = 0; i < 4; i++) { double f1 = E + x * (2 * C + x * (3 * B + x * 4 * A)), f2 = 2 * C + x * (6 * B + x * 12 * A); if (f2 > -1e-9) break; x -= f1 / f2; if (fabs(x) > 1) { x = x > 0 ? 1 : -1; break; } }
    return (c0 + x) * D;
  }
  void accept(double t) { T = Tp = Tq = t; midi = (float)(69 + 12 * log2(fs / t / 440)); voiced = true; gone = 0; }

  void analyze() {
    const int N = 2 * lmax + 8, top0 = (int)((dw - 1) & (DN - 1)) + DN; const float* s = &d[top0 - N + 1]; const double* cum = &ce[top0 - N];
    lvl = sqrtf((float)fmax(cum[N] - cum[N - w0], 0) / w0); peak = lvl > peak ? lvl : peak * 0.9992f;
    if (lvl < floor_ || lvl < peak * 0.004f) { conf = 0; lost(); return; }
    const bool was = gone < 12;  // venia con nota hace menos de ~17 ms
    // nota estable: basta seguirla de cerca; la busqueda completa se hace una de cada 4 veces o si algo cambia
    if (voiced && conf > 0.93f && (++turn & 3)) { float q; const double t = refine(s, cum, N, (int)(Tp / D + 0.5), q); if (q > 0.93f && fabs(t / Tp - 1) < 0.03) { conf = q; streak++; accept(t); return; } }
    float n[LMAX + 4]; int pl[40], np = 0; float pv[40], best = 0;
    const float eps = 1e-10f * w0;
    n[1] = 1; bool neg = false; int top = -1;
    for (int L = 2; L <= lmax + 1; L++) {
      const int W = L > w0 ? L : w0;
      float r = dot(s + N - W, s + N - W - L, W), e = (float)(cum[N] - cum[N - W] + cum[N - L] - cum[N - L - W]);
      n[L] = 2 * r / (e + eps);
      if (!neg) { if (n[L] < 0) neg = true; continue; }
      if (n[L] > 0) { if (top < 0 || n[L] > n[top]) top = L; }
      if ((n[L] <= 0 || L == lmax + 1) && top >= 0) {  // termino un lobulo positivo
        if (top >= lmin && top <= lmax && np < 40) { float a = n[top - 1], b = n[top], c = n[top + 1], q = a - 2 * b + c, h = q < 0 ? b - (a - c) * (a - c) / (8 * q) : b; if (h > 1) h = 1; pl[np] = top; pv[np++] = h; if (h > best) best = h; }
        top = -1;
      }
    }
    conf = best;
    if (best < (was ? 0.55f : 0.78f)) { lost(); return; }
    // el periodo mas corto que explica la señal casi tan bien como el mejor (evita saltos de octava)
    const float lim = 2.6f * (1 - best) + 0.022f; int c = -1;
    for (int i = 0; i < np; i++) if (1 - pv[i] <= lim) { c = i; break; }
    if (c < 0) { lost(); return; }
    int L = pl[c];
    if (was && fabs(log2(L * D / Tp)) > 0.075) {  // se aparta mas de ~1 semitono en 1.5 ms
      int k = -1; float kv = 0; for (int i = 0; i < np; i++) if (fabs(log2(pl[i] * D / Tp)) < 0.075 && pv[i] > kv) { k = i; kv = pv[i]; }
      if (k >= 0 && hold < 4 && 1 - kv <= 3.5f * (1 - best) + 0.10f) { L = pl[k]; hold++; }
    } else hold = 0;
    float q; const double t = refine(s, cum, N, L, q);
    // solo se fia de una lectura clara, o de una que se mantiene coherente
    streak = Tq > 0 && fabs(log2(t / Tq)) < 0.05 ? streak + 1 : 0; Tq = t;
    const int need = best > 0.95f ? 1 : best > 0.90f ? 2 : best > 0.85f ? 5 : best > 0.78f ? 9 : 14;
    if ((was && fabs(log2(t / Tp)) < 0.075) || streak >= need) accept(t); else { if (gone < 99) gone++; voiced = false; }
  }
};

// ------------------------------------------------------------- Tune
// Correccion estilo clasico: la voz se lee un poco mas rapido o mas lento y, al alejarse un ciclo,
// se empalma con el ciclo vecino. No hay ventanas ni bloques: el retraso es de medio ciclo de la nota.
static const unsigned short kScaleMask[] = {0xFFF, 0xAB5, 0x5AD};  // cromatica, mayor, menor (bit 0 = tonica)
struct Tune {
  Pitch pt;
  float* b[2] = {0, 0}; int mask = 0; unsigned w = 0; int fill = 0;
  enum { M = Sinc::K / 2 };
  double lag = M, lag2 = M, xf = 1, xs = 0, r = 1, rs = 0, c = 0, fs = 44100;
  int note = -1, rn = 0; double ev = 0, held = 0, mute = 0, lost = 1e9; float out = 0;
  unsigned scale = 0xFFF; double tau = 0.02, hum = 0;
  static constexpr double kLook = 12;  // cuanto mira hacia adelante para decidir la nota (lecturas, ~17 ms)
  bool on = false; long splices = 0; int wait = 0, same = 0; double maxLag = 1500;
  float kh[120]; float khSec = 0;                // cuanto se ha cantado cada nota (10 cent por casilla), para sugerir la tonalidad
  float ps[8]; int pn = 0; double lead = 1;  // ultimas lecturas, para anticipar el movimiento
  double xv = 0, xt = 0, xa = 0, e0 = 0, e1 = 0, xh = 0; int xd = 0, xn = 0;  // vaiven de la afinacion: pico en curso y los dos ultimos

  Tune() { memset(kh, 0, sizeof kh); }
  void wake() {  // la lectura vuelve a empezar pegada a la entrada (lo que sabe de la nota se conserva)
    fill = 0; lag = lag2 = M; xf = 1; r = 1; rs = 0; rn = 0; wait = 0;
    if (b[0]) for (unsigned k = 1; k <= 64; k++) { unsigned q = (w - k) & (unsigned)mask; for (int ch = 0; ch < 2; ch++) b[ch][q] = b[ch][q + (unsigned)mask + 1] = 0; }
  }
  void rest() { if (lag != M || xf < 1) { lag = lag2 = M; xf = 1; } r = 1; rs = 0; rn = 0; c = 0; }  // nadie lo oye (gate cerrado): vuelve al minimo retraso
  void reset() { pt.reset(); wake(); c = 0; note = -1; ev = held = mute = 0; lost = 1e9; pn = 0; xn = xd = 0; out = 0; memset(per, 0, sizeof per); memset(vox, 0, sizeof vox); for (auto& k : nt) k = -1; }
  static int ringSize(double fs) { int n = 1024; while (n < fs * 0.085) n *= 2; return n; }  // muestras por canal; cada anillo ocupa el doble para leer contiguo
  void prepare(double r) { fs = r; pt.prepare(r); maxLag = 0.034 * fs; reset(); }
  void update(int key, int sc, double ms, double human) {
    unsigned m = kScaleMask[sc]; scale = ((m << key) | (m >> (12 - key))) & 0xFFF;
    tau = ms * 0.0005; hum = human;  // la perilla marca el tiempo en que la nota queda practicamente corregida
  }
  static bool inScale(unsigned scale, int n) { return scale >> (((n % 12) + 12) % 12) & 1; }
  // Tonalidad que mejor explica lo cantado. false si aun no hay pruebas suficientes para estar seguro.
  bool guessKey(int* key, int* sc) const {
    if (khSec < 3) return false;
    double b1 = 1e9, b2 = 1e9; int bk = 0;
    for (int k = 0; k < 12; k++) {
      const unsigned m = ((0xAB5u << k) | (0xAB5u >> (12 - k))) & 0xFFF; double s = 0, n = 0;
      for (int i = 0; i < 120; i++) { const double p = (i + .5) / 10; double d = 9; for (int j = -1; j <= 13; j++) if (inScale(m, j)) d = fmin(d, fabs(p - j)); s += kh[i] * fmin(d * d, .6); n += kh[i]; }
      s /= n; if (s < b1) { b2 = b1; b1 = s; bk = k; } else if (s < b2) b2 = s;
    }
    if (b2 - b1 < 0.013) return false;
    // mayor o su relativa menor: las mismas notas; decide cual tonica se canta mas
    auto w = [&](int d) { double t = 0; for (int i = -4; i <= 4; i++) t += kh[(((bk + d) * 10 + i) % 120 + 120) % 120]; return t; };
    const bool major = w(0) + .6 * w(7) + .3 * w(4) > 1.1 * (w(9) + .6 * w(4) + .3 * w(0));
    *key = major ? bk : (bk + 9) % 12; *sc = major ? 1 : 2; return true;
  }
  bool allowed(int n) const { return inScale(scale, n); }
  int nearest(double p) const { int b0 = (int)floor(p + 0.5), bn = b0; double bd = 1e9; for (int i = -3; i <= 3; i++) if (allowed(b0 + i) && fabs(p - b0 - i) < bd) { bd = fabs(p - b0 - i); bn = b0 + i; } return bn; }

  // Sigue los picos de la afinacion para reconocer un vibrato: dos medias vueltas seguidas, de duracion y tamaño normales
  void sway(double m, double dt) {
    xt += dt; xa += dt;
    if (!xd || (xd > 0 ? m > xv : m < xv)) { if (!xd) xd = 1; xv = m; xt = 0; }
    else if (fabs(m - xv) > 0.10) { e0 = e1; e1 = xv; xh = xa - xt; xa = xt; xd = -xd; xv = m; xt = 0; if (xn < 9) xn++; }
  }
  bool vibrato() const { const double a = fabs(e1 - e0); return xn >= 2 && xh > 0.04 && xh < 0.12 && xa < 1.35 * xh + 0.01 && a > 0.16 && a < 1.45; }

  void decide() {  // una vez por analisis (~1.5 ms)
    const double dt = Pitch::HOP * pt.D / fs;
    double to = r;
    if (pt.voiced) {
      // La lectura describe la voz de hace ~1 periodo; se proyecta con su pendiente hasta el instante que esta sonando
      if (pn && fabs(pt.midi - ps[0]) > 0.7) pn = 0;
      memmove(ps + 1, ps, sizeof ps - sizeof *ps); ps[0] = pt.midi; if (pn < 8) pn++;
      double sl = 0;
      if (pn >= 4) { double mt = (pn - 1) * 0.5, a = 0, b = 0; for (int i = 0; i < pn; i++) { a += (mt - i) * ps[i]; b += (i - mt) * (i - mt); } sl = a / b; }
      if (pn >= 4 && pt.conf > 0.92f && fabs(sl) < 0.03) {  // solo notas sostenidas, no los deslices entre ellas
        double q = fmod(pt.midi, 12.) * 10; kh[(int)q % 120] += (float)dt; if ((khSec += (float)dt) > 40) { for (auto& h : kh) h *= 0.75f; khSec *= 0.75f; }  // pesa mas lo reciente
      }
      const double ahead = (pt.T + pt.win) * 0.5 / (Pitch::HOP * pt.D) + 1.0 - lag / (Pitch::HOP * pt.D);
      double dp = sl * (ahead > 0 ? ahead : 0) * lead; if (dp > 0.35) dp = 0.35; if (dp < -0.35) dp = -0.35;
      const double p = pt.midi + dp; double y = sl * kLook; y = pt.midi + (y > 0.35 ? 0.35 : y < -0.35 ? -0.35 : y); const int m = nearest(y);  // hacia donde va la voz
      if (lost > 0.03) xn = xd = 0; sway(pt.midi, dt);
      if (note < 0 || lost > 0.07) { note = m; ev = 0; held = 0; if (lost > 0.07) c = 0; }
      else if (m != note) {
        // Un vibrato se afina por su centro: sus picos no cambian la nota. Lo demas cambia en cuanto hay pruebas: cuanto mas lejos y
        // mas clara la lectura, mas rapido. Una nota ya sostenida pide un poco mas, para que un tropiezo de la voz no la mueva
        const double o = (e0 + e1) * 0.5; const bool sv = vibrato() && fabs(pt.midi - o) < 0.65 * fabs(e1 - e0) + 0.12 && fabs(o - note) - fabs(o - nearest(o)) < 0.12;
        if (sv) ev *= 0.9;
        else {
          const double q = fabs(y - note) - fabs(y - m), w = (pt.conf - 0.8) * 6.7; ev += dt * 2000 * q * q * (w < 0.15 ? 0.15 : w > 1 ? 1 : w);
          if (ev > 20 + 60 * fmin(held, 0.3) || (lost > 0.012 && q > 0.2)) { note = m; ev = 0; held = 0; }
        }
      } else ev *= 0.9;
      held += dt; lost = 0; mute = 0;
      double hs = held < 0.06 ? 0 : held > 0.30 ? 1 : (held - 0.06) / 0.24, t = tau + hum * hum * hs * hs * (3 - 2 * hs) * 0.12;
      c += (note - p - c) * (t < 1e-4 ? 1 : 1 - exp(-dt / t));
      to = on ? exp(c * 0.05776226504666211) : 1; out = (float)(p + c);
    } else {
      pn = 0; lost += dt; if (lost > 0.03) { c *= exp(-dt / 0.03); to = on ? exp(c * 0.05776226504666211) : 1; }
      mute = pt.lvl < 2 * Pitch::kFloor && pt.lvl < pt.peak * 0.02f ? mute + dt : 0;
    }
    rn = Pitch::HOP * pt.D; rs = (to - r) / rn;
  }
  AI void coef(double lg, unsigned a, f4* h, const float*& pl, const float*& pr) const {
    int il = (int)ceil(lg); float q = (float)(il - lg) * Sinc::P; int p = (int)q; f4 f = F(q - p);
    const float *t = kSinc.h[p], *u = p < Sinc::P ? kSinc.h[p + 1] : t;
    for (int i = 0; i < Sinc::K / 4; i++) { f4 x = ld(t + 4 * i); h[i] = x + (ld(u + 4 * i) - x) * f; }
    unsigned o = (a - (unsigned)il - (M - 1)) & (unsigned)mask; pl = b[0] + o; pr = b[1] + o;
  }
  bool mono = false;  // los dos canales son iguales (lo normal en una voz): se calcula una sola vez
  AI v2 read(double lg, unsigned a) const {
    f4 h[Sinc::K / 4]; const float *l, *q; coef(lg, a, h, l, q);
    if (mono) { f4 x = h[0] * ld(l); for (int i = 1; i < Sinc::K / 4; i++) x += h[i] * ld(l + 4 * i); return V((double)(x[0] + x[1] + x[2] + x[3])); }
    f4 x = F(0), y = F(0); for (int i = 0; i < Sinc::K / 4; i++) { x += h[i] * ld(l + 4 * i); y += h[i] * ld(q + 4 * i); }
    return (v2){(double)(x[0] + x[1] + x[2] + x[3]), (double)(y[0] + y[1] + y[2] + y[3])};
  }
  void jump(double to, double len) { lag2 = lag; lag = to; xf = 0; xs = 1 / len; splices++; }
  // parecido (-1..1) entre los retrasos p y q, medido en lo mas nuevo que se conoce (lo que esta por sonar)
  float cross(int p, int q, int n, unsigned a) const {
    const int s = p < q ? p : q; p -= s; q -= s; float c = 0;
    for (int k = 0; k < (mono ? 1 : 2); k++) c += Pitch::dot(b[k] + ((a - (unsigned)(p + n - 1)) & (unsigned)mask), b[k] + ((a - (unsigned)(q + n - 1)) & (unsigned)mask), n);
    return c;
  }
  // busca el mejor punto de empalme cerca de "to" y salta solo si los dos ciclos se parecen lo suficiente
  bool splice(double to, double len, float need, unsigned a) {
    const double T = pt.T; const int p = (int)(lag + 0.5), q = (int)(to + 0.5), n = (int)(T * 0.8), d = 2 + (int)(T * 0.012), lo = M + 1;
    float best = -1e9f, s0[48]; int bi = 0; const int nd = d > 20 ? 20 : d, far = p > q ? p - q : q - p;
    const float ea = cross(0, 0, n, a), eb = cross(far, far, n, a - (unsigned)far), e = 0.5f * (ea + eb) + 1e-12f;  // energia de los dos ciclos
    for (int i = -nd - 1; i <= nd + 1; i++) { float v = q + i >= lo ? cross(p, q + i, n, a) / e : -1; s0[i + nd + 1] = v; if (v > best && i >= -nd && i <= nd) { best = v; bi = i; } }
    if (best < need) return false;
    const float l = s0[bi + nd], c = s0[bi + nd + 1], r2 = s0[bi + nd + 2], z = l - 2 * c + r2; double x = z < 0 ? 0.5 * (l - r2) / z : 0;
    to = q + bi + (x > 0.5 ? 0.5 : x < -0.5 ? -0.5 : x) + (lag - p); if (to < M + 0.5 || to + M + 2 > fill) return false;
    jump(to, len); return true;
  }

  // Sin nota (consonantes y pausas) se recupera el retraso acumulado, pero solo si en lo que se va a saltar no viene nada mas fuerte
  // que lo que ya suena, ni en el total ni en los agudos: asi nunca se pierde el golpe de una "t" o una "k"
  bool calm(unsigned a) const {
    const int B = (int)(0.001 * fs), n = (int)(lag / B); float now[2] = {0, 0}, mx[2] = {0, 0};
    for (int j = n + 2; j >= 0; j--) {  // de lo que esta sonando a lo mas nuevo, en pedazos de 1 ms
      float e = 0, h = 0; for (int k = 0; k < (mono ? 1 : 2); k++) { const float* q = b[k] + ((a - (unsigned)((j + 1) * B - 1)) & (unsigned)mask); for (int i = 1; i < B; i++) { const float d = q[i] - q[i - 1]; e += q[i] * q[i]; h += d * d; } }
      float* o = j >= n ? now : mx; if (e > o[0]) o[0] = e; if (h > o[1]) o[1] = h;
    }
    return mx[0] <= 2.2f * now[0] && mx[1] <= 2.2f * now[1];
  }

  float per[SB]; bool vox[SB]; short nt[SB];  // periodo de lo que sale, si tiene tono y que nota es, muestra a muestra (para el doubler)
  // fix = false: solo escucha y reconoce la nota, sin tocar el sonido
  void run(v2* x, int m, bool fix = true) {
    if (!fix) { for (int i = 0; i < m; i++) { if (pt.push((x[i][0] + x[i][1]) * 0.5)) decide(); per[i] = (float)pt.T; vox[i] = pt.voiced; nt[i] = (short)note; } return; }
    const unsigned size = (unsigned)mask + 1;
    bool eq = true; for (int i = 0; i < m; i++) { unsigned k = (w + (unsigned)i) & (unsigned)mask; b[0][k] = b[0][k + size] = (float)x[i][0]; b[1][k] = b[1][k + size] = (float)x[i][1]; if (x[i][0] != x[i][1]) eq = false; }
    same = eq ? (same < (1 << 28) ? same + m : same) : 0; mono = same > maxLag + 64;
    for (int i = 0; i < m; i++) {
      if (pt.push((x[i][0] + x[i][1]) * 0.5)) decide();
      const unsigned a = w + (unsigned)i;
      if (rn > 0) { r += rs; rn--; }
      per[i] = (float)(pt.T / r); vox[i] = pt.voiced; nt[i] = (short)note;
      double e = r;
      if (xf >= 1) {
        const double T = pt.T, len = fmin(fmax(0.75 * T, 0.002 * fs), 0.008 * fs), lo = M + 1 + (r > 1 ? (r - 1) * len * 1.3 : 0);
        if (T > 0 && lost < 0.012) {
          if (--wait <= 0) {  // dentro de la zona de empalme espera el mejor momento; cuanto menos margen queda, menos exigente
            const double low = (lag - lo) / (0.20 * T), high = (lag - lo - T * 1.28) / (0.8 * T);
            if (r > 1 && low < 1) { wait = 24; splice(lag + T, len, (float)(0.80 + 0.17 * (low > 0 ? low : 0)), a); }
            else if (high > 0) { wait = 24; double k = floor((lag - lo) / T); splice(lag - k * T, len, (float)(0.97 - 0.17 * (high < 1 ? high : 1)), a); }
          }
        } else if (mute > 0.02 && lag > M + 1) jump(M, 0.004 * fs);
        else if (lost > 0.012 && lag > M + 0.0015 * fs && --wait <= 0) { wait = 64; if (calm(a)) jump(M, 0.005 * fs); }
        if (xf >= 1 && ((r > 1 && lag < lo) || (r < 1 && lag > maxLag))) e = 1;  // sin buen empalme a mano: deja de correr un instante
      }
      v2 y;
      if (xf < 1) { xf = fmin(1, xf + xs); double k = xf * xf * (3 - 2 * xf); v2 q = read(lag2, a); y = read(lag, a); y = q + (y - q) * V(k); lag2 += 1 - e; if (lag2 < M) lag2 = M; }
      else if (lag == M && e == 1) { const unsigned q = (a - M) & (unsigned)mask; y = (v2){(double)b[0][q], (double)b[1][q]}; }  // sin correccion: copia directa
      else y = read(lag, a);
      x[i] = y;
      lag += 1 - e; if (lag < M) lag = M;
    }
    w += (unsigned)m; if (fill < (1 << 28)) fill += m;
  }
};

// ----------------------------------------------------------- Doubler
// Dos voces extra hechas con los ciclos de tu propia voz (PSOLA): cambian de nota sin cambiar de timbre.
// Las armonias siguen la tonalidad y la escala del Tune.
enum { IV_OFF, IV_D8, IV_D6, IV_D5, IV_D4, IV_D3, IV_UNI, IV_U3, IV_U4, IV_U5, IV_U6, IV_U8, IV_COUNT };
struct Doubler {
  static int steps(int iv) { static const signed char S[] = {0, -7, -5, -4, -3, -2, 0, 2, 3, 4, 5, 7}; return S[iv]; }
  static int semis(int iv) { static const signed char S[] = {0, -12, -8, -7, -5, -3, 0, 4, 5, 7, 9, 12}; return S[iv]; }
  // semitonos que separan la armonia de la nota principal, segun la escala
  static int interval(unsigned scale, int note, int iv) {
    if (scale == 0xFFF || iv == IV_UNI || iv == IV_D8 || iv == IV_U8) return semis(iv);
    int k = steps(iv), d = k > 0 ? 1 : -1, n = note; while (!Tune::inScale(scale, n)) n--;
    const int n0 = n; for (; k; k -= d) do n += d; while (!Tune::inScale(scale, n));
    return n - n0;
  }
  struct Epoch { double pos; float T; };
  struct Grain { double t0; int off; f4 h; float hl, hr, g; bool on; };
  struct Voice { int iv = 0; double next = 0, prev = 0; Grain g[6]; float s = 0, ph[3] = {0, 0, 0}, lp = 0, hp = 0, amp = 0, lt = 0, ms = 0, lv = 1, lw = 1, want = 0; int note = -2; bool live = false; };
  enum { NE = 32 };
  float *b = 0, *e = 0; float em = 0; int mask = 0; long long n = 0; double fs = 44100;
  Epoch ep[NE]; int ne = 0; Voice v[2]; float l1 = 0, l2 = 0, pol = 1, ap = 0, an = 0; bool was = false;
  double born = 0, det = 0; float kl = 0, kv = 0, kh = 0; Ramp mix, wd;

  void prepare(double r) { fs = r; kl = (float)onePole(1000, fs); kv = (float)onePole(9500, fs); kh = (float)onePole(110, fs); reset(); }
  void reset() {
    n = 1 << 16; born = (double)n; ne = 0; l1 = l2 = 0; pol = 1; ap = an = 0; was = false; ep[0] = {(double)n - 1, (float)(0.005 * fs)}; ne = 1;
    for (int k = 0; k < 2; k++) { for (auto& g : v[k].g) g.on = false; v[k].next = n + 8; v[k].prev = v[k].next - 0.005 * fs; v[k].lp = v[k].hp = v[k].s = v[k].amp = v[k].lt = v[k].ms = 0; v[k].lv = v[k].lw = 1; v[k].note = -2; v[k].live = false; }
    if (b) { memset(b, 0, 2 * (size_t)(mask + 1) * sizeof(float)); memset(e, 0, 2 * (size_t)(mask + 1) * sizeof(float)); }
  }
  void update(int i1, int i2, double detune, double mixNow, double widthNow) {
    det = detune; const int iv[2] = {i1, i2};
    for (int k = 0; k < 2; k++) v[k].iv = iv[k];
    if (mixNow >= 0) { mix.snap(0); wd.snap(widthNow); }
  }
  // marca el ciclo siguiente cuando ya paso entero; con tono, sobre el golpe de la glotis
  void mark(float T, bool vx) {
    const Epoch& p = ep[(ne - 1) & (NE - 1)]; double pos;
    if (!vx) { pos = p.pos + 0.005 * fs; T = (float)(0.005 * fs); was = false; }
    else {
      const double c = was ? p.pos + T : (double)n - 1.25 * T, w = was ? 0.22 * T : 0.55 * T; int a = (int)(c - w), z = (int)(c + w), k = a; if (z > n) z = (int)n;
      float mx = -1e9f, mn = 1e9f; int kx = a, kn = a;
      for (int i = a; i <= z; i++) { float q = e[(unsigned)i & (unsigned)mask]; if (q > mx) { mx = q; kx = i; } if (q < mn) { mn = q; kn = i; } }
      if (!was) pol = mx > -mn ? 1.f : -1.f;
      k = pol > 0 ? kx : kn;
      double f = 0; { float l = pol * e[(unsigned)(k - 1) & (unsigned)mask], m = pol * e[(unsigned)k & (unsigned)mask], r = pol * e[(unsigned)(k + 1) & (unsigned)mask], q = l - 2 * m + r; if (q < 0) { f = 0.5 * (l - r) / q; if (fabs(f) > 1) f = 0; } }
      pos = k + f; if (was) { double q = p.pos + T; pos = q + (pos - q) * 0.5; }  // no persigue cada temblor
      if (pos <= p.pos + 1) pos = p.pos + T;
      was = true;
    }
    ep[ne++ & (NE - 1)] = {pos, T};
  }
  void start(Voice& o, double ratio, double dly, bool tone) {
    const double ts = o.next, want = ts - dly; int j = ne - 1; const int lo = ne > NE - 4 ? ne - (NE - 4) : 0;
    while (j > lo && fabs(ep[(j - 1) & (NE - 1)].pos - want) <= fabs(ep[j & (NE - 1)].pos - want)) j--;
    const Epoch& p = ep[j & (NE - 1)]; const double Th = p.T / ratio;
    Grain* g = 0; for (auto& q : o.g) if (!q.on) { g = &q; break; }
    if (!g) g = &o.g[0];
    const double off = p.pos - ts; const int io = (int)floor(off); const float f = (float)(off - io);
    g->off = io; g->t0 = ts; g->on = true;
    g->h = (f4){-f * (f - 1) * (f - 2) / 6, (f + 1) * (f - 1) * (f - 2) / 2, -(f + 1) * f * (f - 2) / 2, (f + 1) * f * (f - 1) / 6};
    g->hl = g->hr = p.T; g->g = (float)(Th > p.T ? 1.1 * pow(Th / p.T, 0.62) : 1.1);  // las voces graves tienen menos ciclos por segundo: se igualan de volumen
    if (!tone) g->g *= 0.5f;           // consonantes: mas bajas, para que las eses no se amontonen
    if (p.pos - p.T < born) g->g = 0;  // recien encendido: ese ciclo no esta completo
    o.prev = ts; o.next = ts + Th; o.lt = p.T;
  }
  // agrega un ciclo al bloque [n0, n0 + m), 4 muestras a la vez; devuelve false cuando ya sono entero
  bool render(const Grain& g, long long n0, int m, float* y) const {
    const float d0 = (float)(n0 - g.t0); int i = 0, z = m;
    if (d0 + m <= -g.hl) return true;
    if (d0 < -g.hl) i = (int)(-g.hl - d0);
    if (d0 + z >= g.hr) { z = (int)ceilf(g.hr - d0); if (z > m) z = m; }
    if (g.g > 0) {
      const float* c = b + ((unsigned)(n0 + g.off - 1) & (unsigned)mask); const f4 ih = F(1 / g.hl), G = F(g.g), h0 = F(g.h[0]), h1 = F(g.h[1]), h2 = F(g.h[2]), h3 = F(g.h[3]);
      for (; i < z; i += 4) {
        f4 u = F(1) - fab(F(d0 + i) + (f4){0, 1, 2, 3}) * ih; u = (f4)_mm_max_ps((__m128)u, _mm_setzero_ps());
        f4 v = (h0 * ld(c + i) + h1 * ld(c + i + 1) + h2 * ld(c + i + 2) + h3 * ld(c + i + 3)) * u * u * (F(3) - u - u) * G;
        if (z - i < 4) for (int k = z - i; k < 4; k++) v[k] = 0;
        st(y + i, ld(y + i) + v);
      }
    }
    return d0 + m < g.hr;
  }
  void run(v2* x, int m, double im, const Tune& t, double tMix, double tWd, double on) {
    mix.to(tMix * on, im); wd.to(tWd, im);
    const unsigned size = (unsigned)mask + 1; const float T0 = (float)(0.005 * fs), ks = (float)(1 - exp(-1 / (0.012 * fs))); const long long n0 = n;
    for (auto& o : v) {
      o.note = -2;  // el intervalo pudo cambiar: se recalcula
      if (!o.live && o.iv) { o.live = true; o.next = (double)n + 8; o.prev = o.next - T0; o.amp = 0; o.lt = 0; o.want = o.s = (float)interval(t.scale, t.nt[0] >= 0 ? t.nt[0] : 60, o.iv); for (auto& g : o.g) g.on = false; }
    }
    for (int i = 0; i < m; i++, n++) {
      const float s = (float)((x[i][0] + x[i][1]) * 0.5); l1 += (s - l1) * kl; l2 += (l1 - l2) * kl;
      const unsigned q = (unsigned)n & (unsigned)mask; b[q] = b[q + size] = s; e[q] = e[q + size] = l2;
      const bool vx = t.vox[i]; const float T = vx ? t.per[i] : T0; const Epoch& p = ep[(ne - 1) & (NE - 1)];
      if (n >= p.pos + (vx ? 1.25 * T : T0)) mark(T, vx);
      for (int k = 0; k < 2; k++) {
        Voice& o = v[k]; if (!o.live) continue;
        if (t.nt[i] != o.note) { o.note = t.nt[i]; if (o.iv && o.note >= 0) o.want = (float)interval(t.scale, o.note, o.iv); }
        o.s += (o.want - o.s) * ks;
        if (n + fmaxf(T, o.lt) * 1.05f >= o.next - 2) {  // hora de preparar el ciclo siguiente
          static const float R[2][3] = {{0.37f, 0.83f, 0.23f}, {0.29f, 0.97f, 0.19f}}; const float dt = (float)(o.next - o.prev) / (float)fs;
          for (int c = 0; c < 3; c++) { o.ph[c] += R[k][c] * dt; o.ph[c] -= (int)o.ph[c]; }
          float a = o.ph[0] + 0.3f * k, c = o.ph[1] + 0.1f; a -= (int)a; c -= (int)c;
          const double wob = det * (0.65 * fsinTurn(a) + 0.35 * fsinTurn(c)), cents = wob * 26 + (k ? -1 : 1) * det * 9;
          const double dly = ((o.iv == IV_UNI ? (k ? 0.023 : 0.015) : (k ? 0.017 : 0.012)) + det * 0.004 * fsinTurn(o.ph[2])) * fs + (vx ? 0.3 * T : 0);
          start(o, vx ? exp((o.s + cents * 0.01) * 0.05776226504666211) : 1, dly, vx);
        }
      }
    }
    alignas(16) float y[2][SB + 4];
    const float kr = (float)(1 - exp(-1 / (0.12 * fs)));
    for (int k = 0; k < 2; k++) { memset(y[k], 0, sizeof y[k]); if (v[k].live) for (auto& g : v[k].g) if (g.on && !render(g, n0, m, y[k])) g.on = false; }
    for (int i = 0; i < m; i++) {
      const float q = b[(unsigned)(n0 + i) & (unsigned)mask]; em += (q * q - em) * kr; const bool tick = ((n0 + i) & 31) == 0;
      for (int k = 0; k < 2; k++) if (v[k].live) {
        Voice& o = v[k]; o.amp += ((o.iv ? 1.f : 0.f) - o.amp) * ks; o.lp += (y[k][i] - o.lp) * kv; o.hp += (o.lp - o.hp) * kh; const float a = o.lp - o.hp; o.ms += (a * a - o.ms) * kr;
        // cada armonia suena igual de fuerte que la voz principal (una nota lejana gana o pierde volumen segun la vocal)
        if (tick) { const float w = em > 1e-9f ? (em + 1e-9f) / (o.ms + 1e-9f) : 1; o.lw = sqrtf(w > 9 ? 9 : w < 0.2f ? 0.2f : w); }
        o.lv += (o.lw - o.lv) * kr; y[k][i] = a * o.amp * o.lv;
      }
    }
    for (auto& o : v) if (o.live && !o.iv && o.amp < 1e-4f) o.live = false;
    for (int i = 0; i < m; i++) {
      const double g = mix.next() * 1.41421356, wi = wd.next() * 0.5, A = y[0][i] * g, B = y[1][i] * g;
      x[i] += (v2){A * (0.5 + wi) + B * (0.5 - wi), A * (0.5 - wi) + B * (0.5 + wi)};
    }
    mix.end(); wd.end();
  }
};
