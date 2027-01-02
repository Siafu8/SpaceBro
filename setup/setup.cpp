// Окно установщика: выбор, ход работы, итог и удаление.
#include "setup.h"

int lang = EN;
const char* const APP_TITLE = PRODUCT.id;
static const auto& C = PRODUCT.look;
enum Page { CHOICE, RUN, END, BAD, REMOVE, GONE_ };
static Page page; static work::Plan plan; static work::Found found; static work::Start start_; static bool settings_, removing;
static Input in; static bool click; static float w, h, born; static u64 freeRoom; static bool closedDoor; static Path measured, shown;  // shown: что написать вместо пути, только для снимков

// ---------- Слова ----------
static const Say WORDS[] = {
    {"Папка", "Папка", "Folder"}, {"Изменить", "Змінити", "Change"}, {"Займёт %", "Займе %", "Takes %"}, {"на диске % свободно #", "на диску % вільно #", "# free on drive %"}, {"Не хватит места: нужно %", "Бракує місця: потрібно %", "Not enough space: % needed"},
    {"Только для меня", "Тільки для мене", "Just for me"}, {"Для всех на этом ПК", "Для всіх на цьому ПК", "For everyone on this PC"}, {"Права администратора не нужны", "Права адміністратора не потрібні", "No administrator rights needed"}, {"Windows спросит права администратора", "Windows запитає права адміністратора", "Windows will ask for administrator rights"},
    {"Ярлык на рабочем столе", "Ярлик на робочому столі", "Desktop shortcut"}, {"Ярлык в меню «Пуск»", "Ярлик у меню «Пуск»", "Start menu shortcut"}, {"Показывать в «Открыть с помощью»", "Показувати у «Відкрити за допомогою»", "Show in “Open with”"}, {"Есть в «Открыть с помощью»", "Є у «Відкрити за допомогою»", "Listed in “Open with”"}, {"Запускать вместе с Windows", "Запускати разом із Windows", "Start with Windows"},
    {"Установить", "Встановити", "Install"}, {"Обновить до %", "Оновити до %", "Update to %"}, {"Поставить заново", "Поставити наново", "Reinstall"}, {"Удалить", "Видалити", "Uninstall"}, {"Сейчас стоит %", "Зараз стоїть %", "Version % is installed"},
    {"Ставлю", "Ставлю", "Installing"}, {"Убираю", "Прибираю", "Removing"}, {"Готово", "Готово", "Done"}, {"Открыть %", "Відкрити %", "Open %"}, {"Закрыть", "Закрити", "Close"}, {"Отмена", "Скасувати", "Cancel"}, {"Ещё раз", "Ще раз", "Try again"}, {"Открыть папку", "Відкрити папку", "Open folder"},
    {"Не вышло", "Не вийшло", "It did not work"}, {"Убрать %?", "Прибрати %?", "Remove %?"}, {"Убрать", "Прибрати", "Remove"},
    {"Программы больше нет на этом компьютере.", "Програми більше немає на цьому комп'ютері.", "The app is no longer on this computer."}, {"Программа лежит здесь:", "Програма лежить тут:", "The app is here:"}, {"Запускается вместе с Windows", "Запускається разом із Windows", "Starts with Windows"}, {"Убрать можно в «Параметрах» Windows, раздел «Приложения».", "Прибрати можна в «Параметрах» Windows, розділ «Програми».", "To remove it, open Windows Settings, then Apps."},
    {"% сейчас открыта. Закрой её, и я продолжу.", "% зараз відкрита. Закрий її, і я продовжу.", "% is open right now. Close it and I will continue."}, {"Закрыть и продолжить", "Закрити й продовжити", "Close it and continue"},
    // Что происходит и что пошло не так
    {"Готовлю место", "Готую місце", "Preparing the folder"}, {"Распаковываю", "Розпаковую", "Unpacking"}, {"Ставлю на место", "Ставлю на місце", "Putting files in place"}, {"Добавляю ярлыки", "Додаю ярлики", "Adding shortcuts"}, {"Возвращаю как было", "Повертаю як було", "Putting everything back"}, {"Прибираю за собой", "Прибираю за собою", "Cleaning up"}, {"Убираю прежнюю версию", "Прибираю попередню версію", "Removing the previous version"}, {"Сейчас стоит %. Обновлю, данные и настройки останутся.", "Зараз стоїть %. Оновлю, дані й налаштування лишаться.", "Version % is installed. It will be updated, your data and settings stay."},
    {"Файл установщика повреждён. Скачай его ещё раз.", "Файл встановлювача пошкоджено. Завантаж його ще раз.", "The installer file is damaged. Download it again."}, {"В эту папку нельзя записать. Выбери другую.", "У цю папку не можна записати. Вибери іншу.", "I can't write to this folder. Choose another one."}, {"На диске не хватило места. Прежняя версия не тронута.", "На диску забракло місця. Попередню версію не зачеплено.", "The drive ran out of space. The previous version is untouched."},
    {"Не смог заменить файлы: их держит другая программа. Прежняя версия не тронута.", "Не зміг замінити файли: їх тримає інша програма. Попередню версію не зачеплено.", "Could not replace the files, another app is using them. The previous version is untouched."}, {"Остановлено. Ничего не изменилось.", "Зупинено. Нічого не змінилося.", "Stopped. Nothing has changed."}, {"Часть файлов занята другой программой, они остались в папке.", "Частину файлів тримає інша програма, вони лишилися в папці.", "Some files are in use by another app, they stayed in the folder."}, {"Windows не дала записать программу в список установленных.", "Windows не дала записати програму до списку встановлених.", "Windows did not let me add the app to the installed list."},
    {"Б", "Б", "B"}, {"КБ", "КБ", "KB"}, {"МБ", "МБ", "MB"}, {"ГБ", "ГБ", "GB"},
};
static const char* T(const char* ru) { for (const Say& s : WORDS) { const char *a = s.ru, *b = ru; while (*a && *a == *b) a++, b++; if (*a == *b) return s.now(); } return ru; }
static Str<400> with(const char* ru, const char* value) { Str<400> s; for (const char* p = T(ru); *p; p++) if (*p == '%') s.add(value); else s.add(*p); return s; }
Str<40> work::human(u64 v) {
    static const char* const UNIT[] = {"Б", "КБ", "МБ", "ГБ"}; double n = (double)v; int u = 0; while (n >= 1000 && u < 3) { n /= 1024; u++; }
    Str<40> s; const i64 tenth = (i64)(n * 10 + .5); s.add(tenth / 10); if (u && tenth < 1000 && tenth % 10) s.add(lang == EN ? '.' : ',').add(tenth % 10); return s.add(" ").add(T(UNIT[u]));
}

// ---------- Мелкие детали ----------
static u32 faint(u32 c, float a) { return (c & ~255u) | (u32)((float)(c & 255) * clamp(a, 0.f, 1.f)); }
static bool over(Rect r) { return r.has(in.x, in.y); }
static int focus = -1, order; static bool byKeys;  // Tab ходит по кнопкам, пробел нажимает
static bool hit(Rect r, float round = 9) {
    const int me = order++; const bool mine = byKeys && focus == me; if (mine) gfx::stroke(r.inset(-3), round + 3, 2, C.accent);
    if (over(r)) { gfx::cursor(HAND); if (click) { focus = me; return true; } }
    return mine && in.key == KEY_SPACE;
}
static float glide(int id, float to, float speed = 14) { static float v[64]; static bool used[64]; if (!used[id]) { used[id] = true; v[id] = to; } const float d = to - v[id]; if (calm || (d < .004f && d > -.004f)) v[id] = to; else { v[id] += d * min(1.f, in.dt * speed); repaint = true; } return v[id]; }
static void put(const char* s, float x, float y, float size, int weight, u32 c, Align a = LEFT, float most = 0) { gfx::text(s, x, y, size, weight, c, a, most); }
static float wrap(const char* s, float x, float y, float box, float size, u32 c, int rows) {  // переносит по словам, возвращает, где закончил
    const float step = size * 1.42f; Str<600> line;
    for (const char* p = s; *p && rows > 0;) {
        Str<200> word; while (*p == ' ') p++;
        while (*p && *p != ' ') word.add(*p++);
        if (!word.n) break;
        Str<600> next = line; if (next.n) next.add(' ');
        next.add(word.s); if (line.n && gfx::width(next.s, size, 500) > box) { put(line.s, x, y, size, 500, c, LEFT, box + 4); y += step; rows--; line = Str<600>(word.s); } else line = next;
    }
    if (line.n && rows > 0) { put(line.s, x, y, size, 500, c, LEFT, box + 4); y += step; }
    return y;
}
static void tick(float x, float y, float s, u32 c) { gfx::line(x - s, y, x - s * .3f, y + s * .8f, 2, c); gfx::line(x - s * .3f, y + s * .8f, x + s, y - s * .8f, 2, c); }
static void shield(float x, float y, u32 c) { static const float P[][2] = {{0, -7}, {6, -4.6f}, {5.4f, 1.6f}, {0, 7}, {-5.4f, 1.6f}, {-6, -4.6f}, {0, -7}}; for (int i = 0; i < 6; i++) gfx::line(x + P[i][0], y + P[i][1], x + P[i + 1][0], y + P[i + 1][1], 1.7f, c); }
static bool button(Rect r, const char* s, bool main, int id, bool on = true, bool guard = false) {
    const float t = glide(id, on && over(r) ? 1.f : 0); const Rect d = on && over(r) && in.down ? r.inset(1) : r; const u32 ink = !on ? C.quiet : main ? C.ink : C.text;
    gfx::rect(d, 10, !on ? C.card : main ? blend(C.accent, rgb(0xffffff), t * .16f) : blend(C.card2, C.edge, t)); const float tw = gfx::width(s, 14, 600); if (guard) shield(d.x + d.w / 2 - tw / 2 - 11, d.y + d.h / 2, ink);
    put(s, d.x + d.w / 2 + (guard ? 9.f : 0), d.y + d.h / 2 - .5f, 14, 600, ink, CENTER, d.w - 16); return on && hit(r, 10);
}
static float wide(const char* s, float least) { return max(least, gfx::width(s, 14, 600) + 36); }
static bool check(float x, float& y, float box, const char* s, bool& on, int id) {
    const Rect r = {x - 8, y, box + 16, 32}; if (over(r)) gfx::rect(r, 8, faint(C.card, .8f)); const float t = glide(id, on ? 1.f : 0, 20); const Rect b = {x, y + 6, 20, 20};
    gfx::rect(b, 6, blend(C.side, C.accent, t)); if (t < .99f) gfx::stroke(b, 6, 1.5f, faint(over(r) ? C.muted : C.edge, 1 - t)); if (t > .05f) tick(b.x + 10, b.y + 10, 4.6f * t, C.ink);
    put(s, x + 32, y + 15.5f, 13.5f, 500, C.text, LEFT, box - 32); y += 34; if (hit(r, 8)) { on = !on; return true; } return false;
}
static int segments(Rect r, const char* const* names, int n, int at, int id) {
    gfx::rect(r, 10, C.side); const float one = (r.w - 6) / (float)n, x = glide(id, (float)at, 16); gfx::rect({r.x + 3 + one * x, r.y + 3, one, r.h - 6}, 8, C.card2); int out = at;
    for (int i = 0; i < n; i++) { const Rect c = {r.x + 3 + one * (float)i, r.y + 3, one, r.h - 6}; put(names[i], c.x + c.w / 2, c.y + c.h / 2 - .5f, 13, 600, i == at ? C.text : over(c) ? C.text : C.muted, CENTER, c.w - 10); if (hit(c, 8)) out = i; }
    return out;
}
static void languages(float right, float y) {
    static const char* const NAME[] = {"RU", "UK", "EN"}; float x = right - 102;
    for (int i = 0; i < 3; i++, x += 34) { const Rect r = {x, y, 32, 26}; if (i == lang) gfx::rect(r, 8, C.card2); put(NAME[i], r.x + 16, r.y + 12.5f, 12, 700, i == lang ? C.text : over(r) ? C.text : C.quiet, CENTER); if (hit(r, 8) && i != lang) { lang = plan.lang = i; repaint = true; } }
}
static void middle_cut(const char* s, float x, float y, float size, float box, u32 c) {  // у пути важны начало и конец
    if (gfx::width(s, size, 500) <= box) { put(s, x, y, size, 500, c); return; }
    const int n = len(s); for (int i = 3; i < n; i++) if (s[i] == '\\') { Str<920> t; t.add(s[0]).add(":\\…").add(s + i); if (gfx::width(t.s, size, 500) <= box) { put(t.s, x, y, size, 500, c); return; } }
    put(s, x, y, size, 500, c, LEFT, box);
}

// ---------- Страницы ----------
static void go(Page p) { page = p; born = in.now; focus = -1; }
static void measure() {  // в такую папку обычная программа писать не может: значит, ставим для всех и с правами
    if (measured == plan.folder) return;
    measured = plan.folder; if (!work::room(plan.folder.s, freeRoom, closedDoor)) { freeRoom = 0; closedDoor = false; } if (closedDoor && !work::boss()) plan.all = true;
}
static void launch() {
    plan.lang = lang; if (plan.all && !work::boss()) { if (work::raise(plan)) later = [] { app_close(); work::rest(); }; return; }
    removing = false; work::install(plan); go(RUN);
}
static float head(Rect r, const char* title, const char* more = nullptr) {
    static const u32* mark = work::icon(96, C.back); float x = r.x; if (mark) { gfx::image(mark, 96, 96, {r.x - 2, r.y, 44, 44}, true, 1); x += 54; }
    const float room = r.w - (x - r.x) - 112; put(title, x, r.y + 21, 25, 700, C.text, LEFT, room); if (more) put(more, x + min(room, gfx::width(title, 25, 700)) + 9, r.y + 25, 14, 600, C.quiet); languages(r.x + r.w, r.y + 8); return r.y + 66;
}
static Str<200> menu_words() { static const Say AT = {" у папок и дисков", " у папок і дисків", " for folders and drives"}; Str<200> s(lang == EN ? "“" : "«"); return s.add(PRODUCT.folders.now()).add(lang == EN ? "”" : "»").add(AT.now()); }
static void choice(Rect r) {
    measure(); const bool had = found.there || found.old, same_ = found.there && found.version == Str<40>(PRODUCT.version), tight = freeRoom && freeRoom < work::weight() + (16u << 20), guard = plan.all && !work::boss();
    float y = head(r, PRODUCT.id, PRODUCT.version); y = wrap(had ? with(same_ ? "Сейчас стоит %" : "Сейчас стоит %. Обновлю, данные и настройки останутся.", found.version.s).s : PRODUCT.about.now(), r.x, y, r.w, 13.5f, C.muted, 2) + 14;
    const Rect field = {r.x, y, r.w, 42}; gfx::rect(field, 10, C.side); const float bw = gfx::width(T("Изменить"), 13, 600) + 26; middle_cut(shown.n ? shown.s : plan.folder.s, field.x + 14, field.y + 20.5f, 13, field.w - bw - 34, C.text);
    const Rect b = {field.x + field.w - bw - 5, field.y + 5, bw, 32}; gfx::rect(b, 8, blend(C.card, C.card2, glide(1, over(b) ? 1.f : 0))); put(T("Изменить"), b.x + b.w / 2, b.y + 15.5f, 13, 600, C.text, CENTER); if (hit(b, 8)) later = [] { Path p = plan.folder; if (work::pick(p)) plan.folder = p; repaint = true; };
    y += 56; if (tight) put(with("Не хватит места: нужно %", work::human(work::weight()).s).s, r.x, y, 12.5f, 600, C.bad, LEFT, r.w); else { Str<400> s = with("Займёт %", work::human(work::weight()).s); const char disk[] = {plan.folder.s[0], 0}; if (freeRoom) { s.add(", "); for (const char* p = T("на диске % свободно #"); *p; p++) if (*p == '%') s.add(disk); else if (*p == '#') s.add(work::human(freeRoom).s); else s.add(*p); } put(s.s, r.x, y, 12.5f, 500, C.quiet, LEFT, r.w); }
    y += 22; const char* const WHO[] = {T("Только для меня"), T("Для всех на этом ПК")}; const int who = segments({r.x, y, r.w, 38}, WHO, 2, plan.all, 2); if (who != plan.all) { Path was, now; work::folder_for(plan.all, was); work::folder_for(who, now); if (was == plan.folder || (!who && closedDoor)) plan.folder = now; plan.all = who; repaint = true; }
    y += 52; check(r.x, y, r.w, T("Ярлык на рабочем столе"), plan.desktop, 3); check(r.x, y, r.w, T("Ярлык в меню «Пуск»"), plan.start, 4); if (*PRODUCT.folders.ru) check(r.x, y, r.w, menu_words().s, plan.menu, 5);
    if (PRODUCT.kinds) check(r.x, y, r.w, T("Показывать в «Открыть с помощью»"), plan.kinds, 18);
    if (PRODUCT.autostart) check(r.x, y, r.w, T("Запускать вместе с Windows"), plan.autostart, 6);
    const char* yes = !had ? T("Установить") : nullptr; Str<400> label = yes ? Str<400>(yes) : same_ ? Str<400>(T("Поставить заново")) : with("Обновить до %", PRODUCT.version); const float yw = wide(label.s, 168) + (guard ? 20.f : 0), by = r.y + r.h - 46;
    if (button({r.x, by, yw, 46}, label.s, true, 7, !tight, guard) || (!tight && in.key == KEY_ENTER && !(byKeys && focus >= 0))) launch();
    if (found.there) { const float dw = wide(T("Удалить"), 100); if (button({r.x + r.w - dw, by, dw, 46}, T("Удалить"), false, 8)) { settings_ = false; go(REMOVE); } }
    else { const char* s = T(guard ? "Windows спросит права администратора" : "Права администратора не нужны"); const float box = r.w - yw - 18; wrap(s, r.x + yw + 18, by + (gfx::width(s, 12.5f, 500) > box ? 14.f : 22.5f), box, 12.5f, C.quiet, 2); }
}
static void bar(Rect r, float v) { gfx::rect(r, r.h / 2, C.side); if (v > .004f) gfx::rect({r.x, r.y, max(r.h, r.w * v), r.h}, r.h / 2, C.accent); }
static void run(Rect r) {
    const work::Stage s = work::stage(); Str<100> title(T(removing ? "Убираю" : "Ставлю")); title.add(' ').add(PRODUCT.id); float y = head(r, title.s);
    if (s == work::OPEN_APP) {
        wrap(with("% сейчас открыта. Закрой её, и я продолжу.", PRODUCT.id).s, r.x, y, r.w, 14, C.text, 3); const char *yes = T("Закрыть и продолжить"), *no = T("Отмена"); const float yw = wide(yes, 168), by = r.y + r.h - 46;
        if (button({r.x, by, yw, 46}, yes, true, 9)) work::close_app();
        if (button({r.x + yw + 10, by, wide(no, 100), 46}, no, false, 10)) { work::rest(); go(removing ? REMOVE : CHOICE); } nap = .5f; return;
    }
    const float v = glide(11, work::done(), 9); put(work::note() ? T(work::note()) : "", r.x, y + 14, 14, 500, C.muted, LEFT, r.w - 60); Str<20> p; p.add((i64)(v * 100 + .5f)).add('%'); put(p.s, r.x + r.w, y + 14, 14, 600, C.text, RIGHT); bar({r.x, y + 34, r.w, 8}, v); repaint = true;
    if (s == work::DONE && v > .995f) go(removing ? GONE_ : END); else if (s == work::FAILED) go(BAD);
}
static void finish(Rect r) {
    const bool gone_ = page == GONE_; float y = head(r, T(page == BAD ? "Не вышло" : "Готово"));
    if (page == BAD) wrap(T(work::note()), r.x, y, r.w, 14, C.text, 4); else if (gone_) { y = wrap(T("Программы больше нет на этом компьютере."), r.x, y, r.w, 14, C.muted, 3); if (work::note()) wrap(T(work::note()), r.x, y + 8, r.w, 13, C.quiet, 3); }
    else {  // что именно сделано и как потом убрать
        put(T("Программа лежит здесь:"), r.x, y, 14, 500, C.muted); middle_cut(shown.n ? shown.s : plan.folder.s, r.x, y + 22, 14, r.w, C.text); y += 58; int i = 0;
        const auto line = [&](bool on, const char* s) { if (!on) return; const float t = calm ? 1 : ease((in.now - born) * 4 - (float)++i * .35f); if (t < 1) repaint = true; tick(r.x + 7, y - 1, 4.6f, faint(C.accent, t)); put(s, r.x + 26, y, 13.5f, 500, faint(C.text, t), LEFT, r.w - 26); y += 27; };
        line(plan.desktop, T("Ярлык на рабочем столе")); line(plan.start, T("Ярлык в меню «Пуск»")); line(*PRODUCT.folders.ru && plan.menu, menu_words().s); line(PRODUCT.kinds && plan.kinds, T("Есть в «Открыть с помощью»")); line(PRODUCT.autostart && plan.autostart, T("Запускается вместе с Windows"));
        wrap(T("Убрать можно в «Параметрах» Windows, раздел «Приложения»."), r.x, r.y + r.h - 78, r.w, 12.5f, C.quiet, 2);
    }
    const float by = r.y + r.h - 46; const Str<400> open_ = with("Открыть %", PRODUCT.id); const char *yes = page == BAD ? T("Ещё раз") : gone_ ? T("Закрыть") : open_.s; const float yw = wide(yes, 168);
    if (button({r.x, by, yw, 46}, yes, true, 12) || in.key == KEY_ENTER) { if (page == BAD) { work::rest(); measured.clear(); work::look(found); go(removing ? REMOVE : CHOICE); } else { if (!gone_) work::open_app(); later = [] { app_close(); work::rest(); }; } }
    if (!gone_ && button({r.x + yw + 10, by, wide(T("Закрыть"), 100), 46}, T("Закрыть"), false, 13)) later = [] { app_close(); work::rest(); };
}
static void farewell(Rect r) {
    float y = head(r, with("Убрать %?", PRODUCT.id).s); y = wrap(PRODUCT.bye.now(), r.x, y, r.w, 14, C.muted, 3) + 12; check(r.x, y, r.w, PRODUCT.drop.now(), settings_, 14); if (*PRODUCT.dropNote.ru) wrap(PRODUCT.dropNote.now(), r.x + 32, y + 9, r.w - 32, 12.5f, C.quiet, 2);
    const char *yes = T("Убрать"), *no = T("Отмена"); const float yw = wide(yes, 168), by = r.y + r.h - 46;
    if (button({r.x, by, yw, 46}, yes, true, 15, true, found.all && !work::boss())) { removing = true; work::remove(found, settings_); go(RUN); }
    if (button({r.x + yw + 10, by, wide(no, 100), 46}, no, false, 16) || in.key == KEY_ESC) { if (start_.removing) later = [] { app_close(); work::rest(); }; else go(CHOICE); }
}

// ---------- Кадр ----------
extern void setup_quit();
void app_load() { lang = plan.lang = work::windows_language(); }
int app_before(const wchar_t* line) {  // до окна: тихая установка
#ifdef PROBE  // сборка для проверок и снимков: всё, кроме папки программы, остаётся в одной временной папке
    work::stand_in(shown);
#endif
    work::read_line(line, start_); work::begin(); if (work::step_out(start_)) return 0;
    return start_.quiet ? work::quiet(start_) : -1;
}
void app_init() {
    if (start_.plan.lang >= 0) lang = plan.lang = start_.plan.lang;
    if (start_.removing) { work::look(found, start_.plan.folder.s); if (!found.there) found.folder = start_.plan.folder; removing = true; page = REMOVE; if (start_.go) { work::remove(found, start_.settings); page = RUN; } return; }
    work::look(found); if (start_.go) { plan = start_.plan; plan.lang = lang; work::install(plan); page = RUN; return; }
    if (found.there) { plan.folder = found.folder; plan.all = found.all; plan.desktop = found.desktop; plan.start = found.start; plan.menu = found.menu; plan.kinds = found.kinds; plan.autostart = found.autostart; } else { work::folder_for(false, plan.folder); if (found.old) plan.autostart = found.autostart; }
}
void app_frame(const Input& input, float width_, float height_) {
    in = input; w = width_; h = height_; click = in.released && !in.twice; order = 0; if (in.twice && in.released) click = true;
    static float mx, my; if (in.x != mx || in.y != my || in.pressed) { mx = in.x; my = in.y; if (in.pressed) byKeys = false; }
    static int controls; if (in.key == 9) { byKeys = true; focus = controls ? (focus + 1) % controls : 0; repaint = true; }
    const float side = 340; gfx::rect({0, 0, w, h}, 0, C.back); gfx::rect({0, 0, side, h}, 0, C.side); gfx::clip({0, 0, side, h}); const float all = page == RUN ? removing ? 1 - work::done() : work::done() : page == END || page == REMOVE || (page != GONE_ && (found.there || found.old)) ? 1.f : 0.f; PRODUCT.art({0, 0, side, h}, glide(17, all, 6), in.now, (int)page); gfx::unclip();
    const float k = calm ? 1 : ease((in.now - born) * 5); if (k < 1) repaint = true; const Rect r = {side + 36 + (1 - k) * 14, 34, w - side - 72, h - 68};
    switch (page) { case CHOICE: choice(r); break; case RUN: run(r); break; case REMOVE: farewell(r); break; default: finish(r); }
    controls = order; if (focus >= order) focus = -1;
}
void app_drop(const char*) {}
bool app_close() { if (page == RUN && work::stage() == work::WORKING) return false; setup_quit(); return true; }
