// Программа-пустышка, которую ставит проверка: открывает окно и ждёт, пока её попросят закрыться.
// С ключом /S изображает прежнюю программу удаления и работает только внутри временной папки проверки.
#include <windows.h>
#include <initializer_list>
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DESTROY) { PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l); }
static bool dots(const wchar_t* n) { return !lstrcmpW(n, L".") || !lstrcmpW(n, L".."); }
static void gather(const wchar_t* dir, wchar_t (*out)[1000], int& n) {  // все файлы внутри папки
    wchar_t q[1000]; wsprintfW(q, L"%s\\*", dir); WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(q, &f); if (h == INVALID_HANDLE_VALUE) return;
    do { if (dots(f.cFileName)) continue; wchar_t p[1000]; wsprintfW(p, L"%s\\%s", dir, f.cFileName); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) gather(p, out, n); else if (n < 64) lstrcpyW(out[n++], p); } while (FindNextFileW(h, &f)); FindClose(h);
}
static void empty(const wchar_t* dir) {  // пустые папки снизу вверх
    wchar_t q[1000]; wsprintfW(q, L"%s\\*", dir); WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(q, &f); if (h != INVALID_HANDLE_VALUE) { do if (!dots(f.cFileName) && f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { wchar_t p[1000]; wsprintfW(p, L"%s\\%s", dir, f.cFileName); empty(p); } while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(dir);
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR line, int) {
    if (!wcsncmp(line, L"/S ", 3)) {
        const wchar_t* at = wcsstr(line, L"_?="); if (!at || wcsncmp(at + 3, L"C:\\Temp\\siafu-setup-test-", 25) || !wcsstr(line, L" --updated ") || !wcsstr(line, L" /KEEP_APP_DATA ")) return 3;
        // Как настоящая программа удаления NSIS: свой файл держит открытым, сначала переносит всё в сторону, а если хоть один файл занят, возвращает на место и уходит с кодом 2.
        wchar_t self[1000], aside[1000]; GetModuleFileNameW(nullptr, self, 1000); const HANDLE me = CreateFileW(self, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); lstrcpynW(aside, at + 3, 900); lstrcatW(aside, L"-old-install"); CreateDirectoryW(aside, nullptr);
        static wchar_t from[64][1000], to[64][1000]; int n = 0; gather(at + 3, from, n); int moved = 0; for (; moved < n; moved++) { wsprintfW(to[moved], L"%s\\%d", aside, moved); if (!MoveFileExW(from[moved], to[moved], 0)) break; }
        const bool good = me != INVALID_HANDLE_VALUE && moved == n; if (!good) { while (moved-- > 0) MoveFileExW(to[moved], from[moved], 0); RemoveDirectoryW(aside); return 2; }
        for (int i = 0; i < n; i++) DeleteFileW(to[i]); RemoveDirectoryW(aside); empty(at + 3); wchar_t key[1000]; if (GetEnvironmentVariableW(L"SIAFU_OLD_KEY", key, 1000) && !wcsncmp(key, L"Software\\SiafuSetupProbe\\", 25)) RegDeleteTreeW(HKEY_CURRENT_USER, key); return 0;  // и запись о себе в списке программ
    }
    WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = inst; c.lpszClassName = L"SiafuSetupTestApp"; RegisterClassW(&c); const HWND h = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"Test", WS_POPUP, -3000, 50, 10, 10, nullptr, nullptr, inst, nullptr);
    ShowWindow(h, SW_SHOWNA); SetTimer(h, 1, 60000, [](HWND w, UINT, UINT_PTR, DWORD) { DestroyWindow(w); }); for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) DispatchMessageW(&m); return 0;
}
