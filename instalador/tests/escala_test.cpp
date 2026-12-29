// Cambia la escala de la pantalla con la ventana abierta (como al pasarla a otro monitor). Se enlaza con los recursos del instalador.
#define WinMain WinMainReal
#include "../src/instalador.cpp"
#undef WinMain
#include <stdio.h>
static int malas = 0;
static DWORD WINAPI prueba(void*) {
  HWND h = nullptr; for (int i = 0; i < 400 && !h; i++) { Sleep(20); h = FindWindowW(kClase, nullptr); } for (int i = 0; i < 400 && (!v || v->st == TRABAJA); i++) Sleep(20); Sleep(400); RECT r; GetClientRect(h, &r); const UINT d0 = dpiDe(h); printf("al abrir: %u dpi, ventana de %ldx%ld\n", d0, r.right, r.bottom); if (abs(r.right - (int)(500 * d0 / 96.f + .5f)) > 1) malas++;
  static const int D[] = {120, 144, 168, 192, 240, 480, 96}; for (int d : D) { static RECT q; GetWindowRect(h, &q); SendMessageW(h, WM_DPICHANGED, MAKEWPARAM(d, d), (LPARAM)&q); UpdateWindow(h); GetClientRect(h, &r); const bool ok = r.bottom <= 1000 && abs(r.bottom - (int)(r.right * 436 / 500.f + .5f)) <= 1 && v->W == r.right && v->H == r.bottom && (d > 192 || abs(r.right - (int)(500 * d / 96.f + .5f)) <= 1 || r.bottom > 880); if (!ok) malas++; printf("%s escala %d%%: %ldx%ld, imagen %dx%d\n", ok ? "  ok " : "FALLA", d * 100 / 96, r.right, r.bottom, v->W, v->H); }
  PostMessageW(h, WM_CLOSE, 0, 0); return 0;
}
int main() { setvbuf(stdout, 0, _IONBF, 0); CreateThread(nullptr, 0, prueba, nullptr, 0, nullptr); const int k = WinMainReal(GetModuleHandleW(nullptr), nullptr, nullptr, 0); printf("salida %d, %d fallas\n", k, malas); return malas; }
