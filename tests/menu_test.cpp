// Listas de Key, Scale, voces del doubler y tamaño: cada renglon elige lo suyo, y al cerrarlas la pantalla queda como estaba
#define main main_ui
#include "ui_test.cpp"
#undef main
static int bad = 0, okn = 0;
#define CHECK(c, ...) do { if (c) okn++; else { bad++; printf("FALLA  "); printf(__VA_ARGS__); puts(""); } } while (0)
struct M : H { int z = 0, ctx = -1; void setZoom(int p) override { z = p; } void menu(int i, float, float) override { ctx = i; } };
int main() {
  M h; h.loadPreset(0); Engine* e = new Engine; e->prepare(44100); e->uiOpen = true; Ui* u = new Ui(e, &h);
  auto at = [&](int m) { if (m == Ui::MN_ZOOM) { RectF r = u->zmR(); return RectF{r.x + r.w / 2, r.y + r.h / 2, 0, 0}; } RectF r = m <= Ui::MN_SCALE ? u->boxR(m - 1) : u->voiceR(m - 3); return RectF{r.x + r.w / 2, r.y + r.h / 2, 0, 0}; };
  auto tick = [&](int n) { while (n--) u->tick(); };
  auto press = [&](float x, float y) { u->move(x, y, 0); u->down(x, y, 0, 0); };
  auto click = [&](float x, float y) { press(x, y); u->release(); u->up(); };
  auto item = [&](int i) { RectF r = u->menuR(); return RectF{r.x + r.w / 2, r.y + 5 + i * Ui::MI + 11, 0, 0}; };
  for (int z : {75, 100, 150, 200}) {
    u->zoom = z; u->resize(Ui::BW * z / 100, Ui::BH * z / 100); tick(3);
    for (int m = 1; m <= 5; m++) {
      const RectF b = at(m); const int id = Ui::menuParam(m), n = m == 1 ? 12 : m == 2 ? 3 : m == 5 ? 8 : (int)IV_COUNT, on = m <= 2 ? P_TU_ON : P_DB_ON;
      for (int i = 0; i < n; i++) for (int way = 0; way < 2; way++) {
        h.loadPreset(0); h.z = 0; u->move(700, 690, 0); tick(2);
        if (way) { press(b.x, b.y); CHECK(u->menu == m, "apretar abre la lista %d", m); tick(1); u->move(b.x + 5, b.y + 9, 0); RectF q = item(i); u->move(q.x, q.y, 0); tick(1); u->release(); u->up(); }
        else { click(b.x, b.y); CHECK(u->menu == m, "clic abre la lista %d", m); tick(1); RectF q = item(i); click(q.x, q.y); }
        CHECK(!u->menu, "elegir cierra la lista %d", m); tick(1);
        if (id >= 0) { CHECK((int)u->P(id) == i, "lista %d renglon %d deja %d", m, i, (int)u->P(id)); CHECK(u->on(on), "elegir enciende el modulo"); if (m == 1) CHECK((int)u->P(P_TU_SCALE) == 2, "elegir nota en Chromatic pasa a Minor"); }
        else { int k; CHECK(h.z == Ui::zooms(k)[i], "tamaño %d", h.z); }
      }
      // la imagen vuelve exacta al cerrar (clic fuera, clic en el mismo boton, clic derecho) y nada cambia de valor
      h.loadPreset(0); h.v[P_TU_ON] = h.v[P_DB_ON] = 1; for (int way = 0; way < 3; way++) {
        u->move(700, 690, 0); u->toastT = 0; u->all = true; tick(3); std::vector<uint32_t> a(u->fb, u->fb + (size_t)u->W * u->H); double v[P_COUNT]; memcpy(v, h.v, sizeof v);
        click(b.x, b.y); tick(2); for (int i = 0; i < n; i++) { RectF q = item(i); u->move(q.x, q.y, 0); tick(1); } CHECK(memcmp(a.data(), u->fb, a.size() * 4) != 0, "la lista se ve");
        if (way == 0) { const Ui::Mod& k = u->md[Ui::MD_N - 1]; click(k.r.x + 22, k.r.y + 24); } else if (way == 1) click(b.x, b.y); else u->context(b.x, b.y);
        CHECK(!u->menu && !memcmp(v, h.v, sizeof v), "cerrar la lista %d (forma %d) no cambia nada", m, way); u->move(700, 690, 0); tick(3);
        size_t dif = 0; for (size_t i = 0; i < a.size(); i++) dif += a[i] != u->fb[i]; CHECK(!dif, "zoom %d lista %d forma %d: quedaron %zu pixeles distintos", z, m, way, dif); CHECK(!u->mu, "suelta la memoria al cerrar");
      }
    }
  }
  u->zoom = 100; u->resize(Ui::BW, Ui::BH); h.loadPreset(0); tick(2);
  // apretar el piano abre la lista debajo del puntero: un temblor del mouse no elige nada
  { RectF k = u->keysR(); for (int i = 0; i < 40; i++) { const float x = k.x + 4 + i * (k.w - 12) / 40, y = k.y + 6 + (i * 13) % 50; const double v = h.v[P_TU_KEY]; press(x, y); CHECK(u->menu == Ui::MN_KEY, "el piano abre la lista de notas"); tick(1); u->move(x + 2, y + 3, 0); u->release(); u->up(); CHECK(u->menu == Ui::MN_KEY && h.v[P_TU_KEY] == v, "un temblor no elige"); click(1100, 690); CHECK(!u->menu, "se cierra"); } }
  // de una lista a otra con un solo clic
  for (int a = 1; a <= 5; a++) for (int b = 1; b <= 5; b++) if (a != b) { RectF p = at(a), q = at(b); click(p.x, p.y); tick(1); RectF r = u->menuR(); if (r.has(q.x, q.y)) { click(1100, 690); tick(1); continue; } click(q.x, q.y); CHECK(u->menu == b, "de la lista %d a la %d", a, b); tick(1); click(1100, 690); tick(1); }
  // automatizacion con la lista abierta, rueda y clic derecho
  { RectF p = at(1); click(p.x, p.y); tick(2); std::vector<uint32_t> a(u->fb, u->fb + (size_t)u->W * u->H); h.v[P_TU_KEY] = toNorm(P_TU_KEY, 9); tick(1); RectF r = u->menuR(); const uint32_t c = u->fb[(int)(r.y + 5 + 9 * 23 + 11) * u->W + (int)(r.x + 15)]; CHECK((c >> 8 & 255) > 200, "el punto sigue a la automatizacion (%06x)", c & 0xFFFFFF); u->wheel(p.x, p.y, 1, 0); CHECK((int)u->P(P_TU_KEY) == 9, "con la lista abierta la rueda no hace nada"); click(p.x, p.y);
    u->wheel(p.x, p.y, 1, 0); CHECK((int)u->P(P_TU_KEY) == 10, "la rueda sobre Key sube medio tono"); u->context(p.x, p.y); CHECK(h.ctx == P_TU_KEY, "clic derecho: menu de Key"); p = at(2); u->context(p.x, p.y); CHECK(h.ctx == P_TU_SCALE, "clic derecho: menu de Scale"); }
  // flechas de las voces siguen igual
  { h.loadPreset(0); RectF c = u->voiceR(0); click(c.x + c.w - 8, c.y + c.h / 2); CHECK((int)u->P(P_DB_V1) == 7 && !u->menu, "flecha derecha de la voz 1"); click(c.x + 8, c.y + c.h / 2); CHECK((int)u->P(P_DB_V1) == 6, "flecha izquierda de la voz 1"); }
  printf("listas: %d bien, %d fallas\n", okn, bad); delete u; delete e; return bad;
}
