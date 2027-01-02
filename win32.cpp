// Окно Windows: Direct2D рисует, DirectWrite отвечает за текст.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <initializer_list>
#include "ui.h"
#ifdef SETUP  // то же окно у установщика: свой размер, не тянется, без меню Проводника
int app_before(const wchar_t* line);
static const DWORD FRAME = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; static const float WIDE0 = 880, TALL0 = 560; static const wchar_t CLASS[] = L"SiafuSetup";
#else
namespace win { int serve_removal(const wchar_t* line); }
namespace os { bool menu_message(UINT m, WPARAM w, LPARAM l, LRESULT* r); }
static int app_before(const wchar_t* line) { return win::serve_removal(line); }  // помощник с правами: без окна, сделал дело и вышел
static const DWORD FRAME = WS_OVERLAPPEDWINDOW; static const float WIDE0 = 1280, TALL0 = 780; static const wchar_t CLASS[] = L"SiafuSpaceBro";
#endif

static ID2D1Factory* d2d;
static IDWriteFactory* dwrite;
static ID2D1HwndRenderTarget* rt;
static ID2D1SolidColorBrush* brush;
static float dpi = 1;
static Input input = {};
static Cursor wanted, shown;
HWND window;

static D2D1_COLOR_F color(u32 c) { return {(float)(c >> 24) / 255.f, (float)(c >> 16 & 255) / 255.f, (float)(c >> 8 & 255) / 255.f, (float)(c & 255) / 255.f}; }
static ID2D1SolidColorBrush* paint(u32 c) { brush->SetColor(color(c)); return brush; }
static D2D1_ROUNDED_RECT rounded(Rect r, float k) { return {{r.x, r.y, r.x + r.w, r.y + r.h}, k, k}; }

// ---------- Текст ----------
// Разложить строку стоит дорого, а на карте их сотни в каждом кадре. Поэтому ширины и готовые строки помним.
static u64 hash(const char* s, float size, int weight, int box) { u64 h = 14695981039346656037ull; while (*s) h = (h ^ (u8)*s++) * 1099511628211ull; h = (h ^ (u64)(size * 4)) * 1099511628211ull; h = (h ^ (u64)weight) * 1099511628211ull; h = (h ^ (u64)box) * 1099511628211ull; return h ? h : 1; }
static IDWriteTextFormat* format(float size, int weight) {
    static struct { float size; int weight; IDWriteTextFormat* f; } cache[96]; static int turn;
    for (auto& c : cache) if (c.f && c.size == size && c.weight == weight) return c.f;
    auto& c = cache[turn++ % 96]; IDWriteTextFormat* f = nullptr;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"ru", &f))) return nullptr;
    f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    DWRITE_TRIMMING trim = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0}; IDWriteInlineObject* dots = nullptr; dwrite->CreateEllipsisTrimmingSign(f, &dots); f->SetTrimming(&trim, dots); if (dots) dots->Release();
    if (c.f) c.f->Release();
    c.f = f; c.size = size; c.weight = weight; return f;
}
static IDWriteTextLayout* layout(const char* s, float size, int weight, float box) {
    static wchar_t w[8200]; int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 8200); if (n <= 0) { const int whole = lstrlenA(s); n = MultiByteToWideChar(CP_UTF8, 0, s, min(whole, 8000), w, 8199) + 1; }
    IDWriteTextFormat* f = format(size, weight); IDWriteTextLayout* l = nullptr; if (!f || FAILED(dwrite->CreateTextLayout(w, (UINT32)max(0, n - 1), f, box, size * 2, &l))) return nullptr;
    return l;
}
static IDWriteTextLayout* ready(const char* s, float size, int weight, int box) {  // готовая строка из памяти
    static struct { u64 key; IDWriteTextLayout* l; u32 used; } cache[1024][3]; static u32 clock;
    const u64 k = hash(s, size, weight, box); auto* row = cache[k % 1024]; int old = 0; clock++;
    for (int i = 0; i < 3; i++) { if (row[i].key == k && row[i].l) { row[i].used = clock; return row[i].l; } if (row[i].used < row[old].used) old = i; }
    if (row[old].l) row[old].l->Release();
    row[old] = {k, layout(s, size, weight, box ? (float)box : 8000), clock}; return row[old].l;
}

namespace gfx {
void rect(Rect r, float k, u32 c) { if (r.w <= 0 || r.h <= 0 || !(c & 255)) return; if (k > 0) rt->FillRoundedRectangle(rounded(r, min(k, min(r.w, r.h) / 2)), paint(c)); else rt->FillRectangle({r.x, r.y, r.x + r.w, r.y + r.h}, paint(c)); }
void stroke(Rect r, float k, float w, u32 c) { if (r.w > w && r.h > w) rt->DrawRoundedRectangle(rounded(r.inset(w / 2), min(k, min(r.w, r.h) / 2)), paint(c), w); }
void line(float x0, float y0, float x1, float y1, float w, u32 c) { rt->DrawLine({x0, y0}, {x1, y1}, paint(c), w); }
float width(const char* s, float size, int weight) {
    static struct { u64 key; float w; } cache[16384]; if (!*s) return 0;
    const u64 k = hash(s, size, weight, 0); auto& c = cache[k % 16384]; if (c.key == k) return c.w;
    DWRITE_TEXT_METRICS m = {}; if (IDWriteTextLayout* l = layout(s, size, weight, 8000)) { l->GetMetrics(&m); l->Release(); }
    c = {k, m.widthIncludingTrailingWhitespace}; return c.w;
}
void text(const char* s, float x, float y, float size, int weight, u32 c, Align a, float most) {
    if (!*s || !(c & 255)) return;
    const float full = width(s, size, weight); const bool cut = most > 0 && full > most + .5f; const float box = cut ? (float)(int)most : full; if (cut && box < 1) return;
    if (IDWriteTextLayout* l = ready(s, size, weight, cut ? (int)box : 0)) rt->DrawTextLayout({a == LEFT ? x : a == CENTER ? x - box / 2 : x - box, y - size}, l, paint(c), cut ? D2D1_DRAW_TEXT_OPTIONS_CLIP : D2D1_DRAW_TEXT_OPTIONS_NONE);
}
static struct { const u32* px; int w, h; u32 version; ID2D1Bitmap* b; } slots[4];
void image(const u32* px, int w, int h, Rect to, bool smooth, u32 version, float alpha) {
    static int turn; auto* slot = &slots[0]; bool found = false; if (w < 1 || h < 1 || to.w <= 0 || to.h <= 0) return;
    for (auto& c : slots) if (c.b && c.px == px) { slot = &c; found = true; }
    if (!found) slot = &slots[turn++ % 4];
    if (!found || slot->w != w || slot->h != h) {
        if (slot->b) slot->b->Release();
        *slot = {px, w, h, version, nullptr}; D2D1_BITMAP_PROPERTIES p = {{DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_IGNORE}, 96, 96};
        if (FAILED(rt->CreateBitmap({(UINT32)w, (UINT32)h}, px, (UINT32)w * 4, p, &slot->b))) slot->b = nullptr;
    } else if (!version || slot->version != version) { slot->b->CopyFromMemory(nullptr, px, (UINT32)w * 4); slot->version = version; }
    if (slot->b) { const D2D1_RECT_F place_ = {to.x, to.y, to.x + to.w, to.y + to.h}; rt->DrawBitmap(slot->b, &place_, alpha, smooth ? D2D1_BITMAP_INTERPOLATION_MODE_LINEAR : D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr); }
}
static int clips;
void clip(Rect r) { const D2D1_RECT_F c = {r.x, r.y, r.x + max(0.f, r.w), r.y + max(0.f, r.h)}; rt->PushAxisAlignedClip(&c, D2D1_ANTIALIAS_MODE_ALIASED); clips++; }
void unclip() { if (clips > 0) { rt->PopAxisAlignedClip(); clips--; } }
float scale() { return dpi; }
void cursor(Cursor c) { wanted = c; }
}

// ---------- Кадр ----------
static bool dirty = true, sizing; static LARGE_INTEGER begun, last, freq;
static float seconds(LARGE_INTEGER from) { LARGE_INTEGER now; QueryPerformanceCounter(&now); return (float)((double)(now.QuadPart - from.QuadPart) / (double)freq.QuadPart); }
static void lose_target() { for (auto& s : gfx::slots) { if (s.b) s.b->Release(); s = {}; } if (brush) brush->Release(); if (rt) rt->Release(); brush = nullptr; rt = nullptr; }
static bool make_target(HWND hwnd, D2D1_SIZE_U size) {
    for (const D2D1_RENDER_TARGET_TYPE type : {D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1_RENDER_TARGET_TYPE_SOFTWARE}) {  // видеокарта капризничает: рисуем процессором
        const D2D1_RENDER_TARGET_PROPERTIES p = {type, {}, 96 * dpi, 96 * dpi, D2D1_RENDER_TARGET_USAGE_NONE, D2D1_FEATURE_LEVEL_DEFAULT}; const D2D1_HWND_RENDER_TARGET_PROPERTIES q = {hwnd, size, D2D1_PRESENT_OPTIONS_NONE}; const D2D1_COLOR_F black = {0, 0, 0, 1};
        if (SUCCEEDED(d2d->CreateHwndRenderTarget(p, q, &rt)) && SUCCEEDED(rt->CreateSolidColorBrush(&black, nullptr, &brush))) return true;
        lose_target();
    }
    return false;
}
static void show_cursor() { static const LPCWSTR SHAPE[] = {IDC_ARROW, IDC_HAND, IDC_IBEAM}; SetCursor(LoadCursorW(nullptr, SHAPE[shown])); }
static void draw(HWND hwnd) {
    RECT r; GetClientRect(hwnd, &r); dirty = false; if (r.right < 8 || r.bottom < 8) { repaint = false; return; }
    if (!rt && !make_target(hwnd, {(UINT32)r.right, (UINT32)r.bottom})) { static int tries; if (++tries > 30) { MessageBoxW(hwnd, L"Direct2D не запустился. Поможет обновление драйвера видеокарты.", L"Siafu", MB_ICONERROR); ExitProcess(1); } Sleep(100); dirty = true; return; }
    input.dt = min(.05f, seconds(last)); QueryPerformanceCounter(&last); input.now = seconds(begun); input.ctrl = GetKeyState(VK_CONTROL) < 0;
    repaint = false; wanted = ARROW; gfx::clips = 0; rt->BeginDraw(); rt->Clear(color(rgb(0x14171b)));
    app_frame(input, (float)r.right / dpi, (float)r.bottom / dpi); while (gfx::clips) gfx::unclip();
    input.pressed = input.released = input.menu = false; input.wheel = 0; input.key = 0; input.typed[0] = 0;
    const HRESULT end = rt->EndDraw(); if (FAILED(end)) { lose_target(); dirty = true; }  // видеокарту переключили или перезапустили
    if (wanted != shown) { shown = wanted; POINT p; GetCursorPos(&p); if (WindowFromPoint(p) == hwnd && input.x >= 0) show_cursor(); }
}

// ---------- Мышь и клавиши ----------
static void type(const wchar_t* w, int n) {
    const int used = lstrlenA(input.typed), room = (int)sizeof input.typed - 1 - used; int k = 0; while (n > 0 && !(k = WideCharToMultiByte(CP_UTF8, 0, w, n, input.typed + used, room, nullptr, nullptr))) n--;  // длинное вставляем сколько влезет
    input.typed[used + max(0, k)] = 0;
}
static void paste(HWND hwnd) {
    if (!OpenClipboard(hwnd)) return;
    if (const HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* w = (const wchar_t*)GlobalLock(h)) { const int most = (int)min((SIZE_T)150, GlobalSize(h) / 2); int n = 0; while (n < most && w[n] >= 32) n++; if (n) type(w, n); GlobalUnlock(h); }
    CloseClipboard();
}
static int key_of(WPARAM k) {
    const bool ctrl = GetKeyState(VK_CONTROL) < 0, alt = GetKeyState(VK_MENU) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (alt) return k == VK_LEFT ? KEY_PAST : k == VK_RIGHT ? KEY_NEXT : 0;
    if (ctrl) return k == 'F' ? KEY_FIND : k == 'C' ? KEY_COPY : k == 'S' ? KEY_SAVE : k == VK_OEM_PLUS || k == VK_ADD ? KEY_MORE : k == VK_OEM_MINUS || k == VK_SUBTRACT ? KEY_LESS : 0;
    return k == VK_APPS || (k == VK_F10 && shift) ? KEY_MENU : k == VK_BROWSER_BACK ? KEY_PAST : k == VK_BROWSER_FORWARD ? KEY_NEXT : k < 256 && (k < '0' || k == VK_F5) ? (int)k : 0;  // буквы приходят отдельно, в WM_CHAR
}
static void mouse(LPARAM lp) { input.x = (float)GET_X_LPARAM(lp) / dpi; input.y = (float)GET_Y_LPARAM(lp) / dpi; }
static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || msg == WM_SIZE || msg == WM_PAINT || msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_CHAR || msg == WM_MOUSELEAVE || msg == WM_DPICHANGED || msg == WM_APP || msg == WM_DISPLAYCHANGE) dirty = true;
    switch (msg) {
        case WM_SIZE: if (rt && LOWORD(lp) && HIWORD(lp)) { const D2D1_SIZE_U size = {LOWORD(lp), HIWORD(lp)}; if (FAILED(rt->Resize(&size))) lose_target(); } if (sizing) draw(hwnd); return 0;
        case WM_ENTERSIZEMOVE: sizing = true; SetTimer(hwnd, 1, 16, nullptr); return 0;
        case WM_EXITSIZEMOVE: sizing = false; KillTimer(hwnd, 1); dirty = true; return 0;
        case WM_TIMER: if (sizing && (dirty || repaint)) draw(hwnd); return 0;  // пока окно тащат, главный цикл стоит
        case WM_PAINT: ValidateRect(hwnd, nullptr); return 0;
        case WM_ERASEBKGND: return 1;
#ifndef SETUP
        case WM_GETMINMAXINFO: { RECT r = {0, 0, (LONG)(760 * dpi), (LONG)(500 * dpi)}; AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, (UINT)(96 * dpi)); ((MINMAXINFO*)lp)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top}; return 0; }
#endif
        case WM_DPICHANGED: { dpi = (float)LOWORD(wp) / 96.f; if (rt) rt->SetDpi(96 * dpi, 96 * dpi); const RECT& to = *(RECT*)lp; SetWindowPos(hwnd, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
        case WM_SETTINGCHANGE: { BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); calm = !moves; break; }
        case WM_DEVICECHANGE: disksMoved = dirty = true; break;
        case WM_SETCURSOR: if (LOWORD(lp) != HTCLIENT) break; show_cursor(); return TRUE;
        case WM_MOUSELEAVE: if (!input.down) input.x = input.y = -1000; return 0;
        case WM_MOUSEMOVE: { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hwnd, 0}; TrackMouseEvent(&t); mouse(lp); return 0; }
        case WM_LBUTTONDOWN: {
            static DWORD when; static float x, y; SetCapture(hwnd); mouse(lp); const DWORD now = (DWORD)GetMessageTime(); const float dx = input.x - x, dy = input.y - y;
            input.twice = !input.twice && when && now - when <= GetDoubleClickTime() && dx * dx + dy * dy < 36; when = now; x = input.x; y = input.y; input.down = input.pressed = true; return 0;
        }
        case WM_LBUTTONUP: if (!input.down) return 0; mouse(lp); input.down = false; input.released = true; ReleaseCapture(); return 0;
        case WM_CAPTURECHANGED: input.down = false; return 0;
        case WM_RBUTTONUP: mouse(lp); input.menu = true; return 0;
        case WM_XBUTTONUP: mouse(lp); input.key = GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? KEY_PAST : KEY_NEXT; return TRUE;
        case WM_MOUSEWHEEL: input.wheel += (float)GET_WHEEL_DELTA_WPARAM(wp) / 120.f; return 0;
        case WM_SYSKEYDOWN: if (const int k = key_of(wp)) { input.key = k; return 0; } break;
        case WM_KEYDOWN: if (wp == 'V' && GetKeyState(VK_CONTROL) < 0) paste(hwnd); else input.key = key_of(wp); return 0;
        case WM_CHAR: {
            static wchar_t high; const wchar_t c = (wchar_t)wp; if (c < 32 || c == 127) return 0;
            if (c >= 0xd800 && c < 0xdc00) { high = c; return 0; }
            const wchar_t pair[2] = {high, c}; if (c >= 0xdc00 && c < 0xe000) type(pair, 2); else type(&c, 1);
            return 0;
        }
        case WM_DROPFILES: {
            static wchar_t w[4000]; char path[790]; const HDROP drop = (HDROP)wp; const UINT n = DragQueryFileW(drop, 0, w, 4000); DragFinish(drop); if (!n || n >= 4000) return 0;
            const DWORD attr = GetFileAttributesW(w); if (attr == INVALID_FILE_ATTRIBUTES) return 0;
            if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) { int k = (int)n; while (k > 3 && w[k - 1] != L'\\') k--; w[k > 3 ? k - 1 : 3] = 0; }  // бросили файл: открываем папку, где он лежит
            if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, path, sizeof path, nullptr, nullptr) > 0) app_drop(path);
            SetForegroundWindow(hwnd); dirty = true; return 0;
        }
#ifndef SETUP
        case WM_INITMENUPOPUP: case WM_DRAWITEM: case WM_MEASUREITEM: case WM_MENUCHAR: { LRESULT r = 0; if (os::menu_message(msg, wp, lp, &r)) return msg == WM_MENUCHAR ? r : msg == WM_INITMENUPOPUP ? 0 : TRUE; break; }
#endif
        case WM_CLOSE: {
            WINDOWPLACEMENT p = {}; p.length = sizeof p; if (GetWindowPlacement(hwnd, &p)) { const RECT& r = p.rcNormalPosition; place[0] = r.left; place[1] = r.top; place[2] = r.right - r.left; place[3] = r.bottom - r.top; place[4] = p.showCmd == SW_SHOWMAXIMIZED || (p.showCmd == SW_SHOWMINIMIZED && p.flags & WPF_RESTORETOMAXIMIZED); }
            dirty = true; if (app_close()) DestroyWindow(hwnd); return 0;
        }
        case WM_ENDSESSION: if (wp) app_close(); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------- Запуск ----------
// Библиотеки берём только из System32: рядом со скачанной программой может лежать чужой d2d1.dll.
// Самое первое, что делает программа: библиотеки только из папки Windows, иначе сработала бы чужая, подложенная рядом в «Загрузках».
// Метка защиты стека тоже своя. Готовая из libssp просит случайные числа у CRYPTSP.dll ещё до этого запрета.
extern "C" { void* __stack_chk_guard; [[noreturn]] void __stack_chk_fail() { TerminateProcess(GetCurrentProcess(), 0xC0000409); __builtin_unreachable(); } }
__attribute__((constructor(101), no_stack_protector)) static void first_of_all() {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32); LARGE_INTEGER tick; QueryPerformanceCounter(&tick); FILETIME t; GetSystemTimePreciseAsFileTime(&t); u64 mark = 0x9e3779b97f4a7c15;
    for (const u64 v : {(u64)tick.QuadPart, (u64)t.dwHighDateTime << 32 | t.dwLowDateTime, (u64)__builtin_ia32_rdtsc(), (u64)GetCurrentProcessId() << 32 | GetCurrentThreadId(), GetTickCount64(), (u64)&tick, (u64)GetProcessHeap(), (u64)&first_of_all}) { mark = (mark ^ v) * 0xbf58476d1ce4e5b9; mark ^= mark >> 29; }
    __stack_chk_guard = (void*)(mark & ~255ull);  // нулевой младший байт останавливает переполнение строкой
}
template <class F> static F load(const wchar_t* lib, const char* name) { const HMODULE m = LoadLibraryExW(lib, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); return m ? (F)(void*)GetProcAddress(m, name) : nullptr; }
static bool start_drawing() {
    typedef HRESULT(WINAPI * MakeD2D)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**); typedef HRESULT(WINAPI * MakeWrite)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
    const auto d = load<MakeD2D>(L"d2d1.dll", "D2D1CreateFactory"); const auto w = load<MakeWrite>(L"dwrite.dll", "DWriteCreateFactory");
    return d && w && SUCCEEDED(d(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), nullptr, (void**)&d2d)) && SUCCEEDED(w(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&dwrite));
}
static void dark_title(HWND hwnd) {
    typedef HRESULT(WINAPI * Set)(HWND, DWORD, LPCVOID, DWORD); const auto set = load<Set>(L"dwmapi.dll", "DwmSetWindowAttribute"); if (!set) return;
    const BOOL on = TRUE; if (FAILED(set(hwnd, 20, &on, sizeof on))) set(hwnd, 19, &on, sizeof on);  // 19 у первых сборок Windows 10
    const COLORREF caption = RGB(0x1a, 0x1d, 0x22); set(hwnd, 35, &caption, sizeof caption);  // в Windows 11 полоса сливается с панелью
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX); if (const int code = app_before(GetCommandLineW()); code >= 0) return code;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    dpi = (float)GetDpiForSystem() / 96.f; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&begun); last = begun; input.x = input.y = -1000;
    if (!start_drawing()) { MessageBoxW(nullptr, L"Нужна Windows 10 или 11. Windows 10 or 11 is needed.", L"Siafu", MB_ICONERROR); return 1; }
    app_load();

    WNDCLASSEXW wc = {}; wc.cbSize = sizeof wc; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = CLASS; wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassExW(&wc);
    wchar_t title[128]; MultiByteToWideChar(CP_UTF8, 0, APP_TITLE, -1, title, 128);
    RECT r = {0, 0, (LONG)(WIDE0 * dpi), (LONG)(TALL0 * dpi)}, area; SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    AdjustWindowRectExForDpi(&r, FRAME, FALSE, 0, (UINT)(96 * dpi)); const int tw = (int)min(r.right - r.left, area.right - area.left), th = (int)min(r.bottom - r.top, area.bottom - area.top);
    const HWND hwnd = window = CreateWindowExW(WS_EX_ACCEPTFILES, wc.lpszClassName, title, FRAME, area.left + ((area.right - area.left) - tw) / 2, area.top + ((area.bottom - area.top) - th) / 2, tw, th, nullptr, nullptr, inst, nullptr); if (!hwnd) return 1;
    const UINT real = GetDpiForWindow(hwnd); if (real) dpi = (float)real / 96.f;
    bool big = false; if (place[2] > 200 && place[3] > 200) {  // там же, где закрыли, если этот экран ещё на месте
        WINDOWPLACEMENT p = {}; p.length = sizeof p; p.showCmd = SW_HIDE; p.rcNormalPosition = {place[0], place[1], place[0] + place[2], place[1] + place[3]}; RECT grip = {place[0] + 60, place[1], place[0] + place[2] - 60, place[1] + 40};
        if (MonitorFromRect(&grip, MONITOR_DEFAULTTONULL)) { SetWindowPlacement(hwnd, &p); big = place[4] == 1; }
    }
    dark_title(hwnd); BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); calm = !moves;
    app_init(); ShowWindow(hwnd, big && (show == SW_SHOWNORMAL || show == SW_SHOWDEFAULT || show == SW_SHOW) ? SW_SHOWMAXIMIZED : show);
    for (MSG msg;;) {
        for (bool acted = false; !acted && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE);) {  // каждому щелчку и клавише свой кадр, иначе быстрые потеряются
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg); DispatchMessageW(&msg); acted = input.pressed || input.released || input.menu || input.key;
        }
        if (IsIconic(hwnd)) { WaitMessage(); continue; }
        if (!dirty && !repaint) { if (nap <= 0) { WaitMessage(); continue; } const float left = nap - seconds(last); if (left > 0 && MsgWaitForMultipleObjectsEx(0, nullptr, (DWORD)(left * 1000) + 1, QS_ALLINPUT, MWMO_INPUTAVAILABLE) != WAIT_TIMEOUT) continue; }
        draw(hwnd); if (later) { const auto run = later; later = nullptr; run(); dirty = true; }
    }
}
