// Окно программы: диски, карта, дерево файлов, советы, копии, рост и стопка на удаление.
#include "space.ui.h"

const char* const APP_TITLE = "SpaceBro";

enum Page { MAP, ADVICE, COPIES, GROWN, PAGES };
enum View { TILES, RINGS, LIST };
static Page page; static View view; static Look look = {false, -1};
static int root, sel = -1, hot = -1;
static bool ready, picking = true, asking, typing, menu, everything;
static Drive disks[12], disk; static int diskCount;
static Scroll scroll[PAGES + 1];
static Str<80> query; static int results[100], resultCount, resultAll; static u64 resultSize;
static Str<160> toast; static float toastTime, toastFull; static bool toastUndo;
static SortBy sortBy = BY_SIZE; static bool sortDown = true, stale = true;

static void say(const char* s, bool undo = false) { toast = Str<160>(s); toastTime = toastFull = undo ? 8.f : 4.f; toastUndo = undo; }
static u32 color_of(int n) { return rgb(look.byAge && nodes[n].type != DIR ? AGE[age_of(nodes[n].day)].color : TYPE[nodes[n].type].color); }

static int pile[20000], pileCount, undo[20000], undoCount; static u64 pileSize;

// ---------- Диски ----------
static bool starts(const char* s, const char* with) { while (*with) if (*s++ != *with++) return false; return true; }
static Drive* drive_of(int n) { Path p; path_of(n, p); for (int i = 0; i < diskCount; i++) if (starts(p.s, disks[i].root.s)) return &disks[i]; return nullptr; }
static const char* title_of(int n) {
    if (n == 0) return disk.name.s;
    if (everything && nodes[n].parent == 0) if (const Drive* d = drive_of(n)) return d->name.s;
    return name_of(n);
}
static void begin_scan(const Drive& d, bool all = false) {
    disk = d; everything = all; picking = ready = menu = false; pileCount = undoCount = 0; pileSize = 0; root = 0; sel = hot = -1; page = MAP; query.clear(); typing = false; opened = 0; close_all();
    Label roots[12]; int n = 0; if (all) for (int i = 0; i < diskCount; i++) roots[n++] = disks[i].root; else roots[n++] = d.root;
    os::scan(roots, n); repaint = true;
}
static void scan_all() { Drive d = {"Все диски", "", 0, 0}; for (int i = 0; i < diskCount; i++) { d.total += disks[i].total; d.used += disks[i].used; } begin_scan(d, true); }
static Drive folder(const char* path) {  // называем папку по имени, а не по всему пути
    Drive d = {path, path, 0, 0}; int from = 0; for (int i = 0; i + 1 < d.root.n; i++) if (d.root.s[i] == '\\') from = i + 1;
    if (d.root.s[from]) d.name = Label(d.root.s + from);
    return d;
}
static void scan_folder() { Label path; if (os::pick_folder(path)) begin_scan(folder(path.s)); }

// ---------- Карта ----------
#ifdef WEB
static const int BW = 1700, BH = 1100;
#else
static const int BW = 2400, BH = 1500;
#endif
static u32 buffers[2][BW * BH], versions[2];
static int current, cw, ch; static float fade = 1; static bool fresh = true;
static Rect board;  // куда положена карта
static u64 byType[TYPES], byAge[AGES]; static int top[10], topCount;

static bool gone(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == 2) return true; return false; }
static void collect(int n) {
    if (nodes[n].type != DIR) {
        byType[nodes[n].type] += nodes[n].size; byAge[age_of(nodes[n].day)] += nodes[n].size;
        int i = topCount < 10 ? topCount++ : 10;
        if (i == 10) { if (nodes[top[9]].size >= nodes[n].size) return; i = 9; }
        for (; i > 0 && nodes[top[i - 1]].size < nodes[n].size; i--) top[i] = top[i - 1];
        top[i] = n; return;
    }
    for (int c = nodes[n].child; c >= 0; c = nodes[c].next) collect(c);
}
static int places[8192];
static u32 place_key(const Tile& t) { return (u32)(t.node * 32 + (t.kind == REST ? 1 + t.group : 0)) * 2654435761u >> 19; }
static void remember() { for (int& v : places) v = -1; for (int i = 0; i < ghostCount; i++) { u32 k = place_key(ghosts[i]); while (places[k] >= 0) k = (k + 1) & 8191; places[k] = i; } }
static int place_of(const Tile& t) {  // где эта же плитка стояла раньше
    for (u32 k = place_key(t); places[k] >= 0; k = (k + 1) & 8191) { const Tile& g = ghosts[places[k]]; if (g.node == t.node && (g.kind == REST) == (t.kind == REST) && g.group == t.group) return places[k]; }
    return -1;
}
// Плитки едут со старых мест на новые. Вход в папку это наезд камеры: её клетка вырастает до всей карты.
static float ease_out(float t) { const float k = 1 - clamp(t, 0.f, 1.f); return 1 - k * k * k; }
static float ripe(const Tile& t) { return fade >= 1 ? 1 : ease_out(fresh ? fade * 1.7f - t.born * .7f : fade); }  // первая раскладка появляется волной
static Rect between(Rect a, Rect b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.w, b.w, t), lerp(a.h, b.h, t)}; }
static Rect moved(Rect r, Rect from, Rect to) { const float kx = to.w / max(1.f, from.w), ky = to.h / max(1.f, from.h); return {to.x + (r.x - from.x) * kx, to.y + (r.y - from.y) * ky, r.w * kx, r.h * ky}; }
static void redraw(int old = -1) {  // old это папка, из которой пришли
    stale = true;
    if (view == RINGS) {
        if (!cw || !ch) return;
        static u32 version; current ^= 1; draw_rings(buffers[current], cw, ch, root, look); versions[current] = ++version; fade = calm ? 1 : 0; repaint = true; return;
    }
    if (view != TILES || board.w < 10) return;
    const Rect all = {0, 0, board.w, board.h}; ghostCount = tileCount; for (int i = 0; i < tileCount; i++) { ghosts[i] = tiles[i]; ghosts[i].r = between(tiles[i].from, tiles[i].r, ripe(tiles[i])); ghosts[i].from = ghosts[i].r; ghosts[i].born = 0; }
    layout_tiles(root, board.w, board.h, look.byAge); fresh = !ghostCount; remember();
    Rect inCell = {}, outCell = {};  // клетка новой папки на старой карте и старой папки на новой
    if (old >= 0 && old != root) { for (int i = 0; i < ghostCount; i++) if (ghosts[i].node == root && ghosts[i].kind != REST) inCell = ghosts[i].r; for (int i = 0; i < tileCount; i++) if (tiles[i].node == old && tiles[i].kind != REST) outCell = tiles[i].r; if (inCell.w <= 0 && outCell.w <= 0) { if (inside(root, old)) inCell = all.inset(min(all.w, all.h) * .2f); else outCell = all.inset(min(all.w, all.h) * .2f); } }
    for (int i = 0; i < tileCount; i++) {
        Tile& t = tiles[i]; const int was = place_of(t); t.born = 0;
        if (was >= 0) { t.from = ghosts[was].r; ghosts[was].born = 1; continue; }  // born 1 у старой плитки: она никуда не делась
        t.born = fresh ? (t.r.x + t.r.y) / (all.w + all.h) : 2;                    // born 2 у новой: проступает из прозрачности
        t.from = inCell.w > 0 ? moved(t.r, all, inCell) : outCell.w > 0 ? moved(t.r, outCell, all) : t.r.inset(min(t.r.w, t.r.h) * .12f);
    }
    for (int i = 0; i < ghostCount; i++) if (ghosts[i].born == 0) ghosts[i].from = inCell.w > 0 ? moved(ghosts[i].r, inCell, all) : outCell.w > 0 ? moved(ghosts[i].r, all, outCell) : ghosts[i].r.inset(min(ghosts[i].r.w, ghosts[i].r.h) * .12f);
    fade = calm ? 1 : 0; repaint = true;
}
static void enter(int n, bool animate) {
    if (nodes[n].type != DIR) n = nodes[n].parent;
    const int old = root; root = n; sel = hot = -1; scroll[MAP] = {}; for (u64& v : byType) v = 0;
    for (u64& v : byAge) v = 0;
    topCount = 0; collect(n); redraw(animate ? old : -1);
}

// ---------- Стопка ----------
static struct { float x, y, t; } fly;  // квадратик летит в стопку
static bool piled(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == 1) return true; return false; }
static void unpile(int i) { nodes[pile[i]].mark = 0; pileSize -= nodes[pile[i]].size; pile[i] = pile[--pileCount]; }
static bool allowed(int n) { if (n <= 0) return false; Path p; path_of(n, p); return !protected_path(p.s); }
static bool add_pile(int n) {
    if (piled(n) || gone(n) || pileCount >= 20000 || !allowed(n)) return false;
    if (nodes[n].type == DIR) for (int i = pileCount - 1; i >= 0; i--) if (inside(pile[i], n)) unpile(i);
    nodes[n].mark = 1; pile[pileCount++] = n; pileSize += nodes[n].size; fly = {in.x, in.y, calm ? 1.f : 0}; return true;
}
static void toggle(int n) {
    if (nodes[n].mark == 1) { for (int i = 0; i < pileCount; i++) if (pile[i] == n) { unpile(i); break; } }
    else if (piled(n)) say("Эта папка уже в стопке целиком");
    else if (!add_pile(n)) say("Это нужно Windows, такое не трогаю");
    redraw();
}
static void clear_pile() { while (pileCount) unpile(pileCount - 1); redraw(); }
static void prune() {  // советы и копии после удаления
    for (int a = 0; a < adviceCount; a++) { Advice& v = advice[a]; int k = 0; v.size = 0; for (int i = 0; i < v.count; i++) { const int n = adviceNodes[v.first + i]; if (!gone(n)) { adviceNodes[v.first + k++] = n; v.size += nodes[n].size; } } v.count = k; }
    for (int c = 0; c < copiesCount; c++) { Copies& v = copies[c]; int k = 0; for (int i = 0; i < v.count; i++) if (!gone(copyNodes[v.first + i])) copyNodes[v.first + k++] = copyNodes[v.first + i]; v.count = k; }
}
static void weigh_disk(int n, bool back) {  // занятое место на диске этого файла
    const u64 s = nodes[n].size; const auto change = [&](u64& used) { if (back) used += s; else used -= min(used, s); };
    if (Drive* d = drive_of(n)) change(d->used);
    if (disk.total) change(disk.used);
}
static void recycle() {
    const int n = pileCount; const char* trouble = os::recycle(pile, n); int back = root; undoCount = 0; u64 size = 0;
    for (int i = 0; i < n; i++) { const int d = pile[i]; if (!os::gone(d)) { nodes[d].mark = 0; continue; } if (inside(back, d)) back = nodes[d].parent; nodes[d].mark = 2; undo[undoCount++] = d; }
    for (int i = 0; i < undoCount; i++) { size += nodes[undo[i]].size; weigh_disk(undo[i], false); detach(undo[i]); }
    pileCount = 0; pileSize = 0; prune(); enter(back, false);
    if (trouble) say(trouble); else say(Str<160>("Освободилось ").add(human(size).s).add(os::demo ? "" : ", файлы лежат в корзине").s, true);
}
static void restore() {
    for (int i = undoCount - 1; i >= 0; i--) { nodes[undo[i]].mark = 0; attach(undo[i]); weigh_disk(undo[i], true); }
    undoCount = 0; find_advice(); if (os::copies_progress() >= 1) os::find_copies();
    enter(root, false); say("Вернул всё на место");
}

// ---------- Строки файлов ----------
static void where(int n, Path& out) { Path p; path_of(nodes[n].parent, p); out.clear(); for (int i = 0; i < p.n; i++) { if (p.s[i] == '\\') { if (p.s[i + 1]) out.add(" › "); } else out.add(p.s[i]); } }
// Строка с путём для советов, копий и поиска. Возвращает true, если щёлкнули мимо кнопки.
static bool row(List& l, int n) {
    const Rect r = {l.r.x, l.y, l.r.w - 12, 47}; l.y += 50; if (!seen(l, r.y, 50)) return false;
    const bool live = over(l.r), lit = live && over(r); if (lit) { gfx::rect(r, 9, CARD); hot = n; }
    const float mid = r.y + r.h / 2, right = r.x + r.w - 44; const u32 ink = piled(n) ? QUIET : TEXT;
    file_icon(nodes[n].type, color_of(n), r.x + 19, mid); put(human(nodes[n].size).s, right, mid - 9, 13, 600, WHITE, RIGHT); put(ago(nodes[n].day).s, right, mid + 9, 11.5f, 500, QUIET, RIGHT);
    Path p; where(n, p); put(title_of(n), r.x + 38, mid - 9, 13.5f, 600, ink, LEFT, right - r.x - 118); put(p.s, r.x + 38, mid + 9, 11.5f, 500, QUIET, LEFT, right - r.x - 140);
    const bool hold = click; if (!live) click = false;
    const bool ticked = check({r.x + r.w - 34, mid - 12, 24, 24}, piled(n)); click = hold; if (ticked) { toggle(n); return false; }
    return live && hit(r) && in.x < r.x + r.w - 42;
}

// Дерево: папки раскрываются на месте, столбцы сортируются щелчком.
static struct { int at, n; float t; bool open; } unfold = {0, 0, 1, true};
static void unfold_row(int i) {
    const int n = lines[i].node, before = lineCount; const bool open = !is_open(n); set_open(n, open); build_lines(root, sortBy, sortDown); stale = false;
    unfold = {i, open ? lineCount - before : before - lineCount, calm ? 1.f : 0, open};
}
static void tree_page(Rect m) {
    if (stale) { build_lines(root, sortBy, sortDown); stale = false; unfold.t = 1; }
    const bool wide = m.w > 660, mid = m.w > 470; const float right = m.x + m.w - 56, dayAt = right - 86, filesAt = dayAt - 116, barAt = filesAt - 206;
    const auto head = [&](SortBy by, const char* s, float x, Align a) {
        const float tw = gfx::width(s, 12, 600); const Rect r = {a == RIGHT ? x - tw - 16 : x - 6, m.y, tw + 24, 26}; const bool on = sortBy == by; put(s, x, m.y + 12, 12, 600, on ? WHITE : over(r) ? TEXT : MUTED, a);
        if (on) { const float ax = a == RIGHT ? x - tw - 9 : x + tw + 10, d = sortDown ? 1.f : -1.f; gfx::line(ax - 3.5f, m.y + 12 - 1.8f * d, ax, m.y + 12 + 1.8f * d, 1.7f, SUN); gfx::line(ax, m.y + 12 + 1.8f * d, ax + 3.5f, m.y + 12 - 1.8f * d, 1.7f, SUN); }
        if (hit(r)) { sortDown = on ? !sortDown : by != BY_NAME; sortBy = by; stale = true; opened = 0; scroll[MAP] = {}; }
    };
    head(BY_NAME, "Имя", m.x + 44, LEFT); if (wide) { put("Доля", barAt, m.y + 12, 12, 600, MUTED); head(BY_FILES, "Файлов", filesAt, RIGHT); } if (mid) head(BY_DAY, "Изменён", dayAt, RIGHT); head(BY_SIZE, "Размер", right, RIGHT);
    gfx::rect({m.x, m.y + 27, m.w - 10, 1}, 0, CARD2);
    List l = begin({m.x, m.y + 30, m.w, m.h - 30}, &scroll[MAP]); const float tall = 34, start = l.y; const u64 whole = nodes[root].size; int flip = -1;
    if (unfold.t < 1) { unfold.t = min(1.f, unfold.t + in.dt * 5.5f); repaint = true; }
    const float gap = min((float)unfold.n * tall, l.r.h) * (1 - ease(unfold.t));  // насколько строки ниже ещё не доехали
    for (int i = max(0, (int)(scroll[MAP].at / tall) - (int)(gap / tall) - 1), shown = 0; i < lineCount; i++) {
        const bool below = i > unfold.at + (unfold.open ? unfold.n : 0), fresh = unfold.open && i > unfold.at && !below;
        const float y = start + (float)i * tall + (below ? unfold.open ? -gap : gap : fresh ? -gap * .5f : 0); if (y > l.r.y + l.r.h) break;
        if (!seen(l, y, tall)) continue;
        const int n = lines[i].node; const Node& f = nodes[n]; const bool dir = f.type == DIR; const Rect r = {l.r.x, y, l.r.w - 12, tall - 2}; const bool lit = over(r) && over(l.r);
        const float a = arrive(shown++, .012f, .26f) * (fresh ? ease(unfold.t) : 1), push = (1 - arrive(shown, .012f, .26f)) * 14, mdl = y + tall / 2 - 1, x = r.x + 6 + (float)min(lines[i].depth, 14) * 18 + push;
        if (n == sel) gfx::rect(r, 8, CARD2); else if (lit) gfx::rect(r, 8, CARD);
        if (lit) hot = n;
        if (dir && f.child >= 0) chevron(x + 5, mdl, glide(key("fold", n), is_open(n) ? 1.f : 0, 18), faint(lit ? WHITE : MUTED, a));
        file_icon(f.type, faint(color_of(n), a), x + 24, mdl); const float limit = (wide ? barAt - 12 : mid ? dayAt - 92 : right - 76) - x - 40; const u32 ink = piled(n) ? QUIET : TEXT;
        put(title_of(n), x + 40, mdl, 13.5f, dir ? 650 : 500, faint(ink, a), LEFT, max(30.f, limit));
        if (wide) { const float part = share(f.size, whole); gfx::rect({barAt, mdl - 2.5f, 90, 5}, 2.5f, faint(rgb(0x2b3038), a)); if (part > .004f) gfx::rect({barAt, mdl - 2.5f, max(5.f, 90 * part * a), 5}, 2.5f, dir ? SUN : color_of(n)); put(part < .005f ? "< 1%" : Label().add((i64)(part * 100 + .5f)).add("%").s, barAt + 98, mdl, 12, 500, faint(MUTED, a)); if (dir) put(Label().add((i64)f.files).s, filesAt, mdl, 12.5f, 500, faint(MUTED, a), RIGHT); }
        if (mid) put(ago(f.day).s, dayAt, mdl, 12.5f, 500, faint(MUTED, a), RIGHT);
        put(human(f.size).s, right, mdl, 13, 600, faint(WHITE, a), RIGHT);
        const bool hold = click; if (!over(l.r)) click = false;
        const bool ticked = check({r.x + r.w - 32, mdl - 11, 22, 22}, piled(n)); click = hold; if (ticked) { toggle(n); stale = false; }
        else if (lit && click && in.x < r.x + r.w - 40) { sel = n; if (dir) flip = i; }
    }
    if (in.key == KEY_UP || in.key == KEY_DOWN || in.key == KEY_ENTER) {
        int at = -1; for (int i = 0; i < lineCount; i++) if (lines[i].node == sel) at = i;
        if (in.key == KEY_ENTER) { if (at >= 0 && nodes[sel].type == DIR) flip = at; }
        else if (lineCount) { at = clamp(at + (in.key == KEY_DOWN ? 1 : -1), 0, lineCount - 1); sel = lines[at].node; const float y = (float)at * tall; scroll[MAP].to = clamp(scroll[MAP].to, y + tall - l.r.h, y); }
    }
    l.y = start + (float)lineCount * tall; end(l); if (flip >= 0) unfold_row(flip);
}

// ---------- Крошки и поиск ----------
static void crumbs(float x, float y, float end) {
    int path[40], n = 0, go = -1; for (int p = root; p >= 0 && n < 40; p = nodes[p].parent) path[n++] = p;
    float all = 0; int from = n; for (int i = 0; i < n; i++) { const float t = min(190.f, gfx::width(title_of(path[i]), 15, 700)) + 30; if (all + t > end - x && i) break; all += t; from = i + 1; }
    for (int i = from - 1; i >= 0; i--) {
        const char* s = title_of(path[i]); const float tw = min(190.f, gfx::width(s, 15, i ? 600 : 700)); const Rect r = {x - 7, y - 15, tw + 14, 30};
        if (i && over(r)) gfx::rect(r, 8, CARD);
        put(s, x, y, 15, i ? 600 : 700, i ? (over(r) ? WHITE : MUTED) : WHITE, LEFT, tw + 3); if (i && hit(r)) go = path[i];
        x += tw + 13; if (i) { chevron(x, y, 0, QUIET); x += 13; }
    }
    if (go >= 0) enter(go, true);
}
static void search() {
    static char want[90]; lower(query.s, want, sizeof want); resultCount = resultAll = 0; resultSize = 0; scroll[PAGES] = {}; opened = 0;
    if (query.n < 2) return;
    for (int n = 1; n < count; n++) {
        if (!nodes[n].size || !has_letters(name_of(n), want) || gone(n)) continue;
        resultAll++; if (nodes[n].type != DIR) resultSize += nodes[n].size;
        int i = resultCount < 100 ? resultCount++ : 100; if (i == 100) { if (nodes[results[99]].size >= nodes[n].size) continue; i = 99; }
        for (; i > 0 && nodes[results[i - 1]].size < nodes[n].size; i--) results[i] = results[i - 1];
        results[i] = n;
    }
}
static void search_box(Rect r) {
    gfx::rect(r, 9, typing ? CARD2 : over(r) ? CARD : DARK); const float mid = r.y + r.h / 2; gfx::stroke({r.x + 11, mid - 6.5f, 11, 11}, 5.5f, 1.7f, MUTED); gfx::line(r.x + 20, mid + 3, r.x + 24, mid + 7, 1.8f, MUTED);
    if (query.n) { put(query.s, r.x + 32, mid - .5f, 13.5f, 500, WHITE, LEFT, r.w - 60); const Rect x = {r.x + r.w - 27, r.y + 4, 24, r.h - 8}; cross(x.x + 12, mid, 4, over(x) ? WHITE : MUTED); if (hit(x)) { query.clear(); typing = false; search(); return; } }
    else put("Найти файл", r.x + 32, mid - .5f, 13.5f, 500, QUIET);
    if (typing) { const float at = r.x + 33 + min(r.w - 62, query.n ? gfx::width(query.s, 13.5f, 500) : 0); gfx::rect({at, mid - 8, 1.5f, 16}, 0, SUN); }
    if (click) typing = over(r);
    if (typing) { bool fresh = false; if (in.typed[0]) { query.add(in.typed); fresh = true; } if (in.key == KEY_BACK && query.n) { query.pop(); fresh = true; } if (fresh) search(); }
}

// ---------- Боковая панель и меню дисков ----------
static u64 advice_total() { u64 s = 0; for (int i = 0; i < adviceCount; i++) if (advice[i].safe) s += advice[i].size; return s; }
static u64 copies_total() { u64 s = 0; for (int i = 0; i < copiesCount; i++) if (copies[i].count > 1) s += copies[i].size * (u64)(copies[i].count - 1); return s; }
static u64 grown_total() { u64 s = 0; for (int i = 0; i < grownCount; i++) s += (u64)grown[i].delta; return s; }
static const char* const TITLE[PAGES] = {"Карта", "Что убрать", "Копии", "Что выросло"};
static u64 total_of(int p) { return p == ADVICE ? advice_total() : p == COPIES ? copies_total() : p == GROWN ? grown_total() : 0; }
static void open_page(Page p) { if (page != p || query.n) opened = 0; page = p; query.clear(); typing = false; sel = hot = -1; if (p == COPIES && os::demo) os::find_copies(); if (p == MAP) enter(root, false); }
static void open_menu() { menu = true; diskCount = os::drives(disks, 12); }

static void icon(int kind, float x, float y, u32 c) {
    if (kind == MAP) { gfx::rect({x, y, 9, 11}, 2, c); gfx::rect({x + 11, y, 6, 6}, 2, c); gfx::rect({x + 11, y + 8, 6, 9}, 2, c); gfx::rect({x, y + 13, 9, 4}, 1.5f, c); }
    if (kind == ADVICE) { gfx::rect({x + 1, y + 2.5f, 15, 2.2f}, 1, c); gfx::rect({x + 6, y, 5, 2.2f}, 1, c); gfx::stroke({x + 2.5f, y + 6, 12, 11}, 2.5f, 1.8f, c); gfx::line(x + 6.7f, y + 9, x + 6.7f, y + 14, 1.6f, c); gfx::line(x + 10.3f, y + 9, x + 10.3f, y + 14, 1.6f, c); }
    if (kind == COPIES) { gfx::stroke({x, y, 12, 12}, 3, 1.8f, c); gfx::rect({x + 5, y + 5, 12, 12}, 3, c); }
    if (kind == GROWN) { gfx::rect({x, y + 11, 4.4f, 6}, 1.5f, c); gfx::rect({x + 6.3f, y + 6, 4.4f, 11}, 1.5f, c); gfx::rect({x + 12.6f, y, 4.4f, 17}, 1.5f, c); }
}
static float gauge(float part) { return glide(key("gauge"), part * 100, 8) / 100; }
static u64 pile_shown() { const float mb = (float)(pileSize >> 20), v = glide(key("pile"), mb, 12); return v == mb ? pileSize : (u64)v << 20; }  // число добегает до точного
static void sidebar(float wide) {
    gfx::rect({0, 0, wide, h}, 0, PANEL); const float x = 20, box = wide - 40;
    const Rect head = {9, 11, wide - 18, 74}; const u64 used = disk.total ? disk.used : nodes[0].size; const float part = gauge(share(used, disk.total));
    gfx::rect(head, 12, blend(CARD, CARD2, glide(key("disk"), over(head) || menu ? 1.f : 0)));
    put(disk.name.s, x, 32, 16, 700, WHITE, LEFT, box - 20); chevron(wide - 26, 32, glide(key("menu"), menu ? -1.f : 1.f), TEXT);
    if (disk.total) { put(Label(human(used).s).add(" из ").add(human(disk.total).s).s, x, 52, 12.5f, 500, MUTED, LEFT, box); gfx::rect({x, 67, box, 6}, 3, rgb(0x343a44)); gfx::rect({x, 67, max(6.f, box * min(1.f, part)), 6}, 3, part > .9f ? BAD : SUN); } else put(human(used).s, x, 54, 13, 500, MUTED);
    if (hit(head)) open_menu();
    const float first = 100, step = 43; if (!query.n) gfx::rect({9, first + glide(key("nav"), (float)page * step, 20), wide - 18, 39}, 10, CARD2);
    for (int p = 0; p < PAGES; p++) {
        const float y = first + (float)p * step; const Rect r = {9, y, wide - 18, 39}; const bool on = p == page && !query.n; if (!on && over(r)) gfx::rect(r, 10, CARD);
        icon(p, x, y + 11, on ? SUN : MUTED); put(TITLE[p], x + 29, y + 19, 14, 600, on ? WHITE : TEXT);
        if (const u64 t = total_of(p)) put(human(t).s, wide - 20, y + 19, 12, 600, p == GROWN ? WARN : GOOD, RIGHT);
        if (hit(r)) open_page((Page)p);
    }
    put("SpaceBro 2.0, разработано Siafu", x, h - 20, 11.5f, 500, QUIET);
    const float t = glide(key("card"), pileCount ? 1.f : 0, 14); if (t < .02f) return;
    const Rect r = {9, h - 162 + (1 - t) * 40, wide - 18, 122}; gfx::rect(r, 13, faint(CARD, t)); if (!pileCount) return;
    put("В стопке", r.x + 13, r.y + 20, 13, 600, faint(MUTED, t)); put(Label().add((i64)pileCount).s, r.x + r.w - 13, r.y + 20, 13, 600, faint(MUTED, t), RIGHT); put(human(pile_shown()).s, r.x + 13, r.y + 47, 23, 700, faint(WHITE, t));
    if (t < .9f) return;
    if (button({r.x + 11, r.y + 76, r.w - 60, 35}, "В корзину", 1)) asking = true;
    const Rect c = {r.x + r.w - 43, r.y + 76, 33, 35}; if (button(c, "")) clear_pile();
    cross(c.x + c.w / 2, c.y + c.h / 2, 5, TEXT);
}
static void phone_bars(float navY) {
    gfx::rect({0, navY, w, h - navY}, 0, PANEL); const float cell = w / (float)PAGES; gfx::rect({glide(key("tab"), (float)page * cell, 20) + cell / 2 - 24, navY + 4, 48, 27}, 13, CARD2);
    for (int p = 0; p < PAGES; p++) { const Rect r = {cell * (float)p, navY, cell, h - navY}; const bool on = p == page; icon(p, r.x + cell / 2 - 8.5f, navY + 9, on ? SUN : MUTED); put(TITLE[p], r.x + cell / 2, navY + 42, 11.5f, 600, on ? WHITE : MUTED, CENTER, cell - 2); if (hit(r)) open_page((Page)p); }
    const float t = glide(key("bar"), pileCount ? 1.f : 0, 14); if (!pileCount) return;
    const Rect r = {8, navY - 54 + (1 - t) * 30, w - 16, 48}; gfx::rect(r, 12, faint(CARD2, t)); put(human(pile_shown()).s, r.x + 14, r.y + 23, 17, 700, WHITE); if (button({r.x + r.w - 118, r.y + 7, 110, 34}, "В корзину", 1)) asking = true; if (button({r.x + r.w - 200, r.y + 7, 76, 34}, "Сброс")) clear_pile();
}
static void drive_card(Rect r, const Drive& d, bool now, float t) {
    const float part = share(d.used, d.total), mid = r.y + r.h / 2; const bool lit = over(r), low = r.h < 50; gfx::rect(r, 12, faint(blend(now ? CARD2 : CARD, rgb(0x363d48), glide(key(d.root.s, (int)r.w), lit ? 1.f : 0, 18)), t));
    drive_icon(r.x + 26, mid, d.usb, faint(now ? SUN : TEXT, t)); put(d.name.s, r.x + 50, low ? mid : mid - 12, 15, 700, faint(WHITE, t));
    const Label left = Label("свободно ").add(human(d.total - min(d.total, d.used)).s); put(left.s, r.x + r.w - 16, low ? mid : mid - 12, 12.5f, 600, faint(part > .9f ? WARN : MUTED, t), RIGHT);
    const float nx = r.x + 58 + gfx::width(d.name.s, 15, 700); put(d.note.s, nx, low ? mid : mid - 11.5f, 12.5f, 500, faint(QUIET, t), LEFT, max(10.f, r.x + r.w - 26 - gfx::width(left.s, 12.5f, 600) - nx));
    if (!low) { gfx::rect({r.x + 50, mid + 7, r.w - 66, 6}, 3, faint(rgb(0x39404b), t)); gfx::rect({r.x + 50, mid + 7, max(6.f, (r.w - 66) * part * t), 6}, 3, faint(part > .9f ? BAD : SUN, t)); }
}
static void disk_menu() {
    const int extra = (diskCount > 1) + (os::demo ? 0 : 2); const float x = phone ? 8.f : 9, y = phone ? 48.f : 90, box = min(360.f, w - 16), each = clamp((h - y - 40 - (float)extra * 40) / (float)max(1, diskCount), 38.f, 64.f), tall = 14 + (float)diskCount * each + (float)extra * 40;
    static float t; static bool was; if (!was) t = 0; was = true; t = calm ? 1 : min(1.f, t + in.dt * 6); if (t < 1) repaint = true;
    const float k = ease(t); const Rect r = {x, y - (1 - k) * 10, box, tall * (.6f + .4f * k)}; gfx::rect({r.x - 6, r.y - 2, r.w + 12, r.h + 12}, 20, rgba(0x000000, .28f * k)); gfx::rect(r, 15, faint(PANEL, k)); gfx::stroke(r, 15, 1, faint(rgb(0x3a414c), k)); gfx::clip(r);
    float at = r.y + 7; int act = -1; const Drive* here = everything ? root > 0 ? drive_of(root) : nullptr : nullptr;
    for (int i = 0; i < diskCount; i++, at += each) { const Rect c = {r.x + 7, at, box - 14, each - 5}; drive_card(c, disks[i], everything ? here == &disks[i] : disks[i].root == disk.root, k); if (hit(c)) act = i; }
    const auto line = [&](const char* s, int id, bool on) { const Rect c = {r.x + 7, at, box - 14, 37}; if (over(c)) gfx::rect(c, 9, CARD); put(s, c.x + 18, c.y + 18, 13.5f, 600, on ? SUN : TEXT); if (hit(c)) act = id; at += 40; };
    if (diskCount > 1) line("Все диски сразу", 100, everything && !root);
    if (!os::demo) { line("Выбрать папку", 101, false); line("Проверить заново", 102, false); }
    gfx::unclip(); const bool out = (click && !over(r)) || in.key == KEY_ESC; if (act < 0 && !out) return;
    menu = was = false; repaint = true; if (act < 0) return;
    if (act == 101) scan_folder(); else if (act == 102) begin_scan(Drive(disk), everything);
    else if (act == 100) { if (everything) { page = MAP; enter(0, true); } else scan_all(); }
    else if (everything) { for (int c = nodes[0].child; c >= 0; c = nodes[c].next) if (starts(name_of(c), disks[act].root.s)) { page = MAP; enter(root == 0 ? c : root == c ? 0 : c, true); break; } }  // уже посчитан, открываем сразу
    else if (!(disks[act].root == disk.root)) begin_scan(Drive(disks[act]));
}

// ---------- Страница карты ----------
static float details_height(int n, bool chosen) { int pw = 0, ph = 0; u32 v = 0; return chosen && nodes[n].type != DIR && os::preview(n, pw, ph, v) ? 262.f : 138.f; }
static void details(Rect r, int n, bool chosen) {
    gfx::rect(r, 13, CARD); const float x = r.x + 14, box = r.w - 28; float y = r.y + 21; int pw = 0, ph = 0; u32 version = 0;
    if (chosen && nodes[n].type != DIR && r.h > 200) if (const u32* px = os::preview(n, pw, ph, version)) { const float k = min(1.f, min(box / (float)pw, 112 / (float)ph)), tw = (float)pw * k, th = (float)ph * k; gfx::image(px, pw, ph, {r.x + (r.w - tw) / 2, r.y + 12 + (112 - th) / 2, tw, th}, true, version); y += 122; }
    file_icon(nodes[n].type, color_of(n), x + 9, y); put(title_of(n), x + 28, y, 14.5f, 700, WHITE, LEFT, box - 28); y += 29;
    const Label size = human(nodes[n].size); put(size.s, x, y, 23, 700, WHITE); const float part = share(nodes[n].size, nodes[root].size); put(part < .005f ? "< 1%" : Label().add((i64)(part * 100 + .5f)).add("%").s, x + gfx::width(size.s, 23, 700) + 10, y + 3, 13, 600, MUTED); y += 25;
    if (nodes[n].type == DIR) put(Label("файлов: ").add((i64)nodes[n].files).s, x, y, 12.5f, 500, MUTED); else put(Label(TYPE[nodes[n].type].title).add(", ").add(ago(nodes[n].day).s).s, x, y, 12.5f, 500, MUTED, LEFT, box);
    y += 18; const bool mine = n > 0; Path p;
    if (os::demo) { if (button({x - 2, y, box + 4, 34}, piled(n) ? "Убрать из стопки" : "В стопку", 0, mine)) toggle(n); }
    else { if (button({x - 2, y, box / 2 - 1, 34}, "Показать")) { path_of(n, p); os::show(p.s); } if (button({x + box / 2 + 3, y, box / 2 - 1, 34}, piled(n) ? "Убрать" : "В стопку", 0, mine)) toggle(n); }
}
static float legend(Rect r, bool strip) {
    const TypeInfo* info = look.byAge ? AGE : TYPE; const u64* sums = look.byAge ? byAge : byType; int order[TYPES], n = 0;
    for (int t = look.byAge ? 0 : 1; t < (look.byAge ? AGES : (int)TYPES); t++) if (sums[t]) { int i = n++; if (!look.byAge) for (; i > 0 && sums[order[i - 1]] < sums[t]; i--) order[i] = order[i - 1]; order[i] = t; }
    float x = r.x, y = r.y;
    for (int i = 0; i < n; i++) {
        const int t = order[i]; const bool off = look.focus >= 0 && look.focus != t; const u32 c = off ? rgba(info[t].color, .35f) : rgb(info[t].color); Rect cell;
        if (strip) { const float tw = gfx::width(info[t].title, 12.5f, 600) + 30; if (x + tw > r.x + r.w) break; cell = {x - 4, y, tw, 26}; gfx::rect({x + 2, y + 8, 10, 10}, 3, c); put(info[t].title, x + 17, y + 12.5f, 12.5f, 600, off ? QUIET : TEXT); x += tw; }
        else { if (y + 26 > h - 8) break; cell = {x - 8, y - 3, r.w + 16, 31}; if (over(cell)) gfx::rect(cell, 8, CARD); gfx::rect({x, y + 3, 11, 11}, 3, c); put(info[t].title, x + 19, y + 8, 13, 600, off ? QUIET : TEXT); put(human(sums[t]).s, x + r.w, y + 8, 12.5f, 500, MUTED, RIGHT); gfx::rect({x, y + 20, r.w, 4}, 2, rgb(0x2b3038)); gfx::rect({x, y + 20, max(4.f, glide(key(info[t].title, 7), share(sums[t], nodes[root].size) * r.w, 9)), 4}, 2, c); y += 33; }
        if (hit(cell)) { look.focus = look.focus == t ? -1 : t; redraw(); }
    }
    return y;
}
static void hover_card(int n) {
    Path p; where(n, p); const Label size = human(nodes[n].size); const float tw = clamp(max(max(gfx::width(title_of(n), 13, 600), gfx::width(p.s, 11.5f, 500)), gfx::width(size.s, 13, 700) + 90), 90.f, 320.f) + 48; const bool under = in.y < 110;
    const Rect r = {clamp(in.x + 14, 4.f, w - tw - 6), under ? in.y + 20 : in.y - 78, tw, 66}; gfx::rect(r, 11, rgb(0x0d0f12)); file_icon(nodes[n].type, color_of(n), r.x + 20, r.y + 18);
    put(title_of(n), r.x + 36, r.y + 17, 13, 600, WHITE, LEFT, tw - 46); put(p.s, r.x + 36, r.y + 33, 11.5f, 500, QUIET, LEFT, tw - 46); put(size.s, r.x + 36, r.y + 50, 13, 700, SUN); put(ago(nodes[n].day).s, r.x + tw - 12, r.y + 50, 12, 500, MUTED, RIGHT);
}
static void arc(int n, Rect m, float fx, u32 color) {
    float a0, a1, r0, r1; ring_shape(n, root, cw, ch, a0, a1, r0, r1); const float cx = m.x + m.w / 2, cy = m.y + m.h / 2; r0 *= fx; r1 *= fx; const int steps = max(2, (int)((a1 - a0) * 24));
    float px = 0, py = 0, qx = 0, qy = 0;
    for (int i = 0; i <= steps; i++) { const float a = a0 + (a1 - a0) * (float)i / (float)steps, s = sine(a), c = -cosine(a), x = cx + s * r1, y = cy + c * r1, u = cx + s * r0, v = cy + c * r0; if (i) { gfx::line(px, py, x, y, 2, color); gfx::line(qx, qy, u, v, 2, color); } if (!i || i == steps) gfx::line(x, y, u, v, 2, color); px = x; py = y; qx = u; qy = v; }
}
static Label short_name(const char* name, float size, int weight, float box) {  // не влезло: значок и так говорит о типе, поэтому первым уходит расширение
    Label full(name); if (gfx::width(name, size, weight) <= box) return full;
    int dot = -1; for (int i = 1; full.s[i]; i++) if (full.s[i] == '.') dot = i;
    if (dot > 0) full.s[dot] = 0;
    return full;
}
static int cut_name(const char* name, float size, int weight, float box) {  // где перенести длинное имя: после пробела, черты или дефиса
    Str<200> head; int at = 0;
    for (int i = 0; name[i];) { int j = i + 1; while (((u8)name[j] & 0xc0) == 0x80) j++; for (int k = i; k < j; k++) head.add(name[k]); if (gfx::width(head.s, size, weight) > box) return at; if (name[i] == ' ' || name[i] == '_' || name[i] == '-') at = j; i = j; }
    return 0;
}
static u32 shade(u32 c, float k) { return blend(rgb(0x181b20), c, k); }
static void draw_tile(const Tile& t, Rect r, float a, bool lit) {
    if (r.w < 2 || r.h < 2 || a <= .01f || r.x > board.w || r.y > board.h || r.x + r.w < 0 || r.y + r.h < 0) return;
    r.x += board.x; r.y += board.y; const Node& n = nodes[t.node]; const float round = min(t.depth ? 7.f : 11, min(r.w, r.h) * .28f), right = r.x + r.w; const bool dir = t.kind != SINGLE, inPile = t.kind != REST && piled(t.node), off = look.focus >= 0 && (t.kind == SINGLE ? (look.byAge ? age_of(n.day) : (int)n.type) != look.focus : t.kind == FOLD ? !t.mix[look.focus] : t.kind == REST && t.group > 1 && t.group - (look.byAge ? 20 : 1) != look.focus);
    if (off) a *= .28f;
    if (t.kind == OPEN) {
        static const int LAYER[] = {0x1d2127, 0x282d35, 0x323841, 0x3b424c}; gfx::rect(r, round, faint(lit ? blend(rgb(LAYER[t.depth]), rgb(0x46505d), .45f) : rgb(LAYER[t.depth]), a));
        const float y = r.y + (t.depth ? 13.5f : 16.5f), big = t.depth ? 12.5f : 13.5f; const Label size = human(t.size); const float sw = r.w > 150 ? gfx::width(size.s, 12, 600) + 12 : 0;
        if (r.h > 24 && r.w > 60) { folder_icon(r.x + (t.depth ? 15.f : 18), y, a); put(title_of(t.node), r.x + (t.depth ? 28.f : 32), y, big, 700, faint(WHITE, a), LEFT, max(10.f, r.w - (t.depth ? 34.f : 40) - sw)); if (sw > 0) put(size.s, right - 10, y, 12, 600, faint(MUTED, a), RIGHT); }
        return;
    }
    const u32 c = t.kind == SINGLE ? color_of(t.node) : t.kind == FOLD ? rgb(0x8b95a5) : t.group > 1 ? rgb(t.group < 20 ? TYPE[t.group - 1].color : AGE[t.group - 20].color) : rgb(0x6b7480); const float k = t.kind == SINGLE ? .34f : t.kind == FOLD ? .28f : .15f;
    gfx::rect(r, round, faint(shade(c, inPile ? .12f : lit ? k + .12f : k), a));
    if (inPile && r.w > 26 && r.h > 26) { const float x = right - 14, y = r.y + 14; gfx::rect({x - 8, y - 8, 16, 16}, 5, faint(SUN, a)); gfx::line(x - 4, y, x - 1.2f, y + 3.2f, 1.9f, rgba(0x191304, a)); gfx::line(x - 1.2f, y + 3.2f, x + 4, y - 3.2f, 1.9f, rgba(0x191304, a)); }
    const int bunch = t.kind == REST ? t.group : 0; const Type kin = bunch > 1 && bunch < 20 ? (Type)(bunch - 1) : n.type;  // мелочь одного типа
    const Label size = human(t.size); Label under = size, name(t.kind == REST ? "ещё " : title_of(t.node));
    if (t.kind == REST) { name.add((i64)t.more); { const int d = t.more % 100, e = t.more % 10, form = d > 10 && d < 20 ? 2 : e == 1 ? 0 : e > 1 && e < 5 ? 1 : 2; static const char* const WORDS[] = {" файл", " файла", " файлов", " папка", " папки", " папок"}; Label whole = name; whole.add(WORDS[form + (bunch == 1 ? 3 : 0)]); if (gfx::width(whole.s, 13, 650) <= r.w - (r.h >= 88 ? 20.f : 52)) name = whole; } if (bunch > 1 && r.w > 150) { under = Label(bunch < 20 ? TYPE[bunch - 1].title : AGE[bunch - 20].title).add(", ").add(size.s); } }
    const u32 ink = faint(inPile ? MUTED : WHITE, a), low = faint(inPile ? QUIET : blend(c, WHITE, .45f), a); const bool tall = r.w >= 66 && r.h >= 88, line = r.w >= 92 && r.h >= 25; const float bar = t.kind == FOLD && r.w > 40 && (tall ? r.h >= 104 : r.h >= 62) ? 5.f : 0;
    const auto dots = [&](float x, float y) { for (int i = 0; i < 3; i++) gfx::rect({x - 6 + (float)i * 4.6f, y - 1.5f, 3, 3}, 1.5f, faint(MUTED, a)); };
    const auto sign = [&](float x, float y) { if (t.kind == REST && (!bunch || bunch >= 20)) dots(x, y); else file_icon(bunch ? kin : dir ? DIR : n.type, faint(c, a), x, y, false); };
    const auto chip = [&](float x, float y) {  // цветной квадрат со значком
        if (t.kind == REST && bunch != 1) { gfx::rect({x - 13, y - 13, 26, 26}, 8, faint(bunch ? shade(c, .34f) : CARD2, a)); sign(x, y); } else if (dir) { gfx::rect({x - 12, y - 9.5f, 11, 7}, 2.4f, faint(rgb(0xd9a92f), a)); gfx::rect({x - 12, y - 6.5f, 24, 16}, 3.4f, faint(SUN, a)); }
        else { gfx::rect({x - 13, y - 13, 26, 26}, 8, faint(inPile ? shade(c, .4f) : c, a)); file_icon(n.type, rgba(0x14171b, a), x, y, false); }
    };
    if (tall) {
        chip(r.x + 23, r.y + 23); const float box = r.w - 18; float y = r.y + 51; const int cut = r.h >= (bar > 0 ? 122.f : 106.f) ? cut_name(name.s, 13, 650, box) : 0;
        if (cut > 0) { Label head = name; head.s[cut] = 0; put(head.s, r.x + 10, y, 13, 650, ink); y += 16; put(name.s + cut, r.x + 10, y, 13, 650, ink, LEFT, box); }
        else put(short_name(name.s, 13, 650, box).s, r.x + 10, y, 13, 650, ink, LEFT, box);
        put(under.s, r.x + 10, y + 17, 12, 600, low, LEFT, box);
    } else if (r.w >= 104 && r.h >= 46) { chip(r.x + 23, r.y + r.h / 2 - (bar > 0 ? 6.f : 0)); const float y = r.y + r.h / 2 - (bar > 0 ? 14.f : 8); const float box = max(8.f, r.w - (inPile ? 70.f : 50)); put(short_name(name.s, 13, 650, box).s, r.x + 43, y, 13, 650, ink, LEFT, box); put(under.s, r.x + 43, y + 17, 12, 600, low, LEFT, r.w - 50); }
    else if (line) { sign(r.x + 16, r.y + r.h / 2); const float sw = r.w > 150 ? gfx::width(size.s, 11.5f, 600) + 8 : 0; put(short_name(name.s, 12, 600, r.w - 36 - sw).s, r.x + 29, r.y + r.h / 2 - .5f, 12, 600, ink, LEFT, r.w - 36 - sw); if (sw > 0) put(size.s, right - 9, r.y + r.h / 2 - .5f, 11.5f, 600, low, RIGHT); }
    else if (r.w >= 50 && r.h >= 46) { sign(r.x + r.w / 2, r.y + r.h / 2 - (bar > 0 ? 14.f : 8)); put(short_name(name.s, 11.5f, 600, r.w - 8).s, r.x + r.w / 2, r.y + r.h / 2 + (bar > 0 ? 5.f : 11), 11.5f, 600, ink, CENTER, r.w - 8); }
    else if (r.w >= 16 && r.h >= 16) sign(r.x + r.w / 2, r.y + r.h / 2);
    if (bar > 0) {  // из чего состоит закрытая папка
        const float box = r.w - 20, y = r.y + r.h - 13; float x = r.x + 10; const TypeInfo* info = look.byAge ? AGE : TYPE; for (int i = 0; i < (look.byAge ? AGES : (int)TYPES); i++) if (t.mix[i]) { const float part = box * (float)t.mix[i] / 100; if (part > 2) gfx::rect({x, y, part - 1.5f, bar}, 2, faint(rgb(info[i].color), a)); x += part; }
    }
}
static void outline(const Tile& t, u32 c) { const Rect r = {board.x + t.r.x, board.y + t.r.y, t.r.w, t.r.h}; gfx::stroke(r, min(t.depth ? 7.f : 11, min(r.w, r.h) * .28f), 2, c); }
static void tiles_page(Rect m) {
    if (size_of(m.w - board.w) > .5f || size_of(m.h - board.h) > .5f) { board = m; const bool first = !tileCount; redraw(); if (!first) fade = 1; }  // окно тянут мышью: без движения
    board = m; if (fade < 1) { fade = min(1.f, fade + in.dt * (fresh ? 1.7f : 2.6f)); repaint = true; }
    gfx::clip(m); const int at = over(m) && fade > .6f ? find_tile(in.x - m.x, in.y - m.y) : -1; const float t = ease_out(fade);
    if (fade < 1) for (int i = 0; i < ghostCount; i++) if (ghosts[i].born == 0) draw_tile(ghosts[i], between(ghosts[i].r, ghosts[i].from, t), 1 - t * 1.5f, false);
    for (int i = 0; i < tileCount; i++) { const Tile& c = tiles[i]; const float k = ripe(c); draw_tile(c, k < 1 ? between(c.from, c.r, k) : c.r, k < 1 && (fresh || c.born > 1) ? k : 1, i == at); }
    if (sel >= 0 && fade >= 1) for (int i = 0; i < tileCount; i++) if (tiles[i].node == sel && tiles[i].kind != REST) outline(tiles[i], SUN);
    if (at >= 0) outline(tiles[at], rgba(0xffffff, .85f));
    gfx::unclip(); if (at < 0) return;
    const Tile hit_ = tiles[at]; if (hit_.kind != REST) hot = hit_.node;
    if (hit(m)) {
        if (hit_.kind == SINGLE) sel = hit_.node;
        else if (hit_.node != root) enter(hit_.node, true);
        else { view = LIST; opened = 0; stale = true; }  // мелочь самой папки удобнее смотреть списком
    } else if (hit_.kind != OPEN && hit_.kind != REST) hover_card(hit_.node);
}
static void rings_page(Rect m) {
    const float k = min(2.f, gfx::scale()); const int nw = max(2, min(BW, (int)(m.w * k))), nh = max(2, min(BH, (int)(m.h * k)));
    if (nw != cw || nh != ch) { cw = nw; ch = nh; redraw(); fade = 1; }
    const float fx = m.w / (float)cw, fy = m.h / (float)ch;
    if (fade < 1) { fade = min(1.f, fade + in.dt * 5); repaint = true; gfx::image(buffers[current ^ 1], cw, ch, m, false, versions[current ^ 1]); }
    gfx::image(buffers[current], cw, ch, m, false, versions[current], ease(fade));
    if (over(m)) hot = find_rings(root, (in.x - m.x) / fx, (in.y - m.y) / fy, cw, ch);
    gfx::clip(m); int go = -1; put(title_of(root), m.x + m.w / 2, m.y + m.h / 2 - 11, 14, 600, TEXT, CENTER, min(m.w, m.h) * .25f); put(human(nodes[root].size).s, m.x + m.w / 2, m.y + m.h / 2 + 12, 19, 700, WHITE, CENTER);
    if (sel >= 0 && nodes[sel].w > 0 && sel != root) arc(sel, m, fx, SUN);
    if (hot >= 0 && hot != root) arc(hot, m, fx, WHITE);
    if (hit(m) && hot >= 0) { if (hot == root) go = nodes[root].parent; else if (nodes[hot].type == DIR) go = hot; else sel = hot; }
    gfx::unclip(); if (go >= 0) enter(go, true); else if (over(m) && hot > 0 && hot != root) hover_card(hot);
}
static const char* const VIEWS[] = {"Карта", "Кольца", "Список"}; static const char* const MODES[] = {"Тип", "Давность"};
static void map_page(Rect a, bool panel) {
    float right = a.x + a.w - 14, y = a.y; const int wasView = view, wasMode = look.byAge;
    if (phone) {
        const Rect d = {a.x + 8, y + 5, 40, 34}; if (button(d, "")) open_menu();
        drive_icon(d.x + 15, d.y + 17, false, TEXT); chevron(d.x + 32, d.y + 17, 1, MUTED); crumbs(a.x + 60, y + 22, right); y += 44; view = (View)segments(a.x + 8, y, VIEWS, 3, view, false); look.byAge = segments(right + 6, y, MODES, 2, look.byAge, true); y += 40;
    } else { look.byAge = segments(right, y + 12, MODES, 2, look.byAge, true); right -= segments_width(MODES, 2) + 8; view = (View)segments(right, y + 12, VIEWS, 3, view, true); right -= segments_width(VIEWS, 3) + 8; const float sw = clamp(right - a.x - 330, 130.f, 220.f); search_box({right - sw, y + 12, sw, 32}); right -= sw + 12; crumbs(a.x + 16, y + 28, right); y += 56; }
    if (wasView != view || wasMode != look.byAge) { look.focus = -1; if (wasView != view) { opened = 0; tileCount = 0; cw = 0; } enter(root, false); }
    const float side = panel ? 246.f : 0, foot = panel ? 0 : phone ? (sel >= 0 ? 66.f : 32.f) : 34; const Rect m = {a.x + 10, y, a.w - side - 20 - (panel ? 6 : 0), a.y + a.h - y - foot - 10};
    if (view == LIST) tree_page(m); else if (view == RINGS) rings_page(m); else tiles_page(m);
    if (panel) {
        const Rect r = {a.x + a.w - side - 10, y, side, a.y + a.h - y - 10}; const int n = sel >= 0 && (hot < 0 || view == LIST) ? sel : hot >= 0 ? hot : root; const float tall = glide(key("details"), details_height(n, n == sel), 16); details({r.x, r.y, side, tall}, n, n == sel);
        float t = legend({r.x + 12, r.y + tall + 18, side - 24, 0}, false) + 10; if (topCount && t + 60 < r.y + r.h) put("Самое тяжёлое", r.x + 12, t + 7, 13.5f, 700, WHITE); t += 24;
        for (int i = 0; i < topCount && t + 24 < r.y + r.h; i++, t += 27) { const Rect line = {r.x + 4, t - 4, side - 8, 26}; if (over(line)) gfx::rect(line, 7, CARD); const Label size = human(nodes[top[i]].size); const float sw = gfx::width(size.s, 12.5f, 600); file_icon(nodes[top[i]].type, color_of(top[i]), r.x + 20, t + 9); put(title_of(top[i]), r.x + 36, t + 8, 12.5f, 500, sel == top[i] ? SUN : TEXT, LEFT, side - sw - 58); put(size.s, r.x + side - 12, t + 8, 12.5f, 600, MUTED, RIGHT); if (hit(line)) sel = top[i]; }
    } else if (phone && sel >= 0) { const Rect r = {8, m.y + m.h + 8, w - 16, 58}; gfx::rect(r, 12, CARD); file_icon(nodes[sel].type, color_of(sel), r.x + 22, r.y + 29); put(title_of(sel), r.x + 40, r.y + 20, 14, 700, WHITE, LEFT, r.w - 172); put(Label(human(nodes[sel].size)).add(", ").add(ago(nodes[sel].day).s).s, r.x + 40, r.y + 40, 12.5f, 500, MUTED, LEFT, r.w - 172); if (button({r.x + r.w - 122, r.y + 11, 112, 36}, piled(sel) ? "Из стопки" : "В стопку")) toggle(sel); }
    else legend({a.x + 14, m.y + m.h + 6, a.w - 28, 26}, true);
}

// ---------- Советы, копии, рост ----------
static float heading(Rect a, const char* title, const char* text) { put(title, a.x + 18, a.y + 28, phone ? 20.f : 22.f, 700, WHITE, LEFT, a.w - 30); return wrap(text, a.x + 18, a.y + 56, min(620.f, a.w - 36), 13.5f, MUTED, 3) + 6; }
static int openAdvice = -1;
static void advice_page(Rect a) {
    const float y = heading(a, "Что убрать", "Системные папки сюда не попадают. Сначала всё идёт в стопку, потом в корзину."); List l = begin({a.x + 10, y, a.w - 14, a.y + a.h - y - 6}, &scroll[ADVICE]); int shown = 0;
    for (int i = 0; i < adviceCount; i++) {
        const Advice& v = advice[i]; if (!v.count) continue; int marked = 0; for (int k = 0; k < v.count; k++) marked += piled(adviceNodes[v.first + k]); const bool all = marked == v.count;
        const float tall = phone ? 146.f : 92.f; const Rect r = {l.r.x + (1 - arrive(shown++)) * 26, l.y, l.r.w - 12, tall}; l.y += tall + 8;
        if (seen(l, r.y, tall)) {
            const bool can = over(l.r); gfx::rect(r, 13, blend(CARD, CARD2, glide(key("advice", i), can && over(r) ? 1.f : 0))); chevron(r.x + 20, r.y + 23, glide(key("why", i), openAdvice == i ? 1.f : 0), MUTED);
            put(v.title, r.x + 34, r.y + 22, 15.5f, 700, WHITE); if (!phone) put(v.safe ? "можно смело" : "сначала глянь", r.x + 46 + gfx::width(v.title, 15.5f, 700), r.y + 22, 12.5f, 600, v.safe ? GOOD : WARN);
            put(human(v.size).s, r.x + r.w - 16, r.y + 22, 17, 700, phone ? (v.safe ? GOOD : WARN) : WHITE, RIGHT); wrap(v.why, r.x + 34, r.y + 46, r.w - (phone ? 50 : 210), 13, MUTED, phone ? 3 : 2);
            const Rect b = {r.x + r.w - 134, r.y + tall - 46, 120, 34}; if (button(b, all ? "Из стопки" : "В стопку", all ? 0 : 1) && can) { for (int k = 0; k < v.count; k++) { const int n = adviceNodes[v.first + k]; if (all) { if (nodes[n].mark == 1) for (int q = 0; q < pileCount; q++) if (pile[q] == n) { unpile(q); break; } } else add_pile(n); } redraw(); }
            else if (can && hit(r)) openAdvice = openAdvice == i ? -1 : i;
        }
        const float open = glide(key("open", i), openAdvice == i ? 1.f : 0, 12); if (open <= .01f) continue;
        const float from = l.y, part = (float)min(v.count, 60) * 50 * open; const Rect zone = {l.r.x, max(l.r.y, from), l.r.w, max(0.f, min(l.r.y + l.r.h, from + part) - max(l.r.y, from))};
        gfx::clip(zone); const Input keep = in; const bool hold = click; if (!over(zone)) { in.x = in.y = -1000; click = false; }
        for (int k = 0; k < min(v.count, 60); k++) row(l, adviceNodes[v.first + k]);
        gfx::unclip(); in = keep; click = hold; l.y = from + part + 6;
    }
    end(l); if (!shown) note({a.x, y, a.w, a.h - y}, "Тут чисто", "Лишнего не нашлось");
}
static void copies_page(Rect a) {
    const float done = os::copies_progress(); Label sum = human(copies_total()); const float y = heading(a, "Копии", done >= 1 ? Str<200>("Лишние копии занимают ").add(sum.s).add(". Сравнил содержимое целиком, а не имена.").s : "Найду одинаковые файлы от 1 МБ, даже если они называются по-разному."); const Rect body = {a.x + 10, y, a.w - 14, a.y + a.h - y - 6};
    if (done < 0) { if (button({a.x + 18, y + 6, 160, 38}, "Найти копии", 1)) os::find_copies(); return; }
    if (done < 1) { put(Label("Сравниваю, ").add((i64)(done * 100)).add("%").s, a.x + 18, y + 14, 15, 600, WHITE); const float box = min(420.f, a.w - 36); gfx::rect({a.x + 18, y + 32, box, 8}, 4, rgb(0x2b3038)); gfx::rect({a.x + 18, y + 32, max(8.f, glide(key("compare"), box * done, 6)), 8}, 4, SUN); return; }
    List l = begin(body, &scroll[COPIES]); int shown = 0;
    for (int i = 0; i < copiesCount; i++) {
        const Copies& c = copies[i]; if (c.count < 2) continue; const Rect r = {l.r.x + (1 - arrive(shown++)) * 26, l.y, l.r.w - 12, 42}; l.y += 46; int left = 0; for (int k = 0; k < c.count; k++) left += !piled(copyNodes[c.first + k]);
        if (seen(l, r.y, 42)) { put(Label().add((i64)c.count).add(" × ").add(human(c.size).s).s, r.x + 10, r.y + 22, 15.5f, 700, WHITE); const bool one = left <= 1; if (button({r.x + r.w - 154, r.y + 4, 146, 33}, one ? "Оставляю одну" : "Оставить одну", 0, !one) && over(l.r)) { int stay = 0; for (int k = 1; k < c.count; k++) if (nodes[copyNodes[c.first + k]].day < nodes[copyNodes[c.first + stay]].day) stay = k; for (int k = 0; k < c.count; k++) if (k != stay) add_pile(copyNodes[c.first + k]); redraw(); } }
        for (int k = 0; k < min(c.count, 12); k++) { const int n = copyNodes[c.first + k]; const bool was = piled(n); row(l, n); if (!was && nodes[n].mark == 1 && left <= 1) { toggle(n); say("Последнюю копию не трогаю"); } }
        l.y += 10;
    }
    end(l); if (!shown) note(body, "Копий нет", "Все большие файлы разные");
}
static void grown_page(Rect a) {
    const bool first = !grownSince; const float y = heading(a, "Что выросло", first ? "Запомнил размеры папок. Загляни через неделю, покажу, какие выросли." : Str<200>("С прошлой проверки, это было ").add(ago(grownSince).s).add(". Показываю папку, где место ушло на самом деле.").s); const Rect body = {a.x + 10, y, a.w - 14, a.y + a.h - y - 6};
    if (!grownCount) { note(body, first ? "Это первая проверка" : "Ничего не выросло", first ? "Сравнивать пока не с чем" : "Папки остались почти такими же"); return; }
    List l = begin(body, &scroll[GROWN]); int go = -1;
    for (int i = 0; i < grownCount; i++) {
        const int n = grown[i].node; if (gone(n)) continue; const float t = arrive(i); const Rect r = {l.r.x + (1 - t) * 26, l.y, l.r.w - 12, 72}; l.y += 80; if (!seen(l, r.y, 72)) continue;
        const bool lit = over(r) && over(l.r); gfx::rect(r, 13, blend(CARD, CARD2, glide(key("grown", i), lit ? 1.f : 0))); Path p; where(n, p); file_icon(nodes[n].type, SUN, r.x + 24, r.y + 24); put(title_of(n), r.x + 42, r.y + 22, 15, 700, WHITE, LEFT, r.w - 180); put(p.s, r.x + 42, r.y + 42, 12, 500, QUIET, LEFT, r.w - 190);
        put(Label("+").add(human((u64)grown[i].delta).s).s, r.x + r.w - 16, r.y + 22, 17, 700, WARN, RIGHT); put(Label("сейчас ").add(human(nodes[n].size).s).s, r.x + r.w - 16, r.y + 42, 12, 500, MUTED, RIGHT);
        const float all = r.w - 58, fresh = min(1.f, share((u64)grown[i].delta, max((u64)1, nodes[n].size))); gfx::rect({r.x + 42, r.y + 57, all, 5}, 2.5f, rgb(0x3a424e)); gfx::rect({r.x + 42 + all * (1 - fresh * t), r.y + 57, all * fresh * t, 5}, 2.5f, WARN);
        if (lit && hit(r)) go = n;
    }
    end(l); if (go >= 0) { page = MAP; opened = 0; enter(go, false); }
}
static void find_page(Rect a) {
    search_box({a.x + 14, a.y + 12, min(360.f, a.w - 28), 34}); if (!query.n) return;
    put(query.n < 2 ? "Ещё буква" : resultAll ? Label("Нашлось: ").add((i64)resultAll).add(", ").add(human(resultSize).s).s : "Ничего не нашлось", a.x + 18, a.y + 68, 13.5f, 600, MUTED);
    List l = begin({a.x + 10, a.y + 86, a.w - 14, a.h - 92}, &scroll[PAGES]); int go = -1; for (int i = 0; i < resultCount; i++) if (!gone(results[i]) && row(l, results[i])) go = results[i]; end(l);
    if (go >= 0) { query.clear(); typing = false; page = MAP; opened = 0; if (view == LIST) view = TILES; enter(nodes[go].type == DIR ? go : nodes[go].parent, false); if (nodes[go].type != DIR) sel = go; }
}

// ---------- Начало, ожидание, вопросы ----------
static void bro(float x, float y, float size, float g) {  // папка в тёмных очках, g: очки садятся на место
    const float k = size / 256, drop = -(1 - g) * 90; const auto box = [&](float bx, float by, float bw, float bh, float round, u32 c) { gfx::rect({x + bx * k, y + by * k, bw * k, bh * k}, round * k, c); };
    box(16, 40, 94, 90, 22, rgb(0xd8961a)); box(16, 62, 224, 80, 22, rgb(0xd8961a)); box(38, 76, 180, 60, 12, rgb(0xfff1cf)); box(12, 92, 232, 142, 27, rgb(0xffd96e)); box(12, 100, 232, 134, 27, rgb(0xffc83d));
    const u32 dark = rgba(0x14171b, clamp(g * 1.6f, 0.f, 1.f)), shine = rgba(0xffffff, clamp(g * 1.6f, 0.f, 1.f) * .9f); box(12, 120 + drop, 232, 12, 1, dark);
    for (int i = 0; i < 2; i++) { const float at = i ? 137.f : 34; box(at, 120 + drop, 86, 62, 27, dark); box(at, 120 + drop, 86, 26, 3, dark); gfx::line(x + (at + 26) * k, y + (160 + drop) * k, x + (at + 44) * k, y + (138 + drop) * k, 9 * k, shine); }
    static const float SMILE[][2] = {{108, 201}, {120, 206}, {133, 206}, {146, 201}, {157, 193}}; for (int i = 0; i < 4; i++) gfx::line(x + SMILE[i][0] * k, y + SMILE[i][1] * k, x + SMILE[i + 1][0] * k, y + SMILE[i + 1][1] * k, 9 * k, rgb(0x8a5606));
}
static void start_page() {
    const float box = min(620.f, w - 32), x = (w - box) / 2, each = clamp((h - 210) / (float)max(1, diskCount), 48.f, 84.f); float y = max(44.f, h * .5f - 74 - (float)diskCount * each / 2);
    const float t = arrive(); if (h > 330 + (float)diskCount * each) { y += 50; bro(x - 5, y - 122, 96, arrive(3, .16f, .5f)); }
    put("Space", x, y - (1 - t) * 10, 32, 700, faint(WHITE, t)); put("Bro", x + gfx::width("Space", 32, 700), y - (1 - t) * 10, 32, 700, faint(SUN, t)); y = wrap("Покажу, куда делось место. Выбери диск или папку, без спроса ничего не удалю.", x, y + 34, box, 14, MUTED, 2) + 10;
    for (int i = 0; i < diskCount; i++, y += each) { const float k = arrive(i + 1, .07f, .4f); const Rect r = {x + (1 - k) * 34, y, box, each - 8}; drive_card(r, disks[i], false, k); if (hit(r)) { begin_scan(Drive(disks[i])); return; } }
    float bx = x; if (diskCount > 1) { if (button({bx, y + 6, 170, 38}, "Все диски сразу", 1)) { scan_all(); return; } bx += 180; }
    if (!os::demo && button({bx, y + 6, 150, 38}, "Выбрать папку")) scan_folder(); else if (count && ready && button({bx + 160, y + 6, 90, 38}, "Назад")) picking = false;
    put("SpaceBro 2.0, разработано Siafu", x + box, y + (phone ? 62.f : 25.f), 12, 500, QUIET, RIGHT);
}
static void wait_page() {  // диск заполняется цветными клетками, пока считаем
    static float shown, clock; const u64 bytes = os::seen_bytes(); const float part = disk.used ? min(.99f, share(bytes, disk.used)) : 0; clock += in.dt; shown = part < shown ? part : lerp(shown, part, min(1.f, in.dt * 5)); repaint = true;
    const int across = phone ? 10 : 16, rows = 5; const float cell = 26, left = (w - (float)across * cell) / 2, up = h / 2 - 128;
    for (int i = 0; i < across * rows; i++) {
        const float at = (float)i / (float)(across * rows), lit = disk.used ? clamp((shown - at) * (float)(across * rows) + 1, 0.f, 1.f) : .5f + .5f * sine(clock * 4 - (float)i * .35f), beat = lit > 0 && lit < 1 ? .55f + .45f * sine(clock * 9) : 1;
        const float s = 9 + 2.5f * lit; const float cx = left + ((float)(i % across) + .5f) * cell, cy = up + ((float)(i / across) + .5f) * cell; gfx::rect({cx - s, cy - s, s * 2, s * 2}, 5, blend(CARD, rgb(TYPE[1 + (i * 7 + i / across * 3) % 9].color), lit * max(.15f, beat)));
    }
    put(human(bytes).s, w / 2, h / 2 + 42, 36, 700, WHITE, CENTER); put(Label("Файлов и папок: ").add((i64)count).s, w / 2, h / 2 + 76, 14.5f, 500, MUTED, CENTER);
    if (button({w / 2 - 55, h / 2 + 100, 110, 36}, "Отмена") || in.key == KEY_ESC) { os::stop(); picking = true; opened = 0; }
}
static void ask() {
    static float t; static bool was; if (!was) t = 0; was = true; t = calm ? 1 : min(1.f, t + in.dt * 6); if (t < 1) repaint = true;
    const float k = ease(t); gfx::rect({0, 0, w, h}, 0, rgba(0x0a0c0e, .72f * k)); const int rows = min(pileCount, 5); const float box = min(440.f, w - 24), tall = 172 + (float)rows * 27; const Rect r = {(w - box) / 2, (h - tall) / 2 + (1 - k) * 22, box, tall}; gfx::rect(r, 16, faint(CARD, k)); gfx::stroke(r, 16, 1, faint(rgb(0x3a414c), k));
    put(Label("Убрать ").add(human(pileSize).s).add("?").s, r.x + 22, r.y + 32, 21, 700, faint(WHITE, k)); put(os::demo ? "Это пример, настоящих файлов тут нет." : "Всё уйдёт в корзину Windows, оттуда можно вернуть.", r.x + 22, r.y + 60, 13.5f, 500, faint(MUTED, k), LEFT, box - 44);
    for (int i = 0; i < rows; i++) { const float y = r.y + 92 + (float)i * 27; file_icon(nodes[pile[i]].type, color_of(pile[i]), r.x + 31, y); put(title_of(pile[i]), r.x + 48, y, 13, 600, faint(TEXT, k), LEFT, box - 176); put(human(nodes[pile[i]].size).s, r.x + box - 22, y, 13, 600, faint(MUTED, k), RIGHT); }
    if (pileCount > rows) put(Label("и ещё ").add((i64)(pileCount - rows)).s, r.x + 22, r.y + tall - 38, 13, 500, QUIET);
    const bool yes = button({r.x + box - 146, r.y + tall - 56, 126, 38}, "В корзину", 1), no = button({r.x + box - 248, r.y + tall - 56, 94, 38}, "Отмена");
    if (yes) { asking = was = false; recycle(); } else if (no || in.key == KEY_ESC || (click && !over(r))) asking = was = false;
}
static void show_toast(float bottom) {
    if (toastTime <= 0) return;
    toastTime -= in.dt; repaint = true; const float t = calm ? 1 : ease(min((toastFull - toastTime) * 5, toastTime * 5)), room = toastUndo && undoCount ? (os::demo ? 96.f : 150.f) : 0, tw = min(w - 24, gfx::width(toast.s, 13.5f, 600) + 36 + room); const Rect r = {(w - tw) / 2, bottom - 54 + (1 - t) * 40, tw, 42}; gfx::rect(r, 12, faint(rgb(0xf1f3f6), t)); put(toast.s, r.x + 18, r.y + 20.5f, 13.5f, 600, faint(rgb(0x191c21), t), LEFT, tw - 30 - room);
    if (room > 0) { const Rect b = {r.x + tw - room + 4, r.y + 5, room - 10, 32}; gfx::rect(b, 8, faint(over(b) ? rgb(0x3a414c) : CARD, t)); put(os::demo ? "Вернуть" : "Открыть корзину", b.x + b.w / 2, b.y + 15.5f, 13, 600, faint(WHITE, t), CENTER); if (hit(b)) { click = false; if (os::demo) restore(); else os::open_bin(); } }
}
static void show_fly(float tx, float ty) {
    if (fly.t >= 1) return;
    fly.t = min(1.f, fly.t + in.dt * 2.8f); repaint = true; const float t = ease(fly.t), s = 9 - 4 * t; if (fly.x < 0) return;
    gfx::rect({lerp(fly.x, tx, t) - s, lerp(fly.y, ty, t) - 60 * t * (1 - t) - s, s * 2, s * 2}, 4, SUN);
}

void app_init() {
    lazy = true; fly.t = 1; const char* path = os::start_path(); diskCount = os::drives(disks, 12);
    if (!path) return;
    Drive d = folder(path); for (int i = 0; i < diskCount; i++) if (disks[i].root == d.root) d = disks[i];
    begin_scan(d);
}

void app_frame(const Input& now, float width, float height) {
    in = now; w = width; h = height; phone = w < 820; gfx::scrolls(false); opened += in.dt;
    if (in.pressed) { pressX = in.x; pressY = lastY = in.y; dragging = false; }
    if (in.down && size_of(in.y - pressY) > 7) dragging = true;
    click = in.released && !dragging && size_of(in.x - pressX) < 8;
    if (now.pressed || now.released || now.key || now.typed[0] || now.wheel != 0) repaint = true;  // то, что изменил щелчок, видно со следующего кадра
    if (picking) { start_page(); return; }
    if (os::scanning()) { ready = false; wait_page(); return; }
    if (!count) { picking = true; repaint = true; return; }
    if (!ready) {
        ready = true; look.focus = -1; for (Scroll& s : scroll) s = {}; cw = ch = tileCount = 0; opened = 0; enter(0, false);
        if (count >= MAX_NODES - 1) say("Файлов больше трёх миллионов, показал не все"); else if (os::denied()) say(Label("Без прав администратора не видно папок: ").add((i64)os::denied()).s);
    }
    hot = -1; const Input whole = in; const bool pressed = click, wasAsking = asking, wasMenu = menu, modal = asking || menu; const float side = phone ? 0 : 212, nav = phone ? 58.f : 0; const Rect toastAt = {(w - 520) / 2, h - nav - 60, 520, 50};
    if (modal) { in.x = in.y = -1000; in.key = 0; in.wheel = 0; click = false; } else if (toastTime > 0 && toastUndo && toastAt.has(in.x, in.y)) click = false;
    if (!modal) {
        if (in.key == KEY_FIND && !phone) { typing = true; if (page != MAP) { page = MAP; enter(root, false); } }
        if (in.key == KEY_ESC) { if (query.n || typing) { query.clear(); typing = false; } else sel = -1; }
        if (in.key == KEY_BACK && !typing && page == MAP && nodes[root].parent >= 0) enter(nodes[root].parent, true);
        if (in.key == KEY_DEL && !typing && sel > 0) toggle(sel);
        if (in.key == KEY_F5 && !os::demo && os::copies_progress() != 0) { const float p = os::copies_progress(); if (p < 0 || p >= 1) { begin_scan(Drive(disk), everything); return; } }
    }
    const Rect a = {side, 0, w - side, h - nav - (phone && pileCount ? 58.f : 0)};
    if (query.n && page == MAP) find_page(a); else if (page == MAP) map_page(a, w >= 960); else if (page == ADVICE) advice_page(a); else if (page == COPIES) copies_page(a); else grown_page(a);
    if (const float t = arrive(0, 0, .22f); t < 1) gfx::rect({side, 0, w - side, h}, 0, faint(BACK, 1 - t));  // страница проступает
    if (phone) phone_bars(h - nav); else sidebar(side);
    show_fly(60, phone ? h - nav - 30 : h - 112);
    in = whole; click = pressed;
    if (wasAsking) ask(); else if (wasMenu) disk_menu(); else if (asking || menu) repaint = true;
    show_toast(h - nav); lastY = in.y;
}
