// Instalador de los plugins K7da: un solo .exe que deja el plugin en la carpeta VST3 de Windows.
// Doble clic: instala o actualiza, sin preguntas. La misma ventana lo desinstala.
// Tambien sin ventana: /S instala, /U desinstala (sale con 0 = bien, 1 = el plugin esta abierto, 2 = error).
#include "ventana.h"  // antes que windows.h, que define palabras como "far"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <initguid.h>
#include <knownfolders.h>
#include <shlobj.h>

// La memoria directo de malloc: la version de la biblioteca de C++ arrastra 130 KB que aqui no se usan
void* operator new(size_t n) { if (void* p = malloc(n ? n : 1)) return p; abort(); }
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

#define PLUGIN L"" P_NAME ".vst3"
struct Archivo { int id; const wchar_t* ruta; };
static const Archivo kArchivos[] = {
  {101, L"Contents\\x86_64-win\\" PLUGIN},  // el plugin va primero: si FL lo tiene abierto, no se toca nada
  {102, L"Contents\\Resources\\LEEME.txt"},
  {103, L"Contents\\Resources\\Licencias\\RedHatFont-OFL.txt"},
  {104, L"Contents\\Resources\\Licencias\\VST3-SDK.txt"},
  {105, L"Contents\\Resources\\Licencias\\stb_truetype.txt"},
};
static const wchar_t* const kCarpetas[] = {L"Contents", L"Contents\\x86_64-win", L"Contents\\Resources", L"Contents\\Resources\\Licencias"};
enum { N_ARCH = sizeof kArchivos / sizeof *kArchivos, N_CARP = sizeof kCarpetas / sizeof *kCarpetas };

// ------------------------------------------------------------------ archivos
struct Ruta { wchar_t t[1024]; };
static bool une(Ruta& r, const wchar_t* a, const wchar_t* b, const wchar_t* c = L"") {  // a \ b + c
  const size_t A = wcslen(a), B = wcslen(b), C = wcslen(c); if (A + B + C + 2 > 1024) return false;
  Ruta t; memcpy(t.t, a, A * 2); t.t[A] = L'\\'; memcpy(t.t + A + 1, b, B * 2); memcpy(t.t + A + 1 + B, c, (C + 1) * 2); r = t; return true;
}
static bool carpetaVst3(Ruta& r) {
  PWSTR p = nullptr; const HRESULT h = SHGetKnownFolderPath(FOLDERID_ProgramFilesCommon, 0, nullptr, &p); const bool ok = SUCCEEDED(h) && p && une(r, p, L"VST3"); CoTaskMemFree(p); return ok;
}
static const void* recurso(int id, DWORD& n) {
  HRSRC h = FindResourceW(nullptr, MAKEINTRESOURCEW(id), (LPCWSTR)RT_RCDATA); HGLOBAL g = h ? LoadResource(nullptr, h) : nullptr; n = h ? SizeofResource(nullptr, h) : 0; return g ? LockResource(g) : nullptr;
}
static bool igual(const wchar_t* p, const void* d, DWORD n) {  // el archivo ya tiene exactamente ese contenido
  HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER z; bool ok = GetFileSizeEx(h, &z) && z.QuadPart == n; char b[8192]; DWORD at = 0, k;
  while (ok && at < n) { ok = ReadFile(h, b, sizeof b, &k, nullptr) && k && at + k <= n && !memcmp(b, (const char*)d + at, k); at += k; }
  CloseHandle(h); return ok;
}
static bool existe(const wchar_t* p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static bool enUso(const wchar_t* p) {  // un plugin cargado no se deja abrir para escribir; el antivirus tambien lo retiene un instante al revisarlo
  SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);
  for (int i = 0; i < 8; i++) {
    HANDLE h = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return false; }
    const DWORD e = GetLastError(); if (e != ERROR_SHARING_VIOLATION && e != ERROR_LOCK_VIOLATION && e != ERROR_USER_MAPPED_FILE) return false;
    Sleep(100);
  }
  return true;
}
static DWORD escribe(const wchar_t* p, const void* d, DWORD n) {  // primero completo al lado y luego se cambia de un golpe: nunca queda a medias
  Ruta t; const size_t k = wcslen(p); if (k + 8 > 1024) return ERROR_FILENAME_EXCED_RANGE; memcpy(t.t, p, k * 2); memcpy(t.t + k, L".nuevo", 14);
  HANDLE h = CreateFileW(t.t, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); if (h == INVALID_HANDLE_VALUE) return GetLastError();
  DWORD w = 0, e = 0; if (!WriteFile(h, d, n, &w, nullptr)) e = GetLastError(); else if (w != n) e = ERROR_DISK_FULL; else if (!FlushFileBuffers(h)) e = GetLastError(); CloseHandle(h);
  if (!e) { SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); for (int i = 0; i < 10; i++) { e = MoveFileExW(t.t, p, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : GetLastError(); if (e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED) break; Sleep(100); } }
  if (e) DeleteFileW(t.t); return e;
}

struct Fin { Estado st; DWORD err; };
static Fin instala() {
  Ruta base, raiz, viejo, p; if (!carpetaVst3(base) || !une(raiz, base.t, PLUGIN) || !une(viejo, base.t, PLUGIN, L".anterior")) return {FALLO, ERROR_PATH_NOT_FOUND};
  const void* d[N_ARCH]; DWORD n[N_ARCH]; bool ok[N_ARCH], todo = true; for (int i = 0; i < N_ARCH; i++) { d[i] = recurso(kArchivos[i].id, n[i]); if (!d[i]) return {FALLO, ERROR_RESOURCE_DATA_NOT_FOUND}; une(p, raiz.t, kArchivos[i].ruta); ok[i] = igual(p.t, d[i], n[i]); todo = todo && ok[i]; }
  if (todo) return {IGUAL, 0};
  // ¿habia otro? puede ser la carpeta del plugin o, si alguien copio solo el archivo de adentro, un archivo suelto con el mismo nombre
  const DWORD at = GetFileAttributesW(raiz.t); const bool suelto = at != INVALID_FILE_ATTRIBUTES && !(at & FILE_ATTRIBUTE_DIRECTORY); une(p, raiz.t, kArchivos[0].ruta); const bool habia = suelto || existe(p.t);
  if (suelto ? enUso(raiz.t) : habia && !ok[0] && enUso(p.t)) return {EN_USO, 0};
  if (!CreateDirectoryW(base.t, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {FALLO, GetLastError()};
  if (suelto) { SetFileAttributesW(viejo.t, FILE_ATTRIBUTE_NORMAL); if (!MoveFileExW(raiz.t, viejo.t, MOVEFILE_REPLACE_EXISTING)) return {FALLO, GetLastError()}; }
  DWORD e = 0; if (!CreateDirectoryW(raiz.t, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) e = GetLastError();
  for (int i = 0; i < N_CARP && !e; i++) { une(p, raiz.t, kCarpetas[i]); if (!CreateDirectoryW(p.t, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) e = GetLastError(); }
  for (int i = 0; i < N_ARCH && !e; i++) if (!ok[i]) { une(p, raiz.t, kArchivos[i].ruta); e = escribe(p.t, d[i], n[i]); }
  for (int i = 0; i < N_ARCH && !e; i++) { une(p, raiz.t, kArchivos[i].ruta); if (!igual(p.t, d[i], n[i])) e = ERROR_ACCESS_DENIED; }  // se escribio y ya no esta: casi siempre es un antivirus
  if (suelto) {
    if (!e) DeleteFileW(viejo.t);
    else { for (auto& a : kArchivos) { une(p, raiz.t, a.ruta); DeleteFileW(p.t); } for (int i = N_CARP; i--;) { une(p, raiz.t, kCarpetas[i]); RemoveDirectoryW(p.t); } RemoveDirectoryW(raiz.t); MoveFileExW(viejo.t, raiz.t, 0); }  // si algo fallo, deja lo que habia
  }
  return e ? Fin{FALLO, e} : Fin{ok[0] ? IGUAL : habia ? ACTUALIZADO : INSTALADO, 0};
}
static Fin quita() {  // borra solo lo que puso el instalador; si alguien guardo algo mas en esa carpeta, se queda
  Ruta base, raiz, p; if (!carpetaVst3(base) || !une(raiz, base.t, PLUGIN)) return {FALLO, ERROR_PATH_NOT_FOUND};
  const DWORD at = GetFileAttributesW(raiz.t); if (at == INVALID_FILE_ATTRIBUTES) return {QUITADO, 0};
  if (at & FILE_ATTRIBUTE_DIRECTORY) une(p, raiz.t, kArchivos[0].ruta); else p = raiz;
  if (existe(p.t)) { if (enUso(p.t)) return {EN_USO, 0}; if (!DeleteFileW(p.t)) { const DWORD e = GetLastError(); return {e == ERROR_SHARING_VIOLATION ? EN_USO : FALLO, e}; } }
  if (!(at & FILE_ATTRIBUTE_DIRECTORY)) return {QUITADO, 0};
  for (int i = 1; i < N_ARCH; i++) { une(p, raiz.t, kArchivos[i].ruta); SetFileAttributesW(p.t, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.t); }
  for (int i = N_CARP; i--;) { une(p, raiz.t, kCarpetas[i]); RemoveDirectoryW(p.t); } RemoveDirectoryW(raiz.t);
  return {QUITADO, 0};
}

// ------------------------------------------------------------------ ventana
static const wchar_t* const kClase = L"K7daInstalador." P_WORD;
enum { WM_FIN = WM_APP + 1 };
static Ventana* v; static HWND wnd; static bool listo, anima = true, dentro; static Fin fin; static DWORD t0, t1; static HCURSOR mano, flecha;

static void rotulo() { wchar_t t[200]; MultiByteToWideChar(CP_UTF8, 0, v->titulo(), -1, t, 200); SetWindowTextW(wnd, t); }  // tambien lo leen los lectores de pantalla
static DWORD WINAPI hilo(void* q) { const Fin f = q ? quita() : instala(); PostMessageW(wnd, WM_FIN, f.st, (LPARAM)f.err); return 0; }
static void empieza(bool q) {
  v->quitando = q; v->st = TRABAJA; v->avance = v->trazo = 0; v->hot = v->down = 0; listo = false; t0 = GetTickCount(); rotulo(); SetTimer(wnd, 1, 15, nullptr); InvalidateRect(wnd, nullptr, FALSE);
  if (HANDLE h = CreateThread(nullptr, 0, hilo, (void*)(size_t)q, 0, nullptr)) CloseHandle(h); else hilo((void*)(size_t)q);
}
static void paso() {
  const DWORD t = GetTickCount();
  if (v->st == TRABAJA) {
    const bool mal = listo && (fin.st == EN_USO || fin.st == FALLO); float p = anima ? sat1((t - t0) / 700.f) : 1; p = p * p * (3 - 2 * p); v->avance = listo && !mal ? p : fminf(p, .88f);
    if (listo && (p >= 1 || (mal && p > .45f))) { v->st = fin.st; v->err = fin.err; v->foco = Ventana::B_PRIMERO; t1 = t; rotulo(); }
  } else { v->trazo = anima ? sat1((t - t1) / 280.f) : 1; if (v->trazo >= 1) { KillTimer(wnd, 1); POINT q; GetCursorPos(&q); ScreenToClient(wnd, &q); v->hot = v->hit(q.x / v->s, q.y / v->s); } }
  InvalidateRect(wnd, nullptr, FALSE);
}
static void usa(int b) {
  if (b == Ventana::B_PRIMERO && v->boton()) { if (v->mal()) empieza(v->quitando); else DestroyWindow(wnd); }
  else if (b == Ventana::B_ENLACE && v->enlace()) empieza(v->st != QUITADO);
}
static float escalaDe(UINT dpi, const RECT& libre) { const float a = dpi / 96.f, b = (libre.right - libre.left) * .96f / Ventana::BW, c = ((libre.bottom - libre.top) * .96f - 40) / Ventana::BH; return fmaxf(.6f, fminf(a, fminf(b, c))); }
static void ajusta(UINT dpi, const RECT* donde) {  // tamaño segun la pantalla; donde = nullptr: al centro del monitor donde esta el mouse
  POINT q; GetCursorPos(&q); MONITORINFO m = {}; m.cbSize = sizeof m; GetMonitorInfoW(donde ? MonitorFromRect(donde, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(q, MONITOR_DEFAULTTOPRIMARY), &m); const RECT& L = m.rcWork;
  const float s = escalaDe(dpi, L); const int w = (int)(Ventana::BW * s + .5f), h = (int)(Ventana::BH * s + .5f); if (!v->resize(w, h)) ExitProcess(2);
  RECT a, b; for (int i = 0; i < 2; i++) { GetWindowRect(wnd, &a); GetClientRect(wnd, &b); const int W = a.right - a.left - b.right + w, H = a.bottom - a.top - b.bottom + h; SetWindowPos(wnd, nullptr, donde ? donde->left : L.left + (L.right - L.left - W) / 2, donde ? donde->top : L.top + (L.bottom - L.top - H) / 2, W, H, SWP_NOZORDER | SWP_NOACTIVATE); }
}
static UINT dpiDe(HWND h) { typedef UINT(WINAPI * F)(HWND); const F f = (F)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"); if (f) if (const UINT d = f(h)) return d; HDC dc = GetDC(nullptr); const UINT d = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc); return d ? d : 96; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_FIN: fin = {(Estado)w, (DWORD)l}; listo = true; return 0;
    case WM_TIMER: paso(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
      PAINTSTRUCT p; HDC dc = BeginPaint(h, &p); if (v->fb) { v->dibuja(); BITMAPINFO b = {}; b.bmiHeader.biSize = sizeof b.bmiHeader; b.bmiHeader.biWidth = v->W; b.bmiHeader.biHeight = -v->H; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; SetDIBitsToDevice(dc, 0, 0, v->W, v->H, 0, 0, 0, v->H, v->fb, &b, DIB_RGB_COLORS); } EndPaint(h, &p); return 0;
    }
    case WM_MOUSEMOVE: { if (!dentro) { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0}; dentro = TrackMouseEvent(&t); } const int k = v->hit(GET_X_LPARAM(l) / v->s, GET_Y_LPARAM(l) / v->s); if (k != v->hot) { v->hot = k; InvalidateRect(h, nullptr, FALSE); } return 0; }
    case WM_MOUSELEAVE: dentro = false; if (v->hot) { v->hot = 0; InvalidateRect(h, nullptr, FALSE); } return 0;
    case WM_LBUTTONDOWN: v->down = v->hot = v->hit(GET_X_LPARAM(l) / v->s, GET_Y_LPARAM(l) / v->s); v->teclado = false; if (v->down) SetCapture(h); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: { const int k = v->hit(GET_X_LPARAM(l) / v->s, GET_Y_LPARAM(l) / v->s), d = v->down; v->down = 0; if (GetCapture() == h) ReleaseCapture(); InvalidateRect(h, nullptr, FALSE); if (d && d == k) usa(k); return 0; }
    case WM_CAPTURECHANGED: v->down = 0; return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { POINT q; GetCursorPos(&q); ScreenToClient(h, &q); SetCursor(v->hit(q.x / v->s, q.y / v->s) == Ventana::B_ENLACE ? mano : flecha); return TRUE; } break;
    case WM_KEYDOWN:
      if (w == VK_TAB) { v->teclado = true; v->foco = v->foco == Ventana::B_PRIMERO && v->enlace() ? Ventana::B_ENLACE : Ventana::B_PRIMERO; InvalidateRect(h, nullptr, FALSE); }
      else if ((w == VK_RETURN || w == VK_SPACE) && !(l & 0x40000000)) usa(v->foco);
      else if (w == VK_ESCAPE) PostMessageW(h, WM_CLOSE, 0, 0);
      return 0;
    case WM_DPICHANGED: ajusta(HIWORD(w), (const RECT*)l); InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_CLOSE: if (v->st != TRABAJA) DestroyWindow(h); return 0;  // a media copia no se cierra; dura menos de un segundo
    case WM_DESTROY: PostQuitMessage(v->mal() ? (v->st == EN_USO ? 1 : 2) : 0); return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);  // corre como administrador: nada de cargar DLL de la carpeta de descargas
  const wchar_t* c = GetCommandLineW(); bool comillas = false; while (*c && (comillas || *c != L' ')) { if (*c == L'"') comillas = !comillas; c++; } while (*c == L' ') c++;
  if (c[0] == L'/' && (c[1] | 32) == L's') { const Fin f = instala(); return f.st == EN_USO ? 1 : f.st == FALLO ? 2 : 0; }
  if (c[0] == L'/' && (c[1] | 32) == L'u') { const Fin f = quita(); return f.st == EN_USO ? 1 : f.st == FALLO ? 2 : 0; }
  CreateMutexW(nullptr, FALSE, kClase); if (GetLastError() == ERROR_ALREADY_EXISTS) if (HWND o = FindWindowW(kClase, nullptr)) { SetForegroundWindow(o); return 0; }  // doble clic dos veces: una sola ventana
  BOOL an = TRUE; if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &an, 0)) anima = an;
  flecha = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); mano = LoadCursorW(nullptr, (LPCWSTR)IDC_HAND); v = new Ventana;
  WNDCLASSEXW k = {}; k.cbSize = sizeof k; k.lpfnWndProc = proc; k.hInstance = inst; k.hCursor = flecha; k.lpszClassName = kClase; k.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); k.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); RegisterClassExW(&k);
  wnd = CreateWindowExW(0, kClase, L"" P_NAME, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, Ventana::BW, Ventana::BH, nullptr, nullptr, inst, nullptr); if (!wnd) return 2;
  if (HMODULE d = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) { typedef HRESULT(WINAPI * F)(HWND, DWORD, LPCVOID, DWORD); if (const F f = (F)(void*)GetProcAddress(d, "DwmSetWindowAttribute")) { const BOOL si = TRUE; f(wnd, 20, &si, sizeof si); } }  // barra de titulo oscura
  ajusta(dpiDe(wnd), nullptr); empieza(false); ShowWindow(wnd, SW_SHOW); SetForegroundWindow(wnd); UpdateWindow(wnd);
  MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
  return (int)m.wParam;
}
