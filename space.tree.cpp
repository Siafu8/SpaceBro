// Дерево папок, советы, рост. Никакого рисования и ничего от Windows.
#include "space.h"

Node nodes[MAX_NODES];
int count;
static char names[NAMES];
static int namesUsed;

const TypeInfo TYPE[TYPES] = {
    {"Папки", 0x59616e}, {"Видео", 0xff7d76}, {"Музыка", 0xff9d5c}, {"Картинки", 0x5fd6a0}, {"Документы", 0x6ea8ff},
    {"Код", 0xb794ff}, {"Архивы", 0xffc94a}, {"Программы", 0x4fd0e3}, {"Система", 0x92a6cf}, {"3D модели", 0xff8dc4}, {"Остальное", 0xaab2bf},
};
const TypeInfo AGE[AGES] = {{"Этот месяц", 0xff7a45}, {"До полугода", 0xf6b73c}, {"До года", 0x8fce6a}, {"До двух лет", 0x3fa7c4}, {"Ещё старше", 0x5b6fd6}};
int age_of(int day) { const int d = os::today() - day; return d <= 31 ? 0 : d <= 183 ? 1 : d <= 366 ? 2 : d <= 731 ? 3 : 4; }

// ---------- Имена ----------
static bool ends(const char* s, const char* ext) {
    const int a = len(s), b = len(ext);
    if (a < b) return false;
    for (int i = 0; i < b; i++) { char c = s[a - b + i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != ext[i]) return false; }
    return true;
}
static Type type_of(const char* s, u64 size) {
    if (ends(s, ".ts")) return size > 8 << 20 ? VIDEO : CODE;  // у TypeScript и записей с приставки одно расширение
    static const struct { Type t; const char* list; } KNOWN[] = {
        {VIDEO, ".mp4 .mkv .avi .mov .webm .wmv .m4v .mpg .mpeg .flv .3gp .m2ts .vob"}, {AUDIO, ".mp3 .flac .wav .ogg .m4a .mid .aac .opus .wma .aiff"},
        {IMAGE, ".jpg .png .jpeg .gif .webp .psd .bmp .ico .cur .svg .heic .raw .tga .dds .tif .tiff .avif .cr2 .nef .arw .dng .kra .xcf"},
        {DOC, ".pdf .docx .txt .xlsx .pptx .doc .rtf .xml .ttf .fon .md .epub .djvu .csv .xls .ppt .odt .ods .otf .fb2 .woff2 .woff"},
        {CODE, ".js .tsx .jsx .cpp .c .hpp .h .py .cs .json .html .css .ps1 .java .kt .rs .map .go .php .sh .sql .yml .yaml .lua .vue .rb .swift .dart .mjs .bat .cmd .toml .scss"},
        {ARCHIVE, ".zip .rar .7z .cab .gz .iso .wim .tar .xz .zst .vhdx .jar .bz2 .vmdk .vhd .vdi .img"}, {APP, ".exe .dll .msi .apk .pak .ocx .cpl .node .wasm .msix .appx .aab .pyd"},
        {MODEL, ".glb .gltf .blend .fbx .obj .stl .3ds .max .dae .usdz .ply .3mf .step"},
        {SYSTEM, ".sys .dat .db .log .etl .tmp .evtx .mui .cat .dmp .sqlite .manifest .inf .edb .mum .ini"}};
    int dot = -1; for (int i = 0; s[i]; i++) if (s[i] == '.') dot = i;
    if (dot < 1 && !(dot == 0 && s[1])) return OTHER;
    char want[14]; int n = 0; for (const char* p = s + dot; *p; p++) { if (n > 11) return OTHER; want[n++] = *p >= 'A' && *p <= 'Z' ? (char)(*p + 32) : *p; }
    for (auto& k : KNOWN) for (const char* p = k.list; *p;) { int m = 0; while (p[m] && p[m] != ' ') m++; if (m == n) { int i = 0; while (i < n && p[i] == want[i]) i++; if (i == n) return k.t; } p += m; if (*p) p++; }
    return OTHER;
}
// Строчные буквы для латиницы и кириллицы в UTF-8.
void lower(const char* s, char* out, int cap) {
    int n = 0;
    while (*s && n < cap - 2) {
        u8 a = (u8)*s++;
        if (a >= 'A' && a <= 'Z') a = (u8)(a + 32);
        if (a == 0xd0 && *s) {
            u8 b = (u8)*s++;
            if (b >= 0x90 && b <= 0x9f) b = (u8)(b + 0x20); else if (b >= 0xa0 && b <= 0xaf) { a = 0xd1; b = (u8)(b - 0x20); } else if (b >= 0x80 && b <= 0x8f) { a = 0xd1; b = (u8)(b + 0x10); }
            out[n++] = (char)a; out[n++] = (char)b; continue;
        }
        if ((a == 0xc3 || a == 0xd2 || a == 0xd3) && *s) {  // É, Ґ, Қ и соседи
            u8 b = (u8)*s++;
            if (a == 0xc3) { if (b >= 0x80 && b <= 0x9e && b != 0x97) b = (u8)(b + 0x20); } else if (b >= (a == 0xd2 ? 0x8a : 0x90) && !(b & 1)) b++;
            out[n++] = (char)a; out[n++] = (char)b; continue;
        }
        out[n++] = (char)a;
    }
    out[n] = 0;
}
bool has_letters(const char* s, const char* want) {
    static char low[1100]; lower(s, low, sizeof low);
    for (const char* p = low; *p; p++) { int i = 0; while (want[i] && p[i] == want[i]) i++; if (!want[i]) return true; }
    return !want[0];
}
static bool same(const char* a, const char* b) { while (*a && *a == *b) a++, b++; return *a == *b; }

// ---------- Дерево ----------
int add_node(int parent, const char* name, u64 size, bool dir, int day) {
    const int n = len(name) + 1;
    if (count >= MAX_NODES || namesUsed + n > NAMES) return -1;
    if (parent < 0) { count = namesUsed = 0; }
    Node& me = nodes[count];
    me = {}; me.name = namesUsed; me.parent = parent; me.child = me.next = -1; me.type = dir ? DIR : type_of(name, size); me.size = size; me.day = (u16)clamp(day, 0, 65535); me.files = dir ? 0 : 1;
    for (int i = 0; i < n; i++) names[namesUsed++] = name[i];
    if (parent >= 0) { me.next = nodes[parent].child; nodes[parent].child = count; }
    return count++;
}
const char* name_of(int n) { return names + nodes[n].name; }
void path_of(int n, Path& out) {
    int chain[128], k = 0; for (int p = n; p >= 0 && k < 128; p = nodes[p].parent) chain[k++] = p;
    out.clear();
    while (k--) { out.add(name_of(chain[k])); if (k && out.n && out.s[out.n - 1] != '\\') out.add('\\'); }
}
bool inside(int n, int dir) { for (; n >= 0; n = nodes[n].parent) if (n == dir) return true; return false; }

// Дети по убыванию размера. Сортировка слиянием прямо по связному списку.
static int merge(int a, int b) {
    int head = -1, *tail = &head;
    while (a >= 0 && b >= 0) { int& big = nodes[a].size >= nodes[b].size ? a : b; *tail = big; tail = &nodes[big].next; big = *tail; }
    *tail = a >= 0 ? a : b;
    return head;
}
static int sorted(int list) {
    if (list < 0 || nodes[list].next < 0) return list;
    int slow = list, fast = nodes[list].next;
    while (fast >= 0 && nodes[fast].next >= 0) { slow = nodes[slow].next; fast = nodes[nodes[fast].next].next; }
    const int second = nodes[slow].next; nodes[slow].next = -1;
    return merge(sorted(list), sorted(second));
}
void finish_tree() {
    // Родитель всегда добавлен раньше детей, поэтому хватает одного прохода с конца.
    for (int i = count - 1; i > 0; i--) { Node& p = nodes[nodes[i].parent]; p.size += nodes[i].size; p.files += nodes[i].files; p.day = max(p.day, nodes[i].day); }
    for (int i = 0; i < count; i++) if (nodes[i].type == DIR) nodes[i].child = sorted(nodes[i].child);
}
static void weigh(int n, bool plus) {
    for (int p = nodes[n].parent; p >= 0; p = nodes[p].parent) {
        if (plus) { nodes[p].size += nodes[n].size; nodes[p].files += nodes[n].files; } else { nodes[p].size -= nodes[n].size; nodes[p].files -= nodes[n].files; }
        if (nodes[p].parent >= 0) { int& list = nodes[nodes[p].parent].child; list = sorted(list); }
    }
}
void detach(int n) {
    int* at = &nodes[nodes[n].parent].child;
    while (*at >= 0 && *at != n) at = &nodes[*at].next;
    if (*at != n) return;
    *at = nodes[n].next; nodes[n].next = -1; weigh(n, false);
}
void attach(int n) { int& list = nodes[nodes[n].parent].child; nodes[n].next = list; list = n; list = sorted(list); weigh(n, true); }

// ---------- Подписи ----------
Label human(u64 bytes) {
    static const char* const UNIT[] = {"Б", "КБ", "МБ", "ГБ", "ТБ"};
    int u = 0; u64 tenths = bytes * 10;
    for (u64 unit = 1024; u < 4 && tenths >= 10240; unit *= 1024) { u++; tenths = (bytes * 10 + unit / 2) / unit; }  // округляю, а не отбрасываю
    Label s; const bool whole = tenths >= 1000;
    s.add((i64)((tenths + (whole ? 5 : 0)) / 10));
    if (!whole && u && tenths % 10) s.add(",").add((i64)(tenths % 10));
    return s.add(" ").add(UNIT[u]);
}
static const char* plural(i64 n, const char* one, const char* few, const char* many) { const i64 a = n % 100, b = n % 10; return a > 10 && a < 20 ? many : b == 1 ? one : b > 1 && b < 5 ? few : many; }
Label ago(int day) {
    const int d = max(0, os::today() - day);
    if (d == 0) return "сегодня";
    if (d == 1) return "вчера";
    if (d < 31) return Label().add((i64)d).add(plural(d, " день", " дня", " дней")).add(" назад");
    if (d < 365) return Label().add((i64)(d / 30)).add(" мес. назад");
    return Label().add((i64)(d / 365)).add(plural(d / 365, " год", " года", " лет")).add(" назад");
}

// ---------- Что нельзя трогать ----------
static const char* after(const char* path, const char* prefix) { while (*prefix) if (*path++ != *prefix++) return nullptr; return *path == 0 || *path == '\\' ? path : nullptr; }
static int parts(const char* p) { int n = 0; for (; *p; p++) if (*p == '\\' && p[1]) n++; return n; }
bool protected_path(const char* full) {
    char low[1700]; lower(full, low, sizeof low); { int n = 0; for (int i = 0; low[i]; i++) low[n++] = low[i] == '/' ? '\\' : low[i]; low[n] = 0; }
    if (low[0] != '\\') {  // C:\\Windows, C:\.\Windows и «Windows.» для системы одно и то же
        int n = 0; for (int i = 0; low[i];) {
            const int from = n; while (low[i] && low[i] != '\\') low[n++] = low[i++];
            if (n - from == 2 && low[from] == '.' && low[from + 1] == '.') return true;
            while (n > from && (low[n - 1] == '.' || low[n - 1] == ' ')) n--;
            while (low[i] == '\\') i++;
            if (n > from && low[i]) low[n++] = '\\';
        }
        low[n] = 0; if (n == 2) return true;
    }
    if (low[0] == '\\' || !low[0] || low[1] != ':') return true;  // сеть и непонятное не трогаем
    const char* p = low + 2; if (!*p || (p[0] == '\\' && !p[1])) return true;
    if (const char* rest = after(p, "\\windows\\temp")) return !*rest;
    static const char* const SET1[] = {"\\windows", "\\program files", "\\program files (x86)", "\\programdata", "\\system volume information", "\\recovery", "\\boot", "\\efi", "\\perflogs", "\\$recycle.bin", "\\documents and settings", "\\config.msi", "\\msocache", "\\$windows.~bt", "\\$windows.~ws", "\\pagefile.sys", "\\hiberfil.sys", "\\swapfile.sys", "\\bootmgr", "\\dumpstack.log.tmp"}; for (const char* bad : SET1) if (after(p, bad)) return true;
    if (const char* user = after(p, "\\users")) {
        if (parts(user) <= 1) return true;  // сама папка пользователя
        const char* q = user + 1; while (*q && *q != '\\') q++;
        static const char* const SET2[] = {"\\appdata", "\\appdata\\local", "\\appdata\\locallow", "\\appdata\\roaming", "\\desktop", "\\documents", "\\downloads", "\\pictures", "\\videos", "\\music", "\\onedrive", "\\.codex", "\\.claude", "\\.ssh", "\\.gnupg"}; for (const char* bad : SET2) if (same(q, bad)) return true;
        if (after(q, "\\appdata\\local\\microsoft\\windows") || after(q, "\\appdata\\local\\packages") || after(q, "\\.ssh") || after(q, "\\.gnupg")) return true;
        if (parts(q) == 1 && has_letters(q, "ntuser")) return true;
    }
    return false;
}

// ---------- Советы ----------
Advice advice[8]; int adviceCount;
int adviceNodes[20000]; static int adviceUsed;

static bool child_named(int dir, const char* name) { for (int c = nodes[dir].child; c >= 0; c = nodes[c].next) if (same(name_of(c), name)) return true; return false; }
static bool holds(const char* low, const char* part) { for (; *low; low++) { int i = 0; while (part[i] && low[i] == part[i]) i++; if (!part[i]) return true; } return false; }

enum { TEMP, BROWSER, SHADERS, DUMPS, DEVCACHE, MODULES, SETUPS, OLD_BIG, RULES };
static const struct { const char* title; const char* why; bool safe; } RULE[RULES] = {
    {"Временные файлы", "Программы создают их на время и часто забывают убрать. Беру только старше трёх дней.", true},
    {"Кэш браузеров", "Картинки и части сайтов. Первый заход на сайты станет чуть дольше, пароли и вкладки останутся.", true},
    {"Кэш видеокарты", "Подготовленные эффекты игр. Игры соберут их заново при запуске.", true},
    {"Следы сбоев", "Снимки памяти после вылетов. Нужны, только если ты отправляешь их разработчикам.", true},
    {"Кэш для разработки", "Скачанные пакеты npm, pip, Gradle и NuGet. Скачаются снова, когда понадобятся.", true},
    {"Забытые node_modules", "Проекты, которые ты не трогаешь больше двух месяцев. Вернутся командой npm install.", false},
    {"Старые установщики", "Файлы из загрузок старше месяца: программы, образы, архивы.", false},
    {"Большие и давно забытые", "Файлы от 500 МБ, которые не менялись больше года.", false},
};
static int match(int n, const char* low) {
    const Node& me = nodes[n]; const char* name = name_of(n); char ln[300]; lower(name, ln, sizeof ln);
    const int old = os::today() - me.day;
    if (me.type == DIR) {
        static const char* const SET3[] = {"cache", "code cache", "gpucache", "cachestorage", "media cache"}; for (const char* c : SET3) if (same(ln, c) && (holds(low, "\\user data\\") || holds(low, "\\firefox\\profiles\\") || holds(low, "\\yandexbrowser\\") || holds(low, "\\opera software\\"))) return BROWSER;
        if (same(ln, "cache2") && holds(low, "\\firefox\\")) return BROWSER;
        static const char* const SET4[] = {"dxcache", "glcache", "d3dscache", "shadercache", "vkcache"}; for (const char* c : SET4) if (same(ln, c)) return SHADERS;
        if (same(ln, "crashdumps") || (same(ln, "minidump") && !holds(low, "\\windows\\"))) return DUMPS;
        if (same(ln, "npm-cache") || same(ln, "_cacache") || holds(low, "\\.gradle\\caches") || holds(low, "\\.nuget\\packages") || holds(low, "\\pip\\cache")) return DEVCACHE;
        if (same(ln, "node_modules")) return !holds(low, "\\appdata\\") && !holds(low, "\\program files") && child_named(me.parent, "package.json") && old > 60 ? MODULES : -2;
        return -1;
    }
    if (ends(name, ".dmp") && me.size > 1 << 20) return DUMPS;
    const bool loads = holds(low, "\\downloads\\") || holds(low, "\\загрузки\\");
    if (loads && old > 30 && me.size > 5 << 20 && (ends(name, ".exe") || ends(name, ".msi") || ends(name, ".iso") || ends(name, ".zip") || ends(name, ".rar") || ends(name, ".7z"))) return SETUPS;
    if (me.size >= 500ull << 20 && old > 365 && me.type != SYSTEM && me.type != APP) return OLD_BIG;
    return -1;
}
static int found[RULES][2500], foundCount[RULES];
static void look(int dir, Path& path) {
    const int keep = path.n;
    for (int c = nodes[dir].child; c >= 0; c = nodes[c].next) {
        if (!nodes[c].size) break;
        if (path.n && path.s[path.n - 1] != '\\') path.add('\\');
        path.add(name_of(c));
        char low[1200]; lower(path.s, low, sizeof low);
        int rule = match(c, low); const bool dirNode = nodes[c].type == DIR;
        // Папка Temp: берём то, что внутри, и только старое.
        if (dirNode && rule < 0 && (ends(low, "\\appdata\\local\\temp") || ends(low, "\\windows\\temp") || (low[1] == ':' && same(low + 2, "\\temp")))) {
            for (int f = nodes[c].child; f >= 0; f = nodes[f].next) if (os::today() - nodes[f].day > 3 && nodes[f].size && foundCount[TEMP] < 2500) found[TEMP][foundCount[TEMP]++] = f;
            rule = -2;
        }
        if (rule >= 0 && !protected_path(path.s) && foundCount[rule] < 2500) { found[rule][foundCount[rule]++] = c; } else if (dirNode && rule == -1) look(c, path);
        path.n = keep; path.s[keep] = 0;
    }
}
void find_advice() {
    for (int& c : foundCount) c = 0;
    adviceCount = adviceUsed = 0; Path path; path.add(name_of(0)); if (count) look(0, path);
    for (int r = 0; r < RULES; r++) {
        u64 size = 0; for (int i = 0; i < foundCount[r]; i++) size += nodes[found[r][i]].size;
        if (size < 1 << 20) continue;
        advice[adviceCount++] = {RULE[r].title, RULE[r].why, RULE[r].safe, adviceUsed, foundCount[r], size};
        for (int i = 0; i < foundCount[r]; i++) {  // внутри совета самые большие сверху
            int at = adviceUsed + i; const int n = found[r][i];
            for (; at > advice[adviceCount - 1].first && nodes[adviceNodes[at - 1]].size < nodes[n].size; at--) adviceNodes[at] = adviceNodes[at - 1];
            adviceNodes[at] = n;
        }
        adviceUsed += foundCount[r];
    }
}

// ---------- Рост папок ----------
Copies copies[400]; int copiesCount; int copyNodes[4000];
Grown grown[60]; int grownCount, grownSince;
u64 key_of(int n) { Path p; path_of(n, p); char low[1200]; lower(p.s, low, sizeof low); u64 h = 14695981039346656037ull; for (const char* c = low; *c; c++) h = (h ^ (u8)*c) * 1099511628211ull; return h; }
static int depth_of(int n) { int d = 0; for (; nodes[n].parent >= 0; n = nodes[n].parent) d++; return d; }
int snapshot(Was* out, int cap) {
    int n = 0;
    for (int i = 0; i < count && n < cap; i++) if (nodes[i].type == DIR && nodes[i].size > 4 << 20 && depth_of(i) <= 7) out[n++] = {key_of(i), nodes[i].size};
    for (int gap = n / 2; gap; gap /= 2) for (int i = gap; i < n; i++) { const Was v = out[i]; int j = i; for (; j >= gap && out[j - gap].key > v.key; j -= gap) out[j] = out[j - gap]; out[j] = v; }
    return n;
}
static const Was* list; static int listCount;
static i64 change(int n) {
    const u64 key = key_of(n); int lo = 0, hi = listCount;
    while (lo < hi) { const int mid = (lo + hi) / 2; if (list[mid].key < key) lo = mid + 1; else hi = mid; }
    return (i64)nodes[n].size - (lo < listCount && list[lo].key == key ? (i64)list[lo].size : 0);
}
// Спускаемся туда, где рост случился на самом деле: «Игры» выросли из-за одной папки, её и покажем.
static void blame(int n, i64 delta, int depth) {
    if (depth < 7) {
        i64 explained = 0; int kids[24], k = 0; i64 by[24];
        for (int c = nodes[n].child; c >= 0; c = nodes[c].next) { if (nodes[c].type != DIR || nodes[c].size <= 4 << 20) continue; const i64 d = change(c); if (d > 10 << 20 && k < 24) { kids[k] = c; by[k++] = d; explained += d; } }
        if (explained * 10 >= delta * 7) { for (int i = 0; i < k; i++) blame(kids[i], by[i], depth + 1); return; }
    }
    int i = grownCount < 60 ? grownCount++ : 60;
    if (i == 60) { if (grown[59].delta >= delta) return; i = 59; }
    for (; i > 0 && grown[i - 1].delta < delta; i--) grown[i] = grown[i - 1];
    grown[i] = {n, delta};
}
void compare(const Was* was, int n, int day) {
    grownCount = 0; grownSince = day; list = was; listCount = n;
    if (!n) return;
    for (int c = nodes[0].child; c >= 0; c = nodes[c].next) if (nodes[c].type == DIR && nodes[c].size > 4 << 20) { const i64 d = change(c); if (!name_of(0)[0] && d == (i64)nodes[c].size) continue; if (d > 10 << 20) blame(c, d, 1); }  // новый диск целиком не «вырос»
}
