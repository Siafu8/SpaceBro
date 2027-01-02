// Карта: плитки и кольца. Клик раскрывает папку на месте, двойной заходит внутрь, колесо приближает. Подключает только space.cpp.
#pragma once
#include "space.state.h"

static const int BW = 2400, BH = 1500;
static u32 buffers[2][BW * BH], versions[2];
static int current, cw, ch; static float fade = 1; static bool fresh = true;
static Rect board; static float laidAt;  // куда положена карта и когда её раскладывали
static struct { int node, tile; float from; } blinks[64]; static int blinkCount;  // места, которые только что изменились на диске

// ---------- Движение плиток ----------
static int places[8192];
static u32 place_key(const Tile& t) { return (u32)(t.node * 32 + (t.kind == REST ? 1 + t.group : t.kind >= FREE ? 26 + t.kind : 0)) * 2654435761u >> 19; }
static void remember() { for (int& v : places) v = -1; for (int i = 0; i < ghostCount; i++) { u32 k = place_key(ghosts[i]); while (places[k] >= 0) k = (k + 1) & 8191; places[k] = i; } }
static int place_of(const Tile& t) {  // где эта же плитка стояла раньше
    for (u32 k = place_key(t); places[k] >= 0; k = (k + 1) & 8191) { const Tile& g = ghosts[places[k]]; if (g.node == t.node && (g.kind >= REST ? g.kind : 0) == (t.kind >= REST ? t.kind : 0) && g.group == t.group) return places[k]; }
    return -1;
}
// Плитки едут со старых мест на новые. Вход в папку это наезд камеры: её клетка вырастает до всей карты.
static float ease_out(float t) { const float k = 1 - clamp(t, 0.f, 1.f); return 1 - k * k * k; }
static float ripe(const Tile& t) { return fade >= 1 ? 1 : ease_out(fresh ? fade * 1.7f - t.born * .7f : fade); }  // первая раскладка появляется волной
static Rect between(Rect a, Rect b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.w, b.w, t), lerp(a.h, b.h, t)}; }
static Rect moved(Rect r, Rect from, Rect to) { const float kx = to.w / max(1.f, from.w), ky = to.h / max(1.f, from.h); return {to.x + (r.x - from.x) * kx, to.y + (r.y - from.y) * ky, r.w * kx, r.h * ky}; }
static const Tile* tile_of(int n) {
    for (int i = 0; i < tileCount; i++) if (tiles[i].node == n && tiles[i].kind < REST) return &tiles[i];
    for (int i = 0; i < tileCount; i++) if (tiles[i].inner != tiles[i].node && inside(n, tiles[i].node) && inside(tiles[i].inner, n)) return &tiles[i];  // папка из середины цепочки
    return nullptr;
}
static void redraw(int old) {
    stale = true; laidAt = in.now; if (!count) return;
    if (view == RINGS) {
        if (!cw || !ch) return;
        static u32 version; current ^= 1; { os::Guard g; draw_rings(buffers[current], cw, ch, root, look.byAge); } versions[current] = ++version; fade = calm ? 1 : 0; repaint = true; return;
    }
    if (view != TILES || board.w < 10) return;
    const Rect all = {0, 0, board.w, board.h}; ghostCount = tileCount; for (int i = 0; i < tileCount; i++) { ghosts[i] = tiles[i]; ghosts[i].r = between(tiles[i].from, tiles[i].r, ripe(tiles[i])); ghosts[i].from = ghosts[i].r; ghosts[i].born = 0; }
    const bool top_ = root == 0 && !filtered; look.free = showFree && top_ ? free_space() : 0; look.hidden = showHidden && top_ ? unseen() : 0;
    { os::Guard g; layout_tiles(root, board.w, board.h, look); } fresh = !ghostCount; remember();
    Rect inCell = {}, outCell = {};  // клетка новой папки на старой карте и старой папки на новой
    if (old >= 0 && old != root) {
        for (int i = 0; i < ghostCount; i++) if ((ghosts[i].node == root || ghosts[i].inner == root) && ghosts[i].kind < REST) inCell = ghosts[i].r;
        if (const Tile* t = tile_of(old)) outCell = t->r;
        if (inCell.w <= 0 && outCell.w <= 0) (inside(root, old) ? inCell : outCell) = all.inset(min(all.w, all.h) * .2f);
    }
    for (int i = 0; i < tileCount; i++) {
        Tile& t = tiles[i]; const int was = place_of(t); t.born = 0;
        if (was >= 0) { t.from = ghosts[was].r; ghosts[was].born = 1; continue; }  // born 1 у старой плитки: она никуда не делась
        t.born = fresh ? (t.r.x + t.r.y) / (all.w + all.h) : 2;                    // born 2 у новой: проступает из прозрачности
        t.from = inCell.w > 0 ? moved(t.r, all, inCell) : outCell.w > 0 ? moved(t.r, outCell, all) : t.r.inset(min(t.r.w, t.r.h) * .12f);
    }
    for (int i = 0; i < ghostCount; i++) if (ghosts[i].born == 0) ghosts[i].from = inCell.w > 0 ? moved(ghosts[i].r, inCell, all) : outCell.w > 0 ? moved(ghosts[i].r, all, outCell) : ghosts[i].r.inset(min(ghosts[i].r.w, ghosts[i].r.h) * .12f);
    for (int b = 0; b < blinkCount; b++) { blinks[b].tile = -1; for (int i = 0; i < tileCount; i++) if (tiles[i].kind < REST && inside(blinks[b].node, tiles[i].node)) blinks[b].tile = i; }  // глубже лежащая плитка идёт позже
    fade = calm ? 1 : 0; repaint = true;
}

// ---------- Плитка ----------
static u32 shade(u32 c, float k) { return blend(rgb(0x181b20), c, k); }
static Label fit_name(const char* name, float size, int weight, float box) {  // не влезло: сначала уходит расширение, о типе говорит значок. Потом середина: у похожих имён важен конец
    Label full(name); if (gfx::width(full.s, size, weight) <= box) return full;
    int dot = -1; for (int i = 1; i < full.n; i++) if (full.s[i] == '.') dot = i;
    if (dot > 0 && full.n - dot < 7) { full.s[dot] = 0; full.n = dot; if (gfx::width(full.s, size, weight) <= box) return full; }
    int tail = full.n; while (tail > 0 && ((full.s[tail - 1] >= '0' && full.s[tail - 1] <= '9') || full.s[tail - 1] == ')' || full.s[tail - 1] == '(')) tail--;
    if (tail > 0 && tail < full.n && full.n - tail < 6) for (int head = min(tail, 60); head > 2;) {
        do head--; while (head > 0 && ((u8)full.s[head] & 0xc0) == 0x80);
        if (full.s[head] == ' ' || head < 3) continue;
        Label s; for (int i = 0; i < head; i++) s.add(full.s[i]);
        s.add("…").add(full.s + tail); if (gfx::width(s.s, size, weight) <= box) return s;
    }
    return full;
}
static float fit_size(const char* name, float size, int weight, float box) { return gfx::width(name, size, weight) <= box || gfx::width(name, size - 1, weight) > box ? size : size - 1; }  // чуть мельче, зато целиком
static int cut_name(const char* name, float size, int weight, float box) {  // где перенести длинное имя: после пробела, черты или дефиса
    Str<200> head; int at = 0;
    for (int i = 0; name[i] && head.n < 190;) { int j = i + 1; while (((u8)name[j] & 0xc0) == 0x80) j++; for (int k = i; k < j; k++) head.add(name[k]); if (gfx::width(head.s, size, weight) > box) return at; if (name[i] == ' ' || name[i] == '_' || name[i] == '-') at = j; i = j; }
    return 0;
}
static Label rest_name(const Tile& t, int words) {  // «ещё 260 файлов», «ещё 260» или просто «+260»
    if (!words) return Label("+").add(grouped(t.more).s);
    if (words == 1) return Label(with("ещё %", grouped(t.more).s).s);
    const Label n = many(t.more, t.group == 1 ? "папка|папки|папок" : "файл|файла|файлов"); if (lang != EN) return Label(with("ещё %", n.s).s);
    Label out; int i = 0; while (i < n.n && n.s[i] != ' ') out.add(n.s[i++]);
    return out.add(" more").add(n.s + i);
}
static Label chain_name(const Tile& t, float size, int weight, float box) {  // «Unity › Hub › Editor», а если тесно, то без середины
    if (t.inner == t.node) return Label(title_of(t.node));
    int path[16], n = 0; for (int p = t.inner; p >= 0 && n < 16; p = nodes[p].parent) { path[n++] = p; if (p == t.node) break; }
    for (int skip = 0; skip < n; skip++) {  // сколько папок в середине уступили место
        Label s; for (int i = n - 1; i >= 0; i--) { if (i < n - 1 && i >= n - 1 - skip && i > 0) { if (i == n - 2) s.add(" › …"); continue; } if (s.n) s.add(" › "); s.add(title_of(path[i])); }
        if (gfx::width(s.s, size, weight) <= box) return s;
    }
    return Label(title_of(t.inner));
}
static void mix_bar(int n, Rect r, float a) {  // из чего состоит закрытая папка
    const Mix& m = mix_of(n); if (!m.size) return;
    float x = r.x; for (int i = look.byAge ? 0 : 1; i < (look.byAge ? AGES : (int)TYPES); i++) if (const u64 v = look.byAge ? m.age[i] : m.type[i]) { const float part = r.w * share(v, m.size); if (part > 2) gfx::rect({x, r.y, part - 1.5f, r.h}, 2, faint(rgb((look.byAge ? AGE : TYPE)[i].color), a)); x += part; }
}
static void draw_tile(const Tile& t, Rect r, float a, bool lit) {
    if (r.w < 2 || r.h < 2 || a <= .01f || r.x > board.w || r.y > board.h || r.x + r.w < 0 || r.y + r.h < 0) return;
    r.x += board.x; r.y += board.y; const Node& n = nodes[t.node]; const float round = min(t.depth ? 7.f : 11, min(r.w, r.h) * .28f), right = r.x + r.w; const bool dir = t.kind == OPEN || t.kind == SHUT, inPile = t.kind < REST && piled(t.node);
    if (t.kind == OPEN) {
        static const int LAYER[] = {0x1d2127, 0x282d35, 0x323841, 0x3b424c}; const u32 base = rgb(LAYER[min(3, (int)t.depth)]); gfx::rect(r, round, faint(lit ? blend(base, rgb(0x4d5866), .45f) : base, a));
        const float y = r.y + (t.depth ? 13.5f : 16.5f), big = t.depth ? 12.5f : 13.5f; const Label size = human(t.size); const float sw = r.w > 150 ? gfx::width(size.s, 12, 600) + 12 : 0;
        if (r.h > 24 && r.w > 60) { folder_icon(r.x + (t.depth ? 15.f : 18), y, a); const float box = max(10.f, r.w - (t.depth ? 34.f : 40) - sw); put(chain_name(t, big, 700, box).s, r.x + (t.depth ? 28.f : 32), y, big, 700, faint(WHITE, a), LEFT, box); if (sw > 0) put(size.s, right - 10, y, 12, 600, faint(MUTED, a), RIGHT); }
        return;
    }
    if (t.kind >= FREE) {  // место, где файлов нет
        gfx::rect(r, round, faint(lit ? CARD2 : rgb(0x191c21), a)); gfx::stroke(r, round, 1.2f, faint(EDGE, a)); const float x = r.x + r.w / 2, y = r.y + r.h / 2; if (r.w < 56 || r.h < 24) return;
        put(T(t.kind == FREE ? "Свободно" : "Не видно"), x, r.h > 44 ? y - 8 : y, 13, 600, faint(MUTED, a), CENTER, r.w - 8); if (r.h > 44) put(human(t.size).s, x, y + 10, 12, 600, faint(QUIET, a), CENTER, r.w - 8);
        return;
    }
    const int bunch = t.kind == REST ? t.group : 0; const Type kin = bunch > 1 && bunch < 20 ? (Type)(bunch - 1) : n.type;  // мелочь одного типа
    const u32 c = t.kind == SINGLE ? color_of(t.node) : t.kind == SHUT ? rgb(0x8b95a5) : bunch > 1 ? rgb(bunch < 20 ? TYPE[bunch - 1].color : AGE[bunch - 20].color) : rgb(0x6b7480); const float k = t.kind == SINGLE ? .34f : t.kind == SHUT ? .28f : .15f;
    gfx::rect(r, round, faint(shade(c, inPile ? .12f : lit ? k + .12f : k), a));
    const Label size = human(t.size); Label under = size, name = t.kind == REST ? rest_name(t, 2) : Label(title_of(t.node)); const bool tall = r.w >= 66 && r.h >= 88, wide = !tall && r.w >= 104 && r.h >= 46;
    if (t.kind == REST) { const float room = tall ? r.w - 20 : wide || r.w >= 92 ? r.w - 52 : r.w - 8; const int big = tall || wide ? 13 : 12; if (gfx::width(name.s, (float)big, 650) > room) name = rest_name(t, 1); if (gfx::width(name.s, (float)big, 650) > room) name = rest_name(t, 0); if (bunch > 1 && r.w > 150) under = Label(T(bunch < 20 ? TYPE[bunch - 1].title : AGE[bunch - 20].title)).add(", ").add(size.s); }
    const u32 ink = faint(inPile ? MUTED : WHITE, a), low = faint(inPile ? QUIET : blend(c, WHITE, .45f), a); const float bar = t.kind == SHUT && r.w > 40 && (tall ? r.h >= 104 : r.h >= 62) ? 5.f : 0;
    const auto dots = [&](float x, float y) { for (int i = 0; i < 3; i++) gfx::rect({x - 6 + (float)i * 4.6f, y - 1.5f, 3, 3}, 1.5f, faint(MUTED, a)); };
    const auto sign = [&](float x, float y) { if (t.kind == REST && (!bunch || bunch >= 20)) dots(x, y); else file_icon(bunch ? kin : dir ? DIR : n.type, faint(c, a), x, y, false); };
    const auto chip = [&](float x, float y) {  // цветной квадрат со значком
        if (t.kind == REST && bunch != 1) { gfx::rect({x - 13, y - 13, 26, 26}, 8, faint(bunch ? shade(c, .34f) : CARD2, a)); sign(x, y); } else if (dir || bunch == 1) { gfx::rect({x - 12, y - 9.5f, 11, 7}, 2.4f, faint(rgb(0xd9a92f), a)); gfx::rect({x - 12, y - 6.5f, 24, 16}, 3.4f, faint(SUN, a)); }
        else { gfx::rect({x - 13, y - 13, 26, 26}, 8, faint(inPile ? shade(c, .4f) : c, a)); file_icon(n.type, rgba(0x14171b, a), x, y, false); }
    };
    if (tall) {
        chip(r.x + 23, r.y + 23); const float box = r.w - 18; float y = r.y + 51; const int cut = r.h >= (bar > 0 ? 122.f : 106.f) ? cut_name(name.s, 13, 650, box) : 0;
        if (cut > 0) { Label head = name; head.s[cut] = 0; put(head.s, r.x + 10, y, 13, 650, ink); y += 16; put(fit_name(name.s + cut, 13, 650, box).s, r.x + 10, y, 13, 650, ink, LEFT, box); }
        else { const float big = fit_size(name.s, 13, 650, box); put(fit_name(name.s, big, 650, box).s, r.x + 10, y, big, 650, ink, LEFT, box); }
        put(under.s, r.x + 10, y + 17, 12, 600, low, LEFT, box);
    } else if (wide) { const float mid = r.y + r.h / 2 - (bar > 0 ? 6.f : 0), box = max(8.f, r.w - (inPile ? 70.f : 50)), big = fit_size(name.s, 13, 650, box); chip(r.x + 23, mid); put(fit_name(name.s, big, 650, box).s, r.x + 43, mid - 8, big, 650, ink, LEFT, box); put(under.s, r.x + 43, mid + 9, 12, 600, low, LEFT, r.w - 50); }
    else if (r.w >= 92 && r.h >= 21) { const float mid = r.y + r.h / 2; sign(r.x + 16, mid); const float sw = r.w > 150 ? gfx::width(size.s, 11.5f, 600) + 8 : 0; put(fit_name(name.s, 12, 600, r.w - 36 - sw).s, r.x + 29, mid - .5f, 12, 600, ink, LEFT, r.w - 36 - sw); if (sw > 0) put(size.s, right - 9, mid - .5f, 11.5f, 600, low, RIGHT); }
    else if (r.w >= 46 && r.h >= 42) { sign(r.x + r.w / 2, r.y + r.h / 2 - (bar > 0 ? 14.f : 8)); put(fit_name(name.s, 11.5f, 600, r.w - 8).s, r.x + r.w / 2, r.y + r.h / 2 + (bar > 0 ? 5.f : 11), 11.5f, 600, ink, CENTER, r.w - 8); }
    else if (r.w >= 40 && r.h >= 16) put(fit_name(name.s, 11, 600, r.w - 8).s, r.x + r.w / 2, r.y + r.h / 2 - .5f, 11, 600, ink, CENTER, r.w - 8);
    else if (r.w >= 16 && r.h >= 16) sign(r.x + r.w / 2, r.y + r.h / 2);
    if (bar > 0) mix_bar(t.node, {r.x + 10, r.y + r.h - 13, r.w - 20, bar}, a);
    if (inPile && r.w > 26 && r.h > 26) { const float x = right - 15, y = r.y + 15; gfx::rect({x - 9, y - 9, 18, 18}, 5, faint(SUN, a)); tick(x, y, 4.4f, faint(INK, a)); }
}
static Rect on_board(const Tile& t) { return {board.x + t.r.x, board.y + t.r.y, t.r.w, t.r.h}; }
static void outline(const Tile& t, u32 c) { gfx::stroke(on_board(t), min(t.depth ? 7.f : 11, min(t.r.w, t.r.h) * .28f), 2, c); }

// ---------- Что происходит от мыши и клавиш ----------
static struct { int node, inner, root; u8 fold; } first = {-1, -1, 0, 0};  // по чему попал первый щелчок двойного
static Modal modal_want; static struct { int node; float x, y; } target;  // для меню правой кнопки
static void open_file_menu(int n) { target = {n, in.x, in.y}; modal_want = FILE_MENU; if (n != root) sel = n; }
static void unfold(int n) {  // раскрыть или закрыть папку прямо на карте
    u8& f = fold[nodes[n].kin]; const Tile* t = tile_of(n); const bool open = t && t->kind == OPEN; f = (u8)(open ? (f & ~BY_HAND_OPEN) | BY_HAND_SHUT : (f & ~BY_HAND_SHUT) | BY_HAND_OPEN);
    redraw(); if (!open) if (t = tile_of(n); !t || t->kind != OPEN) enter(n);  // раскрыть негде: заходим внутрь
}
static void tap_tile(int at) {
    const Tile t = tiles[at]; const int n = t.node;
    if (t.kind == FREE) { say(Str<240>(T("Свободно")).add(": ").add(human(t.size).s).s); return; }
    if (t.kind == HIDDEN) { modal_want = ADMIN; return; }
    if (t.kind == REST) { if (n != root) enter(n); else { view = LIST; opened = 0; stale = true; settled = in.now + .4f; } return; }  // мелочь самой папки удобнее смотреть списком
    first = {n, t.inner, root, nodes[n].kin >= 0 ? fold[nodes[n].kin] : (u8)0}; sel = n; if (nodes[n].kin >= 0 && !piled(n)) unfold(n);
}
static int bottom_of(int n) { const Tile* t = tile_of(n); return t && t->kind == OPEN ? t->inner : n; }  // цепочку проходим за один раз
static void tap_twice() {
    const int n = first.node; first.node = -1; if (n < 0 || first.root != root) return;  // первый щелчок уже завёл внутрь
    if (nodes[n].kin < 0) { if (Path p; path_of(n, p)) os::show(p.s); return; }
    const int deep = first.inner != n ? first.inner : bottom_of(n); fold[nodes[n].kin] = first.fold; enter(deep); knowsMap = true;
}
static void zoom(int under) {  // колесо: на один уровень внутрь того, что под мышкой, или наружу
    static float sum, last; if (in.wheel == 0) return;
    if (in.now - last < .3f) return;
    if (sum * in.wheel < 0) sum = 0;
    sum += in.wheel; if (size_of(sum) < .9f) return;
    const bool deeper = sum > 0; sum = 0; last = in.now;
    if (!deeper) { int up = nodes[root].parent, was = root; while (up > 0 && nodes[was].size >= nodes[up].size - nodes[up].size / 500) { was = up; up = nodes[up].parent; } if (up >= 0) enter(up); return; }  // и наружу: там, где видно то же самое, не останавливаемся
    int n = under; while (n >= 0 && nodes[n].parent != root) n = nodes[n].parent;
    if (n >= 0 && nodes[n].kin >= 0) enter(view == TILES ? bottom_of(n) : n);
}
static void arrows() {  // стрелки ведут к соседней плитке
    const int dx = (in.key == KEY_RIGHT) - (in.key == KEY_LEFT), dy = (in.key == KEY_DOWN) - (in.key == KEY_UP);
    if (dx || dy) {
        const Tile* now = sel >= 0 ? tile_of(sel) : nullptr; int best = -1; float least = 1e9f; const float x = now ? now->r.x + now->r.w / 2 : 0, y = now ? now->r.y + now->r.h / 2 : 0;
        for (int i = 0; i < tileCount; i++) {
            const Tile& t = tiles[i]; if (t.kind >= REST || t.node == sel || (now && inside(sel, t.node))) continue;
            const float u = clamp(x, t.r.x, t.r.x + t.r.w) - x, v = clamp(y, t.r.y, t.r.y + t.r.h) - y, ahead = dx ? (t.r.x + t.r.w / 2 - x) * (float)dx : (t.r.y + t.r.h / 2 - y) * (float)dy, far = (dx ? size_of(u) + size_of(v) * 3 : size_of(v) + size_of(u) * 3) + (t.kind == OPEN ? 6.f : 0);
            if (now ? ahead > 2 && far < least : !i) { least = far; best = i; }
        }
        if (best >= 0) sel = tiles[best].node;
    }
    if (sel < 0 || nodes[sel].kin < 0) return;
    if (in.key == KEY_ENTER) enter(sel); else if (in.key == KEY_SPACE && !piled(sel)) unfold(sel);
}
static int hovered = -1;  // о чём рассказать рядом с мышью. Рисуется в самом конце, поверх соседних панелей
static void hover_card(int n) {
    Path p; path_of(nodes[n].parent >= 0 ? nodes[n].parent : n, p); const char* what = about(n); const Label size = human(weight(n)); const float tw = clamp(max(max(gfx::width(title_of(n), 13, 600), gfx::width(p.s, 11.5f, 500)), max(gfx::width(size.s, 13, 700) + 110, what ? gfx::width(what, 11.5f, 500) : 0)), 90.f, 380.f) + 48, tall = what ? 84.f : 66; const bool under = in.y < tall + 50;
    const Rect r = {clamp(in.x + 14, 4.f, max(4.f, w - tw - 6)), under ? in.y + 20 : in.y - tall - 12, tw, tall}; gfx::rect(r, 11, rgb(0x0d0f12)); gfx::stroke(r, 11, 1, rgb(0x2b3038)); file_icon(nodes[n].type, color_of(n), r.x + 20, r.y + 18);
    put(title_of(n), r.x + 36, r.y + 17, 13, 600, WHITE, LEFT, tw - 46); put(p.s, r.x + 36, r.y + 33, 11.5f, 500, QUIET, LEFT, tw - 46); if (what) put(what, r.x + 36, r.y + 49, 11.5f, 500, MUTED, LEFT, tw - 46);
    put(size.s, r.x + 36, r.y + tall - 16, 13, 700, SUN); put(nodes[n].kin >= 0 ? many(files_in(n), "файл|файла|файлов").s : ago(nodes[n].day).s, r.x + tw - 12, r.y + tall - 16, 12, 500, MUTED, RIGHT);
}
static void tiles_page(Rect m) {
    if (size_of(m.w - board.w) > .5f || size_of(m.h - board.h) > .5f) { board = m; const bool start = !tileCount; redraw(); if (!start) fade = 1; }  // окно тянут мышью: без движения
    board = m; if (fade < 1) { fade = min(1.f, fade + in.dt * (fresh ? 1.9f : 3.2f)); repaint = true; }
    arrows(); gfx::clip(m); const int at = over(m) ? find_tile(in.x - m.x, in.y - m.y) : -1; const float t = ease_out(fade);
    if (fade < 1) for (int i = 0; i < ghostCount; i++) if (ghosts[i].born == 0) draw_tile(ghosts[i], between(ghosts[i].r, ghosts[i].from, t), 1 - t * 1.5f, false);
    for (int i = 0; i < tileCount; i++) { const Tile& c = tiles[i]; const float k = ripe(c); draw_tile(c, k < 1 ? between(c.from, c.r, k) : c.r, k < 1 && (fresh || c.born > 1) ? k : 1, i == at); }
    for (int i = 0; i < blinkCount; i++) { const float age = in.now - blinks[i].from; if (age > 1.4f || calm) { blinks[i] = blinks[--blinkCount]; i--; continue; } if (blinks[i].tile >= 0 && blinks[i].tile < tileCount) outline(tiles[blinks[i].tile], rgba(0xf6c445, .9f * (1 - age / 1.4f))); repaint = true; }
    if (fade >= 1) {
        for (int p = pointed; p >= 0 && p != root; p = nodes[p].parent) if (const Tile* s = tile_of(p)) { outline(*s, rgba(0xffffff, .8f)); break; }  // где на карте то, что под мышью в «Самом тяжёлом»
        if (sel >= 0) if (const Tile* s = tile_of(sel)) outline(*s, SUN);
        if (at >= 0) outline(tiles[at], rgba(0xffffff, .8f));
    }
    gfx::unclip(); if (!over(m)) return;
    if (in.ctrl && in.wheel != 0) { look.detail = clamp(look.detail + (in.wheel > 0 ? 1 : -1), 1, DETAILS); redraw(); return; }
    const int was = root; zoom(at >= 0 && tiles[at].kind < FREE ? tiles[at].node : -1); if (at < 0 || root != was) return;
    const Tile c = tiles[at]; const Rect r = on_board(c); if (c.kind < FREE) hot = c.node;
    if (c.kind < FREE && in.menu) { open_file_menu(c.node); return; }  // у мелочи меню её папки
    if ((c.kind == SHUT || c.kind == SINGLE) && r.w >= 58 && r.h >= 42) {  // плюс в углу: сразу в стопку
        const bool mine = nodes[c.node].mark == PILED; const Rect b = {r.x + r.w - 29, r.y + 5, 24, 24}; if (!mine && !piled(c.node)) { const bool lit = over(b); gfx::rect(b, 7, lit ? SUN : rgba(0x101317, .8f)); glyph(PLUS, b.x + 12, b.y + 12, lit ? INK : WHITE); }
        tip(b, T(mine ? "Убрать из стопки" : "Положить в стопку на удаление")); if (hit(b)) { toggle(c.node); return; } if (over(b)) return;
    }
    if (click) { if (in.twice) tap_twice(); else tap_tile(at); } else if (c.kind != OPEN && c.kind < REST && !in.down) hovered = c.node;
}
static void arc(int n, Rect m, float fx, u32 color) {
    float a0, a1, r0, r1; if (!ring_shape(n, root, cw, ch, a0, a1, r0, r1)) return;
    const float cx = m.x + m.w / 2, cy = m.y + m.h / 2; r0 *= fx; r1 *= fx; const int steps = max(2, (int)((a1 - a0) * 24)); float px = 0, py = 0, qx = 0, qy = 0;
    for (int i = 0; i <= steps; i++) { const float a = a0 + (a1 - a0) * (float)i / (float)steps, s = sine(a), c = -cosine(a), x = cx + s * r1, y = cy + c * r1, u = cx + s * r0, v = cy + c * r0; if (i) { gfx::line(px, py, x, y, 2, color); gfx::line(qx, qy, u, v, 2, color); } if (!i || i == steps) gfx::line(x, y, u, v, 2, color); px = x; py = y; qx = u; qy = v; }
}
static void rings_page(Rect m) {
    const float k = min(2.f, gfx::scale()); const int nw = max(2, min(BW, (int)(m.w * k))), nh = max(2, min(BH, (int)(m.h * k)));
    if (nw != cw || nh != ch) { cw = nw; ch = nh; redraw(); fade = 1; }
    const float fx = m.w / (float)cw, fy = m.h / (float)ch;
    if (fade < 1) { fade = min(1.f, fade + in.dt * 5); repaint = true; gfx::image(buffers[current ^ 1], cw, ch, m, false, versions[current ^ 1]); }
    gfx::image(buffers[current], cw, ch, m, false, versions[current], ease(fade)); const bool mine = over(m); if (mine) hot = find_rings(root, (in.x - m.x) / fx, (in.y - m.y) / fy, cw, ch);
    gfx::clip(m); const float hole = min(m.w, m.h) * .26f; put(fit_name(title_of(root), 14, 600, hole).s, m.x + m.w / 2, m.y + m.h / 2 - 11, 14, 600, TEXT, CENTER, hole); put(human(weight(root)).s, m.x + m.w / 2, m.y + m.h / 2 + 12, 19, 700, WHITE, CENTER);
    if (sel >= 0 && sel != root) arc(sel, m, fx, SUN);
    if (hot >= 0 && hot != root) arc(hot, m, fx, WHITE);
    gfx::unclip(); if (!mine) return;
    const int was = root; zoom(hot); if (hot < 0 || root != was) return;
    if (in.menu) open_file_menu(hot); else if (click) { if (hot == root) { if (nodes[root].parent >= 0) enter(nodes[root].parent); } else if (nodes[hot].kin >= 0) enter(hot); else sel = hot; } else if (hot > 0 && hot != root && !in.down) hovered = hot;
}
