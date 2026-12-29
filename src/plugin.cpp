// K7da Effect - envoltura VST3 (componente y controlador en un solo objeto) y ventana de Windows
#include "ui.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstcontextmenu.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vstspeaker.h"
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#else
#include <time.h>
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;
using FUnknownPrivate::iidEqual;

#define K7_VERSION "1.3.0"
static const TUID kCid = INLINE_UID(0x4B374441, 0x9C2E4F17, 0xA36D51E8, 0x07BB2F9A);
static std::atomic<int> gZoom{0};  // ultimo tamaño elegido en esta sesion (0 = segun la pantalla)

static void toU16(const char* s, char16* d, int cap) {
  int n = 0;
  while (*s && n < cap - 1) d[n++] = (char16)Gfx::next(s);
  d[n] = 0;
}
static double seconds() {
#ifdef _WIN32
  static double k = 0; LARGE_INTEGER q;
  if (k == 0) { QueryPerformanceFrequency(&q); k = 1.0 / (double)q.QuadPart; }
  QueryPerformanceCounter(&q); return (double)q.QuadPart * k;
#else
  timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9;
#endif
}

// ---------------------------------------------------------------- presets del usuario
// Un archivo de texto por preset en Documentos\K7da Effect\Presets
struct UserPresets {
  enum { MAX = 400 };
  struct Item { char name[96]; } *it = nullptr; int n = 0;
  ~UserPresets() { free(it); }
  static int write(const double* v, char* out, int cap) {  // valores en millonesimas: sin decimales no hay problemas de idioma
    int k = 0;
    auto put = [&](const char* s) { while (*s && k < cap - 1) out[k++] = *s++; };
    put("K7da Effect preset 1\r\n");
    for (int o = 0; o < P_COUNT; o++) {
      int i = kOrder[o]; if (!presetTouches(i)) continue;
      char t[32], f[32]; putNum(t, i, 0, false); put(t); put(" "); putNum(t, floor(v[i] * 1e6 + 0.5), 0, false); put(t);
      formatParam(i, v[i], f); put(" ; "); put(kParams[i].name); put(" = "); put(f); put("\r\n");
    }
    out[k] = 0; return k;
  }
  static bool parse(const char* s, double* v) {
    if (strncmp(s, "K7da Effect preset", 18)) return false;
    for (int i = 0; i < P_COUNT; i++) v[i] = defNorm(i);
    int got = 0;
    while (*s) {
      while (*s && *s != '\n') s++;
      if (*s) s++;
      double id, x; const char* p = s;
      if (*p < '0' || *p > '9' || !readNum(p, id) || !readNum(p, x)) continue;
      if (id >= 0 && id < P_COUNT && presetTouches((int)id)) { v[(int)id] = clamp01(x * 1e-6); got++; }
    }
    return got > 0;
  }
#ifdef _WIN32
  static void utf8(const wchar_t* w, char* o, int cap) { int k = WideCharToMultiByte(CP_UTF8, 0, w, -1, o, cap, nullptr, nullptr); if (k <= 0) { o[cap - 1] = 0; while (cap > 1 && (o[cap - 2] & 0xC0) == 0x80) o[--cap - 1] = 0; } }
  static void wide(const char* s, wchar_t* o, int cap) { if (MultiByteToWideChar(CP_UTF8, 0, s, -1, o, cap) <= 0) o[0] = 0; }
  static bool folder(wchar_t* p, bool create) {
    typedef HRESULT(WINAPI * Fn)(HWND, int, HANDLE, DWORD, LPWSTR);
    HMODULE m = LoadLibraryW(L"shell32.dll"); Fn f = m ? (Fn)(void*)GetProcAddress(m, "SHGetFolderPathW") : nullptr;
    if (!f || f(nullptr, 5 /* Documentos */, nullptr, 0, p) != S_OK || lstrlenW(p) > 200) return false;
    lstrcatW(p, L"\\K7da Effect"); if (create) CreateDirectoryW(p, nullptr);
    lstrcatW(p, L"\\Presets"); if (create) CreateDirectoryW(p, nullptr);
    return true;
  }
  static bool path(const char* name, wchar_t* p) { wchar_t w[128]; wide(name, w, 120); if (!w[0] || !folder(p, false)) return false; lstrcatW(p, L"\\"); lstrcatW(p, w); lstrcatW(p, L".k7preset"); return true; }
  static bool readFile(const wchar_t* p, char* b, int cap) { HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; DWORD g = 0; BOOL ok = ReadFile(h, b, cap - 1, &g, nullptr); CloseHandle(h); b[ok ? g : 0] = 0; return ok && g; }
  static bool writeFile(const wchar_t* p, const char* b, int n) { HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return false; DWORD g = 0; BOOL ok = WriteFile(h, b, n, &g, nullptr); CloseHandle(h); return ok && (int)g == n; }
  void refresh() {
    n = 0; if (!it) it = (Item*)calloc(MAX, sizeof(Item)); if (!it) return;
    wchar_t p[MAX_PATH + 64]; if (!folder(p, false)) return;
    lstrcatW(p, L"\\*.k7preset");
    WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(p, &d); if (h == INVALID_HANDLE_VALUE) return;
    do {
      if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
      int k = lstrlenW(d.cFileName) - 9; if (k < 1 || k > 90) continue;
      d.cFileName[k] = 0; Item t = {}; utf8(d.cFileName, t.name, sizeof t.name); if (!t.name[0]) continue;
      int i = n++; for (; i > 0 && lstrcmpiA(it[i - 1].name, t.name) > 0; i--) it[i] = it[i - 1];
      it[i] = t;
    } while (n < MAX && FindNextFileW(h, &d));
    FindClose(h);
  }
#else
  void refresh() {}
#endif
};

struct EditorHooks {
  virtual void zoomTo(int pct) = 0;
  virtual void popup(int id, float x, float y) = 0;
  virtual void typeValue(int id, RectF r) = 0;
  virtual bool askSaveName(const char* suggested, char* name, int cap) = 0;
  virtual void showFolder() = 0;
};

class Plugin final : public IComponent, public IAudioProcessor, public IEditController, public IProcessContextRequirements, public UiHost {
 public:
  std::atomic<int32> refs{1};
  Engine eng;
  std::atomic<double> val[P_COUNT];
  std::atomic<bool> sync{true};
  IComponentHandler* handler = nullptr;
  EditorHooks* editor = nullptr;
  double rate = 44100; int nIn = 2, nOut = 2;
  bool active = false;
  int zoom = 0;           // 0 = automatico segun la pantalla
  int view = 0;           // pestaña de la pantalla (Ui::View)
  ParamEvent ev[512];
  double cpuT = 0, cpuN = 0;  // tiempo gastado y muestras procesadas desde la ultima lectura

  // de donde vienen los ajustes actuales (para el nombre y el asterisco), por cada lado A/B
  struct Origin { int preset; char name[96]; double ref[P_COUNT]; bool touched; };
  struct Slot { double v[P_COUNT]; Origin o; } other, before;  // el otro lado de A/B, y lo que habia al abrir los presets
  Origin org; int ab = 0; bool abUsed = false, hasBefore = false;
  UserPresets users;

  Plugin() {
    for (int i = 0; i < P_COUNT; i++) val[i] = defNorm(i);
    memset(&org, 0, sizeof org); presetValues(0, org.ref); memset(&other, 0, sizeof other); memset(&before, 0, sizeof before);
  }
  virtual ~Plugin() { if (handler) handler->release(); }

  // ---- FUnknown
  tresult PLUGIN_API queryInterface(const TUID iid, void** o) override {
    if (iidEqual(iid, FUnknown_iid) || iidEqual(iid, IPluginBase_iid) || iidEqual(iid, IComponent_iid)) *o = static_cast<IComponent*>(this);
    else if (iidEqual(iid, IAudioProcessor_iid)) *o = static_cast<IAudioProcessor*>(this);
    else if (iidEqual(iid, IEditController_iid)) *o = static_cast<IEditController*>(this);
    else if (iidEqual(iid, IProcessContextRequirements_iid)) *o = static_cast<IProcessContextRequirements*>(this);
    else { *o = nullptr; return kNoInterface; }
    addRef(); return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override { int32 r = --refs; if (!r) delete this; return r; }

  // ---- IPluginBase / IComponent
  tresult PLUGIN_API initialize(FUnknown*) override { return kResultOk; }
  tresult PLUGIN_API terminate() override { if (handler) { handler->release(); handler = nullptr; } return kResultOk; }
  tresult PLUGIN_API getControllerClassId(TUID) override { return kNotImplemented; }
  tresult PLUGIN_API setIoMode(IoMode) override { return kNotImplemented; }
  int32 PLUGIN_API getBusCount(MediaType t, BusDirection) override { return t == kAudio ? 1 : 0; }
  tresult PLUGIN_API getBusInfo(MediaType t, BusDirection d, int32 i, BusInfo& b) override {
    if (t != kAudio || i != 0) return kInvalidArgument;
    b.mediaType = kAudio; b.direction = d; b.channelCount = d == kInput ? nIn : nOut; b.busType = kMain; b.flags = BusInfo::kDefaultActive;
    toU16(d == kInput ? "Input" : "Output", b.name, 128);
    return kResultOk;
  }
  tresult PLUGIN_API getRoutingInfo(RoutingInfo&, RoutingInfo&) override { return kNotImplemented; }
  tresult PLUGIN_API activateBus(MediaType t, BusDirection, int32 i, TBool) override { return t == kAudio && i == 0 ? kResultOk : kInvalidArgument; }
  tresult PLUGIN_API setActive(TBool s) override {
    if (s) { pull(); if (!eng.prepare(rate)) return kOutOfMemory; }
    active = s; return kResultOk;
  }
  void pull() { sync = false; for (int i = 0; i < P_COUNT; i++) eng.setTarget(i, val[i].load(std::memory_order_relaxed)); }

  // ---- estado: cabecera + valores (igual que la 1.0) y despues un bloque extra que la 1.0 ignora
  static bool rd(IBStream* s, void* p, int32 n) { char* c = (char*)p; while (n > 0) { int32 g = 0; if (s->read(c, n, &g) != kResultOk || g <= 0) return false; c += g; n -= g; } return true; }
  static bool wr(IBStream* s, const void* p, int32 n) { int32 g = 0; return s->write((void*)p, n, &g) == kResultOk && g == n; }
  static bool rdVals(IBStream* s, int cnt, double* v) {
    for (int i = 0; i < P_COUNT; i++) v[i] = defNorm(i);
    if (cnt <= P_V10) v[P_CO_AUTO] = 0;  // en la 1.0 no existia: un proyecto viejo debe sonar igual
    for (int i = 0; i < cnt; i++) { double x; if (!rd(s, &x, 8)) return false; if (i < P_COUNT && x >= 0 && x <= 1) v[i] = x; }
    return true;
  }
  static int nearZoom(double z) { int n; const int* t = Ui::zooms(n); int b = t[0]; for (int i = 1; i < n; i++) if (fabs(t[i] - z) < fabs(b - z)) b = t[i]; return b; }
  static void setName(Origin& o, const char* n) { strncpy(o.name, n, sizeof o.name - 1); o.name[sizeof o.name - 1] = 0; }
  enum { MAGIC = 0x4537314B, EXTRA = 0x58373145 };
  struct ExtraHead { int32 magic, ab, abUsed, view, touched, oPreset, oTouched, count; };
  tresult PLUGIN_API setState(IBStream* s) override {
    if (!s) return kInvalidArgument;
    int32 h[4]; double v[P_COUNT];
    if (!rd(s, h, 16) || h[0] != MAGIC || h[3] < 1 || h[3] > 4096 || !rdVals(s, h[3], v)) return kResultFalse;
    for (int i = 0; i < P_COUNT; i++) val[i] = v[i];
    if (!editor && h[1] >= 50 && h[1] <= 200) { zoom = h[1]; if (h[3] <= P_V10 && zoom == 100) zoom = 0; else if (h[3] <= P_V11) zoom = nearZoom(zoom * 1180. / Ui::BW); }  // con la ventana abierta no cambia de tamaño; la 1.2 es mas ancha: conserva el ancho en pantalla
    int k = h[2];
    if (h[3] <= P_V10) { static const int M[] = {0, 1, 2, 3, 5, 19, 9, 10, 13, 17}; k = k >= 0 && k < 10 ? M[k] : 0; }  // la lista de presets cambio de orden
    org.preset = k >= 0 && k < kNumPresets ? k : k == -1 ? -1 : 0; org.name[0] = 0; org.touched = false; ab = 0; abUsed = false; hasBefore = false;
    if (org.preset >= 0) presetValues(org.preset, org.ref); else memcpy(org.ref, v, sizeof v);
    ExtraHead x; char nm[2][96];
    if (rd(s, &x, sizeof x) && x.magic == EXTRA && x.count > 0 && x.count <= 4096 && rd(s, nm, sizeof nm)) {
      nm[0][95] = nm[1][95] = 0; setName(org, nm[0]); org.touched = x.touched != 0; ab = x.ab & 1; view = x.view >= 0 && x.view <= Ui::V_NOTE ? x.view : 0;
      if (org.preset < 0 && !org.name[0]) org.preset = 0;
      if (x.abUsed && rdVals(s, x.count, other.v)) {
        abUsed = true; Origin& o = other.o; o.preset = x.oPreset >= -1 && x.oPreset < kNumPresets ? x.oPreset : 0; setName(o, nm[1]); o.touched = x.oTouched != 0;
        if (o.preset < 0 && !o.name[0]) o.preset = 0;
        if (o.preset >= 0) presetValues(o.preset, o.ref); else memcpy(o.ref, other.v, sizeof other.v);
      } else ab = 0;
    } else if (org.preset < 0) org.preset = 0;
    sync = true; return kResultOk;
  }
  tresult PLUGIN_API getState(IBStream* s) override {
    if (!s) return kInvalidArgument;
    int32 h[4] = {MAGIC, zoom, org.preset, P_COUNT}; double v[P_COUNT];
    for (int i = 0; i < P_COUNT; i++) v[i] = val[i];
    if (!wr(s, h, 16) || !wr(s, v, sizeof v)) return kResultFalse;
    ExtraHead x = {EXTRA, ab, abUsed, view, org.preset < 0 && modified(), other.o.preset, abUsed && other.o.preset < 0 && other.o.touched, P_COUNT}; char nm[2][96] = {};
    memcpy(nm[0], org.name, 96); memcpy(nm[1], other.o.name, 96);
    if (!wr(s, &x, sizeof x) || !wr(s, nm, sizeof nm)) return kResultFalse;
    if (abUsed && !wr(s, other.v, sizeof other.v)) return kResultFalse;
    return kResultOk;
  }

  // ---- IAudioProcessor
  tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in, int32 ni, SpeakerArrangement* out, int32 no) override {
    if (ni != 1 || no != 1) return kResultFalse;
    int a = in[0] == SpeakerArr::kStereo ? 2 : in[0] == SpeakerArr::kMono ? 1 : 0, b = out[0] == SpeakerArr::kStereo ? 2 : out[0] == SpeakerArr::kMono ? 1 : 0;
    if (!a || !b || active) return kResultFalse;
    nIn = a; nOut = b; return kResultTrue;
  }
  tresult PLUGIN_API getBusArrangement(BusDirection d, int32 i, SpeakerArrangement& a) override {
    if (i != 0) return kInvalidArgument;
    a = (d == kInput ? nIn : nOut) == 2 ? SpeakerArr::kStereo : SpeakerArr::kMono; return kResultOk;
  }
  tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 || s == kSample64 ? kResultTrue : kResultFalse; }
  uint32 PLUGIN_API getLatencySamples() override { return 0; }
  tresult PLUGIN_API setupProcessing(ProcessSetup& s) override {
    if (active || !(s.sampleRate >= 1000 && s.sampleRate <= 1600000) || canProcessSampleSize(s.symbolicSampleSize) != kResultTrue) return kResultFalse;
    rate = s.sampleRate; return kResultOk;
  }
  tresult PLUGIN_API setProcessing(TBool) override { return kResultOk; }
  uint32 PLUGIN_API getTailSamples() override { return (uint32)(eng.tailSeconds() * rate); }
  uint32 PLUGIN_API getProcessContextRequirements() override { return kNeedTempo; }

  template <class T> void render(ProcessData& d, T** in, T** out, int ne) {
    static const T zero[SB * 128] = {};
    int ci = d.inputs && d.numInputs > 0 ? d.inputs[0].numChannels : 0, co = d.outputs[0].numChannels;
    if (ci > 0 && in && in[0]) {
      eng.process<T>(in, out, ci > 1 && in[1] ? 2 : 1, co > 1 && out[1] ? 2 : 1, d.numSamples, ev, ne);
    } else {  // sin entrada: deja sonar las colas
      const T* z[1] = {zero};
      for (int p = 0; p < d.numSamples; p += SB * 128) { T* o[2] = {out[0] + p, co > 1 && out[1] ? out[1] + p : nullptr}; int n = d.numSamples - p; eng.process<T>(z, o, 1, o[1] ? 2 : 1, n < SB * 128 ? n : SB * 128, ev, p ? 0 : ne); }
    }
    for (int c = 2; c < co; c++) if (out[c]) memset(out[c], 0, sizeof(T) * d.numSamples);
  }
  tresult PLUGIN_API process(ProcessData& d) override {
    const bool ui = eng.uiOpen.load(std::memory_order_relaxed); const double t0 = ui ? seconds() : 0;
    if (sync.load(std::memory_order_acquire)) pull();
    int ne = 0;
    if (d.inputParameterChanges) {
      int32 nq = d.inputParameterChanges->getParameterCount();
      for (int32 q = 0; q < nq; q++) {
        IParamValueQueue* k = d.inputParameterChanges->getParameterData(q); if (!k) continue;
        ParamID id = k->getParameterId(); if (id >= P_COUNT) continue;
        int32 np = k->getPointCount();
        for (int32 i = 0; i < np; i++) {
          int32 off; ParamValue v; if (k->getPoint(i, off, v) != kResultOk || !(v >= 0 && v <= 1)) continue;
          if (d.numSamples <= 0 || ne >= 512) { eng.setTarget(id, v); continue; }
          if (off < 0) off = 0; if (off >= d.numSamples) off = d.numSamples - 1;
          ev[ne++] = {off, (int)id, v};
        }
      }
    }
    if (d.processContext && (d.processContext->state & ProcessContext::kTempoValid) && d.processContext->tempo > 1 && d.processContext->tempo < 2000) eng.setBpm(d.processContext->tempo);
    if (d.numSamples <= 0 || d.numOutputs < 1 || !d.outputs || d.outputs[0].numChannels < 1 || !eng.mem) return kResultOk;
    if (d.symbolicSampleSize == kSample64) { if (!d.outputs[0].channelBuffers64 || !d.outputs[0].channelBuffers64[0]) return kResultOk; render<double>(d, d.numInputs > 0 ? d.inputs[0].channelBuffers64 : nullptr, d.outputs[0].channelBuffers64, ne); }
    else { if (!d.outputs[0].channelBuffers32 || !d.outputs[0].channelBuffers32[0]) return kResultOk; render<float>(d, d.numInputs > 0 ? d.inputs[0].channelBuffers32 : nullptr, d.outputs[0].channelBuffers32, ne); }
    d.outputs[0].silenceFlags = eng.asleep && !eng.stale && eng.quiet == 0 && d.numInputs > 0 && d.inputs[0].silenceFlags ? (1ull << d.outputs[0].numChannels) - 1 : 0;
    if (ui) { cpuT += seconds() - t0; cpuN += d.numSamples; if (cpuN > rate * 0.25) { eng.load.store((float)(cpuT * rate / cpuN), std::memory_order_relaxed); cpuT = cpuN = 0; } }
    return kResultOk;
  }

  // ---- IEditController
  tresult PLUGIN_API setComponentState(IBStream* s) override { return setState(s); }
  int32 PLUGIN_API getParameterCount() override { return P_COUNT; }
  tresult PLUGIN_API getParameterInfo(int32 n, ParameterInfo& p) override {
    if (n < 0 || n >= P_COUNT) return kInvalidArgument;
    int i = kOrder[n]; memset(&p, 0, sizeof p);
    p.id = i; toU16(kParams[i].name, p.title, 128); toU16(kParams[i].label, p.shortTitle, 128);
    p.stepCount = stepCount(i); p.defaultNormalizedValue = defNorm(i); p.unitId = 0;
    p.flags = ParameterInfo::kCanAutomate | (i == P_BYPASS ? ParameterInfo::kIsBypass : 0) | (kParams[i].curve == LST ? ParameterInfo::kIsList : 0);
    return kResultOk;
  }
  tresult PLUGIN_API getParamStringByValue(ParamID id, ParamValue v, String128 s) override {
    if (id >= P_COUNT) return kInvalidArgument;
    char t[32]; formatParam(id, v, t); toU16(t, s, 128); return kResultOk;
  }
  tresult PLUGIN_API getParamValueByString(ParamID id, TChar* s, ParamValue& v) override {
    if (id >= P_COUNT || !s) return kInvalidArgument;
    char t[64]; int n = 0; while (s[n] && n < 63) { t[n] = s[n] < 128 ? (char)s[n] : ' '; n++; } t[n] = 0;
    return parseParam(id, t, &v) ? kResultOk : kResultFalse;
  }
  ParamValue PLUGIN_API normalizedParamToPlain(ParamID id, ParamValue v) override { return id < P_COUNT ? toPlain(id, v) : 0; }
  ParamValue PLUGIN_API plainParamToNormalized(ParamID id, ParamValue v) override { return id < P_COUNT ? toNorm(id, v) : 0; }
  ParamValue PLUGIN_API getParamNormalized(ParamID id) override { return id < P_COUNT ? val[id].load() : 0; }
  tresult PLUGIN_API setParamNormalized(ParamID id, ParamValue v) override { if (id >= P_COUNT || !(v == v)) return kInvalidArgument; val[id] = clamp01(v); return kResultOk; }
  tresult PLUGIN_API setComponentHandler(IComponentHandler* h) override { if (h == handler) return kResultOk; if (h) h->addRef(); if (handler) handler->release(); handler = h; return kResultOk; }
  IPlugView* PLUGIN_API createView(FIDString name) override;

  // ---- UiHost
  double get(int id) override { return val[id].load(std::memory_order_relaxed); }
  void begin(int id) override { if (handler) handler->beginEdit(id); }
  void perform(int id, double v) override { val[id] = v; if (handler) handler->performEdit(id, v); else sync = true; }
  void end(int id) override { if (handler) handler->endEdit(id); }
  void set(int i, double v) { if (val[i] != v) { begin(i); perform(i, v); end(i); } }
  void menu(int id, float x, float y) override { if (editor) editor->popup(id, x, y); }
  void editValue(int id, RectF r) override { if (editor) editor->typeValue(id, r); }
  void setZoom(int z) override { if (editor) editor->zoomTo(z); }
  const char* presetName() override { return org.preset >= 0 ? kPresets[org.preset].name : org.name; }
  int presetIndex() override { return org.preset; }
  bool modified() override {
    if (org.touched) return true;
    for (int i = 1; i < P_COUNT; i++) if ((org.preset == 0 || presetTouches(i)) && fabs(val[i] - org.ref[i]) > 1e-4) return true;
    return false;
  }
  void loadPreset(int k) override {
    if (k < 0 || k >= kNumPresets) return;
    double v[P_COUNT]; presetValues(k, v);
    for (int i = 1; i < P_COUNT; i++) if (k == 0 || presetTouches(i)) set(i, v[i]);
    org.preset = k; org.name[0] = 0; org.touched = false; memcpy(org.ref, v, sizeof v);
  }
  void refreshUser() override { users.refresh(); }
  int userCount() override { return users.n; }
  const char* userName(int i) override { return i >= 0 && i < users.n ? users.it[i].name : ""; }
  void adopt(const char* name, const double* v) { org.preset = -1; setName(org, name); org.touched = false; memcpy(org.ref, v, sizeof org.ref); }
#ifdef _WIN32
  void loadUser(int i) override {
    wchar_t p[MAX_PATH + 160]; double v[P_COUNT]; if (i < 0 || i >= users.n || !UserPresets::path(users.it[i].name, p)) return;
    char* b = (char*)malloc(65536); if (!b) return;
    if (UserPresets::readFile(p, b, 65536) && UserPresets::parse(b, v)) { for (int k = 1; k < P_COUNT; k++) if (presetTouches(k)) set(k, v[k]); adopt(users.it[i].name, v); }
    free(b);
  }
  int savePreset() override {
    char name[96]; if (!editor || !editor->askSaveName(org.preset >= 0 ? "" : org.name, name, sizeof name)) return 0;
    wchar_t p[MAX_PATH + 160]; double v[P_COUNT]; for (int i = 0; i < P_COUNT; i++) v[i] = val[i];
    char* b = (char*)malloc(65536); if (!b) return -1;
    int n = UserPresets::write(v, b, 65536); const bool ok = UserPresets::path(name, p) && UserPresets::writeFile(p, b, n);
    free(b); if (!ok) return -1;
    adopt(name, v); users.refresh(); return 1;
  }
#else
  void loadUser(int) override {}
  int savePreset() override { return 0; }
#endif
  void openFolder() override { if (editor) editor->showFolder(); }
  void capture(Slot& s) { for (int i = 0; i < P_COUNT; i++) s.v[i] = val[i]; s.o = org; s.o.touched = org.preset < 0 && modified(); }
  void apply(const Slot& s) { for (int i = 1; i < P_COUNT; i++) set(i, s.v[i]); org = s.o; }
  void snapshot() override { capture(before); hasBefore = true; }
  bool canRevert() override { if (hasBefore) for (int i = 1; i < P_COUNT; i++) if (fabs(val[i] - before.v[i]) > 1e-6) return true; return false; }
  void revert() override { if (hasBefore) { Slot s = before; apply(s); } }
  int abIndex() override { return ab; }
  void abSwitch() override {
    Slot cur; capture(cur);
    if (abUsed) { Slot o = other; apply(o); }  // la primera vez B arranca igual que A
    other = cur; abUsed = true; ab ^= 1; hasBefore = false;
  }
  void abCopy() override { capture(other); abUsed = true; }
};

#ifdef _WIN32
static HINSTANCE gInst;
static const wchar_t* kWndClass = L"K7daEffectView_1_3";
enum { WM_K7_ENDEDIT = WM_APP + 71 };

class View final : public IPlugView, public IPlugViewContentScaleSupport, public EditorHooks, public IContextMenuTarget {
 public:
  std::atomic<int32> refs{1};
  Plugin* pl; Ui* ui; IPlugFrame* frame = nullptr; HWND wnd = nullptr;
  float hs = 1; int w = 0, h = 0; bool tracking = false; float mx = 0, my = 0;
  HWND ed = nullptr; WNDPROC edOld = nullptr; HFONT edFont = nullptr; HBRUSH edBrush = nullptr; int edId = -1; bool edDone = false;
  int menuId = -1;
  View(Plugin* p) : pl(p) { pl->addRef(); ui = new Ui(&p->eng, p); ui->view = (Ui::View)p->view; calc(); }
  virtual ~View() { if (wnd) removed(); if (pl->editor == this) pl->editor = nullptr; delete ui; if (frame) frame->release(); if (edBrush) DeleteObject(edBrush); pl->release(); }

  int zoomNow() const {  // sin eleccion previa: el mayor que quepa comodo en la pantalla
    if (pl->zoom) return pl->zoom;
    if (gZoom) return gZoom;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN); static const int Z[] = {100, 85, 75};
    for (int z : Z) if (Ui::BW * hs * z / 100 <= sw * 0.96f && Ui::BH * hs * z / 100 + 150 * hs <= sh) return z;
    return 75;
  }
  void calc() { int z = zoomNow(); w = (int)(Ui::BW * hs * z / 100 + .5f); h = (int)(Ui::BH * hs * z / 100 + .5f); ui->zoom = z; }

  tresult PLUGIN_API queryInterface(const TUID iid, void** o) override {
    if (iidEqual(iid, FUnknown_iid) || iidEqual(iid, IPlugView_iid)) *o = static_cast<IPlugView*>(this);
    else if (iidEqual(iid, IPlugViewContentScaleSupport_iid)) *o = static_cast<IPlugViewContentScaleSupport*>(this);
    else if (iidEqual(iid, IContextMenuTarget_iid)) *o = static_cast<IContextMenuTarget*>(this);
    else { *o = nullptr; return kNoInterface; }
    addRef(); return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override { int32 r = --refs; if (!r) delete this; return r; }

  tresult PLUGIN_API isPlatformTypeSupported(FIDString t) override { return t && !strcmp(t, kPlatformTypeHWND) ? kResultTrue : kResultFalse; }
  tresult PLUGIN_API attached(void* parent, FIDString t) override {
    if (!parent || !t || strcmp(t, kPlatformTypeHWND) || wnd) return kResultFalse;
    WNDCLASSEXW c = {}; c.cbSize = sizeof c; c.style = CS_DBLCLKS; c.lpfnWndProc = proc; c.hInstance = gInst; c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.lpszClassName = kWndClass;
    RegisterClassExW(&c);
    if (!ui->resize(w, h)) return kOutOfMemory;
    wnd = CreateWindowExW(0, kWndClass, L"K7da Effect", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, w, h, (HWND)parent, nullptr, gInst, this);
    if (!wnd) return kResultFalse;
    pl->editor = this; pl->eng.uiOpen = true; ui->all = true;
    step(); SetTimer(wnd, 1, 33, nullptr);
    return kResultOk;
  }
  tresult PLUGIN_API removed() override {
    pl->eng.uiOpen = false; if (pl->editor == this) pl->editor = nullptr;
    if (wnd) { stopTyping(false); ui->up(); HWND k = wnd; wnd = nullptr; KillTimer(k, 1); SetWindowLongPtrW(k, GWLP_USERDATA, 0); DestroyWindow(k); UnregisterClassW(kWndClass, gInst); }
    return kResultOk;
  }
  tresult PLUGIN_API onWheel(float d) override { bool r = ui->wheel(mx, my, d, false); if (wnd) step(); return r ? kResultTrue : kResultFalse; }
  tresult PLUGIN_API onKeyDown(char16, int16, int16) override { return kResultFalse; }
  tresult PLUGIN_API onKeyUp(char16, int16, int16) override { return kResultFalse; }
  tresult PLUGIN_API getSize(ViewRect* r) override { if (!r) return kInvalidArgument; *r = ViewRect(0, 0, w, h); return kResultOk; }
  tresult PLUGIN_API onSize(ViewRect* r) override {
    if (!r) return kInvalidArgument;
    int a = r->getWidth(), b = r->getHeight(); if (a < 200 || b < 100) return kResultFalse;
    float s = fminf((float)a / Ui::BW, (float)b / Ui::BH), lim = 2.5f * hs; if (s > lim) s = lim;
    int nw = (int)(Ui::BW * s + .5f), nh = (int)(Ui::BH * s + .5f);
    if (abs(nw - a) <= 1) nw = a; if (abs(nh - b) <= 1) nh = b;
    if (nw != w || nh != h) { int z = (int)(100 * s / hs + .5f); z = z < 50 ? 50 : z > 200 ? 200 : z; pl->zoom = z; gZoom = z; ui->zoom = z; }
    w = nw; h = nh;
    if (wnd) { stopTyping(false); if (!ui->resize(w, h)) return kOutOfMemory; ui->all = true; SetWindowPos(wnd, nullptr, 0, 0, w, h, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE); step(); }
    return kResultOk;
  }
  tresult PLUGIN_API onFocus(TBool) override { return kResultOk; }
  tresult PLUGIN_API setFrame(IPlugFrame* f) override { if (f) f->addRef(); if (frame) frame->release(); frame = f; return kResultOk; }
  tresult PLUGIN_API canResize() override { return kResultTrue; }
  tresult PLUGIN_API checkSizeConstraint(ViewRect* r) override {
    if (!r) return kInvalidArgument;
    float a = (float)r->getWidth(), lo = Ui::BW * .6f * hs, hi = Ui::BW * 2.f * hs; a = a < lo ? lo : a > hi ? hi : a;
    r->right = r->left + (int)(a + .5f); r->bottom = r->top + (int)(a * Ui::BH / Ui::BW + .5f); return kResultTrue;
  }
  tresult PLUGIN_API setContentScaleFactor(ScaleFactor f) override {
    if (!(f >= .5f && f <= 4)) return kResultFalse;
    if (f == hs) return kResultTrue;
    hs = f; apply(); return kResultTrue;
  }
  void apply() {
    int ow = w, oh = h; calc(); if (!wnd) return;
    ViewRect r(0, 0, w, h); int nw = w, keep = pl->zoom; w = ow; h = oh;       // el host debe responder con onSize()
    if (!frame || frame->resizeView(this, &r) != kResultTrue || w != nw) { if (w != nw) onSize(&r); }
    pl->zoom = keep; ui->zoom = zoomNow(); ui->headDirty = true;
  }
  void zoomTo(int p) override { pl->zoom = p; gZoom = p; apply(); }

  // ---- clic derecho: menu del host si lo ofrece, con nuestras opciones; si no, uno propio
  tresult PLUGIN_API executeMenuItem(int32 tag) override {
    int id = menuId; if (id < 0 || !wnd) return kResultFalse;
    if (tag == 1) { for (int i = 0; i < ui->nk; i++) if (ui->kid(ui->kn[i]) == id) { typeValue(id, ui->valueRect(ui->kn[i])); return kResultOk; } typeValue(id, {mx - 32, my - 9, 64, 17}); }
    if (tag == 2) pl->set(id, defNorm(id));
    return kResultOk;
  }
  void popup(int id, float x, float y) override {
    menuId = id; const bool num = stepCount(id) == 0;
    IComponentHandler3* h3 = nullptr;
    if (pl->handler && pl->handler->queryInterface(IComponentHandler3_iid, (void**)&h3) == kResultOk && h3) {
      ParamID pid = id; IContextMenu* m = h3->createContextMenu(this, &pid);
      if (m) {
        IContextMenu::Item it; memset(&it, 0, sizeof it);
        if (num) { toU16("Escribir valor...", it.name, 128); it.tag = 1; m->addItem(it, this); }
        toU16("Valor original", it.name, 128); it.tag = 2; m->addItem(it, this);
        tresult r = m->popup((UCoord)(x * ui->s), (UCoord)(y * ui->s)); m->release(); h3->release();
        if (r == kResultTrue) return;
      } else h3->release();
    }
    HMENU m = CreatePopupMenu(); if (!m) return;
    if (num) AppendMenuW(m, MF_STRING, 1, L"Escribir valor\x2026");
    AppendMenuW(m, MF_STRING, 2, L"Valor original");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | MF_GRAYED, 9, L"Automatizar en FL: mueve la perilla y usa Tools > Last tweaked");
    POINT p = {(LONG)(x * ui->s), (LONG)(y * ui->s)}; ClientToScreen(wnd, &p);
    int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, wnd, nullptr);
    DestroyMenu(m); if (c == 1 || c == 2) executeMenuItem(c);
  }

  // ---- escribir un valor con el teclado
  void typeValue(int id, RectF r) override {
    if (!wnd || stepCount(id)) return;
    stopTyping(true);
    char t[32]; wchar_t wt[32]; formatParam(id, pl->get(id), t); int n = 0; for (; t[n]; n++) wt[n] = (unsigned char)t[n]; wt[n] = 0;
    float s = ui->s; int x = (int)(r.x * s) - 2, y = (int)(r.y * s + .5f), ew = (int)(r.w * s) + 4, eh = (int)(r.h * s) + 3;
    edId = id; edDone = false;
    if (!edBrush) edBrush = CreateSolidBrush(RGB(0x3A, 0x2B, 0x50));
    edFont = CreateFontW(-(int)(13 * s + .5f), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    ed = CreateWindowExW(0, L"EDIT", wt, WS_CHILD | ES_CENTER | ES_AUTOHSCROLL, x, y, ew, eh, wnd, (HMENU)1, gInst, nullptr);
    if (!ed) { DeleteObject(edFont); edFont = nullptr; edId = -1; return; }
    SetWindowLongPtrW(ed, GWLP_USERDATA, (LONG_PTR)this);
    edOld = (WNDPROC)SetWindowLongPtrW(ed, GWLP_WNDPROC, (LONG_PTR)editProc);
    SendMessageW(ed, WM_SETFONT, (WPARAM)edFont, FALSE); SendMessageW(ed, EM_SETLIMITTEXT, 24, 0); SendMessageW(ed, EM_SETSEL, 0, -1);
    ShowWindow(ed, SW_SHOW); SetFocus(ed);
    ui->say("Escribe el valor y pulsa Enter. Esc para cancelar.");
  }
  void stopTyping(bool commit) {
    if (!ed) return;
    HWND k = ed; int id = edId; wchar_t wt[40]; char t[40] = {}; int n = GetWindowTextW(k, wt, 39); for (int i = 0; i < n; i++) t[i] = wt[i] < 128 ? (char)wt[i] : ' ';
    ed = nullptr; edId = -1; SetWindowLongPtrW(k, GWLP_WNDPROC, (LONG_PTR)edOld); if (GetFocus() == k && wnd) SetFocus(GetParent(wnd)); DestroyWindow(k); if (edFont) { DeleteObject(edFont); edFont = nullptr; }
    ui->toastT = 1;
    double v; if (commit && id >= 0 && parseParam(id, t, &v)) { for (int i = 0; i < ui->nk; i++) if (ui->kid(ui->kn[i]) == id) ui->wake(ui->kn[i].on); pl->set(id, v); }
    if (wnd) InvalidateRect(wnd, nullptr, FALSE);
  }
  static LRESULT CALLBACK editProc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    View* v = (View*)GetWindowLongPtrW(hw, GWLP_USERDATA); if (!v || v->ed != hw) return DefWindowProcW(hw, m, wp, lp);
    WNDPROC old = v->edOld;
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS | DLGC_HASSETSEL;
    if (m == WM_CHAR && (wp == '\r' || wp == 27 || wp == '\t')) return 0;
    int end = m == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_TAB) ? 1 : m == WM_KEYDOWN && wp == VK_ESCAPE ? 2 : m == WM_KILLFOCUS ? 1 : 0;
    if (end && !v->edDone) { v->edDone = true; PostMessageW(GetParent(hw), WM_K7_ENDEDIT, end == 1, 0); if (m == WM_KEYDOWN) return 0; }
    return CallWindowProcW(old, hw, m, wp, lp);
  }

  bool askSaveName(const char* suggested, char* name, int cap) override {
    typedef BOOL(WINAPI * Fn)(LPOPENFILENAMEW);
    HMODULE m = LoadLibraryW(L"comdlg32.dll"); Fn f = m ? (Fn)(void*)GetProcAddress(m, "GetSaveFileNameW") : nullptr;
    wchar_t dir[MAX_PATH + 64], file[MAX_PATH + 64] = L"Mi preset"; if (!f || !UserPresets::folder(dir, true)) return false;
    if (suggested[0]) UserPresets::wide(suggested, file, 120);
    OPENFILENAMEW o = {}; o.lStructSize = sizeof o; o.hwndOwner = GetAncestor(wnd, GA_ROOT); o.lpstrFilter = L"Preset de K7da Effect\0*.k7preset\0"; o.lpstrFile = file; o.nMaxFile = MAX_PATH; o.lpstrInitialDir = dir; o.lpstrDefExt = L"k7preset";
    o.lpstrTitle = L"Guardar preset"; o.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST;
    if (!f(&o) || !wnd) return false;
    wchar_t* b = file + o.nFileOffset; int k = lstrlenW(b); if (k > 9 && !lstrcmpiW(b + k - 9, L".k7preset")) b[k - 9] = 0;
    if (lstrlenW(b) > 90) b[90] = 0;
    name[0] = 0; UserPresets::utf8(b, name, cap); return name[0] != 0;
  }
  void showFolder() override {
    typedef HINSTANCE(WINAPI * Fn)(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, INT);
    HMODULE m = LoadLibraryW(L"shell32.dll"); Fn f = m ? (Fn)(void*)GetProcAddress(m, "ShellExecuteW") : nullptr;
    wchar_t dir[MAX_PATH + 64]; if (f && UserPresets::folder(dir, true)) f(nullptr, L"open", dir, nullptr, nullptr, SW_SHOWNORMAL);
  }

  // ---- dibujo: solo se copian a pantalla las zonas que cambiaron
  void blit(HDC dc, int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > ui->W) x1 = ui->W; if (y1 > ui->H) y1 = ui->H;
    if (x1 <= x0 || y1 <= y0) return;
    BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = ui->W; bi.bmiHeader.biHeight = -(y1 - y0); bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    StretchDIBits(dc, x0, y0, x1 - x0, y1 - y0, x0, 0, x1 - x0, y1 - y0, ui->fb + (size_t)y0 * ui->W, &bi, DIB_RGB_COLORS, SRCCOPY);
  }
  void step() {
    if (!ui->fb || !wnd) return;
    ui->tick(); pl->view = ui->view == Ui::V_PRE ? ui->back : ui->view;
    if (!ui->nd) return;
    HDC dc = GetDC(wnd); if (!dc) return;
    for (int i = 0; i < ui->nd; i++) blit(dc, ui->dirty[i].x0, ui->dirty[i].y0, ui->dirty[i].x1, ui->dirty[i].y1);
    ReleaseDC(wnd, dc);
  }
  static LRESULT CALLBACK proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCCREATE) { View* v = (View*)((CREATESTRUCTW*)lp)->lpCreateParams; SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)v); return DefWindowProcW(hw, m, wp, lp); }
    View* v = (View*)GetWindowLongPtrW(hw, GWLP_USERDATA);
    if (!v || (v->wnd && v->wnd != hw)) return DefWindowProcW(hw, m, wp, lp);
    v->addRef();  // el host podria cerrar la ventana durante un aviso
    LRESULT r = handle(v, hw, m, wp, lp);
    v->release();
    return r;
  }
  static LRESULT handle(View* v, HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    const float s = v->ui->s > 0 ? v->ui->s : 1, x = GET_X_LPARAM(lp) / s, y = GET_Y_LPARAM(lp) / s;
    switch (m) {
      case WM_ERASEBKGND: return 1;
      case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); if (dc && v->ui->fb) v->blit(dc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right, ps.rcPaint.bottom); EndPaint(hw, &ps); return 0; }
      case WM_TIMER: if (v->wnd && IsWindowVisible(hw)) v->step(); return 0;
      case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        v->stopTyping(true); v->mx = x; v->my = y; SetCapture(hw);
        v->ui->down(x, y, m == WM_LBUTTONDBLCLK, (wp & MK_CONTROL) != 0);
        if (v->wnd) { if (!v->ui->drag.k && GetCapture() == hw) ReleaseCapture(); v->step(); }
        return 0;
      case WM_LBUTTONUP: v->mx = x; v->my = y; v->ui->release(); if (!v->wnd) return 0; v->ui->up(); if (GetCapture() == hw) ReleaseCapture(); if (v->wnd) v->step(); return 0;
      case WM_CAPTURECHANGED: if ((HWND)lp != hw) v->ui->up(); return 0;
      case WM_RBUTTONUP: v->mx = x; v->my = y; v->ui->context(x, y); return 0;
      case WM_MOUSEMOVE:
        v->mx = x; v->my = y;
        if (!v->tracking) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hw, 0}; TrackMouseEvent(&t); v->tracking = true; }
        if (v->ui->drag.k && !(wp & MK_LBUTTON)) v->ui->up();
        v->ui->move(x, y, (wp & MK_SHIFT) != 0); return 0;
      case WM_MOUSELEAVE: v->tracking = false; v->ui->leave(); return 0;
      case WM_MOUSEWHEEL: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(hw, &p);
        if (v->ui->wheel(p.x / s, p.y / s, (float)GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA, (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) != 0)) { if (v->wnd) v->step(); return 0; }
        break;
      }
      case WM_CTLCOLOREDIT: if ((HWND)lp == v->ed) { SetTextColor((HDC)wp, RGB(0xF3, 0xED, 0xF9)); SetBkColor((HDC)wp, RGB(0x3A, 0x2B, 0x50)); return (LRESULT)v->edBrush; } break;
      case WM_K7_ENDEDIT: v->stopTyping(wp != 0); if (v->wnd) v->step(); return 0;
      case WM_NCDESTROY:  // el host destruyo la ventana sin avisar con removed()
        SetWindowLongPtrW(hw, GWLP_USERDATA, 0); v->ed = nullptr; if (v->edFont) { DeleteObject(v->edFont); v->edFont = nullptr; } v->wnd = nullptr; v->pl->eng.uiOpen = false; if (v->pl->editor == v) v->pl->editor = nullptr; v->ui->up(); break;
    }
    return DefWindowProcW(hw, m, wp, lp);
  }
};
IPlugView* PLUGIN_API Plugin::createView(FIDString name) { return name && !strcmp(name, ViewType::kEditor) ? new View(this) : nullptr; }
#else
IPlugView* PLUGIN_API Plugin::createView(FIDString) { return nullptr; }
#endif

class Factory final : public IPluginFactory2 {
 public:
  tresult PLUGIN_API queryInterface(const TUID iid, void** o) override {
    if (iidEqual(iid, FUnknown_iid) || iidEqual(iid, IPluginFactory_iid) || iidEqual(iid, IPluginFactory2_iid)) { *o = this; return kResultOk; }
    *o = nullptr; return kNoInterface;
  }
  uint32 PLUGIN_API addRef() override { return 1; }   // objeto estatico
  uint32 PLUGIN_API release() override { return 1; }
  tresult PLUGIN_API getFactoryInfo(PFactoryInfo* i) override { if (!i) return kInvalidArgument; *i = PFactoryInfo("K7da", "", "", PFactoryInfo::kUnicode); return kResultOk; }
  int32 PLUGIN_API countClasses() override { return 1; }
  tresult PLUGIN_API getClassInfo(int32 i, PClassInfo* c) override { if (i || !c) return kInvalidArgument; *c = PClassInfo(kCid, PClassInfo::kManyInstances, kVstAudioEffectClass, "K7da Effect"); return kResultOk; }
  tresult PLUGIN_API getClassInfo2(int32 i, PClassInfo2* c) override {
    if (i || !c) return kInvalidArgument;
    *c = PClassInfo2(kCid, PClassInfo::kManyInstances, kVstAudioEffectClass, "K7da Effect", kSimpleModeSupported, "Fx|Channel Strip", "K7da", K7_VERSION, kVstVersionString);
    return kResultOk;
  }
  tresult PLUGIN_API createInstance(FIDString cid, FIDString iid, void** o) override {
    if (!o) return kInvalidArgument;
    *o = nullptr;
    if (!cid || !iid || !iidEqual(cid, kCid)) return kInvalidArgument;
    Plugin* p = new Plugin(); tresult r = p->queryInterface(*(const TUID*)iid, o); p->release(); return r;
  }
};

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) { if (why == DLL_PROCESS_ATTACH) { gInst = h; DisableThreadLibraryCalls(h); } return TRUE; }
EXPORT bool InitDll() { return true; }
EXPORT bool ExitDll() { return true; }
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
EXPORT bool ModuleEntry(void*) { return true; }
EXPORT bool ModuleExit() { return true; }
#endif
EXPORT IPluginFactory* PLUGIN_API GetPluginFactory() { static Factory f; return &f; }
