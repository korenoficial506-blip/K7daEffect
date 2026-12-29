// Dibuja el icono de los instaladores (letras de perla con slime) y lo guarda como .ico. Uso: icono salida.ico
#include <stdio.h>
#include <string>
#include <vector>
#include "../src/gfx.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"  // github.com/nothings/stb
typedef std::string S;
static float smin(float a, float b, float k) { float h = sat1(.5f + .5f * (b - a) / k); return b + (a - b) * h - k * h * (1 - h); }
static float gota(float x, float y, float cx, float r, float y1) { const float cy = y1 - r, dx = fabsf(x - cx); if (y >= cy) return len2(dx, y - cy) - r; const float t = sat1(y / cy); return dx - r * (.62f + .38f * t * t * t); }
// lienzo de 64 x 64; en tamaños chicos, menos detalle y letras mas grandes
static std::vector<uint32_t> dibuja(int n) {
  static Fonts f; Gfx g; const int k = n < 40 ? 4 : 2, N = n * k; const bool chico = n < 30; std::vector<uint32_t> b((size_t)N * N, 0xff000000u); g.px = b.data(); g.W = g.H = N; g.s = N / 64.f; g.fonts = &f; g.noClip(); f.clear();
  const RectF q = {1, 1, 62, 62}; const float rad = 15;
  auto sl = [=](float x, float y) {
    float d = y - (chico ? 13.f : 11.5f) - 1.2f * sinf(x * .16f + .6f); const float m = chico ? 1.5f : 1; const float D[][3] = {{11, 4.2f * m, chico ? 27.f : 26.f}, {31, 3.4f * m, chico ? 19.f : 19.5f}, {52.5f, 4.6f * m, chico ? 33.f : 35.f}}; for (auto& p : D) d = smin(d, gota(x, y, p[0], p[1], p[2]), 7); return d; };
  g.shape(0, 0, 64, 64, [](float, float) { return -9.f; }, [=](float, float y) { return mixc(hex(0x44315F), hex(0x170F22), y / 60); });
  const float fs = chico ? 50 : 45, w = g.textW(F_BOLD, fs, "K7", -1), y0 = chico ? 54.5f : 54, x0 = 32 - w / 2;
  g.textF(F_BOLD, fs, x0 + .8f, y0 + 1.8f, "K7", [](float, float) { return hex(0x05030A, .7f); }, LEFT, -1);
  g.textF(F_BOLD, fs, x0, y0, "K7", [=](float, float y) { return mixc(hex(0xFFFFFF), hex(0xC0B0D9), (y - 24) / 32); }, LEFT, -1);
  g.shape(0, 0, 64, 64, [](float, float) { return -9.f; }, [=](float x, float y) { const float t = sat1(.5f - sl(x - .6f, y - 2.4f) / 7); return Col{0, 0, 0, t * t * .6f}; });
  g.shape(0, 0, 64, 64, sl, [=](float x, float y) {
    const float d = sl(x, y), e = .3f, gx = sl(x + e, y) - sl(x - e, y), gy = sl(x, y + e) - sl(x, y - e), l = len2(gx, gy) + 1e-6f, t = sat1(-d / 3.6f), c = 1 - t, nx = gx / l * c, ny = gy / l * c, nz = sqrtf(1 - c * c); const float df = sat1(nx * -.42f + ny * -.62f + nz * .66f);
    Col o = mixc(hex(0x4F7D14), hex(0xC6EF5E), df * 1.15f); const float h = sat1(nx * -.52f + nz * .855f); return mixc(o, hex(0xFFFFFF), powf(h, 26) * .8f * sat1((y - 6) / 6)); });
  // recorte redondo con transparencia y borde claro
  std::vector<uint32_t> o((size_t)n * n); for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { float r = 0, G = 0, B = 0, A = 0; for (int v = 0; v < k; v++) for (int u = 0; u < k; u++) { const float x = (i * k + u + .5f) / g.s, y = (j * k + v + .5f) / g.s, d = Gfx::rrd(x, y, q, rad), a = sat1(.5f - d * g.s); uint32_t c = b[(size_t)(j * k + v) * N + i * k + u]; const float bo = sat1(1 - fabsf(d + .8f) / 1.1f) * .16f; r += ((c >> 16 & 255) * (1 - bo) + 255 * bo) * a; G += ((c >> 8 & 255) * (1 - bo) + 255 * bo) * a; B += ((c & 255) * (1 - bo) + 255 * bo) * a; A += a; }
      if (A > 0) o[(size_t)j * n + i] = (uint32_t)(A / (k * k) * 255 + .5f) << 24 | (uint32_t)(r / A + .5f) << 16 | (uint32_t)(G / A + .5f) << 8 | (uint32_t)(B / A + .5f); }
  return o;
}
int main(int c, char** a) {
  static const int Z[] = {16, 20, 24, 32, 40, 48, 64, 256}; const int N = 8; S d[N]; auto p16 = [](S& s, unsigned v) { s += (char)v; s += (char)(v >> 8); }; auto p32 = [&](S& s, unsigned v) { p16(s, v & 0xFFFF); p16(s, v >> 16); };
  for (int k = 0; k < N; k++) { const int n = Z[k]; auto im = dibuja(n);
    if (n == 256) { std::vector<unsigned char> o; for (uint32_t v : im) { o.push_back(v >> 16); o.push_back(v >> 8); o.push_back(v); o.push_back(v >> 24); } stbi_write_png_to_func([](void* x, void* q, int m) { ((S*)x)->append((char*)q, m); }, &d[k], n, n, 4, o.data(), n * 4); }
    else { p32(d[k], 40); p32(d[k], n); p32(d[k], 2 * n); p16(d[k], 1); p16(d[k], 32); for (int i = 0; i < 6; i++) p32(d[k], 0); for (int j = n - 1; j >= 0; j--) for (int i = 0; i < n; i++) p32(d[k], im[(size_t)j * n + i]); const int st = (n + 31) / 32 * 4; for (int j = n - 1; j >= 0; j--) { S row(st, 0); for (int i = 0; i < n; i++) if (!(im[(size_t)j * n + i] >> 24)) row[i / 8] |= (char)(0x80 >> (i & 7)); d[k] += row; } } }
  S o; p16(o, 0); p16(o, 1); p16(o, N); unsigned at = 6 + 16 * N; for (int k = 0; k < N; k++) { o += (char)Z[k]; o += (char)Z[k]; o += (char)0; o += (char)0; p16(o, 1); p16(o, 32); p32(o, d[k].size()); p32(o, at); at += d[k].size(); } for (auto& q : d) o += q;
  FILE* f = fopen(a[1], "wb"); if (!f) return 1; fwrite(o.data(), 1, o.size(), f); fclose(f); printf("%s: %d bytes\n", a[1], (int)o.size());
  return 0;
}
