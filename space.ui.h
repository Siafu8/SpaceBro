// Кнопки, переключатели, списки и движение. Подключает только space.cpp.
#pragma once
#include "space.h"

static const u32 BACK = rgb(0x14171b), PANEL = rgb(0x1a1d22), CARD = rgb(0x20242a), CARD2 = rgb(0x2a2f37), DARK = rgb(0x101317), WHITE = rgb(0xffffff), TEXT = rgb(0xdfe3e9), MUTED = rgb(0x98a1ae), QUIET = rgb(0x6b7480), SUN = rgb(0xf6c445), GOOD = rgb(0x5fd39a), WARN = rgb(0xf0a35a), BAD = rgb(0xe5584f);

static Input in; static bool click, dragging, phone; static float pressX, pressY, lastY, w, h;
static bool over(Rect r) { return r.has(in.x, in.y); }
static bool hit(Rect r) { return click && over(r); }
static float size_of(float v) { return v < 0 ? -v : v; }
static u32 faint(u32 c, float a) { return (c & ~255u) | (u32)((float)(c & 255) * clamp(a, 0.f, 1.f)); }

// ---------- Движение ----------
// Каждая плавная величина живёт под своим ключом и идёт к цели. Остановилась, значит кадры больше не нужны.
static u32 key(const char* s, int n = 0) { u32 k = 2166136261u; while (*s) k = (k ^ (u8)*s++) * 16777619u; return ((k ^ (u32)n) * 16777619u) | 1; }
static float glide(u32 id, float to, float speed = 15) {
    static struct { u32 id; float v; } slots[1024];
    auto* s = &slots[id % 1021]; if (s->id && s->id != id) s = &slots[(id / 1021) % 1021];
    if (s->id != id) { s->id = id; s->v = to; }
    const float d = to - s->v;
    if (calm || size_of(d) < (size_of(to) > 2 || size_of(s->v) > 2 ? .4f : .006f)) s->v = to; else { s->v += d * min(1.f, in.dt * speed); repaint = true; }
    return s->v;
}
static float opened;  // секунд с открытия страницы
static float arrive(int i = 0, float step = .035f, float length = .32f) {  // 0..1 для i-го предмета, появляются по очереди
    if (calm) return 1;
    const float t = (opened - (float)i * step) / length; if (t < 1) repaint = true;
    const float k = 1 - clamp(t, 0.f, 1.f); return 1 - k * k * k;
}

// ---------- Мелочи ----------
static void put(const char* s, float x, float y, float size, int weight, u32 color, Align a = LEFT, float box = 0) { gfx::text(s, x, y, size, weight, color, a, box); }
static bool button(Rect r, const char* label, int kind = 0, bool on = true) {  // 0 обычная, 1 главная
    const bool lit = on && over(r); const float t = glide(key(label, (int)r.x * 977 + (int)r.y), lit ? 1.f : 0, 18);
    const u32 base = on ? blend(kind ? SUN : CARD2, kind ? rgb(0xffd970) : rgb(0x3b424d), t) : rgb(0x262b32);
    const Rect d = lit && in.down ? r.inset(1) : r;
    gfx::rect(d, 9, base); put(label, d.x + d.w / 2, d.y + d.h / 2 - .5f, 13.5f, 600, on ? (kind ? rgb(0x191304) : WHITE) : QUIET, CENTER, r.w - 10);
    return on && hit(r);
}
static float segments_width(const char* const* names, int n) { float all = 6; for (int i = 0; i < n; i++) all += gfx::width(names[i], 12.5f, 600) + 22; return all; }
static int segments(float x, float y, const char* const* names, int n, int chosen, bool right) {  // ряд переключателей, возвращает новый выбор
    const float all = segments_width(names, n); if (right) x -= all;
    gfx::rect({x, y, all, 32}, 9, DARK); float at = 3, from = 0, tall = 0; Rect cells[4];
    for (int i = 0; i < n; i++) { const float cw = gfx::width(names[i], 12.5f, 600) + 22; cells[i] = {x + at, y + 3, cw, 26}; if (i == chosen) { from = at; tall = cw; } at += cw; }
    gfx::rect({x + glide(key(names[0], 1), from, 20), y + 3, glide(key(names[0], 2), tall, 20), 26}, 7, CARD2);
    for (int i = 0; i < n; i++) { put(names[i], cells[i].x + cells[i].w / 2, y + 15.5f, 12.5f, 600, i == chosen ? WHITE : over(cells[i]) ? TEXT : MUTED, CENTER); if (hit(cells[i])) chosen = i; }
    return chosen;
}
static void meter(Rect r, float part, u32 color) { gfx::rect(r, r.h / 2, rgb(0x2b3038)); part *= arrive(1, .05f, .55f); if (part > 0) gfx::rect({r.x, r.y, max(r.h, r.w * min(1.f, part)), r.h}, r.h / 2, color); }
static float share(u64 a, u64 b) { return b ? (float)((double)a / (double)b) : 0; }
static void cross(float x, float y, float s, u32 c) { gfx::line(x - s, y - s, x + s, y + s, 1.8f, c); gfx::line(x + s, y - s, x - s, y + s, 1.8f, c); }
static void chevron(float x, float y, float turn, u32 c) {  // 0 смотрит вправо, 1 вниз
    const float a = turn * PI / 2, s = sine(a), k = cosine(a); const auto px = [&](float u, float v) { return x + u * k - v * s; }; const auto py = [&](float u, float v) { return y + u * s + v * k; };
    gfx::line(px(-2, -4), py(-2, -4), px(2, 0), py(2, 0), 1.8f, c); gfx::line(px(2, 0), py(2, 0), px(-2, 4), py(-2, 4), 1.8f, c);
}
static bool check(Rect r, bool on) {  // квадратик «в стопку»
    const bool lit = over(r.inset(-6)); const float t = glide(key("check", (int)r.x * 977 + (int)r.y), on ? 2.f : lit ? 1.f : 0, 22);
    gfx::rect(r, 6, t > 1 ? blend(rgb(0x3b424d), SUN, t - 1) : blend(CARD2, rgb(0x3b424d), t));
    const float x = r.x + r.w / 2, y = r.y + r.h / 2; const u32 c = on ? rgb(0x191304) : lit ? WHITE : MUTED;
    if (on) { gfx::line(x - 5, y, x - 1.5f, y + 4, 2, c); gfx::line(x - 1.5f, y + 4, x + 5, y - 4, 2, c); } else { gfx::line(x - 4.5f, y, x + 4.5f, y, 1.8f, c); gfx::line(x, y - 4.5f, x, y + 4.5f, 1.8f, c); }
    return hit(r.inset(-6));
}
static void drive_icon(float x, float y, bool usb, u32 c) {
    if (usb) { gfx::stroke({x - 5, y - 4, 10, 13}, 2.5f, 1.8f, c); gfx::stroke({x - 3, y - 9, 6, 6}, 1, 1.8f, c); return; }
    gfx::stroke({x - 9, y - 7, 18, 14}, 3.5f, 1.8f, c); gfx::line(x - 8, y + 2, x + 8, y + 2, 1.6f, c); gfx::rect({x + 3, y + 3.5f, 2.6f, 2.6f}, 1.3f, c);
}
static void folder_icon(float x, float y, float a) { gfx::rect({x - 8, y - 6.5f, 7.5f, 5}, 1.8f, faint(rgb(0xd9a92f), a)); gfx::rect({x - 8, y - 4.5f, 16, 11}, 2.4f, faint(SUN, a)); }
static void file_icon(Type t, u32 c, float x, float y, bool back = true) {  // значок 20×20 с центром в x, y
    if (t == DIR) { folder_icon(x, y, (float)(c & 255) / 255); return; }
    if (back) gfx::rect({x - 9, y - 9, 18, 18}, 5, faint(c, .2f * (float)(c & 255) / 255));
    const auto l = [&](float a, float b, float d, float e, float t = 1.6f) { gfx::line(x + a, y + b, x + d, y + e, t, c); };
    if (t == VIDEO) for (int i = 0; i < 5; i++) l(-2.6f + (float)i * 1.4f, -4.6f + (float)i * .98f, -2.6f + (float)i * 1.4f, 4.6f - (float)i * .98f, 1.7f);
    if (t == AUDIO) { l(-1.6f, 3, -1.6f, -4); l(3.6f, 2, 3.6f, -5); l(-1.6f, -4, 3.6f, -5, 2.2f); gfx::rect({x - 5, y + 1.6f, 4.2f, 3.6f}, 1.8f, c); gfx::rect({x + .2f, y + .6f, 4.2f, 3.6f}, 1.8f, c); }
    if (t == IMAGE) { gfx::rect({x + 1.6f, y - 4.8f, 3.2f, 3.2f}, 1.6f, c); l(-5.4f, 4.4f, -1.6f, -.8f); l(-1.6f, -.8f, 1.4f, 2.8f); l(1.4f, 2.8f, 3, 1.2f); l(3, 1.2f, 5.4f, 4.4f); l(-5.4f, 4.4f, 5.4f, 4.4f); }
    if (t == DOC) { l(-4, -3.6f, 4, -3.6f); l(-4, 0, 4, 0); l(-4, 3.6f, 1, 3.6f); }
    if (t == CODE) { l(-2, -3.8f, -5.2f, 0); l(-5.2f, 0, -2, 3.8f); l(2, -3.8f, 5.2f, 0); l(5.2f, 0, 2, 3.8f); }
    if (t == ARCHIVE) { for (int i = 0; i < 4; i++) l(i & 1 ? 0 : -2.4f, -4.6f + (float)i * 2.4f, i & 1 ? 2.4f : 0, -4.6f + (float)i * 2.4f, 1.8f); gfx::stroke({x - 2.4f, y + 2.6f, 4.8f, 3.6f}, 1.2f, 1.4f, c); }
    if (t == APP) { gfx::stroke({x - 5.4f, y - 5, 10.8f, 10}, 2, 1.6f, c); l(-4.6f, -1.9f, 4.6f, -1.9f); }
    if (t == SYSTEM) { gfx::stroke({x - 3.4f, y - 3.4f, 6.8f, 6.8f}, 3.4f, 1.8f, c); for (int i = 0; i < 8; i++) { const float a = (float)i * PI / 4, s = sine(a), k = cosine(a); l(s * 4, k * 4, s * 5.8f, k * 5.8f, 1.9f); } }
    if (t == MODEL) { l(0, -5.6f, 5, -2.8f); l(5, -2.8f, 5, 2.8f); l(5, 2.8f, 0, 5.6f); l(0, 5.6f, -5, 2.8f); l(-5, 2.8f, -5, -2.8f); l(-5, -2.8f, 0, -5.6f); l(-5, -2.8f, 0, 0); l(5, -2.8f, 0, 0); l(0, 0, 0, 5.6f); }
    if (t == OTHER) { l(-4, -5.6f, 1.4f, -5.6f); l(1.4f, -5.6f, 4.4f, -2.6f); l(4.4f, -2.6f, 4.4f, 5.6f); l(4.4f, 5.6f, -4, 5.6f); l(-4, 5.6f, -4, -5.6f); }
}

// ---------- Прокрутка ----------
struct Scroll { float at, to, speed, all; };
struct List { Rect r; Scroll* s; float y; };
static List begin(Rect r, Scroll* s) {
    const bool mine = r.has(pressX, pressY), bar = pressX > r.x + r.w - 14;
    if (over(r)) s->to -= in.wheel * 96;
    if (in.down && mine && bar && s->all > r.h) s->to = s->at = (in.y - r.y) / r.h * s->all - r.h / 2;
    else if (in.down && dragging && mine) { const float d = lastY - in.y; s->at += d; s->to = s->at; if (in.dt > 0) s->speed = lerp(s->speed, d / in.dt, .35f); }
    else if (in.released && dragging && mine && !bar) { s->to = s->at + s->speed * .2f; s->speed = 0; }  // бросок пальцем катится дальше
    if (size_of(s->to - s->at) < .5f || calm) s->at = s->to; else { s->at += (s->to - s->at) * min(1.f, in.dt * 17); repaint = true; }
    gfx::clip(r); return {r, s, r.y - s->at};
}
static void end(List& l) {
    gfx::unclip(); Scroll& s = *l.s; s.all = l.y + s.at - l.r.y; const float most = max(0.f, s.all - l.r.h), to = clamp(s.to, 0.f, most);
    if (s.to != to) { s.to = to; repaint = true; }
    if (s.at < 0 || s.at > most) { s.at = clamp(s.at, 0.f, most); repaint = true; }
    if (most > 0) { const bool lit = over({l.r.x + l.r.w - 14, l.r.y, 14, l.r.h}); const float tall = max(30.f, l.r.h * l.r.h / s.all); gfx::rect({l.r.x + l.r.w - (lit ? 7.f : 5.f), l.r.y + (l.r.h - tall) * (s.at / most), lit ? 6.f : 4.f, tall}, 3, lit ? rgb(0x59616e) : rgb(0x3a414c)); if (over(l.r)) gfx::scrolls(true); }
}
static bool seen(const List& l, float y, float tall) { return y + tall > l.r.y && y < l.r.y + l.r.h; }

// Текст в несколько строк по словам.
static float wrap(const char* s, float x, float y, float box, float size, u32 color, int most) {
    Str<400> line; const char* p = s; int rows = 0;
    while (*p && rows < most) {
        line.clear(); const char* stop = nullptr;
        for (const char* q = p;; q++) if (*q == ' ' || !*q) { Str<400> probe; for (const char* c = p; c < q; c++) probe.add(*c); if (stop && gfx::width(probe.s, size, 500) > box) break; line = probe; stop = q; if (!*q) break; }
        put(line.s, x, y, size, 500, color, LEFT, box + 4); y += size + 5; rows++; p = stop; while (*p == ' ') p++;
    }
    return y;
}
static void note(Rect r, const char* title, const char* text) { put(title, r.x + r.w / 2, r.y + r.h * .42f - 16, 21, 700, WHITE, CENTER, r.w - 30); put(text, r.x + r.w / 2, r.y + r.h * .42f + 14, 14, 500, MUTED, CENTER, r.w - 30); }
