// K7da Effect - interfaz. Independiente de la plataforma: dibuja en un framebuffer
// y solo repinta las zonas que cambian.
#pragma once
#include <stdio.h>
#include "dsp.h"
#include "gfx.h"

struct UiHost {
  virtual double get(int id) = 0;
  virtual void begin(int id) = 0;
  virtual void perform(int id, double v) = 0;
  virtual void end(int id) = 0;
  virtual void menu(int id, float x, float y) = 0;       // clic derecho sobre un control
  virtual void editValue(int id, RectF where) = 0;       // escribir el valor con el teclado
  virtual void setZoom(int pct) = 0;
  virtual const char* presetName() = 0;
  virtual int presetIndex() = 0;                         // -1 si es un preset del usuario
  virtual bool modified() = 0;
  virtual void loadPreset(int k) = 0;
  virtual void refreshUser() = 0;                        // vuelve a leer la carpeta de presets propios
  virtual int userCount() = 0;
  virtual const char* userName(int i) = 0;
  virtual void loadUser(int i) = 0;
  virtual int savePreset() = 0;                          // 1 guardado, 0 cancelado, -1 error
  virtual void snapshot() = 0;                           // recuerda los ajustes al abrir los presets...
  virtual void revert() = 0;                             // ...y vuelve a ellos
  virtual bool canRevert() = 0;
  virtual void openFolder() = 0;
  virtual int abIndex() = 0;
  virtual void abSwitch() = 0;
  virtual void abCopy() = 0;
};

namespace pal {
static const Col ink = hex(0x150E1E), top = hex(0x21172E), glass = hex(0x0F0917), glass2 = hex(0x181024), grid = hex(0xB99BFF, .07f), edge = hex(0xE9DCFF, .09f),
  hi = hex(0xF3EDF9), mid = hex(0xB8A9C9), dim = hex(0x85759A), lilac = hex(0xB99BFF), lilac2 = hex(0x8560E6), lime = hex(0xC9F26B), hot = hex(0xFF8A7A), track = hex(0xE9DCFF, .13f), dark = hex(0x1A0F2B), well = hex(0x0D0814, .62f);
}

static inline const char* helpOf(int id) {
  switch (id) {
    case P_IN: return "Input: volumen de entrada. Lo mejor es que tu voz llegue a la zona verde del medidor. Auto lo hace por ti.";
    case P_OUT: return "Output: volumen final, después de todos los efectos.";
    case P_BYPASS: return "Bypass: escucha el sonido original. En Bypass el plugin casi no gasta CPU.";
    case P_TU_ON: return "Tune: corrige tu voz a la nota, también mientras grabas. Es lo primero de la cadena.";
    case P_TU_SPEED: return "Retune Speed: qué tan rápido llega a la nota. En 0 es el efecto duro de trap; entre 20 y 50 suena natural.";
    case P_TU_HUMAN: return "Humanize: en las notas largas deja pasar tu vibrato natural, sin perder el centro de la nota.";
    case P_TU_KEY: return "Key: la nota principal de tu beat. Haz clic y elígela. Si no la sabes, canta un rato y toca Auto.";
    case P_TU_SCALE: return "Scale: con Major o Minor solo te lleva a las notas de tu tonalidad. Con Chromatic, a la nota más cercana.";
    case P_DB_ON: return "Doubler: dos voces extra hechas con tu propia voz. Clic para encender o apagar.";
    case P_DB_MIX: return "Mix: volumen de las voces extra. Tu voz principal no cambia.";
    case P_DB_DETUNE: return "Detune: cuánto se despega cada voz en afinación y tiempo. Alto suena a varias personas.";
    case P_DB_WIDTH: return "Width: abre la voz 1 a la izquierda y la voz 2 a la derecha.";
    case P_DB_V1: case P_DB_V2: return "Doble: tu misma nota.  3ra, 5ta, 8va: armonías que siguen la tonalidad del Tune, hacia arriba (+) o hacia abajo (-).";
    case P_GA_THR: return "Threshold: por debajo de este nivel el gate se cierra y calla el ruido. Prueba el botón Auto.";
    case P_GA_RANGE: return "Range: cuánto baja el sonido al cerrarse. Mute es silencio total; -20 dB suena más natural.";
    case P_GA_LOW: return "Filter: el detector ignora lo que esté por debajo (zumbidos, golpes de micro). No cambia el sonido.";
    case P_GA_ATT: return "Attack: qué tan rápido abre. Corto conserva el golpe de cada palabra.";
    case P_GA_HOLD: return "Hold: cuánto espera antes de cerrarse. Más largo evita cortes entre sílabas.";
    case P_GA_REL: return "Release: qué tan suave se cierra. Más largo respeta los finales de frase.";
    case P_CO_THR: return "Threshold: nivel desde el que empieza a comprimir. En voz busca entre 3 y 8 dB de GR.";
    case P_CO_RATIO: return "Ratio: cuánto aprieta. 2:1 es suave, 4:1 es voz pop, 8:1 o más es agresivo.";
    case P_CO_GAIN: return "Makeup: volumen extra después de comprimir. Se suma al Auto gain.";
    case P_CO_ATT: return "Attack: tiempo en reaccionar. Corto controla picos; largo deja pasar el golpe.";
    case P_CO_REL: return "Release: tiempo en soltar. Corto suena enérgico; largo suena más parejo.";
    case P_CO_KNEE: return "Knee: qué tan gradual entra la compresión. Alto es más transparente.";
    case P_CO_MIX: return "Mix: mezcla con el sonido sin comprimir (compresión paralela).";
    case P_CO_MODE: return "Clean: limpio y preciso.  Opto: suave y musical para voz.  FET: rápido, con carácter y mordida.";
    case P_CO_AUTO: return "Auto gain: recupera solo el volumen que quita la compresión.";
    case P_SA_DRIVE: return "Drive: cuánta saturación. El volumen se compensa solo para que compares el color, no la fuerza.";
    case P_SA_TONE: return "Tone: a la izquierda más oscuro, a la derecha más brillante.";
    case P_SA_MIX: return "Mix: mezcla con el sonido limpio.";
    case P_SA_TYPE: return "Tape: cálido, redondea agudos.  Tube: armónicos pares, da cuerpo.  Edge: duro y agresivo.";
    case P_AI_AIR: return "Air: brillo por encima de 10 kHz que se modera solo cuando ya hay demasiado.";
    case P_AI_PRES: return "Presence: acerca la voz (alrededor de 4 kHz).";
    case P_AI_DEESS: return "De-ess: baja las \"eses\" molestas sin apagar el resto. En batería déjalo en 0.";
    case P_DE_TIME: case P_DE_DIV: return "Time: separación de las repeticiones. Con Sync sigue el tempo del proyecto.";
    case P_DE_FB: return "Feedback: cuántas veces se repite.";
    case P_DE_TONE: return "Tone: brillo de las repeticiones; cada una sale más oscura que la anterior.";
    case P_DE_LOW: return "Low Cut: quita graves a las repeticiones para que no ensucien.";
    case P_DE_DUCK: return "Duck: baja el delay mientras suena la voz y lo deja oír en los huecos.";
    case P_DE_WIDTH: return "Width: apertura estéreo. También ensancha voces mono.";
    case P_DE_MIX: return "Mix: cantidad de delay.";
    case P_DE_SYNC: return "Sync: amarra el tiempo al tempo de FL Studio.";
    case P_DE_PING: return "Ping-pong: las repeticiones saltan de izquierda a derecha.";
    case P_DE_TAPE: return "Tape: delay de cinta, con ondulación de tono, calidez y repeticiones que se oscurecen.";
    case P_RE_DECAY: return "Decay: cuánto dura la cola, en segundos.";
    case P_RE_SIZE: return "Size: tamaño del espacio.";
    case P_RE_PRE: return "Pre-delay: separa la voz de la reverb para que se entienda la letra.";
    case P_RE_DAMP: return "Damp: qué tan rápido se apagan los agudos de la cola. Alto es más oscuro.";
    case P_RE_LOW: return "Low Cut: quita graves a la reverb. En voz, entre 200 y 300 Hz limpia mucho.";
    case P_RE_WIDTH: return "Width: apertura estéreo de la reverb.";
    case P_RE_MIX: return "Mix: cantidad de reverb.";
    case P_RE_TYPE: return "Room: cuarto corto y cercano.  Plate: placa densa y brillante, clásica de voz.  Hall: sala grande y profunda.";
    case P_RE_DUCK: return "Duck: la reverb se aparta mientras cantas y florece en los silencios.";
    case P_GA_ON: return "Gate: calla el ruido de fondo cuando no estás cantando.";
    case P_CO_ON: return "Compressor: empareja el volumen. Clic para encender o apagar.";
    case P_SA_ON: return "Saturation: armónicos que dan calidez y presencia. Clic para encender o apagar.";
    case P_AI_ON: return "Air: brillo y control de eses. Clic para encender o apagar.";
    case P_DE_ON: return "Delay: repeticiones. Clic para encender o apagar.";
    case P_RE_ON: return "Reverb: espacio. Clic para encender o apagar.";
    case P_EQ_ON: return "EQ: clic para encender o apagar.";
  }
  return "";
}

struct Ui {
  enum { BW = 1360, BH = 704 };
  enum View { V_EQ, V_DYN, V_NOTE, V_PRE };
  enum { MD_TU, MD_GA, MD_CO, MD_SA, MD_AI, MD_DB, MD_DE, MD_RE, MD_N };
  Engine* e; UiHost* host; Fonts fonts; Gfx g;
  uint32_t *fb = 0, *bg = 0; int W = 0, H = 0; float s = 1; int zoom = 100;
  enum { MAXD = 128 };
  RectI dirty[MAXD]; int nd = 0;

  struct Knob { int id; float cx, cy, r; bool hero; int on; float ly; const char* label; double shown; bool shownOn, shownHot; int shownId; };
  Knob kn[44]; int nk = 0;
  struct Mod { const char* title; int on; RectF r; bool shown, hot; };
  Mod md[MD_N];
  struct Btn { int id, val; RectF r; const char* t; int on; int state; };
  Btn bt[24]; int nb = 0;

  // ---- interaccion
  enum { H_NONE, H_KNOB, H_VALUE, H_NODE, H_POWER, H_EQPOWER, H_TAB, H_BTN, H_AUTO, H_IAUTO, H_PREV, H_NEXT, H_PRESET, H_ZOOM, H_MITEM, H_BYPASS, H_ITEM, H_UITEM, H_SAVE, H_FOLDER, H_CLOSE, H_INIT, H_BACK, H_AB, H_COPY, H_GLINE, H_CLINE, H_PEAK, H_BOX, H_KAUTO, H_VOICE, H_DISPLAY };
  struct Hit { int k, i; bool operator!=(const Hit& o) const { return k != o.k || i != o.i; } bool is(int a, int b) const { return k == a && i == b; } };
  Hit hot = {0, 0}, drag = {0, 0};
  int dA = -1, dB = -1; double dragV = 0, dragV2 = 0; float lx = 0, ly = 0;
  int sel = -1, uScroll = 0;
  enum { MN_NONE, MN_KEY, MN_SCALE, MN_V1, MN_V2, MN_ZOOM };
  int menu = MN_NONE; bool menuShown = false, pressed = false, slid = false; uint32_t* mu = 0; int shown = 0, muKey = -1; RectI mz = {0, 0, 0, 0};  // lista abierta, lo que tapa y su dibujo ya hecho
  View view = V_EQ, back = V_EQ;
  char toast[128] = {}; int toastT = 0; char note[24] = {};
  bool all = true, headDirty = true, dispDirty = true, helpDirty = true;

  // ---- pantalla
  const RectF inC = {20, 62, 52, 310}, outC = {1288, 62, 52, 310}, tuneR = {82, 62, 300, 310}, gateR = {392, 62, 222, 310}, dsp = {624, 62, 654, 310}, plot = {625, 98, 652, 250}, deck = {20, 382, 1320, 276};
  static constexpr float INX = 46, OUTX = 1314;
  double eqShown[18]; float *cy = 0, *sp = 0, *spy = 0, *aux = 0, *kLo = 0, *tmp = 0; int nc = 0; bool specLive = false, dynLive = false, noteLive = false; unsigned lastW = 0, lastH = 0, lastN = 0;
  float noteMid = 62, noteIn = 0, noteOut = 0; int noteNow = -1, noteHold = 0, gaugeKey = -1, keysKey = -1, voiceKey[2] = {-1, -1}, notesKey = -1;
  float re[4096], im[4096], win[4096], tw[4096], mag[2050];
  // ---- medidores
  float lv[2][2] = {{0, 0}, {0, 0}}, hold[2][2] = {{0, 0}, {0, 0}}, peak[2] = {0, 0}, fGr = 0, fDs = 0, shownGr = -1, shownDs = -1, shownPk[2] = {-1, -1}; int barPx[8]; double shownThr = -1; int gateState = -1, cpuShown = -1; float cpu = 0; int cpuT = 0; int msShown = -1;

  Ui(Engine* en, UiHost* h) : e(en), host(h) {
    g.fonts = &fonts;
    for (int i = 0; i < 4096; i++) win[i] = 0.5f - 0.5f * cosf(2 * (float)PI * i / 4096);
    for (int i = 0; i < 2048; i++) { tw[2 * i] = cosf(-2 * (float)PI * i / 4096); tw[2 * i + 1] = sinf(-2 * (float)PI * i / 4096); }
    for (auto& b : barPx) b = -1;
    for (auto& v : eqShown) v = -1;
    layout();
  }
  ~Ui() { free(mu); free(kb); free(tmp2); free(tmp); free(fb); free(bg); free(cy); free(sp); free(spy); free(aux); free(kLo); }
  Ui(const Ui&) = delete;

  void add(int id, float x, float y, float r, bool hero, int on, float ly) { kn[nk++] = {id, x, y, r, hero, on, ly, kParams[id].label, -1, false, false, -1}; }
  void layout() {
    add(P_IN, INX, 314, 17, false, -1, 351); add(P_OUT, OUTX, 314, 17, false, -1, 351);
    // Tune: dos perillas y nada mas; Key y Scale se eligen de una lista y el piano muestra la nota
    md[MD_TU] = {"Tune", P_TU_ON, tuneR, false, false};
    add(P_TU_SPEED, tuneR.x + 54, tuneR.y + 101, 29, true, P_TU_ON, tuneR.y + 150); add(P_TU_HUMAN, tuneR.x + 246, tuneR.y + 101, 29, true, P_TU_ON, tuneR.y + 150);
    md[MD_GA] = {"Gate", P_GA_ON, gateR, false, false};
    float gx = gateR.x + 11, gt = gateR.y;
    add(P_GA_THR, gx + 50, gt + 94, 29, true, P_GA_ON, gt + 143);
    add(P_GA_RANGE, gx + 125, gt + 106, 17, false, P_GA_ON, gt + 143); add(P_GA_LOW, gx + 175, gt + 106, 17, false, P_GA_ON, gt + 143);
    add(P_GA_ATT, gx + 33, gt + 199, 17, false, P_GA_ON, gt + 234); add(P_GA_HOLD, gx + 100, gt + 199, 17, false, P_GA_ON, gt + 234); add(P_GA_REL, gx + 167, gt + 199, 17, false, P_GA_ON, gt + 234);

    static const struct { const char* t; int on, cols, hero; int top[2]; int bot[4]; } M[6] = {
      {"Compressor", P_CO_ON, 4, P_CO_THR, {P_CO_RATIO, P_CO_GAIN}, {P_CO_ATT, P_CO_REL, P_CO_KNEE, P_CO_MIX}},
      {"Saturation", P_SA_ON, 2, P_SA_DRIVE, {-1, -1}, {P_SA_TONE, P_SA_MIX, -1, -1}},
      {"Air", P_AI_ON, 2, P_AI_AIR, {-1, -1}, {P_AI_PRES, P_AI_DEESS, -1, -1}},
      {"Doubler", P_DB_ON, 3, P_DB_MIX, {P_DB_DETUNE, P_DB_WIDTH}, {-1, -1, -1, -1}},
      {"Delay", P_DE_ON, 4, P_DE_TIME, {P_DE_FB, P_DE_TONE}, {P_DE_LOW, P_DE_DUCK, P_DE_WIDTH, P_DE_MIX}},
      {"Reverb", P_RE_ON, 4, P_RE_DECAY, {P_RE_SIZE, P_RE_PRE}, {P_RE_DAMP, P_RE_LOW, P_RE_WIDTH, P_RE_MIX}}};
    const float C = 60, PAD = 15; float x = deck.x, t = deck.y;
    for (int m = 0; m < 6; m++) {
      float w = M[m].cols * C + 2 * PAD, x0 = x + PAD; const bool db = m == 3;
      md[m + 2] = {M[m].t, M[m].on, {x, t, w, deck.h}, false, false};
      add(M[m].hero, x0 + (db ? 42 : C), t + 90, db ? 27 : 30, true, M[m].on, t + 139);
      for (int i = 0; i < 2; i++) if (M[m].top[i] >= 0) add(M[m].top[i], db ? x0 + 109 + 49 * i : x0 + C * (2.5f + i), t + 102, db ? 17 : 18, false, M[m].on, t + 139);
      for (int i = 0; i < 4; i++) if (M[m].bot[i] >= 0) add(M[m].bot[i], x0 + C * (0.5f + i), t + 187, 18, false, M[m].on, t + 223);
      x += w;
    }
    float by = t + 245;
    auto seg = [&](int m, int id, const char* const* names, float w) { float x0 = md[m].r.x + PAD; for (int i = 0; i < 3; i++) bt[nb++] = {id, i, {x0 + w * i, by, w, 21}, names[i], md[m].on, -1}; };
    auto pill = [&](int m, int id, const char* t2, float dx, float w) { bt[nb++] = {id, -1, {md[m].r.x + PAD + dx, by, w, 21}, t2, md[m].on, -1}; };
    seg(MD_CO, P_CO_MODE, kCompModes, 54); pill(MD_CO, P_CO_AUTO, "Auto gain", 168, 72);
    seg(MD_SA, P_SA_TYPE, kSatTypes, 40);
    pill(MD_DE, P_DE_SYNC, "Sync", 0, 72); pill(MD_DE, P_DE_PING, "Ping-pong", 78, 84); pill(MD_DE, P_DE_TAPE, "Tape", 168, 72);
    seg(MD_RE, P_RE_TYPE, kRevTypes, 54); pill(MD_RE, P_RE_DUCK, "Duck", 168, 72);
  }
  RectF kautoR() const { return {tuneR.x + tuneR.w - 72, tuneR.y + 14, 58, 21}; }
  // piano de una octava: teclas blancas C D E F G A B y negras encima
  RectF boxR(int i) const { return i ? RectF{tuneR.x + 127, tuneR.y + 182, 158, 32} : RectF{tuneR.x + 15, tuneR.y + 182, 104, 32}; }
  RectF keysR() const { return {tuneR.x + 14, tuneR.y + 229, 272, 64}; }
  static bool black(int k) { return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
  RectF keyR(int k) const {
    static const char Wh[] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6}; const RectF r = keysR(); const float w = r.w / 7;
    return black(k) ? RectF{r.x + (Wh[k] + 1) * w - 12.5f, r.y, 25, 39} : RectF{r.x + Wh[k] * w + 1, r.y, w - 2, r.h};
  }
  RectF voiceR(int v) const { const RectF& r = md[MD_DB].r; return {r.x + 15 + v * 94.f, r.y + 162, 86, 104}; }
  RectF iautoR() const { return {INX - 22, 357, 44, 18}; }
  RectF autoR() const { return {gateR.x + 14, gateR.y + 270, 70, 21}; }
  int kid(const Knob& k) { return k.id == P_DE_TIME && host->get(P_DE_SYNC) >= 0.5 ? (int)P_DE_DIV : k.id; }
  bool on(int id) { return host->get(id) >= .5; }
  double P(int id) { return toPlain(id, host->get(id)); }

  // ---------------------------------------------------------- superficie
  bool resize(int w, int h) {
    if (w == W && h == H && fb) return true;
    int n = (int)(plot.w * w / BW);
    uint32_t *f2 = (uint32_t*)malloc((size_t)w * h * 4), *b2 = (uint32_t*)malloc((size_t)w * h * 4);
    float* a[6]; bool ok = f2 && b2; for (auto& p : a) { p = (float*)calloc(n + 2, sizeof(float)); ok = ok && p; }
    if (!ok) { free(f2); free(b2); for (auto p : a) free(p); return false; }
    free(fb); free(bg); free(cy); free(sp); free(spy); free(aux); free(kLo); free(tmp);
    fb = f2; bg = b2; cy = a[0]; sp = a[1]; spy = a[2]; aux = a[3]; kLo = a[4]; tmp = a[5];
    W = w; H = h; s = (float)w / BW; nc = n;
    for (int i = 0; i < nc; i++) sp[i] = -120;
    for (int i = 0; i <= nc; i++) kLo[i] = (float)(20 * pow(1000, (double)i / nc));
    fonts.clear(); kbKey = -1; menu = MN_NONE; menuShown = false; free(mu); mu = 0; g.W = W; g.H = H; g.s = s; g.noClip(); all = true;
    drawBg();
    return true;
  }
  void mark(RectF r) {
    RectI q = {(int)floorf(r.x * s), (int)floorf(r.y * s), (int)ceilf((r.x + r.w) * s), (int)ceilf((r.y + r.h) * s)};
    if (q.x0 < 0) q.x0 = 0; if (q.y0 < 0) q.y0 = 0; if (q.x1 > W) q.x1 = W; if (q.y1 > H) q.y1 = H;
    if (nd < MAXD) dirty[nd++] = q; else { dirty[0] = {0, 0, W, H}; nd = 1; }
  }
  void restore(RectF r) { g.setClip(r); if (g.clip.x1 > g.clip.x0) for (int j = g.clip.y0; j < g.clip.y1; j++) memcpy(fb + (size_t)j * W + g.clip.x0, bg + (size_t)j * W + g.clip.x0, (size_t)(g.clip.x1 - g.clip.x0) * 4); mark(r); }

  static float ang(double n) { return (float)((-0.75 + 1.5 * n) * PI); }
  static float fx(double f) { return (float)(log(f / 20) / log(1000.0)); }
  float px(double f) const { return plot.x + fx(f) * plot.w; }
  float py(double dB) const { return plot.y + plot.h * 0.5f - (float)dB / 21 * plot.h * 0.5f; }
  float dy(double dB) const { return plot.y + (3 - (float)dB) / 75 * plot.h; }              // eje vertical de Dynamics: +3 a -72 dB
  double dyInv(float y) const { return 3 - (y - plot.y) / plot.h * 75; }
  // escala de los medidores, 0..1
  static float mt(float dB) {
    static const float X[] = {-80, -60, -36, -18, 0, 6}, Y[] = {0, .10f, .34f, .64f, .92f, 1};
    if (dB <= X[0]) return 0;
    for (int i = 1; i < 6; i++) if (dB < X[i]) return Y[i - 1] + (Y[i] - Y[i - 1]) * (dB - X[i - 1]) / (X[i] - X[i - 1]);
    return 1;
  }
  static float mtInv(float v) {
    static const float X[] = {-80, -60, -36, -18, 0, 6}, Y[] = {0, .10f, .34f, .64f, .92f, 1};
    if (v <= 0) return -80;
    for (int i = 1; i < 6; i++) if (v < Y[i]) return X[i - 1] + (X[i] - X[i - 1]) * (v - Y[i - 1]) / (Y[i] - Y[i - 1]);
    return 6;
  }
  static float lin2dB(float v) { return v > 1e-6f ? 6.0205999f * flog2(v) : -120; }
  static constexpr float MY = 86, MH = 174;  // medidores verticales

  void plate(RectF r) {
    using namespace pal;
    g.shadow({r.x, r.y + 4, r.w, r.h}, 12, 12, hex(0x000000, .30f));
    g.rrectV(r, 12, hex(0x2E213F), hex(0x1D142A));
    g.rrectLine(r, 12, 1, edge);
    g.hline(r.x + 12, r.x + r.w - 12, r.y + .6f / s, hex(0xFFFFFF, .07f));
  }
  void drawBg() {
    using namespace pal;
    g.px = bg; g.noClip();
    unsigned rs = 7;
    for (int j = 0; j < H; j++) {  // fondo con grano minimo: evita bandas en el degradado
      Col c = mixc(top, ink, (float)j / H * 1.15f);
      for (int i = 0; i < W; i++) { rs = rs * 1664525u + 1013904223u; float n = (rs >> 24) / 255.f * 1.2f - 0.6f; bg[(size_t)j * W + i] = 0xff000000u | (uint32_t)(c.r + n + .5f) << 16 | (uint32_t)(c.g + n + .5f) << 8 | (uint32_t)(c.b + n + .5f); }
    }
    // pantalla
    g.shadow({dsp.x, dsp.y + 3, dsp.w, dsp.h}, 11, 10, hex(0x000000, .35f));
    g.rrectV(dsp, 11, glass, glass2);
    g.rrectLine(dsp, 11, 1, edge);
    // medidores
    for (int k = 0; k < 2; k++) {
      float x = k ? OUTX : INX; g.text(F_TEXT, 12.5f, x, 77, k ? "Out" : "In", mid, CENTER);
      for (int c = 0; c < 2; c++) g.rrect({x - 9 + c * 10, MY, 8, MH}, 3, glass);
      static const int T[] = {0, -12, -24, -48};
      if (!k) { const float a = MY + MH - mt(-6) * MH, b = MY + MH - mt(-18) * MH; g.rrect({x - 13.2f, a, 1.8f, b - a}, .9f, hex(0xC9F26B, .75f)); }  // hasta aqui deberia llegar tu voz
      for (int d : T) { float y = MY + MH - mt((float)d) * MH; char t[8]; snprintf(t, 8, "%d", d); g.text(F_TEXT, 10, k ? x + 14 : x - 14, y + 3.4f, t, dim, k ? LEFT : RIGHT); }
    }
    plate(tuneR); plate(gateR); plate(deck);
    for (int m = MD_GA; m < MD_N; m++) motif(m);
    for (int m = MD_CO + 1; m < MD_N; m++) { float x = md[m].r.x; g.vline(x, deck.y + 14, deck.y + deck.h - 14, hex(0x0B0611, .55f)); g.vline(x + 1 / s, deck.y + 14, deck.y + deck.h - 14, hex(0xE9DCFF, .06f)); }
    for (int i = 0; i < nk; i++) knobBody(kn[i]);
    { const float cx = tuneR.x + 150, cy = tuneR.y + 101, r = 43; g.arc(cx, cy, r, 2, -GA, GA, track, track); for (int k = -5; k <= 5; k++) if (k) { const float a = GA * k / 5, sn = sinf(a), cs = -cosf(a); g.line(cx + sn * (r - 4), cy + cs * (r - 4), cx + sn * (r - 8), cy + cs * (r - 8), 1.2f, hex(0xE9DCFF, .22f)); } }
    for (int i = 0; i < nb; i++) if (bt[i].val == 0) { RectF r = bt[i].r; g.rrect({r.x, r.y, r.w * 3, r.h}, r.h / 2, hex(0x0D0814, .7f)); }
    header();
    // firma
    g.textF(F_BOLD, 16, 1341, 690.5f, "@swaggkoda", [](float, float) { return hex(0x05030A, .7f); }, RIGHT);
    g.textF(F_BOLD, 16, 1340, 689, "@swaggkoda", [=](float x, float y) { return mixc(mixc(hex(0xD3C0FF), lime, (x - 1248) / 78), hex(0xFFFFFF), sat1((682 - y) / 8) * .35f); }, RIGHT);
    g.px = fb;
  }

  // ---- slime: una sola masa brillante, con uniones suaves y luz propia
  static float smin(float a, float b, float k) { float h = sat1(.5f + .5f * (b - a) / k); return b + (a - b) * h - k * h * (1 - h); }
  static float slimeD(float x, float y) {
    static const float D[][3] = {{14, 4.2f, 19}, {62, 3.4f, 13}, {118, 4, 14}, {176, 3.6f, 17}, {212, 6.2f, 45}, {232, 3.6f, 23}, {268, 4.6f, 30}, {334, 6.8f, 53}, {357, 4.2f, 28}, {404, 3.8f, 21}, {458, 5.6f, 39}, {480, 3.4f, 20}, {548, 3.6f, 11.5f}, {640, 4, 12.5f}, {742, 3.8f, 11.5f},
      {852, 4.4f, 27}, {884, 6, 43}, {905, 3.6f, 22}, {962, 4.4f, 30}, {1012, 6.4f, 49}, {1034, 3.8f, 24}, {1106, 3.6f, 12.5f}, {1212, 4, 12}, {1300, 4, 13}, {1348, 4.6f, 26}};
    float d = y - (6.4f + 1.5f * sinf(x * .021f) + 1.1f * sinf(x * .049f + 1.7f));
    for (auto& q : D) { const float dx = x - q[0]; if (fabsf(dx) > 34) continue; const float cy = q[2] - q[1], t = sat1(y / cy), c = y < cy ? fabsf(dx) - q[1] * (.56f + .44f * t * t * t) : len2(dx, y - cy) - q[1]; d = smin(d, c, 9); }
    return smin(d, len2(x - 334, y - 0) + 40, 1);
  }
  static Col slimeCol(float nx, float ny, float nz, float y) {  // normal de la superficie; luz de arriba a la izquierda, reflejo violeta por debajo
    const float df = nx * -.42f + ny * -.62f + nz * .66f; float k = sat1(df);
    Col c = mixc(hex(0x4F7D14), hex(0xC6EF5E), k * 1.12f); c = mixc(c, hex(0xF4FFC9), sat1((k - .84f) * 5) * .45f);
    c = mixc(c, hex(0xB99BFF), sat1(ny + .1f) * (1 - nz) * .60f);
    auto gl = [](float h) { h = sat1(h); h *= h; h *= h; h *= h; h *= h; return h * h; };  // brillo de liquido
    const float a = gl(nx * -.52f + nz * .855f + ny * -.02f), b = gl(ny * -.62f + nz * .785f);
    return mixc(c, hex(0xFFFFFF), sat1(a * .85f * sat1((y - 9) / 6) + b * .62f));
  }
  void header() {
    using namespace pal;
    g.shape(0, 0, BW, 60, [](float, float) { return -9.f; }, [=](float x, float y) { float t = sat1(.5f - slimeD(x - 1.5f, y - 5) / 18); return Col{0, 0, 0, t * t * .62f}; });
    g.shape(0, 0, BW, 57, [](float x, float y) { return slimeD(x, y); }, [=](float x, float y) {
      const float d = slimeD(x, y), e = .6f, gx = slimeD(x + e, y) - slimeD(x - e, y), gy = slimeD(x, y + e) - slimeD(x, y - e), l = len2(gx, gy) + 1e-6f, t = sat1(-d / 4.6f), q = 1 - t;
      return slimeCol(gx / l * q, gy / l * q, sqrtf(1 - q * q), y); });
    // K7da: letras de perla con una capa de slime que escurre por los trazos
    auto edgeY = [](float x) { static const float Q[][3] = {{25.2f, 2.9f, 10}, {36, 3.2f, 3}, {50.5f, 3.4f, 6}, {69.6f, 2.8f, 11.5f}, {77, 3, 1.5f}, {85.2f, 2.8f, 8.5f}}; float y = 31.6f + .8f * sinf(x * .37f); for (auto& q : Q) { const float u = (x - q[0]) / q[1]; y += q[2] * expf(-u * u * 1.4f); } return y; };
    g.textF(F_BOLD, 36, 21 + 1, 46 + 2, "K7da", [](float, float) { return hex(0x05030A, .75f); });
    const float a = g.textF(F_BOLD, 36, 21, 46, "K7da", [=](float x, float y) {
      const float t = y - edgeY(x); if (t > .5f) return mixc(hex(0xFFFFFF), hex(0xC4B5DB), (y - 28) / 19);
      const Col w = mixc(hex(0xF1FFBE), hex(0x9BD43A), sat1((y - 20) / 13)); return mixc(w, hex(0x55841B), sat1((t + 2.2f) / 2.4f) * .8f); });
    g.text(F_LIGHT, 30, 21 + a + 10, 46, "Effect", lilac);
  }

  // ---- un dibujo propio detras de cada efecto: cuenta lo que hace
  void star(float x, float y, float r, Col c) { g.shape(x - r, y - r, x + r, y + r, [=](float a, float b) { const float u = fabsf(a - x) / r, v = fabsf(b - y) / r; return (sqrtf(u) + sqrtf(v) - 1) * r * .42f; }, [=](float, float) { return c; }); }
  void motif(int m) {
    const RectF r = md[m].r; g.setClip({r.x + 1, r.y + 1, r.w - 2, r.h - 2}); const float cx = r.x + 75, cy = r.y + 90;
    unsigned q = 77 + m; auto rnd = [&] { q = q * 1664525u + 1013904223u; return (q >> 8) / 16777216.f; };
    switch (m) {
      case MD_GA:  // voz que pasa y ruido que se queda abajo
        for (int i = 0; i < 43; i++) { const float x = r.x + 10 + i * 4.75f, v = sinf(i * .30f + .4f), h = v > .1f ? 3 + 11 * v * (.5f + .5f * rnd()) : 1.5f; g.rrect({x, r.y + 305 - h, 2.4f, h}, 1.2f, v > .1f ? hex(0xC9F26B, .30f) : hex(0xB99BFF, .30f)); } break;
      case MD_CO:  // la onda entra grande y sale pareja
        for (int i = 0; i < 52; i++) { const float x = r.x + 10 + i * 4.95f, t = i / 51.f, w = fabsf(sinf(i * .9f)) * (.45f + .55f * rnd()), k = t < .5f ? w * 58 : 20 + w * 9; g.rrect({x, r.y + 138 - k, 2.6f, 2 * k}, 1.3f, hex(t < .5f ? 0xB99BFF : 0xC9F26B, .075f)); } break;
      case MD_SA:  // de onda suave a onda recortada, de arriba a abajo
        for (int k = 0; k < 8; k++) { const float y = r.y + 54 + k * 27; const int n = (int)(r.w * s); float* v = kLo2(n); for (int i = 0; i < n; i++) { float u = sinf(i / s * .118f + k * .5f) * (1 + k * .75f); v[i] = y - 9 * tanhf(u) / tanhf(1 + k * .75f); } g.curve(v, n, (int)(r.x * s), 1.5f, mixc(hex(0xB99BFF, .13f), hex(0xFF8A7A, .13f), k / 7.f)); } break;
      case MD_AI:  // destellos que suben
        for (int i = 0; i < 30; i++) { const float u = rnd(), y = r.y + 40 + 220 * u * u, x = r.x + 8 + rnd() * (r.w - 16), k = 2.6f + 6.5f * rnd() * (1.25f - u); star(x, y, k, hex(i % 4 ? 0xD9C8FF : 0xE6FFA8, .10f + .24f * (1 - u) * rnd())); } break;
      case MD_DB:  // tu voz al centro y una a cada lado
        for (int k = -2; k <= 2; k++) { const int a = abs(k); g.disc(r.x + r.w / 2 + k * 34, r.y + 98, 50 - a * 5, hex(k < 0 ? 0xB99BFF : k > 0 ? 0xC9F26B : 0xF3EDF9, a == 2 ? .025f : .035f)); g.ring(r.x + r.w / 2 + k * 34, r.y + 98, 50 - a * 5, 1.2f, hex(k < 0 ? 0xB99BFF : k > 0 ? 0xC9F26B : 0xF3EDF9, a == 2 ? .10f : .17f)); } break;
      case MD_DE:  // cada repeticion mas lejos y mas tenue
        for (int k = 1; k < 7; k++) { const float a = .26f * powf(.70f, (float)k); g.ring(cx + k * 38, cy, 38 - k * 2.4f, 1.6f, hex(0xB99BFF, a)); g.disc(cx + k * 38, cy, 38 - k * 2.4f, hex(0xB99BFF, a * .16f)); } break;
      case MD_RE:  // la cola que llena el cuarto
        for (int k = 0; k < 10; k++) g.ring(cx, cy, 52 + k * 19 + k * k * .9f, 1.5f, hex(0xB99BFF, .19f * powf(.80f, (float)k))); break;
    }
    g.noClip();
  }
  float* kLo2(int n) { if (n > cap2) { free(tmp2); tmp2 = (float*)malloc((size_t)n * 4); cap2 = n; } return tmp2; }
  float* tmp2 = 0; int cap2 = 0;
  void knobBody(const Knob& k) {
    using namespace pal;
    float x = k.cx, y = k.cy, r = k.r;
    g.arc(x, y, r + (k.hero ? 8 : 5.5f), k.hero ? 3 : 2, ang(0), ang(1), track, track);
    g.shadow({x - r, y - r + r * .22f, 2 * r, 2 * r}, r, r * .42f, hex(0x000000, .55f));
    if (k.hero) {  // tapa nacarada
      g.disc(x, y, r, [=](float, float py) { return mixc(hex(0xFFFFFF), hex(0x8F7FAB), (py - y + r) / (2 * r)); });
      g.disc(x, y, r - 1.6f, [=](float px, float py) { float t = (py - y + r) / (2 * r), v = len2(px - x + r * .35f, py - y + r * .5f) / (1.9f * r); return mixc(hex(0xF7F2FC), hex(0xB4A4CC), t * .45f + v * .55f); });
      g.disc(x, y, r * .70f, [=](float, float py) { return mixc(hex(0xC5B7DA), hex(0xF1EAF9), (py - y + r * .7f) / (1.4f * r)); });
    } else {
      g.disc(x, y, r, [=](float, float py) { return mixc(hex(0x77648F), hex(0x231831), (py - y + r) / (2 * r)); });
      g.disc(x, y, r - 1.2f, [=](float, float py) { return mixc(hex(0x54426B), hex(0x322444), (py - y + r) / (2 * r)); });
    }
  }

  // ------------------------------------------------------------ dibujo
  RectF valueRect(const Knob& k) const { float w = k.hero ? 78.f : k.on == P_DB_ON || k.on == P_GA_ON ? 48.f : 56.f; return k.id <= P_OUT ? RectF{k.cx - 26, k.ly - 12, 52, 17} : RectF{k.cx - w / 2, k.ly + 3, w, 17}; }
  void drawKnob(Knob& k) {
    using namespace pal;
    int id = kid(k); double v = host->get(id);
    bool act = k.on < 0 || on(k.on), dragging = drag.k == H_KNOB && &kn[drag.i] == &k, over = (hot.k == H_KNOB || hot.k == H_VALUE) && &kn[hot.i] == &k, h = over || dragging;
    k.shown = v; k.shownOn = act; k.shownHot = h; k.shownId = id;
    float R = k.r + (k.hero ? 11 : 9), hw = k.on == P_TU_ON ? 47.f : k.hero ? 40.f : k.on == P_GA_ON ? (k.cy > gateR.y + 150 ? 33.f : 25.f) : k.on == P_DB_ON ? 24.5f : k.id <= P_OUT ? 26.f : 30.f;
    RectF q = {k.cx - hw, k.cy - R, 2 * hw, k.ly + (k.id <= P_OUT ? 6 : 19) - (k.cy - R)};
    restore(q);
    float a = ang(v), ro = k.r + (k.hero ? 8 : 5.5f), aw = k.hero ? 3.f : 2.f;
    bool bi = kParams[id].lo < 0 && kParams[id].hi > 0;
    Col c1 = act ? (h ? hi : lilac) : hex(0x5F5073), c0 = act ? lilac2 : hex(0x4A3D5B);
    if (bi ? fabs(v - .5) > .002 : v > .002) {
      if (act) g.arc(k.cx, k.cy, ro, aw + 4, bi ? 0 : ang(0), a, hex(0x8560E6, .10f), hex(0xB99BFF, h ? .26f : .16f));  // halo
      g.arc(k.cx, k.cy, ro, aw, bi ? 0 : ang(0), a, c0, c1);
    }
    if (!act) g.disc(k.cx, k.cy, k.r + .5f, hex(0x241A33, k.hero ? .72f : .5f));
    float sn = sinf(a), cs = -cosf(a), r0 = k.r * (k.hero ? .38f : .34f), r1 = k.r * (k.hero ? .84f : .80f);
    g.line(k.cx + sn * r0, k.cy + cs * r0, k.cx + sn * r1, k.cy + cs * r1, k.hero ? 3 : 2.2f, k.hero ? hex(0x35234F, act ? 1 : .8f) : hex(0xF3EDF9, act ? 1 : .35f));
    char t[32]; formatParam(id, v, t);
    if (hot.k == H_VALUE && over && !dragging) { RectF w = valueRect(k); g.rrect(w, 5, hex(0xB99BFF, .16f)); }
    if (k.id <= P_OUT) { g.text(F_TEXT, 12, k.cx, k.ly, t, h ? hi : mid, CENTER); return; }
    g.text(F_TEXT, k.hero ? 13.5f : 12, k.cx, k.ly, k.label, act ? mid : dim, CENTER);
    g.text(F_TEXT, k.hero ? 14.5f : 12, k.cx, k.ly + 14.5f, t, act ? hi : dim, CENTER);
  }
  void power(float x, float y, bool act, bool h) {
    using namespace pal;
    Col c = act ? lime : h ? hi : dim;
    if (act) g.shadow({x - 3, y - 3, 6, 6}, 3, 9, hex(0xC9F26B, .30f));
    g.arc(x, y, 5.6f, 1.7f, .62f, 2 * (float)PI - .62f, c, c);
    g.line(x, y - 7, x, y - 1.6f, 1.7f, c);
  }
  void drawTitle(int i) {
    using namespace pal;
    Mod& m = md[i]; m.shown = on(m.on); m.hot = hot.is(H_POWER, i);
    float x = m.r.x + (i < MD_CO ? 14 : 15), w = i == MD_CO || i == MD_DE ? 128.f : i < MD_CO ? 92.f : m.r.w - 24;
    restore({x - 8, m.r.y + 8, w, 32});
    power(x + 6, m.r.y + 24, m.shown, m.hot);
    g.text(F_BOLD, 17, x + 20, m.r.y + 29.5f, m.title, m.shown ? hi : m.hot ? mid : dim);
  }
  void pillAt(RectF r, bool act, bool en, bool h, const char* t) {
    using namespace pal;
    if (act) { g.rrectV(r, r.h / 2, en ? hex(h ? 0xC9B1FF : 0xB99BFF) : hex(0x55466A), en ? hex(0x8F6BEA) : hex(0x463858)); }
    else { g.rrect(r, r.h / 2, hex(0x0D0814, .55f)); g.rrectLine({r.x + .5f, r.y + .5f, r.w - 1, r.h - 1}, r.h / 2, 1, hex(0xE9DCFF, h ? .30f : .14f)); }
    g.text(F_TEXT, 12, r.x + r.w / 2, r.y + r.h / 2 + 4.2f, t, act ? (en ? dark : mid) : en ? (h ? hi : mid) : dim, CENTER);
  }
  void drawBtn(int i) {
    using namespace pal;
    Btn& b = bt[i];
    double v = host->get(b.id); bool act = b.val < 0 ? v >= .5 : (int)toPlain(b.id, v) == b.val, en = on(b.on), h = hot.is(H_BTN, i);
    b.state = act | en << 1 | h << 2;
    restore({b.r.x - 1, b.r.y - 1, b.r.w + 2, b.r.h + 2});
    if (b.val < 0) { pillAt(b.r, act, en, h, b.t); return; }
    RectF r = {b.r.x + 1.5f, b.r.y + 1.5f, b.r.w - 3, b.r.h - 3};
    if (act) g.rrectV(r, r.h / 2, en ? hex(0xB99BFF) : hex(0x55466A), en ? hex(0x8F6BEA) : hex(0x463858));
    g.text(F_TEXT, 12, r.x + r.w / 2, b.r.y + 14.7f, b.t, act ? (en ? dark : mid) : en ? (h ? hi : mid) : dim, CENTER);
  }
  void autoPill(RectF r, bool h) {
    using namespace pal;
    if (h) { g.rrectV(r, r.h / 2, hex(0xDAF98F), hex(0xB4DD55)); g.text(F_TEXT, 12, r.x + r.w / 2, r.y + r.h / 2 + 4.2f, "Auto", hex(0x1B2408), CENTER); }
    else { g.rrect(r, r.h / 2, hex(0x0D0814, .55f)); g.rrectLine({r.x + .5f, r.y + .5f, r.w - 1, r.h - 1}, r.h / 2, 1, hex(0xC9F26B, .55f)); g.text(F_TEXT, 12, r.x + r.w / 2, r.y + r.h / 2 + 4.2f, "Auto", lime, CENTER); }
  }
  void drawIAuto() { const RectF r = iautoR(); restore({r.x - 1, r.y - 1, r.w + 2, r.h + 2}); autoPill(r, hot.k == H_IAUTO); }
  void drawKAuto() { restore({kautoR().x - 2, kautoR().y - 2, kautoR().w + 4, kautoR().h + 4}); autoPill(kautoR(), hot.k == H_KAUTO); }
  void drawAuto() {
    using namespace pal;
    RectF r = autoR(); const bool en = on(P_GA_ON);
    restore({r.x - 2, r.y - 2, gateR.w - 24, r.h + 4}); autoPill(r, hot.k == H_AUTO);
    g.text(F_TEXT, 12, r.x + r.w + 12, r.y + 14.7f, note[0] ? note : "mide tu ruido", note[0] && en ? mid : dim);
  }
  void drawGateState() {
    using namespace pal;
    bool en = on(P_GA_ON); int st = !en ? 0 : e->gateOpen.load(std::memory_order_relaxed) ? 2 : 1; gateState = st;
    RectF r = {gateR.x + 110, gateR.y + 10, 104, 28}; restore(r);
    if (!st) return;
    float x = gateR.x + gateR.w - 18, y = gateR.y + 24;
    if (st == 2) g.shadow({x - 3, y - 3, 6, 6}, 3, 8, hex(0xC9F26B, .45f));
    g.disc(x, y, 4, st == 2 ? lime : hex(0x5B4A73));
    g.text(F_TEXT, 12, x - 10, y + 4.3f, st == 2 ? "Abierto" : "Cerrado", st == 2 ? hi : dim, RIGHT);
  }
  // afinador: el punto lila es tu voz; arriba, en la muesca, esta la nota exacta
  static constexpr float GA = 2.15f;
  int gaugeState() { const bool en = on(P_TU_ON); return !noteHold ? -2 - en : (noteNow * 400 + (int)(clampf((noteIn - noteNow) * 100, -60, 60) + 100) + (int)(clampf((noteOut - noteNow) * 100, -60, 60) + 100) * 60000) * 4 + (noteHold > 12) * 2 + en; }
  static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
  void drawGauge() {
    using namespace pal;
    const bool en = on(P_TU_ON), live = noteHold > 12, any = noteHold > 0; gaugeKey = gaugeState();
    const float cx = tuneR.x + 150, cy = tuneR.y + 101, r = 43; restore({cx - 50, cy - 53, 100, 128});
    const float A = GA; g.line(cx, cy - r + 4, cx, cy - r + 11, 2.2f, any && live && en ? lime : hex(0xE9DCFF, .55f));
    if (!any) { g.text(F_BOLD, 30, cx, cy + 10, "–", dim, CENTER); g.text(F_TEXT, 13.5f, cx, tuneR.y + 150, "Tu voz", en ? mid : dim, CENTER); g.text(F_TEXT, 12, cx, tuneR.y + 164.5f, "sin nota", dim, CENTER); return; }
    const float ci = clampf((noteIn - noteNow) * 100, -60, 60), co = clampf((noteOut - noteNow) * 100, -60, 60), ai = A * clampf(ci, -50, 50) / 50, ao = A * clampf(co, -50, 50) / 50;
    if (en) { g.arc(cx, cy, r, 2.6f, ao, ai, hex(0xC9F26B, live ? .75f : .25f), hex(0xB99BFF, live ? .9f : .3f)); g.shadow({cx + sinf(ao) * r - 4, cy - cosf(ao) * r - 4, 8, 8}, 4, 10, hex(0xC9F26B, live ? .55f : .1f)); g.disc(cx + sinf(ao) * r, cy - cosf(ao) * r, 4.6f, live ? lime : hex(0x7E9F45)); }
    g.disc(cx + sinf(ai) * r, cy - cosf(ai) * r, 4, live ? lilac : hex(0x6B5A86));
    char t[24]; strcpy(t, kKeys[(noteNow % 12 + 12) % 12]); const Col c = !live ? mid : en ? lime : hi; char o[8]; putNum(o, noteNow / 12, 0, false);
    const float w = g.textW(F_BOLD, 32, t), wo = g.textW(F_TEXT, 12.5f, o); g.text(F_BOLD, 32, cx - (w + wo + 1) / 2, cy + 11, t, c); g.text(F_TEXT, 12.5f, cx - (w + wo + 1) / 2 + w + 1, cy + 11, o, live ? mid : dim);
    g.text(F_TEXT, 13.5f, cx, tuneR.y + 150, "Tu voz", en ? mid : dim, CENTER); strcpy(putNum(t, (noteIn - noteNow) * 100, 0, true), " cents"); g.text(F_TEXT, 12, cx, tuneR.y + 164.5f, t, live ? hi : dim, CENTER);
  }
  // piano: muestra las notas de la escala y se enciende la que te toca. La imagen en reposo se guarda: al cantar
  // solo se copia y se dibuja encima la tecla encendida
  int keysBase() { return ((int)P(P_TU_KEY) + 12 * (int)P(P_TU_SCALE)) * 2 + on(P_TU_ON); }
  int keysState() { return keysBase() * 16 + (noteHold > 12 && on(P_TU_ON) ? 1 + (noteNow % 12 + 12) % 12 : 0); }
  void drawKey(int k, bool sung) {
    using namespace pal;
    const bool en = on(P_TU_ON), b = black(k), ok = allowed(k), ton = (int)P(P_TU_SCALE) && k == (int)P(P_TU_KEY); const RectF q = keyR(k); const float d = en ? 1 : .55f; Col a, c, e;
    if (!b) { a = sung ? hex(0xF0FFC2) : ok ? hex(0xFBF8FF) : hex(0x6A5A82); c = sung ? hex(0xB4E04A) : ok ? hex(0xCDC0E2) : hex(0x4A3B60); e = sung ? hex(0x7DA82B) : ok ? hex(0x8E7DAB) : hex(0x332747); }
    else { a = sung ? hex(0xE4FF9C) : ok ? hex(0x5E4A7E) : hex(0x2A2038); c = sung ? hex(0x9CD036) : ok ? hex(0x2B1E40) : hex(0x1A1325); e = sung ? hex(0x6E9A24) : ok ? hex(0x140D20) : hex(0x0F0A17); }
    const Col off = hex(0x1C1429); a = mixc(off, a, d); c = mixc(off, c, d); e = mixc(off, e, d);
    if (sung) g.shadow(q, 5, b ? 9 : 12, hex(0xC9F26B, .42f)); else if (b) g.shadow({q.x, q.y + 2, q.w, q.h}, 4, 5, hex(0x000000, .55f));
    const float lip = b ? 5.f : 6.f; g.rrect(q, 4.5f, e); g.rrectV({q.x, q.y, q.w, q.h - lip}, 4, a, c);
    if (b) g.rrect({q.x + 4, q.y + 3, 2.4f, q.h - 16}, 1.2f, hex(0xFFFFFF, ok && en ? .20f : .07f));
    const float mx = q.x + q.w / 2; if (ton) g.disc(mx, q.y + q.h - (b ? 12 : 23), b ? 3.f : 3.4f, sung ? hex(0x33500A) : en ? (b ? lime : hex(0x7A4FE0)) : dim);
    if (!b) g.text(ton ? F_BOLD : F_TEXT, 11.5f, mx, q.y + q.h - 10, kKeys[k], ok || sung ? hex(0x33244B, en ? 1 : .8f) : hex(0xB8A9C9, .75f), CENTER);
  }
  uint32_t* kb = 0; int kbKey = -1, kbN = 0;
  void drawKeys() {
    const RectF R = keysR(), Z = {R.x - 9, R.y - 9, R.w + 18, R.h + 20}; const int sung = (keysKey = keysState()) % 16 - 1;
    g.setClip(Z); const RectI c = g.clip; const int w = c.x1 - c.x0, h = c.y1 - c.y0; mark(Z);
    if (w * h > kbN) { free(kb); kb = (uint32_t*)malloc((size_t)w * h * 4); kbN = kb ? w * h : 0; kbKey = -1; }
    if (kbKey != keysBase() || !kb) {
      nd--; restore(Z); g.rrect({R.x - 4, R.y - 3, R.w + 8, R.h + 8}, 7, hex(0x0B0712, .75f));
      for (int p = 0; p < 2; p++) for (int k = 0; k < 12; k++) if (black(k) == (p == 1)) drawKey(k, false);
      if (kb) { for (int j = 0; j < h; j++) memcpy(kb + (size_t)j * w, fb + (size_t)(c.y0 + j) * W + c.x0, (size_t)w * 4); kbKey = keysBase(); }
    } else for (int j = 0; j < h; j++) memcpy(fb + (size_t)(c.y0 + j) * W + c.x0, kb + (size_t)j * w, (size_t)w * 4);
    if (sung >= 0) { drawKey(sung, true); if (!black(sung)) for (int d = -1; d <= 1; d += 2) { const int k = sung + d; if (k >= 0 && k < 12 && black(k)) drawKey(k, false); } }
  }
  // cajas Key y Scale: al apretarlas sale la lista
  void arrowDown(float x, float y, Col c) { g.line(x - 4, y - 2, x, y + 2, 1.7f, c); g.line(x, y + 2, x + 4, y - 2, 1.7f, c); }
  int boxKey[2] = {-1, -1};
  int boxState(int i) { return (int)P(i ? P_TU_SCALE : P_TU_KEY) * 16 + (menu == MN_KEY + i) * 8 + hot.is(H_BOX, i) * 4 + ((int)P(P_TU_SCALE) == 0) * 2 + on(P_TU_ON); }
  void drawBox(int i) {
    using namespace pal;
    const RectF q = boxR(i); const bool en = on(P_TU_ON), open = menu == MN_KEY + i, h = open || hot.is(H_BOX, i), off = !i && (int)P(P_TU_SCALE) == 0; boxKey[i] = boxState(i);
    restore({q.x - 1, q.y - 1, q.w + 2, q.h + 2}); const float y = q.y + q.h / 2, ax = q.x + q.w - 16;
    g.rrectV(q, 10, hex(0x0D0814, .74f), hex(0x0D0814, .52f)); g.rrectLine({q.x + .5f, q.y + .5f, q.w - 1, q.h - 1}, 9.5f, 1, open ? hex(0xC9F26B, .65f) : hex(0xE9DCFF, h ? .36f : .16f));
    g.text(F_TEXT, 12, q.x + 12, y + 4.2f, i ? "Scale" : "Key", en ? mid : dim); arrowDown(ax, y + .5f, open ? lime : h ? hi : en ? mid : dim);
    g.text(F_BOLD, 16, ax - 11, y + 5.6f, i ? kScales[(int)P(P_TU_SCALE)] : kKeys[(int)P(P_TU_KEY)], !en ? dim : off ? mid : hi, RIGHT);
  }
  // ---- lista desplegable, una sola para todo: se dibuja una vez con su transparencia y en cada cuadro solo se pega encima
  static constexpr float MI = 23;
  int menuN() const { return menu == MN_KEY ? 12 : menu == MN_SCALE ? 3 : menu == MN_ZOOM ? 8 : (int)IV_COUNT; }
  RectF menuR() const {
    const float h = menuN() * MI + 10; if (menu == MN_ZOOM) return {1170, 66, 88, h};
    if (menu <= MN_SCALE) { const RectF b = boxR(menu - MN_KEY); return {b.x, b.y + b.h + 5, b.w, h}; }
    const RectF c = voiceR(menu - MN_V1); return {c.x - 4, c.y - h - 5, c.w + 8, h};
  }
  static int menuParam(int m) { static const short I[] = {-1, P_TU_KEY, P_TU_SCALE, P_DB_V1, P_DB_V2, -1}; return I[m]; }
  void setMenu(int m) { if (m == MN_ZOOM || menu == MN_ZOOM) headDirty = true; menu = m; pressed = m != MN_NONE; slid = false; hotCh = helpDirty = true; }
  void uncover() {
    menuShown = false; const int w = mz.x1 - mz.x0; for (int j = mz.y0; j < mz.y1; j++) memcpy(fb + (size_t)j * W + mz.x0, mu + (size_t)(j - mz.y0) * w, (size_t)w * 4);
    dirty[nd++] = mz; if (menu != shown) { free(mu); mu = 0; }
  }
  void paintMenu(const RectF& r, int cur) {
    using namespace pal; static const char* const flat[] = {"", "Db", "", "Eb", "", "", "Gb", "", "Ab", "", "Bb", ""}; int nz; const int* zs = zooms(nz); const int id = menuParam(menu);
    g.shadow({r.x, r.y + 5, r.w, r.h}, 10, 14, hex(0x000000, .7f)); g.rrectV(r, 10, hex(0x3A2B51), hex(0x281C39)); g.rrectLine(r, 10, 1, hex(0xE9DCFF, .20f));
    for (int i = 0; i < menuN(); i++) {
      const float y = r.y + 5 + i * MI; const bool ho = hot.is(H_MITEM, i), c = i == cur; char t[8]; if (id < 0) snprintf(t, sizeof t, "%d%%", zs[i]);
      if (ho) g.rrect({r.x + 5, y, r.w - 10, MI}, 7, hex(0xB99BFF, .28f)); if (c) g.disc(r.x + 15, y + MI / 2, 3, lime);
      g.text(F_TEXT, 13.5f, r.x + 26, y + 16.2f, id < 0 ? t : kParams[id].list[i], c ? lime : ho ? hi : hex(0xDCD0EA));
      if (menu == MN_KEY && flat[i][0]) g.text(F_TEXT, 12, r.x + r.w - 14, y + 16, flat[i], hex(0xB8A9C9, .75f), RIGHT);  // el mismo tono con su nombre en bemol
    }
  }
  void cover() {
    const RectF r = menuR(), z = {r.x - 16, r.y - 12, r.w + 32, r.h + 34}; g.setClip(z); mz = g.clip; const int w = mz.x1 - mz.x0, h = mz.y1 - mz.y0; const size_t n = (size_t)w * h;
    if (!mu) { muKey = -1; mu = (uint32_t*)malloc(n * 8); } if (!mu) { menu = MN_NONE; g.noClip(); return; }
    uint32_t* const im = mu + n; auto row = [&](int j) { return fb + (size_t)(mz.y0 + j) * W + mz.x0; };
    for (int j = 0; j < h; j++) memcpy(mu + (size_t)j * w, row(j), (size_t)w * 4);
    int cur = 0, nz; const int* zs = zooms(nz); if (menuParam(menu) >= 0) cur = (int)P(menuParam(menu)); else for (cur = nz - 1; cur >= 0 && zs[cur] != zoom; cur--) {}
    const int key = (cur + 1) * 32 + (hot.k == H_MITEM ? 1 + hot.i : 0);
    if (key != muKey) {  // sobre negro y sobre blanco: la diferencia dice cuanto se ve lo de atras (la sombra y las esquinas)
      muKey = key;
      for (int k = 0; k < 2; k++) {
        for (int j = 0; j < h; j++) memset(row(j), k ? 0xFF : 0, (size_t)w * 4); paintMenu(r, cur);
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
          uint32_t& q = im[(size_t)j * w + i]; const uint32_t c = row(j)[i] & 0xFFFFFF; if (!k) { q = c; continue; }
          int t = 255; for (int b = 0; b < 24; b += 8) { const int d = (int)(c >> b & 255) - (int)(q >> b & 255); if (d < t) t = d; } q |= (uint32_t)(t < 0 ? 0 : t) << 24;  // el menor: la suma nunca pasa de 255
        }
      }
    }
    for (int j = 0; j < h; j++) {
      const uint32_t *a = im + (size_t)j * w, *b = mu + (size_t)j * w; uint32_t* o = row(j);
      for (int i = 0; i < w; i++) { const uint32_t t = a[i] >> 24, c = b[i]; if (!t) { o[i] = a[i] | 0xFF000000u; continue; } const uint32_t k = t + (t >> 7), rb = ((c & 0xFF00FF) * k >> 8) & 0xFF00FF, gg = ((c >> 8 & 255) * k) & 0xFF00; o[i] = ((a[i] & 0xFFFFFF) + rb + gg) | 0xFF000000u; }
    }
    const RectI& d = dirty[0]; if (!nd || d.x0 != mz.x0 || d.y0 != mz.y0 || d.x1 != mz.x1 || d.y1 != mz.y1) mark(z);
    shown = menu; menuShown = true; g.noClip();
  }
  void choose(int m, int i) {
    char t[128]; const int id = menuParam(m);
    if (m == MN_ZOOM) { int n; const int* z = zooms(n); host->setZoom(z[i]); return; }
    wake(m <= MN_SCALE ? P_TU_ON : P_DB_ON); if (m <= MN_SCALE) focusDyn(P_TU_ON);
    once(id, toNorm(id, i)); if (m > MN_SCALE) { hintKey(); return; }
    const bool alone = m == MN_KEY && (int)P(P_TU_SCALE) == 0; if (alone) once(P_TU_SCALE, toNorm(P_TU_SCALE, 2));  // en Chromatic la nota no cambiaria nada
    if ((int)P(P_TU_SCALE) == 0) say("Chromatic: te lleva a la nota más cercana, sin importar la tonalidad.");
    else { snprintf(t, sizeof t, "Tonalidad: %s %s.%s", kKeys[(int)P(P_TU_KEY)], kScales[(int)P(P_TU_SCALE)], alone ? " Si tu beat es mayor, cambia Scale a Major." : ""); say(t); }
  }
  // tarjeta de una voz del doubler: intervalo y la nota que esta cantando
  int voiceState(int v) { const int id = v ? P_DB_V2 : P_DB_V1; return ((int)P(id) * 64 + (voiceNote(v) + 1)) * 16 + (menu == MN_V1 + v ? 4 : hot.is(H_BOX, 2 + v) ? 3 : hot.k == H_VOICE && hot.i / 2 == v ? 1 + hot.i % 2 : 0) * 2 + on(P_DB_ON); }
  int voiceNote(int v) { const int iv = (int)P(v ? P_DB_V2 : P_DB_V1); if (!on(P_DB_ON) || !iv || noteHold <= 12) return -1; return ((noteNow + Doubler::interval(scaleMask(), noteNow, iv)) % 12 + 12) % 12; }
  unsigned scaleMask() { const int k = (int)P(P_TU_KEY); const unsigned m = kScaleMask[(int)P(P_TU_SCALE)]; return ((m << k) | (m >> (12 - k))) & 0xFFF; }
  void drawVoice(int v) {
    using namespace pal;
    const int id = v ? P_DB_V2 : P_DB_V1, iv = (int)P(id), n = voiceNote(v); const bool en = on(P_DB_ON), a = hot.k == H_VOICE && hot.i / 2 == v, open = menu == MN_V1 + v, h = a || open || hot.is(H_BOX, 2 + v); voiceKey[v] = voiceState(v);
    const RectF q = voiceR(v); restore({q.x - 1, q.y - 1, q.w + 2, q.h + 2});
    g.rrectV(q, 11, hex(0x0D0814, .62f), hex(0x0D0814, .42f)); g.rrectLine({q.x + .5f, q.y + .5f, q.w - 1, q.h - 1}, 10.5f, 1, open ? hex(0xC9F26B, .65f) : hex(0xE9DCFF, h ? .32f : .12f));
    const float cx = q.x + q.w / 2; g.text(F_TEXT, 12, cx, q.y + 20, v ? "Voz 2" : "Voz 1", en ? mid : dim, CENTER);
    g.text(F_BOLD, 19, cx, q.y + 55, kIvs[iv], !en ? dim : iv ? hi : dim, CENTER);
    for (int d = 0; d < 2; d++) { const float x = d ? q.x + q.w - 10 : q.x + 10, y = q.y + 48.5f, w = d ? 2.6f : -2.6f; const Col c = a && hot.i % 2 == d ? hi : en ? mid : dim; g.line(x - w / 2, y - 4, x + w / 2, y, 1.7f, c); g.line(x + w / 2, y, x - w / 2, y + 4, 1.7f, c); }
    if (n >= 0) { g.rrect({cx - 15, q.y + 74, 30, 19}, 9.5f, hex(0xC9F26B, .16f)); g.text(F_BOLD, 13, cx, q.y + 88, kKeys[n], lime, CENTER); }
    else g.text(F_TEXT, 11.5f, cx, q.y + 87, !iv ? "apagada" : v ? "derecha" : "izquierda", dim, CENTER);
  }
  // suaviza lo que mostrar de la nota; una vez por cuadro
  void trackNote() {
    const float a = e->uiNote.load(std::memory_order_relaxed), b = e->uiTuned.load(std::memory_order_relaxed); const int n = e->uiTarget.load(std::memory_order_relaxed);
    if (a > 1 && n > 0) { const bool jump = noteHold < 8 || n != noteNow; noteNow = n; noteIn = jump ? a : noteIn + (a - noteIn) * .45f; noteOut = jump ? b : noteOut + (b - noteOut) * .6f; noteHold = 18; }
    else if (noteHold > 0) noteHold--;
    if (noteHold > 12) {
      float lo = 0, hi = 0; if (on(P_DB_ON)) for (int v = 0; v < 2; v++) { const float q = (float)Doubler::semis((int)P(v ? P_DB_V2 : P_DB_V1)); lo = fminf(lo, q); hi = fmaxf(hi, q); }
      const float c = noteNow + (lo + hi) / 2, slack = fmaxf(0, 7 - (hi - lo) / 2) * .65f, m = clampf(noteMid, c - slack, c + slack); noteMid += (m - noteMid) * .14f;
    }
  }

  // barra de reduccion: crece de derecha a izquierda
  void redBar(RectF r, float v, float maxv, bool en) {
    using namespace pal;
    g.rrect(r, r.h / 2, hex(0x0D0814, .75f));
    float f = sat1(v / maxv) * r.w; if (en && f > .5f) { if (f < r.h) f = r.h; g.rrect({r.x + r.w - f, r.y, f, r.h}, r.h / 2, lime); }
  }
  void drawGr() {
    using namespace pal;
    const Mod& m = md[MD_CO]; bool en = on(P_CO_ON); float R = m.r.x + m.r.w - 15, y = m.r.y + 24;
    restore({m.r.x + 140, m.r.y + 10, m.r.w - 146, 28});
    char t[16]; double v = fGr < .05f ? 0 : -fGr; strcpy(putNum(t, v, 1, false), " dB");
    g.text(F_TEXT, 12, R, y + 4.3f, t, en ? hi : dim, RIGHT);
    redBar({m.r.x + 146, y - 3, 54, 6}, fGr, 20, en);
    shownGr = fGr;
  }
  void drawDs() {
    using namespace pal;
    const Mod& m = md[MD_AI]; bool en = on(P_AI_ON) && P(P_AI_DEESS) > .5; float x = m.r.x + 17, y = m.r.y + 255.5f;
    restore({m.r.x + 10, m.r.y + 243, m.r.w - 20, 25});
    g.text(F_TEXT, 12, x, y + 4.3f, "De-ess", en ? mid : dim);
    redBar({x + 48, y - 3, m.r.w - 34 - 48, 6}, fDs, 14, en);
    shownDs = fDs;
  }
  void drawMs() {
    const Mod& m = md[MD_DE]; bool en = on(P_DE_ON); double pl[P_COUNT]; pl[P_DE_SYNC] = on(P_DE_SYNC); pl[P_DE_DIV] = P(P_DE_DIV); pl[P_DE_TIME] = P(P_DE_TIME);
    double bpm = e->uiBpm.load(); int ms = pl[P_DE_SYNC] > .5 ? (int)(DelayFx::timeMs(pl, bpm) + .5) : 0; msShown = ms * 2 + en;
    restore({m.r.x + 140, m.r.y + 10, m.r.w - 146, 28});
    if (!ms) return;
    char t[40]; char* d = putNum(t, ms, 0, false); strcpy(d, " ms a "); strcpy(putNum(d + 6, bpm, bpm == (int)bpm ? 0 : 1, false), " BPM");
    g.text(F_TEXT, 12, m.r.x + m.r.w - 15, m.r.y + 28.3f, t, en ? pal::mid : pal::dim, RIGHT);
  }
  void drawMeter(int k) {
    using namespace pal;
    float x = k ? OUTX : INX;
    restore({x - 11, MY - 3, k ? 21.f : 37.f, MH + 6});
    for (int c = 0; c < 2; c++) {
      float h = mt(lin2dB(lv[k][c])) * MH, p = mt(lin2dB(hold[k][c])) * MH, X = x - 9 + c * 10, B = MY + MH;
      barPx[k * 4 + c] = (int)(h * s); barPx[k * 4 + 2 + c] = (int)(p * s);
      if (h > 1) g.shape(X, B - h, X + 8, B, [=](float a, float b) { float d = Gfx::rrd(a, b, {X, MY, 8, MH}, 3), u = B - h - b; return d > u ? d : u; },
        [=](float, float b) { float t = (B - b) / MH; return t < .80f ? mixc(hex(0x7E9F45), lime, t / .80f) : mixc(lime, hot_(), (t - .80f) * 8.f); });
      if (p > 2) g.rrect({X, B - p, 8, 1.6f}, .8f, p > .92f * MH ? hot_() : hi);
    }
    if (!k) {  // umbral del gate sobre el medidor de entrada
      bool en = on(P_GA_ON), h = hot.k == H_GLINE || drag.k == H_GLINE; shownThr = host->get(P_GA_THR) + en * 2 + h * 4;
      float y = MY + MH - mt((float)P(P_GA_THR)) * MH; Col c = en ? (h ? hi : lime) : dim;
      g.line(x - 10, y, x + 11, y, 1.4f, c);
      g.line(x + 13, y, x + 20, y - 4.5f, 2, c); g.line(x + 13, y, x + 20, y + 4.5f, 2, c); g.line(x + 20, y - 4.5f, x + 20, y + 4.5f, 2, c); g.line(x + 15, y, x + 19, y, 3, c);
    }
  }
  static Col hot_() { return pal::hot; }
  void drawPeak(int k) {
    using namespace pal;
    float x = k ? OUTX : INX; shownPk[k] = peak[k];
    restore({x - 26, 266, 52, 18});
    float d = lin2dB(peak[k]); char t[16]; if (d < -72) strcpy(t, "-"); else putNum(t, d, 1, true);
    bool over = d > 0; if (over) { g.rrect({x - 21, 267, 42, 15}, 4, hex(0xFF8A7A, .9f)); }
    g.text(F_TEXT, 12, x, 279, t, over ? hex(0x2A0D0A) : hot.is(H_PEAK, k) ? hi : mid, CENTER);
  }

  // -------------------------------------------------------------- pantalla
  static const char* bandName(int b) { static const char* n[] = {"Low Cut", "Low Shelf", "Low Mid", "High Mid", "High Shelf", "High Cut"}; return n[b]; }
  static int bandF(int b) { static const int f[] = {P_HP_F, P_LS_F, P_LM_F, P_HM_F, P_HS_F, P_LP_F}; return f[b]; }
  static int bandG(int b) { static const int f[] = {-1, P_LS_G, P_LM_G, P_HM_G, P_HS_G, -1}; return f[b]; }
  static int bandQ(int b) { static const int f[] = {P_HP_S, -1, P_LM_Q, P_HM_Q, -1, P_LP_S}; return f[b]; }  // Q, o pendiente en los cortes
  static bool isCut(int b) { return b == 0 || b == 5; }
  bool bandOn(int b) { return b == 0 ? P(P_HP_F) > 20.01 : b == 5 ? P(P_LP_F) < 19999 : fabs(P(bandG(b))) >= .01; }
  void nodePos(int b, float& x, float& y) { x = px(P(bandF(b))); y = bandG(b) < 0 ? py(0) : py(P(bandG(b))); if (x < plot.x + 12) x = plot.x + 12; if (x > plot.x + plot.w - 12) x = plot.x + plot.w - 12; }
  double bandMag(int b, double f, double f0, double gn, double q) {
    if (b == 0) return cutMagSq(true, (int)q, f / f0);
    if (b == 5) return cutMagSq(false, (int)q, f / f0);
    return bandMagSq(b == 1 ? LOSHELF : b == 4 ? HISHELF : BELL, gn, q, f / f0);
  }
  void bandVals(int b, double& f, double& gn, double& q) { f = P(bandF(b)); gn = bandG(b) < 0 ? 0 : P(bandG(b)); q = bandQ(b) < 0 ? .7071 : P(bandQ(b)); }
  void computeCurve() {
    double f[6], gn[6], q[6]; bool a[6];
    for (int b = 0; b < 6; b++) { bandVals(b, f[b], gn[b], q[b]); a[b] = bandOn(b); }
    for (int i = 0; i < nc; i++) {
      double fr = kLo[i], m = 1;
      for (int b = 0; b < 6; b++) if (a[b]) m *= bandMag(b, fr, f[b], gn[b], q[b]);
      double d = 10 * log10(m + 1e-12); cy[i] = py(d < -40 ? -40 : d);
    }
  }
  static void noteName(double f, char* t) {  // octavas como el Piano roll de FL (C5 = do central)
    static const char* N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    int n = (int)floor(69 + 12 * log2(f / 440) + .5); if (n < 0) n = 0; strcpy(t, N[n % 12]); putNum(t + strlen(t), n / 12, 0, false);
  }
  static const char* tabName(int i) { static const char* n[] = {"Tune", "EQ", "Dynamics"}; return n[i]; }
  static View tabView(int i) { static const View v[] = {V_NOTE, V_EQ, V_DYN}; return v[i]; }
  float tabX(int i) { float x = dsp.x + 20; for (int k = 0; k < i; k++) x += g.textW(F_BOLD, 17, tabName(k)) + 22; return x; }
  void tabs() {
    using namespace pal;
    const float y = dsp.y + 24.5f;
    for (int i = 0; i < 3; i++) { const float x = tabX(i); const bool c = view == tabView(i); float w = g.text(F_BOLD, 17, x, y, tabName(i), c ? hi : hot.is(H_TAB, i) ? mid : dim); if (c) g.rrect({x, y + 5.5f, w, 2}, 1, lime); }
    if (view == V_EQ) power(tabX(3) + 2, dsp.y + 19, on(P_EQ_ON), hot.k == H_EQPOWER);
  }
  void drawDisplay() {
    restore(dsp);
    if (view == V_EQ) drawEq(); else if (view == V_DYN) drawDyn(); else if (view == V_NOTE) drawNotes(); else drawPresets();
    g.setClip(dsp);
    if (view != V_PRE) tabs();
    dispDirty = false;
  }
  void drawEq() {
    using namespace pal;
    bool en = on(P_EQ_ON);
    static const int F[] = {30, 40, 50, 60, 80, 100, 200, 300, 400, 600, 800, 1000, 2000, 3000, 4000, 6000, 8000, 10000};
    for (int f : F) { bool big = f == 100 || f == 1000 || f == 10000; Col c = grid; if (big) c.a = .15f; g.vline(px(f), plot.y, plot.y + plot.h, c); }
    static const struct { int f; const char* t; } L[] = {{50, "50"}, {100, "100"}, {200, "200"}, {500, "500"}, {1000, "1k"}, {2000, "2k"}, {5000, "5k"}, {10000, "10k"}};
    for (auto& l : L) g.text(F_TEXT, 11, px(l.f), dsp.y + dsp.h - 8, l.t, dim, CENTER);
    for (int d = -18; d <= 18; d += 6) { Col c = grid; if (!d) c.a = .22f; g.hline(plot.x, plot.x + plot.w, py(d), c); }
    g.text(F_TEXT, 11, plot.x + plot.w - 8, py(12) - 4, "+12", dim, RIGHT); g.text(F_TEXT, 11, plot.x + plot.w - 8, py(-12) - 4, "-12", dim, RIGHT);

    g.setClip({plot.x, plot.y - 6, plot.w, plot.h + 6});
    int x0 = (int)(plot.x * s); float base = plot.y + plot.h;
    if (specLive) {
      for (int i = 0; i < nc; i++) { float v = i > 1 && i < nc - 2 ? (sp[i - 2] + 2 * sp[i - 1] + 3 * sp[i] + 2 * sp[i + 1] + sp[i + 2]) / 9 : sp[i], d = sat1((v + 84) / 84); spy[i] = base - d * plot.h * .96f; }
      g.fillTo(spy, nc, x0, base, plot.h * .8f, hex(0xC9F26B, .32f), .03f);
      g.curve(spy, nc, x0, 1.1f, hex(0xC9F26B, .45f));
    }
    int act = drag.k == H_NODE ? drag.i : hot.k == H_NODE ? hot.i : sel;
    if (en && act >= 0 && bandOn(act)) {  // forma propia de la banda elegida
      double f, gn, q; bandVals(act, f, gn, q);
      for (int i = 0; i < nc; i++) { double d = 10 * log10(bandMag(act, kLo[i], f, gn, q) + 1e-12); aux[i] = py(d < -40 ? -40 : d); }
      g.fillTo(aux, nc, x0, py(0), plot.h * .5f, hex(0xB99BFF, .30f), .10f);
    } else if (en) g.fillTo(cy, nc, x0, py(0), plot.h * .5f, hex(0xB99BFF, .22f), .05f);
    if (en) g.curve(cy, nc, x0, 7, hex(0xB99BFF, .14f));
    g.curve(cy, nc, x0, 2.2f, en ? hi : dim);
    g.setClip(dsp);
    for (int b = 0; b < 6; b++) {
      float x, y; nodePos(b, x, y);
      bool h = b == act;
      if (h && en) g.shadow({x - 7, y - 7, 14, 14}, 7, 14, hex(0xB99BFF, .55f));
      Col c = !en ? hex(0x4A3D5B) : h ? hi : bandOn(b) ? lilac : hex(0x5B4A73);
      g.disc(x, y, 9.5f, hex(0x100A18, .9f)); g.disc(x, y, 8, c);
      char n[2] = {(char)('1' + b), 0};
      g.text(F_BOLD, 12, x, y + 4, n, bandOn(b) || h ? dark : hex(0xE4DAF0), CENTER);
    }
    float x = dsp.x + dsp.w - 16, yy = dsp.y + 23.5f; char t[48];
    if (act >= 0) {
      if (bandQ(act) >= 0) { formatParam(bandQ(act), host->get(bandQ(act)), t); g.text(F_TEXT, 13, x, yy, t, hi, RIGHT); if (isCut(act)) x -= 84; else { g.text(F_TEXT, 13, x - 32, yy, "Q", dim, RIGHT); x -= 62; } }
      if (bandG(act) >= 0) { formatParam(bandG(act), host->get(bandG(act)), t); g.text(F_TEXT, 13, x, yy, t, hi, RIGHT); x -= 74; }
      formatParam(bandF(act), host->get(bandF(act)), t); g.text(F_TEXT, 13, x, yy, t, hi, RIGHT);
      if (t[0] != 'O') { noteName(P(bandF(act)), t); g.text(F_TEXT, 13, x - 76, yy, t, dim, RIGHT); }
      g.text(F_TEXT, 13, x - 116, yy, bandName(act), lilac, RIGHT);
    } else g.text(F_TEXT, 12.5f, x, yy, "Arrastra los puntos. Rueda del mouse: Q", dim, RIGHT);
  }
  enum { FR = 782 };  // cuadros de historia a la vista (~6 s)
  void drawDyn() {
    using namespace pal;
    bool ga = on(P_GA_ON), co = on(P_CO_ON);
    for (int d = -60; d <= 0; d += 12) { Col c = grid; if (!d) c.a = .18f; g.hline(plot.x, plot.x + plot.w, dy(d), c); }
    for (int k = 1; k < 6; k++) { float x = plot.x + plot.w - k * 128 * plot.w / FR; g.vline(x, plot.y, plot.y + plot.h, grid); char t[8]; snprintf(t, 8, "-%d s", k); g.text(F_TEXT, 11, x, dsp.y + dsp.h - 8, t, dim, CENTER); }
    g.setClip({plot.x, plot.y - 2, plot.w, plot.h + 2});
    int x0 = (int)(plot.x * s); float base = plot.y + plot.h;
    if (dynLive) {
      const double step = (double)FR / nc; unsigned w = e->histW.load(std::memory_order_acquire); long last = (long)(w / step);
      float *a = spy, *b = aux, *c = sp;  // sp se reutiliza: el espectro se rehace al volver a la vista EQ
      for (int i = 0; i < nc; i++) {
        long f0 = (long)((last - (nc - i)) * step), f1 = (long)((last - (nc - i) + 1) * step); if (f1 <= f0) f1 = f0 + 1;
        float mi = 0, mo = 0, mg = 0; for (long f = f0; f < f1; f++) { if (f < 0 || (long)w - f > Engine::HN - 4) continue; const HistFrame& q = e->hist[f & (Engine::HN - 1)]; if (q.in > mi) mi = q.in; if (q.out > mo) mo = q.out; if (q.gr > mg) mg = q.gr; }
        float yi = dy(lin2dB(mi)), yo = dy(lin2dB(mo)); a[i] = yi > base ? base : yi; b[i] = yo > base ? base : yo; c[i] = dy(-mg);
      }
      if (ga) { g.fillTo(a, nc, x0, base, plot.h * .9f, hex(0x9C7BE8, .34f), .12f); g.curve(a, nc, x0, 1, hex(0xB99BFF, .35f)); }
      g.fillTo(b, nc, x0, base, plot.h * .9f, hex(0x9BD12F, .50f), .16f); g.curve(b, nc, x0, 1.3f, hex(0xC9F26B, .85f));
      if (co) { g.fillTo(c, nc, x0, dy(0), plot.h * .3f, hex(0xF3EDF9, .30f), .16f); g.curve(c, nc, x0, 1.8f, hi); }
      for (int i = 0; i < nc; i++) sp[i] = -120;
    } else g.text(F_TEXT, 13, plot.x + plot.w / 2, plot.y + plot.h * .52f, "Dale play para ver el movimiento", dim, CENTER);
    for (int d = -60; d < 0; d += 12) { char t[8]; snprintf(t, 8, "%d", d); float x = plot.x + plot.w - 9, y = dy(d) - 4.5f; g.rrect({x - 24, y - 10, 28, 14}, 4, hex(0x0F0917, .72f)); g.text(F_TEXT, 11, x, y + .6f, t, mid, RIGHT); }
    line(P_GA_THR, ga, "Gate", lime, false, hot.k == H_GLINE || drag.k == H_GLINE);
    line(P_CO_THR, co, "Comp", lilac, true, hot.k == H_CLINE || drag.k == H_CLINE);
    g.setClip(dsp);
    float x = dsp.x + dsp.w - 16, y = dsp.y + 23.5f;
    x -= g.text(F_TEXT, 12.5f, x, y, "Comprime", co ? mid : dim, RIGHT) + 8; g.rrect({x - 10, y - 5.5f, 12, 3}, 1.5f, co ? hi : dim); x -= 26;
    x -= g.text(F_TEXT, 12.5f, x, y, "Pasa", mid, RIGHT) + 8; g.disc(x - 3, y - 4, 4, lime); x -= 22;
    x -= g.text(F_TEXT, 12.5f, x, y, "Calla el gate", ga ? mid : dim, RIGHT) + 8; g.disc(x - 3, y - 4, 4, ga ? hex(0x9C7BE8) : dim);
  }
  void line(int id, bool en, const char* t, Col c, bool right, bool h) {
    float y = dy(P(id)); if (y > plot.y + plot.h - 1) y = plot.y + plot.h - 1;
    Col k = en ? (h ? pal::hi : c) : pal::dim; Col l = k; l.a = en ? (h ? .95f : .7f) : .45f;
    for (float x = plot.x + 4; x < plot.x + plot.w - 4; x += 10) g.rrect({x, y - .6f, 6, 1.2f}, .5f, l);
    char b[40], v[32]; formatParam(id, host->get(id), v); snprintf(b, sizeof b, "%s %s", t, v);
    float w = g.textW(F_TEXT, 12, b) + 16, x = right ? plot.x + plot.w - 52 - w : plot.x + 10, ty = y - 9 < plot.y ? plot.y : y + 9 > plot.y + plot.h ? plot.y + plot.h - 18 : y - 9;
    g.rrect({x, ty, w, 18}, 9, en ? k : hex(0x3A2D4B)); g.text(F_TEXT, 12, x + w / 2, ty + 13.2f, b, en ? pal::dark : pal::mid, CENTER);
  }

  // ---- vista Tune: tu voz (lila) y la nota corregida (lima) sobre las notas de la escala
  bool allowed(int n) { const int k = (int)P(P_TU_KEY); return kScaleMask[(int)P(P_TU_SCALE)] >> (((n - k) % 12 + 12) % 12) & 1; }
  static void octName(int n, char* t) { strcpy(t, kKeys[(n % 12 + 12) % 12]); putNum(t + strlen(t), n / 12, 0, false); }  // C5 = do central, como el Piano roll de FL
  void strand(const float* y, int x0, float w, Col c, Col glow) {
    for (int i = 0; i < nc;) { while (i < nc && y[i] < -900) i++; int a = i; while (i < nc && y[i] > -900) i++; if (i - a >= 2) { if (glow.a > 0) g.curve(y + a, i - a, x0 + a, w * 2.2f, glow); g.curve(y + a, i - a, x0 + a, w, c); } }
  }
  void drawNotes() {
    using namespace pal;
    const bool en = on(P_TU_ON), db = on(P_DB_ON), chrom = (int)P(P_TU_SCALE) == 0; const float SPAN = 17, row = plot.h / SPAN, lo = noteMid - SPAN / 2, base = plot.y + plot.h;
    auto Y = [&](float n) { return base - (n - lo) * row; };
    g.setClip({plot.x, plot.y, plot.w, plot.h});
    const int key = (int)P(P_TU_KEY);
    for (int n = (int)floor(lo); n <= (int)(lo + SPAN) + 1; n++) {
      const bool ok = allowed(n), ton = !chrom && ((n - key) % 12 + 12) % 12 == 0; const float y = Y((float)n);
      if (n == noteNow && noteHold > 0) g.box({plot.x, y - row / 2, plot.w, row}, en ? hex(0xC9F26B, .13f) : hex(0xB99BFF, .10f));
      else if (ok) g.box({plot.x, y - row / 2 + .5f, plot.w, row - 1}, hex(0xB99BFF, chrom ? (black((n % 12 + 12) % 12) ? .025f : .055f) : ton ? .13f : .065f));
      if (ton) g.hline(plot.x, plot.x + plot.w, y, hex(0xB99BFF, .28f));
    }
    for (int k = 1; k < 6; k++) { float x = plot.x + plot.w - k * 128 * plot.w / FR; g.vline(x, plot.y, base, hex(0xB99BFF, .05f)); }
    const int x0 = (int)(plot.x * s);
    if (noteLive) {
      const double step = (double)FR / nc; const unsigned w = e->histW.load(std::memory_order_acquire); const long last = (long)(w / step); float* L[4] = {spy, aux, sp, tmp};
      for (int i = 0; i < nc; i++) {
        long f = (long)((last - (nc - i) + 1) * step); HistFrame q = {}; if (f >= 0 && (long)w - f <= Engine::HN - 4 && f < (long)w) q = e->hist[f & (Engine::HN - 1)];
        const float v[4] = {q.note, q.tuned, q.v1, q.v2}; for (int c = 0; c < 4; c++) L[c][i] = v[c] > 1 ? Y(v[c]) : -1000;
      }
      if (db) { strand(sp, x0, 1.6f, hex(0xF3EDF9, .55f), hex(0xF3EDF9, 0)); strand(tmp, x0, 1.6f, hex(0xF3EDF9, .55f), hex(0xF3EDF9, 0)); }
      strand(spy, x0, en ? 1.4f : 2.f, hex(0xB99BFF, en ? .85f : 1), hex(0xB99BFF, 0));
      if (en) strand(aux, x0, 2.6f, lime, hex(0xC9F26B, .20f));
      for (int i = 0; i < nc; i++) sp[i] = -120;
    } else g.text(F_TEXT, 13, plot.x + plot.w / 2 + 10, plot.y + plot.h * .5f, "Canta o dale play para ver tus notas", dim, CENTER);
    for (int n = (int)ceil(lo); n < lo + SPAN; n++) if (chrom ? !black((n % 12 + 12) % 12) : allowed(n)) { char t[8]; octName(n, t); const bool c = n == noteNow && noteHold > 0; const float y = Y((float)n); if (y < plot.y + 6 || y > base - 4) continue; g.rrect({plot.x + 5, y - 7, 27, 14}, 4, c ? (en ? lime : lilac) : hex(0x0F0917, .72f)); g.text(F_TEXT, 11, plot.x + 18.5f, y + 4, t, c ? dark : ((n - key) % 12 + 12) % 12 == 0 && !chrom ? hi : mid, CENTER); }
    g.setClip(dsp);
    float x = dsp.x + dsp.w - 16, y = dsp.y + 23.5f;
    if (db) { x -= g.text(F_TEXT, 12.5f, x, y, "Armonías", mid, RIGHT) + 8; g.rrect({x - 10, y - 5.5f, 12, 3}, 1.5f, hex(0xF3EDF9, .7f)); x -= 26; }
    x -= g.text(F_TEXT, 12.5f, x, y, "Corregida", en ? mid : dim, RIGHT) + 8; g.disc(x - 3, y - 4, 4, en ? lime : dim); x -= 22;
    x -= g.text(F_TEXT, 12.5f, x, y, "Tu voz", mid, RIGHT) + 8; g.disc(x - 3, y - 4, 4, lilac);
  }

  // ---- navegador de presets
  static constexpr float ROW = 24;
  enum { UROWS = 9 };
  RectF itemR(int cat, int row) const {
    static const float X[] = {10, 130, 256, 384, 0, 514}, WD[] = {116, 122, 124, 126, 122, 132}; int c = cat; float extra = 0;
    if (cat == C_DOBLE) { c = C_RITMO; row += catRows(C_RITMO); extra = 30; }  // comparte columna con Ritmo
    if (cat == C_COUNT) c = 5;
    return {dsp.x + X[c], dsp.y + 72 + row * ROW + extra, WD[c], ROW};
  }
  static int catRows(int cat) { int n = 0; for (int i = 1; i < kNumPresets; i++) n += kPresets[i].cat == cat; return n; }
  void drawPresets() {
    using namespace pal;
    float y = dsp.y + 24.5f;
    g.text(F_BOLD, 17, dsp.x + 24, y, "Presets", hi);
    g.text(F_TEXT, 12.5f, dsp.x + 24 + g.textW(F_BOLD, 17, "Presets") + 14, y - .5f, "Prueba con la pista sonando. Tune y Gate no cambian.", dim);
    revShown = host->canRevert(); pillAt(backR(), false, revShown, revShown && hot.k == H_BACK, "Volver");
    pillAt(initR(), host->presetIndex() == 0 && !host->modified(), true, hot.k == H_INIT, "Init"); pillAt(closeR(), false, true, hot.k == H_CLOSE, "Listo");
    int cur = host->presetIndex(), row[C_COUNT] = {};
    for (int c = 0; c < C_COUNT; c++) g.text(F_TEXT, 12, itemR(c, 0).x + 10, itemR(c, 0).y - 12, kCats[c], lilac);
    g.text(F_TEXT, 12, itemR(C_COUNT, 0).x + 10, dsp.y + 60, "Míos", lilac);
    for (int i = 1; i < kNumPresets; i++) { int c = kPresets[i].cat; item(itemR(c, row[c]++), kPresets[i].name, i == cur, hot.is(H_ITEM, i)); }
    int n = host->userCount(), rows = n < UROWS - 1 ? n : UROWS - 1; scrollBy(0);
    for (int i = 0; i < rows; i++) { int k = i + uScroll; const char* nm = host->userName(k); item(itemR(C_COUNT, i), nm, cur < 0 && !strcmp(nm, host->presetName()), hot.is(H_UITEM, k)); }
    if (n > rows) { RectF r = itemR(C_COUNT, 0); float h = rows * ROW - 6, k = h * rows / n; if (k < 16) k = 16; r.x += r.w + 2; r.y += 3; g.rrect({r.x, r.y, 3, h}, 1.5f, track); g.rrect({r.x, r.y + (h - k) * uScroll / (n - rows), 3, k}, 1.5f, hex(0xB99BFF, .8f)); }  // hay mas abajo
    if (!n) { g.text(F_TEXT, 12, itemR(C_COUNT, 0).x + 10, itemR(C_COUNT, 0).y + 16, "Aún no guardas", dim); g.text(F_TEXT, 12, itemR(C_COUNT, 1).x + 10, itemR(C_COUNT, 1).y + 10, "ninguno.", dim); }
    pillAt(saveR(), false, true, hot.k == H_SAVE, "Guardar");
    pillAt(folderR(), false, true, hot.k == H_FOLDER, "Carpeta");
  }
  void scrollBy(int d) { int top = host->userCount() - (UROWS - 1); uScroll += d; if (uScroll > top) uScroll = top; if (uScroll < 0) uScroll = 0; }
  RectF closeR() const { return {dsp.x + dsp.w - 78, dsp.y + 9, 64, 22}; }
  RectF initR() const { return {dsp.x + dsp.w - 148, dsp.y + 9, 64, 22}; }
  RectF backR() const { return {dsp.x + dsp.w - 218, dsp.y + 9, 64, 22}; }
  RectF saveR() const { RectF r = itemR(C_COUNT, UROWS - 1); return {r.x + 2, r.y + 1, 62, 21}; }
  RectF folderR() const { RectF r = itemR(C_COUNT, UROWS - 1); return {r.x + 70, r.y + 1, 62, 21}; }
  void item(RectF r, const char* t, bool cur, bool h) {
    using namespace pal;
    if (h) g.rrect(r, 7, hex(0xB99BFF, .20f)); else if (cur) g.rrect(r, 7, hex(0xC9F26B, .10f));
    char b[100]; g.fit(F_TEXT, 13, t, r.w - 14, b, sizeof b);
    g.text(F_TEXT, 13, r.x + 10, r.y + 16.6f, b, cur ? lime : h ? hi : mid);
  }
  static const int* zooms(int& n) { static const int Z[] = {75, 85, 100, 115, 125, 150, 175, 200}; n = 8; return Z; }

  // -------------------------------------------------------------- cabecera y ayuda
  RectF pill() const { return {530, 15, 300, 30}; }
  RectF abR() const { return {1066, 17, 60, 26}; }
  RectF cpR() const { return {1132, 17, 36, 26}; }
  RectF zmR() const { return {1178, 17, 60, 26}; }
  RectF byR() const { return {1248, 17, 92, 26}; }
  void drawHead() {
    using namespace pal;
    restore({520, 0, 840, 58});
    RectF r = pill(); bool pre = view == V_PRE;
    g.rrect(r, 15, hex(0x0D0814, .6f)); g.rrectLine({r.x + .5f, r.y + .5f, r.w - 1, r.h - 1}, 15, 1, pre ? hex(0xC9F26B, .5f) : hex(0xE9DCFF, hot.k == H_PRESET ? .32f : .14f));
    for (int d = 0; d < 2; d++) { float x = d ? r.x + r.w - 18 : r.x + 18, w = d ? 3.f : -3.f, m = r.y + 15; Col c = hot.k == (d ? H_NEXT : H_PREV) ? hi : mid; g.line(x - w / 2, m - 4.5f, x + w / 2, m, 1.8f, c); g.line(x + w / 2, m, x - w / 2, m + 4.5f, 1.8f, c); }
    char t[104]; g.fit(F_TEXT, 14.5f, host->presetName(), r.w - 92, t, 100); if (host->modified()) strcat(t, " *");
    g.text(F_TEXT, 14.5f, r.x + r.w / 2, r.y + 20, t, hi, CENTER);
    // A/B
    RectF a = abR(); int ab = host->abIndex(); g.rrect(a, 13, hex(0x0D0814, .6f)); g.rrectLine({a.x + .5f, a.y + .5f, a.w - 1, a.h - 1}, 12.5f, 1, hex(0xE9DCFF, hot.k == H_AB ? .32f : .14f));
    g.rrectV({a.x + 2 + ab * 28.f, a.y + 2, 28, 22}, 11, hex(0xB99BFF), hex(0x8F6BEA));
    g.text(F_BOLD, 13, a.x + 16, a.y + 17.4f, "A", ab ? mid : dark, CENTER); g.text(F_BOLD, 13, a.x + 44, a.y + 17.4f, "B", ab ? dark : mid, CENTER);
    a = cpR(); bool h = hot.k == H_COPY; g.rrectLine({a.x + .5f, a.y + .5f, a.w - 1, a.h - 1}, 12.5f, 1, hex(0xE9DCFF, h ? .32f : .14f));
    { Col c = h ? hi : mid; float x = a.x + 18, y = a.y + 13; g.rrectLine({x - 7, y - 6, 8, 9}, 2, 1.4f, c); g.rrect({x - 2.5f, y - 2.5f, 9.5f, 10}, 2.5f, hex(0x1D1429)); g.rrectLine({x - 1.5f, y - 2, 8, 9}, 2, 1.4f, c); }
    char z[8]; snprintf(z, 8, "%d%%", zoom); a = zmR(); h = hot.k == H_ZOOM || menu == MN_ZOOM;
    g.rrectLine({a.x + .5f, a.y + .5f, a.w - 1, a.h - 1}, 12.5f, 1, hex(0xE9DCFF, h ? .32f : .14f)); g.text(F_TEXT, 13, a.x + a.w / 2, a.y + 17.4f, z, h ? hi : mid, CENTER);
    a = byR(); bool by = on(P_BYPASS); h = hot.k == H_BYPASS;
    if (by) g.rrectV(a, 13, hex(0xFFA294), hex(0xF0705F)); else g.rrectLine({a.x + .5f, a.y + .5f, a.w - 1, a.h - 1}, 12.5f, 1, hex(0xE9DCFF, h ? .32f : .14f));
    g.text(F_TEXT, 13, a.x + a.w / 2, a.y + 17.4f, "Bypass", by ? hex(0x2A0D0A) : h ? hi : mid, CENTER);
    headDirty = false;
  }
  const char* helpText() {
    if (toastT > 0) return toast;
    Hit h = drag.k ? drag : hot;
    switch (h.k) {
      case H_KNOB: return helpOf(kid(kn[h.i]));
      case H_VALUE: return "Doble clic para escribir el valor exacto.";
      case H_NODE: return isCut(h.i) ? "Arrastra para mover el corte. Rueda del mouse: 12, 24 o 48 dB por octava. Doble clic: apagar." : bandQ(h.i) >= 0 ? "Arrastra para mover la banda. Rueda del mouse: ancho (Q). Shift: ajuste fino. Doble clic: a cero." : "Arrastra para mover la banda. Shift: ajuste fino. Doble clic: a cero.";
      case H_POWER: return helpOf(md[h.i].on);
      case H_EQPOWER: return helpOf(P_EQ_ON);
      case H_TAB: return h.i == 0 ? "Tune: mira la nota que cantas y a cuál te lleva." : h.i == 1 ? "EQ: curva de ecualización y analizador en vivo." : "Dynamics: mira el nivel en vivo y arrastra los umbrales del gate y del compresor.";
      case H_KAUTO: return "Auto: canta una parte de tu canción y haz clic. Reconoce la tonalidad de lo que cantaste.";
      case H_BOX: return helpOf(menuParam(MN_KEY + h.i));
      case H_MITEM: return menu == MN_ZOOM || !menu ? "Tamaño de la ventana." : helpOf(menuParam(menu));
      case H_VOICE: return helpOf(P_DB_V1);
      case H_BTN: return helpOf(bt[h.i].id);
      case H_IAUTO: return "Auto: canta o dale play unos segundos y haz clic. Pone tu voz al volumen para el que están hechos los presets.";
      case H_AUTO: return "Auto: deja sonar tu pista unos segundos y haz clic. Mide el ruido y pone el Threshold justo encima.";
      case H_PREV: case H_NEXT: return "Preset anterior o siguiente.";
      case H_PRESET: return "Abre los presets. El asterisco indica que ya le hiciste cambios.";
      case H_ZOOM: return "Tamaño de la ventana.";
      case H_BYPASS: return helpOf(P_BYPASS);
      case H_ITEM: case H_UITEM: return "Clic para cargar. Volver te deja como estabas al abrir esta lista.";
      case H_BACK: return "Volver: recupera los ajustes que tenías al abrir los presets.";
      case H_INIT: return "Init: devuelve todo a cero, también Tune, Gate y los volúmenes de entrada y salida.";
      case H_SAVE: return "Guarda tus ajustes como preset propio, disponible en todos tus proyectos.";
      case H_FOLDER: return "Abre la carpeta de tus presets, para copiarlos, borrarlos o compartirlos.";
      case H_AB: return "A/B: compara dos versiones de tus ajustes. Lo que muevas queda en la que esté activa.";
      case H_COPY: return host->abIndex() ? "Copia los ajustes de B en A." : "Copia los ajustes de A en B.";
      case H_GLINE: return helpOf(P_GA_THR);
      case H_CLINE: return helpOf(P_CO_THR);
      case H_PEAK: return "Pico máximo alcanzado. Clic para reiniciarlo.";
    }
    if (idle) return "Para empezar: canta o dale play, toca Auto debajo de In y elige un preset arriba. Para afinar, enciende Tune y pon tu Key.";
    return "Arrastra las perillas hacia arriba o abajo. Shift: ajuste fino. Doble clic: valor original. Clic derecho: más opciones.";
  }
  void drawHelp() {
    using namespace pal;
    restore({0, 664, 1218, 40});
    g.text(F_TEXT, 12.5f, 22, 688, helpText(), toastT > 0 ? lime : dim);
    char t[24]; strcpy(t, "CPU "); strcpy(putNum(t + 4, cpuShown * .1, 1, false), "%");
    if (cpuShown >= 0) g.text(F_TEXT, 12.5f, 1206, 688, t, dim, RIGHT);
    helpDirty = false;
  }
  void say(const char* t, int ticks = 150) { snprintf(toast, sizeof toast, "%s", t); toastT = ticks; helpDirty = true; }
  bool idle = false;  // todavia no hay ningun efecto encendido: la ayuda dice por donde empezar
  bool nothingOn() { static const short I[] = {P_TU_ON, P_GA_ON, P_CO_ON, P_SA_ON, P_AI_ON, P_DB_ON, P_DE_ON, P_RE_ON}; for (short id : I) if (on(id)) return false; return true; }

  // ---------------------------------------------------------- animacion
  bool spectrum() {
    unsigned w = e->specW.load(std::memory_order_acquire);
    bool moved = w != lastW; lastW = w; float peak = 0;
    if (moved) for (int i = 0; i < 4096; i++) { float v = e->spec[(w - 4096 + i) & (Engine::SPN - 1)]; float a = fabsf(v); if (a > peak) peak = a; unsigned r = i; r = (r & 0x555) << 1 | (r >> 1 & 0x555); r = (r & 0x333) << 2 | (r >> 2 & 0x333); r = (r & 0x0f0) | (r & 0x00f) << 8 | (r >> 8 & 0x00f); re[r] = v * win[i]; im[r] = 0; }
    const bool sig = peak > 1e-5f;
    if (sig) {
      for (int len = 2; len <= 4096; len <<= 1) { int h = len / 2, st = 4096 / len; for (int i = 0; i < 4096; i += len) for (int k = 0; k < h; k++) { float c = tw[2 * k * st], d = tw[2 * k * st + 1], a = re[i + k + h] * c - im[i + k + h] * d, b = re[i + k + h] * d + im[i + k + h] * c; re[i + k + h] = re[i + k] - a; im[i + k + h] = im[i + k] - b; re[i + k] += a; im[i + k] += b; } }
      for (int k = 0; k <= 2048; k++) mag[k] = (re[k] * re[k] + im[k] * im[k]) * (1.f / (1024.f * 1024.f));
      mag[2049] = 0;
    }
    bool any = false; const float ks = 4096.f / (float)(e->fs > 0 ? e->fs : 44100);
    for (int i = 0; i < nc; i++) {
      float d = -120;
      if (sig) {
        float k0 = kLo[i] * ks, k1 = kLo[i + 1] * ks, m = 0;
        if (k1 - k0 < 1) { int a = (int)k0; float t = k0 - a; t = t * t * (3 - 2 * t); if (a < 2048) m = mag[a] + (mag[a + 1] - mag[a]) * t; }
        else for (int a = (int)k0; a <= (int)k1 && a <= 2048; a++) if (mag[a] > m) m = mag[a];
        d = m > 1e-12f ? 3.0103f * flog2(m) + 4.f * flog2(kLo[i] * .001f) : -120;  // pendiente visual de 4 dB/oct
        if (d < -120) d = -120;
      }
      sp[i] = d > sp[i] ? sp[i] + (d - sp[i]) * .55f : fmaxf(sp[i] - 1.7f, d);
      if (sp[i] > -84) any = true;
    }
    return any;
  }
  bool history() {  // hay algo que mostrar en Dynamics?
    unsigned w = e->histW.load(std::memory_order_acquire); if (w == lastH) return dynLive;
    lastH = w; for (int i = 1; i < 800; i++) if (e->hist[(w - i) & (Engine::HN - 1)].in > 2e-4f) return true;
    return false;
  }

  // se llama ~30 veces por segundo; deja en dirty[] solo lo que cambio
  void tick() {
    nd = 0; g.px = fb;
    if (menuShown) uncover();
    if (all) { g.noClip(); memcpy(fb, bg, (size_t)W * H * 4); headDirty = dispDirty = helpDirty = true; }
    int hk = (host->modified() ? 1 : 0) | (on(P_BYPASS) ? 2 : 0) | (host->abIndex() ? 4 : 0) | (host->presetIndex() + 1) << 3; for (const char* q = host->presetName(); *q; q++) hk = (int)((unsigned)hk * 33u + (unsigned char)*q);
    if (hk != headKey) { headKey = hk; headDirty = true; if (view == V_PRE) dispDirty = true; }
    if (headDirty) drawHead();
    // pantalla
    bool ch = false;
    for (int i = 0; i < 18; i++) { int id = i < 16 ? P_EQ_ON + i : i == 16 ? P_HP_S : P_LP_S; if (id > P_LP_F && i < 16) continue; double v = host->get(id); if (v != eqShown[i]) { eqShown[i] = v; ch = true; } }
    if (ch || all) { computeCurve(); if (view == V_EQ) dispDirty = true; }
    if (view == V_EQ) { bool l = spectrum(); if (l || l != specLive) dispDirty = true; specLive = l; }
    if (view == V_DYN) {
      unsigned was = lastH; bool l = history(); if (l != dynLive || (l && lastH != was)) dispDirty = true; dynLive = l;
      double k = host->get(P_GA_THR) + 2 * on(P_GA_ON) + 8 * host->get(P_CO_THR) + 16 * on(P_CO_ON); if (k != dynKey) { dynKey = k; dispDirty = true; }
    }
    trackNote();
    if (view == V_NOTE) {
      const unsigned w = e->histW.load(std::memory_order_acquire); if (w != lastN) { noteLive = false; for (int i = 1; i < FR; i++) if (e->hist[(w - i) & (Engine::HN - 1)].note > 0) { noteLive = true; break; } if (noteLive || lastLive) dispDirty = true; lastLive = noteLive; lastN = w; }
      const int k = ((int)P(P_TU_KEY) + 12 * (int)P(P_TU_SCALE)) * 8 + on(P_TU_ON) + 2 * on(P_DB_ON); if (k != notesKey) { notesKey = k; dispDirty = true; }
    }
    if (view == V_PRE && host->canRevert() != revShown) dispDirty = true;
    if (dispDirty) drawDisplay();
    // controles
    for (int i = 0; i < nk; i++) {
      Knob& q = kn[i]; int id = kid(q); bool a = q.on < 0 || on(q.on), h = ((hot.k == H_KNOB || hot.k == H_VALUE) && hot.i == i) || drag.is(H_KNOB, i);
      if (all || q.shown != host->get(id) || q.shownId != id || q.shownOn != a || q.shownHot != h || (h && hotCh)) drawKnob(q);
    }
    bool co = on(P_CO_ON), ai = on(P_AI_ON);
    for (int i = 0; i < MD_N; i++) { bool a = on(md[i].on), h = hot.is(H_POWER, i); if (all || a != md[i].shown || h != md[i].hot) { if (a != md[i].shown || all) { if (i == MD_GA) { drawAuto(); drawGateState(); } if (i == MD_CO) shownGr = -1; if (i == MD_AI) shownDs = -1; } drawTitle(i); } }
    if (all || (hotCh && (hot.k == H_KAUTO || wasHot.k == H_KAUTO))) drawKAuto();
    if (all || (hotCh && (hot.k == H_IAUTO || wasHot.k == H_IAUTO))) drawIAuto();
    if (all || gaugeState() != gaugeKey) drawGauge();
    if (all || keysState() != keysKey) drawKeys();
    for (int i = 0; i < 2; i++) if (all || boxState(i) != boxKey[i]) drawBox(i);
    for (int v = 0; v < 2; v++) if (all || voiceState(v) != voiceKey[v]) drawVoice(v);
    for (int i = 0; i < nb; i++) { double v = host->get(bt[i].id); int st = (bt[i].val < 0 ? v >= .5 : (int)toPlain(bt[i].id, v) == bt[i].val) | on(bt[i].on) << 1 | hot.is(H_BTN, i) << 2; if (all || st != bt[i].state) drawBtn(i); }
    if (autoDirty || (hotCh && (hot.k == H_AUTO || wasHot.k == H_AUTO))) { autoDirty = false; drawAuto(); }
    { int st = !on(P_GA_ON) ? 0 : e->gateOpen.load(std::memory_order_relaxed) ? 2 : 1; if (st != gateState) drawGateState(); }
    { double pl[P_COUNT]; pl[P_DE_SYNC] = on(P_DE_SYNC); pl[P_DE_DIV] = P(P_DE_DIV); pl[P_DE_TIME] = P(P_DE_TIME); int ms = (pl[P_DE_SYNC] > .5 ? (int)(DelayFx::timeMs(pl, e->uiBpm.load()) + .5) : 0) * 2 + on(P_DE_ON); if (all || ms != msShown) drawMs(); }
    // medidores
    for (int m = 0; m < 2; m++) {
      bool d = all; std::atomic<float>* src = m ? e->pkOut : e->pkIn;
      for (int c = 0; c < 2; c++) { float v = src[c].exchange(0, std::memory_order_relaxed); lv[m][c] = fmaxf(v, lv[m][c] * .84f); hold[m][c] = fmaxf(v, hold[m][c] * .985f); if (v > peak[m]) peak[m] = v; d |= (int)(mt(lin2dB(lv[m][c])) * MH * s) != barPx[m * 4 + c] || (int)(mt(lin2dB(hold[m][c])) * MH * s) != barPx[m * 4 + 2 + c]; }
      if (!m) { bool en = on(P_GA_ON), h = hot.k == H_GLINE || drag.k == H_GLINE; d |= shownThr != host->get(P_GA_THR) + en * 2 + h * 4; }
      if (d) drawMeter(m);
      if (all || peak[m] != shownPk[m] || (hotCh && (hot.is(H_PEAK, m) || wasHot.is(H_PEAK, m)))) drawPeak(m);
    }
    float gr = co ? e->grDb.load(std::memory_order_relaxed) : 0, ds = ai ? e->dsDb.load(std::memory_order_relaxed) : 0;
    fGr = gr > fGr ? gr : fGr + (gr - fGr) * .35f; fDs = ds > fDs ? ds : fDs + (ds - fDs) * .3f;
    if (fGr < .02f) fGr = 0; if (fDs < .02f) fDs = 0;
    if (all || fabsf(fGr - shownGr) > .04f || (fGr == 0) != (shownGr == 0)) drawGr();
    { bool en = ai && P(P_AI_DEESS) > .5; if (all || fabsf(fDs - shownDs) > .05f || (fDs == 0) != (shownDs == 0) || en != dsOn) { dsOn = en; drawDs(); } }
    // ayuda
    { const bool q = nothingOn(); if (q != idle) { idle = q; helpDirty = true; } }
    cpu += (e->load.load(std::memory_order_relaxed) * 1000 - cpu) * .06f; if (++cpuT >= 20) { cpuT = 0; int c = (int)(cpu + .5f); if (c != cpuShown) { cpuShown = c; helpDirty = true; } }
    if (toastT > 0 && --toastT == 0) helpDirty = true;
    if (helpDirty) drawHelp();
    if (menu) cover();
    if (all) { nd = 1; dirty[0] = {0, 0, W, H}; }
    all = hotCh = false; g.noClip();
  }
  bool revShown = false; int headKey = -1; double dynKey = -1; bool dsOn = false, hotCh = false, lastLive = false; Hit wasHot = {0, 0};

  // -------------------------------------------------------------- raton
  Hit boxAt(float x, float y) const {
    for (int i = 0; i < 2; i++) if (boxR(i).has(x, y)) return {H_BOX, i};
    for (int v = 0; v < 2; v++) { const RectF c = voiceR(v); if (RectF{c.x + 22, c.y, c.w - 44, c.h}.has(x, y)) return {H_BOX, 2 + v}; }
    return {H_NONE, 0};
  }
  Hit hit(float x, float y) {
    if (menu) {  // con la lista abierta solo cuentan sus renglones y los botones que abren listas
      const RectF r = menuR(); if (r.has(x, y)) { const int i = (int)((y - r.y - 5) / MI); return {H_MITEM, i < 0 ? 0 : i >= menuN() ? menuN() - 1 : i}; }
      return zmR().has(x, y) ? Hit{H_ZOOM, 0} : boxAt(x, y);
    }
    RectF p = pill();
    if (p.has(x, y)) return {x < p.x + 36 ? H_PREV : x > p.x + p.w - 36 ? H_NEXT : H_PRESET, 0};
    if (abR().has(x, y)) return {H_AB, 0};
    if (cpR().has(x, y)) return {H_COPY, 0};
    if (zmR().has(x, y)) return {H_ZOOM, 0};
    if (byR().has(x, y)) return {H_BYPASS, 0};
    if (dsp.has(x, y)) {
      if (view == V_PRE) {
        if (closeR().has(x, y)) return {H_CLOSE, 0};
        if (initR().has(x, y)) return {H_INIT, 0};
        if (backR().has(x, y)) return {H_BACK, 0};
        if (saveR().has(x, y)) return {H_SAVE, 0};
        if (folderR().has(x, y)) return {H_FOLDER, 0};
        int row[C_COUNT] = {}; for (int i = 1; i < kNumPresets; i++) { int c = kPresets[i].cat; if (itemR(c, row[c]++).has(x, y)) return {H_ITEM, i}; }
        int n = host->userCount(); for (int i = 0; i < UROWS - 1 && i + uScroll < n; i++) if (itemR(C_COUNT, i).has(x, y)) return {H_UITEM, i + uScroll};
        return {H_DISPLAY, 0};
      }
      if (view == V_EQ && RectF{tabX(3) - 9, dsp.y + 5, 24, 28}.has(x, y)) return {H_EQPOWER, 0};
      for (int i = 0; i < 3; i++) if (RectF{tabX(i) - 9, dsp.y + 5, tabX(i + 1) - tabX(i) - 2, 28}.has(x, y)) return {H_TAB, i};
      if (view == V_EQ) { int b = -1; float bd = 15 * 15; for (int i = 0; i < 6; i++) { float a, c; nodePos(i, a, c); float d = (a - x) * (a - x) + (c - y) * (c - y); if (sel == i) d *= .6f; if (d < bd) { bd = d; b = i; } } if (b >= 0) return {H_NODE, b}; }
      else if (view == V_DYN) { float a = fabsf(y - lineY(P_GA_THR)), b = fabsf(y - lineY(P_CO_THR)); if (a < 9 || b < 9) { if (a < 9 && b < 9) return {x < plot.x + plot.w * .5f ? H_GLINE : H_CLINE, 0}; return {a < 9 ? H_GLINE : H_CLINE, 0}; } }
      return {H_DISPLAY, 0};
    }
    if (kautoR().has(x, y)) return {H_KAUTO, 0};
    if (iautoR().has(x, y)) return {H_IAUTO, 0};
    { const Hit b = boxAt(x, y); if (b.k) return b; }
    if (keysR().has(x, y)) return {H_BOX, 0};  // apretar el piano tambien abre la lista de notas
    for (int v = 0; v < 2; v++) if (voiceR(v).has(x, y)) return {H_VOICE, v * 2 + (x > voiceR(v).x + voiceR(v).w / 2)};
    for (int i = 0; i < MD_N; i++) { float x0 = md[i].r.x + (i < MD_CO ? 14 : 15), w = 26 + g.textW(F_BOLD, 17, md[i].title); if (RectF{x0 - 6, md[i].r.y + 10, w + 6, 28}.has(x, y)) return {H_POWER, i}; }
    if (autoR().has(x, y)) return {H_AUTO, 0};
    for (int i = 0; i < nb; i++) if (bt[i].r.has(x, y)) return {H_BTN, i};
    for (int i = 0; i < nk; i++) { if (valueRect(kn[i]).has(x, y)) return {H_VALUE, i}; }
    for (int i = 0; i < nk; i++) { Knob& k = kn[i]; float r = k.r + 9; if (RectF{k.cx - r, k.cy - r, 2 * r, k.ly + 2 - (k.cy - r)}.has(x, y)) return {H_KNOB, i}; }
    if (RectF{inC.x - 6, MY - 8, 66, MH + 14}.has(x, y)) { float t = MY + MH - mt((float)P(P_GA_THR)) * MH; if (fabsf(y - t) < 9) return {H_GLINE, 1}; }
    for (int k = 0; k < 2; k++) if (RectF{k ? outC.x : inC.x, 266, 52, 18}.has(x, y)) return {H_PEAK, k};
    return {H_NONE, 0};
  }
  float lineY(int id) { float y = dy(P(id)), m = plot.y + plot.h - 1; return y > m ? m : y; }
  void setHot(Hit h) {
    if (!(h != hot)) return;
    auto inDisp = [](int k) { return k == H_NODE || k == H_ITEM || k == H_UITEM || k == H_EQPOWER || k == H_TAB || k == H_SAVE || k == H_FOLDER || k == H_CLOSE || k == H_INIT || k == H_BACK || k == H_GLINE || k == H_CLINE; };
    if (inDisp(h.k) || inDisp(hot.k)) dispDirty = true;
    auto inHead = [](int k) { return k == H_PREV || k == H_NEXT || k == H_PRESET || k == H_AB || k == H_COPY || k == H_ZOOM || k == H_BYPASS; };
    if (inHead(h.k) || inHead(hot.k)) headDirty = true;
    wasHot = hot; hot = h; hotCh = helpDirty = true;
    if (toastT > 0 && toastT < 110) toastT = 0;
  }
  void once(int id, double v) { host->begin(id); host->perform(id, v); host->end(id); }
  void toggle(int id) { once(id, on(id) ? 0 : 1); }
  void wake(int o) { if (o >= 0 && !on(o)) once(o, 1); }  // tocar un control enciende su modulo
  void setView(View v) { if (v != view) { if (v == V_PRE) { back = view; host->refreshUser(); host->snapshot(); } view = v; for (int i = 0; i < nc; i++) sp[i] = -120; dispDirty = headDirty = helpDirty = true; } }
  void focusDyn(int o) { if (view == V_PRE) return; if (o == P_GA_ON || o == P_CO_ON) setView(V_DYN); else if (o == P_TU_ON) setView(V_NOTE); }  // la pantalla acompaña a lo que estas ajustando
  void grab(Hit h, int a, int b) { drag = h; dA = a; dB = b; dragV = host->get(a); host->begin(a); if (b >= 0) { dragV2 = host->get(b); host->begin(b); } helpDirty = true; }
  // Todos los presets esperan la voz a un mismo nivel: con esto suenan igual con cualquier microfono
  void autoIn() {
    double g; if (!e->autoInput(&g)) { say("Todavía no hay voz para medir: canta o dale play unos segundos y vuelve a tocar Auto."); return; }
    const bool low = g > 24.5; g = g > 24 ? 24 : g < -24 ? -24 : g; const double d = g - P(P_IN); char a[32], m[160];
    if (low) { once(P_IN, 1); say("Input al máximo y tu voz sigue bajita: súbele a la ganancia de tu micrófono o interfaz.", 280); return; }
    if (fabs(d) < 1) { say("Tu volumen de entrada ya está bien."); return; }
    once(P_IN, toNorm(P_IN, g)); peak[0] = 0;
    if (on(P_GA_ON)) { double t = P(P_GA_THR) + d; once(P_GA_THR, toNorm(P_GA_THR, t < -80 ? -80 : t > 0 ? 0 : t)); }  // el gate sigue cortando en el mismo punto
    strcpy(putNum(a, g, 1, true), " dB"); snprintf(m, sizeof m, "Input en %s: tu voz quedó al volumen que piden los presets.%s", a, on(P_GA_ON) ? " El gate se movió igual." : ""); say(m);
  }
  // Al cargar un preset, si la grabacion no le ayuda, dice que tocar. Una sola vez cada aviso
  void tips() {
    double g, t, n; char a[32], m[160]; if (!on(P_CO_ON)) return;
    if (!tipIn && e->autoInput(&g) && fabs(g - P(P_IN)) > 8) { tipIn = true; say(g > P(P_IN) ? "Tu voz entra muy bajita. Toca Auto debajo de In para que el preset suene como debe." : "Tu voz entra muy fuerte. Toca Auto debajo de In para que el preset suene como debe.", 280); return; }
    if (!tipNoise && !on(P_GA_ON) && e->autoThreshold(&t, &n, P(P_IN)) && n > -58) { tipNoise = true; strcpy(putNum(a, n, 0, false), " dB"); snprintf(m, sizeof m, "Tu grabación tiene ruido de fondo (%s). Toca Auto en el Gate para limpiar las pausas.", a); say(m, 280); }
  }
  bool tipIn = false, tipNoise = false;
  void autoGate() {
    double t, n; char m[128];
    if (!e->autoThreshold(&t, &n, P(P_IN))) { say("Todavía no hay audio para medir: dale play unos segundos (o habla al micrófono) y vuelve a tocar Auto."); return; }
    wake(P_GA_ON); once(P_GA_THR, toNorm(P_GA_THR, t)); focusDyn(P_GA_ON);
    char a[32], b[32]; strcpy(putNum(a, t, 0, false), " dB"); strcpy(putNum(b, n, 0, false), " dB");
    if (n <= -89) { strcpy(note, "sin ruido"); snprintf(m, sizeof m, "Casi no hay ruido de fondo. Dejé el Threshold en %s para limpiar las pausas.", a); }
    else { snprintf(note, sizeof note, "ruido en %s", b); snprintf(m, sizeof m, "Tu ruido está en %s. Threshold en %s. Si corta palabras, bájalo un poco.", b, a); }
    say(m); autoDirty = true;
  }
  bool autoDirty = false;
  // flechas: recorren los de fabrica y luego los propios. Init queda fuera porque borra tambien el gate y los volumenes
  void stepPreset(bool next) {
    host->refreshUser();
    int f = kNumPresets - 1, n = f + host->userCount(), k = host->presetIndex() - 1;
    if (k < -1) { k = -1; for (int i = 0; i < host->userCount(); i++) if (!strcmp(host->userName(i), host->presetName())) k = f + i; }
    k = next ? (k + 1) % n : k <= 0 ? n - 1 : k - 1;
    if (k < f) host->loadPreset(k + 1); else host->loadUser(k - f);
    tips();
  }

  void down(float x, float y, bool dbl, bool ctrl) {
    if (drag.k) up();
    Hit h = hit(x, y); lx = x; ly = y; setHot(h);
    if (menu) {  // un clic fuera solo la cierra; sobre otro boton de lista, abre esa
      const int m = menu, o = h.k == H_BOX ? MN_KEY + h.i : h.k == H_ZOOM ? (int)MN_ZOOM : (int)MN_NONE; setMenu(MN_NONE);
      if (h.k == H_MITEM) choose(m, h.i); else if (o != MN_NONE && o != m) setMenu(o);
      return;
    }
    switch (h.k) {
      case H_KNOB: case H_VALUE: {
        Knob& k = kn[h.i]; int id = kid(k);
        if (h.k == H_VALUE && dbl) { host->editValue(id, valueRect(k)); break; }
        if (dbl || ctrl) { once(id, defNorm(id)); break; }
        wake(k.on); focusDyn(k.on); grab({H_KNOB, h.i}, id, -1); break;
      }
      case H_NODE: {
        int b = h.i; sel = b; dispDirty = true;
        if (dbl || ctrl) { int id = bandG(b) >= 0 ? bandG(b) : bandF(b); once(id, defNorm(id)); if (bandQ(b) >= 0) once(bandQ(b), defNorm(bandQ(b))); break; }
        wake(P_EQ_ON); grab(h, bandF(b), bandG(b)); break;
      }
      case H_GLINE: if (dbl || ctrl) once(P_GA_THR, defNorm(P_GA_THR)); else { wake(P_GA_ON); grab(h, P_GA_THR, -1); if (h.i) focusDyn(P_GA_ON); } break;
      case H_CLINE: if (dbl || ctrl) once(P_CO_THR, defNorm(P_CO_THR)); else { wake(P_CO_ON); grab(h, P_CO_THR, -1); } break;
      case H_POWER: toggle(md[h.i].on); if (on(md[h.i].on)) focusDyn(md[h.i].on); break;
      case H_EQPOWER: toggle(P_EQ_ON); break;
      case H_TAB: setView(tabView(h.i)); break;
      case H_BOX: setMenu(MN_KEY + h.i); break;
      case H_KAUTO: {
        int k, sc; char t[128]; if (!e->tune.guessKey(&k, &sc)) { say(e->tune.khSec < 3 ? "Canta una parte de tu canción y vuelve a tocar Auto." : "Todavía no estoy seguro de la tonalidad. Canta una parte más larga y vuelve a tocar Auto."); break; }
        wake(P_TU_ON); focusDyn(P_TU_ON); once(P_TU_KEY, toNorm(P_TU_KEY, k)); once(P_TU_SCALE, toNorm(P_TU_SCALE, sc));
        snprintf(t, sizeof t, "Lo que cantaste está en %s %s. Si tu beat dice otra cosa, cámbialo en Key y Scale.", kKeys[k], kScales[sc]); say(t); break;
      }
      case H_VOICE: { wake(P_DB_ON); const int id = h.i / 2 ? P_DB_V2 : P_DB_V1, k = ((int)P(id) + (h.i % 2 ? 1 : IV_COUNT - 1)) % IV_COUNT; once(id, toNorm(id, k)); hintKey(); break; }
      case H_AUTO: autoGate(); break;
      case H_IAUTO: autoIn(); break;
      case H_BTN: { Btn& b = bt[h.i]; bool was = on(b.on); wake(b.on); if (b.val >= 0) once(b.id, toNorm(b.id, b.val)); else if (was || !on(b.id)) toggle(b.id); break; }
      case H_PREV: case H_NEXT: stepPreset(h.k == H_NEXT); break;
      case H_PRESET: setView(view == V_PRE ? back : V_PRE); break;
      case H_CLOSE: setView(back); break;
      case H_INIT: host->loadPreset(0); note[0] = 0; autoDirty = dispDirty = true; break;
      case H_BACK: if (host->canRevert()) { host->revert(); say("Listo: tus ajustes están como antes de abrir los presets."); } dispDirty = true; break;
      case H_ITEM: host->loadPreset(h.i); tips(); hintKey(); dispDirty = true; break;
      case H_UITEM: if (h.i < host->userCount()) host->loadUser(h.i); tips(); dispDirty = true; break;
      case H_SAVE: { int r = host->savePreset(); dispDirty = headDirty = true; if (r > 0) say("Preset guardado. Lo tienes en todos tus proyectos."); else if (r < 0) say("No se pudo guardar el preset. Revisa que la carpeta Documentos permita escribir."); break; }
      case H_FOLDER: host->openFolder(); break;
      case H_ZOOM: setMenu(MN_ZOOM); break;
      case H_BYPASS: toggle(P_BYPASS); break;
      case H_AB: host->abSwitch(); headDirty = true; break;
      case H_COPY: host->abCopy(); say(host->abIndex() ? "Listo: A quedó igual que B." : "Listo: B quedó igual que A."); break;
      case H_PEAK: peak[h.i] = 0; break;
      default: if (sel >= 0) { sel = -1; dispDirty = true; }
    }
  }
  void move(float x, float y, bool fine) {
    if (drag.k == H_NONE) { if (pressed && fabsf(x - lx) + fabsf(y - ly) > 8) slid = true; setHot(hit(x, y)); return; }
    float dx = x - lx, dy_ = y - ly; lx = x; ly = y; double m = fine ? .15 : 1;
    if (drag.k == H_KNOB) {
      dragV = clamp01(dragV + (dx * .35 - dy_) / 190 * m);
      double v = dragV; int st = stepCount(dA); if (st) v = floor(v * st + .5) / st;
      if (v != host->get(dA)) host->perform(dA, v);
    } else if (drag.k == H_NODE) {
      dragV = clamp01(dragV + dx / plot.w * m);
      if (dragV != host->get(dA)) host->perform(dA, dragV);
      if (dB >= 0) { dragV2 = clamp01(dragV2 - dy_ / plot.h * 42 / 36 * m); double v = fabs(dragV2 - .5) < .004 ? .5 : dragV2; if (v != host->get(dB)) host->perform(dB, v); }
    } else if (drag.k == H_GLINE || drag.k == H_CLINE) {
      const ParamDef& p = kParams[dA]; double d;
      if (drag.i) { float c = mt((float)toPlain(dA, dragV)) - (float)(dy_ / MH * m); d = mtInv(c < 0 ? 0 : c > .92f ? .92f : c); dragV = toNorm(dA, d); }
      else dragV = clamp01(dragV - dy_ / plot.h * 75 / (p.hi - p.lo) * m);
      if (dragV != host->get(dA)) host->perform(dA, dragV);
    }
  }
  void up() {
    if (drag.k == H_NONE) return;
    int a = dA, b = dB; drag = {0, 0}; dA = dB = -1;
    host->end(a); if (b >= 0) host->end(b);
    dispDirty = helpDirty = hotCh = true;
  }
  void leave() { if (drag.k == H_NONE) setHot({0, 0}); }
  void release() { const bool p = pressed && slid; pressed = false; if (menu && p && hot.k == H_MITEM) { const int m = menu, i = hot.i; setMenu(MN_NONE); choose(m, i); } }  // apretar, arrastrar hasta la nota y soltar
  void hintKey() {  // armonias sin tonalidad: avisa como dejarlas en la escala
    auto h = [&](int id) { const int k = (int)P(id); return k && k != IV_UNI && k != IV_D8 && k != IV_U8; };
    if (on(P_DB_ON) && (int)P(P_TU_SCALE) == 0 && (h(P_DB_V1) || h(P_DB_V2))) say("Elige Key y Scale en el Tune para que las armonías caigan en tu tonalidad.");
  }
  bool wheel(float x, float y, float d, bool fine) {
    if (drag.k != H_NONE || menu) return true;
    Hit h = hit(x, y); int id = -1; double st = fine ? .005 : .025;
    if (h.k == H_KNOB || h.k == H_VALUE) { id = kid(kn[h.i]); wake(kn[h.i].on); focusDyn(kn[h.i].on); }
    else if (h.k == H_VOICE) { id = h.i / 2 ? P_DB_V2 : P_DB_V1; wake(P_DB_ON); }
    else if (h.k == H_BOX) { id = menuParam(MN_KEY + h.i); wake(h.i < 2 ? P_TU_ON : P_DB_ON); }
    else if (h.k == H_GLINE) { id = P_GA_THR; wake(P_GA_ON); st = fine ? .0025 : .0125; }
    else if (h.k == H_CLINE) { id = P_CO_THR; wake(P_CO_ON); st *= .67; }
    else if (dsp.has(x, y)) {
      if (view == V_PRE) { scrollBy(d > 0 ? -1 : 1); dispDirty = true; return true; }
      if (view == V_EQ) { int b = h.k == H_NODE ? h.i : sel; if (b >= 0) { id = bandQ(b); if (h.k == H_NODE) sel = b; st *= 1.6; dispDirty = true; if (id < 0) return true; } }
    }
    if (id < 0) return false;
    if (stepCount(id)) { st = 1. / stepCount(id); d = d > 0 ? 1.f : -1.f; }
    double v = clamp01(host->get(id) + d * st); if (v != host->get(id)) once(id, v);
    return true;
  }
  void context(float x, float y) {
    if (menu) { setMenu(MN_NONE); return; }
    Hit h = hit(x, y);
    if (h.k == H_KNOB || h.k == H_VALUE) host->menu(kid(kn[h.i]), x, y);
    else if (h.k == H_NODE) { sel = h.i; dispDirty = true; host->menu(bandG(h.i) >= 0 ? bandG(h.i) : bandF(h.i), x, y); }
    else if (h.k == H_GLINE) host->menu(P_GA_THR, x, y);
    else if (h.k == H_CLINE) host->menu(P_CO_THR, x, y);
    else if (h.k == H_BOX) host->menu(menuParam(MN_KEY + h.i), x, y);
    else if (h.k == H_KAUTO) host->menu(P_TU_KEY, x, y);
    else if (h.k == H_VOICE) host->menu(h.i / 2 ? P_DB_V2 : P_DB_V1, x, y);
    else if (h.k == H_POWER) host->menu(md[h.i].on, x, y);
    else if (h.k == H_BTN) host->menu(bt[h.i].id, x, y);
  }
};
