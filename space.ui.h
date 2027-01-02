// Кнопки, списки, значки и движение. Подключает только space.cpp.
#pragma once
#include "space.h"

static const u32 BACK = rgb(0x14171b), PANEL = rgb(0x1a1d22), CARD = rgb(0x20242a), CARD2 = rgb(0x2a2f37), CARD3 = rgb(0x3b424d), DARK = rgb(0x101317), EDGE = rgb(0x3a414c), TRACK = rgb(0x2b3038);
static const u32 WHITE = rgb(0xffffff), TEXT = rgb(0xdfe3e9), MUTED = rgb(0x98a1ae), QUIET = rgb(0x79828f), INK = rgb(0x191304), SUN = rgb(0xf6c445), GOOD = rgb(0x5fd39a), WARN = rgb(0xf0a35a), BAD = rgb(0xe5584f);

static Input in; static bool click, dragging; static float pressX, pressY, lastY, w, h;
static Rect zone = {-1e6f, -1e6f, 2e6f, 2e6f};  // внутри списка мышь видит только его видимую часть
static bool over(Rect r) { return r.has(in.x, in.y) && zone.has(in.x, in.y); }
static bool hit(Rect r) { if (!over(r)) return false; gfx::cursor(HAND); return click; }
static float size_of(float v) { return v < 0 ? -v : v; }
static u32 faint(u32 c, float a) { return (c & ~255u) | (u32)((float)(c & 255) * clamp(a, 0.f, 1.f)); }
static void wait_for(float seconds) { if (nap <= 0 || seconds < nap) nap = max(.01f, seconds); }

// ---------- Движение ----------
// Каждая плавная величина живёт под своим ключом и идёт к цели. Остановилась, значит кадры больше не нужны.
static u32 key(const char* s, int n = 0) { u32 k = 2166136261u; while (*s) k = (k ^ (u8)*s++) * 16777619u; return ((k ^ (u32)n) * 16777619u) | 1; }
static u32 key(const char* s, Rect r) { return key(s, (int)r.x * 977 + (int)r.y); }
static float glide(u32 id, float to, float speed = 15) {
    static struct { u32 id; float v; } slots[1024];
    auto* s = &slots[id % 1021]; if (s->id && s->id != id) s = &slots[(id / 1021) % 1021];
    if (s->id != id) { s->id = id; s->v = to; }
    const float d = to - s->v;
    if (calm || size_of(d) < (size_of(to) > 2 || size_of(s->v) > 2 ? .4f : .006f)) s->v = to; else { s->v += d * min(1.f, in.dt * speed); repaint = true; }
    return s->v;
}
static float opened;  // секунд с открытия страницы
static float arrive(int i = 0, float step = .03f, float length = .3f) {  // 0..1 для i-го предмета, появляются по очереди
    if (calm) return 1;
    const float t = (opened - (float)i * step) / length; if (t < 1) repaint = true;
    const float k = 1 - clamp(t, 0.f, 1.f); return 1 - k * k * k;
}

// ---------- Подсказки ----------
static Str<300> tipText; static Rect tipAt; static u32 tipKey;
static void tip(Rect r, const char* s) { if (over(r)) { tipKey = key(s, r); tipText = Str<300>(s); tipAt = r; } }
static void put(const char* s, float x, float y, float size, int weight, u32 color, Align a = LEFT, float box = 0) { gfx::text(s, x, y, size, weight, color, a, box); }
static void show_tip() {
    static u32 was; static float since; const u32 want = tipKey; tipKey = 0;
    if (!want || in.down) { was = 0; return; }
    if (want != was) { was = want; since = in.now; }
    if (const float left = .45f - (in.now - since); left > 0) { wait_for(left); return; }
    const float tw = min(w - 12, gfx::width(tipText.s, 12.5f, 500) + 22), x = clamp(tipAt.x + tipAt.w / 2 - tw / 2, 6.f, max(6.f, w - tw - 6)), y = tipAt.y + tipAt.h + 36 < h ? tipAt.y + tipAt.h + 7 : tipAt.y - 35;
    gfx::rect({x, y, tw, 28}, 8, rgb(0x0c0e11)); gfx::stroke({x, y, tw, 28}, 8, 1, EDGE); put(tipText.s, x + 11, y + 13.5f, 12.5f, 500, TEXT, LEFT, tw - 16);
}

// ---------- Значки ----------
static void cross(float x, float y, float s, u32 c) { gfx::line(x - s, y - s, x + s, y + s, 1.8f, c); gfx::line(x + s, y - s, x - s, y + s, 1.8f, c); }
static void chevron(float x, float y, float turn, u32 c) {  // 0 смотрит вправо, 1 вниз
    const float a = turn * PI / 2, s = sine(a), k = cosine(a); const auto px = [&](float u, float v) { return x + u * k - v * s; }; const auto py = [&](float u, float v) { return y + u * s + v * k; };
    gfx::line(px(-2, -4), py(-2, -4), px(2, 0), py(2, 0), 1.8f, c); gfx::line(px(2, 0), py(2, 0), px(-2, 4), py(-2, 4), 1.8f, c);
}
static void tick(float x, float y, float s, u32 c) { gfx::line(x - s, y, x - s * .3f, y + s * .8f, 2, c); gfx::line(x - s * .3f, y + s * .8f, x + s, y - s * .8f, 2, c); }
enum Glyph { PLAIN, PAST, NEXT, UP, MINUS, PLUS, BIN, ENTER, EXPLORER, COPY, WINDOWS, SHIELD, AGAIN, EYE, UNFOLD, FOLDUP, SEARCH, PILE, DISKS, OPEN_FOLDER, SAVE };
static void glyph(Glyph g, float x, float y, u32 c) {  // 18×18 с центром в x, y
    const auto l = [&](float a, float b, float d, float e, float t = 1.7f) { gfx::line(x + a, y + b, x + d, y + e, t, c); };
    switch (g) {
        case PLAIN: break;
        case PAST: l(-6, 0, 6, 0); l(-6, 0, -1.5f, -4.5f); l(-6, 0, -1.5f, 4.5f); break;
        case NEXT: l(-6, 0, 6, 0); l(6, 0, 1.5f, -4.5f); l(6, 0, 1.5f, 4.5f); break;
        case UP: l(0, -6, 0, 6); l(0, -6, -4.5f, -1.5f); l(0, -6, 4.5f, -1.5f); break;
        case MINUS: l(-5, 0, 5, 0); break;
        case PLUS: l(-5, 0, 5, 0); l(0, -5, 0, 5); break;
        case BIN: l(-7, -4.5f, 7, -4.5f); l(-2.5f, -7, 2.5f, -7); gfx::stroke({x - 5.3f, y - 3.2f, 10.6f, 10.6f}, 2.4f, 1.7f, c); l(-1.7f, -.4f, -1.7f, 4.4f, 1.4f); l(1.7f, -.4f, 1.7f, 4.4f, 1.4f); break;
        case ENTER: gfx::stroke({x - 7, y - 7, 14, 14}, 3.5f, 1.7f, c); l(-3.4f, 0, 3.4f, 0); l(0, -3.4f, 0, 3.4f); break;
        case EXPLORER: l(-7, -4, -7, 6); l(-7, 6, 7, 6); l(7, 6, 7, -2); l(7, -2, 0, -2); l(0, -2, -2, -5); l(-2, -5, -7, -5); break;
        case COPY: gfx::stroke({x - 7, y - 7, 9.5f, 9.5f}, 2.4f, 1.6f, c); gfx::stroke({x - 2.5f, y - 2.5f, 9.5f, 9.5f}, 2.4f, 1.6f, c); break;
        case WINDOWS: for (int i = 0; i < 4; i++) gfx::rect({x - 6.5f + (float)(i % 2) * 7, y - 6.5f + (float)(i / 2) * 7, 6, 6}, 1, c); break;
        case SHIELD: l(0, -7, 6, -4.6f); l(6, -4.6f, 5.4f, 1.6f); l(5.4f, 1.6f, 0, 7); l(0, 7, -5.4f, 1.6f); l(-5.4f, 1.6f, -6, -4.6f); l(-6, -4.6f, 0, -7); break;
        case AGAIN: for (int i = 0; i < 10; i++) { const float a = .7f + (float)i * .52f, b = a + .52f; l(sine(a) * 6, -cosine(a) * 6, sine(b) * 6, -cosine(b) * 6); } l(.2f, -8.6f, 2.8f, -5.4f); l(2.8f, -5.4f, -.8f, -3.4f); break;
        case EYE: l(-7.5f, 0, -3.5f, -3.8f); l(-3.5f, -3.8f, 3.5f, -3.8f); l(3.5f, -3.8f, 7.5f, 0); l(7.5f, 0, 3.5f, 3.8f); l(3.5f, 3.8f, -3.5f, 3.8f); l(-3.5f, 3.8f, -7.5f, 0); gfx::rect({x - 2.2f, y - 2.2f, 4.4f, 4.4f}, 2.2f, c); break;
        case UNFOLD: gfx::stroke({x - 7, y - 7, 14, 14}, 3.5f, 1.7f, c); l(-7, -2.4f, 7, -2.4f, 1.5f); l(0, -2.4f, 0, 7, 1.5f); break;
        case FOLDUP: gfx::stroke({x - 7, y - 7, 14, 14}, 3.5f, 1.7f, c); l(-3.4f, 0, 3.4f, 0); break;
        case SEARCH: gfx::stroke({x - 6.5f, y - 7, 11, 11}, 5.5f, 1.7f, c); l(2.8f, 2.6f, 6.6f, 6.6f, 1.9f); break;
        case PILE: gfx::rect({x - 7, y + 3, 14, 3.4f}, 1.4f, c); gfx::rect({x - 6, y - 1.4f, 12, 3.2f}, 1.4f, c); gfx::rect({x - 5, y - 5.6f, 10, 3.2f}, 1.4f, c); break;
        case DISKS: gfx::stroke({x - 7.5f, y - 6.5f, 15, 6}, 2, 1.6f, c); gfx::stroke({x - 7.5f, y + .8f, 15, 6}, 2, 1.6f, c); break;
        case SAVE: l(0, -7, 0, 2.5f); l(0, 2.5f, -3.6f, -1.1f); l(0, 2.5f, 3.6f, -1.1f); l(-6.6f, 2.5f, -6.6f, 6.4f); l(-6.6f, 6.4f, 6.6f, 6.4f); l(6.6f, 6.4f, 6.6f, 2.5f); break;
        case OPEN_FOLDER: l(-7.5f, 5.5f, -7.5f, -5); l(-7.5f, -5, -2.5f, -5); l(-2.5f, -5, -.5f, -2.6f); l(-.5f, -2.6f, 6, -2.6f); l(6, -2.6f, 6, 0); l(-7.5f, 5.5f, -5, 0); l(-5, 0, 8, 0); l(8, 0, 5.6f, 5.5f); l(5.6f, 5.5f, -7.5f, 5.5f); break;
    }
}
static void drive_icon(float x, float y, bool usb, u32 c) {
    if (usb) { gfx::stroke({x - 5, y - 4, 10, 13}, 2.5f, 1.8f, c); gfx::stroke({x - 3, y - 9, 6, 6}, 1, 1.8f, c); return; }
    gfx::stroke({x - 9, y - 7, 18, 14}, 3.5f, 1.8f, c); gfx::line(x - 8, y + 2, x + 8, y + 2, 1.6f, c); gfx::rect({x + 3, y + 3.5f, 2.6f, 2.6f}, 1.3f, c);
}
static void folder_icon(float x, float y, float a) { gfx::rect({x - 8, y - 6.5f, 7.5f, 5}, 1.8f, faint(rgb(0xd9a92f), a)); gfx::rect({x - 8, y - 4.5f, 16, 11}, 2.4f, faint(SUN, a)); }
static void file_icon(Type t, u32 c, float x, float y, bool back = true, float k = 1) {  // значок 20×20 с центром в x, y. k: во сколько раз крупнее
    if (t == DIR) { folder_icon(x, y, (float)(c & 255) / 255); return; }
    if (back) gfx::rect({x - 9, y - 9, 18, 18}, 5, faint(c, .2f * (float)(c & 255) / 255));
    const auto l = [&](float a, float b, float d, float e, float t = 1.6f) { gfx::line(x + a * k, y + b * k, x + d * k, y + e * k, t * k, c); if (k > 2) for (int i = 0; i < 2; i++) gfx::rect({x + (i ? d : a) * k - t * k / 2, y + (i ? e : b) * k - t * k / 2, t * k, t * k}, t * k / 2, c); };  // у крупного значка концы круглые, иначе видны щели на углах
    const auto box = [&](float a, float b, float d, float e, float r) { gfx::rect({x + a * k, y + b * k, d * k, e * k}, r * k, c); }; const auto frame = [&](float a, float b, float d, float e, float r, float t) { gfx::stroke({x + a * k, y + b * k, d * k, e * k}, r * k, t * k, c); };
    if (t == VIDEO) for (int i = 0; i < 5; i++) l(-2.6f + (float)i * 1.4f, -4.6f + (float)i * .98f, -2.6f + (float)i * 1.4f, 4.6f - (float)i * .98f, 1.7f);
    if (t == AUDIO) { l(-1.6f, 3, -1.6f, -4); l(3.6f, 2, 3.6f, -5); l(-1.6f, -4, 3.6f, -5, 2.2f); box(-5, 1.6f, 4.2f, 3.6f, 1.8f); box(.2f, .6f, 4.2f, 3.6f, 1.8f); }
    if (t == IMAGE) { box(1.6f, -4.8f, 3.2f, 3.2f, 1.6f); l(-5.4f, 4.4f, -1.6f, -.8f); l(-1.6f, -.8f, 1.4f, 2.8f); l(1.4f, 2.8f, 3, 1.2f); l(3, 1.2f, 5.4f, 4.4f); l(-5.4f, 4.4f, 5.4f, 4.4f); }
    if (t == DOC) { l(-4, -3.6f, 4, -3.6f); l(-4, 0, 4, 0); l(-4, 3.6f, 1, 3.6f); }
    if (t == CODE) { l(-2, -3.8f, -5.2f, 0); l(-5.2f, 0, -2, 3.8f); l(2, -3.8f, 5.2f, 0); l(5.2f, 0, 2, 3.8f); }
    if (t == ARCHIVE) { for (int i = 0; i < 4; i++) l(i & 1 ? 0 : -2.4f, -4.6f + (float)i * 2.4f, i & 1 ? 2.4f : 0, -4.6f + (float)i * 2.4f, 1.8f); frame(-2.4f, 2.6f, 4.8f, 3.6f, 1.2f, 1.4f); }
    if (t == APP) { frame(-5.4f, -5, 10.8f, 10, 2, 1.6f); l(-4.6f, -1.9f, 4.6f, -1.9f); }
    if (t == SYSTEM) { frame(-3.4f, -3.4f, 6.8f, 6.8f, 3.4f, 1.8f); for (int i = 0; i < 8; i++) { const float a = (float)i * PI / 4, s = sine(a), q = cosine(a); l(s * 4, q * 4, s * 5.8f, q * 5.8f, 1.9f); } }
    if (t == MODEL) { l(0, -5.6f, 5, -2.8f); l(5, -2.8f, 5, 2.8f); l(5, 2.8f, 0, 5.6f); l(0, 5.6f, -5, 2.8f); l(-5, 2.8f, -5, -2.8f); l(-5, -2.8f, 0, -5.6f); l(-5, -2.8f, 0, 0); l(5, -2.8f, 0, 0); l(0, 0, 0, 5.6f); }
    if (t == OTHER) { l(-4, -5.6f, 1.4f, -5.6f); l(1.4f, -5.6f, 4.4f, -2.6f); l(4.4f, -2.6f, 4.4f, 5.6f); l(4.4f, 5.6f, -4, 5.6f); l(-4, 5.6f, -4, -5.6f); }
}

// ---------- Кнопки ----------
static bool button(Rect r, const char* label, int kind = 0, bool on = true, Glyph g = PLAIN) {  // 0 обычная, 1 главная, 2 тихая
    const bool lit = on && over(r); const float t = glide(key(label, r), lit ? 1.f : 0, 18), tw = gfx::width(label, 13.5f, 600);
    const u32 base = on ? blend(kind == 1 ? SUN : kind == 2 ? CARD : CARD2, kind == 1 ? rgb(0xffd970) : kind == 2 ? CARD2 : CARD3, t) : rgb(0x262b32), ink = on ? (kind == 1 ? INK : WHITE) : QUIET;
    const Rect d = lit && in.down ? r.inset(1) : r; gfx::rect(d, 9, base); const float mid = d.y + d.h / 2, shift = g == PLAIN || !*label ? 0.f : 13;
    if (g != PLAIN) glyph(g, *label ? max(d.x + 15, d.x + d.w / 2 - min(tw, r.w - 40) / 2 - 2) : d.x + d.w / 2, mid, ink);
    put(label, d.x + d.w / 2 + shift, mid - .5f, 13.5f, 600, ink, CENTER, max(8.f, r.w - 14 - shift * 2)); return on && hit(r);
}
static float button_width(const char* label, bool icon = false) { return gfx::width(label, 13.5f, 600) + (icon ? 54.f : 30.f); }
static bool tool(Rect r, Glyph g, const char* hint, bool on = true) {  // маленькая кнопка со значком
    const float t = glide(key(hint, r), on && over(r) ? 1.f : 0, 18); if (t > .01f) gfx::rect(r, 8, faint(CARD2, t));
    glyph(g, r.x + r.w / 2, r.y + r.h / 2, on ? blend(MUTED, WHITE, t) : rgb(0x3c434d)); if (on) tip(r, hint);
    return on && hit(r);
}
static float segments_width(const char* const* names, int n) { float all = 6; for (int i = 0; i < n; i++) all += gfx::width(T(names[i]), 12.5f, 600) + 22; return all; }
static int segments(float x, float y, const char* const* names, int n, int chosen, bool right) {  // ряд переключателей, возвращает новый выбор
    const float all = segments_width(names, n); if (right) x -= all;
    gfx::rect({x, y, all, 32}, 9, DARK); float at = 3, from = 0, tall = 0; Rect cells[4];
    for (int i = 0; i < n; i++) { const float cw = gfx::width(T(names[i]), 12.5f, 600) + 22; cells[i] = {x + at, y + 3, cw, 26}; if (i == chosen) { from = at; tall = cw; } at += cw; }
    gfx::rect({x + glide(key(names[0], 1), from, 20), y + 3, glide(key(names[0], 2), tall, 20), 26}, 7, CARD2);
    for (int i = 0; i < n; i++) { put(T(names[i]), cells[i].x + cells[i].w / 2, y + 15.5f, 12.5f, 600, i == chosen ? WHITE : over(cells[i]) ? TEXT : MUTED, CENTER); if (hit(cells[i])) chosen = i; }
    return chosen;
}
static Str<400> with(const char* key, const char* value) {  // «свободно %»: в каждом языке число стоит на своём месте
    Str<400> s; for (const char* p = T(key); *p; p++) if (*p == '%') s.add(value); else s.add(*p);
    return s;
}
static float share(u64 a, u64 b) { return b ? (float)((double)a / (double)b) : 0; }
static Label percent(float part) { return part > 0 && part < .005f ? Label("< 1%") : Label().add((i64)(part * 100 + .5f)).add("%"); }
static bool check(Rect r, int on) {  // галочка «в стопку»: 0 нет, 1 частично, 2 да
    const Rect wide = r.inset(-6); const bool lit = over(wide); const float t = glide(key("check", r), on ? 2.f : lit ? 1.f : 0, 22);
    gfx::rect(r, 6, t > 1 ? blend(CARD3, SUN, t - 1) : blend(CARD2, CARD3, t)); if (!on) gfx::stroke(r, 6, 1.3f, lit ? MUTED : rgb(0x4b535f));
    const float x = r.x + r.w / 2, y = r.y + r.h / 2; if (on == 2) tick(x, y, r.w * .22f, INK); else if (on == 1) gfx::line(x - r.w * .2f, y, x + r.w * .2f, y, 2, INK); else if (lit) tick(x, y, r.w * .22f, MUTED);
    return hit(wide);
}

// ---------- Прокрутка ----------
struct Scroll { float at, to, speed, all; };
struct List { Rect r; Scroll* s; float y; Rect outer; };
static List begin(Rect r, Scroll* s, bool keys = true) {
    r.w = max(20.f, r.w); r.h = max(1.f, r.h); const bool mine = r.has(pressX, pressY), bar = pressX > r.x + r.w - 14;
    if (over(r)) s->to -= in.wheel * 96;
    if (keys) { if (in.key == KEY_PGDN) s->to += r.h * .9f; if (in.key == KEY_PGUP) s->to -= r.h * .9f; if (in.key == KEY_HOME) s->to = 0; if (in.key == KEY_END) s->to = s->all; }
    if (in.down && mine && bar && s->all > r.h) s->to = s->at = (in.y - r.y) / r.h * s->all - r.h / 2;
    else if (in.down && dragging && mine) { const float d = lastY - in.y; s->at += d; s->to = s->at; if (in.dt > 0) s->speed = lerp(s->speed, d / in.dt, .35f); }
    else if (in.released && dragging && mine && !bar) { s->to = s->at + s->speed * .2f; s->speed = 0; }  // бросок пальцем катится дальше
    if (size_of(s->to - s->at) < .5f || calm) s->at = s->to; else { s->at += (s->to - s->at) * min(1.f, in.dt * 17); repaint = true; }
    gfx::clip(r); const List l = {r, s, r.y - s->at, zone}; const float x0 = max(zone.x, r.x), y0 = max(zone.y, r.y); zone = {x0, y0, max(0.f, min(zone.x + zone.w, r.x + r.w) - x0), max(0.f, min(zone.y + zone.h, r.y + r.h) - y0)};
    return l;
}
static void end(List& l) {
    gfx::unclip(); zone = l.outer; Scroll& s = *l.s; s.all = l.y + s.at - l.r.y; const float most = max(0.f, s.all - l.r.h), to = clamp(s.to, 0.f, most);
    if (s.to != to) { s.to = to; repaint = true; }
    if (s.at < 0 || s.at > most) { s.at = clamp(s.at, 0.f, most); repaint = true; }
    if (most > 0) { const bool lit = over({l.r.x + l.r.w - 14, l.r.y, 14, l.r.h}); const float tall = min(l.r.h, max(30.f, l.r.h * l.r.h / s.all)); gfx::rect({l.r.x + l.r.w - (lit ? 7.f : 5.f), l.r.y + (l.r.h - tall) * (s.at / most), lit ? 6.f : 4.f, tall}, 2, lit ? rgb(0x59616e) : EDGE); }
}
static bool seen(const List& l, float y, float tall) { return y + tall > l.r.y && y < l.r.y + l.r.h; }

// ---------- Текст ----------
static float wrap(const char* s, float x, float y, float box, float size, u32 color, int most, Align a = LEFT) {  // в несколько строк по словам. По центру: x это середина
    Str<500> line; const char* p = s; int rows = 0;
    while (*p && rows < most) {
        line.clear(); const char* stop = nullptr;
        for (const char* q = p;; q++) if (*q == ' ' || !*q) { Str<500> probe; for (const char* c = p; c < q; c++) probe.add(*c); if (stop && gfx::width(probe.s, size, 500) > box) break; line = probe; stop = q; if (!*q) break; }
        if (rows == most - 1 && *stop) line = Str<500>(p);  // последняя строка: что не влезло, закончится многоточием
        put(line.s, x, y, size, 500, color, a, box + 4); y += size + 5; rows++; p = stop; while (*p == ' ') p++;
    }
    return y;
}
static int rows_of(const char* s, float box, float size, int most) {  // сколько строк займёт wrap
    const char* p = s; int rows = 0;
    while (*p && rows < most) { const char* stop = nullptr; for (const char* q = p;; q++) if (*q == ' ' || !*q) { Str<500> probe; for (const char* c = p; c < q; c++) probe.add(*c); if (stop && gfx::width(probe.s, size, 500) > box) break; stop = q; if (!*q) break; } rows++; p = stop; while (*p == ' ') p++; }
    return rows;
}
// ---------- Герой ----------
static void bro(float x, float y, float size, float g) {  // папка в тёмных очках, g: очки садятся на место
    const float k = size / 256, drop = -(1 - g) * 90; const auto box = [&](float bx, float by, float bw, float bh, float round, u32 c) { gfx::rect({x + bx * k, y + by * k, bw * k, bh * k}, round * k, c); };
    box(16, 40, 94, 90, 22, rgb(0xd8961a)); box(16, 62, 224, 80, 22, rgb(0xd8961a)); box(38, 76, 180, 60, 12, rgb(0xfff1cf)); box(12, 92, 232, 142, 27, rgb(0xffd96e)); box(12, 100, 232, 134, 27, rgb(0xffc83d));
    const u32 dark = rgba(0x14171b, clamp(g * 1.6f, 0.f, 1.f)), shine = rgba(0xffffff, clamp(g * 1.6f, 0.f, 1.f) * .9f); box(12, 120 + drop, 232, 12, 1, dark);
    for (int i = 0; i < 2; i++) { const float at = i ? 137.f : 34; box(at, 120 + drop, 86, 62, 27, dark); box(at, 120 + drop, 86, 26, 3, dark); gfx::line(x + (at + 26) * k, y + (160 + drop) * k, x + (at + 44) * k, y + (138 + drop) * k, 9 * k, shine); }
    static const float SMILE[][2] = {{108, 201}, {120, 206}, {133, 206}, {146, 201}, {157, 193}}; for (int i = 0; i < 4; i++) gfx::line(x + SMILE[i][0] * k, y + SMILE[i][1] * k, x + SMILE[i + 1][0] * k, y + SMILE[i + 1][1] * k, 9 * k, rgb(0x8a5606));
}
static void note(Rect r, const char* title, const char* text, bool hero = false) {
    if (hero && r.h > 330) { const float t = arrive(2, .1f, .45f); bro(r.x + r.w / 2 - 52, r.y + r.h * .42f - 146, 104, t); }
    const float y = r.y + r.h * .42f, box = max(60.f, min(460.f, r.w - 30)); put(title, r.x + r.w / 2, y - 16, 21, 700, WHITE, CENTER, r.w - 30); const int rows = rows_of(text, box, 14, 3); if (rows < 2) put(text, r.x + r.w / 2, y + 14, 14, 500, MUTED, CENTER, r.w - 30); else wrap(text, r.x + r.w / 2, y + 14, box, 14, MUTED, 3, CENTER); }
static bool invite(Rect r, const char* title, const char* text, const char* act, int kind = 1) { note(r, title, text, true); const float tw = button_width(act) + 26, y = r.y + r.h * .42f; return button({r.x + (r.w - tw) / 2, y + 34 + (float)rows_of(text, max(60.f, min(460.f, r.w - 30)), 14, 3) * 19, tw, 40}, act, kind); }
static void meter(Rect r, float part, u32 color) { gfx::rect(r, r.h / 2, TRACK); if (part > 0) gfx::rect({r.x, r.y, max(r.h, r.w * min(1.f, part)), r.h}, r.h / 2, color); }
