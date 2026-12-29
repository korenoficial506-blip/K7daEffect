// Renderizador 2D por software: figuras por campo de distancia, curvas y texto suavizados.
// Sin GPU ni librerias externas: dibuja igual en cualquier PC y no abre contextos OpenGL.
#pragma once
#include <emmintrin.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#include "../third_party/stb_truetype.h"
#pragma clang diagnostic pop
#include "fonts.h"

struct Col { float r, g, b, a; };
static inline Col hex(unsigned c, float a = 1) { return {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255), a}; }
static inline Col mixc(Col a, Col b, float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; }
static inline float len2(float x, float y) { return sqrtf(x * x + y * y); }
static inline float sat1(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

struct RectF { float x, y, w, h; bool has(float a, float b) const { return a >= x && b >= y && a < x + w && b < y + h; } };
struct RectI { int x0, y0, x1, y1; };
enum FontId { F_BOLD, F_LIGHT, F_TEXT };
enum Align { LEFT, CENTER, RIGHT };

struct Fonts {
  stbtt_fontinfo f[3];
  struct G { unsigned key; short x, y, w, h; unsigned char* px; };
  enum { N = 2048 };
  G* tab;
  Fonts() {
    const unsigned char* d[3] = {fontBold, fontLight, fontText};
    for (int i = 0; i < 3; i++) stbtt_InitFont(&f[i], d[i], 0);
    tab = (G*)calloc(N, sizeof(G));
  }
  ~Fonts() { clear(); free(tab); }
  void clear() { for (int i = 0; i < N; i++) { if (tab[i].px) free(tab[i].px); tab[i] = {}; } }
  const G& glyph(int font, int gi, float px, int sub) {
    unsigned key = 1u | (unsigned)font << 1 | (unsigned)sub << 3 | (unsigned)(px * 8 + 0.5f) << 5 | (unsigned)gi << 17;
    unsigned h = (key * 2654435761u) >> 21;
    for (int n = 0; n < 16; n++) { G& g = tab[(h + n) & (N - 1)]; if (g.key == key) return g; if (!g.key) { h += n; break; } }
    G& g = tab[h & (N - 1)];
    if (g.px) free(g.px);
    int w = 0, hh = 0, xo = 0, yo = 0; float s = stbtt_ScaleForPixelHeight(&f[font], px);
    unsigned char* p = stbtt_GetGlyphBitmapSubpixel(&f[font], s, s, sub * 0.25f, 0, gi, &w, &hh, &xo, &yo);
    g = {key, (short)xo, (short)yo, (short)w, (short)hh, p};
    return g;
  }
};

struct Gfx {
  uint32_t* px = 0; int W = 0, H = 0; float s = 1;
  RectI clip = {0, 0, 0, 0};
  Fonts* fonts = 0;

  RectI dev(float x0, float y0, float x1, float y1) const {
    RectI r = {(int)floorf(x0 * s), (int)floorf(y0 * s), (int)ceilf(x1 * s), (int)ceilf(y1 * s)};
    if (r.x0 < clip.x0) r.x0 = clip.x0; if (r.y0 < clip.y0) r.y0 = clip.y0;
    if (r.x1 > clip.x1) r.x1 = clip.x1; if (r.y1 > clip.y1) r.y1 = clip.y1;
    return r;
  }
  void setClip(RectF r) { clip = {0, 0, W, H}; clip = dev(r.x, r.y, r.x + r.w, r.y + r.h); }
  void noClip() { clip = {0, 0, W, H}; }
  inline void put(uint32_t* d, const Col& c, float cov) {
    float a = c.a * cov; if (a <= 0.002f) return; if (a > 1) a = 1;
    uint32_t v = *d; float r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
    r += (c.r - r) * a; g += (c.g - g) * a; b += (c.b - b) * a;
    *d = 0xff000000u | (uint32_t)(r + 0.5f) << 16 | (uint32_t)(g + 0.5f) << 8 | (uint32_t)(b + 0.5f);
  }
  template <class D, class C> void shape(float x0, float y0, float x1, float y1, D dist, C color) {
    RectI r = dev(x0 - 1, y0 - 1, x1 + 1, y1 + 1); float is = 1 / s;
    for (int j = r.y0; j < r.y1; j++) {
      uint32_t* row = px + (size_t)j * W; float py = (j + 0.5f) * is;
      for (int i = r.x0; i < r.x1; i++) {
        float x = (i + 0.5f) * is, c = 0.5f - dist(x, py) * s;
        if (c > 0) put(row + i, color(x, py), c < 1 ? c : 1);
      }
    }
  }
  static float rrd(float x, float y, RectF q, float r) {
    float dx = fabsf(x - q.x - q.w * 0.5f) - q.w * 0.5f + r, dy = fabsf(y - q.y - q.h * 0.5f) - q.h * 0.5f + r;
    float ax = dx > 0 ? dx : 0, ay = dy > 0 ? dy : 0, in = dx > dy ? dx : dy;
    return sqrtf(ax * ax + ay * ay) + (in < 0 ? in : 0) - r;
  }
  void rrect(RectF q, float r, Col c) { shape(q.x, q.y, q.x + q.w, q.y + q.h, [=](float x, float y) { return rrd(x, y, q, r); }, [=](float, float) { return c; }); }
  void rrectV(RectF q, float r, Col a, Col b) { shape(q.x, q.y, q.x + q.w, q.y + q.h, [=](float x, float y) { return rrd(x, y, q, r); }, [=](float, float y) { return mixc(a, b, (y - q.y) / q.h); }); }
  void rrectLine(RectF q, float r, float w, Col c) { shape(q.x - w, q.y - w, q.x + q.w + w, q.y + q.h + w, [=](float x, float y) { return fabsf(rrd(x, y, q, r)) - w * 0.5f; }, [=](float, float) { return c; }); }
  void shadow(RectF q, float r, float blur, Col c) {
    shape(q.x - blur, q.y - blur, q.x + q.w + blur, q.y + q.h + blur, [](float, float) { return -9.f; },
          [=](float x, float y) { float t = sat1(0.5f - rrd(x, y, q, r) / (2 * blur)); Col k = c; k.a *= t * t * (3 - 2 * t); return k; });
  }
  template <class C> void disc(float cx, float cy, float r, C color) { shape(cx - r, cy - r, cx + r, cy + r, [=](float x, float y) { return len2(x - cx, y - cy) - r; }, color); }
  void disc(float cx, float cy, float r, Col c) { disc(cx, cy, r, [=](float, float) { return c; }); }
  void ring(float cx, float cy, float r, float w, Col c) { shape(cx - r - w, cy - r - w, cx + r + w, cy + r + w, [=](float x, float y) { return fabsf(len2(x - cx, y - cy) - r) - w * 0.5f; }, [=](float, float) { return c; }); }
  // arco con puntas redondas; angulos en radianes, 0 = arriba, sentido horario
  void arc(float cx, float cy, float r, float w, float a0, float a1, Col c0, Col c1) {
    if (a1 < a0) { float t = a0; a0 = a1; a1 = t; Col k = c0; c0 = c1; c1 = k; }
    const float far = 0.6f / s; float mid = (a0 + a1) / 2, half = (a1 - a0) / 2, sx = sinf(half) * r, sy = cosf(half) * r, cm = cosf(mid), sm = sinf(mid);
    shape(cx - r - w, cy - r - w, cx + r + w, cy + r + w, [=](float x, float y) {
        float X = x - cx, Y = -(y - cy); const float ring = fabsf(len2(X, Y) - r) - w * 0.5f; if (ring > far) return ring;  // lejos del aro: ni calcula el angulo
        float u = X * cm - Y * sm, v = X * sm + Y * cm; // eje v hacia el centro del arco
        u = fabsf(u);
        float d = atan2f(u, v) <= half ? fabsf(len2(u, v) - r) : len2(u - sx, v - sy);
        return d - w * 0.5f; },
      [=](float x, float y) { float a = atan2f(x - cx, -(y - cy)); return mixc(c0, c1, half > 0.001f ? (a - a0) / (2 * half) : 1); });
  }
  void line(float x0, float y0, float x1, float y1, float w, Col c) {
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    shape(fminf(x0, x1) - w, fminf(y0, y1) - w, fmaxf(x0, x1) + w, fmaxf(y0, y1) + w, [=](float x, float y) {
      float t = l2 > 0 ? sat1(((x - x0) * dx + (y - y0) * dy) / l2) : 0; return len2(x - x0 - dx * t, y - y0 - dy * t) - w * 0.5f; }, [=](float, float) { return c; });
  }
  // franja lisa alineada a pixeles, con opacidad: 4 pixeles a la vez
  void box(RectF q, Col c) {
    const int x0 = (int)(q.x * s + .5f) < clip.x0 ? clip.x0 : (int)(q.x * s + .5f), x1 = (int)((q.x + q.w) * s + .5f) > clip.x1 ? clip.x1 : (int)((q.x + q.w) * s + .5f), y0 = (int)(q.y * s + .5f) < clip.y0 ? clip.y0 : (int)(q.y * s + .5f), y1 = (int)((q.y + q.h) * s + .5f) > clip.y1 ? clip.y1 : (int)((q.y + q.h) * s + .5f);
    const int k = (int)(sat1(c.a) * 128 + .5f); if (k <= 0 || x1 <= x0) return;
    const __m128i z = _mm_setzero_si128(), K = _mm_set1_epi16((short)(128 - k)), A = _mm_set_epi16(0, (short)(c.r * k), (short)(c.g * k), (short)(c.b * k), 0, (short)(c.r * k), (short)(c.g * k), (short)(c.b * k)), R = _mm_set1_epi16(64), full = _mm_set1_epi32((int)0xff000000);
    auto mix = [&](__m128i d) { __m128i a = _mm_unpacklo_epi8(d, z), b = _mm_unpackhi_epi8(d, z); a = _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(_mm_mullo_epi16(a, K), A), R), 7); b = _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(_mm_mullo_epi16(b, K), A), R), 7); return _mm_or_si128(_mm_packus_epi16(a, b), full); };
    for (int j = y0; j < y1; j++) { uint32_t* p = px + (size_t)j * W; int i = x0; for (; i + 4 <= x1; i += 4) _mm_storeu_si128((__m128i*)(p + i), mix(_mm_loadu_si128((const __m128i*)(p + i)))); for (; i < x1; i++) p[i] = (uint32_t)_mm_cvtsi128_si32(mix(_mm_cvtsi32_si128((int)p[i]))); }
  }
  void hline(float x0, float x1, float y, Col c) { RectI r = dev(x0, y, x1, y); int j = (int)(y * s); if (j < clip.y0 || j >= clip.y1) return; for (int i = r.x0; i < r.x1; i++) put(px + (size_t)j * W + i, c, 1); }
  void vline(float x, float y0, float y1, Col c) { RectI r = dev(x, y0, x, y1); int i = (int)(x * s); if (i < clip.x0 || i >= clip.x1) return; for (int j = r.y0; j < r.y1; j++) put(px + (size_t)j * W + i, c, 1); }

  // y[] tiene un valor (unidades base) por columna de pixel desde la columna x0
  void curve(const float* y, int n, int x0, float w, Col c) {
    float hw = w * s * 0.5f;
    for (int i = 0; i < n; i++) {
      int X = x0 + i; if (X < clip.x0 || X >= clip.x1) continue;
      float a = y[i > 0 ? i - 1 : 0] * s, b = y[i] * s, d = y[i < n - 1 ? i + 1 : i] * s;
      float lo = fminf(fminf(a, b), d) - hw - 1, hi = fmaxf(fmaxf(a, b), d) + hw + 1;
      int j0 = (int)floorf(lo), j1 = (int)ceilf(hi); if (j0 < clip.y0) j0 = clip.y0; if (j1 > clip.y1) j1 = clip.y1;
      float d0 = b - a, d1 = d - b, q0 = 1 / (1 + d0 * d0), q1 = 1 / (1 + d1 * d1), lim = (hw + 0.5f) * (hw + 0.5f), in = hw > 0.5f ? (hw - 0.5f) * (hw - 0.5f) : 0;
      for (int j = j0; j < j1; j++) {
        float p = j + 0.5f;                                   // segmentos (i-1,i) e (i,i+1)
        float t = sat1((1 + (p - a) * d0) * q0), e = p - a - t * d0, D = (t - 1) * (t - 1) + e * e;
        t = sat1((p - b) * d1 * q1); e = p - b - t * d1; e = t * t + e * e; if (e < D) D = e;
        if (D >= lim) continue;
        put(px + (size_t)j * W + X, c, D <= in ? 1 : fminf(1, 0.5f + hw - sqrtf(D)));
      }
    }
  }
  // relleno entre la curva y una horizontal, con opacidad que crece al alejarse de la base (maximo 50 %)
  void fillTo(const float* y, int n, int x0, float base, float span, Col c, float aBase) {
    int i0 = clip.x0 - x0, i1 = clip.x1 - x0; if (i0 < 0) i0 = 0; if (i1 > n) i1 = n; n = i1 - i0;
    if (n <= 0) return;
    int m = (n + 3) & ~3; if (m > cap) { free(lo); lo = (float*)malloc(m * 8 + 16); cap = lo ? m : 0; if (!lo) return; }
    float *l = (float*)(((size_t)lo + 15) & ~(size_t)15), *h = l + m, B = base * s, mn = 1e9f, mx = 0;
    for (int i = 0; i < n; i++) { float v = y[i + i0] * s; l[i] = v < B ? v : B; h[i] = v < B ? B : v; if (l[i] < mn) mn = l[i]; if (h[i] > mx) mx = h[i]; }
    for (int i = n; i < m; i++) l[i] = h[i] = 0;
    int j0 = (int)floorf(mn), j1 = (int)ceilf(mx); if (j0 < clip.y0) j0 = clip.y0; if (j1 > clip.y1) j1 = clip.y1;
    const __m128i col = _mm_set_epi16(0, (short)c.r, (short)c.g, (short)c.b, 0, (short)c.r, (short)c.g, (short)c.b), zero = _mm_setzero_si128(), full = _mm_set1_epi32((int)0xff000000);
    for (int j = j0; j < j1; j++) {  // por filas, 4 pixeles a la vez
      float A = 256 * (aBase + (c.a - aBase) * sat1(fabsf((j + 0.5f) / s - base) / span)); if (A > 128) A = 128;
      const __m128 t0 = _mm_set1_ps((float)j), t1 = _mm_set1_ps((float)j + 1), va = _mm_set1_ps(A), z = _mm_setzero_ps();
      uint32_t* row = px + (size_t)j * W + x0 + i0;
      for (int i = 0; i < n; i += 4) {
        __m128 k = _mm_mul_ps(_mm_max_ps(_mm_sub_ps(_mm_min_ps(_mm_load_ps(h + i), t1), _mm_max_ps(_mm_load_ps(l + i), t0)), z), va);
        if (!_mm_movemask_ps(_mm_cmpgt_ps(k, _mm_set1_ps(0.5f)))) continue;
        __m128i q = _mm_cvtps_epi32(k); q = _mm_packs_epi32(q, q); q = _mm_unpacklo_epi16(q, q);      // k0 k0 k1 k1 k2 k2 k3 k3
        __m128i q0 = _mm_unpacklo_epi32(q, q), q1 = _mm_unpackhi_epi32(q, q);                          // 4 copias por pixel
        uint32_t tmp[4]; const int left = n - i; __m128i d;
        if (left >= 4) d = _mm_loadu_si128((const __m128i*)(row + i)); else { memset(tmp, 0, 16); memcpy(tmp, row + i, left * 4); d = _mm_loadu_si128((const __m128i*)tmp); }
        __m128i a = _mm_unpacklo_epi8(d, zero), b = _mm_unpackhi_epi8(d, zero);
        a = _mm_add_epi16(a, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(col, a), q0), 8));
        b = _mm_add_epi16(b, _mm_srai_epi16(_mm_mullo_epi16(_mm_sub_epi16(col, b), q1), 8));
        d = _mm_or_si128(_mm_packus_epi16(a, b), full);
        if (left >= 4) _mm_storeu_si128((__m128i*)(row + i), d); else { _mm_storeu_si128((__m128i*)tmp, d); memcpy(row + i, tmp, left * 4); }
      }
    }
  }
  float* lo = 0; int cap = 0;
  Gfx() {}
  Gfx(const Gfx&) = delete;
  ~Gfx() { free(lo); }
  static int next(const char*& p) {  // UTF-8; un texto cortado a la mitad de una letra nunca lee fuera de el
    unsigned char c = (unsigned char)*p++; if (c < 0x80) return c;
    int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0, r = c & (0x3F >> n);
    while (n-- > 0 && ((unsigned char)*p & 0xC0) == 0x80) r = r << 6 | (*p++ & 63);
    return r;
  }
  float textW(FontId f, float size, const char* t, float ls = 0) {
    const stbtt_fontinfo* fi = &fonts->f[f]; float k = stbtt_ScaleForPixelHeight(fi, size), w = 0; int prev = 0;
    while (*t) { int g = stbtt_FindGlyphIndex(fi, next(t)), adv, lb; stbtt_GetGlyphHMetrics(fi, g, &adv, &lb); if (prev) w += stbtt_GetGlyphKernAdvance(fi, prev, g) * k; w += adv * k + ls; prev = g; }
    return w - ls;
  }
  // copia lo que quepa en maxW, con puntos suspensivos si hubo que cortar
  float fit(FontId f, float size, const char* t, float maxW, char* o, int cap) {
    float w = textW(f, size, t); if (w <= maxW && (int)strlen(t) < cap) { strcpy(o, t); return w; }
    int n = 0; const float dot = textW(f, size, "…"); w = 0;
    for (const char* q = t; *q;) { const char* p = q; next(q); int m = n + (int)(q - p); if (m + 4 > cap) break; memcpy(o + n, p, q - p); o[m] = 0; float v = textW(f, size, o); if (v + dot > maxW) break; n = m; w = v; }
    while (n > 0 && o[n - 1] == ' ') n--;
    strcpy(o + n, "…"); return w + dot;
  }
  float text(FontId f, float size, float x, float y, const char* t, Col c, Align al = LEFT, float ls = 0) { return textF(f, size, x, y, t, [=](float, float) { return c; }, al, ls); }
  template <class C> float textF(FontId f, float size, float x, float y, const char* t, C color, Align al = LEFT, float ls = 0) {
    float tw = textW(f, size, t, ls); if (al == CENTER) x -= tw / 2; else if (al == RIGHT) x -= tw;
    const stbtt_fontinfo* fi = &fonts->f[f]; float P = size * s, k = stbtt_ScaleForPixelHeight(fi, P), X = x * s; int prev = 0, Y = (int)floorf(y * s + 0.5f);
    while (*t) {
      int g = stbtt_FindGlyphIndex(fi, next(t)), adv, lb; stbtt_GetGlyphHMetrics(fi, g, &adv, &lb);
      if (prev) X += stbtt_GetGlyphKernAdvance(fi, prev, g) * k;
      int ix = (int)floorf(X), sub = (int)((X - ix) * 4);
      const Fonts::G& G = fonts->glyph(f, g, P, sub);
      for (int j = 0; j < G.h; j++) { int yy = Y + G.y + j; if (yy < clip.y0 || yy >= clip.y1) continue;
        for (int i = 0; i < G.w; i++) { int xx = ix + G.x + i; if (xx < clip.x0 || xx >= clip.x1) continue; int v = G.px[j * G.w + i]; if (v) put(px + (size_t)yy * W + xx, color((xx + .5f) / s, (yy + .5f) / s), v * (1 / 255.f)); } }
      X += adv * k + ls * s; prev = g;
    }
    return tw;
  }
};
