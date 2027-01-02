// Дерево папок: размеры, состав, фильтр. Никакого рисования и ничего от Windows.
#include "space.h"

Node* nodes; Mix *whole, *part; u8 *fold, *verdict; int count, dirCount;
static char* names; static int namesUsed;
static u32* passedBits; bool filtered;

const TypeInfo TYPE[TYPES] = {
    {"Папки", 0x59616e}, {"Видео", 0xff7d76}, {"Музыка", 0xff9d5c}, {"Картинки", 0x5fd6a0}, {"Документы", 0x6ea8ff},
    {"Код", 0xb794ff}, {"Архивы", 0xffc94a}, {"Программы", 0x4fd0e3}, {"Система", 0x92a6cf}, {"3D модели", 0xff8dc4}, {"Остальное", 0xaab2bf},
};
const TypeInfo AGE[AGES] = {{"Этот месяц", 0xff7a45}, {"До полугода", 0xf6b73c}, {"До года", 0x8fce6a}, {"До двух лет", 0x3fa7c4}, {"Ещё старше", 0x5b6fd6}};
int age_of(int day) { const int d = os::today() - day; return d <= 31 ? 0 : d <= 183 ? 1 : d <= 366 ? 2 : d <= 731 ? 3 : 4; }

// ---------- Имена ----------
static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int extension(const char* s) { int dot = -1; for (int i = 0; s[i]; i++) if (s[i] == '.') dot = i; return dot < 1 && !(dot == 0 && s[1]) ? -1 : dot; }
// Расширения по видам. Таблица собирается ещё при сборке программы, и поиск идёт в один шаг: файлов на диске бывает миллион.
struct Known { u64 key[1024]; u8 type[1024]; };
constexpr u64 ext_key(const char* s, int n) { u64 h = 14695981039346656037ull; for (int i = 0; i < n; i++) h = (h ^ (u8)s[i]) * 1099511628211ull; return h | 1; }
void same_extension_twice();  // не существует: повтор в списках остановит сборку
constexpr Known known() {
    constexpr struct { Type t; const char* list; } LISTS[] = {
        {VIDEO, "mp4 mkv avi mov webm wmv m4v mpg mpeg flv 3gp m2ts mts vob ogv rmvb f4v asf mxf m2v divx bik bk2 usm"},
        {AUDIO, "mp3 flac wav ogg m4a mid midi aac opus wma aiff aif amr ape ac3 dts mka mp2 wv bank bnk wem fsb xwm"},
        {IMAGE, "jpg png jpeg gif webp psd psb psdt bmp ico cur ani icns svg heic heif raw tga dds tif tiff avif jxl jfif jp2 cr2 cr3 nef arw dng orf rw2 raf pef kra xcf ai eps ppm pgm exr hdr ktx ktx2 astc vtf txd ytd pcx indd sketch fig afphoto afdesign clip procreate aseprite"},
        {DOC, "pdf docx docm dotx doc txt rtf xlsx xlsm xls csv tsv pptx ppt odt ods odp pages numbers xml md rst tex epub djvu fb2 mobi azw3 chm hlp one vsdx eml msg pst ost ttf ttc otf otc fon fnt eot woff woff2"},
        {CODE, "js tsx jsx mjs cjs cpp cc cxx c hpp hxx h inc py pyc pyi ipynb cs json jsonl ndjson html htm css scss sass less ps1 psm1 psd1 java kt kts class dex rs rlib rmeta map go php sh sql yml yaml lua vue svelte astro rb swift dart bat cmd vbs ahk toml cfg conf lock gradle cmake mk sln csproj vcxproj xaml resx props targets proto graphql hs ml fs vb pas asm s glsl hlsl shader cginc compute shadergraph unity prefab asset anim mat meta controller lib a o pdb ilk pch iobj ipdb po mo"},
        {ARCHIVE, "zip rar 7z cab gz tgz iso wim esd tar xz txz zst bz2 tbz2 lz4 lzma br vhdx vhd avhdx vmdk vdi qcow2 ova img nrg dmg jar war aar whl egg gem crate nupkg vsix unitypackage"},
        {APP, "exe dll msi msp msu msix msixbundle appx appxbundle apk aab ipa xpi crx deb rpm appimage com scr drv ocx cpl ax efi so dylib pyd node wasm asar asi 8bi vst3 rll x86_64 pak pck assets ress resource bundle unity3d vpk wad bsa ba2 rpf uasset umap ubulk ucas utoc big forge arc"},
        {MODEL, "glb gltf blend blend1 blend2 fbx obj stl 3ds max dae usd usda usdc usdz ply 3mf step stp iges igs abc c4d ma mb lwo ztl spp sbsar vox bbmodel skp dwg dxf sldprt f3d gcode dff col ifp ydr ydd yft mdl vrm pmx rbxm rbxl"},
        {SYSTEM, "sys dat data bin bytes db db3 db-wal db-shm sqlite sqlite3 ldb sst mdb accdb mdf ldf ndf edb jfm jrs log etl evtx xel tmp temp dmp mdmp hdmp mui mum cat inf manifest ini reg pma old bak backup cache idx index pack lcp dic val"}};
    Known k{};
    for (auto& l : LISTS) for (const char* p = l.list; *p;) { int n = 0; while (p[n] && p[n] != ' ') n++; const u64 h = ext_key(p, n); u32 i = (u32)(h >> 40) & 1023; for (; k.key[i]; i = (i + 1) & 1023) if (k.key[i] == h) same_extension_twice(); k.key[i] = h; k.type[i] = (u8)l.t; p += n; if (*p) p++; }
    return k;
}
static constexpr Known KNOWN = known();
Type type_of(const char* s, u64 size) {
    const int dot = extension(s); if (dot < 0) return OTHER;
    char want[16]; int n = 0; for (const char* p = s + dot + 1; *p; p++) { if (n > 14) return OTHER; want[n++] = small(*p); }
    if (n == 2 && want[0] == 't' && want[1] == 's') return size > 8 << 20 ? VIDEO : CODE;  // у TypeScript и записей с приставки одно расширение
    if (!n) return OTHER;
    const u64 h = ext_key(want, n); for (u32 i = (u32)(h >> 40) & 1023; KNOWN.key[i]; i = (i + 1) & 1023) if (KNOWN.key[i] == h) return (Type)KNOWN.type[i];
    return OTHER;
}
// Строчные буквы для латиницы и кириллицы в UTF-8.
void lower(const char* s, char* out, int cap) {
    int n = 0;
    while (*s && n < cap - 2) {
        u8 a = (u8)*s++;
        if (a < 0x80) { out[n++] = small((char)a); continue; }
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
static bool holds(const char* low, const char* want) { for (const char* p = low; *p; p++) { int i = 0; while (want[i] && p[i] == want[i]) i++; if (!want[i]) return true; } return !want[0]; }
bool has_letters(const char* s, const char* want) { char low[1100]; lower(s, low, sizeof low); return holds(low, want); }
bool same(const char* a, const char* b) { while (*a && *a == *b) a++, b++; return *a == *b; }

// ---------- Память ----------
// Берём у системы кусками по 8 МБ: на маленькой папке программа не должна весить как на целом диске.
struct Room { char* at; u64 ready, most; }; static Room rooms[7];
template <class T> static bool reach(T*& block, int slot, i64 need, i64 most) {
    Room& r = rooms[slot]; const u64 bytes = (u64)need * sizeof(T); if (bytes <= r.ready) return true;
    if (!r.at) { r.most = (u64)most * sizeof(T); r.at = (char*)os::reserve(r.most); if (!r.at) return false; block = (T*)r.at; }
    while (r.ready < bytes) { const u64 step = min(r.most - r.ready, (u64)(8 << 20)); if (!step || !os::commit(r.at + r.ready, step)) return false; r.ready += step; }
    return true;
}

// ---------- Дерево ----------
int add_node(int parent, const char* name, u64 size, bool dir, int day, Type type) {
    const int n = len(name) + 1;
    if (parent < 0) { count = dirCount = namesUsed = 0; filtered = false; }
    if (count >= MAX_NODES || namesUsed > NAMES - n || !reach(nodes, 0, (i64)count + 1, MAX_NODES) || !reach(names, 1, (i64)namesUsed + n, NAMES)) return -1;
    if (dir && (dirCount >= MAX_DIRS || !reach(whole, 2, (i64)dirCount + 1, MAX_DIRS) || !reach(fold, 3, (i64)dirCount + 1, MAX_DIRS) || !reach(verdict, 6, (i64)dirCount + 1, MAX_DIRS))) return -1;
    const int id = count; Node& me = nodes[id]; me = {}; me.name = namesUsed; me.parent = parent; me.child = me.next = me.kin = -1; me.type = dir ? DIR : type < TYPES ? type : type_of(name, size);
    me.size = dir ? 0 : size; me.day = (u16)clamp(day, 0, 65535); me.files = dir ? 0 : 1;
    for (int i = 0; i < n; i++) names[namesUsed++] = name[i];
    if (dir) { me.kin = dirCount; whole[dirCount] = {}; whole[dirCount].best = -1; whole[dirCount].node = id; verdict[dirCount] = 0; fold[dirCount++] = 0; }
    // Окно читает дерево, пока оно растёт, поэтому узел становится виден только готовым.
    if (parent >= 0) { me.next = nodes[parent].child; __atomic_store_n(&nodes[parent].child, id, __ATOMIC_RELEASE); }
    __atomic_store_n(&count, id + 1, __ATOMIC_RELEASE); return id;
}
const char* name_of(int n) { return names + nodes[n].name; }
bool path_of(int n, Path& out) {
    const int cap = (int)sizeof out.s - 1; int at = cap; bool fits = true;
    for (int p = n; p >= 0 && fits; p = nodes[p].parent) {
        const char* s = name_of(p); const int l = len(s); if (!l) continue;
        if (at < cap && s[l - 1] != '\\') { if (at < 1) { fits = false; break; } out.s[--at] = '\\'; }
        if (at < l) { fits = false; break; }
        at -= l; for (int i = 0; i < l; i++) out.s[at + i] = s[i];
    }
    if (!fits) { out.clear(); return false; }  // половина пути это уже другой путь, такой не отдаём
    out.n = cap - at; for (int i = 0; i < out.n; i++) out.s[i] = out.s[at + i];
    out.s[out.n] = 0; return true;
}
bool inside(int n, int dir) { for (; n >= 0; n = nodes[n].parent) if (n == dir) return true; return false; }

Mix mix_of_file(int n) { Mix m = {}; const Node& f = nodes[n]; m.size = m.type[f.type] = m.age[age_of(f.day)] = f.size; m.files = 1; m.best = n; m.node = n; return m; }
static void add(Mix& a, const Mix& b) {
    a.size += b.size; a.files += b.files; for (int i = 0; i < TYPES; i++) a.type[i] += b.type[i];
    for (int i = 0; i < AGES; i++) a.age[i] += b.age[i];
    if (b.best >= 0 && (a.best < 0 || nodes[b.best].size > nodes[a.best].size)) a.best = b.best;
}
static void take(Mix& a, const Mix& b) {
    a.size -= b.size; a.files -= b.files; for (int i = 0; i < TYPES; i++) a.type[i] -= b.type[i];
    for (int i = 0; i < AGES; i++) a.age[i] -= b.age[i];
}
static int above(int n) { return nodes[n].flag & LOST ? -1 : nodes[n].parent; }  // у удалённой папки выше никого: её размер там уже не считается
void pour(int dir, const Mix& m, int day) {
    for (int p = dir; p >= 0; p = above(p)) { Mix& w = whole[nodes[p].kin]; add(w, m); nodes[p].size = w.size; nodes[p].files = w.files; if (day > nodes[p].day) nodes[p].day = (u16)day; }
}
static void renew(int dir) {  // самый тяжёлый файл и дата после потери
    Mix& w = whole[nodes[dir].kin]; w.best = -1; int day = 0;
    for (int c = nodes[dir].child; c >= 0; c = nodes[c].next) { day = max(day, (int)nodes[c].day); const int b = nodes[c].kin >= 0 ? whole[nodes[c].kin].best : c; if (b >= 0 && (w.best < 0 || nodes[b].size > nodes[w.best].size)) w.best = b; }
    nodes[dir].day = (u16)day;
}
void finish_tree() {
    for (int d = 0; d < dirCount; d++) { const int n = whole[d].node; whole[d] = {}; whole[d].best = -1; whole[d].node = n; }
    // Родитель всегда добавлен раньше детей, поэтому хватает одного прохода с конца.
    for (int i = count - 1; i >= 0; i--) {
        Node& f = nodes[i]; if (f.kin >= 0) { f.size = whole[f.kin].size; f.files = whole[f.kin].files; }
        if (f.parent < 0 || f.mark == GONE) continue;
        Node& p = nodes[f.parent]; add(whole[p.kin], f.kin >= 0 ? whole[f.kin] : mix_of_file(i)); p.day = max(p.day, f.day);
    }
}
// Сразу много узлов, все уже с меткой GONE. У папки с тысячами файлов список детей проходим один раз.
void detach_gone(const int* list, int n) {
    enum { LOOSE = 64, DIRTY = 128 }; static int dirty[1 << 16]; int k = 0; bool many = false;
    for (int i = 0; i < n; i++) {
        const int me = list[i], dir = nodes[me].parent; if (dir < 0 || nodes[me].mark != GONE || nodes[me].flag & LOST) continue;  // второй раз размер не вычитаем
        if (!(nodes[me].flag & LOOSE)) for (int* at = &nodes[dir].child; *at >= 0;) { Node& c = nodes[*at]; if (c.mark == GONE) { *at = c.next; c.next = -1; c.flag |= LOOSE; } else at = &c.next; }
        if (!(nodes[me].flag & LOOSE)) continue;
        nodes[me].flag |= LOST; const Mix m = nodes[me].kin >= 0 ? whole[nodes[me].kin] : mix_of_file(me);
        for (int p = dir; p >= 0; p = above(p)) { Mix& w = whole[nodes[p].kin]; take(w, m); nodes[p].size = w.size; nodes[p].files = w.files; if (nodes[p].flag & DIRTY) continue; if (k == 1 << 16) { many = true; continue; } nodes[p].flag |= DIRTY; dirty[k++] = p; }
    }
    for (int i = 0; i < n; i++) nodes[list[i]].flag &= (u8)~LOOSE;
    if (!many) for (int gap = k / 2; gap; gap /= 2) for (int i = gap; i < k; i++) { const int v = dirty[i]; int j = i; for (; j >= gap && dirty[j - gap] < v; j -= gap) dirty[j] = dirty[j - gap]; dirty[j] = v; }  // сначала глубокие
    for (int i = 0; i < k; i++) { nodes[dirty[i]].flag &= (u8)~DIRTY; if (!many) renew(dirty[i]); }
    if (many) finish_tree();
}
void resize(int n, u64 size, int day) {
    Node& f = nodes[n]; const u64 was = f.size, plus = size - was; const int from = age_of(f.day), to = age_of(day); if (!plus && f.day == day) return;
    f.size = size; f.day = (u16)clamp(day, 0, 65535);
    for (int p = above(n); p >= 0; p = above(p)) {
        Mix& w = whole[nodes[p].kin]; w.size += plus; w.type[f.type] += plus; w.age[from] -= was; w.age[to] += size; nodes[p].size = w.size; nodes[p].day = max(nodes[p].day, f.day);
        if (w.best == n && size < was) renew(p); else if (w.best < 0 || nodes[w.best].size < size) w.best = n;
    }
}
// Самые тяжёлые файлы без обхода всей папки: у каждой известен её лучший, раскрываем только те папки, где он лежит.
int heaviest(int dir, int* out, int most) {
    struct Pick { int node, best; }; static Pick heap[4096]; int n = 0, found = 0;
    const auto less = [](const Pick& a, const Pick& b) { return weight(a.best) < weight(b.best); };
    const auto push = [&](int node) {
        const int best = nodes[node].kin >= 0 ? mix_of(node).best : node; if (best < 0 || !weight(best)) return;
        if (n == 4096) return;
        const Pick p = {node, best};
        int i = n++; heap[i] = p; while (i && less(heap[(i - 1) / 2], heap[i])) { swap(heap[i], heap[(i - 1) / 2]); i = (i - 1) / 2; }
    };
    push(dir);
    while (n && found < most) {
        const Pick top = heap[0]; heap[0] = heap[--n]; for (int i = 0;;) { int big = i; for (int c = 2 * i + 1; c < min(n, 2 * i + 3); c++) if (less(heap[big], heap[c])) big = c; if (big == i) break; swap(heap[i], heap[big]); i = big; }
        if (nodes[top.node].kin < 0) { out[found++] = top.node; continue; }
        // Детей много, а нужны только самые тяжёлые: остальные в кучу не кладём.
        int cut[32], k = 0; const int keep = min(32, most - found);
        for (int c = nodes[top.node].child; c >= 0; c = nodes[c].next) { const int b = nodes[c].kin >= 0 ? mix_of(c).best : c; if (b < 0 || !weight(b)) continue; int i = k < keep ? k++ : keep; if (i == keep) { const int l = cut[keep - 1], lb = nodes[l].kin >= 0 ? mix_of(l).best : l; if (weight(lb) >= weight(b)) continue; i = keep - 1; } for (; i > 0; i--) { const int l = cut[i - 1], lb = nodes[l].kin >= 0 ? mix_of(l).best : l; if (weight(lb) >= weight(b)) break; cut[i] = l; } cut[i] = c; }
        for (int i = 0; i < k; i++) push(cut[i]);
    }
    return found;
}

// ---------- Фильтр ----------
static Filter active; static int filterAt;
static bool fits(const char* s, const char* mask) {  // * и ?
    const char *star = nullptr, *back = nullptr;
    while (*s) {
        if (*mask == '*') { star = ++mask; back = s; continue; }
        if (*mask == '?') { mask++; s++; while (((u8)*s & 0xc0) == 0x80) s++; continue; }
        if (*mask == *s) { mask++; s++; continue; }
        if (!star) return false;
        mask = star; s = ++back;
    }
    while (*mask == '*') mask++;
    return !*mask;
}
static bool begins(const char* s, const char* with) { while (*with) if (*s++ != *with++) return false; return true; }
Filter parse_filter(const char* text) {
    Filter f; char low[400]; lower(text, low, sizeof low); const char* p = low;
    while (*p) {
        while (*p == ' ' || *p == ';') p++;
        if (!*p) break;
        if (*p == '>' || *p == '<') {
            const bool more = *p++ == '>'; const char* q = p; while (*q == ' ' || *q == '=') q++;
            double v = 0, unit = 1; bool digits = false; for (; *q >= '0' && *q <= '9'; q++) { v = v * 10 + (*q - '0'); digits = true; }
            if (*q == ',' || *q == '.') { double k = .1; for (q++; *q >= '0' && *q <= '9'; q++, k /= 10) { v += (*q - '0') * k; digits = true; } }
            if (!digits) { p = q; continue; }
            while (*q == ' ') q++;
            static const struct { const char* s; double k; } SIZE[] = {{"тб", 1099511627776.}, {"tb", 1099511627776.}, {"гб", 1073741824}, {"gb", 1073741824}, {"г", 1073741824}, {"мб", 1048576}, {"mb", 1048576}, {"кб", 1024}, {"kb", 1024}, {"т", 1099511627776.}, {"t", 1099511627776.}, {"g", 1073741824}, {"м", 1048576}, {"m", 1048576}, {"к", 1024}, {"k", 1024}, {"б", 1}, {"b", 1}};
            static const struct { const char* s; int k; } TIME[] = {{"год", 365}, {"лет", 365}, {"рок", 365}, {"рік", 365}, {"year", 365}, {"мес", 30}, {"міс", 30}, {"month", 30}, {"нед", 7}, {"тиж", 7}, {"week", 7}, {"д", 1}, {"day", 1}};
            bool time = false; for (auto& t : TIME) if (begins(q, t.s)) { const int days = (int)min(60000., v * t.k); if (more) f.older = max(1, days); else f.newer = max(1, days); time = true; break; }
            if (!time) { for (auto& s : SIZE) if (begins(q, s.s)) { unit = s.k; break; } const u64 bytes = (u64)min(1e18, v * unit); if (more) f.least = max((u64)1, bytes); else f.most = max((u64)1, bytes); }
            while (*q && *q != ' ' && *q != ';' && *q != '>' && *q != '<') q++;
            p = q; continue;
        }
        Filter::Word w = {}; if ((*p == '-' || *p == '|' || *p == '!') && p[1] && p[1] != ' ') { w.no = true; p++; }
        int n = 0; while (*p && *p != ' ' && *p != ';') { if (*p == '*' || *p == '?') w.mask = true; if (n < (int)sizeof w.s - 1) w.s[n] = *p; n++; p++; }
        if (n >= (int)sizeof w.s) { n = (int)sizeof w.s - 1; while (n > 0 && ((u8)w.s[n - 1] & 0xc0) == 0x80) n--; if (n > 0 && (u8)w.s[n - 1] >= 0xc0) n--; }  // слишком длинное слово режем по целым буквам
        w.s[n] = 0; if (n && f.wordCount < 6) f.words[f.wordCount++] = w;
    }
    return f;
}
bool passes(int n, const Filter& f) {
    const Node& me = nodes[n]; if (f.type >= 0 && me.type != f.type) return false;
    if (f.age >= 0 && age_of(me.day) != f.age) return false;
    if ((f.least && me.size < f.least) || (f.most && me.size > f.most)) return false;
    if (f.older || f.newer) { const int d = os::today() - me.day; if ((f.older && d < f.older) || (f.newer && d > f.newer)) return false; }
    if (!f.wordCount) return true;
    char low[1100]; lower(name_of(n), low, sizeof low);
    for (int i = 0; i < f.wordCount; i++) if ((f.words[i].mask ? fits(low, f.words[i].s) : holds(low, f.words[i].s)) == f.words[i].no) return false;
    return true;
}
bool passed(int n) { return passedBits[n / 32] >> (n % 32) & 1; }
void filter_off() { filtered = false; filterAt = -1; }
void filter_start(const Filter& f) { active = f; filtered = false; filterAt = 0; if (!reach(part, 4, dirCount, MAX_DIRS) || !reach(passedBits, 5, MAX_NODES / 32 + 1, MAX_NODES / 32 + 1)) filterAt = -1; else for (int d = 0; d < dirCount; d++) { part[d] = {}; part[d].best = -1; part[d].node = whole[d].node; } }
bool filter_step(int budget) {
    if (filterAt < 0) return true;
    const int dirs = dirCount; if (!reach(part, 4, dirs, MAX_DIRS)) { filterAt = -1; return true; }
    for (const int end = min(count, filterAt + budget); filterAt < end; filterAt++) {
        const int i = filterAt; u32& bits = passedBits[i / 32]; const u32 bit = 1u << (i % 32); bits &= ~bit;
        if (nodes[i].kin >= 0) { part[nodes[i].kin] = {}; part[nodes[i].kin].best = -1; part[nodes[i].kin].node = i; continue; }
        if (nodes[i].mark == GONE || !nodes[i].size || !passes(i, active)) continue;
        bits |= bit; add(part[nodes[nodes[i].parent].kin], mix_of_file(i));
    }
    if (filterAt < count) return false;
    for (int d = dirs - 1; d > 0; d--) { const Node& f = nodes[part[d].node]; if (f.parent >= 0 && f.mark != GONE) add(part[nodes[f.parent].kin], part[d]); }
    filtered = true; filterAt = -1; return true;
}

// ---------- Числа ----------
Label grouped(i64 n) { Label raw = Label().add(n), out; const int from = raw.s[0] == '-'; for (int i = 0; i < raw.n; i++) { if (i > from && (raw.n - i) % 3 == 0) out.add("\xc2\xa0"); out.add(raw.s[i]); } return out; }
Label human(u64 bytes) {
    static const char* const UNIT[] = {"Б", "КБ", "МБ", "ГБ", "ТБ"};
    int u = 0; u64 tenths = bytes > ~0ull / 11 ? ~0ull / 11 * 10 : bytes * 10; const u64 all = tenths;
    for (u64 unit = 1024; u < 4 && tenths >= 10240; unit *= 1024) { u++; tenths = (all + unit / 2) / unit; }  // округляю, а не отбрасываю
    Label s; const bool round = tenths >= 1000; s.add((i64)((tenths + (round ? 5 : 0)) / 10));
    if (!round && u && tenths % 10) s.add(lang == EN ? "." : ",").add((i64)(tenths % 10));
    return s.add(" ").add(T(UNIT[u]));
}
Label many(i64 n, const char* forms) {
    const char* p = T(forms); const i64 a = n % 100, b = n % 10; int form = lang == EN ? n != 1 : a > 10 && a < 20 ? 2 : b == 1 ? 0 : b > 1 && b < 5 ? 1 : 2;
    while (form && *p) if (*p++ == '|') form--;
    Label s = grouped(n); s.add(" "); while (*p && *p != '|') s.add(*p++);
    return s;
}
Label ago(int day) {
    const int d = max(0, os::today() - day);
    if (d == 0) return T("сегодня");
    if (d == 1) return T("вчера");
    return (d < 31 ? many(d, "день назад|дня назад|дней назад") : d < 365 ? many(d / 30, "мес. назад|мес. назад|мес. назад") : many(d / 365, "год назад|года назад|лет назад"));
}
