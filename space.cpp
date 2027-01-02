// SpaceBro, окно программы: боковая панель, верхняя строка, меню и вопросы. Страницы лежат в space.*.h.
#include "space.pages.h"

const char* const APP_TITLE = "SpaceBro";
static const char* const ABOUT = "SpaceBro 2.1.1, автор Siafu";
static bool finished; static u32 changesSeen; static u64 laidWeight;
static const char* const VIEWS[] = {"Карта", "Кольца", "Список"}; static const char* const MODES[] = {"Тип", "Давность"}; static const char* const LANGS[] = {"RU", "UK", "EN"};

// ---------- Настройки ----------
enum { VERSION = 2, SETTINGS = 15 };
static void save() {
    if (os::demo) return;
    const int v[SETTINGS] = {VERSION, lang, view, look.byAge, look.detail, showFree, showHidden, knowsMap, sortBy, sortDown, place[0], place[1], place[2], place[3], place[4]}; os::save_settings(v, SETTINGS);
}
static const char* firstPath;
void app_load() {
    firstPath = os::start_path(); lang = os::system_language(); int v[SETTINGS] = {}; if (os::demo || os::load_settings(v, SETTINGS) < SETTINGS || v[0] != VERSION) return;
    lang = clamp(v[1], 0, 2); view = (View)clamp(v[2], 0, 2); look.byAge = v[3] == 1; look.detail = clamp(v[4], 1, DETAILS); showFree = v[5] == 1; showHidden = v[6] == 1; knowsMap = v[7] == 1; sortBy = (SortBy)clamp(v[8], 0, 3); sortDown = v[9] == 1; for (int i = 0; i < 5; i++) place[i] = v[10 + i];
}
void app_init() {
    fly.t = 1; modal = NOTHING; picking = true; typing = false; query.clear(); toastEnd = 0; read_disks(); if (!firstPath) return;
    comeBack.clear(); begin_scan(folder(firstPath));
}
void app_drop(const char* path) { open_folder(path); repaint = true; }
bool app_close() {
    if (busy_removing()) { say(T("Секунду, докладываю в корзину")); return false; }
    save(); os::stop(); os::stop_copies(); os::stop_table(); return true;
}
static void choose_language(int l) { if (l == lang) return; lang = l; read_disks(); if (everything) disk.name = T("Все диски"); opened = 0; save(); if (os::demo && !picking) { finished = false; begin_scan(Drive(disk), everything); } redraw(); }

// ---------- Карта растёт вместе с проверкой и меняется вместе с диском ----------
static void finish() {
    finished = true; read_disks(); refresh(); redraw(); laidWeight = nodes[0].size; changesSeen = os::changes(); os::watch(true);
    if (os::stopped_early()) say(T("Остановил. Показываю то, что успел посчитать"));
    else if (nodes[0].size && os::denied() && !os::admin()) say(with("Windows не пустила в %", many(os::denied(), "папку|папки|папок").s).s);
}
static void follow() {
    const bool busy = os::scanning();
    if (!ready) { finished = false; if (!os::tree_ready()) { wait_for(.05f); return; } ready = true; tileCount = ghostCount = blinkCount = 0; cw = ch = 0; opened = 0; enter(0, false); }
    if (comeBack.n && (in.now - laidAt > .8f || !busy)) { const int n = find_path(comeBack.s); if (n >= 0 && (nodes[n].size || !busy)) { enter(n, false); comeBack.clear(); } else if (!busy) comeBack.clear(); }
    if (busy) { if (in.now - laidAt > .8f && fade >= 1) { refresh(); redraw(); } wait_for(.15f); return; }
    if (!finished) { finish(); return; }
    const u32 now = os::changes(); if (now == changesSeen) return;
    if (in.now - laidAt < 1.5f) { wait_for(1.55f - (in.now - laidAt)); return; }
    changesSeen = now; int spots[32]; const int n = os::changed(spots, 32); prune(); read_disks(); if (gone(root)) { enter(living(root), false); say(T("Той папки больше нет, показываю ту, что выше")); } refresh(); blinkCount = 0; for (int i = 0; i < n; i++) if (inside(spots[i], root)) blinks[blinkCount++] = {spots[i], -1, in.now};
    bool lost = false; for (int i = 0; i < tileCount && !lost; i++) lost = nodes[tiles[i].node].mark == GONE;
    const u64 size = nodes[0].size, moved_ = size > laidWeight ? size - laidWeight : laidWeight - size;
    if (lost || moved_ > laidWeight / 3000 || blinkCount) { laidWeight = size; redraw(); } else laidAt = in.now;
}

// ---------- Верхняя строка ----------
static void crumbs(float x, float y, float end) {
    int path[40], n = 0, go = -1; for (int p = root; p >= 0 && n < 40; p = nodes[p].parent) path[n++] = p;
    float all = 0; int from = 0; for (int i = 0; i < n; i++) { const float t = min(190.f, gfx::width(title_of(path[i]), 15, 700)) + 30; if (all + t > end - x && i) break; all += t; from = i + 1; }
    for (int i = from - 1; i >= 0; i--) {
        const char* s = title_of(path[i]); const float tw = min(min(190.f, gfx::width(s, 15, i ? 600 : 700) + 1), max(20.f, end - x)); const Rect r = {x - 7, y - 15, tw + 14, 30}; const bool lit = i && over(r);
        if (lit) gfx::rect(r, 8, CARD);
        put(s, x, y, 15, i ? 600 : 700, i && !lit ? MUTED : WHITE, LEFT, tw + 2); if (i && hit(r)) go = path[i];
        if (in.menu && over(r)) open_file_menu(path[i]);
        x += tw + 13; if (i) { chevron(x, y, 0, QUIET); x += 13; }
    }
    if (go >= 0) enter(go);
}
static float top_bar(Rect a) {  // возвращает, где кончилась строка
    const float y = a.y + 12; float x = a.x + 8, right = a.x + a.w - 14; const int parent = nodes[root].parent;
    if (tool({x, y, 30, 32}, PAST, T("Назад, Alt+←"), step_to(-1) >= 0)) step(-1);
    if (tool({x + 31, y, 30, 32}, NEXT, T("Вперёд, Alt+→"), step_to(1) >= 0)) step(1);
    if (tool({x + 62, y, 30, 32}, UP, T("На уровень выше, Backspace"), parent >= 0)) enter(parent);
    x += 104; const int was = view; view = (View)segments(right, y, VIEWS, 3, view, true); right -= segments_width(VIEWS, 3) + 8; if (view != was) { opened = 0; tileCount = ghostCount = 0; cw = 0; redraw(); }
    const float extra = a.w >= 720 ? 90.f : 0;  // подробность бывает только у карты. В других видах её место занимает поиск, а переключатель стоит где стоял
    if (extra > 0 && view == TILES) {
        const Rect p = {right - 82, y, 82, 32}; gfx::rect(p, 9, DARK); int d = look.detail; if (tool({p.x + 2, y + 2, 26, 28}, MINUS, T("Меньше подробностей, Ctrl и минус"), d > 1)) d--;
        put(Label().add((i64)look.detail).s, p.x + 41, y + 15.5f, 13, 700, TEXT, CENTER); if (tool({p.x + 54, y + 2, 26, 28}, PLUS, T("Больше подробностей, Ctrl и плюс"), d < DETAILS)) d++;
        if (d != look.detail) { look.detail = d; redraw(); }
    }
    right -= extra; const float sw = clamp(right - x - 200, 120.f, 230.f); search_box({right - sw, y, sw + (view == TILES ? 0 : extra), 32}); right -= sw + 14; crumbs(x, y + 16, right); return y + 44;
}
static float filter_row(Rect a, float y) {  // что показано и как это снять
    if (filter.empty()) return y;
    Label what(filterText.s); if (filter.type >= 0) what.add(what.n ? ", " : "").add(T(TYPE[filter.type].title)); if (filter.age >= 0) what.add(what.n ? ", " : "").add(T(AGE[filter.age].title));
    const float x = a.x + 16, tw = min(a.w * .5f, gfx::width(what.s, 13, 700)); const char* only = T("Только"); const float ow = gfx::width(only, 13, 500) + 8; const Rect chip = {x + ow - 4, y, tw + 42, 28}; put(only, x, y + 13.5f, 13, 500, MUTED); gfx::rect(chip, 9, over(chip) ? CARD3 : CARD2); put(what.s, chip.x + 12, y + 13.5f, 13, 700, SUN, LEFT, tw + 2); cross(chip.x + chip.w - 15, y + 14, 3.6f, over(chip) ? WHITE : MUTED);
    tip(chip, T("Показать всё, Esc")); const Label sum = filterBusy ? Label(T("считаю…")) : human(weight(root)).add(", ").add(many(files_in(root), "файл|файла|файлов").s); put(sum.s, chip.x + chip.w + 12, y + 13.5f, 13, 500, MUTED, LEFT, max(20.f, a.x + a.w - chip.x - chip.w - 30));
    if (hit(chip)) apply_filter(Filter(), "");
    return y + 38;
}

// ---------- Правая панель ----------
// Рассказывает о том, что под мышью. Мышь ушла: о выбранном, а если ничего не выбрано, об открытой папке.
static const float SHOT = 122;                             // место под картинку
static struct { int of = -1, n = 0, left = 0; Type kind = OTHER; int kid[18]; u64 size[18], was = 0; float when = 0; } mini;  // left: сколько мелких не поместилось, kind: чего среди них больше
static void mini_part(Rect r, int from, int to) {
    if (to - from == 1) {
        const int n = mini.kid[from]; if (r.w < 2.5f || r.h < 2.5f) return;
        u32 c = rgb(0x6b7480); if (n < 0) { if (!look.byAge && mini.kind != DIR) c = rgb(TYPE[mini.kind].color); } else if (nodes[n].kin < 0) c = color_of(n); else { const Mix& m = mix_of(n); u64 best = 0; for (int i = look.byAge ? 0 : 1; i < (look.byAge ? AGES : (int)TYPES); i++) if (const u64 v = look.byAge ? m.age[i] : m.type[i]; v > best) { best = v; c = rgb((look.byAge ? AGE : TYPE)[i].color); } }
        const Rect d = r.inset(.8f); gfx::rect(d, 3.5f, shade(c, n < 0 ? .24f : .5f)); if (n < 0 && d.w >= 48 && d.h >= 17) put(with("ещё %", grouped(mini.left).s).s, d.x + 6, d.y + min(10.f, d.h / 2 - .5f), 11, 600, rgba(0xffffff, .7f), LEFT, d.w - 10); else if (n >= 0 && d.w >= 48 && d.h >= 17) put(fit_name(title_of(n), 11, 600, d.w - 10).s, d.x + 6, d.y + min(10.f, d.h / 2 - .5f), 11, 600, rgba(0xffffff, .92f), LEFT, d.w - 10);
        return;
    }
    u64 all = 0, half = 0; for (int i = from; i < to; i++) all += mini.size[i];
    int at = from; do half += mini.size[at++]; while (at < to - 1 && half + mini.size[at] / 2 < all / 2);
    Rect a = r, b = r; const float k = share(half, all); if (r.w > r.h) { a.w *= k; b.x += a.w; b.w -= a.w; } else { a.h *= k; b.y += a.h; b.h -= a.h; }
    mini_part(a, from, at); mini_part(b, at, to);
}
static void mini_map(Rect r, int n) {  // папка в миниатюре: самое тяжёлое внутри, цвета те же, что в «Из чего»
    if (mini.of != n || (mini.was != weight(n) && in.now - mini.when > .5f)) {
        os::Guard g; mini.of = n; mini.was = weight(n); mini.when = in.now; mini.n = mini.left = 0; u64 rest = 0, by[TYPES] = {}; const auto drop = [&](int c, u64 v) { rest += v; mini.left++; by[nodes[c].type] += v; };
        for (int c = nodes[n].child; c >= 0; c = nodes[c].next) {
            const u64 v = nodes[c].mark == GONE ? 0 : weight(c); if (!v) continue;
            int i = mini.n < 17 ? mini.n++ : 17; if (i == 17) { if (mini.size[16] >= v) { drop(c, v); continue; } drop(mini.kid[16], mini.size[16]); i = 16; }
            for (; i > 0 && mini.size[i - 1] < v; i--) { mini.size[i] = mini.size[i - 1]; mini.kid[i] = mini.kid[i - 1]; }
            mini.size[i] = v; mini.kid[i] = c;
        }
        mini.kind = DIR; for (int t = 0; t < (int)TYPES; t++) if (by[t] > by[mini.kind]) mini.kind = (Type)t;
        if (rest) { int i = mini.n++; for (; i > 0 && mini.size[i - 1] < rest; i--) { mini.size[i] = mini.size[i - 1]; mini.kid[i] = mini.kid[i - 1]; } mini.size[i] = rest; mini.kid[i] = -1; }
    }
    for (int i = 0; i < mini.n; i++) if (mini.kid[i] >= 0 && nodes[mini.kid[i]].mark == GONE) { mini.was = ~0ull; mini.when = -9; }
    if (mini.n) mini_part(r.inset(1), 0, mini.n); else folder_icon(r.x + r.w / 2, r.y + r.h / 2, .5f);
}
static void picture(Rect r, int n) {
    gfx::rect(r, 8, DARK); const Node& f = nodes[n]; if (f.kin >= 0) { mini_map(r, n); return; }
    static int asked = -1, seen_ = -1; static float since, born; if (asked != n) { asked = n; since = in.now; }
    const bool rest = n == sel || in.now - since > .08f; int pw = 0, ph = 0; u32 version = 0; const u32* px = os::preview(n, pw, ph, version, rest); if (!rest) wait_for(.09f);  // проносясь мышью над картой, картинки не просим
    if (!px) { seen_ = -1; file_icon(f.type, color_of(n), r.x + r.w / 2, r.y + r.h / 2, false, 3.2f); return; }
    if (seen_ != n) { seen_ = n; born = in.now; }
    const float k = min(1.f, min((r.w - 8) / (float)pw, (r.h - 8) / (float)ph)), tw = (float)pw * k, th = (float)ph * k, t = calm ? 1 : min(1.f, (in.now - born) * 7 + .15f); if (t < 1) repaint = true;
    gfx::image(px, pw, ph, {r.x + (r.w - tw) / 2, r.y + (r.h - th) / 2, tw, th}, true, version, t);
}
static Str<400> short_path(const char* s, float size, float room) {  // «D:\\…\\Монтаж»: начало и конец важнее середины
    const int n = len(s); if (n < 300 && gfx::width(s, size, 500) <= room) return Str<400>(s);
    for (const char* q = s + (s[0] && s[1] == ':' ? 3 : 1); *q; q++) if (*q == '\\' && n - (int)(q - s) < 200) { Str<400> t; if (s[1] == ':') t.add(s[0]).add(":\\"); t.add("…").add(q); if (gfx::width(t.s, size, 500) <= room) return t; }
    const char* name = s; for (const char* q = s; *q; q++) if (*q == '\\' && q[1]) name = q + 1;
    return Str<400>(name);
}
static bool lies_in(int n, Path& p) { return n > 0 && n != root && path_of(nodes[n].parent, p) && p.n; }  // где лежит. У открытой папки путь и так сверху
static float details_height(int n, bool shot) { const char* what = about(n); Path p; return 138.f + (lies_in(n, p) ? 17 : 0) + (what ? (float)rows_of(what, 218, 12, 3) * 17 + 3 : 0) + (shot ? SHOT : 0); }
static void details(Rect r, int n, bool shot) {
    gfx::rect(r, 13, CARD); const float x = r.x + 14, box = r.w - 28; float y = r.y + 21; const Node& f = nodes[n]; const bool dir = f.kin >= 0;
    if (shot && r.h > 230) { picture({r.x + 10, r.y + 10, r.w - 20, SHOT - 10}, n); y += SHOT; }
    file_icon(f.type, color_of(n), x + 9, y); put(title_of(n), x + 28, y, 14.5f, 700, WHITE, LEFT, box - 28); if (Path p; lies_in(n, p)) { y += 19; put(short_path(p.s, 12, box - 28).s, x + 28, y, 12, 500, QUIET); y -= 2; } y += 29;
    const Label size = human(weight(n)); put(size.s, x, y, 23, 700, WHITE); put(percent(share(weight(n), weight(root))).s, x + gfx::width(size.s, 23, 700) + 10, y + 3, 13, 600, MUTED); y += 25;
    const char* state = f.flag & LINKED ? T("второе имя файла, место уже посчитано") : f.flag & CLOUD ? T("лежит в облаке, места не занимает") : f.flag & CLOSED ? T("Windows сюда не пускает") : nullptr;
    put(state ? state : dir ? many(files_in(n), "файл|файла|файлов").s : Label(T(TYPE[f.type].title)).add(", ").add(ago(f.day).s).s, x, y, 12.5f, 500, MUTED, LEFT, box); y += 18;
    const float low = r.y + r.h - 45; if (const char* what = about(n)) if (const int rows = min(3, (int)((low - y + 5) / 17)); rows > 0) wrap(what, x, y, box, 12, QUIET, rows);
    const char* no = n > 0 ? blocked(n) : nullptr; const Rect a = {x - 2, low, box / 2 - 1, 34}, b = {x + box / 2 + 3, low, box / 2 - 1, 34};
    if (button(a, T("Показать"), 0, !os::demo || n > 0)) { Path p; if (path_of(n, p)) os::show(p.s); } tip(a, T("Открыть в Проводнике")); if (button(b, T(piled(n) ? "Вернуть" : "В стопку"), 0, n > 0 && !no)) toggle(n); if (no) tip(b, no); else if (risky(n)) tip(b, T("Это из папки программ. Перед удалением переспрошу"));
}
static int spoken_of(Rect m) {  // о чём сейчас рассказывает панель
    static float mx, my, left; static int last = -1; static bool byKeys; if (in.x != mx || in.y != my) { mx = in.x; my = in.y; byKeys = false; }
    if (in.key >= KEY_LEFT && in.key <= KEY_DOWN) byKeys = true;  // стрелками ушли от того, что под мышью
    if (pointed >= 0 && gone(pointed)) pointed = -1;
    if (pointed >= 0) return pointed;
    if (hot >= 0) { last = hot; left = in.now; } else if (last >= 0 && last < count && !gone(last) && over(m) && in.now - left < .15f) { wait_for(.15f); return last; }  // щель между плитками
    return hot >= 0 && !(byKeys && sel >= 0) ? hot : sel >= 0 ? sel : root;
}
static float legend(Rect r, bool strip, float limit) {
    const TypeInfo* info = look.byAge ? AGE : TYPE; const Mix& m = filter.wordCount || filter.least || filter.most || filter.older || filter.newer ? mix_of(root) : whole[nodes[root].kin]; const u64* sums = look.byAge ? m.age : m.type; int order[TYPES], n = 0; const int chosen = look.byAge ? filter.age : filter.type;
    for (int t = look.byAge ? 0 : 1; t < (look.byAge ? AGES : (int)TYPES); t++) if (sums[t]) { int i = n++; if (!look.byAge) for (; i > 0 && sums[order[i - 1]] < sums[t]; i--) order[i] = order[i - 1]; order[i] = t; }
    float x = r.x, y = r.y;
    for (int i = 0; i < n; i++) {
        const int t = order[i]; const bool off = chosen >= 0 && chosen != t; const u32 c = off ? rgba(info[t].color, .35f) : rgb(info[t].color); const char* name = T(info[t].title); Rect cell;
        if (strip) { const float tw = gfx::width(name, 12.5f, 600) + 30; if (x + tw > r.x + r.w) break; cell = {x - 4, y, tw, 26}; if (over(cell)) gfx::rect(cell, 8, CARD); gfx::rect({x + 2, y + 8, 10, 10}, 3, c); put(name, x + 17, y + 12.5f, 12.5f, 600, off ? QUIET : TEXT); x += tw; }
        else { if (y + 26 > limit) break; cell = {x - 8, y - 3, r.w + 16, 31}; if (over(cell) || chosen == t) gfx::rect(cell, 8, chosen == t ? CARD2 : CARD); gfx::rect({x, y + 3, 11, 11}, 3, c); put(name, x + 19, y + 8, 13, 600, off ? QUIET : TEXT); put(human(sums[t]).s, x + r.w, y + 8, 12.5f, 500, MUTED, RIGHT); gfx::rect({x, y + 20, r.w, 4}, 2, TRACK); gfx::rect({x, y + 20, max(4.f, glide(key(info[t].title, 7), share(sums[t], m.size) * r.w, 9)), 4}, 2, c); y += 33; }
        tip(cell, T(chosen == t ? "Показать всё" : "Оставить на карте только это"));
        if (hit(cell)) { Filter f = filter; (look.byAge ? f.age : f.type) = chosen == t ? -1 : t; (look.byAge ? f.type : f.age) = -1; apply_filter(f, filterText.s); }
    }
    return y;
}
static float extra_row(Rect r, const char* name, u64 size, bool& on, const char* hint) {  // «Свободно» и «Не видно»: показать плиткой
    const Rect cell = {r.x - 8, r.y, r.w + 16, 25}; const bool lit = over(cell); if (lit) gfx::rect(cell, 8, CARD);
    const bool shown = on && view == TILES; glyph(EYE, r.x + 6, r.y + 12.5f, shown ? SUN : lit ? MUTED : rgb(0x4b535f)); put(name, r.x + 19, r.y + 12, 13, 600, shown ? TEXT : MUTED); put(human(size).s, r.x + r.w, r.y + 12, 12.5f, 500, MUTED, RIGHT); tip(cell, hint); if (hit(cell)) { on = !shown; if (view != TILES) view = TILES; redraw(); }
    return r.y + 27;
}
static void side_panel(Rect r, Rect m) {
    static float want = 0, room_; const float bottom = r.y + r.h; const int n = spoken_of(m); const bool shot = r.h > 470 || nodes[n].kin < 0, aiming = over({r.x - 8, r.y, r.w + 16, r.h}) && room_ == r.h;
    if (!aiming || want <= 0) { want = details_height(n, shot); room_ = r.h; }  // пока целятся в строку ниже, панель не меняет высоту
    const float tall = glide(key("details"), want, 16); details({r.x, r.y, r.w, tall}, n, shot);
    float y = r.y + tall + 12; const int was = look.byAge; look.byAge = segments(r.x + r.w - 4, y, MODES, 2, look.byAge, true); put(T("Из чего"), r.x + 12, y + 16, 13.5f, 700, WHITE, LEFT, r.w - segments_width(MODES, 2) - 24); if (was != look.byAge) { Filter f = filter; if (f.type >= 0 || f.age >= 0) { f.type = f.age = -1; apply_filter(f, filterText.s); } redraw(); }
    y = legend({r.x + 12, y + 43, r.w - 24, 0}, false, bottom) + 2;
    if (root == 0 && disk.total && !os::scanning() && !filtered) {
        if (y + 27 < bottom) y = extra_row({r.x + 12, y, r.w - 24, 0}, T("Свободно"), free_space(), showFree, T("Показать плиткой на карте"));
        if (const u64 u = unseen(); u > disk.used / 200 && y + 27 < bottom) { bool open = showHidden; y = extra_row({r.x + 12, y, r.w - 24, 0}, T("Не видно"), u, open, T("Занято, но файлов там не видно. Нажми, чтобы узнать больше")); if (open != showHidden) { showHidden = open; if (open) modal_want = ADMIN; redraw(); } }
    }
    y += 10; const int was_ = pointed; pointed = -1; if (!topCount || y + 54 > bottom) { if (was_ >= 0) repaint = true; return; }
    put(T("Самое тяжёлое"), r.x + 12, y + 7, 13.5f, 700, WHITE); y += 24;
    for (int i = 0; i < topCount && y + 24 < bottom; i++, y += 27) {
        const int f = top[i]; if (gone(f)) continue;
        const Rect line = {r.x + 4, y - 4, r.w - 8, 26}; if (over(line)) { gfx::rect(line, 7, CARD); pointed = f; if (in.menu) open_file_menu(f); } const Label size = human(nodes[f].size); const float sw = gfx::width(size.s, 12.5f, 600); file_icon(nodes[f].type, color_of(f), r.x + 20, y + 9); put(title_of(f), r.x + 36, y + 8, 12.5f, 500, sel == f ? SUN : piled(f) ? QUIET : TEXT, LEFT, r.w - sw - 58); put(size.s, r.x + r.w - 12, y + 8, 12.5f, 600, MUTED, RIGHT); if (hit(line)) sel = sel == f ? -1 : f;
    }
    if (pointed != was_) repaint = true;
}

// ---------- Страница карты ----------
static const char* trouble() {  // почему не открылось
    const int e = os::scan_error(); static Str<160> s; if (!e || os::scanning()) return nullptr;
    s = Str<160>(e == 5 ? T("Windows сюда не пускает") : e == 21 ? T("Диск не готов. Вставь его и попробуй ещё раз") : e == 2 || e == 3 ? T("Такой папки больше нет") : T("Не открылось, код Windows")); if (e != 5 && e != 21 && e != 2 && e != 3) s.add(" ").add((i64)e);
    return s.s;
}
static void map_page(Rect a) {
    float y = top_bar(a); if (typing) in.key = 0;  // пока печатают, стрелки и пробел принадлежат строке поиска
    if (query.n) { find_page(a); return; }
    y = filter_row(a, y); const bool panel = a.w >= 740, hint = view == TILES && !knowsMap && finished; const float side = panel ? 246.f : 0, foot = (hint ? 30.f : 0) + (panel ? 0 : 32); const Rect m = {a.x + 10, y, a.w - side - 20 - (panel ? 6 : 0), max(40.f, a.y + a.h - y - foot - 10)};
    const bool empty = !weight(root);
    if (empty && os::scanning()) note(m, T("Читаю…"), T("Карта появится через мгновение"));
    else if (empty) { const char* why = root ? nullptr : trouble(); note(m, T(why ? "Не открылось" : "Тут пусто"), why ? why : T(filtered ? "Под такой фильтр ничего не подходит" : "В этой папке ничего не занимает место")); }
    else if (view == LIST) tree_page(m); else if (view == RINGS) rings_page(m); else tiles_page(m);
    float low = m.y + m.h + 7;
    if (hint) {  // самая полная подсказка из тех, что помещаются целиком
        static const char* const SAY[] = {"Клик раскрывает папку, двойной заходит внутрь, колесо приближает, правая кнопка открывает меню", "Клик раскрывает папку, двойной заходит внутрь, правая кнопка открывает меню", "Клик раскрывает папку, двойной заходит внутрь", "Клик раскрывает папку"};
        const char *s = "", *ok = T("Понятно"); const float bw = gfx::width(ok, 12.5f, 600) + 20, room = m.w - bw - 20; float tw = 0; for (const char* v : SAY) { s = T(v); tw = gfx::width(s, 12.5f, 500); if (tw <= room) break; }
        tw = min(tw, room); put(s, m.x + 6, low + 11, 12.5f, 500, MUTED, LEFT, tw + 2); const Rect b = {m.x + 14 + tw, low - 1, bw, 25}; gfx::rect(b, 8, over(b) ? CARD3 : CARD2); put(ok, b.x + bw / 2, b.y + 12, 12.5f, 600, WHITE, CENTER); if (hit(b)) { knowsMap = true; redraw(); } low += 30; }
    if (panel) { hovered = -1; side_panel({a.x + a.w - side - 10, y, side, a.y + a.h - y - 10}, m); } else { const float mw = segments_width(MODES, 2); const int was = look.byAge; look.byAge = segments(a.x + a.w - 14, low - 4, MODES, 2, look.byAge, true); if (was != look.byAge) redraw(); if (!empty) legend({a.x + 14, low - 1, a.w - 40 - mw, 26}, true, 0); }
}

// ---------- Боковая панель и меню дисков ----------
static u64 advice_total() { u64 s = 0; for (int i = 0; i < adviceCount; i++) if (advice[i].safe) s += advice[i].size; return s; }
static const char* const TITLE[PAGES] = {"Карта", "Что убрать", "Копии", "Что выросло"};
static u64 total_of(int p) { return os::scanning() ? 0 : p == ADVICE ? advice_total() : p == COPIES ? copies_total() : p == GROWN ? grown_total() : 0; }
static void open_page(Page p) { if (page != p || query.n) opened = 0; const bool back = page != MAP && p == MAP; page = p; query.clear(); typing = false; sel = hot = -1; if (p == COPIES && os::demo) os::find_copies(); if (back) redraw(); }
static void icon(int kind, float x, float y, u32 c) {
    if (kind == MAP) { gfx::rect({x, y, 9, 11}, 2, c); gfx::rect({x + 11, y, 6, 6}, 2, c); gfx::rect({x + 11, y + 8, 6, 9}, 2, c); gfx::rect({x, y + 13, 9, 4}, 1.5f, c); }
    if (kind == ADVICE) { gfx::rect({x + 1, y + 2.5f, 15, 2.2f}, 1, c); gfx::rect({x + 6, y, 5, 2.2f}, 1, c); gfx::stroke({x + 2.5f, y + 6, 12, 11}, 2.5f, 1.8f, c); gfx::line(x + 6.7f, y + 9, x + 6.7f, y + 14, 1.6f, c); gfx::line(x + 10.3f, y + 9, x + 10.3f, y + 14, 1.6f, c); }
    if (kind == COPIES) { gfx::stroke({x, y, 12, 12}, 3, 1.8f, c); gfx::rect({x + 5, y + 5, 12, 12}, 3, c); }
    if (kind == GROWN) { gfx::rect({x, y + 11, 4.4f, 6}, 1.5f, c); gfx::rect({x + 6.3f, y + 6, 4.4f, 11}, 1.5f, c); gfx::rect({x + 12.6f, y, 4.4f, 17}, 1.5f, c); }
}
static u64 pile_shown() { const float mb = (float)(pileSize >> 20), v = glide(key("pile"), mb, 12); return v == mb ? pileSize : (u64)v << 20; }  // число добегает до точного
static void languages(float x, float y) { for (int i = 0; i < 3; i++) { const Rect r = {x + (float)i * 30, y, 28, 22}; if (i == lang) gfx::rect(r, 6, CARD2); put(LANGS[i], r.x + 14, r.y + 10.5f, 11.5f, 600, i == lang ? WHITE : over(r) ? TEXT : QUIET, CENTER); if (hit(r)) choose_language(i); } }
static void sidebar(float wide) {
    gfx::rect({0, 0, wide, h}, 0, PANEL); const float x = 20, box = wide - 40; const bool busy = os::scanning(); const u64 seen_ = nodes[0].size, used = disk.total && !busy ? disk.used : seen_;
    const Rect head = {9, 11, wide - 18, 74}, stop = {wide - 42, 48, 24, 24}; const float part = glide(key("gauge"), (busy ? min(.99f, share(seen_, disk.used)) : share(used, disk.total)) * 100, 8) / 100;
    gfx::rect(head, 12, blend(CARD, CARD2, glide(key("disk"), over(head) || modal == DISK_MENU ? 1.f : 0))); put(disk.name.s, x, 32, 16, 700, WHITE, LEFT, box - 20); chevron(wide - 26, 32, glide(key("menu"), modal == DISK_MENU ? -1.f : 1.f), TEXT);
    if (busy) { put(Label(T("Проверяю")).add(": ").add(human(seen_).s).s, x, 52, 12.5f, 600, SUN, LEFT, box - 30); cross(stop.x + 12, stop.y + 8, 3.8f, over(stop) ? WHITE : MUTED); tip(stop, T("Остановить проверку")); if (disk.total) meter({x, 67, box, 6}, part, SUN); else { const float at = (sine(in.now * 2.2f) + 1) / 2 * (box - 40); gfx::rect({x, 67, box, 6}, 3, TRACK); gfx::rect({x + at, 67, 40, 6}, 3, SUN); repaint = true; } }
    else if (disk.total) { put(Label(human(used).s).add(" ").add(T("из")).add(" ").add(human(disk.total).s).s, x, 52, 12.5f, 500, MUTED, LEFT, box); gfx::rect({x, 67, box, 6}, 3, rgb(0x343a44)); gfx::rect({x, 67, max(6.f, box * min(1.f, part)), 6}, 3, part > .9f ? BAD : SUN); }
    else put(human(used).s, x, 54, 13, 500, MUTED);
    if (busy && over(stop)) { if (hit(stop)) os::stop(); } else if (hit(head)) { modal_want = DISK_MENU; read_disks(); }
    const float first_ = 100, step_ = 43; if (!query.n) gfx::rect({9, first_ + glide(key("nav"), (float)page * step_, 20), wide - 18, 39}, 10, CARD2);
    for (int p = 0; p < PAGES; p++) {
        const float y = first_ + (float)p * step_; const Rect r = {9, y, wide - 18, 39}; const bool on = p == page && !query.n; if (!on && over(r)) gfx::rect(r, 10, CARD);
        icon(p, x, y + 11, on ? SUN : MUTED); const u64 t = total_of(p); const Label size = human(t); const float sw = t ? gfx::width(size.s, 12, 600) + 8 : 0; put(T(TITLE[p]), x + 29, y + 19, 14, 600, on ? WHITE : TEXT, LEFT, box - 29 - sw);
        if (t) put(size.s, wide - 20, y + 19, 12, 600, p == GROWN ? WARN : GOOD, RIGHT);
        if (hit(r)) open_page((Page)p);
    }
    languages(x - 6, h - 52); if (os::admin()) { glyph(SHIELD, x + box - 2, h - 42, SUN); tip({x + box - 14, h - 54, 24, 24}, T("Открыта с правами администратора")); } put(T(ABOUT), x, h - 18, 11.5f, 500, QUIET, LEFT, box + 10);
    const float going = os::recycle_progress(), t = glide(key("card"), pileCount ? 1.f : 0, 14); if (t < .02f) return;
    const Rect r = {9, h - 188 + (1 - t) * 40, wide - 18, 124}; if (r.y < first_ + step_ * (float)PAGES) return;
    gfx::rect(r, 13, faint(CARD, t)); if (!pileCount) return;
    put(T(going >= 0 ? "Убираю в корзину" : "Стопка на удаление"), r.x + 13, r.y + 20, 13, 600, faint(MUTED, t), LEFT, r.w - 60); put(grouped(pileCount).s, r.x + r.w - 13, r.y + 20, 13, 600, faint(MUTED, t), RIGHT); put(human(pile_shown()).s, r.x + 13, r.y + 48, 23, 700, faint(WHITE, t));
    if (t < .9f) return;
    if (going >= 0) { meter({r.x + 13, r.y + 88, r.w - 26, 8}, glide(key("going"), max(.03f, going) * 100, 9) / 100, SUN); return; }
    if (button({r.x + 11, r.y + 77, r.w - 60, 36}, T("В корзину"), 1) || hit({r.x, r.y, r.w, 66})) modal_want = ASK;
    const Rect c = {r.x + r.w - 43, r.y + 77, 33, 36}; if (button(c, "", 0, true, PLAIN)) clear_pile();
    cross(c.x + c.w / 2, c.y + c.h / 2, 5, TEXT); tip(c, T("Вернуть всё из стопки"));
}
static void drive_card(Rect r, const Drive& d, bool now, float t) {
    const float part = share(d.used, d.total), mid = r.y + r.h / 2; const bool lit = over(r), low = r.h < 50; gfx::rect(r, 12, faint(blend(now ? CARD2 : CARD, rgb(0x363d48), glide(key(d.root.s, (int)r.w), lit ? 1.f : 0, 18)), t));
    drive_icon(r.x + 26, mid, d.usb, faint(now ? SUN : TEXT, t)); put(d.name.s, r.x + 50, low ? mid : mid - 12, 15, 700, faint(WHITE, t));
    const Str<400> left = with("свободно %", human(d.total - min(d.total, d.used)).s); put(left.s, r.x + r.w - 16, low ? mid : mid - 12, 12.5f, 600, faint(part > .9f ? WARN : MUTED, t), RIGHT);
    const float nx = r.x + 58 + gfx::width(d.name.s, 15, 700), room = r.x + r.w - 26 - gfx::width(left.s, 12.5f, 600) - nx; if (room > 24) put(d.note.s, nx, low ? mid : mid - 11.5f, 12.5f, 500, faint(QUIET, t), LEFT, room);
    if (!low) { gfx::rect({r.x + 50, mid + 7, r.w - 66, 6}, 3, faint(rgb(0x39404b), t)); gfx::rect({r.x + 50, mid + 7, max(6.f, (r.w - 66) * part * t), 6}, 3, faint(part > .9f ? BAD : SUN, t)); }
}
static float rise; static Modal shownModal;  // 0..1, как далеко раскрылось меню или вопрос
static float rising() { rise = calm ? 1 : min(1.f, rise + in.dt * 6.5f); if (rise < 1) repaint = true; return ease(rise); }
static bool dismissed(Rect r) { return (click && !over(r)) || (in.menu && !over(r)) || in.key == KEY_ESC; }
static void disk_menu() {
    const bool boss = !os::demo && !os::admin(); const int extra = (diskCount > 1) + (os::demo ? 0 : 3) + boss; const float x = 9, y = 90, box = min(370.f, w - 16), each = clamp((h - y - 64 - (float)extra * 38) / (float)max(1, diskCount), 34.f, 64.f), tall = 14 + (float)diskCount * each + (float)extra * 38;
    const float k = rising(); const Rect r = {x, y - (1 - k) * 10, box, tall * (.6f + .4f * k)}; gfx::rect({r.x - 6, r.y - 2, r.w + 12, r.h + 12}, 20, rgba(0x000000, .28f * k)); gfx::rect(r, 15, faint(PANEL, k)); gfx::stroke(r, 15, 1, faint(EDGE, k)); gfx::clip(r);
    float at = r.y + 7; int act = -1; const Drive* here = everything ? root > 0 ? drive_of(root) : nullptr : nullptr;
    for (int i = 0; i < diskCount; i++, at += each) { const Rect c = {r.x + 7, at, box - 14, each - 5}; drive_card(c, disks[i], everything ? here == &disks[i] : disks[i].root == disk.root, k); if (hit(c)) act = i; }
    const auto line = [&](const char* s, Glyph g, int id, bool on) { const Rect c = {r.x + 7, at, box - 14, 35}; if (over(c)) gfx::rect(c, 9, CARD); glyph(g, c.x + 20, c.y + 17.5f, on ? SUN : MUTED); put(s, c.x + 42, c.y + 17, 13.5f, 600, on ? SUN : TEXT, LEFT, c.w - 54); if (hit(c)) act = id; at += 38; };
    if (diskCount > 1) line(T("Все диски сразу"), DISKS, 100, everything && !root);
    if (!os::demo) { line(T("Выбрать папку"), OPEN_FOLDER, 101, false); line(T("Проверить заново, F5"), AGAIN, 102, false); line(T("Сохранить список в файл, Ctrl+S"), SAVE, 103, false); }
    if (boss) line(T("Открыть от администратора"), SHIELD, 104, false);
    gfx::unclip(); if (act < 0) { if (dismissed(r)) modal = NOTHING; return; }
    modal = NOTHING; repaint = true;
    if (act == 101) pick(); else if (act == 102) again(); else if (act == 103) save_list(); else if (act == 104) as_admin();
    else if (act == 100) { if (everything) { page = MAP; enter(0); } else scan_all(); }
    else if (everything) { for (int c = nodes[0].child; c >= 0; c = nodes[c].next) if (starts(name_of(c), disks[act].root.s)) { page = MAP; enter(c); break; } }  // уже посчитан, открываем сразу
    else if (disks[act].root == disk.root) { page = MAP; enter(0); } else { comeBack.clear(); begin_scan(Drive(disks[act])); }
}
static void file_menu() {
    const int n = target.node; if (gone(n)) { modal = NOTHING; return; }
    struct Item { const char* s; Glyph g; int act; bool on; } items[8]; int k = 0; const bool dir = nodes[n].kin >= 0, mine = piled(n); const char* no = n > 0 ? blocked(n) : T("Это целый диск"); const Tile* t = page == MAP && view == TILES ? tile_of(n) : nullptr;
    if (page != MAP || query.n) items[k++] = {T("Показать на карте"), EYE, 1, true}; else if (dir && n != root) items[k++] = {T("Зайти внутрь"), ENTER, 2, true};
    if (t && dir && !mine) items[k++] = {T(t->kind == OPEN ? "Свернуть на карте" : "Раскрыть на карте"), t->kind == OPEN ? FOLDUP : UNFOLD, 3, true};
    items[k++] = {T("Показать в Проводнике"), EXPLORER, 4, true}; items[k++] = {T("Скопировать путь"), COPY, 5, true}; items[k++] = {T(mine ? "Убрать из стопки" : "В стопку на удаление"), PILE, 6, !no && !busy_removing() && (!mine || nodes[n].mark == PILED)}; if (!os::demo && !os::admin() && n > 0) items[k++] = {T("Ещё действия Windows…"), WINDOWS, 7, true};
    const float grow = rising(), box = 264, why = no ? (float)rows_of(no, box - 34, 12, 3) * 17 + 12 : 0, tall = 44 + (float)k * 34 + why; const Rect r = {clamp(target.x + 2, 6.f, max(6.f, w - box - 8)), clamp(target.y + 2, 6.f, max(6.f, h - tall - 8)), box, tall};
    gfx::rect({r.x - 5, r.y - 1, r.w + 10, r.h + 10}, 17, rgba(0x000000, .3f * grow)); gfx::rect(r, 13, faint(PANEL, grow)); gfx::stroke(r, 13, 1, faint(EDGE, grow)); file_icon(nodes[n].type, faint(color_of(n), grow), r.x + 20, r.y + 20); const Label size = human(weight(n)); put(title_of(n), r.x + 37, r.y + 19, 13, 700, faint(WHITE, grow), LEFT, box - 62 - gfx::width(size.s, 12.5f, 600)); put(size.s, r.x + box - 14, r.y + 19, 12.5f, 600, faint(MUTED, grow), RIGHT);
    int act = 0; for (int i = 0; i < k; i++) { const Rect c = {r.x + 5, r.y + 39 + (float)i * 34, box - 10, 33}; const bool lit = items[i].on && over(c); if (lit) gfx::rect(c, 8, CARD2); glyph(items[i].g, c.x + 17, c.y + 16.5f, faint(items[i].on ? lit ? SUN : MUTED : rgb(0x454c57), grow)); put(items[i].s, c.x + 36, c.y + 16, 13.5f, 500, faint(items[i].on ? TEXT : rgb(0x626b77), grow), LEFT, box - 56); if (items[i].on && hit(c)) act = items[i].act; }
    if (no) wrap(no, r.x + 17, r.y + 39 + (float)k * 34 + 14, box - 34, 12, QUIET, 3);
    if (!act) { if (dismissed(r)) modal = NOTHING; return; }
    modal = NOTHING; repaint = true; static Path p; if (!path_of(n, p)) return;
    if (act == 1) reveal(n); else if (act == 2) enter(n); else if (act == 3) unfold(n); else if (act == 4) os::show(p.s); else if (act == 5) { os::copy_text(p.s); say(T("Путь скопирован")); } else if (act == 6) toggle(n); else later = [] { os::system_menu(p.s, target.x, target.y); };
}

// ---------- Вопросы ----------
static Rect window_(float box, float tall) {  // окошко посередине
    const float k = rising(); gfx::rect({0, 0, w, h}, 0, rgba(0x0a0c0e, .72f * k)); box = min(box, w - 24); tall = min(tall, h - 20); const Rect r = {(w - box) / 2, (h - tall) / 2 + (1 - k) * 22, box, tall}; gfx::rect(r, 16, faint(CARD, k)); gfx::stroke(r, 16, 1, faint(EDGE, k)); return r;
}
// Кто из стопки живёт в папках программ: называю установленные по имени и жду галочку. Список программ читает Windows, поэтому считаю один раз на стопку.
static struct { u32 sign = 0; int risky = 0, alive = 0; Str<400> names; bool sure = false; float seen_ = -9; } care;
static void consider() {
    u32 sign = (u32)pileCount * 2654435761u; for (int i = 0; i < pileCount; i++) sign = (sign ^ (u32)pile[i]) * 16777619u;
    const bool opened_ = in.now - care.seen_ > .4f; care.seen_ = in.now; if (opened_) care.sure = false;
    if (!opened_ && sign == care.sign) return;
    care.sign = sign; care.risky = care.alive = 0; care.names.clear(); os::weigh(pile, pileCount);
    for (int i = 0; i < pileCount; i++) { Path p; Label name; if (!risky(pile[i]) || !path_of(pile[i], p)) continue; care.risky++; if (care.risky > 40 || !os::installed(p.s, name) || has_letters(care.names.s, name.s)) continue; if (care.alive++ < 3) care.names.add(care.alive > 1 ? ", «" : "«").add(name.s).add("»"); }
}
static void ask() {
    if (!pileCount) { modal = NOTHING; return; }
    consider(); const int need = os::weighed(); const char* warn = !care.risky ? nullptr : care.alive ? T("Тут есть установленные программы. Их лучше убрать через «Приложения», иначе останутся хвосты") : T("Это из папок программ. В списке установленных их нет, но лучше проверь");
    const float box = min(520.f, w - 24), warnTall = warn ? (float)(rows_of(warn, box - 74, 13, 3) + (care.alive ? 1 : 0)) * 18 + 20 + 34 : 0, extra = warnTall + (need ? warn ? 30.f : 26.f : 0);
    const int rows = min(pileCount, max(2, min(8, (int)((h - 220 - extra) / 32)))); const Rect r = window_(520, 176 + (float)rows * 32 + extra); put(with("Убрать %?", human(pileSize).s).s, r.x + 24, r.y + 34, 21, 700, WHITE); put(os::demo ? T("Это пример, настоящих файлов тут нет.") : T("Всё уйдёт в корзину Windows, оттуда можно вернуть."), r.x + 24, r.y + 62, 13.5f, 500, MUTED, LEFT, r.w - 48);
    List l = begin({r.x + 14, r.y + 82, r.w - 22, (float)rows * 32 + 4}, &scroll[PAGES + 1]); int out = -1;
    for (int i = max(0, (int)(scroll[PAGES + 1].at / 32)); i < pileCount; i++) {
        const float y = l.y + (float)i * 32; if (y > l.r.y + l.r.h) break;
        const int n = pile[i]; const Rect c = {l.r.x, y, l.r.w - 12, 31}, x = {c.x + c.w - 30, y + 3, 26, 25}; if (over(c)) gfx::rect(c, 8, CARD2);
        const Label size = human(nodes[n].size); Path p; where(n, p); const float tw = min(c.w * .5f, gfx::width(title_of(n), 13, 600)), sw = gfx::width(size.s, 13, 600); file_icon(nodes[n].type, color_of(n), c.x + 19, y + 15); put(title_of(n), c.x + 36, y + 15, 13, 600, TEXT, LEFT, tw + 2); if (const float room = c.w - tw - sw - 104; room > 30) put(p.s, c.x + 46 + tw, y + 15.5f, 11.5f, 500, QUIET, LEFT, room);
        put(size.s, c.x + c.w - 38, y + 15, 13, 600, MUTED, RIGHT); cross(x.x + 13, x.y + 12.5f, 3.6f, over(x) ? WHITE : QUIET); tip(x, T("Убрать из стопки")); if (hit(x)) out = i;
    }
    l.y += (float)pileCount * 32; end(l); if (out >= 0) { unpile(out); redraw(); return; }
    float y = r.y + 92 + (float)rows * 32;
    if (warn) {
        const Rect c = {r.x + 16, y, r.w - 32, warnTall - 8}; gfx::rect(c, 10, rgba(0xffa657, .1f)); float ty = c.y + 17; wrap(warn, c.x + 14, ty, c.w - 28, 13, WARN, 3); ty += (float)rows_of(warn, box - 74, 13, 3) * 18; if (care.alive) { put(care.names.s, c.x + 14, ty, 13, 700, TEXT, LEFT, c.w - 28); ty += 18; }
        const Rect t = {c.x + 6, ty - 3, c.w - 12, 30}; const bool lit = over(t); if (lit) gfx::rect(t, 8, rgba(0xffffff, .05f)); const Rect b = {t.x + 8, t.y + 6, 18, 18}; gfx::rect(b, 5, care.sure ? SUN : DARK); if (!care.sure) gfx::stroke(b, 5, 1.3f, lit ? MUTED : QUIET); else tick(b.x + 9, b.y + 9, 4.4f, INK);
        put(T("Понимаю, эти программы могут перестать работать"), b.x + 28, t.y + 14.5f, 13, 600, TEXT, LEFT, t.w - 44); if (hit(t)) care.sure = !care.sure; y += warnTall + 4;
    }
    if (need) { glyph(SHIELD, r.x + 32, y + 6, SUN); put(need == pileCount ? T("Нужны права администратора") : with("Права администратора нужны для % из них", grouped(need).s).s, r.x + 48, y + 5.5f, 13, 600, TEXT, LEFT, r.w - 72); }
    const bool ready_ = !warn || care.sure; const char *yes = T("В корзину"), *no = T("Отмена"); const float yw = max(126.f, button_width(yes, need > 0)), nw = button_width(no); const bool go = button({r.x + r.w - yw - 20, r.y + r.h - 56, yw, 38}, yes, 1, ready_, need ? SHIELD : PLAIN) || (ready_ && in.key == KEY_ENTER), back = button({r.x + r.w - yw - nw - 30, r.y + r.h - 56, nw, 38}, no);
    if (go) { modal = NOTHING; os::recycle(pile, pileCount, need > 0); repaint = true; } else if (back || dismissed(r)) modal = NOTHING;
}
static void retry_as_admin() {  // то, на что не хватило прав, ещё раз, уже через окно Windows
    modal = NOTHING; if (busy_removing()) return;
    clear_pile(); for (int i = 0; i < againCount; i++) add_pile(again_[i]);
    if (pileCount) os::recycle(pile, pileCount, true);
    repaint = true;
}
static void report() {  // что убрать не вышло
    static const char* const WHY[] = {"", "", "занят другой программой", "изменился после проверки, посмотри ещё раз", "Windows не разрешила", "не поместится в корзину, а мимо неё не удаляю", "нужны права администратора", "права дал другой человек, его корзины ты не увидишь"};
    const bool boss = againCount > 0 && !os::admin(); const int rows = min(failedCount, max(2, min(7, (int)((h - 210) / 46)))); const Rect r = window_(540, 168 + (float)rows * 46); put(removedSize ? with("Убрал %, но не всё", human(removedSize).s).s : T("Не вышло убрать"), r.x + 24, r.y + 34, 21, 700, WHITE); put(Label(T("Осталось на месте")).add(": ").add(grouped(failedAll).s).s, r.x + 24, r.y + 62, 13.5f, 500, MUTED);
    List l = begin({r.x + 14, r.y + 82, r.w - 22, (float)rows * 46 + 4}, &scroll[PAGES + 2]);
    for (int i = 0; i < failedCount; i++) { const Rect c = {l.r.x, l.y, l.r.w - 12, 44}; l.y += 46; if (!seen(l, c.y, 46)) continue; const int n = failed[i].node; const Label size = human(nodes[n].size); file_icon(nodes[n].type, color_of(n), c.x + 19, c.y + 22); put(title_of(n), c.x + 38, c.y + 14, 13, 600, TEXT, LEFT, c.w - 60 - gfx::width(size.s, 13, 600)); put(size.s, c.x + c.w - 8, c.y + 14, 13, 600, MUTED, RIGHT); put(T(WHY[failed[i].why]), c.x + 38, c.y + 32, 12, 500, failed[i].why == RIGHTS && boss ? SUN : WARN, LEFT, c.w - 50); }
    end(l); const char *ok = T("Понятно"), *more = T("Удалить от администратора"); const float mw = boss ? min(r.w - 40 - button_width(ok), button_width(more, true) + 8) : 0, bw = boss ? button_width(ok) : max(110.f, button_width(ok)), by = r.y + r.h - 54;
    if (boss && button({r.x + r.w - mw - 20, by, mw, 38}, more, 1, true, SHIELD)) { retry_as_admin(); return; }
    if (button({r.x + r.w - bw - (boss ? mw + 30 : 20), by, bw, 38}, ok, boss ? 0 : 1) || dismissed(r) || in.key == KEY_ENTER) modal = NOTHING;
}
static void admin_window() {
    const bool boss = os::admin() || os::demo; const char* text = boss ? T("Это записи самой файловой системы, точки восстановления и место, которое Windows держит про запас. Файлов там нет, убрать их нельзя.") : T("Windows прячет чужие и служебные папки. Если открыть SpaceBro от администратора, он посчитает и их. Удалять системное он всё равно не даст.");
    const float tall = 138 + (float)rows_of(text, min(452.f, w - 72), 13.5f, 6) * 18.5f; const Rect r = window_(500, tall); put(Label(T("Не видно")).add(" ").add(human(unseen()).s).s, r.x + 24, r.y + 34, 21, 700, WHITE); wrap(text, r.x + 24, r.y + 66, r.w - 48, 13.5f, MUTED, 6);
    const char *yes = T(boss ? "Понятно" : "Открыть от администратора"), *no = T("Не сейчас"); const float yw = min(r.w - 40, button_width(yes, !boss) + 10), nw = button_width(no); const bool go = button({r.x + r.w - yw - 20, r.y + r.h - 56, yw, 38}, yes, 1, true, boss ? PLAIN : SHIELD), back = !boss && button({r.x + r.w - yw - nw - 30, r.y + r.h - 56, nw, 38}, no);
    if (go) { modal = NOTHING; if (!boss) as_admin(); } else if (back || dismissed(r)) modal = NOTHING;
}
static Rect toast_rect() { const float room = toastBin ? gfx::width(T("Открыть корзину"), 13, 600) + 36 : 0, tw = min(w - 24, gfx::width(toast.s, 13.5f, 600) + 36 + room), x = picking ? (w - tw) / 2 : clamp(212 + (w - 212 - tw) / 2, 12.f, max(12.f, w - tw - 12)); return {x, h - 58, tw, 42}; }
static void show_toast() {
    const float left = toastEnd - in.now; if (left <= 0) return;
    const float t = calm ? 1 : ease(min((in.now - toastFrom) * 5, left * 5)), room = toastBin ? gfx::width(T("Открыть корзину"), 13, 600) + 36 : 0; if (t < 1) repaint = true; else wait_for(left - .2f);
    Rect r = toast_rect(); r.y += (1 - t) * 40; gfx::rect(r, 12, faint(rgb(0xf1f3f6), t)); put(toast.s, r.x + 18, r.y + 20.5f, 13.5f, 600, faint(rgb(0x191c21), t), LEFT, max(20.f, r.w - 30 - room));
    if (room > 0) { const Rect b = {r.x + r.w - room + 4, r.y + 5, room - 10, 32}; gfx::rect(b, 8, faint(over(b) ? EDGE : CARD, t)); put(T("Открыть корзину"), b.x + b.w / 2, b.y + 15.5f, 13, 600, faint(WHITE, t), CENTER); if (hit(b)) later = [] { os::open_bin(); }; }
}
static void show_fly(float tx, float ty) {
    if (fly.t >= 1) return;
    fly.t = min(1.f, fly.t + in.dt * 2.8f); repaint = true; const float t = ease(fly.t), s = 9 - 4 * t; if (fly.x < 0) return;
    gfx::rect({lerp(fly.x, tx, t) - s, lerp(fly.y, ty, t) - 60 * t * (1 - t) - s, s * 2, s * 2}, 4, SUN);
}

// ---------- Начало ----------
static void start_page() {
    const float box = min(620.f, w - 32), x = (w - box) / 2, each = clamp((h - 230) / (float)max(1, diskCount), 48.f, 84.f); float y = max(44.f, h * .5f - 74 - (float)diskCount * each / 2);
    const float t = arrive(); if (h > 350 + (float)diskCount * each) { y += 50; bro(x - 5, y - 122, 96, arrive(3, .16f, .5f)); }
    put("Space", x, y - (1 - t) * 10, 32, 700, faint(WHITE, t)); put("Bro", x + gfx::width("Space", 32, 700), y - (1 - t) * 10, 32, 700, faint(SUN, t)); y = wrap(T("Покажу, куда делось место. Выбери диск или папку, без спроса ничего не удалю."), x, y + 34, box, 14, MUTED, 2) + 10;
    for (int i = 0; i < diskCount; i++, y += each) { const float k = arrive(i + 1, .07f, .4f); const Rect r = {x + (1 - k) * 34, y, box, each - 8}; drive_card(r, disks[i], false, k); if (hit(r)) { comeBack.clear(); begin_scan(Drive(disks[i])); return; } }
    float bx = x; if (diskCount > 1) { const char* all = T("Все диски сразу"); const float bw = button_width(all) + 10; if (button({bx, y + 6, bw, 38}, all, 1)) { comeBack.clear(); scan_all(); return; } bx += bw + 10; }
    const char* one = T("Выбрать папку"); const float ow = button_width(one) + 10; if (button({bx, y + 6, ow, 38}, one, 0, !os::demo)) pick();
    if (const float room = x + box - bx - ow - 14; room > 120 && !os::demo) put(T("или перетащи её сюда"), bx + ow + 14, y + 25, 13, 500, QUIET, LEFT, room);
    languages(x - 6, h - 34); put(T(ABOUT), x + box, h - 23, 11.5f, 500, QUIET, RIGHT);
}

// ---------- Кадр ----------
static void keys() {
    if (in.key == KEY_FIND) { typing = true; if (page != MAP) open_page(MAP); }
    if (in.key == KEY_ESC) { if (query.n || typing) { query.clear(); typing = false; searchAt = -1; } else if (!filter.empty()) apply_filter(Filter(), ""); else sel = -1; }
    if (in.key == KEY_F5) again();
    if (in.key == KEY_SAVE) save_list();
    if (typing || query.n) return;
    if (in.key == KEY_PAST) step(-1);
    if (in.key == KEY_NEXT) step(1);
    if (in.key == KEY_BACK && page == MAP && nodes[root].parent >= 0) enter(nodes[root].parent);
    if (in.key == KEY_DEL && sel > 0) toggle(sel);
    if (in.key == KEY_COPY && sel >= 0) { Path p; if (path_of(sel, p)) { os::copy_text(p.s); say(T("Путь скопирован")); } }
    if ((in.key == KEY_MORE || in.key == KEY_LESS) && page == MAP && view == TILES) { look.detail = clamp(look.detail + (in.key == KEY_MORE ? 1 : -1), 1, DETAILS); redraw(); }
    if (in.key == KEY_MENU && sel >= 0 && page == MAP) { const Tile* t = view == TILES ? tile_of(sel) : nullptr; target = {sel, t ? board.x + t->r.x + t->r.w / 2 : w / 2, t ? board.y + t->r.y + min(40.f, t->r.h / 2) : h / 2}; modal_want = FILE_MENU; }
}
void app_frame(const Input& now, float width, float height) {
    in = now; w = width; h = height; opened += in.dt; nap = 0; zone = {-1e6f, -1e6f, 2e6f, 2e6f}; if (disksMoved) { disksMoved = false; read_disks(); }
    if (in.pressed) { pressX = in.x; pressY = lastY = in.y; dragging = false; }
    if (in.down && size_of(in.y - pressY) > 7) dragging = true;
    click = in.released && !dragging && size_of(in.x - pressX) < 8 && !(in.twice && in.now < settled);
    if (now.pressed || now.released || now.menu || now.key || now.typed[0] || now.wheel != 0) repaint = true;  // то, что изменил щелчок, видно со следующего кадра
    if (picking) { start_page(); show_toast(); show_tip(); lastY = in.y; return; }
    follow(); const float side = 212; const Rect a = {side, 0, w - side, h};
    if (!ready) { sidebar(side); note(a, T("Открываю…"), disk.name.s); lastY = in.y; return; }
    filter_step_on(); if (os::recycle_progress() >= 1) take_result(); else if (busy_removing()) wait_for(.12f);
    static int table; const int saved = os::table_state(); if (saved == 1) wait_for(.3f); if (saved && saved != table) say(T(saved == 1 ? "Сохраняю список…" : saved == 2 ? "Список сохранён" : "Не вышло записать файл. Может, он открыт в другой программе?")); table = saved;
    hot = hovered = -1; const Input real = in; const bool pressed = click; const Modal was = modal; modal_want = NOTHING;
    if (modal != NOTHING) { in.x = in.y = -1000; in.key = 0; in.wheel = 0; in.menu = click = false; in.typed[0] = 0; }
    else { if (toastEnd > in.now && toast_rect().has(in.x, in.y)) { in.x = in.y = -1000; click = in.menu = false; } keys(); }
    if (page == MAP) map_page(a); else if (page == ADVICE) advice_page(a); else if (page == COPIES) copies_page(a); else grown_page(a);
    if (picking || !ready) { repaint = true; lastY = real.y; return; }  // только что начали новую проверку
    if (const float t = arrive(0, 0, .2f); t < 1) gfx::rect({side, 0, w - side, h}, 0, faint(BACK, 1 - t));  // страница проступает
    sidebar(side); show_fly(60, h - 130); if (hovered >= 0 && nodes[hovered].mark != GONE) hover_card(hovered);
    in = real; click = pressed;
    if (was != shownModal) { shownModal = was; rise = 0; }
    if (was == DISK_MENU) disk_menu(); else if (was == FILE_MENU) file_menu(); else if (was == ASK) ask(); else if (was == REPORT) report(); else if (was == ADMIN) admin_window();
    if (modal == NOTHING && modal_want != NOTHING) { modal = modal_want; for (int i = 1; i < 3; i++) scroll[PAGES + i] = {}; }
    if (modal != was) repaint = true;
    show_toast(); show_tip(); lastY = in.y;
}
