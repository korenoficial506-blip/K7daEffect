// Voz cantada sintetica con afinacion conocida (para medir el afinador) y rastreador de referencia sin prisa
#pragma once
#include "common.h"
#include <functional>
struct VoiceOpt { double F[4] = {700, 1200, 2600, 3500}, B[4] = {90, 110, 160, 250}; double breath = 0.004, jitter = 0.0, shimmer = 0.0, amp = 0.25; unsigned seed = 1; };
// f0(t) en Hz (0 = silencio), devuelve la señal; suma de armonicos con la respuesta del tracto: sin aliasing
static Fv voiceSynth(double sec, double fs, const std::function<double(double)>& f0, const VoiceOpt& o = VoiceOpt()) {
  int n = (int)(sec * fs); Fv x(n); std::vector<double> ph(n), fr(n), am(n); double p = 0, a = 0, jt = 0; unsigned q = o.seed; auto rnd = [&] { q = q * 1664525u + 1013904223u; return (int)q / 2147483648.; };
  double last = -1, js = 0, ss = 0;
  for (int i = 0; i < n; i++) { double f = f0(i / fs); double on = f > 0; if (f <= 0) f = i ? fr[i - 1] : 200; if (floor(p) != last) { last = floor(p); js = rnd() * o.jitter; ss = rnd() * o.shimmer; } jt += (js - jt) * 0.02; f *= 1 + jt; fr[i] = f; p += f / fs; ph[i] = p; a += (on - a) * (on ? 0.004 : 0.003); am[i] = a * (1 + ss); }
  // amplitud y fase de cada armonico: tabla por frecuencia
  const int TB = 4096; std::vector<double> ma(TB), pa(TB); double prev = 0, un = 0;
  for (int i = 0; i < TB; i++) { double f = i * 0.5 * 44100 / TB; C H = 1; for (int k = 0; k < 4; k++) { double r = exp(-PI * o.B[k] / 44100), th = 2 * PI * o.F[k] / 44100, w = 2 * PI * f / 44100; C z = std::polar(1., -w); H *= (1 - 2 * r * cos(th) + r * r) / (1. - 2 * r * cos(th) * z + r * r * z * z); } double g = 1 / (1 + pow(f / 140, 2)) * sqrt(1 + pow(f / 1800, 2)); H *= g; ma[i] = std::abs(H); double e = std::arg(H); if (i) { while (e + un - prev > PI) un -= 2 * PI; while (e + un - prev < -PI) un += 2 * PI; } pa[i] = prev = e + un; }
  double mx = 0; std::vector<double> y(n);
  for (int i = 0; i < n; i++) { double s = 0, f = fr[i]; if (am[i] > 1e-5) for (int k = 1; k * f < 16000 && k * f < fs * 0.45; k++) { double u = k * f / (0.5 * 44100) * TB; int j = (int)u; if (j >= TB - 1) break; u -= j; s += (ma[j] + (ma[j + 1] - ma[j]) * u) * sin(2 * PI * k * fmod(ph[i], 1.) + pa[j] + (pa[j + 1] - pa[j]) * u); } y[i] = s * am[i]; mx = fmax(mx, fabs(y[i])); }
  double n1 = 0, n2 = 0; for (int i = 0; i < n; i++) { double w = rnd(); n1 += (w - n1) * 0.7; n2 += (w - n1 - n2) * 0.5; x[i] = (float)(y[i] / mx * o.amp + n2 * o.breath * am[i]); }
  return x;
}
static double hz(double m) { return 440 * pow(2, (m - 69) / 12); }
static double midi(double f) { return 69 + 12 * log2(f / 440); }

// Rastreador de referencia: ventana centrada de ~3 periodos y camino optimo (Viterbi). No sirve en vivo, pero es fiable.
struct Track { double hop; std::vector<float> m, c; };  // nota MIDI (0 = sin tono) y claridad
static Track refTrack(const Fv& x, double fs, double hopSec = 0.004, double fmin_ = 65, double fmax_ = 1200, double cyc = 1.5) {
  Track R; R.hop = hopSec; const int D = fs > 60000 ? 4 : 2; const double fd = fs / D; std::vector<double> l1(x.size() + 1); Pitch::Two a, b2, h; a.design(1900, .5412, fs); b2.design(1900, 1.3066, fs); h.design(55, .7071, fs);
  Fv y; for (size_t i = 0; i < x.size(); i++) { double v = b2.lp(a.lp(h.hp(x[i]))); if (i % D == 0) y.push_back((float)v); }
  const int gd = (int)(0.00022 * fd); int n = (int)(x.size() / fs / hopSec), lm = (int)(fd / fmin_), l0 = (int)(fd / fmax_), w0 = (int)(0.008 * fd);
  struct Cand { double L, v; }; std::vector<std::vector<Cand>> S(n); std::vector<std::vector<double>> G(n); std::vector<std::vector<int>> B(n);
  std::vector<double> cm(y.size() + 1); for (size_t i = 0; i < y.size(); i++) cm[i + 1] = cm[i] + (double)y[i] * y[i];
  for (int t = 0; t < n; t++) { int c = (int)(t * hopSec * fd) + gd; std::vector<float> nn(lm + 3, 0.f); double en = 0;
    for (int L = 2; L <= lm + 1; L++) { int W = (int)fmax(L * cyc, w0), s0 = c - (W + L) / 2; if (s0 < 0 || s0 + W + L >= (int)y.size()) continue; double r = Pitch::dot(&y[s0], &y[s0 + L], W), e = cm[s0 + W] - cm[s0] + cm[s0 + L + W] - cm[s0 + L]; nn[L] = (float)(2 * r / (e + 1e-9)); en = fmax(en, e / W); }
    bool neg = false; std::vector<Cand> k; for (int L = 3; L <= lm; L++) { if (nn[L] < 0) neg = true; if (neg && L >= l0 && nn[L] > .3 && nn[L] >= nn[L - 1] && nn[L] > nn[L + 1]) { double p = nn[L - 1], q = nn[L], u = nn[L + 1], z = p - 2 * q + u, dl = z < 0 ? .5 * (p - u) / z : 0; k.push_back({L + dl, fmin(1, q - .25 * (p - u) * dl)}); } }
    if (en < 2e-7) k.clear();
    std::sort(k.begin(), k.end(), [](const Cand& p, const Cand& q) { return p.v > q.v; }); if (k.size() > 8) k.resize(8); k.push_back({0, .62});  // sin tono
    S[t] = k; G[t].assign(k.size(), -1e18); B[t].assign(k.size(), 0);
    for (size_t i = 0; i < k.size(); i++) { double loc = k[i].L > 0 ? k[i].v - .035 * log2(k[i].L / l0) : k[i].v; if (!t) { G[t][i] = loc; continue; } for (size_t j = 0; j < S[t - 1].size(); j++) { double pL = S[t - 1][j].L, cost = pL > 0 && k[i].L > 0 ? .9 * fabs(log2(pL / k[i].L)) : (pL > 0) != (k[i].L > 0) ? .12 : 0; double g = G[t - 1][j] + loc - cost; if (g > G[t][i]) { G[t][i] = g; B[t][i] = (int)j; } } } }
  R.m.assign(n, 0); R.c.assign(n, 0); int b = 0; for (size_t i = 0; i < G[n - 1].size(); i++) if (G[n - 1][i] > G[n - 1][b]) b = (int)i;
  for (int t = n - 1; t >= 0; t--) { if (S[t][b].L > 0) { R.m[t] = (float)midi(fd / S[t][b].L); R.c[t] = (float)S[t][b].v; } b = B[t][b]; }
  return R;
}
static double pct(std::vector<double> v, double q) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[(size_t)fmin(v.size() - 1, q * v.size())]; }
static Fv rdf(const char* f) { FILE* x = fopen(f, "rb"); Fv v; if (!x) return v; float b[4096]; size_t n; while ((n = fread(b, 4, 4096, x))) v.insert(v.end(), b, b + n); fclose(x); return v; }
static void wav(const char* f, const Fv& l, const Fv& r, int fs) { FILE* o = fopen(f, "wb"); int n = (int)l.size() * 4, h; short s; auto w4 = [&](int v) { fwrite(&v, 4, 1, o); }; auto w2 = [&](int v) { s = (short)v; fwrite(&s, 2, 1, o); }; fwrite("RIFF", 1, 4, o); w4(36 + n); fwrite("WAVEfmt ", 1, 8, o); w4(16); w2(1); w2(2); w4(fs); w4(fs * 4); w2(4); w2(16); fwrite("data", 1, 4, o); w4(n); for (size_t i = 0; i < l.size(); i++) { for (int c = 0; c < 2; c++) { double v = (c ? r : l)[i]; v = v > 1 ? 1 : v < -1 ? -1 : v; w2((int)lrint(v * 32767)); } } (void)h; fclose(o); }
