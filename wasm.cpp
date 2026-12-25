// Браузер: те же команды рисования уходят в canvas.
#include "ui.h"
#define IMPORT(name) extern "C" __attribute__((import_module("gfx"), import_name(name)))
#define EXPORT(name) extern "C" __attribute__((export_name(name)))

IMPORT("rect") void js_rect(float x, float y, float w, float h, float k, u32 c);
IMPORT("gradient") void js_gradient(float x, float y, float w, float h, float k, u32 a, u32 b);
IMPORT("stroke") void js_stroke(float x, float y, float w, float h, float k, float t, u32 c);
IMPORT("line") void js_line(float x0, float y0, float x1, float y1, float t, u32 c);
IMPORT("text") void js_text(const char* s, int n, float x, float y, float size, int weight, u32 c, int align, float box);
IMPORT("width") float js_width(const char* s, int n, float size, int weight);
IMPORT("image") void js_image(const u32* px, int w, int h, float x, float y, float tw, float th, int smooth, u32 version, float alpha);
IMPORT("clip") void js_clip(float x, float y, float w, float h);
IMPORT("unclip") void js_unclip();
IMPORT("scale") float js_scale();
IMPORT("scrolls") void js_scrolls(int on);
IMPORT("calm") int js_calm();

namespace gfx {
void rect(Rect r, float k, u32 c) { js_rect(r.x, r.y, r.w, r.h, k, c); }
void gradient(Rect r, float k, u32 a, u32 b) { js_gradient(r.x, r.y, r.w, r.h, k, a, b); }
void stroke(Rect r, float k, float w, u32 c) { js_stroke(r.x, r.y, r.w, r.h, k, w, c); }
void line(float x0, float y0, float x1, float y1, float w, u32 c) { js_line(x0, y0, x1, y1, w, c); }
void text(const char* s, float x, float y, float size, int weight, u32 c, Align a, float box) { js_text(s, len(s), x, y, size, weight, c, a, box); }
float width(const char* s, float size, int weight) { return js_width(s, len(s), size, weight); }
void image(const u32* p, int w, int h, Rect to, bool smooth, u32 version, float alpha) { js_image(p, w, h, to.x, to.y, to.w, to.h, smooth, version, alpha); }
void clip(Rect r) { js_clip(r.x, r.y, r.w, r.h); }
void unclip() { js_unclip(); }
float scale() { return js_scale(); }
void scrolls(bool on) { js_scrolls(on); }
}

// Компилятор сам вставляет вызовы этих двух функций.
extern "C" void* memset(void* d, int v, unsigned long n) { u8* p = (u8*)d; while (n--) *p++ = (u8)v; return d; }
extern "C" void* memcpy(void* d, const void* s, unsigned long n) { u8* p = (u8*)d; const u8* q = (const u8*)s; while (n--) *p++ = *q++; return d; }

extern "C" void __wasm_call_ctors();  // создаёт глобальные объекты, иначе строки пустые
EXPORT("init") void init() { __wasm_call_ctors(); calm = js_calm() != 0; app_init(); }
static char typed[32];
EXPORT("typed") char* typed_buffer() { return typed; }
EXPORT("frame") int frame(float x, float y, float wheel, int buttons, float dt, float w, float h, int key) {
    Input in = {x, y, wheel, (buttons & 1) != 0, (buttons & 2) != 0, (buttons & 4) != 0, dt, key, {}};
    for (int i = 0; i < 31 && typed[i]; i++) in.typed[i] = typed[i];
    typed[0] = 0; repaint = false;
    app_frame(in, w, h);
    return repaint || !lazy;
}
