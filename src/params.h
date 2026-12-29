// K7da Effect - tabla de parametros, conversiones y presets de fabrica
#pragma once
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum ParamId {
  P_BYPASS, P_IN, P_OUT,
  P_EQ_ON, P_HP_F, P_LS_F, P_LS_G, P_LM_F, P_LM_G, P_LM_Q, P_HM_F, P_HM_G, P_HM_Q, P_HS_F, P_HS_G, P_LP_F,
  P_CO_ON, P_CO_THR, P_CO_RATIO, P_CO_ATT, P_CO_REL, P_CO_KNEE, P_CO_GAIN, P_CO_MIX,
  P_SA_ON, P_SA_DRIVE, P_SA_TYPE, P_SA_TONE, P_SA_MIX,
  P_AI_ON, P_AI_AIR, P_AI_PRES, P_AI_SMOOTH,
  P_DE_ON, P_DE_SYNC, P_DE_TIME, P_DE_DIV, P_DE_FB, P_DE_TONE, P_DE_LOW, P_DE_DUCK, P_DE_WIDTH, P_DE_PING, P_DE_MIX,
  P_RE_ON, P_RE_DECAY, P_RE_SIZE, P_RE_PRE, P_RE_DAMP, P_RE_LOW, P_RE_WIDTH, P_RE_MIX,
  // Agregados en la 1.1. Los numeros son la identidad del parametro en los proyectos
  // guardados: lo nuevo va siempre al final, nunca en medio.
  P_GA_ON, P_GA_THR, P_GA_RANGE, P_GA_ATT, P_GA_HOLD, P_GA_REL, P_GA_LOW,
  P_HP_S, P_LP_S, P_CO_MODE, P_CO_AUTO, P_AI_DEESS, P_DE_TAPE, P_RE_TYPE, P_RE_DUCK,
  // Agregados en la 1.2
  P_TU_ON, P_TU_KEY, P_TU_SCALE, P_TU_SPEED, P_TU_HUMAN,
  P_DB_ON, P_DB_V1, P_DB_V2, P_DB_DETUNE, P_DB_WIDTH, P_DB_MIX,
  P_COUNT,
  P_V10 = P_GA_ON,  // cantidad de parametros de la 1.0
  P_V11 = P_TU_ON   // y de la 1.1
};

enum Curve { LIN, LOG, TOG, LST };
enum Unit { U_NONE, U_DB, U_HZ, U_MS, U_S, U_PCT, U_BIPCT, U_RATIO, U_Q };

struct ParamDef {
  const char* name;   // nombre completo (automatizacion en el host)
  const char* label;  // nombre corto (interfaz)
  float lo, hi, def;
  Curve curve;
  Unit unit;
  const char* const* list;
};

static const char* const kOnOff[] = {"Off", "On"};
static const char* const kSatTypes[] = {"Tape", "Tube", "Edge"};
static const char* const kSlopes[] = {"12 dB/oct", "24 dB/oct", "48 dB/oct"};
static const char* const kCompModes[] = {"Clean", "Opto", "FET"};
static const char* const kRevTypes[] = {"Room", "Plate", "Hall"};
static const char* const kKeys[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* const kScales[] = {"Chromatic", "Major", "Minor"};
static const char* const kIvs[] = {"Off", "-8va", "-6ta", "-5ta", "-4ta", "-3ra", "Doble", "+3ra", "+4ta", "+5ta", "+6ta", "+8va"};
static const char* const kDivs[] = {"1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/1"};
static const float kDivBeats[] = {0.125f, 1.f / 6, 0.25f, 0.375f, 1.f / 3, 0.5f, 0.75f, 2.f / 3, 1.f, 1.5f, 2.f, 4.f};

static const ParamDef kParams[P_COUNT] = {
  {"Bypass", "Bypass", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Input", "Input", -24, 24, 0, LIN, U_DB, 0},
  {"Output", "Output", -24, 24, 0, LIN, U_DB, 0},

  {"EQ On", "EQ", 0, 1, 1, TOG, U_NONE, kOnOff},
  {"EQ Low Cut Freq", "Low Cut", 20, 20000, 20, LOG, U_HZ, 0},
  {"EQ Low Shelf Freq", "Low Shelf", 20, 20000, 120, LOG, U_HZ, 0},
  {"EQ Low Shelf Gain", "Low Shelf", -18, 18, 0, LIN, U_DB, 0},
  {"EQ Low Mid Freq", "Low Mid", 20, 20000, 400, LOG, U_HZ, 0},
  {"EQ Low Mid Gain", "Low Mid", -18, 18, 0, LIN, U_DB, 0},
  {"EQ Low Mid Q", "Low Mid", 0.3f, 10, 1, LOG, U_Q, 0},
  {"EQ High Mid Freq", "High Mid", 20, 20000, 2500, LOG, U_HZ, 0},
  {"EQ High Mid Gain", "High Mid", -18, 18, 0, LIN, U_DB, 0},
  {"EQ High Mid Q", "High Mid", 0.3f, 10, 1, LOG, U_Q, 0},
  {"EQ High Shelf Freq", "High Shelf", 20, 20000, 8000, LOG, U_HZ, 0},
  {"EQ High Shelf Gain", "High Shelf", -18, 18, 0, LIN, U_DB, 0},
  {"EQ High Cut Freq", "High Cut", 20, 20000, 20000, LOG, U_HZ, 0},

  {"Comp On", "Compressor", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Comp Threshold", "Threshold", -60, 0, -18, LIN, U_DB, 0},
  {"Comp Ratio", "Ratio", 1, 20, 3, LOG, U_RATIO, 0},
  {"Comp Attack", "Attack", 0.1f, 100, 8, LOG, U_MS, 0},
  {"Comp Release", "Release", 10, 1000, 120, LOG, U_MS, 0},
  {"Comp Knee", "Knee", 0, 18, 6, LIN, U_DB, 0},
  {"Comp Makeup", "Makeup", 0, 24, 0, LIN, U_DB, 0},
  {"Comp Mix", "Mix", 0, 100, 100, LIN, U_PCT, 0},

  {"Sat On", "Saturation", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Sat Drive", "Drive", 0, 100, 25, LIN, U_PCT, 0},
  {"Sat Type", "Type", 0, 2, 0, LST, U_NONE, kSatTypes},
  {"Sat Tone", "Tone", -100, 100, 0, LIN, U_BIPCT, 0},
  {"Sat Mix", "Mix", 0, 100, 100, LIN, U_PCT, 0},

  {"Air On", "Air", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Air Amount", "Air", 0, 100, 35, LIN, U_PCT, 0},
  {"Air Presence", "Presence", 0, 100, 15, LIN, U_PCT, 0},
  {"Air Smooth", "Smooth", 0, 100, 50, LIN, U_PCT, 0},

  {"Delay On", "Delay", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Delay Sync", "Sync", 0, 1, 1, TOG, U_NONE, kOnOff},
  {"Delay Time", "Time", 10, 2000, 350, LOG, U_MS, 0},
  {"Delay Division", "Time", 0, 11, 8, LST, U_NONE, kDivs},
  {"Delay Feedback", "Feedback", 0, 100, 30, LIN, U_PCT, 0},
  {"Delay Tone", "Tone", 800, 18000, 6000, LOG, U_HZ, 0},
  {"Delay Low Cut", "Low Cut", 20, 1000, 180, LOG, U_HZ, 0},
  {"Delay Duck", "Duck", 0, 100, 30, LIN, U_PCT, 0},
  {"Delay Width", "Width", 0, 100, 100, LIN, U_PCT, 0},
  {"Delay Ping-Pong", "Ping-pong", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Delay Mix", "Mix", 0, 100, 18, LIN, U_PCT, 0},

  {"Reverb On", "Reverb", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Reverb Decay", "Decay", 0.2f, 12, 1.8f, LOG, U_S, 0},
  {"Reverb Size", "Size", 0, 100, 55, LIN, U_PCT, 0},
  {"Reverb Pre-delay", "Pre-delay", 0, 200, 20, LIN, U_MS, 0},
  {"Reverb Damp", "Damp", 0, 100, 40, LIN, U_PCT, 0},
  {"Reverb Low Cut", "Low Cut", 20, 1000, 180, LOG, U_HZ, 0},
  {"Reverb Width", "Width", 0, 100, 100, LIN, U_PCT, 0},
  {"Reverb Mix", "Mix", 0, 100, 20, LIN, U_PCT, 0},

  {"Gate On", "Gate", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Gate Threshold", "Threshold", -80, 0, -45, LIN, U_DB, 0},
  {"Gate Range", "Range", -80, 0, -80, LIN, U_DB, 0},
  {"Gate Attack", "Attack", 0.05f, 50, 1, LOG, U_MS, 0},
  {"Gate Hold", "Hold", 1, 1000, 80, LOG, U_MS, 0},
  {"Gate Release", "Release", 5, 2000, 180, LOG, U_MS, 0},
  {"Gate Filter", "Filter", 20, 1000, 120, LOG, U_HZ, 0},
  {"EQ Low Cut Slope", "Low Cut", 0, 2, 1, LST, U_NONE, kSlopes},
  {"EQ High Cut Slope", "High Cut", 0, 2, 1, LST, U_NONE, kSlopes},
  {"Comp Mode", "Mode", 0, 2, 0, LST, U_NONE, kCompModes},
  {"Comp Auto Gain", "Auto gain", 0, 1, 1, TOG, U_NONE, kOnOff},
  {"Air De-ess", "De-ess", 0, 100, 0, LIN, U_PCT, 0},
  {"Delay Tape", "Tape", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Reverb Type", "Type", 0, 2, 2, LST, U_NONE, kRevTypes},
  {"Reverb Duck", "Duck", 0, 1, 0, TOG, U_NONE, kOnOff},

  {"Tune On", "Tune", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Tune Key", "Key", 0, 11, 0, LST, U_NONE, kKeys},
  {"Tune Scale", "Scale", 0, 2, 0, LST, U_NONE, kScales},
  {"Tune Retune Speed", "Retune Speed", 0, 200, 20, LIN, U_MS, 0},
  {"Tune Humanize", "Humanize", 0, 100, 0, LIN, U_PCT, 0},
  {"Doubler On", "Doubler", 0, 1, 0, TOG, U_NONE, kOnOff},
  {"Doubler Voice 1", "Voz 1", 0, 11, 6, LST, U_NONE, kIvs},
  {"Doubler Voice 2", "Voz 2", 0, 11, 6, LST, U_NONE, kIvs},
  {"Doubler Detune", "Detune", 0, 100, 35, LIN, U_PCT, 0},
  {"Doubler Width", "Width", 0, 100, 100, LIN, U_PCT, 0},
  {"Doubler Mix", "Mix", 0, 100, 45, LIN, U_PCT, 0},
};

// Orden en que el host los lista (sigue la cadena de sonido)
static const short kOrder[P_COUNT] = {
  P_BYPASS, P_IN, P_OUT,
  P_TU_ON, P_TU_KEY, P_TU_SCALE, P_TU_SPEED, P_TU_HUMAN,
  P_GA_ON, P_GA_THR, P_GA_RANGE, P_GA_ATT, P_GA_HOLD, P_GA_REL, P_GA_LOW,
  P_EQ_ON, P_HP_F, P_HP_S, P_LS_F, P_LS_G, P_LM_F, P_LM_G, P_LM_Q, P_HM_F, P_HM_G, P_HM_Q, P_HS_F, P_HS_G, P_LP_F, P_LP_S,
  P_CO_ON, P_CO_MODE, P_CO_THR, P_CO_RATIO, P_CO_ATT, P_CO_REL, P_CO_KNEE, P_CO_GAIN, P_CO_AUTO, P_CO_MIX,
  P_SA_ON, P_SA_DRIVE, P_SA_TYPE, P_SA_TONE, P_SA_MIX,
  P_AI_ON, P_AI_AIR, P_AI_PRES, P_AI_DEESS, P_AI_SMOOTH,
  P_DB_ON, P_DB_V1, P_DB_V2, P_DB_DETUNE, P_DB_WIDTH, P_DB_MIX,
  P_DE_ON, P_DE_SYNC, P_DE_TIME, P_DE_DIV, P_DE_FB, P_DE_TONE, P_DE_LOW, P_DE_DUCK, P_DE_WIDTH, P_DE_PING, P_DE_TAPE, P_DE_MIX,
  P_RE_ON, P_RE_TYPE, P_RE_DECAY, P_RE_SIZE, P_RE_PRE, P_RE_DAMP, P_RE_LOW, P_RE_WIDTH, P_RE_DUCK, P_RE_MIX,
};

static inline double clamp01(double x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

static inline double toPlain(int id, double n) {
  const ParamDef& p = kParams[id];
  n = clamp01(n);
  switch (p.curve) {
    case LOG: return n >= 1 ? p.hi : p.lo * exp(n * log((double)p.hi / p.lo));
    case TOG: return n >= 0.5 ? 1 : 0;
    case LST: return floor(n * (p.hi) + 0.5);
    default: return p.lo + n * (p.hi - p.lo);
  }
}
static inline double toNorm(int id, double v) {
  const ParamDef& p = kParams[id];
  if (v <= p.lo) return 0;
  if (v >= p.hi) return 1;
  if (p.curve == LOG) return log(v / p.lo) / log((double)p.hi / p.lo);
  return (v - p.lo) / (p.hi - p.lo);
}
static inline double defNorm(int id) { return toNorm(id, kParams[id].def); }
static inline int stepCount(int id) {
  return kParams[id].curve == TOG ? 1 : kParams[id].curve == LST ? (int)kParams[id].hi : 0;
}

// Numeros a texto y de vuelta sin depender del idioma del sistema (en espanol, printf usaria coma)
static inline char* putNum(char* d, double v, int dec, bool plus) {
  bool neg = v < 0; if (neg) v = -v;
  long long k = dec == 0 ? 1 : dec == 1 ? 10 : 100, q = (long long)(v * k + 0.5), i = q / k, f = q % k;
  if (neg && q) *d++ = '-'; else if (plus && q) *d++ = '+';
  char t[24]; int n = 0;
  do t[n++] = (char)('0' + i % 10); while ((i /= 10) && n < 20);
  while (n) *d++ = t[--n];
  if (dec) { *d++ = '.'; if (dec == 2) *d++ = (char)('0' + f / 10); *d++ = (char)('0' + f % 10); }
  *d = 0; return d;
}
static inline bool readNum(const char*& s, double& v) {
  while (*s == ' ') s++;
  bool neg = *s == '-'; if (*s == '-' || *s == '+') s++;
  double x = 0, k = 1; int n = 0;
  for (; *s >= '0' && *s <= '9'; s++, n++) if (n < 15) x = x * 10 + (*s - '0');
  if (*s == '.' || *s == ',') for (s++; *s >= '0' && *s <= '9'; s++, n++) if (k > 1e-12) x += (*s - '0') * (k *= 0.1);
  if (!n) return false;
  v = neg ? -x : x; return true;
}

// s debe tener al menos 32 caracteres
static inline void formatParam(int id, double norm, char* s) {
  const ParamDef& p = kParams[id];
  double v = toPlain(id, norm);
  if (p.list) { strcpy(s, p.list[(int)v]); return; }
  if (((id == P_HP_F || id == P_GA_LOW) && v <= 20.01) || (id == P_LP_F && v >= 19999)) { strcpy(s, "Off"); return; }
  if (id == P_GA_RANGE && v <= -79.9) { strcpy(s, "Mute"); return; }
  switch (p.unit) {
    case U_DB: strcpy(putNum(s, v, 1, p.lo < 0 && p.hi > 0), " dB"); break;
    case U_HZ: if (v < 999.5) strcpy(putNum(s, v, 0, false), " Hz"); else strcpy(putNum(s, v / 1000, v < 9995 ? 2 : 1, false), " kHz"); break;
    case U_MS: if (id == P_TU_SPEED) { strcpy(putNum(s, v, 0, false), " ms"); break; } strcpy(putNum(s, v, v < 0.995 ? 2 : v < 9.95 ? 1 : 0, false), " ms"); break;
    case U_S: strcpy(putNum(s, v, 1, false), " s"); break;
    case U_PCT: strcpy(putNum(s, v, 0, false), "%"); break;
    case U_BIPCT: putNum(s, v, 0, true); break;
    case U_RATIO: strcpy(putNum(s, v, 1, false), ":1"); break;
    default: putNum(s, v, 2, false);
  }
}
static inline bool parseParam(int id, const char* s, double* norm) {
  const ParamDef& p = kParams[id];
  while (*s == ' ') s++;
  if (p.list) {
    for (int i = 0; i <= (int)p.hi; i++) if (!strcmp(s, p.list[i])) { *norm = i / p.hi; return true; }
    if (p.list == kDivs || p.curve == TOG) return false;
  }
  char c = s[0] | 32;
  if (c == 'o' || c == 'm') { *norm = id == P_LP_F ? 1 : 0; return true; }  // "Off", "Mute"
  double v;
  if (!readNum(s, v)) return false;
  bool k = strchr(s, 'k') || strchr(s, 'K'), ms = strchr(s, 'm') || strchr(s, 'M');
  if (p.unit == U_HZ && k) v *= 1000;
  if (p.unit == U_S && ms) v *= 0.001;
  if (p.unit == U_MS && !ms && strchr(s, 's')) v *= 1000;
  if (p.list) v = v >= 40 ? 2 : v >= 20 ? 1 : 0;  // pendientes: "24"
  *norm = toNorm(id, v);
  return true;
}

// ---------------------------------------------------------------- presets
// El ruido, el volumen y la tonalidad dependen de cada grabacion, no del sonido buscado: por eso los
// presets no tocan Tune, Gate, Input ni Output (solo "Init" devuelve todo a cero).
static inline bool presetTouches(int id) { return id != P_BYPASS && id != P_IN && id != P_OUT && !(id >= P_GA_ON && id <= P_GA_LOW) && !(id >= P_TU_ON && id <= P_TU_HUMAN); }

struct PV { short id; float v; };
enum PresetCat { C_VOZ, C_RITMO, C_INST, C_MIX, C_DOBLE, C_COUNT, C_NONE };
static const char* const kCats[C_COUNT] = {"Voz", "Ritmo", "Instrumentos", "Mezcla y efectos", "Dobles y armonías"};
struct Preset { const char* name; PresetCat cat; PV v[46]; };
#define END {-1, 0}
static const Preset kPresets[] = {
  {"Init", C_NONE, {END}},

  {"Voz Trap", C_VOZ, {{P_HP_F, 95}, {P_LM_F, 330}, {P_LM_G, -3}, {P_LM_Q, 1.2f}, {P_HM_F, 3400}, {P_HM_G, 2}, {P_HM_Q, .9f}, {P_HS_F, 9000}, {P_HS_G, 1.5f},
    {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -20}, {P_CO_RATIO, 4}, {P_CO_ATT, 8}, {P_CO_REL, 90}, {P_CO_GAIN, 2.5f}, {P_SA_ON, 1}, {P_SA_DRIVE, 22}, {P_SA_MIX, 70},
    {P_AI_ON, 1}, {P_AI_AIR, 45}, {P_AI_PRES, 18}, {P_AI_DEESS, 45}, {P_DE_ON, 1}, {P_DE_DIV, 8}, {P_DE_FB, 24}, {P_DE_DUCK, 60}, {P_DE_MIX, 12},
    {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 1.5f}, {P_RE_PRE, 28}, {P_RE_LOW, 250}, {P_RE_MIX, 12}, {P_RE_DUCK, 1}, END}},
  {"Voz Melódica", C_VOZ, {{P_HP_F, 85}, {P_LM_F, 280}, {P_LM_G, -2.5f}, {P_HM_F, 4200}, {P_HM_G, 1.5f}, {P_HS_F, 10000}, {P_HS_G, 2},
    {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -20}, {P_CO_RATIO, 3}, {P_CO_ATT, 10}, {P_CO_REL, 130}, {P_CO_GAIN, 2}, {P_SA_ON, 1}, {P_SA_DRIVE, 14}, {P_SA_TYPE, 1}, {P_SA_MIX, 60},
    {P_AI_ON, 1}, {P_AI_AIR, 50}, {P_AI_PRES, 12}, {P_AI_DEESS, 50}, {P_DE_ON, 1}, {P_DE_DIV, 6}, {P_DE_FB, 34}, {P_DE_PING, 1}, {P_DE_DUCK, 55}, {P_DE_MIX, 17},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 2.8f}, {P_RE_SIZE, 72}, {P_RE_PRE, 40}, {P_RE_LOW, 260}, {P_RE_MIX, 21}, {P_RE_DUCK, 1}, END}},
  {"Rap Seco", C_VOZ, {{P_HP_F, 90}, {P_LM_F, 350}, {P_LM_G, -3.5f}, {P_LM_Q, 1.3f}, {P_HM_F, 3000}, {P_HM_G, 2.5f}, {P_HM_Q, .8f},
    {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -22}, {P_CO_RATIO, 5}, {P_CO_ATT, 5}, {P_CO_REL, 70}, {P_CO_GAIN, 2.5f}, {P_SA_ON, 1}, {P_SA_DRIVE, 32}, {P_SA_MIX, 65},
    {P_AI_ON, 1}, {P_AI_AIR, 32}, {P_AI_PRES, 22}, {P_AI_DEESS, 45}, {P_RE_ON, 1}, {P_RE_TYPE, 0}, {P_RE_DECAY, .5f}, {P_RE_SIZE, 25}, {P_RE_PRE, 4}, {P_RE_LOW, 320}, {P_RE_MIX, 9}, END}},
  {"Reggaetón", C_VOZ, {{P_HP_F, 100}, {P_LM_F, 300}, {P_LM_G, -2.5f}, {P_HM_F, 5000}, {P_HM_G, 2.5f}, {P_HM_Q, .7f}, {P_HS_F, 11000}, {P_HS_G, 2},
    {P_CO_ON, 1}, {P_CO_MODE, 0}, {P_CO_THR, -22}, {P_CO_RATIO, 4}, {P_CO_ATT, 4}, {P_CO_REL, 80}, {P_CO_GAIN, 3}, {P_SA_ON, 1}, {P_SA_DRIVE, 16}, {P_SA_TYPE, 1}, {P_SA_MIX, 65},
    {P_AI_ON, 1}, {P_AI_AIR, 55}, {P_AI_PRES, 20}, {P_AI_DEESS, 55}, {P_DE_ON, 1}, {P_DE_DIV, 5}, {P_DE_FB, 22}, {P_DE_PING, 1}, {P_DE_DUCK, 70}, {P_DE_MIX, 13},
    {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 1.8f}, {P_RE_SIZE, 60}, {P_RE_PRE, 24}, {P_RE_LOW, 280}, {P_RE_MIX, 14}, {P_RE_DUCK, 1}, END}},
  {"Ad-libs", C_VOZ, {{P_HP_F, 260}, {P_LP_F, 9500}, {P_HM_F, 2200}, {P_HM_G, 3}, {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -26}, {P_CO_RATIO, 6}, {P_CO_ATT, 4}, {P_CO_REL, 80}, {P_CO_GAIN, 2.5f},
    {P_SA_ON, 1}, {P_SA_DRIVE, 45}, {P_SA_TYPE, 2}, {P_SA_MIX, 45}, {P_AI_ON, 1}, {P_AI_AIR, 0}, {P_AI_PRES, 0}, {P_AI_DEESS, 55}, {P_DE_ON, 1}, {P_DE_DIV, 5}, {P_DE_FB, 45}, {P_DE_PING, 1}, {P_DE_DUCK, 25}, {P_DE_MIX, 28},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 3.4f}, {P_RE_SIZE, 80}, {P_RE_PRE, 15}, {P_RE_LOW, 350}, {P_RE_MIX, 28}, END}},
  {"Coros Anchos", C_VOZ, {{P_HP_F, 180}, {P_LM_F, 420}, {P_LM_G, -3}, {P_HS_F, 8000}, {P_HS_G, 2.5f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -24}, {P_CO_RATIO, 4}, {P_CO_ATT, 6}, {P_CO_REL, 150},
    {P_AI_ON, 1}, {P_AI_AIR, 60}, {P_AI_PRES, 5}, {P_AI_DEESS, 65}, {P_DE_ON, 1}, {P_DE_SYNC, 0}, {P_DE_TIME, 24}, {P_DE_FB, 0}, {P_DE_TONE, 9000}, {P_DE_DUCK, 0}, {P_DE_MIX, 32},
    {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 2.2f}, {P_RE_SIZE, 70}, {P_RE_PRE, 12}, {P_RE_LOW, 320}, {P_RE_MIX, 24}, {P_DB_ON, 1}, {P_DB_DETUNE, 50}, {P_DB_MIX, 60}, END}},
  {"Íntima", C_VOZ, {{P_HP_F, 70}, {P_LS_F, 160}, {P_LS_G, 1.5f}, {P_LM_F, 420}, {P_LM_G, -2}, {P_HM_F, 3000}, {P_HM_G, 1}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -28}, {P_CO_RATIO, 4}, {P_CO_ATT, 12}, {P_CO_REL, 160}, {P_CO_GAIN, 4},
    {P_SA_ON, 1}, {P_SA_DRIVE, 18}, {P_SA_MIX, 70}, {P_AI_ON, 1}, {P_AI_AIR, 62}, {P_AI_PRES, 8}, {P_AI_DEESS, 65},
    {P_RE_ON, 1}, {P_RE_TYPE, 0}, {P_RE_DECAY, .9f}, {P_RE_SIZE, 45}, {P_RE_PRE, 10}, {P_RE_LOW, 220}, {P_RE_MIX, 11}, END}},
  {"Podcast", C_VOZ, {{P_HP_F, 75}, {P_LM_F, 260}, {P_LM_G, -2.5f}, {P_HM_F, 3500}, {P_HM_G, 2}, {P_HM_Q, .7f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -24}, {P_CO_RATIO, 4}, {P_CO_ATT, 4}, {P_CO_REL, 140}, {P_CO_GAIN, 3},
    {P_AI_ON, 1}, {P_AI_AIR, 25}, {P_AI_PRES, 12}, {P_AI_DEESS, 60}, END}},

  {"808 con Peso", C_RITMO, {{P_HP_F, 28}, {P_LS_F, 65}, {P_LS_G, 2.5f}, {P_LM_F, 240}, {P_LM_G, -2}, {P_CO_ON, 1}, {P_CO_THR, -13}, {P_CO_RATIO, 3}, {P_CO_ATT, 22}, {P_CO_REL, 110},
    {P_SA_ON, 1}, {P_SA_DRIVE, 48}, {P_SA_TYPE, 1}, {P_SA_TONE, 12}, {P_SA_MIX, 75}, END}},
  {"Drums con Punch", C_RITMO, {{P_HP_F, 30}, {P_LM_F, 380}, {P_LM_G, -2.5f}, {P_HS_F, 9000}, {P_HS_G, 1.5f}, {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -16}, {P_CO_RATIO, 4}, {P_CO_ATT, 60}, {P_CO_REL, 100}, {P_CO_MIX, 70},
    {P_SA_ON, 1}, {P_SA_DRIVE, 28}, {P_SA_MIX, 60}, {P_AI_ON, 1}, {P_AI_AIR, 25}, {P_AI_PRES, 10}, END}},
  {"Snare Brillante", C_RITMO, {{P_HP_F, 110}, {P_LM_F, 220}, {P_LM_G, 2}, {P_LM_Q, 1.4f}, {P_HM_F, 5200}, {P_HM_G, 3}, {P_HM_Q, .8f}, {P_CO_ON, 1}, {P_CO_THR, -14}, {P_CO_RATIO, 4}, {P_CO_ATT, 16}, {P_CO_REL, 80}, {P_CO_GAIN, 1},
    {P_SA_ON, 1}, {P_SA_DRIVE, 30}, {P_SA_MIX, 60}, {P_AI_ON, 1}, {P_AI_AIR, 35}, {P_AI_PRES, 15}, {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, .8f}, {P_RE_SIZE, 35}, {P_RE_PRE, 0}, {P_RE_LOW, 400}, {P_RE_MIX, 14}, END}},
  {"Loop Lo-fi", C_RITMO, {{P_HP_F, 70}, {P_HP_S, 0}, {P_LP_F, 7500}, {P_LP_S, 0}, {P_LM_F, 700}, {P_LM_G, 2}, {P_LM_Q, .6f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -20}, {P_CO_RATIO, 4}, {P_CO_ATT, 20}, {P_CO_REL, 200}, {P_CO_GAIN, 1},
    {P_SA_ON, 1}, {P_SA_DRIVE, 52}, {P_SA_TONE, -20}, END}},

  {"Melodía Espacial", C_INST, {{P_HP_F, 140}, {P_LM_F, 420}, {P_LM_G, -2}, {P_AI_ON, 1}, {P_AI_AIR, 30}, {P_AI_PRES, 5}, {P_DE_ON, 1}, {P_DE_DIV, 6}, {P_DE_FB, 48}, {P_DE_PING, 1}, {P_DE_TONE, 4500}, {P_DE_DUCK, 20}, {P_DE_MIX, 26},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 5.5f}, {P_RE_SIZE, 90}, {P_RE_PRE, 30}, {P_RE_DAMP, 35}, {P_RE_MIX, 34}, END}},
  {"Guitarra Trap", C_INST, {{P_HP_F, 120}, {P_LM_F, 380}, {P_LM_G, -2.5f}, {P_HM_F, 3200}, {P_HM_G, 1.5f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -20}, {P_CO_RATIO, 3}, {P_CO_ATT, 14}, {P_CO_REL, 140}, {P_CO_GAIN, 1.5f},
    {P_SA_ON, 1}, {P_SA_DRIVE, 20}, {P_SA_MIX, 60}, {P_DE_ON, 1}, {P_DE_DIV, 6}, {P_DE_TAPE, 1}, {P_DE_FB, 32}, {P_DE_TONE, 4000}, {P_DE_DUCK, 30}, {P_DE_MIX, 18},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 3}, {P_RE_SIZE, 75}, {P_RE_PRE, 20}, {P_RE_MIX, 22}, END}},
  {"Piano Cálido", C_INST, {{P_HP_F, 45}, {P_LS_F, 180}, {P_LS_G, 1.5f}, {P_LP_F, 11000}, {P_LP_S, 0}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -20}, {P_CO_RATIO, 2.5f}, {P_CO_ATT, 20}, {P_CO_REL, 180},
    {P_SA_ON, 1}, {P_SA_DRIVE, 24}, {P_SA_TONE, -8}, {P_SA_MIX, 75}, {P_RE_ON, 1}, {P_RE_TYPE, 0}, {P_RE_DECAY, 1.6f}, {P_RE_SIZE, 65}, {P_RE_PRE, 8}, {P_RE_MIX, 18}, END}},
  {"Synth Ancho", C_INST, {{P_HP_F, 110}, {P_LM_F, 350}, {P_LM_G, -2}, {P_HS_F, 9000}, {P_HS_G, 1.5f}, {P_AI_ON, 1}, {P_AI_AIR, 35}, {P_AI_PRES, 8}, {P_DE_ON, 1}, {P_DE_SYNC, 0}, {P_DE_TIME, 18}, {P_DE_FB, 0}, {P_DE_TONE, 12000}, {P_DE_LOW, 300}, {P_DE_DUCK, 0}, {P_DE_MIX, 30},
    {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 2.4f}, {P_RE_SIZE, 70}, {P_RE_PRE, 10}, {P_RE_LOW, 300}, {P_RE_MIX, 18}, END}},

  {"Mezcla Sedosa", C_MIX, {{P_HP_F, 24}, {P_LM_F, 300}, {P_LM_G, -.8f}, {P_LM_Q, .7f}, {P_CO_ON, 1}, {P_CO_THR, -14}, {P_CO_RATIO, 1.6f}, {P_CO_ATT, 30}, {P_CO_REL, 180}, {P_CO_KNEE, 10},
    {P_SA_ON, 1}, {P_SA_DRIVE, 10}, {P_SA_MIX, 60}, {P_AI_ON, 1}, {P_AI_AIR, 18}, {P_AI_PRES, 4}, END}},
  {"Pegamento de Bus", C_MIX, {{P_HP_F, 22}, {P_CO_ON, 1}, {P_CO_MODE, 0}, {P_CO_THR, -16}, {P_CO_RATIO, 2}, {P_CO_ATT, 30}, {P_CO_REL, 120}, {P_CO_KNEE, 8}, {P_SA_ON, 1}, {P_SA_DRIVE, 16}, {P_SA_MIX, 50}, END}},
  {"Teléfono", C_MIX, {{P_HP_F, 420}, {P_HP_S, 2}, {P_LP_F, 3300}, {P_LP_S, 2}, {P_HM_F, 1500}, {P_HM_G, 3}, {P_HM_Q, 1.1f}, {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -22}, {P_CO_RATIO, 6}, {P_CO_ATT, 3}, {P_CO_REL, 80}, {P_CO_AUTO, 0}, {P_CO_GAIN, 7},
    {P_SA_ON, 1}, {P_SA_DRIVE, 60}, {P_SA_TYPE, 2}, END}},
  {"Dub Infinito", C_MIX, {{P_HP_F, 120}, {P_DE_ON, 1}, {P_DE_DIV, 6}, {P_DE_FB, 82}, {P_DE_TONE, 2600}, {P_DE_LOW, 260}, {P_DE_TAPE, 1}, {P_DE_PING, 1}, {P_DE_DUCK, 35}, {P_DE_MIX, 34},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 4}, {P_RE_SIZE, 85}, {P_RE_DAMP, 60}, {P_RE_MIX, 20}, END}},
  {"Nube", C_MIX, {{P_HP_F, 200}, {P_LP_F, 12000}, {P_DE_ON, 1}, {P_DE_DIV, 5}, {P_DE_FB, 55}, {P_DE_TAPE, 1}, {P_DE_PING, 1}, {P_DE_TONE, 3500}, {P_DE_DUCK, 0}, {P_DE_MIX, 40},
    {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 9}, {P_RE_SIZE, 100}, {P_RE_PRE, 0}, {P_RE_DAMP, 45}, {P_RE_LOW, 300}, {P_RE_MIX, 60}, END}},

  // 1.2: siempre al final, para que los proyectos guardados sigan apuntando al mismo preset
  {"Doble Ancho", C_DOBLE, {{P_HP_F, 95}, {P_LM_F, 340}, {P_LM_G, -2}, {P_HS_F, 9000}, {P_HS_G, 1.5f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -21}, {P_CO_RATIO, 3.5f}, {P_CO_ATT, 9}, {P_CO_REL, 120},
    {P_AI_ON, 1}, {P_AI_AIR, 38}, {P_AI_PRES, 12}, {P_AI_DEESS, 40}, {P_DB_ON, 1}, {P_DB_V1, 6}, {P_DB_V2, 6}, {P_DB_DETUNE, 45}, {P_DB_MIX, 62}, {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 1.3f}, {P_RE_LOW, 280}, {P_RE_MIX, 9}, {P_RE_DUCK, 1}, END}},
  {"Terceras", C_DOBLE, {{P_HP_F, 100}, {P_LM_F, 360}, {P_LM_G, -2}, {P_HS_F, 9500}, {P_HS_G, 1.5f}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -21}, {P_CO_RATIO, 3.5f}, {P_CO_ATT, 9}, {P_CO_REL, 130},
    {P_AI_ON, 1}, {P_AI_AIR, 38}, {P_AI_PRES, 12}, {P_AI_DEESS, 40}, {P_DB_ON, 1}, {P_DB_V1, 7}, {P_DB_V2, 7}, {P_DB_DETUNE, 35}, {P_DB_MIX, 48}, {P_RE_ON, 1}, {P_RE_TYPE, 1}, {P_RE_DECAY, 1.6f}, {P_RE_PRE, 24}, {P_RE_LOW, 280}, {P_RE_MIX, 12}, {P_RE_DUCK, 1}, END}},
  {"Coro 3ra y 5ta", C_DOBLE, {{P_HP_F, 110}, {P_LM_F, 380}, {P_LM_G, -2.5f}, {P_HS_F, 9000}, {P_HS_G, 2}, {P_CO_ON, 1}, {P_CO_MODE, 1}, {P_CO_THR, -22}, {P_CO_RATIO, 4}, {P_CO_ATT, 8}, {P_CO_REL, 140},
    {P_AI_ON, 1}, {P_AI_AIR, 42}, {P_AI_PRES, 12}, {P_AI_DEESS, 45}, {P_DB_ON, 1}, {P_DB_V1, 7}, {P_DB_V2, 9}, {P_DB_DETUNE, 40}, {P_DB_MIX, 55}, {P_RE_ON, 1}, {P_RE_TYPE, 2}, {P_RE_DECAY, 2.4f}, {P_RE_SIZE, 65}, {P_RE_PRE, 30}, {P_RE_LOW, 280}, {P_RE_MIX, 18}, {P_RE_DUCK, 1}, END}},
  {"Octavas", C_DOBLE, {{P_HP_F, 70}, {P_LM_F, 340}, {P_LM_G, -2}, {P_HS_F, 9000}, {P_HS_G, 1.5f}, {P_CO_ON, 1}, {P_CO_MODE, 2}, {P_CO_THR, -20}, {P_CO_RATIO, 4}, {P_CO_ATT, 8}, {P_CO_REL, 90}, {P_CO_GAIN, 1.5f},
    {P_AI_ON, 1}, {P_AI_AIR, 36}, {P_AI_PRES, 14}, {P_AI_DEESS, 40}, {P_DB_ON, 1}, {P_DB_V1, 1}, {P_DB_V2, 11}, {P_DB_DETUNE, 25}, {P_DB_WIDTH, 60}, {P_DB_MIX, 40}, END}},
};
#undef END
enum { kNumPresets = sizeof(kPresets) / sizeof(kPresets[0]) };
static inline void presetValues(int k, double* norm) {
  for (int i = 0; i < P_COUNT; i++) norm[i] = defNorm(i);
  for (const PV* v = kPresets[k].v; v->id >= 0; v++) norm[v->id] = toNorm(v->id, v->v);
}
