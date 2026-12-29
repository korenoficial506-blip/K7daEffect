// Prueba del instalador en Windows (o Wine): lo abre de verdad, le da clic y revisa los archivos.
// Uso: prueba.exe "Instalar X.exe" "X" Palabra "plugin original.vst3" "otra version.vst3"
#define NOMINMAX
#include <windows.h>
#include <stdio.h>
#include <string>
#include <vector>
typedef std::wstring S; typedef std::vector<char> B;
static int fallas = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); if (!ok_) fallas++; printf("%s ", ok_ ? "  ok " : "FALLA"); printf(__VA_ARGS__); puts(""); } while (0)
static S W(const char* s) { wchar_t b[1000]; MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 1000); return b; }
static std::string U(const S& s) { char b[2000]; WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, b, 2000, 0, 0); return b; }
static B lee(const S& p) { B v; FILE* f = _wfopen(p.c_str(), L"rb"); if (!f) return v; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f))) v.insert(v.end(), b, b + n); fclose(f); return v; }
static void pon(const S& p, const B& d) { FILE* f = _wfopen(p.c_str(), L"wb"); if (!f) { printf("no pude escribir %s\n", U(p).c_str()); return; } fwrite(d.data(), 1, d.size(), f); fclose(f); }
static bool hay(const S& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void borra(const S& p) { const DWORD a = GetFileAttributesW(p.c_str()); if (a == INVALID_FILE_ATTRIBUTES) return; SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { DeleteFileW(p.c_str()); return; } WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) borra(p + L"\\" + f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(p.c_str()); }
static void carpetas(const S& p) { for (size_t i = 3; i <= p.size(); i++) if (i == p.size() || p[i] == L'\\') CreateDirectoryW(p.substr(0, i).c_str(), 0); }
static int cuenta(const S& p) { int n = 0; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((p + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return 0; do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) { if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) n += cuenta(p + L"\\" + f.cFileName); else n++; } while (FindNextFileW(h, &f)); FindClose(h); return n; }
static S exe, clase; static PROCESS_INFORMATION pi; static HWND w;
static void lanza(const wchar_t* args = L"") { S c = L"\"" + exe + L"\" " + args; STARTUPINFOW s = {}; s.cb = sizeof s; if (!CreateProcessW(0, &c[0], 0, 0, 0, 0, 0, 0, &s, &pi)) printf("no abre: error %lu\n", GetLastError()); }
static int sale() { DWORD c = 99; if (WaitForSingleObject(pi.hProcess, 15000) != WAIT_OBJECT_0) { TerminateProcess(pi.hProcess, 99); } GetExitCodeProcess(pi.hProcess, &c); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return (int)c; }
static bool espera(const wchar_t* t, int ms = 12000) { for (int i = 0; i < ms / 20; i++) { if (!IsWindow(w)) w = FindWindowW(clase.c_str(), 0); wchar_t b[200] = L""; if (w) GetWindowTextW(w, b, 200); if (wcsstr(b, t)) { Sleep(450); return true; } Sleep(20); } wchar_t b[200] = L""; if (w) GetWindowTextW(w, b, 200); printf("      (titulo: %s)\n", U(b).c_str()); return false; }
static void abre() { w = 0; lanza(); }
static LPARAM en(float x, float y) { RECT r; GetClientRect(w, &r); const float s = r.right / 500.f; return MAKELPARAM((int)(x * s), (int)(y * s)); }
static void clic(float x, float y) { SendMessageW(w, WM_MOUSEMOVE, 0, en(x, y)); SendMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, en(x, y)); SendMessageW(w, WM_LBUTTONUP, 0, en(x, y)); }
static void foto(const char* n) { SendMessageW(w, WM_MOUSELEAVE, 0, 0); SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE); Sleep(200); RECT r; GetWindowRect(w, &r); FILE* x = fopen("Z:\\tmp\\shot.tmp", "w"); if (!x) return; fprintf(x, "%s 0 0 %d %d\n", n, (int)r.right & ~1, (int)r.bottom & ~1); fclose(x); MoveFileA("Z:\\tmp\\shot.tmp", "Z:\\tmp\\shot.req"); for (int i = 0; i < 150; i++) { Sleep(30); if (GetFileAttributesA("Z:\\tmp\\shot.req") == INVALID_FILE_ATTRIBUTES) break; } }
int main(int c, char** a) {
  setvbuf(stdout, 0, _IONBF, 0); if (c < 6) return 1; exe = W(a[1]); const S N = W(a[2]); clase = L"K7daInstalador." + W(a[3]); const B bueno = lee(W(a[4])), otro = lee(W(a[5])); wchar_t cf[300]; GetEnvironmentVariableW(L"CommonProgramFiles", cf, 300);
  const S vst = S(cf) + L"\\VST3", raiz = vst + L"\\" + N + L".vst3", dll = raiz + L"\\Contents\\x86_64-win\\" + N + L".vst3", res = raiz + L"\\Contents\\Resources"; const float BX = 250, BY = 370, LX = 40, LY = 414; CHECK(bueno.size() > 100000 && otro.size() > 100000 && bueno != otro, "archivos de prueba (%d y %d bytes)", (int)bueno.size(), (int)otro.size());
  auto completo = [&] { return lee(dll) == bueno && lee(res + L"\\LEEME.txt").size() > 500 && lee(res + L"\\Licencias\\RedHatFont-OFL.txt").size() > 1000 && lee(res + L"\\Licencias\\VST3-SDK.txt").size() > 500 && lee(res + L"\\Licencias\\stb_truetype.txt").size() > 500 && cuenta(raiz) == 5 && !hay(raiz + L".anterior"); };
  // ---- desde cero, sin la carpeta VST3 siquiera
  borra(raiz); borra(raiz + L".anterior"); RemoveDirectoryW(vst.c_str()); abre(); CHECK(espera(L"quedó instalado"), "doble clic: se instala solo"); CHECK(completo(), "quedaron los 5 archivos exactos en %s", U(raiz).c_str()); foto("i1"); clic(BX, BY); CHECK(sale() == 0, "Cerrar termina el programa");
  { HMODULE m = LoadLibraryW(dll.c_str()); CHECK(m && GetProcAddress(m, "GetPluginFactory"), "el plugin instalado carga"); if (m) FreeLibrary(m); }
  // ---- otra vez, sin cambios
  { WIN32_FILE_ATTRIBUTE_DATA x, y; GetFileAttributesExW(dll.c_str(), GetFileExInfoStandard, &x); Sleep(1100); abre(); CHECK(espera(L"Ya tienes"), "abrirlo de nuevo: dice que ya esta"); GetFileAttributesExW(dll.c_str(), GetFileExInfoStandard, &y); CHECK(!CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) && completo(), "y no toca los archivos"); foto("i2"); SendMessageW(w, WM_KEYDOWN, VK_RETURN, 0); CHECK(sale() == 0, "Enter cierra"); }
  // ---- actualizar una version anterior; de solo lectura, como las que se copian de un USB o CD
  pon(dll, otro); SetFileAttributesW(dll.c_str(), FILE_ATTRIBUTE_READONLY); abre(); CHECK(espera(L"actualizado"), "sobre otra version: actualiza"); CHECK(completo(), "la cambio completa"); foto("i3"); PostMessageW(w, WM_KEYDOWN, VK_ESCAPE, 0); CHECK(sale() == 0, "Esc cierra");
  // ---- alguien instalo antes con el zip (sin LEEME ni licencias)
  borra(res); abre(); CHECK(espera(L"Ya tienes") && completo(), "instalado antes con el zip: agrega lo que faltaba"); clic(BX, BY); sale();
  // ---- FL abierto con una version anterior cargada
  { pon(dll, otro); HMODULE m = LoadLibraryW(dll.c_str()); CHECK(m != 0, "simulo FL con la version anterior cargada"); abre(); CHECK(espera(L"Cierra FL Studio"), "plugin en uso: pide cerrar FL"); CHECK(lee(dll) == otro && cuenta(raiz) == 5, "no toco nada"); foto("i4"); clic(BX, BY); Sleep(300); CHECK(espera(L"Cierra FL Studio"), "Reintentar con FL abierto: sigue pidiendolo"); FreeLibrary(m); clic(BX, BY); CHECK(espera(L"actualizado") && completo(), "cierro FL y Reintentar: actualiza"); 
    // con la misma version ya puesta y FL abierto no hace falta cerrar nada
    clic(BX, BY); sale(); m = LoadLibraryW(dll.c_str()); abre(); CHECK(espera(L"Ya tienes"), "misma version y FL abierto: no molesta"); clic(LX, LY); CHECK(espera(L"Cierra FL Studio") && lee(dll) == bueno, "desinstalar con FL abierto: pide cerrarlo"); FreeLibrary(m); clic(BX, BY); CHECK(espera(L"ya no está"), "cierro FL y Reintentar: lo quita"); CHECK(!hay(raiz) && hay(vst), "no quedo nada del plugin, y la carpeta VST3 sigue"); foto("i5"); }
  // ---- volver a instalar desde la misma ventana, y quitar con el teclado
  clic(LX, LY); CHECK(espera(L"quedó instalado") && completo(), "Volver a instalar"); SendMessageW(w, WM_KEYDOWN, VK_TAB, 0); foto("i6"); SendMessageW(w, WM_KEYDOWN, VK_SPACE, 0); CHECK(espera(L"ya no está") && !hay(raiz), "Tab y Espacio: desinstala"); clic(BX, BY); CHECK(sale() == 0, "cierra");
  // ---- un archivo suelto con el nombre del plugin (copiaron solo lo de adentro)
  pon(raiz, otro); abre(); CHECK(espera(L"actualizado") && completo(), "habia un archivo suelto: lo cambia por la carpeta correcta"); clic(BX, BY); sale(); borra(raiz); pon(raiz, otro); { HMODULE m = LoadLibraryW(raiz.c_str()); abre(); CHECK(espera(L"Cierra FL Studio") && lee(raiz) == otro, "archivo suelto en uso: pide cerrar FL y lo deja igual"); FreeLibrary(m); clic(500, 5); PostMessageW(w, WM_CLOSE, 0, 0); CHECK(sale() == 1, "cerrar con la X"); }
  borra(raiz); pon(raiz, bueno); lanza(L"/U"); CHECK(sale() == 0 && !hay(raiz), "/U quita tambien un archivo suelto");
  // ---- algo impide escribir: aviso claro y nada roto
  carpetas(dll); abre(); CHECK(espera(L"No se pudo instalar"), "si no puede escribir, lo dice"); foto("i7"); borra(dll); clic(BX, BY); CHECK(espera(L"quedó instalado") && completo(), "arreglado el problema, Reintentar instala"); clic(BX, BY); sale(); borra(raiz);
  // ---- lo que el usuario haya guardado en la carpeta no se borra
  lanza(L"/S"); CHECK(sale() == 0 && completo(), "/S instala sin ventana"); pon(res + L"\\mio.txt", otro); lanza(L"/u"); CHECK(sale() == 0 && !hay(dll) && lee(res + L"\\mio.txt") == otro && cuenta(raiz) == 1, "al quitar respeta archivos ajenos"); borra(raiz); { pon(raiz, otro); HMODULE m = LoadLibraryW(raiz.c_str()); lanza(L"/S"); CHECK(sale() == 1, "/S con el plugin en uso sale con 1"); FreeLibrary(m); borra(raiz); } lanza(L"/U"); CHECK(sale() == 0, "/U sin nada instalado no falla");
  // ---- doble clic dos veces: una sola ventana; y clics por todos lados
  abre(); espera(L"quedó instalado"); { const HWND w0 = w; const PROCESS_INFORMATION p0 = pi; lanza(); CHECK(sale() == 0 && IsWindow(w0) && !FindWindowExW(0, w0, clase.c_str(), 0), "abrirlo dos veces deja una sola ventana"); pi = p0; w = w0; unsigned r = 5; int k = 0; for (; k < 400 && IsWindow(w); k++) { r = r * 1664525u + 1013904223u; const float x = (float)((r >> 8) % 500), y = (float)((r >> 17) % 345); clic(x, y); if (k % 7 == 0) SendMessageW(w, WM_CAPTURECHANGED, 0, 0); SendMessageW(w, WM_PAINT, 0, 0); } CHECK(IsWindow(w) && completo(), "400 clics fuera de los botones no hacen nada"); SendMessageW(w, WM_LBUTTONDOWN, 1, en(LX, LY)); SendMessageW(w, WM_LBUTTONUP, 0, en(300, 200)); CHECK(completo(), "apretar Desinstalar y soltar fuera no desinstala"); }
  // cerrar mientras trabaja no lo corta a la mitad
  clic(LX, LY); PostMessageW(w, WM_CLOSE, 0, 0); Sleep(100); CHECK(IsWindow(w), "no se cierra a media operacion"); CHECK(espera(L"ya no está"), "y termina"); clic(BX, BY); sale();
  printf("\n%s: %d fallas\n", fallas ? "REVISAR" : "TODO BIEN", fallas); return fallas;
}
