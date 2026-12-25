// Выдуманный диск: для сайта и для снимков окна. До настоящих файлов странице не дотянуться.
#include "space.h"

namespace demo {
static const int TODAY = 20812;  // 25 декабря 2026
// Глубина, имя, размер в МБ (0 это папка), сколько таких файлов, возраст в днях, номер содержимого для копий.
struct Entry { int depth; const char* name; int mb, many, age, twin; };
static const Entry DISK_C[] = {
    {1, "Windows", 0, 0, 0, 0}, {2, "System32", 0, 0, 0, 0}, {3, "library.dll", 9, 900, 60, 0}, {3, "DriverStore", 0, 0, 0, 0}, {4, "driver.sys", 14, 260, 120, 0}, {2, "WinSxS", 0, 0, 0, 0}, {3, "component.dll", 7, 800, 90, 0}, {3, "backup.cab", 46, 70, 90, 0}, {2, "Installer", 0, 0, 0, 0}, {3, "patch.msi", 74, 60, 200, 0}, {2, "Temp", 0, 0, 0, 0}, {3, "cab.tmp", 42, 24, 25, 0}, {2, "Fonts", 0, 0, 0, 0}, {3, "font.ttf", 1, 320, 700, 0},
    {1, "Program Files", 0, 0, 0, 0}, {2, "Монтаж", 0, 0, 0, 0}, {3, "core.dll", 1900, 2, 40, 0}, {3, "effects.pak", 210, 22, 40, 0}, {2, "Фоторедактор", 0, 0, 0, 0}, {3, "editor.exe", 640, 1, 70, 0}, {3, "plugin.dll", 24, 90, 70, 0}, {2, "Среда разработки", 0, 0, 0, 0}, {3, "tool.dll", 14, 220, 30, 0}, {3, "docs.html", 2, 500, 30, 0},
    {1, "Users", 0, 0, 0, 0}, {2, "user", 0, 0, 0, 0}, {3, "AppData", 0, 0, 0, 0}, {4, "Local", 0, 0, 0, 0}, {5, "Temp", 0, 0, 0, 0}, {6, "setup.tmp", 120, 30, 16, 0}, {5, "CrashDumps", 0, 0, 0, 0}, {6, "game.exe.dmp", 420, 7, 30, 0}, {5, "npm-cache", 0, 0, 0, 0}, {6, "package.gz", 3, 700, 50, 0},
    {5, "Chrome", 0, 0, 0, 0}, {6, "User Data", 0, 0, 0, 0}, {7, "Cache", 0, 0, 0, 0}, {8, "data.dat", 9, 240, 2, 0}, {4, "Roaming", 0, 0, 0, 0}, {5, "настройки.json", 1, 180, 12, 0}, {3, "Downloads", 0, 0, 0, 0}, {4, "установщик.exe", 210, 18, 120, 0}, {4, "билеты.pdf", 2, 40, 60, 0},
    {3, "Documents", 0, 0, 0, 0}, {4, "договор.docx", 2, 160, 200, 0}, {4, "таблица.xlsx", 5, 90, 150, 0}, {3, "Pictures", 0, 0, 0, 0}, {4, "Снимок экрана.png", 3, 640, 70, 0}, {1, "pagefile.sys", 12300, 1, 0, 0}, {1, "hiberfil.sys", 6400, 1, 0, 0},
};
static const Entry DISK_E[] = {
    {1, "Фильмы", 0, 0, 0, 0}, {2, "фильм.mkv", 6200, 46, 500, 0}, {1, "Бэкапы", 0, 0, 0, 0}, {2, "Телефон", 0, 0, 0, 0}, {3, "телефон.zip", 14500, 7, 260, 0}, {2, "Компьютер", 0, 0, 0, 0}, {3, "диск C.vhdx", 88000, 1, 190, 0}, {3, "диск D.vhdx", 143000, 1, 190, 0}, {2, "Монтаж", 0, 0, 0, 0}, {3, "ролик_финал.mp4", 1900, 1, 35, 1}, {3, "образ.iso", 5700, 1, 400, 2},
    {1, "Старые игры", 0, 0, 0, 0}, {2, "игра.iso", 5100, 14, 1500, 0}, {1, "Фото", 0, 0, 0, 0}, {2, "2018", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 620, 2900, 0}, {2, "2019", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 700, 2500, 0}, {2, "2020", 0, 0, 0, 0}, {3, "IMG.jpg", 6, 540, 2100, 0}, {1, "Книги", 0, 0, 0, 0}, {2, "книга.epub", 4, 260, 900, 0},
};
static const Entry DISK_D[] = {
    {1, "Игры", 0, 0, 0, 0}, {2, "Ночная трасса", 0, 0, 0, 0}, {3, "world.pak", 21400, 1, 12, 0}, {3, "cars.pak", 14300, 1, 12, 0}, {3, "sound.pak", 6100, 1, 12, 0}, {3, "game.exe", 310, 1, 12, 0}, {3, "DXCache", 0, 0, 0, 0}, {4, "shader.dat", 34, 48, 9, 0},
    {2, "Песочница", 0, 0, 0, 0}, {3, "chunks.dat", 52, 260, 3, 0}, {3, "textures.pak", 3900, 2, 90, 0}, {3, "mods.zip", 420, 14, 140, 0},
    {2, "Прошёл и забыл", 0, 0, 0, 0}, {3, "уровни.zip", 8800, 4, 820, 0}, {3, "intro.mp4", 940, 3, 820, 0}, {3, "music.ogg", 38, 60, 820, 0},
    {1, "Видео", 0, 0, 0, 0}, {2, "Монтаж", 0, 0, 0, 0}, {3, "исходник.mov", 5200, 5, 40, 0}, {3, "ролик_финал.mp4", 1900, 1, 35, 1}, {3, "ролик_финал_2.mp4", 1900, 1, 34, 1}, {3, "ролик_точно_финал.mp4", 1950, 1, 33, 0}, {3, "кадры.png", 9, 240, 38, 0},
    {2, "Записи экрана", 0, 0, 0, 0}, {3, "запись.mp4", 780, 26, 6, 0}, {2, "Лето.mp4", 6400, 1, 520, 0},
    {1, "Проекты", 0, 0, 0, 0}, {2, "сайт", 0, 0, 0, 0}, {3, "node_modules", 0, 0, 0, 0}, {4, "index.js", 1, 900, 4, 0}, {4, "bundle.js", 24, 30, 4, 0}, {3, "package.json", 1, 1, 4, 0}, {3, "макет.psd", 780, 4, 20, 0},
    {2, "старый бот", 0, 0, 0, 0}, {3, "node_modules", 0, 0, 0, 0}, {4, "index.js", 1, 1700, 300, 0}, {4, "lib.map", 26, 80, 300, 0}, {3, "package.json", 1, 1, 300, 0}, {3, "bot.log", 3400, 1, 5, 0}, {3, "backup.zip", 460, 1, 290, 3}, {3, "backup (1).zip", 460, 1, 289, 3},
    {2, "3D", 0, 0, 0, 0}, {3, "сцена.blend", 610, 6, 60, 0}, {3, "текстура.png", 22, 150, 60, 0},
    {1, "Загрузки", 0, 0, 0, 0}, {2, "setup.exe", 390, 12, 210, 0}, {2, "архив.zip", 640, 16, 160, 0}, {2, "образ.iso", 5700, 1, 400, 2}, {2, "образ (1).iso", 5700, 1, 399, 2}, {2, "Новая папка (4)", 0, 0, 0, 0}, {3, "скан.pdf", 18, 90, 200, 0}, {3, "фото.jpg", 6, 420, 250, 0},
    {1, "Фото", 0, 0, 0, 0}, {2, "2024", 0, 0, 0, 0}, {3, "IMG.jpg", 5, 900, 800, 0}, {3, "VID.mp4", 190, 22, 800, 0}, {2, "2025", 0, 0, 0, 0}, {3, "IMG.jpg", 6, 1300, 430, 0}, {3, "VID.mp4", 240, 31, 430, 0}, {2, "2026", 0, 0, 0, 0}, {3, "IMG.jpg", 7, 1100, 90, 0}, {3, "VID.mp4", 260, 27, 90, 0},
    {1, "Музыка", 0, 0, 0, 0}, {2, "Альбомы", 0, 0, 0, 0}, {3, "трек.flac", 34, 420, 600, 0}, {2, "Плейлист", 0, 0, 0, 0}, {3, "песня.mp3", 9, 900, 340, 0},
    {1, "Учёба", 0, 0, 0, 0}, {2, "лаба.docx", 4, 130, 70, 0}, {2, "лекция.pdf", 26, 110, 100, 0}, {2, "презентация.pptx", 48, 40, 80, 0}, {2, "запись пары.mp4", 610, 9, 95, 0},
    {1, "Браузер", 0, 0, 0, 0}, {2, "User Data", 0, 0, 0, 0}, {3, "Cache", 0, 0, 0, 0}, {4, "data.dat", 11, 380, 1, 0}, {3, "History.edb", 240, 1, 0, 0},
    {1, "Temp", 0, 0, 0, 0}, {2, "update.tmp", 86, 64, 30, 0}, {2, "unpack.tmp", 320, 9, 14, 0},
    {1, "pagefile.sys", 9200, 1, 0, 0},
};
static int twin[64][2], twins;

static void grow_one(int disk, const Entry* list, int n) {
    int stack[10]; stack[0] = disk; seed() = 77;
    for (int e = 0; e < n; e++) {
        const Entry& it = list[e];
        if (!it.many) { stack[it.depth] = add_node(stack[it.depth - 1], it.name, 0, true, 0); continue; }
        for (int i = 0; i < it.many; i++) {
            const int part = it.many > 1 ? 35 + rnd(130) : 100, age = it.many > 1 ? it.age + rnd(it.age / 3 + 1) : it.age;
            Str<120> name;
            if (it.many > 1) {  // «IMG.jpg» → «IMG 12.jpg»
                int dot = len(it.name); while (dot > 0 && it.name[dot] != '.') dot--;
                for (int c = 0; c < dot; c++) name.add(it.name[c]);
                name.add(" ").add((i64)(i + 1)).add(it.name + dot);
            } else name.add(it.name);
            const int node = add_node(stack[it.depth - 1], name.s, (u64)it.mb * 1048576ull * (u64)part / 100, false, TODAY - age);
            if (it.twin) { twin[twins][0] = node; twin[twins++][1] = it.twin; }
        }
    }
}
template <int N> static void grow(int disk, const Entry (&list)[N]) { grow_one(disk, list, N); }
void fill(const Label* roots, int n) {
    twins = grownCount = 0; grownSince = TODAY - 7; if (n > 1) add_node(-1, "", 0, true, 0);
    // Какими папки были неделю назад.
    static const struct { char disk; const char* name; int mb; } GREW[] = {{'D', "Записи экрана", 13900}, {'D', "Песочница", 6200}, {'D', "старый бот", 3300}, {'D', "Cache", 2700}, {'C', "CrashDumps", 1800}, {'C', "WinSxS", 1300}};
    for (int r = 0; r < n; r++) {
        const char letter = roots[r].s[0]; const int disk = add_node(n > 1 ? 0 : -1, roots[r].s, 0, true, 0);
        if (letter == 'C') grow(disk, DISK_C); else if (letter == 'E') grow(disk, DISK_E); else grow(disk, DISK_D);
        for (auto& g : GREW) if (g.disk == letter) for (int i = disk; i < count; i++) if (nodes[i].type == DIR) { const char *a = name_of(i), *b = g.name; while (*a && *a == *b) a++, b++; if (*a == *b) { grown[grownCount++] = {i, (i64)g.mb << 20}; break; } }
    }
    for (int i = 1; i < grownCount; i++) for (int j = i; j && grown[j].delta > grown[j - 1].delta; j--) swap(grown[j], grown[j - 1]);
    finish_tree(); find_advice();
}
int drives(Drive* out) {
    static Drive list[3] = {{"Диск C", "C:\\", 238ull << 30, 0, "Система"}, {"Диск D", "D:\\", 931ull << 30, 0, "Работа и игры"}, {"Диск E", "E:\\", 931ull << 30, 0, "Архив"}};
    for (int i = 0; i < 3; i++) { if (!list[i].used) { fill(&list[i].root, 1); list[i].used = nodes[0].size; } out[i] = list[i]; }
    return 3;
}
void find_copies() {
    copiesCount = 0; int used = 0;
    for (int t = 1; t < 9; t++) {
        Copies c = {used, 0, 0};
        for (int i = 0; i < twins; i++) if (twin[i][1] == t) { copyNodes[used++] = twin[i][0]; c.count++; c.size = nodes[twin[i][0]].size; }
        if (c.count < 2) continue;
        int at = copiesCount++; for (; at > 0 && copies[at - 1].size < c.size; at--) copies[at] = copies[at - 1];
        copies[at] = c;
    }
}
}

#ifdef WEB
namespace os {
bool demo = true; static float copyWork = -1;
int drives(Drive* out, int) { return demo::drives(out); }
void scan(const Label* roots, int n) { copyWork = -1; copiesCount = 0; demo::fill(roots, n); }
void stop() {}
const u32* preview(int, int&, int&, u32&) { return nullptr; }
bool scanning() { return false; }
u64 seen_bytes() { return 0; }
int denied() { return 0; }
int today() { return demo::TODAY; }
void find_copies() { demo::find_copies(); copyWork = 1; }
float copies_progress() { return copyWork; }
void show(const char*) {}
const char* recycle(const int*, int) { return nullptr; }
bool gone(int) { return true; }
void open_bin() {}
const char* start_path() { return "D:\\"; }
bool pick_folder(Label&) { return false; }
}
#endif
