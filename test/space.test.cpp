// Проверка логики и работы с диском: bash test/run.sh. Файлы только в своей временной папке.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#include "../space.h"
HWND window; namespace gfx { float scale() { return 1; } }
static int bad, all;
#define CHECK(x) do { all++; if (!(x)) { bad++; printf("НЕ ПРОШЛО %d: %s\n", __LINE__, #x); } } while (0)
static int by_name(const char* s) { for (int i = 0; i < count; i++) if (!strcmp(name_of(i), s)) return i; return -1; }
static bool advised(const char* title, int n) { for (int a = 0; a < adviceCount; a++) if (!strcmp(advice[a].title, title)) for (int i = 0; i < advice[a].count; i++) if (adviceNodes[advice[a].first + i] == n) return true; return false; }
static bool advised_any(int n) { for (int a = 0; a < adviceCount; a++) for (int i = 0; i < advice[a].count; i++) if (inside(adviceNodes[advice[a].first + i], n) || inside(n, adviceNodes[advice[a].first + i])) return true; return false; }
static int put(int parent, const char* name, int mb, int age) { return add_node(parent, name, (u64)mb << 20, false, os::today() - age); }
static int dir(int parent, const char* name) { return add_node(parent, name, 0, true, 0); }

static void logic() {
    for (const char* p : {"C:\\", "C:\\Windows", "c:\\windows\\System32\\a.dll", "C:\\Program Files\\X", "C:\\Program Files (x86)", "C:\\ProgramData\\x", "C:\\pagefile.sys", "C:\\Users", "C:\\Users\\me", "C:\\Users\\Вася\\AppData\\Local", "C:\\Users\\me\\Documents", "C:\\Users\\me\\.ssh\\id", "C:\\Users\\me\\NTUSER.DAT", "\\\\server\\share\\a", "", "C:\\Users\\me\\AppData\\Local\\Packages\\x", "C:\\Windows\\Temp", "D:\\$RECYCLE.BIN\\x", "D:\\System Volume Information"}) CHECK(protected_path(p));
    for (const char* p : {"C:\\Users\\me\\Documents\\a.txt", "C:\\Windows\\Temp\\x.tmp", "D:\\Windows старые\\a", "D:\\Игры", "C:\\Users\\me\\AppData\\Local\\Temp\\x", "C:\\Users\\me\\Downloads\\setup.exe"}) CHECK(!protected_path(p));
    CHECK(!strcmp(human(0).s, "0 Б")); CHECK(!strcmp(human(1536).s, "1,5 КБ")); CHECK(!strcmp(human(1024).s, "1 КБ")); CHECK(!strcmp(human(5ull << 40).s, "5 ТБ")); CHECK(!strcmp(human(1023).s, "1023 Б")); CHECK(!strcmp(human(1628).s, "1,6 КБ")); CHECK(!strcmp(human((1 << 20) - 1).s, "1 МБ")); CHECK(!strcmp(human((u64)(311.6 * (1 << 30))).s, "312 ГБ"));
    CHECK(!strcmp(ago(os::today() - 21).s, "21 день назад")); CHECK(!strcmp(ago(os::today() - 12).s, "12 дней назад")); CHECK(!strcmp(ago(os::today() - 730).s, "2 года назад")); CHECK(!strcmp(ago(os::today()).s, "сегодня"));
    CHECK(has_letters("Отчёт ИЮНЬ.docx", "июнь")); CHECK(has_letters("ПРОЕКТ", "роек")); CHECK(has_letters("ABC.TXT", "bc.t")); CHECK(!has_letters("abc", "abcd")); CHECK(has_letters("Ёлка", "ёл"));

    const int c = add_node(-1, "C:\\", 0, true, 0), users = dir(c, "Users"), me = dir(users, "me"), app = dir(dir(me, "AppData"), "Local"), temp = dir(app, "Temp"), templates = dir(app, "Templates");
    const int fresh = put(temp, "now.tmp", 50, 1), stale = put(temp, "old.tmp", 60, 9), keep = put(templates, "keep.tmp", 70, 900);
    const int cache = dir(dir(dir(dir(dir(app, "Google"), "Chrome"), "User Data"), "Default"), "Cache"); put(cache, "data_1", 300, 1);
    const int load = dir(me, "Downloads"), setup = put(load, "setup.EXE", 90, 40), news = put(load, "new.exe", 90, 3);
    const int work = dir(me, "work"), a = dir(work, "a"), am = dir(a, "node_modules"); put(a, "package.json", 0, 100); put(am, "x.js", 200, 100);
    const int b = dir(work, "b"), bm = dir(b, "node_modules"); put(b, "package.json", 0, 2); put(bm, "x.js", 200, 2); const int d = dir(work, "d"), dm = dir(d, "node_modules"); put(dm, "x.js", 200, 200);
    const int film = put(work, "film.mkv", 900, 500), young = put(work, "young.mkv", 900, 50); const int win = dir(c, "Windows"), sys = put(win, "huge.mkv", 3000, 900), wt = dir(win, "Temp"), wtf = put(wt, "w.tmp", 30, 30), page = put(c, "pagefile.sys", 9000, 900);
    finish_tree(); find_advice();
    CHECK(nodes[c].size == (u64)(50 + 60 + 70 + 300 + 90 + 90 + 200 * 3 + 900 * 2 + 3000 + 30 + 9000) << 20); CHECK(nodes[me].files == 13); CHECK(nodes[nodes[c].child].size >= nodes[nodes[nodes[c].child].next].size);
    CHECK(advised("Временные файлы", stale)); CHECK(!advised_any(fresh)); CHECK(!advised_any(keep)); CHECK(advised("Временные файлы", wtf)); CHECK(advised("Кэш браузеров", cache));
    CHECK(advised("Старые установщики", setup)); CHECK(!advised_any(news)); CHECK(advised("Забытые node_modules", am)); CHECK(!advised_any(bm)); CHECK(!advised_any(dm)); CHECK(advised("Большие и давно забытые", film)); CHECK(!advised_any(young)); CHECK(!advised_any(sys)); CHECK(!advised_any(page));

    static Was was[100]; const int n = snapshot(was, 100); CHECK(n > 5); for (int i = 1; i < n; i++) CHECK(was[i - 1].key < was[i].key);
    compare(was, n, 5); CHECK(grownCount == 0);
    const u64 before = nodes[c].size; for (int p = bm; p >= 0; p = nodes[p].parent) nodes[p].size += 500 << 20; compare(was, n, 5); CHECK(grownCount == 1 && grown[0].node == bm && grown[0].delta == 500 << 20); for (int p = bm; p >= 0; p = nodes[p].parent) nodes[p].size -= 500 << 20;
    detach(work); CHECK(nodes[c].size == before - nodes[work].size); CHECK(!strcmp(name_of(nodes[c].child), "pagefile.sys")); attach(work); CHECK(nodes[c].size == before);

    // Плитки: площадь по размеру, ничего не вылезает и не накрывает соседей, под мышкой то, что нарисовано.
    layout_tiles(c, 900, 600, false); CHECK(tileCount > 8); int outside = 0, mixed = 0, lost = 0, cover = 0;
    for (int i = 0; i < tileCount; i++) {
        const Tile& t = tiles[i]; outside += t.r.x < -.6f || t.r.y < -.6f || t.r.x + t.r.w > 900.6f || t.r.y + t.r.h > 600.6f; int sum = 0; for (u8 v : t.mix) sum += v; mixed += t.kind == FOLD && (sum < 97 || sum > 103);
        if (t.kind != OPEN) lost += find_tile(t.r.x + t.r.w / 2, t.r.y + t.r.h / 2) != i;
        for (int j = 0; j < i; j++) { const Rect &x = t.r, &y = tiles[j].r; if (tiles[j].kind != OPEN && t.kind != OPEN) cover += x.x < y.x + y.w - .1f && y.x < x.x + x.w - .1f && x.y < y.y + y.h - .1f && y.y < x.y + x.h - .1f; }
    }
    CHECK(!outside); CHECK(!mixed); CHECK(!lost); CHECK(!cover);
    const auto tile = [](int n) { for (int i = 0; i < tileCount; i++) if (tiles[i].node == n && tiles[i].kind != REST) return &tiles[i]; return (Tile*)nullptr; };
    CHECK(tile(page) && tile(film)); const float want = 905.f * 605 * 9000 / (float)(nodes[c].size >> 20), got = tile(page) ? (tile(page)->r.w + 5) * (tile(page)->r.h + 5) : 0; CHECK(got > want * .95f && got < want * 1.05f);
    static u32 px[600 * 400];
    draw_rings(px, 600, 400, c, {true, -1}); CHECK(find_rings(c, 300, 200, 600, 400) == c); CHECK(find_rings(c, 1, 1, 600, 400) == -1); const int right = find_rings(c, 380, 200, 600, 400); CHECK(right > 0 && inside(right, c));
}
static void tree_list() {
    // Дерево в списке: порядок, раскрытие, несколько дисков сразу.
    const int pc = add_node(-1, "", 0, true, 0), c = dir(pc, "C:\\"), d = dir(pc, "D:\\"), a = dir(c, "папка"); put(c, "файл 10.txt", 5, 3); put(c, "файл 2.txt", 5, 9); put(c, "Аня.txt", 90, 1); const int deep = put(a, "внутри.txt", 40, 2); put(d, "x.iso", 700, 1);
    finish_tree(); find_advice(); Path p; path_of(deep, p); CHECK(!strcmp(p.s, "C:\\папка\\внутри.txt")); path_of(c, p); CHECK(!strcmp(p.s, "C:\\")); CHECK(nodes[pc].size == (u64)840 << 20);
    const auto is = [](std::initializer_list<const char*> want) { if ((int)want.size() != lineCount) return false; int i = 0; for (const char* s : want) if (strcmp(name_of(lines[i++].node), s)) return false; return true; };
    close_all(); build_lines(pc, BY_SIZE, true); CHECK(is({"D:\\", "C:\\"})); set_open(c, true); build_lines(pc, BY_SIZE, true); CHECK(lineCount == 6 && lines[2].depth == 1);
    build_lines(c, BY_NAME, false); CHECK(is({"папка", "Аня.txt", "файл 2.txt", "файл 10.txt"})); build_lines(c, BY_SIZE, false); CHECK(!strcmp(name_of(lines[3].node), "Аня.txt")); build_lines(c, BY_DAY, true); CHECK(!strcmp(name_of(lines[3].node), "файл 2.txt"));
    set_open(a, true); build_lines(c, BY_NAME, false); CHECK(is({"папка", "внутри.txt", "Аня.txt", "файл 2.txt", "файл 10.txt"})); CHECK(!is_open(d)); close_all(); CHECK(!is_open(a));
    static char name[40]; const int big = dir(d, "много"); { for (int i = 0; i < 900; i++) put(a, "снимок.jpg", 5, 1); finish_tree(); layout_tiles(a, 900, 600, false); CHECK(tileCount > 800); layout_tiles(a, 300, 200, false); CHECK(tileCount >= 1 && tileCount < 400); } for (int i = 0; i < 100000; i++) { sprintf(name, "f %d", (i * 7919) % 100000); add_node(big, name, (u64)i, false, 0); } finish_tree(); const ULONGLONG t = GetTickCount64(); build_lines(big, BY_NAME, false); bool ok = lineCount == 100000; for (int i = 0; i < 100000 && ok; i++) { sprintf(name, "f %d", i); ok = !strcmp(name_of(lines[i].node), name); } CHECK(ok); printf("100 тысяч имён по порядку: %d мс\n", (int)(GetTickCount64() - t));
}
static void file(const wchar_t* root, const wchar_t* name, int bytes, int fill, int age = 0) {
    wchar_t p[900]; wsprintfW(p, L"\\\\?\\%s\\%s", root, name); HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) { printf("не создал %ls %lu\n", p, GetLastError()); return; }
    static u8 b[1 << 16]; memset(b, fill, sizeof b); DWORD n; for (int left = bytes; left > 0; left -= (int)sizeof b) { b[0] = (u8)(left >> 12); WriteFile(f, b, (DWORD)min(left, (int)sizeof b), &n, nullptr); }
    if (age) { FILETIME t; GetSystemTimeAsFileTime(&t); ULARGE_INTEGER v = {{t.dwLowDateTime, t.dwHighDateTime}}; v.QuadPart -= 864000000000ull * (u64)age; t = {v.LowPart, v.HighPart}; SetFileTime(f, nullptr, nullptr, &t); } CloseHandle(f);
}
static void folder(const wchar_t* root, const wchar_t* name) { wchar_t p[900]; wsprintfW(p, L"\\\\?\\%s\\%s", root, name); CreateDirectoryW(p, nullptr); }
static void disk(const wchar_t* root, const char* utf) {
    const int M = 1 << 20; folder(root, L"а"); folder(root, L"а\\вложенная"); folder(root, L"b"); folder(root, L"пустая");
    file(root, L"а\\копия 1.bin", 3 * M, 7); file(root, L"b\\копия 2.bin", 3 * M, 7); file(root, L"а\\вложенная\\почти.bin", 3 * M, 8); file(root, L"b\\старый.txt", 1000, 1, 400);
    wchar_t p[900], q[900]; wsprintfW(p, L"%s\\b\\ссылка.bin", root); file(root, L"b\\другой.bin", 2 * M, 3); wsprintfW(q, L"%s\\b\\другой.bin", root); CreateHardLinkW(p, q, nullptr);
    wchar_t deep[700] = L"b"; for (int i = 0; i < 9; i++) { lstrcatW(deep, L"\\длинная папка с очень длинным именем"); folder(root, deep); } lstrcatW(deep, L"\\глубоко.bin"); file(root, deep, 3 * M, 7);
    { const Label r(utf); os::scan(&r, 1); } while (os::scanning()) Sleep(5);
    CHECK(nodes[0].files == 7); CHECK(nodes[0].size == (u64)(3 * M * 4 + 2 * M * 2 + 1000)); CHECK(by_name("глубоко.bin") > 0); CHECK(!strcmp(ago(nodes[by_name("старый.txt")].day).s, "1 год назад")); CHECK(by_name("пустая") > 0); CHECK(grownSince == 0);
    os::find_copies(); while (os::copies_progress() < 1) Sleep(5);
    CHECK(copiesCount == 1); CHECK(copies[0].count == 3 && copies[0].size == (u64)3 * M); bool almost = false; for (int i = 0; i < copies[0].count; i++) almost |= copyNodes[i] == by_name("почти.bin"); CHECK(!almost);
    const int one = by_name("копия 2.bin"), dirNode = by_name("вложенная"); const int gone[] = {one, dirNode}; CHECK(os::recycle(gone, 2) == nullptr); CHECK(os::gone(one) && os::gone(dirNode)); CHECK(!os::gone(by_name("копия 1.bin")));
    { const Label r(utf); os::scan(&r, 1); } while (os::scanning()) Sleep(5); CHECK(nodes[0].files == 5); CHECK(grownCount == 0 && grownSince == os::today());
    { const Label r(utf); os::scan(&r, 1); os::stop(); } while (os::scanning()) Sleep(5); CHECK(count == 0);  // отмена
    const Label two[] = {Label(utf).add("\\а"), Label(utf).add("\\b")}; os::scan(two, 2); while (os::scanning()) Sleep(5); CHECK(!name_of(0)[0] && nodes[0].files == 5 && by_name("глубоко.bin") > 0);
}
namespace os { extern int mostThreads; }
static void speed(const char* path) { const ULONGLONG t = GetTickCount64(); const Label r(path); os::scan(&r, 1); while (os::scanning()) Sleep(5); printf("%s: %d узлов, %s, закрыто папок %d, %.1f с\n", path, count, human(nodes[0].size).s, os::denied(), (double)(GetTickCount64() - t) / 1000); }

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); char utf[600]; WideCharToMultiByte(CP_UTF8, 0, argv[2], -1, utf, 600, nullptr, nullptr);
    if (argv[1][0] == L's') { if (argc > 3) os::mostThreads = _wtoi(argv[3]); speed(utf); return 0; }
    logic(); tree_list(); disk(argv[2], utf); printf("проверок %d, ошибок %d\n", all, bad); return bad != 0;
}
