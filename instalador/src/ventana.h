// Instalador de los plugins K7da - ventana: dibujo y textos. No depende de Windows.
#pragma once
#include "gfx.h"
#include "prod.h"  // lo genera build.sh: P_NAME, P_WORD, P_VER y P_NOTA

enum Estado { TRABAJA, INSTALADO, ACTUALIZADO, IGUAL, EN_USO, FALLO, QUITADO };
enum { E_DISCO_LLENO = 112, E_DENEGADO = 5 };  // codigos de Windows con explicacion propia

struct Ventana {
  enum { BW = 500, BH = 436 };
  static constexpr float CX = 250, CY = 168, R = 61, TR = 46;  // medidor: centro, radio y radio del aro de avance
  enum { B_NADA, B_PRIMERO, B_ENLACE };
  Fonts fonts; Gfx g; uint32_t *fb = 0, *bg = 0; int W = 0, H = 0; float s = 1;
  Estado st = TRABAJA; bool quitando = false; unsigned err = 0;
  float avance = 0, trazo = 0;              // el aro se llena y luego se dibuja la palomita (0 a 1)
  int hot = 0, down = 0, foco = B_PRIMERO; bool teclado = false;  // el foco solo se marca cuando se usa el teclado

  Ventana() { g.fonts = &fonts; }
  ~Ventana() { free(fb); free(bg); }
  Ventana(const Ventana&) = delete;

  // ---- textos
  bool mal() const { return st == EN_USO || st == FALLO; }
  const char* titulo() const {
    switch (st) {
      case TRABAJA: return quitando ? "Quitando " P_NAME : "Instalando " P_NAME;
      case INSTALADO: return P_NAME " quedó instalado";
      case ACTUALIZADO: return P_NAME " quedó actualizado";
      case IGUAL: return "Ya tienes " P_NAME " " P_VER;
      case EN_USO: return "Cierra FL Studio para seguir";
      case FALLO: return quitando ? "No se pudo quitar" : "No se pudo instalar";
      case QUITADO: return P_NAME " ya no está en tu PC";
    }
    return "";
  }
  const char* cuerpo() const {
    switch (st) {
      case TRABAJA: return "";
      case INSTALADO: return "Abre FL Studio y entra a Options > Manage plugins.\nToca Find installed plugins y búscalo como " P_NAME ".";
      case ACTUALIZADO: return "Abre FL Studio. Tus proyectos conservan los ajustes que tenían.";
      case IGUAL: return "Es la misma versión de este instalador, no hay nada que cambiar.\nSi no lo ves en FL: Options > Manage plugins > Find installed plugins.";
      case EN_USO: return quitando ? P_NAME " está abierto y Windows no deja quitarlo.\nCierra FL Studio y toca Reintentar." : P_NAME " está abierto y Windows no deja cambiarlo.\nCierra FL Studio y toca Reintentar.";
      case FALLO: return err == E_DISCO_LLENO ? "No hay espacio en el disco C.\nLibera un poco y toca Reintentar." : err == E_DENEGADO ? "Windows no dejó escribir en la carpeta de plugins. Puede ser tu antivirus.\nRevísalo y toca Reintentar." : "Windows no dejó terminar.\nToca Reintentar.";
      case QUITADO: return P_NOTA;
    }
    return "";
  }
  const char* boton() const { return st == TRABAJA ? 0 : mal() ? "Reintentar" : "Cerrar"; }
  const char* enlace() const { return st == QUITADO ? "Volver a instalar" : st == INSTALADO || st == ACTUALIZADO || st == IGUAL ? "Desinstalar" : 0; }

  // ---- zonas
  RectF botonR() const { return {CX - 80, 352, 160, 38}; }
  RectF enlaceR() const { const char* t = enlace(); return t ? RectF{12, 402, const_cast<Ventana*>(this)->g.textW(F_TEXT, 14.5f, t) + 18, 26} : RectF{0, 0, 0, 0}; }
  int hit(float x, float y) const { return boton() && botonR().has(x, y) ? B_PRIMERO : enlace() && enlaceR().has(x, y) ? B_ENLACE : B_NADA; }

  bool resize(int w, int h) {
    if (w == W && h == H && fb) return true;
    uint32_t *a = (uint32_t*)malloc((size_t)w * h * 4), *b = (uint32_t*)malloc((size_t)w * h * 4); if (!a || !b) { free(a); free(b); return false; }
    free(fb); free(bg); fb = a; bg = b; W = w; H = h; s = (float)w / BW; fonts.clear(); g.W = W; g.H = H; g.s = s; g.noClip(); fondo(); return true;
  }

  // ---- slime: el mismo de los plugins
  static float smin(float a, float b, float k) { float h = sat1(.5f + .5f * (b - a) / k); return b + (a - b) * h - k * h * (1 - h); }
  static float gota(float x, float y, float cx, float r, float y0, float y1) {
    const float cy = y1 - r, dx = fabsf(x - cx); if (y >= cy) return len2(dx, y - cy) - r; if (y < y0) return len2(fmaxf(dx - r * .56f, 0), y0 - y);
    const float t = sat1((y - y0) / (cy - y0)); return dx - r * (.56f + .44f * t * t * t);
  }
  static float slimeD(float x, float y) {
    static const float D[][3] = {{14, 4.2f, 19}, {62, 3.4f, 13}, {118, 4, 14}, {164, 3.4f, 12.5f}, {207, 4.8f, 33}, {224, 3.2f, 19}, {284, 3.8f, 22}, {316, 5.4f, 43}, {335, 3.4f, 23}, {371, 4.3f, 30}, {404, 3.5f, 17}, {441, 5, 38}, {460, 3.4f, 21}, {487, 4.2f, 28}};
    float d = y - (6.4f + 1.5f * sinf(x * .021f) + 1.1f * sinf(x * .049f + 1.7f));
    if (y < 64) for (auto& q : D) if (fabsf(x - q[0]) < 34) d = smin(d, gota(x, y, q[0], q[1], 0, q[2]), 9);
    if (fabsf(x - CX) < 70 && y < 150) {
      d = smin(d, gota(x, y, CX, 6.8f, 0, CY - R + 9), 12);
      const float dx = x - CX, dy = y - CY, a = fabsf(atan2f(dx, -dy)), A = .74f, r = R - 2.5f, u = a / A;
      d = smin(d, a < A ? fabsf(len2(dx, dy) - r) - 4.4f * sqrtf(1 - u * u) : len2(fabsf(dx) - r * sinf(A), dy + r * cosf(A)), 6);
      d = smin(d, gota(x, y, CX - 25, 2.9f, CY - R + 4, CY - R + 18), 4); d = smin(d, gota(x, y, CX + 20, 2.5f, CY - R + 2, CY - R + 12), 4);
    }
    return d;
  }
  static Col slimeCol(float nx, float ny, float nz, float y) {
    float k = sat1(nx * -.42f + ny * -.62f + nz * .66f); Col c = mixc(hex(0x4F7D14), hex(0xC6EF5E), k * 1.12f); c = mixc(c, hex(0xF4FFC9), sat1((k - .84f) * 5) * .45f); c = mixc(c, hex(0xB99BFF), sat1(ny + .1f) * (1 - nz) * .60f);
    auto gl = [](float h) { h = sat1(h); h *= h; h *= h; h *= h; h *= h; return h * h; }; const float a = gl(nx * -.52f + nz * .855f + ny * -.02f), b = gl(ny * -.62f + nz * .785f);
    return mixc(c, hex(0xFFFFFF), sat1(a * .85f * sat1((y - 9) / 6) + b * .62f));
  }
  void slime(RectF r) {
    g.setClip(r);
    g.shape(r.x, r.y, r.x + r.w, r.y + r.h, [](float, float) { return -9.f; }, [=](float x, float y) { float t = sat1(.5f - slimeD(x - 1.5f, y - 5) / 18); return Col{0, 0, 0, t * t * .62f}; });
    g.shape(r.x, r.y, r.x + r.w, r.y + r.h, [](float x, float y) { return slimeD(x, y); }, [=](float x, float y) {
      const float d = slimeD(x, y), q0 = .6f, gx = slimeD(x + q0, y) - slimeD(x - q0, y), gy = slimeD(x, y + q0) - slimeD(x, y - q0), l = len2(gx, gy) + 1e-6f, t = sat1(-d / 4.6f), q = 1 - t; return slimeCol(gx / l * q, gy / l * q, sqrtf(1 - q * q), y); });
    g.noClip();
  }
  void logo() {
    auto edgeY = [](float x) { static const float Q[][3] = {{25.2f, 2.9f, 10}, {36, 3.2f, 3}, {50.5f, 3.4f, 6}, {69.6f, 2.8f, 11.5f}, {77, 3, 1.5f}, {85.2f, 2.8f, 8.5f}}; float y = 31.6f + .8f * sinf(x * .37f); for (auto& q : Q) { const float u = (x - q[0]) / q[1]; y += q[2] * expf(-u * u * 1.4f); } return y; };
    g.textF(F_BOLD, 36, 22, 48, "K7da", [](float, float) { return hex(0x05030A, .75f); });
    const float a = g.textF(F_BOLD, 36, 21, 46, "K7da", [=](float x, float y) {
      const float t = y - edgeY(x); if (t > .5f) return mixc(hex(0xFFFFFF), hex(0xC4B5DB), (y - 28) / 19);
      const Col w = mixc(hex(0xF1FFBE), hex(0x9BD43A), sat1((y - 20) / 13)); return mixc(w, hex(0x55841B), sat1((t + 2.2f) / 2.4f) * .8f); });
    g.text(F_LIGHT, 30, 21 + a + 10, 46, P_WORD, hex(0xB99BFF));
  }
  void fondo() {
    g.px = bg; g.noClip(); unsigned rs = 7;
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
      const float x = (i + .5f) / s, y = (j + .5f) / s, t = sat1(len2((x - CX) * .8f, y - CY + 10) / 290); const Col c = mixc(hex(0x2A1D3D), hex(0x140D1D), t * (2 - t));
      rs = rs * 1664525u + 1013904223u; const float n = (rs >> 24) / 255.f * 1.2f - .6f; bg[(size_t)j * W + i] = 0xff000000u | (uint32_t)(c.r + n + .5f) << 16 | (uint32_t)(c.g + n + .5f) << 8 | (uint32_t)(c.b + n + .5f);
    }
    g.shadow({CX - R, CY - R + 6, 2 * R, 2 * R}, R, 16, hex(0x000000, .55f));
    g.disc(CX, CY, R, [](float, float y) { return mixc(hex(0xF6F1FC), hex(0x8D7BAA), (y - CY + R) / (2 * R)); });
    g.disc(CX, CY, R - 4.5f, [](float, float y) { return mixc(hex(0x4A3A61), hex(0xCDBFE2), (y - CY + R) / (2 * R)); });
    g.disc(CX, CY, R - 5.8f, [](float x, float y) { const float t = len2(x - CX, y - CY - 8) / R; return mixc(hex(0x1F1430), hex(0x09050F), t * t); });
    g.ring(CX, CY, TR, 4, hex(0xE9DCFF, .13f));
    slime({CX - 72, 64, 144, 92}); slime({0, 0, BW, 64}); logo();
    g.textF(F_BOLD, 15, 485, 421.5f, "@swaggkoda", [](float, float) { return hex(0x05030A, .7f); }, RIGHT);
    g.textF(F_BOLD, 15, 484, 420, "@swaggkoda", [](float x, float y) { return mixc(mixc(hex(0xD3C0FF), hex(0xC9F26B), (x - 398) / 74), hex(0xFFFFFF), sat1((414 - y) / 8) * .35f); }, RIGHT);
    g.px = fb;
  }

  // ---- texto centrado que baja de renglon cuando no cabe; devuelve cuantos renglones uso
  int parrafo(const char* t, FontId f, float size, float y, float alto, float ancho, Col c) {
    int n = 0; char l[200]; size_t m = 0;
    auto suelta = [&] { l[m] = 0; g.text(f, size, CX, y + n * alto, l, c, CENTER); n++; m = 0; };
    while (*t) {
      const char* p = t; while (*p && *p != ' ' && *p != '\n') p++; const size_t k = p - t, q = m;
      if (m + k + 2 >= sizeof l) { suelta(); continue; }
      if (m) l[m++] = ' '; memcpy(l + m, t, k); m += k; l[m] = 0;
      if (q && g.textW(f, size, l) > ancho) { m = q; suelta(); continue; }  // la palabra no cabe: pasa al siguiente
      t = p; if (*t == '\n') { suelta(); t++; } else while (*t == ' ') t++;
    }
    if (m) suelta(); return n;
  }
  void marcaFoco(RectF r, float rad) { if (teclado) g.rrectLine({r.x - 3, r.y - 3, r.w + 6, r.h + 6}, rad + 3, 2, hex(0xF3EDF9)); }
  void dibuja() {
    g.px = fb; g.noClip(); memcpy(fb, bg, (size_t)W * H * 4);
    const Col lima = hex(0xC9F26B), lila = hex(0xB99BFF), coral = hex(0xFF8A7A), c = mal() ? coral : quitando ? lila : lima;
    if (!mal() && avance > 0) {
      const float a = 6.2831853f * avance; g.arc(CX, CY, TR, 9, 0, a, hex(quitando ? 0xB99BFF : 0xC9F26B, .10f), hex(quitando ? 0xB99BFF : 0xC9F26B, .22f)); g.arc(CX, CY, TR, 4, 0, a, c, c);
    }
    if (st != TRABAJA && trazo > 0) {
      const float k = trazo; g.shadow({CX - 12, CY - 12, 24, 24}, 12, 26, Col{c.r, c.g, c.b, .22f * k});
      if (mal()) { g.line(CX, CY - 21, CX, CY - 21 + 25 * k, 7.5f, c); if (k > .9f) g.disc(CX, CY + 20, 4.6f, c); }
      else {  // palomita: baja y luego sube
        const float x0 = CX - 20, y0 = CY + 2, x1 = CX - 6, y1 = CY + 16, x2 = CX + 21, y2 = CY - 14, a = sat1(k / .35f), b = sat1((k - .35f) / .65f);
        g.line(x0, y0, x0 + (x1 - x0) * a, y0 + (y1 - y0) * a, 7.5f, c); if (b > 0) g.line(x1, y1, x1 + (x2 - x1) * b, y1 + (y2 - y1) * b, 7.5f, c);
      }
    }
    g.text(F_BOLD, 25, CX, 267, titulo(), hex(0xF3EDF9), CENTER); parrafo(cuerpo(), F_TEXT, 16, 296, 23, 460, hex(0xC3B5D3));
    if (const char* t = boton()) {
      const RectF r = botonR(); const bool h = hot == B_PRIMERO, d = h && down == B_PRIMERO; g.shadow({r.x + 4, r.y + 6, r.w - 8, r.h - 4}, 16, 10, hex(0x000000, .45f));
      g.rrectV(r, r.h / 2, hex(d ? 0xB9E25A : h ? 0xE6FFA6 : 0xDAF98F), hex(d ? 0x9CC83F : h ? 0xC3EA66 : 0xB4DD55)); g.text(F_BOLD, 17, CX, r.y + 24.9f, t, hex(0x1B2408), CENTER); if (foco == B_PRIMERO) marcaFoco(r, r.h / 2);
    }
    if (const char* t = enlace()) { const RectF r = enlaceR(); const bool h = hot == B_ENLACE; g.text(F_TEXT, 14.5f, r.x + 9, 420, t, hex(h ? 0xF3EDF9 : 0xA899BC)); if (h) g.hline(r.x + 9, r.x + r.w - 9, 423, hex(0xF3EDF9, .7f)); if (foco == B_ENLACE) marcaFoco({r.x + 3, r.y + 3, r.w - 6, r.h - 6}, 6); }
  }
};
