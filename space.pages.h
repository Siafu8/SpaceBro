// Списки: файлы деревом, поиск, советы, копии и рост. Подключает только space.cpp.
#pragma once
#include "space.tiles.h"

static void where(int n, Path& out) { Path p; path_of(nodes[n].parent, p); out.clear(); for (int i = 0; i < p.n; i++) { if (p.s[i] == '\\') { if (p.s[i + 1]) out.add(" › "); } else out.add(p.s[i]); } }
// Строка с путём для советов, копий и поиска. Возвращает true, если щёлкнули мимо галочки.
static bool row(List& l, int n, const char* note_ = nullptr) {
    const Rect r = {l.r.x, l.y, l.r.w - 14, 47}; l.y += 50; if (!seen(l, r.y, 50)) return false;
    const bool lit = over(r); if (lit) { gfx::rect(r, 9, CARD); hot = n; }
    const float mid = r.y + r.h / 2, right = r.x + r.w - 14; const bool mine = piled(n); const u32 ink = mine ? QUIET : TEXT; const Label size = human(nodes[n].size); const Str<300> late = note_ ? Str<300>(note_) : Str<300>(ago(nodes[n].day).s);
    const bool ticked = check({r.x + 12, mid - 11, 22, 22}, mine ? 2 : 0); file_icon(nodes[n].type, color_of(n), r.x + 54, mid); put(size.s, right, mid - 9, 13, 600, WHITE, RIGHT); put(late.s, right, mid + 9, 11.5f, 500, QUIET, RIGHT);
    Path p; where(n, p); put(title_of(n), r.x + 73, mid - 9, 13.5f, 600, ink, LEFT, max(20.f, right - r.x - 90 - gfx::width(size.s, 13, 600))); put(p.s, r.x + 73, mid + 9, 11.5f, 500, QUIET, LEFT, max(20.f, right - r.x - 90 - gfx::width(late.s, 11.5f, 500)));
    if (ticked) { toggle(n); return false; }
    if (lit && in.menu) { open_file_menu(n); return false; }
    return hit(r) && in.x > r.x + 42;
}

// ---------- Дерево файлов ----------
static struct { int at, n; float t; bool open; } opening = {0, 0, 1, true};
static void open_row(int i) {
    const int n = lines[i].node, before = lineCount; const bool open = !is_open(n); set_open(n, open); { os::Guard g; build_lines(root, sortBy, sortDown); } stale = false;
    opening = {i, open ? lineCount - before : before - lineCount, calm ? 1.f : 0, open};
}
static void tree_page(Rect m) {
    if (stale) { os::Guard g; build_lines(root, sortBy, sortDown); stale = false; opening.t = 1; }
    const bool wide = m.w > 660, mid = m.w > 470; const float right = m.x + m.w - 26, dayAt = right - 86, filesAt = dayAt - 116, barAt = filesAt - 206;
    const auto head = [&](SortBy by, const char* s, float x, Align a) {
        const float tw = gfx::width(s, 12, 600); const Rect r = {a == RIGHT ? x - tw - 16 : x - 6, m.y, tw + 24, 26}; const bool on = sortBy == by; put(s, x, m.y + 12, 12, 600, on ? WHITE : over(r) ? TEXT : MUTED, a);
        if (on) { const float ax = a == RIGHT ? x - tw - 9 : x + tw + 10, d = sortDown ? 1.f : -1.f; gfx::line(ax - 3.5f, m.y + 12 - 1.8f * d, ax, m.y + 12 + 1.8f * d, 1.7f, SUN); gfx::line(ax, m.y + 12 + 1.8f * d, ax + 3.5f, m.y + 12 - 1.8f * d, 1.7f, SUN); }
        if (hit(r)) { sortDown = on ? !sortDown : by != BY_NAME; sortBy = by; stale = true; opened = 0; scroll[MAP] = {}; }
    };
    head(BY_NAME, T("Имя"), m.x + 82, LEFT); if (wide) { put(T("Доля"), barAt, m.y + 12, 12, 600, MUTED); head(BY_FILES, T("Файлов"), filesAt, RIGHT); } if (mid) head(BY_DAY, T("Изменён"), dayAt, RIGHT); head(BY_SIZE, T("Размер"), right, RIGHT);
    gfx::rect({m.x, m.y + 27, m.w - 10, 1}, 0, CARD2);
    List l = begin({m.x, m.y + 30, m.w, m.h - 30}, &scroll[MAP]); const float tall = 34, start = l.y; const u64 all = weight(root); int flip = -1, go = -1;
    if (opening.t < 1) { opening.t = min(1.f, opening.t + in.dt * 5.5f); repaint = true; }
    const float gap = min((float)opening.n * tall, l.r.h) * (1 - ease(opening.t));  // насколько строки ниже ещё не доехали
    for (int i = max(0, (int)(scroll[MAP].at / tall) - (int)(gap / tall) - 1), shown = 0; i < lineCount; i++) {
        const bool below = i > opening.at + (opening.open ? opening.n : 0), born = opening.open && i > opening.at && !below;
        const float y = start + (float)i * tall + (below ? opening.open ? -gap : gap : born ? -gap * .5f : 0); if (y > l.r.y + l.r.h) break;
        if (!seen(l, y, tall)) continue;
        const int n = lines[i].node; const Node& f = nodes[n]; const bool dir = f.kin >= 0; const Rect r = {l.r.x, y, l.r.w - 12, tall - 2}; const bool lit = over(r); const u64 size = weight(n);
        const float a = arrive(shown++, .012f, .26f) * (born ? ease(opening.t) : 1), push = (1 - arrive(shown, .012f, .26f)) * 14, mdl = y + tall / 2 - 1, x = r.x + 42 + (float)min(lines[i].depth, 14) * 18 + push;
        if (n == sel) gfx::rect(r, 8, CARD2); else if (lit) gfx::rect(r, 8, CARD);
        if (lit) hot = n;
        const bool ticked = check({r.x + 11, mdl - 10, 20, 20}, piled(n) ? 2 : 0);
        if (dir && f.child >= 0) chevron(x + 5, mdl, glide(key("fold", n), is_open(n) ? 1.f : 0, 18), faint(lit ? WHITE : MUTED, a));
        file_icon(f.type, faint(color_of(n), a), x + 24, mdl); const float limit = (wide ? barAt - 12 : mid ? dayAt - 92 : right - 76) - x - 40; const u32 ink = piled(n) ? QUIET : TEXT;
        put(title_of(n), x + 40, mdl, 13.5f, dir ? 650 : 500, faint(ink, a), LEFT, max(30.f, limit));
        if (wide) { const float part = share(size, all); gfx::rect({barAt, mdl - 2.5f, 90, 5}, 2.5f, faint(TRACK, a)); if (part > .004f) gfx::rect({barAt, mdl - 2.5f, max(5.f, 90 * min(1.f, part) * a), 5}, 2.5f, dir ? SUN : color_of(n)); put(percent(part).s, barAt + 98, mdl, 12, 500, faint(MUTED, a)); if (dir) put(grouped(files_in(n)).s, filesAt, mdl, 12.5f, 500, faint(MUTED, a), RIGHT); }
        if (mid) put(ago(f.day).s, dayAt, mdl, 12.5f, 500, faint(MUTED, a), RIGHT);
        put(human(size).s, right, mdl, 13, 600, faint(WHITE, a), RIGHT);
        if (ticked) { toggle(n); stale = false; } else if (lit && in.menu) open_file_menu(n);
        else if (hit(r) && in.x > r.x + 38) { sel = n; if (in.twice && dir) go = n; else if (dir) flip = i; }
    }
    if (in.key == KEY_UP || in.key == KEY_DOWN || in.key == KEY_ENTER || in.key == KEY_LEFT || in.key == KEY_RIGHT || in.key == KEY_SPACE) {
        int at = -1; for (int i = 0; i < lineCount; i++) if (lines[i].node == sel) at = i;
        const bool dir = at >= 0 && nodes[sel].kin >= 0;
        if (in.key == KEY_ENTER) { if (dir) go = sel; } else if (in.key == KEY_SPACE) { if (dir) flip = at; } else if (in.key == KEY_RIGHT || in.key == KEY_LEFT) { if (dir && is_open(sel) != (in.key == KEY_RIGHT)) flip = at; else if (at >= 0 && in.key == KEY_LEFT && nodes[sel].parent != root) sel = nodes[sel].parent; }
        else if (lineCount) { at = clamp(at + (in.key == KEY_DOWN ? 1 : -1), 0, lineCount - 1); sel = lines[at].node; const float y = (float)at * tall; scroll[MAP].to = clamp(scroll[MAP].to, y + tall - l.r.h, y); }
    }
    l.y = start + (float)lineCount * tall; end(l); if (!lineCount) note({m.x, m.y + 30, m.w, m.h - 30}, T("Тут пусто"), T("В этой папке нет файлов"));
    if (go >= 0) enter(go); else if (flip >= 0) open_row(flip);
}

// ---------- Поиск ----------
static void start_search() { want = parse_filter(query.s); resultCount = resultAll = 0; resultSize = 0; scroll[PAGES] = {}; opened = 0; searchAt = query.n && !want.empty() ? 1 : -1; repaint = true; }
static void search_on() {  // порциями, чтобы буквы печатались без задержки
    if (searchAt < 0) return;
    const int stop = min(count, searchAt + 220000);
    for (; searchAt < stop; searchAt++) {
        const int n = searchAt; if (!nodes[n].size || nodes[n].mark == GONE || !passes(n, want) || (nodes[n].parent >= 0 && gone(nodes[n].parent))) continue;
        resultAll++; if (nodes[n].kin < 0) resultSize += nodes[n].size;
        int i = resultCount < 200 ? resultCount++ : 200; if (i == 200) { if (nodes[results[199]].size >= nodes[n].size) continue; i = 199; }
        for (; i > 0 && nodes[results[i - 1]].size < nodes[n].size; i--) results[i] = results[i - 1];
        results[i] = n;
    }
    if (searchAt >= count) searchAt = -1; else repaint = true;
}
static void filter_by_query() { const Str<160> text = query; const Filter f = want; query.clear(); typing = false; if (view == RINGS) view = TILES; if (!f.empty()) apply_filter(f, text.s); }
static void search_box(Rect r) {
    gfx::rect(r, 9, typing ? CARD2 : over(r) ? CARD : DARK); const float mid = r.y + r.h / 2; glyph(SEARCH, r.x + 17, mid, MUTED); if (over(r)) gfx::cursor(BEAM);
    if (query.n) {
        const float tw = gfx::width(query.s, 13.5f, 500), box = r.w - 62; gfx::clip({r.x + 30, r.y, box + 4, r.h}); put(query.s, r.x + 32 - max(0.f, tw - box), mid - .5f, 13.5f, 500, WHITE); gfx::unclip();
        const Rect x = {r.x + r.w - 27, r.y + 4, 24, r.h - 8}; cross(x.x + 12, mid, 4, over(x) ? WHITE : MUTED); if (hit(x)) { query.clear(); typing = false; start_search(); return; }
    } else put(T("Найти файл"), r.x + 32, mid - .5f, 13.5f, 500, QUIET, LEFT, r.w - 40);
    if (typing) { const float at = r.x + 33 + min(r.w - 62, query.n ? gfx::width(query.s, 13.5f, 500) : 0); gfx::rect({at, mid - 8, 1.5f, 16}, 0, SUN); }
    if (click) typing = over(r);
    if (!typing) return;
    bool changed = false; if (in.typed[0]) { query.add(in.typed); changed = true; } if (in.key == KEY_BACK && query.n) { query.pop(); changed = true; }
    if (changed) start_search();
    if (in.key == KEY_ENTER && query.n && !want.empty()) { in.key = 0; filter_by_query(); }
}
static void find_page(Rect a) {
    search_on(); if (!query.n) return;
    const float x = a.x + 18, y = a.y + 66; Label sum = !want.empty() ? resultAll ? Label(T("Нашлось")).add(": ").add(grouped(resultAll).s).add(", ").add(human(resultSize).s) : Label(T(searchAt >= 0 ? "Ищу…" : "Ничего не нашлось")) : Label(T("Напиши имя или условие"));
    const char* show = T("Показать на карте"); const float bw = button_width(show); put(sum.s, x, y + 2, 15, 700, WHITE, LEFT, max(40.f, a.w - bw - 50)); if (resultAll && button({a.x + a.w - bw - 16, y - 16, bw, 34}, show, 1)) { filter_by_query(); return; }
    put(T("Понимаю: *.mp4, >1гб, <3мес, >2года, -музыка. Слова можно сочетать."), x, y + 27, 12.5f, 500, QUIET, LEFT, a.w - 36);
    List l = begin({a.x + 10, y + 46, a.w - 14, a.y + a.h - y - 52}, &scroll[PAGES]); int go = -1; for (int i = 0; i < resultCount; i++) if (row(l, results[i])) go = results[i]; end(l);
    if (go >= 0) reveal(go);
}

// ---------- Советы ----------
static float heading(Rect a, const char* title, const char* text) { put(title, a.x + 18, a.y + 30, 22, 700, WHITE, LEFT, a.w - 30); return wrap(text, a.x + 18, a.y + 58, min(640.f, a.w - 36), 13.5f, MUTED, 3) + 6; }
static bool not_ready(Rect a, const char* title) {  // страницы с выводами ждут конца проверки
    if (!os::scanning()) return false;
    heading(a, title, T("Ещё считаю. Как закончу, тут всё появится само.")); const float part = disk.used ? min(.99f, share(nodes[0].size, disk.used)) : 0; if (part > 0) meter({a.x + 18, a.y + 92, min(420.f, a.w - 36), 8}, part, SUN);
    return true;
}
static int openAdvice = -1;
static int marked(const Advice& v, u64* size = nullptr) { int k = 0; u64 s = 0; for (int i = 0; i < v.count; i++) { const int n = adviceNodes[v.first + i]; if (piled(n)) { k++; s += nodes[n].size; } } if (size) *size = s; return k; }
static void mark_advice(const Advice& v, bool on) { for (int k = 0; k < v.count; k++) { const int n = adviceNodes[v.first + k]; if (on) add_pile(n, false); else if (nodes[n].mark == PILED) drop_pile(n); } }
static void advice_page(Rect a) {
    if (not_ready(a, T("Что убрать"))) return;
    u64 safe = 0, left = 0; for (int i = 0; i < adviceCount; i++) if (advice[i].safe) { u64 in_ = 0; marked(advice[i], &in_); safe += advice[i].size; left += advice[i].size - min(advice[i].size, in_); }
    static u64 inBin; static float asked = -99; if (in.now - asked > 3 || opened < .05f) { asked = in.now; inBin = everything || !disk.root.n ? os::bin_size(nullptr) : disk.total ? os::bin_size(disk.root.s) : 0; }
    const float y = heading(a, T("Что убрать"), T("Системные папки сюда не попадают. Сначала всё идёт в стопку, а удаляю только после твоего «да» и только в корзину.")); float at = y;
    if (safe) {
        const Rect r = {a.x + 10, at, a.w - 28, 64}; gfx::rect(r, 13, CARD); const Label size = human(safe); put(size.s, r.x + 18, r.y + 31, 25, 700, GOOD); const float sw = gfx::width(size.s, 25, 700); const char* all = T(left ? "Отметить всё безопасное" : "Всё уже в стопке"); const float bw = min(button_width(all), r.w - 120);
        if (r.w - sw - bw > 190) put(T("можно убрать смело"), r.x + 30 + sw, r.y + 33, 14, 500, MUTED, LEFT, r.w - sw - bw - 60);
        if (button({r.x + r.w - bw - 14, r.y + 14, bw, 36}, all, 1, left > 0 && !busy_removing())) { for (int i = 0; i < adviceCount; i++) if (advice[i].safe) mark_advice(advice[i], true); redraw(); }
        at += 74;
    }
    List l = begin({a.x + 10, at, a.w - 14, a.y + a.h - at - 6}, &scroll[ADVICE]); int shown = 0;
    if (inBin > 1 << 20) {
        const Rect r = {l.r.x, l.y, l.r.w - 14, 64}; l.y += 72; if (seen(l, r.y, 64)) {
            gfx::rect(r, 13, CARD); glyph(BIN, r.x + 25, r.y + 32, TEXT); const char* act = T("Очистить корзину"); const float bw = button_width(act); put(T("Корзина"), r.x + 46, r.y + 22, 15.5f, 700, WHITE); put(T("Место вернётся, когда её очистишь"), r.x + 46, r.y + 43, 13, 500, MUTED, LEFT, max(20.f, r.w - bw - 150)); put(human(inBin).s, r.x + r.w - bw - 28, r.y + 32, 17, 700, WHITE, RIGHT);
            if (button({r.x + r.w - bw - 14, r.y + 15, bw, 34}, act)) later = [] { os::empty_bin(everything || !disk.root.n ? nullptr : disk.root.s); };
        }
    }
    for (int i = 0; i < adviceCount; i++) {
        const Advice& v = advice[i]; if (!v.count) continue;
        const int k = marked(v), rows = rows_of(T(v.why), max(60.f, l.r.w - 190), 13, 3); const float tall = 52 + (float)rows * 18; const Rect r = {l.r.x + (1 - arrive(shown++)) * 26, l.y, l.r.w - 14, tall}; l.y += tall + 8;
        if (seen(l, r.y, tall)) {
            const bool lit = over(r); gfx::rect(r, 13, blend(CARD, CARD2, glide(key("advice", i), lit ? 1.f : 0))); const Label size = human(v.size); const float tw = gfx::width(T(v.title), 15.5f, 700), sw = gfx::width(size.s, 17, 700);
            const bool ticked = check({r.x + 15, r.y + 14, 22, 22}, !k ? 0 : k == v.count ? 2 : 1); put(T(v.title), r.x + 50, r.y + 25, 15.5f, 700, WHITE, LEFT, r.w - sw - 100);
            const char* mood = T(v.safe ? "можно смело" : "сначала глянь"); if (tw + gfx::width(mood, 12.5f, 600) + sw + 130 < r.w) put(mood, r.x + 62 + tw, r.y + 25.5f, 12.5f, 600, v.safe ? GOOD : WARN);
            put(size.s, r.x + r.w - 42, r.y + 25, 17, 700, WHITE, RIGHT); chevron(r.x + r.w - 21, r.y + 25, glide(key("why", i), openAdvice == i ? 1.f : 0), lit ? WHITE : MUTED); wrap(T(v.why), r.x + 50, r.y + 50, max(60.f, r.w - 176), 13, MUTED, 3);
            if (ticked) { mark_advice(v, k < v.count); redraw(); } else if (hit(r) && in.x > r.x + 44) openAdvice = openAdvice == i ? -1 : i;
        }
        const float open = glide(key("open", i), openAdvice == i ? 1.f : 0, 12); if (open <= .01f) continue;
        const int most = min(v.count, 100); const float from = l.y, part = (float)(most * 50 + (v.count > most ? 30 : 0)) * open; const Rect was = zone; const float y0 = max(l.r.y, from), y1 = min(l.r.y + l.r.h, from + part); gfx::clip({l.r.x, y0, l.r.w, max(0.f, y1 - y0)}); zone = {was.x, max(was.y, y0), was.w, max(0.f, min(was.y + was.h, y1) - max(was.y, y0))}; int go = -1;
        for (int q = 0; q < most; q++) if (row(l, adviceNodes[v.first + q])) go = adviceNodes[v.first + q];
        if (v.count > most) put(with("и ещё %", grouped(v.count - most).s).s, l.r.x + 20, l.y + 14, 13, 500, QUIET);
        gfx::unclip(); zone = was; l.y = from + part + 6; if (go >= 0) { end(l); reveal(go); return; }
    }
    if (!shown && inBin <= 1 << 20) { note({l.r.x, l.r.y, l.r.w, l.r.h * .8f}, T("Тут чисто"), T("Лишнего не нашлось"), true); l.y += l.r.h * .6f; }
    if (!os::demo) { const char* more = T("Ещё место найдёт сама Windows: «Память» в Параметрах"); const float tw = gfx::width(more, 13, 600); const Rect r = {l.r.x + 4, l.y + 2, tw + 42, 32}; if (over(r)) gfx::rect(r, 9, CARD); glyph(WINDOWS, r.x + 18, r.y + 16, MUTED); put(more, r.x + 34, r.y + 15.5f, 13, 600, MUTED, LEFT, l.r.w - 50); if (hit(r)) later = [] { os::open_settings("storagesense"); }; l.y += 40; }
    end(l);
}

// ---------- Копии ----------
static int alive(const Copies& c) { int k = 0; for (int i = 0; i < c.count; i++) k += !gone(copyNodes[c.first + i]); return k; }
static u64 copies_total() { u64 s = 0; if (os::copies_progress() >= 1) for (int i = 0; i < copiesCount; i++) s += copies[i].size * (u64)max(0, alive(copies[i]) - 1); return s; }
// Какую копию оставить: ту, что нельзя трогать, потом ту, что уже разложена по местам, потом без «(1)» в имени, потом самую старую. Если всё равно, решает путь: две одинаковые папки не должны перемешаться.
static int worth(int n) {
    Path p; if (!path_of(n, p)) return 8;
    static const char* const DUMP[] = {"\\downloads\\", "\\загрузки\\", "\\завантаження\\", "\\temp\\", "\\tmp\\", "\\telegram desktop\\"}; static const char* const TWICE[] = {"копия", "копія", " copy", "copy of "};
    bool dump = false; for (const char* d : DUMP) dump |= has_letters(p.s, d);
    const char* s = name_of(n); bool twice = false; for (const char* w : TWICE) twice |= has_letters(s, w);
    for (; *s; s++) if (*s == '(') { const char* q = s + 1; while (*q >= '0' && *q <= '9') q++; twice |= q > s + 1 && q < s + 4 && *q == ')'; }
    return (blocked(n) ? 8 : 0) + (dump ? 0 : 4) + (twice ? 0 : 2);
}
static bool path_before(int a, int b) { Path p, q; path_of(a, p); path_of(b, q); int i = 0; while (p.s[i] && p.s[i] == q.s[i]) i++; return (u8)p.s[i] < (u8)q.s[i]; }
static int keeper(const Copies& c) {
    int stay = -1, best = -1;
    for (int i = 0; i < c.count; i++) { const int n = copyNodes[c.first + i]; if (gone(n)) continue; const int w = worth(n); if (w > best || (w == best && (nodes[n].day < nodes[stay].day || (nodes[n].day == nodes[stay].day && path_before(n, stay))))) { stay = n; best = w; } }
    return stay;
}
static void keep_one(const Copies& c) { const int stay = keeper(c); if (nodes[stay].mark == PILED) drop_pile(stay); for (int i = 0; i < c.count; i++) if (copyNodes[c.first + i] != stay) add_pile(copyNodes[c.first + i], false); }
static int staying(const Copies& c) { int k = 0; for (int i = 0; i < c.count; i++) { const int n = copyNodes[c.first + i]; k += !gone(n) && !piled(n); } return k; }
static void copies_page(Rect a) {
    if (not_ready(a, T("Копии"))) return;
    const float done = os::copies_progress(); const u64 extra = copies_total(); const Rect body = {a.x, a.y + 40, a.w, a.h - 40};
    if (done < 1) put(T("Копии"), a.x + 18, a.y + 30, 22, 700, WHITE, LEFT, a.w - 30);
    if (done < 0) { if (invite(body, T("Найду одинаковые файлы"), T("Сравню содержимое целиком, от 1 МБ. Ищу только среди личных файлов: в программы, игры и проекты не лезу."), T("Найти копии"))) os::find_copies(); return; }
    if (done < 1) {
        const float box = min(420.f, a.w - 36); if (invite(body, Label(T("Сравниваю")).add(", ").add((i64)(done * 100)).add("%").s, T("Читаю файлы одного размера. Можно пока смотреть карту."), T("Отмена"), 0)) os::stop_copies();
        meter({a.x + (a.w - box) / 2, body.y + body.h * .42f + 114, box, 8}, glide(key("compare"), box * done, 6) / box, SUN); wait_for(.2f); return;
    }
    const float y = heading(a, T("Копии"), T("Только личные файлы: внутри программ, игр и проектов каждый нужен на своём месте. Одна копия всегда остаётся.")); float at = y;
    if (extra) {
        u64 left = 0; for (int i = 0; i < copiesCount; i++) left += copies[i].size * (u64)max(0, staying(copies[i]) - 1);
        const Rect r = {a.x + 10, at, a.w - 28, 64}; gfx::rect(r, 13, CARD); const Label size = human(extra); put(size.s, r.x + 18, r.y + 31, 25, 700, GOOD); const float sw = gfx::width(size.s, 25, 700); const char* all = T(left ? "Оставить по одной" : "Лишние уже в стопке"); const float bw = min(button_width(all), r.w - 120);
        if (r.w - sw - bw > 170) put(T("занимают лишние копии"), r.x + 30 + sw, r.y + 33, 14, 500, MUTED, LEFT, r.w - sw - bw - 60);
        if (button({r.x + r.w - bw - 14, r.y + 14, bw, 36}, all, 1, left > 0 && !busy_removing())) { for (int i = 0; i < copiesCount; i++) if (alive(copies[i]) > 1) keep_one(copies[i]); redraw(); }
        at += 74;
    }
    List l = begin({a.x + 10, at, a.w - 14, a.y + a.h - at - 6}, &scroll[COPIES]); int shown = 0, go = -1;
    for (int i = 0; i < copiesCount; i++) {
        const Copies& c = copies[i]; const int n = alive(c); if (n < 2) continue;
        const Rect r = {l.r.x + (1 - arrive(shown++)) * 26, l.y, l.r.w - 14, 42}; l.y += 46; const int left = staying(c);
        if (seen(l, r.y, 42)) { put(Label().add((i64)n).add(" × ").add(human(c.size).s).s, r.x + 12, r.y + 22, 15.5f, 700, WHITE); const char* act = T(left <= 1 ? "Остаётся одна" : "Оставить одну"); const float bw = button_width(act); if (button({r.x + r.w - bw - 6, r.y + 4, bw, 33}, act, 0, left > 1)) { keep_one(c); redraw(); } }
        for (int k = 0, drawn = 0; k < c.count && drawn < 12; k++) {
            const int q = copyNodes[c.first + k]; if (gone(q)) continue;
            drawn++; const bool was = piled(q), last = !was && left <= 1; if (row(l, q, blocked(q) ? T("нужен Windows или программе") : nullptr)) go = q;
            if (last && nodes[q].mark == PILED) { drop_pile(q); redraw(); say(T("Последнюю копию не трогаю")); }
        }
        l.y += 10;
    }
    end(l); if (!shown) note({a.x, at, a.w, a.h - at}, T("Копий нет"), T("Все большие файлы разные"), true); if (go >= 0) reveal(go);
}

// ---------- Рост ----------
static u64 grown_total() { u64 s = 0; for (int i = 0; i < grownCount; i++) if (!gone(grown[i].node)) s += (u64)grown[i].delta; return s; }
static void grown_page(Rect a) {
    if (not_ready(a, T("Что выросло"))) return;
    if (!grownSince) { put(T("Что выросло"), a.x + 18, a.y + 30, 22, 700, WHITE, LEFT, a.w - 30); note({a.x, a.y + 40, a.w, a.h - 40}, T("Это первая проверка"), T("Запомнил размеры папок. Загляни через неделю, покажу, какие выросли."), true); return; }
    const float y = heading(a, T("Что выросло"), Str<300>(T("С прошлой проверки, это было")).add(" ").add(ago(grownSince).s).add(". ").add(T("Показываю папку, где место ушло на самом деле.")).s); const Rect body = {a.x + 10, y, a.w - 14, a.y + a.h - y - 6};
    if (!grownCount) { note(body, T("Ничего не выросло"), T("Папки остались почти такими же"), true); return; }
    List l = begin(body, &scroll[GROWN]); int go = -1;
    for (int i = 0; i < grownCount; i++) {
        const int n = grown[i].node; if (gone(n)) continue;
        const float t = arrive(i); const Rect r = {l.r.x + (1 - t) * 26, l.y, l.r.w - 14, 72}; l.y += 80; if (!seen(l, r.y, 72)) continue;
        const bool lit = over(r); gfx::rect(r, 13, blend(CARD, CARD2, glide(key("grown", i), lit ? 1.f : 0))); Path p; where(n, p); file_icon(nodes[n].type, SUN, r.x + 24, r.y + 24); put(title_of(n), r.x + 42, r.y + 22, 15, 700, WHITE, LEFT, r.w - 180); put(p.s, r.x + 42, r.y + 42, 12, 500, QUIET, LEFT, r.w - 190);
        put(Label("+").add(human((u64)grown[i].delta).s).s, r.x + r.w - 16, r.y + 22, 17, 700, WARN, RIGHT); put(Label(T("сейчас")).add(" ").add(human(nodes[n].size).s).s, r.x + r.w - 16, r.y + 42, 12, 500, MUTED, RIGHT);
        const float all = r.w - 58, part = min(1.f, share((u64)grown[i].delta, max((u64)1, nodes[n].size))); gfx::rect({r.x + 42, r.y + 57, all, 5}, 2.5f, rgb(0x3a424e)); gfx::rect({r.x + 42 + all * (1 - part * t), r.y + 57, all * part * t, 5}, 2.5f, WARN);
        if (lit && in.menu) open_file_menu(n); else if (hit(r)) go = n;
    }
    end(l); if (go >= 0) reveal(go);
}
