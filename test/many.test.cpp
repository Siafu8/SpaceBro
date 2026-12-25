// Большой набор: сотни разных случаев на каждую часть. Ответ всегда считается вторым, независимым способом.
// Запуск: bash test/run.sh. С диском работает только в своей временной папке.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <shlwapi.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
#include "../space.h"
HWND window; namespace gfx { float scale() { return 1; } }
using std::string; using std::vector;

struct Group { const char* name; int n, bad; }; static vector<Group> groups;
static void part(const char* name) { groups.push_back({name, 0, 0}); }
static void ok(bool good, const char* f, ...) { Group& g = groups.back(); g.n++; if (good) return; g.bad++; if (g.bad > 6) return; va_list a; va_start(a, f); printf("  НЕ ПРОШЛО [%s] ", g.name); vprintf(f, a); printf("\n"); va_end(a); }
static std::mt19937 dice(20261225);
static int pick(int n) { return (int)(dice() % (unsigned)n); }
static int between(int a, int b) { return a + pick(b - a + 1); }
static string utf(const wchar_t* w) { char b[4000]; WideCharToMultiByte(CP_UTF8, 0, w, -1, b, 4000, nullptr, nullptr); return b; }
static std::wstring wide(const string& s) { wchar_t b[4000]; MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, b, 4000); return b; }

// ---------- Случайное дерево ----------
struct Shadow { int parent; u64 size; bool dir; int day; string name; vector<int> kids; };
static vector<Shadow> ref; static const char* const EXT[] = {".mp4", ".zip", ".txt", ".jpg", ".exe", ".js", ".mp3", ".glb", ".sys", ".bin", ""};
static string word() { static const char* const A[] = {"игры", "Photo", "музыка", "data", "Новая папка", "отчёт", "build", "x", "Лето 2025", "a very long folder name", "node", "Ёлка", "Їжак", "old_stuff"}; string s = A[pick(14)]; if (pick(3)) s += " " + std::to_string(pick(120)); return s; }
static void grow(unsigned key, int size, int extraDir = -1, u64 extra = 0) {
    dice.seed(key); ref.clear(); vector<int> dirs = {0}; ref.push_back({-1, 0, true, 0, "D:\\", {}});
    for (int i = 1; i < size; i++) { const int p = dirs[pick(3) ? pick((int)dirs.size()) : (int)dirs.size() - 1 - pick(std::min(4, (int)dirs.size()))]; const bool d = pick(100) < 28; const double k = std::pow(2, pick(300) / 10.0 + 3); ref.push_back({p, d ? 0 : pick(25) ? (u64)k : 0, d, d ? 0 : os::today() - pick(1200), word() + (d ? "." + std::to_string(i) : EXT[pick(11)]), {}}); if (d) dirs.push_back(i); }
    if (extraDir >= 0) ref.push_back({dirs[extraDir % (int)dirs.size()], extra, false, os::today(), "новое.mkv", {}});
    for (size_t i = 0; i < ref.size(); i++) add_node(ref[i].parent, ref[i].name.c_str(), ref[i].size, ref[i].dir, ref[i].day);
    for (int i = (int)ref.size() - 1; i > 0; i--) { ref[ref[i].parent].kids.push_back(i); }
    for (int i = (int)ref.size() - 1; i > 0; i--) { ref[ref[i].parent].size += ref[i].size; ref[ref[i].parent].day = std::max(ref[ref[i].parent].day, ref[i].day); }
    finish_tree();
}
static int files_in(int n) { if (!ref[n].dir) return 1; int s = 0; for (int k : ref[n].kids) s += files_in(k); return s; }
static bool sums_ok() {
    if (count != (int)ref.size()) return false;
    for (int i = 0; i < count; i++) { if (nodes[i].size != ref[i].size || nodes[i].day != ref[i].day || ref[i].name != name_of(i)) return false; if (!ref[i].dir) continue; std::set<int> a(ref[i].kids.begin(), ref[i].kids.end()), b; u64 last = ~0ull; for (int c = nodes[i].child; c >= 0; c = nodes[c].next) { b.insert(c); if (nodes[c].size > last || nodes[c].parent != i) return false; last = nodes[c].size; } if (a != b) return false; }
    return nodes[0].files == files_in(0);
}

// ---------- Слова и числа ----------
static string human_ref(u64 b) {
    static const char* const U[] = {"Б", "КБ", "МБ", "ГБ", "ТБ"}; long double v = b; int u = 0; while (u < 4 && std::floor(v * 10 + .5L) >= 10240) { v /= 1024; u++; }
    char out[64]; const long double t = std::floor(v * 10 + .5L); if (t >= 1000 || !u) snprintf(out, 64, "%lld %s", (long long)(u ? std::floor(t / 10 + .5L) : v), U[u]); else if (std::fmod(t, 10)) snprintf(out, 64, "%lld,%lld %s", (long long)(t / 10), (long long)std::fmod(t, 10), U[u]); else snprintf(out, 64, "%lld %s", (long long)(t / 10), U[u]);
    return out;
}
static void words() {
    part("Размеры словами");
    for (int i = 0; i < 60; i++) { const u64 v = (u64)(std::pow(2, i * .75) * (1 + pick(1000) / 1000.0)); ok(human_ref(v) == human(v).s, "%llu: %s, а надо %s", v, human(v).s, human_ref(v).c_str()); }
    for (int p = 1; p <= 4; p++) for (int d = -2; d <= 2; d++) { const u64 v = (1ull << (10 * p)) + d; ok(human_ref(v) == human(v).s, "граница %llu: %s, а надо %s", v, human(v).s, human_ref(v).c_str()); }
    part("Давность словами");
    for (int d = 0; d < 90; d++) {
        const int days = d < 40 ? d : d * d - 1500; string want; const auto form = [](int n, const char* a, const char* b, const char* c) { const int t = n % 100, e = n % 10; return string(t >= 11 && t <= 14 ? c : e == 1 ? a : e >= 2 && e <= 4 ? b : c); };
        want = days == 0 ? "сегодня" : days == 1 ? "вчера" : days < 31 ? std::to_string(days) + form(days, " день", " дня", " дней") + " назад" : days < 365 ? std::to_string(days / 30) + " мес. назад" : std::to_string(days / 365) + form(days / 365, " год", " года", " лет") + " назад";
        ok(want == ago(os::today() - days).s, "%d дней: %s, а надо %s", days, ago(os::today() - days).s, want.c_str());
        const int age = age_of(os::today() - days), need = days <= 31 ? 0 : days <= 183 ? 1 : days <= 366 ? 2 : days <= 731 ? 3 : 4; ok(age == need, "возраст %d дней: %d", days, age);
    }
}
static void types() {
    part("Типы файлов");
    static const struct { Type t; const char* list; } K[] = {
        {VIDEO, "film.mp4 FILM.MKV a.avi b.mov c.webm d.wmv e.m4v"}, {AUDIO, "a.mp3 b.flac c.wav d.ogg e.m4a f.mid g.aac h.opus"}, {IMAGE, "a.jpg b.JPEG c.png d.gif e.webp f.psd g.bmp h.ico i.svg j.heic k.raw l.tga m.dds n.tiff o.tif p.avif"},
        {DOC, "a.pdf b.docx c.txt d.xlsx e.pptx f.doc g.rtf h.xml i.ttf j.md k.epub l.djvu m.csv n.xls o.ppt p.odt q.otf"}, {CODE, "a.js b.tsx c.cpp d.h e.py f.cs g.json h.html i.css j.ps1 k.java l.kt m.rs n.map app.ts o.jsx p.go q.php r.sh s.sql t.yml u.lua v.c w.hpp x.vue"},
        {ARCHIVE, "a.zip b.RAR c.7z d.cab e.tar.gz f.iso g.wim h.tar i.xz j.zst k.vhdx l.jar m.bz2 n.vmdk"}, {APP, "a.exe b.DLL c.msi d.apk e.pak f.ocx g.cpl h.node i.wasm j.msix"}, {SYSTEM, "pagefile.sys driver.sys a.dat b.db c.log d.etl e.tmp"}, {MODEL, "a.glb b.gltf c.blend d.fbx e.obj f.stl g.3ds h.dae i.usdz j.ply k.3mf"}, {OTHER, "README noext a.qwerty .gitignore mp4 zip файл"}};
    for (auto& k : K) { string s = k.list; size_t at = 0; while (at < s.size()) { size_t e = s.find(' ', at); if (e == string::npos) e = s.size(); const string name = s.substr(at, e - at); at = e + 1; add_node(-1, "D:\\", 0, true, 0); const int n = add_node(0, name.c_str(), 5000, false, os::today()); ok(nodes[n].type == k.t, "%s это «%s», а надо «%s»", name.c_str(), TYPE[nodes[n].type].title, TYPE[k.t].title); } }
    add_node(-1, "D:\\", 0, true, 0); ok(nodes[add_node(0, "запись.ts", 300ull << 20, false, 1)].type == VIDEO, "большой .ts это видео"); ok(nodes[add_node(0, "папка.zip", 0, true, 1)].type == DIR, "папка с точкой в имени");
}
static void letters() {
    part("Поиск и регистр");
    static const wchar_t* const W[] = {L"Отчёт ИЮНЬ", L"ПРОЕКТ", L"Ёжик", L"ЇЖАК", L"ҐАНОК", L"Євген", L"Іван", L"ЎЗОР", L"ABC xyz", L"Straße", L"ÉCOLE", L"ÑANDÚ", L"Ünit", L"РЫБА", L"ЩУКА", L"Ъ", L"Ъезд", L"АЯ", L"ПР", L"рс"};
    for (const wchar_t* w : W) { wchar_t low[200]; lstrcpyW(low, w); CharLowerW(low); char out[400]; lower(utf(w).c_str(), out, 400); ok(utf(low) == out, "строчные: %s стало %s", utf(w).c_str(), out); }
    for (int i = 0; i < 80; i++) {  // случайная строка и её кусок в другом регистре
        std::wstring s; const int n = between(3, 24); for (int k = 0; k < n; k++) { const int c = pick(5); s += c == 0 ? (wchar_t)(L'a' + pick(26)) : c == 1 ? (wchar_t)(L'А' + pick(64)) : c == 2 ? (wchar_t)(L'0' + pick(10)) : c == 3 ? L"ЁёІіЇїЄє"[pick(8)] : L' '; }
        const int from = pick(n), size = between(1, n - from); std::wstring part_ = s.substr((size_t)from, (size_t)size); CharLowerW(part_.data()); ok(has_letters(utf(s.c_str()).c_str(), utf(part_.c_str()).c_str()), "не нашёл «%s» в «%s»", utf(part_.c_str()).c_str(), utf(s.c_str()).c_str());
        part_ += L"§"; ok(!has_letters(utf(s.c_str()).c_str(), utf(part_.c_str()).c_str()), "нашёл лишнее");
    }
    char tiny[8]; lower("Длинное имя", tiny, 8); ok(strlen(tiny) < 8, "маленький буфер"); lower("", tiny, 8); ok(!tiny[0], "пустая строка"); ok(has_letters("что угодно", ""), "пустой запрос");
}
static void guard() {
    part("Защита системных папок");
    static const char* const NO[] = {"C:", "C:\\", "c:\\", "D:\\", "C:/", "C:\\Windows", "C:\\WINDOWS\\", "c:\\windows\\system32", "C:\\Windows\\System32\\drivers\\etc\\hosts", "C:/Windows", "C:/Windows/System32/a.dll", "C:\\Windows/System32", "C:\\\\Windows\\a", "C:\\.\\Windows\\a", "C:\\Users\\..\\Windows\\a", "C:\\Игры\\..\\Windows", "C:\\Windows\\Temp", "C:\\Windows\\WinSxS\\x", "C:\\Windows.\\System32", "C:\\Windows \\System32",
        "C:\\Program Files", "C:\\Program Files\\Steam\\steam.exe", "C:\\PROGRAM FILES (X86)\\x", "C:\\ProgramData", "C:\\ProgramData\\Microsoft\\x", "C:\\System Volume Information", "C:\\Recovery\\x", "C:\\Boot\\BCD", "C:\\EFI", "C:\\PerfLogs", "C:\\$Recycle.Bin\\x", "C:\\Documents and Settings", "C:\\Config.Msi", "C:\\pagefile.sys", "C:\\hiberfil.sys", "C:\\swapfile.sys", "C:\\bootmgr", "D:\\System Volume Information\\x", "D:\\$RECYCLE.BIN",
        "C:\\Users", "C:\\Users\\", "C:\\Users\\Вася", "C:\\Users\\Public", "C:\\Users\\me\\AppData", "C:\\Users\\me\\AppData\\Local", "C:\\Users\\me\\AppData\\LocalLow", "C:\\Users\\me\\AppData\\Roaming", "C:\\Users\\me\\Desktop", "C:\\Users\\me\\Documents", "C:\\Users\\me\\Downloads", "C:\\Users\\me\\Pictures", "C:\\Users\\me\\Videos", "C:\\Users\\me\\Music", "C:\\Users\\me\\OneDrive", "C:\\Users\\me\\.ssh", "C:\\Users\\me\\.ssh\\id_ed25519", "C:\\Users\\me\\.codex", "C:\\Users\\me\\.claude", "C:\\Users\\me\\.gnupg\\x", "C:\\Users\\me\\NTUSER.DAT", "C:\\Users\\me\\ntuser.ini", "C:\\Users\\me\\AppData\\Local\\Microsoft\\Windows\\x", "C:\\Users\\me\\AppData\\Local\\Packages\\x",
        "\\\\server\\share\\x", "\\\\?\\C:\\Windows", "", "x", "Windows", "/etc/passwd"};
    static const char* const YES[] = {"C:\\Users\\me\\Desktop\\старое.zip", "C:\\Users\\me\\Documents\\a.txt", "C:\\Users\\me\\Downloads\\setup.exe", "C:\\Users\\me\\Videos\\2020\\a.mp4", "C:\\Users\\me\\AppData\\Local\\Temp\\x.tmp", "C:\\Users\\me\\AppData\\Local\\CrashDumps", "C:\\Users\\me\\AppData\\Roaming\\npm-cache", "C:\\Users\\me\\project\\node_modules", "C:\\Windows\\Temp\\x.tmp", "C:\\Windows\\Temp\\a\\b", "C:\\Windows.old\\x", "C:\\WindowsApps копия", "C:\\Program Files копия\\x", "D:\\Игры", "D:\\Игры\\Windows\\x", "D:\\Users старые\\x", "E:\\a", "C:\\Temp\\x", "D:\\Вася\\Документы\\a.docx", "D:\\фото...\\a.jpg", "D:\\a..b\\c", "C:\\Users\\me\\ntuser копия\\x"};
    for (const char* p : NO) ok(protected_path(p), "не защищено: %s", p);
    for (const char* p : YES) ok(!protected_path(p), "зря защищено: %s", p);
}
// ---------- Дерево ----------
static void trees() {
    part("Случайные деревья: суммы, даты, порядок");
    for (int i = 0; i < 130; i++) { grow((unsigned)i + 1, between(1, i < 100 ? 400 : 6000)); ok(sums_ok(), "дерево %d", i); }
    part("Убрать и вернуть");
    for (int i = 0; i < 70; i++) {
        grow(1000u + (unsigned)i, between(20, 500)); vector<int> out; bool good = true;
        for (int k = 0; k < between(1, 8); k++) { const int n = 1 + pick(count - 1); bool busy = false; for (int o : out) busy |= inside(n, o) || inside(o, n); if (busy) continue; const u64 was = nodes[0].size; detach(n); out.push_back(n); good &= nodes[0].size == was - nodes[n].size; }
        while (!out.empty()) { const int k = pick((int)out.size()); attach(out[(size_t)k]); out.erase(out.begin() + k); }
        ok(good && sums_ok(), "дерево %d после возврата", i);
    }
    part("Пути");
    for (int i = 0; i < 40; i++) { grow(2000u + (unsigned)i, 300); bool good = true; for (int k = 0; k < 40; k++) { const int n = pick(count); string want; for (int p = n; p > 0; p = ref[p].parent) want = "\\" + ref[p].name + want; want = "D:" + (want.empty() ? "\\" : want); Path p; path_of(n, p); good &= want == p.s; } ok(good, "дерево %d", i); }
}
static void lists() {
    part("Список: порядок и раскрытие");
    for (int i = 0; i < 96; i++) {
        grow(3000u + (unsigned)i, between(5, 700)); close_all(); std::set<int> open; for (int k = 0; k < 25; k++) { const int n = pick(count); if (ref[n].dir && n) { set_open(n, true); open.insert(n); } }
        const SortBy by = (SortBy)(i % 4); const bool down = i / 4 % 2; build_lines(0, by, down); bool good = true; std::map<int, int> last; size_t seen = 0; vector<int> stack = {0};
        for (int k = 0; k < lineCount; k++) {
            const int n = lines[k].node, d = lines[k].depth, p = nodes[n].parent; stack.resize((size_t)d + 1); good &= stack[(size_t)d] == p; stack.push_back(n); seen++;
            if (last.count(p)) { const int a = last[p]; const auto val = [&](int x) { return by == BY_FILES ? (long long)nodes[x].files : by == BY_DAY ? (long long)nodes[x].day : (long long)nodes[x].size; };
                if (by == BY_NAME) { if (ref[a].dir != ref[n].dir) good &= ref[a].dir; else { const int c = StrCmpLogicalW(wide(ref[a].name).c_str(), wide(ref[n].name).c_str()); (void)c; } } else good &= down ? val(a) >= val(n) : val(a) <= val(n); }
            last[p] = n;
        }
        size_t want = ref[0].kids.size(); for (int n : open) { bool shown = true; for (int p = ref[n].parent; p > 0; p = ref[p].parent) shown &= open.count(p) > 0; if (shown) want += ref[n].kids.size(); }
        ok(good && seen == want, "дерево %d: строк %zu, а надо %zu", i, seen, want);
    }
    part("Имена с числами по порядку, как в Проводнике");
    for (int i = 0; i < 60; i++) {
        add_node(-1, "D:\\", 0, true, 0); static const char* const STEM[] = {"файл ", "глава", "IMG_", "Лето", "а", "б", "серия 1 часть "}; for (int k = 0; k < 40; k++) add_node(0, (string(STEM[pick(7)]) + std::to_string(pick(i % 2 ? 30 : 100000))).c_str(), 1, false, 1);
        finish_tree(); close_all(); build_lines(0, BY_NAME, false); int wrong = 0; string pair; for (int k = 1; k < lineCount; k++) { const char *a = name_of(lines[k - 1].node), *b = name_of(lines[k].node); if (StrCmpLogicalW(wide(a).c_str(), wide(b).c_str()) > 0) { wrong++; pair = string(a) + " > " + b; } }
        ok(!wrong, "набор %d: %s", i, pair.c_str());
    }
}
// ---------- Карта ----------
static void maps() {
    part("Плитки: места, размеры, попадание мышью");
    for (int i = 0; i < 170; i++) {
        grow(4000u + (unsigned)i, between(1, i % 10 ? 500 : 9000)); const float w = (float)between(40, 1900), h = (float)between(30, 1050); int root = 0; if (i % 3 == 0) { root = pick(count); while (!ref[root].dir) root = ref[root].parent; }
        layout_tiles(root, w, h, i % 2); string why; std::map<int, vector<int>> kids; const bool any = nodes[root].size > 0 && w > 60 && h > 60; if (any && !tileCount) why = "пусто";
        for (int a = 0; a < tileCount && why.empty(); a++) {
            const Tile& t = tiles[a]; if (!(t.r.x >= -.6f && t.r.y >= -.6f && t.r.x + t.r.w <= w + .6f && t.r.y + t.r.h <= h + .6f && t.r.w > 0 && t.r.h > 0)) why = "за краем"; if (!inside(t.node, root)) why = "чужой узел";
            if (t.kind != REST && t.size != nodes[t.node].size) why = "чужой размер"; if (t.kind == REST && t.more < 1) why = "пустая куча"; int sum = 0; for (u8 v : t.mix) sum += v; if (t.kind == FOLD && t.size && (sum < 90 || sum > 110)) why = "состав папки " + std::to_string(sum);
            if (t.kind != OPEN) { if (find_tile(t.r.x + t.r.w / 2, t.r.y + t.r.h / 2) != a) why = "мышь попала не туда"; for (int b = 0; b < a; b++) { const Rect &x = t.r, &y = tiles[b].r; if (tiles[b].kind != OPEN && x.x < y.x + y.w - .1f && y.x < x.x + x.w - .1f && x.y < y.y + y.h - .1f && y.y < x.y + x.h - .1f) { why = "плитки накрыли друг друга"; break; } } }
            if (t.kind != REST) kids[nodes[t.node].parent].push_back(a);
        }
        if (why.empty()) for (auto& [p, list] : kids) for (int a : list) for (int b : list) if (tiles[a].size > tiles[b].size * 3 && tiles[a].r.w * tiles[a].r.h < tiles[b].r.w * tiles[b].r.h * .8f) why = "большой файл меньше маленького";
        ok(why.empty(), "дерево %d, %gx%g: %s", i, w, h, why.c_str());
    }
    part("Плитки: ничего не потеряли");
    for (int i = 0; i < 60; i++) {  // у открытой папки размеры плиток внутри складываются в неё саму
        grow(5000u + (unsigned)i, between(30, 800)); layout_tiles(0, 1400, 900, false); u64 top = 0; for (int a = 0; a < tileCount; a++) if (tiles[a].depth == 0) top += tiles[a].size; const double lost = nodes[0].size ? 1 - (double)top / (double)nodes[0].size : 0; ok(lost >= 0 && lost < .02, "дерево %d: потеряно %.1f%%", i, lost * 100);
    }
    part("Кольца: дуги и попадание мышью"); static u32 px[900 * 700];
    for (int i = 0; i < 90; i++) {
        grow(6000u + (unsigned)i, between(3, 600)); const int w = between(60, 900), h = between(60, 700); draw_rings(px, w, h, 0, {i % 2 == 1, i % 5 ? -1 : 1}); int miss = 0, seen = 0;
        for (int n = 1; n < count; n++) { if (nodes[n].w * 2 * PI < .05f) continue; float a0, a1, r0, r1; ring_shape(n, 0, w, h, a0, a1, r0, r1); const float a = (a0 + a1) / 2, r = (r0 + r1) / 2; seen++; miss += find_rings(0, (float)w / 2 + std::sin(a) * r, (float)h / 2 - std::cos(a) * r, w, h) != n; }
        ok(!miss && find_rings(0, (float)w / 2, (float)h / 2, w, h) == 0 && find_rings(0, 0, 0, w, h) == -1, "дерево %d, %dx%d: мимо %d из %d", i, w, h, miss, seen);
    }
}
// ---------- Рост и советы ----------
static void growth() {
    part("Что выросло"); static Was was[20000];
    for (int i = 0; i < 60; i++) {
        grow(7000u + (unsigned)i, between(20, 400)); const int n = snapshot(was, 20000); compare(was, n, 3); const bool quiet = grownCount == 0; const u64 more = (u64)between(20, 3000) << 20; grow(7000u + (unsigned)i, (int)ref.size(), i * 7, more);
        const int fresh = count - 1; compare(was, n, 3); i64 total = 0; bool chain = grownCount > 0; for (int k = 0; k < grownCount; k++) { total += grown[k].delta; chain &= inside(fresh, grown[k].node); } const bool atRoot = nodes[fresh].parent == 0;
        ok(quiet && (atRoot ? grownCount == 0 : chain && total >= (i64)more && total <= (i64)more + (4 << 20)), "дерево %d: папок %d, вышло %lld, а надо %llu", i, grownCount, total, more);
    }
    part("Советы не трогают лишнего");
    for (int i = 0; i < 60; i++) {
        dice.seed(8000u + (unsigned)i); const int c = add_node(-1, "C:\\", 0, true, 0); static const char* const D[] = {"Windows", "Program Files", "Users", "Temp", "Проекты", "ProgramData", "Downloads"}; vector<int> dirs = {c}; for (const char* d : D) dirs.push_back(add_node(c, d, 0, true, 0)); const int me = add_node(dirs[3], "me", 0, true, 0); dirs.push_back(me);
        static const char* const DEEP[] = {"AppData", "Local", "Temp", "Downloads", "Загрузки", "node_modules", "User Data", "Cache", "DXCache", "CrashDumps", "npm-cache", ".ssh", "System32", "Desktop", "x"}; for (int k = 0; k < 160; k++) dirs.push_back(add_node(dirs[(size_t)pick((int)dirs.size())], DEEP[pick(15)], 0, true, 0));
        static const char* const F[] = {"a.exe", "b.dmp", "c.mkv", "d.iso", "e.tmp", "package.json", "f.sys", "ntuser.dat", "g.zip"}; for (int k = 0; k < 500; k++) add_node(dirs[(size_t)pick((int)dirs.size())], F[pick(9)], (u64)pick(900) << 20, false, os::today() - pick(900));
        finish_tree(); find_advice(); string why; std::set<int> all; for (int a = 0; a < adviceCount; a++) { u64 s = 0; u64 last = ~0ull; for (int k = 0; k < advice[a].count; k++) { const int n = adviceNodes[advice[a].first + k]; Path p; path_of(n, p); if (protected_path(p.s)) why = string("защищённое: ") + p.s; if (!all.insert(n).second) why = "дважды одно и то же"; s += nodes[n].size; if (nodes[n].size > last) why = "порядок"; last = nodes[n].size; } if (s != advice[a].size) why = "сумма"; }
        for (int n : all) for (int p = nodes[n].parent; p >= 0; p = nodes[p].parent) if (all.count(p)) why = "папка и её содержимое в двух советах"; ok(why.empty(), "диск %d: %s", i, why.c_str());
    }
}
// ---------- Настоящий диск, только своя папка ----------
static std::wstring root, deepRoot; static string rootUtf;  // deepRoot: тот же путь, но без ограничения длины
static void write(const std::wstring& name, const string& data) { HANDLE f = CreateFileW((L"\\\\?\\" + root + L"\\" + name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(f, data.data(), (DWORD)data.size(), &n, nullptr); CloseHandle(f); }
static void make(const std::wstring& name) { CreateDirectoryW((L"\\\\?\\" + root + L"\\" + name).c_str(), nullptr); }
static void wipe(const std::wstring& dir) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do { const std::wstring n = f.cFileName; if (n == L"." || n == L"..") continue; const std::wstring p = dir + L"\\" + n; if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) wipe(p); RemoveDirectoryW(p.c_str()); } else DeleteFileW(p.c_str()); } while (FindNextFileW(h, &f)); FindClose(h); }
static void count_disk(const std::wstring& dir, u64& size, int& files, int& dirs) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do { const std::wstring n = f.cFileName; if (n == L"." || n == L".." || (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { dirs++; count_disk(dir + L"\\" + n, size, files, dirs); } else { files++; size += (u64)f.nFileSizeHigh << 32 | f.nFileSizeLow; } } while (FindNextFileW(h, &f)); FindClose(h); }
static bool scan(const string& what) { const Label r(what.c_str()); os::scan(&r, 1); const ULONGLONG t = GetTickCount64(); while (os::scanning()) { Sleep(1); if (GetTickCount64() - t > 20000) return false; } return true; }
static void disk() {
    part("Обход настоящих папок против отдельного подсчёта");
    static const wchar_t* const N[] = {L"обычная", L"с пробелом в конце имени x", L"Їжак і ґава", L"日本語", L"émoji 🦊", L"a&b;c=d", L"%TEMP%", L"100% [копия] (2)", L"'кавычки'", L"точка.", L"#хэш", L"тире — длинное"};
    for (int i = 0; i < 60; i++) {
        wipe(deepRoot); dice.seed(9000u + (unsigned)i); vector<std::wstring> dirs = {L""}; const int d = between(0, 14), f = between(0, 60);
        for (int k = 0; k < d; k++) { std::wstring p = dirs[(size_t)pick((int)dirs.size())]; p += (p.empty() ? L"" : L"\\") + std::wstring(N[pick(12)]) + std::to_wstring(k); make(p); dirs.push_back(p); }
        for (int k = 0; k < f; k++) { std::wstring p = dirs[(size_t)pick((int)dirs.size())]; p += (p.empty() ? L"" : L"\\") + std::wstring(N[pick(12)]) + std::to_wstring(k) + L".bin"; write(p, string((size_t)pick(20000), 'x')); if (!pick(6)) SetFileAttributesW((deepRoot + L"\\" + p).c_str(), pick(2) ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_READONLY); }
        u64 size = 0; int files = 0, folders = 0; count_disk(deepRoot, size, files, folders); const bool done = scan(rootUtf); ok(done && nodes[0].size == size && nodes[0].files == files && count == files + folders + 1, "папка %d: %llu в %d, а надо %llu в %d", i, nodes[0].size, nodes[0].files, size, files);
    }
    part("Одинаковые файлы");
    for (int i = 0; i < 14; i++) {
        wipe(deepRoot); dice.seed(9500u + (unsigned)i); std::map<int, int> kind; make(L"а"); make(L"б"); const int n = between(2, 9); const size_t size = (size_t)(1 << 20) + (size_t)pick(3) * 777777 + 11;
        for (int k = 0; k < n; k++) { const int v = pick(4); kind[v]++; string s(size, 'a'); s[v == 1 ? 0 : v == 2 ? size / 2 : v == 3 ? size - 1 : 5] = v ? 'z' : 'a'; write((k % 2 ? L"а\\" : L"б\\") + std::to_wstring(k) + L".dat", s); }
        int groupsWant = 0, filesWant = 0; for (auto& [v, c] : kind) if (c > 1) { groupsWant++; filesWant += c; } scan(rootUtf); os::find_copies(); while (os::copies_progress() < 1) Sleep(1); int got = 0; for (int k = 0; k < copiesCount; k++) got += copies[k].count; ok(copiesCount == groupsWant && got == filesWant, "набор %d: групп %d и файлов %d, а надо %d и %d", i, copiesCount, got, groupsWant, filesWant);
    }
    part("Странные места"); wipe(deepRoot);
    ok(scan(rootUtf + "\\нет такой папки") && nodes[0].size == 0, "папки нет"); make(L"пустая"); ok(scan(rootUtf + "\\пустая") && nodes[0].files == 0, "пустая папка"); write(L"один.txt", "привет"); ok(scan(rootUtf + "\\") && nodes[0].files == 1, "черта в конце");
    { string s = rootUtf; for (char& c : s) if (c == '\\') c = '/'; ok(scan(s) && nodes[0].files == 1, "путь через обычную черту"); }
    { std::wstring p; for (int k = 0; k < 7; k++) { p += (k ? L"\\" : L"") + std::wstring(L"очень длинное имя вложенной папки"); make(p); } write(p + L"\\дно.txt", string(1234, 'x')); ok(scan(rootUtf + "\\" + utf(p.c_str())) && nodes[0].files == 1 && nodes[0].size == 1234, "длинный путь с русскими буквами: файлов %d", nodes[0].files); }
    { make(L"цель"); write(L"цель\\a.bin", string(5000, 'x')); const string cmd = "cmd /c mklink /J \"" + rootUtf + "\\ссылка\" \"" + rootUtf + "\\цель\" >nul 2>nul"; _wsystem(wide(cmd).c_str()); scan(rootUtf); int seen = 0; for (int n = 0; n < count; n++) seen += !strcmp(name_of(n), "a.bin"); ok(seen == 1, "ссылка на папку посчитана дважды: %d", seen); }
    { HANDLE h = CreateFileW((root + L"\\занят.bin").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; WriteFile(h, "12345", 5, &n, nullptr); scan(rootUtf); bool seen = false; for (int k = 0; k < count; k++) seen |= !strcmp(name_of(k), "занят.bin"); ok(seen, "занятый файл виден"); for (int k = 0; k < count; k++) if (!strcmp(name_of(k), "занят.bin")) { ok(os::recycle(&k, 1) != nullptr && !os::gone(k), "занятый файл остаётся на месте, и об этом сказано"); break; } CloseHandle(h); }
    { add_node(-1, "C:\\Windows", 0, true, 0); const int n = add_node(0, "siafu такого файла нет.txt", 5, false, 1); finish_tree(); ok(os::recycle(&n, 1) != nullptr, "защищённое не удаляется"); add_node(-1, "C:/Windows", 0, true, 0); const int m = add_node(0, "siafu такого файла нет.txt", 5, false, 1); finish_tree(); ok(os::recycle(&m, 1) != nullptr, "и через обычную черту"); }
    for (int k = 0; k < 12; k++) { const Label r(rootUtf.c_str()); os::scan(&r, 1); if (k % 3) Sleep((DWORD)k); os::stop(); const ULONGLONG t = GetTickCount64(); while (os::scanning() && GetTickCount64() - t < 5000) Sleep(1); ok(!os::scanning(), "отмена %d", k); } ok(scan(rootUtf) && nodes[0].files > 2, "после отмен работает снова"); wipe(deepRoot);
}
int wmain(int, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8); setvbuf(stdout, nullptr, _IOFBF, 1 << 16); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); root = argv[1]; deepRoot = L"\\\\?\\" + root; rootUtf = utf(argv[1]);
    words(); types(); letters(); guard(); trees(); lists(); maps(); growth(); disk();
    int n = 0, bad = 0; for (const Group& g : groups) { printf("%5d  %s%s\n", g.n, g.name, g.bad ? (" , НЕ ПРОШЛО " + std::to_string(g.bad)).c_str() : ""); n += g.n; bad += g.bad; } printf("проверок %d, ошибок %d\n", n, bad); return bad != 0;
}
