// Программа-пустышка, которую ставит проверка: открывает окно и ждёт, пока её попросят закрыться.
// С ключом /S изображает прежнюю программу удаления: стирает свои файлы внутри временной папки проверки.
#include <windows.h>
#include <initializer_list>
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DESTROY) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR line, int) {
    if (!wcsncmp(line, L"/S ", 3)) {
        const wchar_t* at = wcsstr(line, L"_?="); if (!at || wcsncmp(at + 3, L"C:\\Temp\\siafu-setup-test-", 25) || !wcsstr(line, L" --updated ") || !wcsstr(line, L" /KEEP_APP_DATA ")) return 3;
        wchar_t self[1000], main[1000] = L"\\"; GetModuleFileNameW(nullptr, self, 1000); if (const wchar_t* own = wcsstr(self, L"\\Uninstall ")) lstrcatW(main, own + 11);  // «Uninstall App.exe» убирает App.exe
        for (const wchar_t* name : {(const wchar_t*)main, L"\\res\\old.dat"}) { wchar_t p[2000]; lstrcpynW(p, at + 3, 900); lstrcatW(p, name); DeleteFileW(p); }
        wchar_t p[1000]; lstrcpynW(p, at + 3, 900); lstrcatW(p, L"\\res"); RemoveDirectoryW(p); return 0;
    }
    WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = inst; c.lpszClassName = L"SiafuSetupTestApp"; RegisterClassW(&c); const HWND h = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"Test", WS_POPUP, -3000, 50, 10, 10, nullptr, nullptr, inst, nullptr);
    ShowWindow(h, SW_SHOWNA); SetTimer(h, 1, 60000, [](HWND w, UINT, UINT_PTR, DWORD) { DestroyWindow(w); }); for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) DispatchMessageW(&m); return 0;
}
