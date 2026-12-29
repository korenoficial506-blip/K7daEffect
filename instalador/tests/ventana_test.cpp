// Dibuja cada estado de la ventana a PNG y revisa que los textos quepan. Uso: ventana_test escala carpeta
#include <stdio.h>
#include <vector>
#include "../src/ventana.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"  // github.com/nothings/stb
int main(int c, char** a) {
  const float sc = c > 1 ? (float)atof(a[1]) : 1; Ventana v; v.resize((int)(Ventana::BW * sc + .5f), (int)(Ventana::BH * sc + .5f)); int mal = 0;
  static const char* N[] = {"trabaja", "instalado", "actualizado", "igual", "en_uso", "fallo", "quitado"};
  for (int st = 0; st < 7; st++) for (int q = 0; q < 2; q++) for (unsigned e : {5u, 112u, 1450u}) {
    if (e != 5 && st != FALLO) continue; if (q && st != EN_USO && st != FALLO && st != TRABAJA && st != QUITADO) continue; if (!q && st == QUITADO) continue;
    v.st = (Estado)st; v.quitando = q; v.err = e; v.avance = st ? 1.f : .62f; v.trazo = st ? 1.f : 0; v.dibuja();
    const float w = v.g.textW(F_BOLD, 25, v.titulo()); const int n = v.parrafo(v.cuerpo(), F_TEXT, 16, -500, 20, 460, hex(0)); if (w > 470) { mal++; printf("titulo ancho %.0f: %s\n", w, v.titulo()); } if (n > 2) { mal++; printf("%d renglones: %s\n", n, v.cuerpo()); }
    if (v.enlace()) { const RectF r = v.enlaceR(); if (r.x + r.w > 390) mal++; }
    char f[300]; snprintf(f, sizeof f, "%s/%s%s%s.png", c > 2 ? a[2] : ".", N[st], q ? "_q" : "", e == 5 ? "" : e == 112 ? "_disco" : "_otro"); std::vector<unsigned char> o((size_t)v.W * v.H * 3); for (int i = 0; i < v.W * v.H; i++) { o[3 * i] = v.fb[i] >> 16; o[3 * i + 1] = v.fb[i] >> 8; o[3 * i + 2] = v.fb[i]; } stbi_write_png(f, v.W, v.H, 3, o.data(), v.W * 3);
  }
  printf("textos: %d fallas\n", mal); return mal;
}
