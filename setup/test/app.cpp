// Программа-пустышка, которую ставит проверка: открывает окно и ждёт, пока её попросят закрыться.
#include <windows.h>
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DESTROY) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = inst; c.lpszClassName = L"SiafuSetupTestApp"; RegisterClassW(&c); const HWND h = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"Test", WS_POPUP, -3000, 50, 10, 10, nullptr, nullptr, inst, nullptr);
    ShowWindow(h, SW_SHOWNA); SetTimer(h, 1, 60000, [](HWND w, UINT, UINT_PTR, DWORD) { DestroyWindow(w); }); for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) DispatchMessageW(&m); return 0;
}
