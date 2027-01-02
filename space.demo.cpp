// Выдуманный диск: для снимков окна и для проверок. Настоящих файлов тут нет, поэтому и испортить нечего.
#include "space.h"

namespace demo {
static const int TODAY = 20812;  // 25 декабря 2026
// Глубина, имя на трёх языках, размер в МБ (0 это папка), сколько таких файлов, возраст в днях, номер содержимого для копий.
struct Entry { int depth; const char* name; int mb, many, age, twin; };
static const Entry DISK_C[] = {
    {1, "Windows", 0, 0, 0, 0}, {2, "System32", 0, 0, 0, 0}, {3, "library.dll", 9, 900, 60, 0}, {3, "DriverStore", 0, 0, 0, 0}, {4, "driver.sys", 14, 260, 120, 0}, {2, "WinSxS", 0, 0, 0, 0}, {3, "component.dll", 7, 800, 90, 0}, {3, "backup.cab", 46, 70, 90, 0}, {2, "Installer", 0, 0, 0, 0}, {3, "patch.msi", 74, 60, 200, 0}, {2, "Temp", 0, 0, 0, 0}, {3, "cab.tmp", 42, 24, 25, 0}, {2, "Fonts", 0, 0, 0, 0}, {3, "font.ttf", 1, 320, 700, 0},
    {1, "Program Files", 0, 0, 0, 0}, {2, "Монтаж|Монтаж|Editing", 0, 0, 0, 0}, {3, "core.dll", 1900, 2, 40, 0}, {3, "effects.pak", 210, 22, 40, 0}, {2, "Фоторедактор|Фоторедактор|Photo editor", 0, 0, 0, 0}, {3, "editor.exe", 640, 1, 70, 0}, {3, "plugin.dll", 24, 90, 70, 0}, {2, "Среда разработки|Середовище розробки|Code editor", 0, 0, 0, 0}, {3, "tool.dll", 14, 220, 30, 0}, {3, "docs.html", 2, 500, 30, 0},
    {1, "Users", 0, 0, 0, 0}, {2, "user", 0, 0, 0, 0}, {3, "AppData", 0, 0, 0, 0}, {4, "Local", 0, 0, 0, 0}, {5, "Temp", 0, 0, 0, 0}, {6, "setup.tmp", 120, 30, 16, 0}, {5, "CrashDumps", 0, 0, 0, 0}, {6, "game.exe.dmp", 420, 7, 30, 0}, {5, "npm-cache", 0, 0, 0, 0}, {6, "package.gz", 3, 700, 50, 0},
    {5, "Chrome", 0, 0, 0, 0}, {6, "User Data", 0, 0, 0, 0}, {7, "Cache", 0, 0, 0, 0}, {8, "data.dat", 9, 240, 2, 0}, {4, "Roaming", 0, 0, 0, 0}, {5, "настройки.json|налаштування.json|settings.json", 1, 180, 12, 0}, {3, "Downloads", 0, 0, 0, 0}, {4, "установщик.exe|інсталятор.exe|installer.exe", 210, 18, 120, 0}, {4, "билеты.pdf|квитки.pdf|tickets.pdf", 2, 40, 60, 0},
    {3, "Documents", 0, 0, 0, 0}, {4, "договор.docx|договір.docx|contract.docx", 2, 160, 200, 0}, {4, "таблица.xlsx|таблиця.xlsx|table.xlsx", 5, 90, 150, 0}, {3, "Pictures", 0, 0, 0, 0}, {4, "Снимок экрана.png|Знімок екрана.png|Screenshot.png", 3, 640, 70, 0}, {1, "pagefile.sys", 12300, 1, 0, 0}, {1, "hiberfil.sys", 6400, 1, 0, 0},
};
static const Entry DISK_E[] = {
    {1, "Фильмы|Фільми|Films", 0, 0, 0, 0}, {2, "фильм.mkv|фільм.mkv|film.mkv", 6200, 46, 500, 0}, {1, "Бэкапы|Бекапи|Backups", 0, 0, 0, 0}, {2, "Телефон|Телефон|Phone", 0, 0, 0, 0}, {3, "телефон.zip|телефон.zip|phone.zip", 14500, 7, 260, 0}, {2, "Компьютер|Комп'ютер|Computer", 0, 0, 0, 0}, {3, "диск C.vhdx|диск C.vhdx|drive C.vhdx", 88000, 1, 190, 0}, {3, "диск D.vhdx|диск D.vhdx|drive D.vhdx", 143000, 1, 190, 0}, {2, "Монтаж|Монтаж|Editing", 0, 0, 0, 0}, {3, "ролик_финал.mp4|ролик_фінал.mp4|clip_final.mp4", 1900, 1, 35, 1}, {3, "образ.iso|образ.iso|image.iso", 5700, 1, 400, 2},
    {1, "Старые игры|Старі ігри|Old games", 0, 0, 0, 0}, {2, "игра.iso|гра.iso|game.iso", 5100, 14, 1500, 0}, {1, "Фото|Фото|Photos", 0, 0, 0, 0}, {2, "2018", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 620, 2900, 0}, {2, "2019", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 700, 2500, 0}, {2, "2020", 0, 0, 0, 0}, {3, "IMG.jpg", 6, 540, 2100, 0}, {1, "Книги|Книжки|Books", 0, 0, 0, 0}, {2, "книга.epub|книжка.epub|book.epub", 4, 260, 900, 0},
};
static const Entry DISK_D[] = {
    {1, "Игры|Ігри|Games", 0, 0, 0, 0}, {2, "Ночная трасса|Нічна траса|Night Highway", 0, 0, 0, 0}, {3, "world.pak", 21400, 1, 12, 0}, {3, "cars.pak", 14300, 1, 12, 0}, {3, "sound.pak", 6100, 1, 12, 0}, {3, "game.exe", 310, 1, 12, 0}, {3, "DXCache", 0, 0, 0, 0}, {4, "shader.dat", 34, 48, 9, 0},
    {2, "Песочница|Пісочниця|Sandbox", 0, 0, 0, 0}, {3, "chunks.dat", 52, 260, 3, 0}, {3, "textures.pak", 3900, 2, 90, 0}, {3, "mods.zip", 420, 14, 140, 0},
    {2, "Прошёл и забыл|Пройшов і забув|Finished and forgotten", 0, 0, 0, 0}, {3, "уровни.zip|рівні.zip|levels.zip", 8800, 4, 820, 0}, {3, "intro.mp4", 940, 3, 820, 0}, {3, "music.ogg", 38, 60, 820, 0},
    {1, "Видео|Відео|Video", 0, 0, 0, 0}, {2, "Монтаж|Монтаж|Editing", 0, 0, 0, 0}, {3, "исходник.mov|вихідник.mov|source.mov", 5200, 5, 40, 0}, {3, "ролик_финал.mp4|ролик_фінал.mp4|clip_final.mp4", 1900, 1, 35, 1}, {3, "ролик_финал_2.mp4|ролик_фінал_2.mp4|clip_final_2.mp4", 1900, 1, 34, 1}, {3, "ролик_точно_финал.mp4|ролик_точно_фінал.mp4|clip_really_final.mp4", 1950, 1, 33, 0}, {3, "кадры.png|кадри.png|frames.png", 9, 240, 38, 0},
    {2, "Записи экрана|Записи екрана|Screen recordings", 0, 0, 0, 0}, {3, "запись.mp4|запис.mp4|recording.mp4", 780, 26, 6, 0}, {2, "Лето.mp4|Літо.mp4|Summer.mp4", 6400, 1, 520, 0},
    {1, "Проекты|Проєкти|Projects", 0, 0, 0, 0}, {2, "сайт|сайт|website", 0, 0, 0, 0}, {3, "node_modules", 0, 0, 0, 0}, {4, "index.js", 1, 900, 4, 0}, {4, "bundle.js", 24, 30, 4, 0}, {3, "package.json", 1, 1, 4, 0}, {3, "макет.psd|макет.psd|mockup.psd", 780, 4, 20, 0},
    {2, "старый бот|старий бот|old bot", 0, 0, 0, 0}, {3, "node_modules", 0, 0, 0, 0}, {4, "index.js", 1, 1700, 300, 0}, {4, "lib.map", 26, 80, 300, 0}, {3, "package.json", 1, 1, 300, 0}, {3, "bot.log", 3400, 1, 5, 0}, {3, "backup.zip", 460, 1, 290, 3}, {3, "backup (1).zip", 460, 1, 289, 3},
    {2, "3D", 0, 0, 0, 0}, {3, "сцена.blend|сцена.blend|scene.blend", 610, 6, 60, 0}, {3, "текстура.png|текстура.png|texture.png", 22, 150, 60, 0},
    {1, "Загрузки|Завантаження|Downloads", 0, 0, 0, 0}, {2, "setup.exe", 390, 12, 210, 0}, {2, "архив.zip|архів.zip|archive.zip", 640, 16, 160, 0}, {2, "образ.iso|образ.iso|image.iso", 5700, 1, 400, 2}, {2, "образ (1).iso|образ (1).iso|image (1).iso", 5700, 1, 399, 2}, {2, "Новая папка (4)|Нова папка (4)|New folder (4)", 0, 0, 0, 0}, {3, "скан.pdf|скан.pdf|scan.pdf", 18, 90, 200, 0}, {3, "фото.jpg|фото.jpg|photo.jpg", 6, 420, 250, 0},
    {1, "Фото|Фото|Photos", 0, 0, 0, 0}, {2, "2024", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 900, 800, 0}, {3, "VID.mp4", 190, 22, 800, 0}, {2, "2025", 0, 0, 0, 0}, {3, "IMG.jpg", 6, 1300, 430, 0}, {3, "VID.mp4", 240, 31, 430, 0}, {2, "2026", 0, 0, 0, 0}, {3, "IMG.jpg", 7, 1100, 90, 0}, {3, "VID.mp4", 260, 27, 90, 0},
    {1, "Музыка|Музика|Music", 0, 0, 0, 0}, {2, "Альбомы|Альбоми|Albums", 0, 0, 0, 0}, {3, "трек.flac|трек.flac|track.flac", 34, 420, 600, 0}, {2, "Плейлист|Плейлист|Playlist", 0, 0, 0, 0}, {3, "песня.mp3|пісня.mp3|song.mp3", 9, 900, 340, 0},
    {1, "Учёба|Навчання|Studies", 0, 0, 0, 0}, {2, "лаба.docx|лаба.docx|lab.docx", 4, 130, 70, 0}, {2, "лекция.pdf|лекція.pdf|lecture.pdf", 26, 110, 100, 0}, {2, "презентация.pptx|презентація.pptx|slides.pptx", 48, 40, 80, 0}, {2, "запись пары.mp4|запис пари.mp4|lesson.mp4", 610, 9, 95, 0},
    {1, "Браузер|Браузер|Browser", 0, 0, 0, 0}, {2, "User Data", 0, 0, 0, 0}, {3, "Cache", 0, 0, 0, 0}, {4, "data.dat", 11, 380, 1, 0}, {3, "History.edb", 240, 1, 0, 0},
    {1, "Temp", 0, 0, 0, 0}, {2, "update.tmp", 86, 64, 30, 0}, {2, "unpack.tmp", 320, 9, 14, 0},
    {1, "pagefile.sys", 9200, 1, 0, 0},
};
static int twin[64][2], twins;
static const char* local(const char* names, Str<160>& out) {  // «Фильмы|Фільми|Films»
    const char* p = names; for (int skip = lang; skip && *p; p++) if (*p == '|') skip--;
    if (!*p) p = names;
    out.clear(); while (*p && *p != '|') out.add(*p++);
    return out.s;
}

// Диск наполняется по кусочку: так проверки видят карту, которая ещё растёт.
static struct { const Entry* list; int n, disk; char letter; } jobs[3]; static int jobCount, job, entry, copy, stack[10];
static bool step(int budget, bool sums) {  // false: всё добавлено
    for (; job < jobCount; job++, entry = copy = 0) for (; entry < jobs[job].n; entry++, copy = 0) {
        const Entry& it = jobs[job].list[entry]; Str<160> base; local(it.name, base); stack[0] = jobs[job].disk; if (!entry && !copy) seed() = 77;
        if (!it.many) { stack[it.depth] = add_node(stack[it.depth - 1], base.s, 0, true, 0); continue; }
        for (; copy < it.many; copy++) {
            if (!budget--) return true;
            const int part = it.many > 1 ? 35 + rnd(130) : 100, age = it.many > 1 ? it.age + rnd(it.age / 3 + 1) : it.age; Str<200> name;
            if (it.many > 1) {  // «IMG.jpg» становится «IMG 12.jpg»
                int dot = base.n; while (dot > 0 && base.s[dot] != '.') dot--;
                for (int c = 0; c < dot; c++) name.add(base.s[c]);
                name.add(" ").add((i64)(copy + 1)).add(base.s + dot);
            } else name.add(base.s);
            const int node = add_node(stack[it.depth - 1], name.s, (u64)it.mb * 1048576ull * (u64)part / 100, false, TODAY - age); if (node < 0) continue;
            if (sums) pour(nodes[node].parent, mix_of_file(node), nodes[node].day);
            if (it.twin && twins < 64) { twin[twins][0] = node; twin[twins++][1] = it.twin; }
        }
    }
    return false;
}
static void start(const Label* roots, int n) {
    twins = grownCount = grownSince = adviceCount = copiesCount = 0; jobCount = job = entry = copy = 0; if (n > 1) add_node(-1, "", 0, true, 0);
    for (int r = 0; r < n && r < 3; r++) {
        const char letter = roots[r].s[0]; const int disk = add_node(n > 1 ? 0 : -1, roots[r].s, 0, true, 0);
        if (letter == 'C') jobs[jobCount++] = {DISK_C, (int)(sizeof DISK_C / sizeof DISK_C[0]), disk, letter}; else if (letter == 'E') jobs[jobCount++] = {DISK_E, (int)(sizeof DISK_E / sizeof DISK_E[0]), disk, letter}; else jobs[jobCount++] = {DISK_D, (int)(sizeof DISK_D / sizeof DISK_D[0]), disk, letter};
    }
}
static void finish() {  // советы и рост: какими папки были неделю назад
    static const struct { char disk; const char* name; int mb; } GREW[] = {{'D', "Записи экрана", 13900}, {'D', "Песочница", 6200}, {'D', "старый бот", 3300}, {'D', "Cache", 2700}, {'C', "CrashDumps", 1800}, {'C', "WinSxS", 1300}};
    grownCount = 0; grownSince = TODAY - 7;
    for (int j = 0; j < jobCount; j++) for (auto& g : GREW) if (g.disk == jobs[j].letter) for (int e = 0; e < jobs[j].n; e++) {
        const char *a = jobs[j].list[e].name, *b = g.name; while (*a && *a == *b) a++, b++;
        if (*b || (*a && *a != '|') || jobs[j].list[e].many) continue;
        Str<160> name; local(jobs[j].list[e].name, name); for (int i = jobs[j].disk; i < count; i++) if (nodes[i].kin >= 0 && nodes[i].mark != GONE && same(name_of(i), name.s)) { grown[grownCount++] = {i, (i64)g.mb << 20}; break; }
        break;
    }
    for (int i = 1; i < grownCount; i++) for (int j = i; j && grown[j].delta > grown[j - 1].delta; j--) swap(grown[j], grown[j - 1]);
    find_advice();
}
void fill(const Label* roots, int n) { start(roots, n); while (step(1 << 30, false)) {} finish_tree(); finish(); }
int drives(Drive* out) {
    static const struct { const char *letter, *root, *note; u64 total; } LIST[] = {{"C", "C:\\", "Система|Система|System", 238}, {"D", "D:\\", "Работа и игры|Робота й ігри|Work and games", 931}, {"E", "E:\\", "Архив|Архів|Archive", 931}};
    static u64 used[3]; for (int i = 0; i < 3; i++) { Str<160> note; if (!used[i]) { const Label root = LIST[i].root; fill(&root, 1); used[i] = nodes[0].size + (i ? 0 : 9ull << 30); } out[i] = {}; out[i].name = Label(T("Диск")).add(" ").add(LIST[i].letter); out[i].root = LIST[i].root; out[i].total = LIST[i].total << 30; out[i].used = used[i]; out[i].note = Label(local(LIST[i].note, note)); }
    return 3;
}
void find_copies() {
    copiesCount = 0; int used = 0; judge_afresh();
    for (int t = 1; t < 9; t++) {
        Copies c = {used, 0, 0};
        for (int i = 0; i < twins; i++) if (twin[i][1] == t && personal(twin[i][0])) { copyNodes[used++] = twin[i][0]; c.count++; c.size = nodes[twin[i][0]].size; }
        if (c.count < 2) continue;
        int at = copiesCount++; for (; at > 0 && copies[at - 1].size < c.size; at--) copies[at] = copies[at - 1];
        copies[at] = c;
    }
}
// Картинки выдуманных фотографий и роликов: небо, солнце и горы, у каждого файла свои.
const u32* picture(int n, int& w, int& h, u32& version) {
    static u32 px[256 * 160]; static int of = -1; static u32 made; const Type t = nodes[n].type; if (t != IMAGE && t != VIDEO) return nullptr;
    w = 240; h = t == VIDEO ? 135 : 160; version = made; if (of == n) return px;
    static const int SKY[][4] = {{0x2b3a67, 0xf2a65a, 0xffe6b0, 0x1c2238}, {0x5aa9e6, 0xd7efff, 0xffffff, 0x2f5d50}, {0x10152b, 0x3f3d78, 0xf4f1de, 0x0b0e1d}, {0xf7797d, 0xfbd786, 0xfff6d6, 0x4a2c4f}, {0x7fc8a9, 0xe9f5db, 0xfffbe6, 0x24523b}, {0x3c6e91, 0xbcd4de, 0xfdfdfd, 0x22333b}};  // верх неба, низ, солнце, земля
    u32 k = ((u32)n + 7) * 2654435761u | 1; const auto roll = [&](int most) { k ^= k << 13; k ^= k >> 17; k ^= k << 5; return (float)(k % (u32)most); };
    const int* c = SKY[(int)roll(6)]; const float sx = 30 + roll(180), sy = 22 + roll(44), sr = 9 + roll(12); float phase[3], wave[3]; for (int i = 0; i < 3; i++) { phase[i] = roll(628) / 100; wave[i] = .014f + roll(18) / 1000; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        const float dx = (float)x - sx, dy = (float)y - sy, fx = (float)x; u32 at = dx * dx + dy * dy < sr * sr ? rgb(c[2]) : blend(rgb(c[0]), rgb(c[1]), min(1.f, (float)y / (float)h * 1.5f));
        for (int i = 0; i < 3; i++) if ((float)y > (float)h * (.56f + .15f * (float)i) - 13 * (sine(fx * wave[i] + phase[i]) + .45f * sine(fx * wave[i] * 2.7f + phase[i] * 3))) at = blend(rgb(c[1]), rgb(c[3]), .42f + .27f * (float)i);
        px[y * w + x] = at >> 24 | (at >> 16 & 255) << 8 | (at >> 8 & 255) << 16 | 0xff000000u;
    }
    of = n; version = ++made; return px;
}
}

namespace demo {
bool installed(const char* path, Label& name) {  // из выдуманных программ на месте только одна, остальные похожи на хвосты
    const char* at = path; for (const char* p = path; *p; p++) if (*p == '\\' && p[1]) at = p + 1;
    if (!same(at, "Среда разработки") && !same(at, "Середовище розробки") && !same(at, "Code editor")) return false;
    name = Label(at); return true;
}
}
#ifdef DEMO
// Система для проверок окна: те же ответы, что у настоящей, но без единого обращения к диску.
#include <stdlib.h>
namespace demo {
int slow, lively, stubborn, guarded;  // файлов за кадр, изменений на сотню кадров, отказов на сотню файлов, на скольких из сотни не хватит прав
bool bare; Str<900> asked; Label picked;  // без пути в командной строке. О чём программа попросила Windows. Что человек выбрал в окне Windows
static int table, kept[32], keptCount; static void ask(const char* what, const char* of) { asked = Str<900>(what).add(" ").add(of ? of : ""); }
static bool busy, ready = true, early; static float copyWork = -1, binWork = -1; static int removing; static u32 changeCount; static int spots[64], spotCount;
static void change() {  // диск живёт своей жизнью: файлы появляются, растут и пропадают
    const int n = 1 + rnd(count - 1), act = rnd(3); if (nodes[n].mark == GONE || spotCount > 60) return;
    for (int p = n; p >= 0; p = nodes[p].parent) if (nodes[p].mark == GONE) return;
    const int dir = nodes[n].kin >= 0 ? n : nodes[n].parent; if (act == 0 && nodes[n].parent > 0) { nodes[n].mark = GONE; detach_gone(&n, 1); } else if (act == 1 && nodes[n].kin < 0) resize(n, (u64)rnd(4000) << 20, TODAY);
    else if (const int id = add_node(dir, rnd(2) ? "новый файл.mp4" : "fresh.tmp", (u64)(1 + rnd(3000)) << 20, false, TODAY); id >= 0) pour(dir, mix_of_file(id), TODAY);
    spots[spotCount++] = nodes[dir].mark == GONE ? nodes[dir].parent : dir; changeCount++;
}
void tick() {  // один кадр
    if (busy) { if (!ready) ready = true; else if (early || !step(max(1, slow), true)) { busy = false; finish(); } return; }
    if (lively && rnd(100) < lively && count > 2) change();
    if (copyWork >= 0 && copyWork < 1) { copyWork += .1f; if (copyWork >= 1) { copyWork = 1; find_copies(); } }
    if (binWork >= 0 && binWork < 1) binWork = min(1.f, binWork + .08f);
    if (table == 1) table = 2;
}
}
namespace os {
bool demo = true; Fate fates[20000];
void* reserve(u64 bytes) { return calloc((size_t)bytes, 1); }
bool commit(void*, u64) { return true; }
int today() { return demo::TODAY; }
char system_drive() { return 'c'; }
Guard::Guard() {} Guard::~Guard() {}
int drives(Drive* out, int) { return demo::drives(out); }
void scan(const Label* roots, int n) { demo::copyWork = -1; demo::early = false; demo::spotCount = 0; if (!demo::slow) { demo::fill(roots, n); return; } demo::start(roots, n); demo::busy = true; demo::ready = false; }
void stop() { if (demo::busy) demo::early = true; }
bool scanning() { return demo::busy; }
bool tree_ready() { return demo::ready; }
bool stopped_early() { return demo::early; }
void look_first(int) {}
int denied() { return 0; }
int scan_error() { return 0; }
u32 changes() { return demo::changeCount; }
int changed(int* out, int most) { const int n = min(most, demo::spotCount); for (int i = 0; i < n; i++) out[i] = demo::spots[i]; demo::spotCount = 0; return n; }
void watch(bool) {}
void find_copies() { if (demo::slow) { if (demo::copyWork < 0 && !demo::busy) demo::copyWork = 0; } else { demo::find_copies(); demo::copyWork = 1; } }
void stop_copies() { demo::copyWork = -1; copiesCount = 0; }
float copies_progress() { return demo::copyWork; }
static bool needs_boss(int n) { Path p; return rnd(100) < demo::guarded || (path_of(n, p) && risky_path(p.s)); }  // в папках программ, как и в жизни, нужны права
void recycle(const int* list, int n, bool boss) { if (demo::binWork >= 0 || n < 1) return; if (boss) demo::ask("права", ""); for (int i = 0; i < n; i++) fates[i] = rnd(100) < demo::stubborn ? (Fate)(1 + rnd(5)) : !boss && needs_boss(list[i]) ? RIGHTS : REMOVED; demo::removing = n; demo::binWork = demo::slow ? 0 : 1; }
static int weight_; void weigh(const int* list, int n) { weight_ = 0; for (int i = 0; i < n; i++) weight_ += needs_boss(list[i]); } int weighed(bool* sure) { if (sure) *sure = true; return weight_; }
bool installed(const char* path, Label& name) { return demo::installed(path, name); }
float recycle_progress() { return demo::binWork; }
void recycle_done() { demo::binWork = -1; }
void show(const char* path) { demo::ask("показать", path); }
void copy_text(const char* s) { demo::ask("скопировать", s); }
bool system_menu(const char* path, float, float) { demo::ask("меню", path); return false; }
void open_bin() { demo::ask("корзина", nullptr); }
bool empty_bin(const char* root) { demo::ask("очистить", root); return false; }
u64 bin_size(const char*) { return 3ull << 30; }
void open_settings(const char* page) { demo::ask("настройки", page); }
const u32* preview(int n, int& w, int& h, u32& version, bool) { return demo::picture(n, w, h, version); }
u64 length_of(int n) { return nodes[n].size; }
void peek(const char*, void (*)(void*, const char*, bool), void*) {}
bool pick_folder(Label& out) { out = demo::picked; return out.n > 0; }
void save_table(int, const char* name, const Filter&) { demo::ask("таблица", name); demo::table = 1; }
int table_state() { const int now = demo::table; if (now == 2) demo::table = 0; return now; }
void stop_table() { demo::table = 0; }
const char* start_path() { return demo::bare ? nullptr : "D:\\"; }
bool admin() { return false; }
bool run_as_admin(const char* path) { demo::ask("администратор", path); return true; }
int load_settings(int* values, int most) { const int n = min(most, demo::keptCount); for (int i = 0; i < n; i++) values[i] = demo::kept[i]; return n; }
void save_settings(const int* values, int n) { demo::keptCount = min(n, 32); for (int i = 0; i < demo::keptCount; i++) demo::kept[i] = values[i]; }
int system_language() { return lang; }
}
#endif
