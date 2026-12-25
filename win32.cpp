// Окно Windows: Direct2D рисует, DirectWrite отвечает за текст.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include "ui.h"

static ID2D1Factory* d2d;
static IDWriteFactory* dwrite;
static ID2D1HwndRenderTarget* rt;
static ID2D1SolidColorBrush* brush;
static float dpi = 1;
static Input input = {-100, -100, 0, false, false, false, 0, 0, {}};
HWND window;

static D2D1_COLOR_F color(u32 c) { return {(c >> 24) / 255.f, (c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f}; }
static ID2D1SolidColorBrush* paint(u32 c) { brush->SetColor(color(c)); return brush; }
static D2D1_ROUNDED_RECT rounded(Rect r, float k) { return {{r.x, r.y, r.x + r.w, r.y + r.h}, k, k}; }

static IDWriteTextFormat* format(float size, int weight) {
    static struct { float size; int weight; IDWriteTextFormat* f; } cache[40];
    for (auto& c : cache) {
        if (c.f && c.size == size && c.weight == weight) return c.f;
        if (c.f) continue;
        dwrite->CreateTextFormat(L"Segoe UI", nullptr, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"ru", &c.f);
        c.f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        c.f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        DWRITE_TRIMMING trim = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        IDWriteInlineObject* dots = nullptr;
        dwrite->CreateEllipsisTrimmingSign(c.f, &dots);
        c.f->SetTrimming(&trim, dots);
        c.size = size; c.weight = weight;
        return c.f;
    }
    return cache[0].f;
}

namespace gfx {
void rect(Rect r, float k, u32 c) { if (k > 0) rt->FillRoundedRectangle(rounded(r, k), paint(c)); else rt->FillRectangle({r.x, r.y, r.x + r.w, r.y + r.h}, paint(c)); }
void stroke(Rect r, float k, float w, u32 c) { rt->DrawRoundedRectangle(rounded(r.inset(w / 2), k), paint(c), w); }
void line(float x0, float y0, float x1, float y1, float w, u32 c) { rt->DrawLine({x0, y0}, {x1, y1}, paint(c), w); }
void gradient(Rect r, float k, u32 top, u32 bottom) {
    D2D1_GRADIENT_STOP stops[2] = {{0, color(top)}, {1, color(bottom)}};
    ID2D1GradientStopCollection* list = nullptr; ID2D1LinearGradientBrush* g = nullptr;
    rt->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &list);
    rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, r.y}, {0, r.y + r.h}), list, &g);
    rt->FillRoundedRectangle(rounded(r, k), g);
    g->Release(); list->Release();
}
static int wide(const char* s, wchar_t* out, int cap) { int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap); return n > 0 ? n - 1 : 0; }
void text(const char* s, float x, float y, float size, int weight, u32 c, Align a, float maxWidth) {
    wchar_t w[512]; int n = wide(s, w, 512);
    float box = maxWidth > 0 ? maxWidth : 4000;
    IDWriteTextFormat* f = format(size, weight);
    f->SetTextAlignment(a == LEFT ? DWRITE_TEXT_ALIGNMENT_LEADING : a == CENTER ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
    float left = a == LEFT ? x : a == CENTER ? x - box / 2 : x - box;
    rt->DrawText(w, (UINT32)n, f, {left, y - size, left + box, y + size}, paint(c), D2D1_DRAW_TEXT_OPTIONS_NONE);
}
float width(const char* s, float size, int weight) {
    wchar_t w[512]; int n = wide(s, w, 512);
    IDWriteTextLayout* l = nullptr; DWRITE_TEXT_METRICS m = {};
    dwrite->CreateTextLayout(w, (UINT32)n, format(size, weight), 4000, 100, &l);
    if (l) { l->GetMetrics(&m); l->Release(); }
    return m.widthIncludingTrailingWhitespace;
}
void image(const u32* px, int w, int h, Rect to, bool smooth, u32 version, float alpha) {
    static struct { const u32* px; int w, h; u32 version; ID2D1HwndRenderTarget* rt; ID2D1Bitmap* b; } slots[4];
    static int turn;
    auto* slot = &slots[0]; bool found = false;
    for (auto& c : slots) if (c.b && c.px == px) { slot = &c; found = true; }
    if (!found) slot = &slots[turn++ % 4];
    if (!found || slot->rt != rt || slot->w != w || slot->h != h) {
        if (slot->b) slot->b->Release();
        *slot = {px, w, h, version, rt, nullptr};
        rt->CreateBitmap({(UINT32)w, (UINT32)h}, px, (UINT32)w * 4, D2D1::BitmapProperties({DXGI_FORMAT_R8G8B8A8_UNORM, D2D1_ALPHA_MODE_IGNORE}), &slot->b);
    } else if (!version || slot->version != version) { slot->b->CopyFromMemory(nullptr, px, (UINT32)w * 4); slot->version = version; }
    if (slot->b) rt->DrawBitmap(slot->b, {to.x, to.y, to.x + to.w, to.y + to.h}, alpha, smooth ? D2D1_BITMAP_INTERPOLATION_MODE_LINEAR : D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
}
void clip(Rect r) { rt->PushAxisAlignedClip({r.x, r.y, r.x + r.w, r.y + r.h}, D2D1_ANTIALIAS_MODE_ALIASED); }
void unclip() { rt->PopAxisAlignedClip(); }
float scale() { return dpi; }
void scrolls(bool) {}
}

static bool dirty = true;
static void draw(HWND hwnd) {
    RECT r; GetClientRect(hwnd, &r);
    if (r.right < 8 || r.bottom < 8) return;
    if (!rt) {
        // R8G8B8A8 нужен, чтобы картинки из памяти совпадали с браузером, поэтому рисуем программно или на GPU, что доступно.
        d2d->CreateHwndRenderTarget(D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, {}, 96 * dpi, 96 * dpi),
                                    D2D1::HwndRenderTargetProperties(hwnd, {(UINT32)r.right, (UINT32)r.bottom}), &rt);
        rt->CreateSolidColorBrush({0, 0, 0, 1}, &brush);
    }
    static LARGE_INTEGER last, freq; LARGE_INTEGER now;
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&last); }
    QueryPerformanceCounter(&now);
    input.dt = min(0.05f, (float)(now.QuadPart - last.QuadPart) / (float)freq.QuadPart);
    last = now;
    rt->BeginDraw();
    rt->Clear(color(rgb(0x14171b)));
    dirty = repaint = false;
    app_frame(input, r.right / dpi, r.bottom / dpi);
    input.pressed = input.released = false; input.wheel = 0; input.key = 0; input.typed[0] = 0;
    if (rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) { brush->Release(); rt->Release(); rt = nullptr; }
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) || msg == WM_SIZE || msg == WM_PAINT || msg == WM_KEYDOWN || msg == WM_CHAR || msg == WM_MOUSELEAVE || msg == WM_DPICHANGED || msg == WM_APP) dirty = true;
    switch (msg) {
        case WM_SIZE: if (rt) rt->Resize({LOWORD(lp), HIWORD(lp)}); return 0;
        case WM_PAINT: ValidateRect(hwnd, nullptr); return 0;
        case WM_GETMINMAXINFO: ((MINMAXINFO*)lp)->ptMinTrackSize = {(LONG)(380 * dpi), (LONG)(520 * dpi)}; return 0;
        case WM_DPICHANGED: {
            dpi = LOWORD(wp) / 96.f; if (rt) rt->SetDpi(96 * dpi, 96 * dpi);
            const RECT& to = *(RECT*)lp; SetWindowPos(hwnd, nullptr, to.left, to.top, to.right - to.left, to.bottom - to.top, SWP_NOZORDER | SWP_NOACTIVATE); return 0;
        }
        case WM_MOUSELEAVE: input.x = input.y = -100; return 0;
        case WM_KEYDOWN: input.key = wp == 'F' && GetKeyState(VK_CONTROL) < 0 ? KEY_FIND : (int)wp; return 0;
        case WM_CHAR: {
            static wchar_t high; wchar_t c = (wchar_t)wp;
            if (c < 32 || c == 127) return 0;
            if (c >= 0xd800 && c < 0xdc00) { high = c; return 0; }
            wchar_t pair[2] = {high, c}; const bool low = c >= 0xdc00 && c < 0xe000;
            const int used = lstrlenA(input.typed), n = WideCharToMultiByte(CP_UTF8, 0, low ? pair : &c, low ? 2 : 1, input.typed + used, (int)sizeof input.typed - 1 - used, nullptr, nullptr);
            input.typed[used + max(0, n)] = 0; return 0;
        }
        case WM_MOUSEMOVE: { TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, hwnd, 0}; TrackMouseEvent(&t); } input.x = GET_X_LPARAM(lp) / dpi; input.y = GET_Y_LPARAM(lp) / dpi; return 0;
        case WM_LBUTTONDOWN: SetCapture(hwnd); input.x = GET_X_LPARAM(lp) / dpi; input.y = GET_Y_LPARAM(lp) / dpi; input.down = input.pressed = true; return 0;
        case WM_LBUTTONUP: ReleaseCapture(); input.x = GET_X_LPARAM(lp) / dpi; input.y = GET_Y_LPARAM(lp) / dpi; input.down = false; input.released = true; return 0;
        case WM_MOUSEWHEEL: input.wheel += GET_WHEEL_DELTA_WPARAM(wp) / 120.f; return 0;
        case WM_ERASEBKGND: return 1;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    dpi = GetDpiForSystem() / 96.f;
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&dwrite);

    WNDCLASSEXW wc = {}; wc.cbSize = sizeof wc;
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"SiafuApp";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    wchar_t title[128]; MultiByteToWideChar(CP_UTF8, 0, APP_TITLE, -1, title, 128);
    RECT r = {0, 0, (LONG)(1240 * dpi), (LONG)(760 * dpi)}, area; SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    r.right = min(r.right, area.right - area.left - 40); r.bottom = min(r.bottom, area.bottom - area.top - 60);
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, (UINT)(96 * dpi));
    HWND hwnd = window = CreateWindowExW(0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    BOOL dark = TRUE; DwmSetWindowAttribute(hwnd, 20, &dark, sizeof dark);
    BOOL moves = TRUE; SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0); calm = !moves;
    app_init();
    ShowWindow(hwnd, show);
    for (MSG msg;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        if (IsIconic(hwnd) || (lazy && !dirty && !repaint)) { WaitMessage(); continue; }
        draw(hwnd);
    }
}
