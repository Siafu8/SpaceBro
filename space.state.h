// Что сейчас открыто: диск, папка, история, фильтр и стопка на удаление. Подключает только space.cpp.
#pragma once
#include "space.ui.h"

enum Page { MAP, ADVICE, COPIES, GROWN, PAGES };
enum View { TILES, RINGS, LIST };
static Page page; static View view; static Look look = {false, 3, 0, 0};
static int root, sel = -1, hot = -1, pointed = -1;         // открытая папка, выбранное, то, что под мышкой, и строка «Самого тяжёлого» под мышкой
static bool ready, picking = true;                         // дерево можно показывать, открыт выбор диска
enum Modal : u8 { NOTHING, DISK_MENU, FILE_MENU, ASK, REPORT, ADMIN }; static Modal modal;
static Drive disks[26], disk; static int diskCount; static bool everything;
static Scroll scroll[PAGES + 3];
static SortBy sortBy = BY_SIZE; static bool sortDown = true, stale = true;
static bool showFree, showHidden, knowsMap;                // настройки: свободное место на карте, невидимое, подсказка уже прочитана
static void redraw(int old = -1);                          // разложить карту заново. old это папка, из которой пришли

static Str<240> toast; static float toastFrom, toastEnd; static bool toastBin;
static void say(const char* s, bool bin = false) { toast = Str<240>(s); toastFrom = in.now; toastEnd = in.now + (bin ? 9.f : 4.5f); toastBin = bin; repaint = true; }
static u32 color_of(int n) { return rgb(look.byAge && nodes[n].kin < 0 ? AGE[age_of(nodes[n].day)].color : TYPE[nodes[n].type].color); }

// ---------- Диски ----------
static bool starts(const char* s, const char* with) { while (*with) if (*s++ != *with++) return false; return true; }
static const Drive* drive_of(int n) { Path p; if (path_of(n, p)) for (int i = 0; i < diskCount; i++) if (starts(p.s, disks[i].root.s)) return &disks[i]; return nullptr; }
static const char* title_of(int n) {
    if (n == 0) return disk.name.s;
    if (everything && nodes[n].parent == 0) if (const Drive* d = drive_of(n)) return d->name.s;
    return name_of(n);
}
static void read_disks() {  // сколько занято сейчас
    diskCount = os::drives(disks, 26); if (everything) { disk.name = T("Все диски"); disk.total = disk.used = 0; for (int i = 0; i < diskCount; i++) { disk.total += disks[i].total; disk.used += disks[i].used; } return; }
    for (int i = 0; i < diskCount; i++) if (disk.root.n && disks[i].root == disk.root) disk = disks[i];
}
static u64 free_space() { return disk.total - min(disk.total, disk.used); }
static u64 unseen() { return disk.total && !os::scanning() && !os::stopped_early() && disk.used > nodes[0].size ? disk.used - nodes[0].size : 0; }  // занято, но в файлах не нашлось

// ---------- Фильтр и поиск ----------
static Filter filter; static Str<160> filterText; static bool filterBusy;
static Str<160> query; static bool typing; static int results[200], resultCount, resultAll, searchAt = -1; static u64 resultSize; static Filter want;
static int top[10], topCount;                              // самые тяжёлые файлы внутри открытой папки
static void refresh() { topCount = heaviest(root, top, 10); stale = true; }
static void apply_filter(const Filter& f, const char* text) {
    if (os::scanning()) { say(T("Досчитаю диск, и фильтр заработает")); return; }
    filter = f; filterText = Str<160>(text); filterBusy = !f.empty(); repaint = true;
    if (filterBusy) { os::Guard g; filter_start(f); } else { filter_off(); refresh(); redraw(); }
}
static void filter_step_on() { if (!filterBusy) return; bool done; { os::Guard g; done = filter_step(350000); } repaint = true; if (done) { filterBusy = false; refresh(); redraw(); } }

// ---------- Где мы ----------
static int trail[256], trailCount, trailAt; static Path comeBack;  // история и папка, куда вернуться после новой проверки
static bool gone(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == GONE) return true; return false; }
static int living(int n) { while (n > 0 && gone(n)) n = nodes[n].parent; return n; }  // сама папка или ближайшая выше, которая ещё есть
static float settled;                                      // до этой секунды второй щелчок двойного не считается: первый уже открыл другое
static void show_folder(int n, bool animate) {
    if (nodes[n].kin < 0) n = nodes[n].parent;
    const int old = root; root = n; sel = hot = -1; scroll[MAP] = {}; settled = in.now + .4f; os::look_first(n); refresh(); redraw(animate ? old : -1);
}
static void enter(int n, bool animate = true) {
    if (nodes[n].kin < 0) n = nodes[n].parent;
    if (n < 0 || gone(n)) return;
    if (!trailCount || trail[trailAt] != n) { if (trailCount) trailAt++; if (trailAt == 256) { for (int i = 1; i < 256; i++) trail[i - 1] = trail[i]; trailAt = 255; } trail[trailAt] = n; trailCount = trailAt + 1; }
    show_folder(n, animate);
}
static int step_to(int d) { for (int i = trailAt + d; i >= 0 && i < trailCount; i += d) if (!gone(trail[i]) && trail[i] != root) return i; return -1; }
static void step(int d) { if (const int i = step_to(d); i >= 0) { trailAt = i; show_folder(trail[i], true); } }
static int find_path(const char* path) {  // узел по полному пути
    int at = 0; if (!name_of(0)[0]) { at = -1; for (int c = nodes[0].child; c >= 0; c = nodes[c].next) if (starts(path, name_of(c))) at = c; }
    if (at < 0 || !starts(path, name_of(at))) return -1;
    for (const char* p = path + len(name_of(at)); *p;) {
        if (*p == '\\') { p++; continue; }
        int n = 0, c = nodes[at].child; while (p[n] && p[n] != '\\') n++;
        for (; c >= 0; c = nodes[c].next) { const char* s = name_of(c); int i = 0; while (i < n && s[i] == p[i]) i++; if (i == n && !s[n]) break; }
        if (c < 0) return -1;
        at = c; p += n;
    }
    return at;
}
static void reveal(int n) {  // показать на карте
    page = MAP; query.clear(); typing = false; opened = 0; if (view == LIST) view = TILES;
    for (int p = nodes[n].parent; p >= 0; p = nodes[p].parent) fold[nodes[p].kin] &= (u8)~BY_HAND_SHUT;
    enter(nodes[n].kin >= 0 ? n : nodes[n].parent, false); if (nodes[n].kin < 0) sel = n;
}

// ---------- Стопка ----------
static int pile[20000], pileCount; static u64 pileSize;
static struct { float x, y, t; } fly;                      // квадратик летит в стопку
static bool piled(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == PILED) return true; return false; }
static void unpile(int i) { if (nodes[pile[i]].mark == PILED) nodes[pile[i]].mark = NONE; pileSize -= min(pileSize, nodes[pile[i]].size); pile[i] = pile[--pileCount]; }
static const char* blocked(int n) { Path p; return n <= 0 ? T("Это целый диск") : !path_of(n, p) ? T("Слишком длинный путь") : protection(p.s, true); }
static bool risky(int n) { Path p; return n > 0 && path_of(n, p) && risky_path(p.s); }  // лежит в папке программ: руками можно, но переспрошу
static bool busy_removing() { return os::recycle_progress() >= 0; }
static bool add_pile(int n, bool byHand = true) {  // byHand: человек показал на него сам. Советы и копии папок программ не касаются
    if (busy_removing() || piled(n) || gone(n) || pileCount >= 20000 || blocked(n) || (!byHand && risky(n))) return false;
    if (nodes[n].kin >= 0) for (int i = pileCount - 1; i >= 0; i--) if (inside(pile[i], n)) unpile(i);
    nodes[n].mark = PILED; pile[pileCount++] = n; pileSize += nodes[n].size; fly = {in.x, in.y, calm ? 1.f : 0}; return true;
}
static void drop_pile(int n) { for (int i = 0; i < pileCount; i++) if (pile[i] == n) { unpile(i); break; } }
static void toggle(int n) {
    if (busy_removing()) { say(T("Секунду, докладываю в корзину")); return; }
    if (nodes[n].mark == PILED) drop_pile(n);
    else if (piled(n)) say(T("Эта папка уже в стопке целиком"));
    else if (gone(n)) say(T("Этого на диске уже нет"));
    else if (!add_pile(n)) { const char* why = blocked(n); say(why ? why : T("В стопке уже 20 000 файлов, сначала убери их")); }
    else if (risky(n)) say(T("Это из папки программ. Перед удалением переспрошу"));
    redraw();
}
static void clear_pile() { while (pileCount) unpile(pileCount - 1); redraw(); }
static void prune() {  // что исчезло с диска, исчезает из советов, копий и стопки
    for (int a = 0; a < adviceCount; a++) { Advice& v = advice[a]; int k = 0; v.size = 0; for (int i = 0; i < v.count; i++) { const int n = adviceNodes[v.first + i]; if (!gone(n)) { adviceNodes[v.first + k++] = n; v.size += nodes[n].size; } } v.count = k; }
    if (!busy_removing()) for (int i = pileCount - 1; i >= 0; i--) if (nodes[pile[i]].mark != PILED || gone(nodes[pile[i]].parent)) { if (nodes[pile[i]].mark == PILED) nodes[pile[i]].mark = NONE; pile[i] = pile[--pileCount]; }
    pileSize = 0; for (int i = 0; i < pileCount; i++) pileSize += nodes[pile[i]].size;
    for (int i = resultCount - 1; i >= 0; i--) if (gone(results[i])) { for (int k = i + 1; k < resultCount; k++) results[k - 1] = results[k]; resultCount--; }
    if (sel >= 0 && gone(sel)) sel = -1;
    hot = -1;
}
// Что не удалось убрать и почему.
static struct { int node; Fate why; } failed[200]; static int failedCount, failedAll; static u64 removedSize;
static int again_[20000], againCount; static u64 againSize;  // не хватило прав: это можно отдать администратору
static void take_result() {  // Проводник закончил: убираем с карты только то, чего на диске больше нет
    static int list[20000]; int k = 0, back = root; removedSize = againSize = 0; failedCount = failedAll = againCount = 0;
    {
        os::Guard g;
        for (int i = 0; i < pileCount; i++) {
            const int n = pile[i]; const Fate f = os::fates[i];
            if (f == REMOVED || f == ABSENT) { if (f == REMOVED) removedSize += nodes[n].size; if (nodes[n].mark != GONE) { nodes[n].mark = GONE; list[k++] = n; } continue; }
            if (nodes[n].mark == PILED) nodes[n].mark = NONE;
            if (failedCount < 200) failed[failedCount++] = {n, f};
            if (f == RIGHTS) { again_[againCount++] = n; againSize += nodes[n].size; }
            failedAll++;
        }
        detach_gone(list, k); back = living(back);
    }
    pileCount = 0; pileSize = 0; os::recycle_done(); prune(); read_disks(); if (back != root) enter(back, false); else { refresh(); redraw(); }
    if (failedAll) modal = REPORT; else say(with("В корзине ещё %. Место вернётся, когда её очистишь", human(removedSize).s).s, true);
}

// ---------- Проверка диска ----------
static void begin_scan(const Drive& d, bool all = false) {
    if (busy_removing()) { say(T("Секунду, докладываю в корзину")); return; }
    disk = d; everything = all; picking = ready = false; modal = NOTHING; pileCount = 0; pileSize = 0; root = 0; sel = hot = pointed = -1; page = MAP; query.clear(); typing = false; opened = 0; trailCount = trailAt = 0; filter = Filter(); filterBusy = false; topCount = resultCount = 0; searchAt = -1;
    Label roots[26]; int n = 0; if (all) for (int i = 0; i < diskCount; i++) roots[n++] = disks[i].root; else roots[n++] = d.root;
    os::scan(roots, n); repaint = true;
}
static void scan_all() { Drive d = {}; d.name = T("Все диски"); begin_scan(d, true); read_disks(); }
static Drive folder(const char* path) {  // называем папку по имени, а не по всему пути
    for (int i = 0; i < diskCount; i++) if (same(disks[i].root.s, path)) return disks[i];
    Drive d = {}; d.name = d.root = Label(path); int from = 0; for (int i = 0; i + 1 < d.root.n; i++) if (d.root.s[i] == '\\') from = i + 1;
    if (d.root.s[from]) d.name = Label(d.root.s + from);
    return d;
}
static void open_folder(const char* path) { if (ready && !os::scanning() && !picking) if (const int n = find_path(path); n >= 0) { page = MAP; enter(n); return; } comeBack.clear(); begin_scan(folder(path)); }  // уже посчитана: показываем сразу
static void pick() { later = [] { Label path; if (os::pick_folder(path)) open_folder(path.s); }; }
static void again() { if (os::demo || os::scanning()) return; path_of(root, comeBack); begin_scan(Drive(disk), everything); }
static void save_list() {  // таблица того, что внутри открытой папки, под текущим фильтром
    if (os::scanning()) say(T("Сначала досчитаю диск")); else if (!os::demo && ready && !picking) later = [] { os::save_table(root, title_of(root), filter); };
}
static void as_admin() { later = [] { if (os::run_as_admin(everything || !disk.root.n ? nullptr : disk.root.s)) say(T("Открываю второе окно с правами администратора")); }; }
