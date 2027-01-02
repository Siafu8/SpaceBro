// Дерево, фильтр, карта, кольца, списки, советы, защита системных папок и слова: сотни случайных случаев на каждую часть. Диска эта программа не касается.
// Запуск: bash test/run.sh many. Можно разделить на части: many.exe 0 3, many.exe 1 3, many.exe 2 3.
#include "base.h"

static bool other_part() { return cases++ % allParts != myPart; }  // этот случай считает соседний процесс

// ---------- Случайное дерево и его тень ----------
struct Shadow { int parent; u64 size; bool dir; int day; string name; vector<int> kids; int files; };
static vector<Shadow> ref; static const char* const EXT[] = {".mp4", ".zip", ".txt", ".jpg", ".exe", ".js", ".mp3", ".glb", ".sys", ".bin", ""};
static string word() { static const char* const A[] = {"игры", "Photo", "музыка", "data", "Новая папка", "отчёт", "build", "x", "Лето 2025", "a very long folder name", "node", "Ёлка", "Їжак", "old_stuff"}; string s = A[pick(14)]; if (pick(3)) s += " " + std::to_string(pick(120)); return s; }
static void grow(unsigned key, int size, int extraDir = -1, u64 extra = 0) {
    dice.seed(key); ref.clear(); vector<int> dirs = {0}; ref.push_back({-1, 0, true, 0, "D:\\", {}, 0});
    for (int i = 1; i < size; i++) { const int p = dirs[(size_t)(pick(3) ? pick((int)dirs.size()) : (int)dirs.size() - 1 - pick(std::min(4, (int)dirs.size())))]; const bool d = pick(100) < 28; const double k = std::pow(2, pick(300) / 10.0 + 3); ref.push_back({p, d ? 0 : pick(25) ? (u64)k : 0, d, d ? 0 : os::today() - pick(1200), word() + (d ? "." + std::to_string(i) : EXT[pick(11)]), {}, !d}); if (d) dirs.push_back(i); }
    if (extraDir >= 0) ref.push_back({dirs[(size_t)extraDir % dirs.size()], extra, false, os::today(), "новое.mkv", {}, 1});
    for (const Shadow& s : ref) add_node(s.parent, s.name.c_str(), s.size, s.dir, s.day);
    for (int i = (int)ref.size() - 1; i > 0; i--) { Shadow &me = ref[(size_t)i], &up = ref[(size_t)me.parent]; up.kids.push_back(i); up.size += me.size; up.files += me.files; up.day = std::max(up.day, me.day); }
    if (key % 2) finish_tree(); else for (int i = 1; i < count; i++) if (nodes[i].kin < 0) pour(nodes[i].parent, mix_of_file(i), nodes[i].day);  // так же складывает суммы обход диска
}
static string sums() {  // чем дерево отличается от тени. Пусто: ничем
    if (count != (int)ref.size()) return "узлов " + std::to_string(count);
    for (int i = 0; i < count; i++) { const Shadow& s = ref[(size_t)i]; if (nodes[i].size != s.size || nodes[i].day != s.day || nodes[i].files != s.files || s.name != name_of(i)) return "узел " + s.name; if (!s.dir) continue; std::set<int> a(s.kids.begin(), s.kids.end()), b; for (int c = nodes[i].child; c >= 0; c = nodes[c].next) { if (!b.insert(c).second || nodes[c].parent != i) return "дети " + s.name; } if (a != b) return "дети " + s.name; }
    return "";
}
struct Sums { u64 size = 0, type[TYPES] = {}, age[AGES] = {}, top = 0; int files = 0, day = 0; };
static Sums recount(int n, string& why) {  // обходим папку и складываем заново, попутно сверяем с готовыми суммами
    Sums s; for (int c = nodes[n].child; c >= 0; c = nodes[c].next) {
        if (nodes[c].mark == GONE) why = "удалённый узел остался в папке"; if (nodes[c].parent != n) why = "чужой ребёнок"; s.day = std::max(s.day, (int)nodes[c].day);
        if (nodes[c].kin < 0) { s.size += nodes[c].size; s.type[nodes[c].type] += nodes[c].size; s.age[age_of(nodes[c].day)] += nodes[c].size; s.top = std::max(s.top, nodes[c].size); s.files++; continue; }
        const Sums k = recount(c, why); s.size += k.size; s.files += k.files; s.top = std::max(s.top, k.top); for (int i = 0; i < TYPES; i++) s.type[i] += k.type[i]; for (int i = 0; i < AGES; i++) s.age[i] += k.age[i];
    }
    const Mix& w = whole[nodes[n].kin]; if (nodes[n].size != s.size || w.size != s.size) why = "размер папки " + string(name_of(n)); if (nodes[n].files != s.files || w.files != s.files) why = "число файлов"; if (memcmp(w.type, s.type, sizeof s.type)) why = "состав по видам"; if (memcmp(w.age, s.age, sizeof s.age)) why = "состав по давности";
    if (s.files ? w.best < 0 || nodes[w.best].size != s.top || !inside(w.best, n) || !alive(w.best) : w.best >= 0) why = "самый тяжёлый файл"; if (nodes[n].day != s.day) why = "дата папки " + string(name_of(n)) + ": " + std::to_string(nodes[n].day) + ", а надо " + std::to_string(s.day);
    return s;
}

// ---------- Слова и числа ----------
static string human_ref(u64 b) {
    static const char* const U[] = {"Б", "КБ", "МБ", "ГБ", "ТБ"}; long double v = b; int u = 0; while (u < 4 && std::floor(v * 10 + .5L) >= 10240) { v /= 1024; u++; }
    char out[64]; const long double t = std::floor(v * 10 + .5L); if (t >= 1000 || !u) snprintf(out, 64, "%lld %s", (long long)(u ? std::floor(t / 10 + .5L) : v), U[u]); else if (std::fmod(t, 10)) snprintf(out, 64, "%lld,%lld %s", (long long)(t / 10), (long long)std::fmod(t, 10), U[u]); else snprintf(out, 64, "%lld %s", (long long)(t / 10), U[u]);
    return out;
}
static const char* form_of(int n, const char* a, const char* b, const char* c) { const int t = n % 100, e = n % 10; return t >= 11 && t <= 14 ? c : e == 1 ? a : e >= 2 && e <= 4 ? b : c; }
static void numbers() {
    group("Размеры словами");
    for (int i = 0; i < 60; i++) { const u64 v = (u64)(std::pow(2, i * .75) * (1 + pick(1000) / 1000.0)); ok(human_ref(v) == human(v).s, "%llu: %s, а надо %s", v, human(v).s, human_ref(v).c_str()); }
    for (int p = 1; p <= 4; p++) for (int d = -2; d <= 2; d++) { const u64 v = (1ull << (10 * p)) + (u64)(i64)d; ok(human_ref(v) == human(v).s, "граница %llu: %s, а надо %s", v, human(v).s, human_ref(v).c_str()); }
    for (const u64 v : {0ull, 1ull, ~0ull, ~0ull / 10, ~0ull / 11}) ok(human(v).n > 2 && human(v).s[0] != '-', "край %llu: %s", v, human(v).s);
    lang = EN; ok(!strcmp(human(1536).s, "1.5 KB"), "по-английски %s", human(1536).s); lang = UK; ok(!strcmp(human(1536).s, "1,5 КБ"), "по-украински %s", human(1536).s); lang = RU;
    group("Давность словами");
    for (int d = 0; d < 90; d++) {
        const int days = d < 40 ? d : d * d - 1500; const string want = days == 0 ? "сегодня" : days == 1 ? "вчера" : days < 31 ? std::to_string(days) + " " + form_of(days, "день", "дня", "дней") + " назад" : days < 365 ? std::to_string(days / 30) + " мес. назад" : std::to_string(days / 365) + " " + form_of(days / 365, "год", "года", "лет") + " назад";
        ok(want == ago(os::today() - days).s, "%d дней: %s, а надо %s", days, ago(os::today() - days).s, want.c_str()); const int age = age_of(os::today() - days), need = days <= 31 ? 0 : days <= 183 ? 1 : days <= 366 ? 2 : days <= 731 ? 3 : 4; ok(age == need, "возраст %d дней: %d", days, age);
    }
    ok(!strcmp(ago(os::today() + 5).s, "сегодня"), "дата из будущего");
    group("Формы слов на трёх языках");
    for (int n = 0; n < 130; n++) {
        lang = RU; const string ru = many(n, "файл|файла|файлов").s; lang = UK; const string uk = many(n, "файл|файла|файлов").s; lang = EN; const string en = many(n, "файл|файла|файлов").s; lang = RU; const string k = std::to_string(n) + " ";
        ok(ru == k + form_of(n, "файл", "файла", "файлов") && uk == k + form_of(n, "файл", "файли", "файлів") && en == k + (n == 1 ? "file" : "files"), "%d: %s, %s, %s", n, ru.c_str(), uk.c_str(), en.c_str());
    }
    for (const auto& [v, want] : {std::pair<i64, const char*>{0, "0"}, {999, "999"}, {1000, "1 000"}, {1035372, "1 035 372"}, {-1234, "-1 234"}, {1000000000000ll, "1 000 000 000 000"}}) { string s = grouped(v).s; for (size_t at; (at = s.find("\xc2\xa0")) != string::npos;) s.replace(at, 2, " "); ok(s == want, "%lld: %s", v, s.c_str()); }
    group("Строки не рвут букв");
    for (int i = 0; i < 120; i++) {
        string src; for (int k = between(0, 40); k; k--) { static const char* const P[] = {"a", "Я", "ї", "—", "日", "🦊", "é", " "}; src += P[pick(8)]; } Str<24> s; const int before = pick(6); for (int k = 0; k < before; k++) s.add('x'); s.add(src.c_str());
        const string got = string(s.s).substr((size_t)before); wchar_t w[64]; const bool whole_ = !s.s[0] || win::to_wide(s.s, w, 64) > 0; Str<24> t = s; t.pop(); ok(s.n == (int)strlen(s.s) && s.n < 24 && src.compare(0, got.size(), got) == 0 && whole_ && (!t.s[0] || win::to_wide(t.s, w, 64) > 0) && (got == src || (int)got.size() + before > 24 - 6), "строка %d: «%s» из «%s»", i, got.c_str(), src.c_str());
    }
    { bool good = true; for (int i = 0; i < 2000; i++) { const float a = (float)i / 2000 * 2 * PI; good &= std::fabs(sine(a) - std::sin(a)) < .002f && std::fabs(cosine(a) - std::cos(a)) < .002f; float b = arctan(std::sin(a), std::cos(a)); if (b > 2 * PI - .001f) b = 0; good &= std::fabs(b - a) < .0005f; } ok(good, "синус и угол"); }
}
static void types() {
    group("Типы файлов");
    static const struct { Type t; const char* list; } K[] = {
        {VIDEO, "film.mp4 FILM.MKV a.avi b.mov c.webm d.wmv e.m4v f.vob"}, {AUDIO, "a.mp3 b.flac c.wav d.ogg e.m4a f.mid g.aac h.opus"}, {IMAGE, "a.jpg b.JPEG c.png d.gif e.webp f.psd g.bmp h.ico i.svg j.heic k.raw l.tga m.dds n.tiff o.tif p.avif"},
        {DOC, "a.pdf b.docx c.txt d.xlsx e.pptx f.doc g.rtf h.xml i.ttf j.md k.epub l.djvu m.csv n.xls o.ppt p.odt q.otf"}, {CODE, "a.js b.tsx c.cpp d.h e.py f.cs g.json h.html i.css j.ps1 k.java l.kt m.rs n.map app.ts o.jsx p.go q.php r.sh s.sql t.yml u.lua v.c w.hpp x.vue"},
        {ARCHIVE, "a.zip b.RAR c.7z d.cab e.tar.gz f.iso g.wim h.tar i.xz j.zst k.vhdx l.jar m.bz2 n.vmdk"}, {APP, "a.exe b.DLL c.msi d.apk e.pak f.ocx g.cpl h.node i.wasm j.msix"}, {SYSTEM, "pagefile.sys driver.sys a.dat b.db c.log d.etl e.tmp"}, {MODEL, "a.glb b.gltf c.blend d.fbx e.obj f.stl g.3ds h.dae i.usdz j.ply k.3mf"}, {VIDEO, "a.mts b.bk2 c.ogv d.F4V"}, {AUDIO, "a.bank b.wem c.ape d.midi"}, {IMAGE, "a.txd b.psb c.exr d.heif e.ai f.CR3 g.aseprite"}, {DOC, "a.ttc b.xlsm c.mobi d.one e.eot"}, {CODE, "a.pyc b.lib c.pdb d.jsonl e.prefab f.shadergraph g.svelte h.o i.ipynb j.lock"}, {ARCHIVE, "a.tgz b.vsix c.nupkg d.unitypackage e.esd f.whl"},
        {APP, "a.so b.dylib c.asar d.ress e.assets f.bundle g.uasset h.msixbundle i.x86_64 j.8bi k.scr"}, {MODEL, "a.blend1 b.dff c.rbxm d.usd e.sldprt f.gcode"}, {SYSTEM, "a.bin b.data c.db-wal d.mdf e.bak f.mdmp g.ldb"}, {OTHER, "README noext a.qwerty .gitignore mp4 zip файл a.mp4x a. .mp a.очень_длинное_расширение b.123 c.abcdefghijklmnopq d.."}};
    for (auto& k : K) { const string s = k.list; for (size_t at = 0, e; at < s.size(); at = e + 1) { e = std::min(s.find(' ', at), s.size()); const string name = s.substr(at, e - at); ok(type_of(name.c_str(), 5000) == k.t, "%s это «%s», а надо «%s»", name.c_str(), TYPE[type_of(name.c_str(), 5000)].title, TYPE[k.t].title); } }
    ok(type_of("запись.ts", 300ull << 20) == VIDEO, "большой .ts это видео"); add_node(-1, "D:\\", 0, true, 0); ok(nodes[add_node(0, "папка.zip", 0, true, 1)].type == DIR, "папка с точкой в имени");
}
static void letters() {
    group("Поиск и регистр");
    for (const wchar_t* w : {L"Отчёт ИЮНЬ", L"ПРОЕКТ", L"Ёжик", L"ЇЖАК", L"ҐАНОК", L"Євген", L"Іван", L"ЎЗОР", L"ABC xyz", L"Straße", L"ÉCOLE", L"ÑANDÚ", L"Ünit", L"РЫБА", L"ЩУКА", L"Ъ", L"Ъезд", L"АЯ", L"ПР", L"рс"}) { wchar_t low[200]; lstrcpyW(low, w); CharLowerW(low); char out[400]; lower(utf(w).c_str(), out, 400); ok(utf(low) == out, "строчные: %s стало %s", utf(w).c_str(), out); }
    for (int i = 0; i < 80; i++) {  // случайная строка и её кусок в другом регистре
        wide_ s; const int n = between(3, 24); for (int k = 0; k < n; k++) { const int c = pick(5); s += c == 0 ? (wchar_t)(L'a' + pick(26)) : c == 1 ? (wchar_t)(L'А' + pick(64)) : c == 2 ? (wchar_t)(L'0' + pick(10)) : c == 3 ? L"ЁёІіЇїЄє"[pick(8)] : L' '; }
        const int from = pick(n), size = between(1, n - from); wide_ piece = s.substr((size_t)from, (size_t)size); CharLowerW(piece.data()); ok(has_letters(utf(s).c_str(), utf(piece).c_str()), "не нашёл «%s» в «%s»", utf(piece).c_str(), utf(s).c_str()); piece += L"§"; ok(!has_letters(utf(s).c_str(), utf(piece).c_str()), "нашёл лишнее");
    }
    char tiny[8]; lower("Длинное имя", tiny, 8); ok(strlen(tiny) < 8, "маленький буфер"); lower("", tiny, 8); ok(!tiny[0], "пустая строка"); ok(has_letters("что угодно", ""), "пустой запрос");
}
// Каждая фраза интерфейса в исходниках должна иметь перевод, и лишних переводов быть не должно.
struct Word { const char *ru, *uk, *en; }; extern const Word WORDS[]; extern const int WORD_COUNT;
static bool cyrillic(const string& s) { for (size_t i = 0; i + 1 < s.size(); i++) if ((u8)s[i] == 0xd0 || (u8)s[i] == 0xd1 || ((u8)s[i] == 0xd2 && ((u8)s[i + 1] | 1) == 0x91)) return true; return false; }
static int times(const string& s, char c) { return (int)std::count(s.begin(), s.end(), c); }
static vector<string> phrases(const char* file) {  // русские строки из кода, без комментариев
    string t, out; FILE* f = fopen(file, "rb"); ok(f != nullptr, "нет файла %s, запускать из папки программы", file); if (!f) return {}; char b[65536]; for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n); fclose(f); vector<string> list;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '/' && t[i + 1] == '/') { while (i < t.size() && t[i] != '\n') i++; continue; } if (t[i] == '\'') { i += t[i + 1] == '\\' ? 3 : 2; continue; } if (t[i] != '"') continue;
        string s; for (i++; i < t.size() && t[i] != '"'; i++) { if (t[i] == '\\') i++; s += t[i]; } if (cyrillic(s)) list.push_back(s);
    }
    return list;
}
static void words() {
    group("Переводы: украинский и английский"); std::set<string> known, used;
    for (int i = 0; i < WORD_COUNT; i++) {
        const Word& w = WORDS[i]; ok(known.insert(w.ru).second, "дважды: %s", w.ru); ok(w.uk[0] && w.en[0], "пустой перевод: %s", w.ru); ok(!cyrillic(w.en), "русские буквы в английском: %s", w.en); ok(times(w.ru, '%') == times(w.uk, '%') && times(w.ru, '%') == times(w.en, '%'), "потерялось место для числа: %s", w.ru);
        ok(times(w.ru, '|') == times(w.uk, '|') && (times(w.ru, '|') ? times(w.en, '|') == 1 : !times(w.en, '|')), "формы слова: %s", w.ru); { const string uk = w.uk; bool clean = true; for (const char* bad : {"ы", "э", "ъ", "ё", "Ы", "Э", "Ё"}) clean &= uk.find(bad) == string::npos; ok(clean, "русская буква в украинском: %s", w.uk); }
        lang = UK; const bool a = !strcmp(T(w.ru), w.uk); lang = EN; const bool b = !strcmp(T(w.ru), w.en); lang = RU; ok(a && b && T(w.ru) == w.ru, "не находится: %s", w.ru);
    }
    static const std::set<string> FREE = {"тб", "гб", "г", "мб", "кб", "т", "м", "к", "б", "год", "лет", "рок", "рік", "мес", "міс", "нед", "тиж", "д", "\\загрузки", "\\завантаження", "копия", "копія", "установ", "встанов"};  // единицы фильтра и имена папок
    for (const char* f : {"space.cpp", "space.pages.h", "space.tiles.h", "space.ui.h", "space.state.h", "space.advice.cpp", "space.tree.cpp", "space.list.cpp", "space.map.cpp", "space.win.cpp", "space.copies.cpp", "space.remove.cpp", "space.table.cpp"}) for (const string& s : phrases(f)) { used.insert(s); if (!FREE.count(s) && s.find('|') == string::npos && s[0] != '\\') ok(known.count(s), "нет перевода в %s: %s", f, s.c_str()); }
    for (const string& s : known) ok(used.count(s), "лишний перевод: %s", s.c_str()); lang = EN; ok(!strcmp(T("такой фразы нет"), "такой фразы нет"), "незнакомая фраза остаётся собой"); lang = RU;
}
// ---------- Защита ----------
static void guard() {
    group("Защита системных папок");  // только читаем ответ, удалять здесь нечем
    enum { W, P, M, S, D, N, O }; static const char* const WHY[] = {"Это нужно Windows", "Программы убирают", "Это твоя основная папка", "Тут лежат ключи", "Это целый диск", "Удаляю только с дисков", "Не могу прочитать"};
    static const struct { int why; vector<const char*> list; } NO[] = {
        {D, {"C:", "C:\\", "c:\\", "D:\\", "C:/", "C:\\\\", "C:\\.", "C:\\ "}},
        {W, {"C:\\Windows", "C:\\WINDOWS\\", "c:\\windows\\system32", "C:\\Windows\\System32\\drivers\\etc\\hosts", "C:/Windows", "C:/Windows/System32/a.dll", "C:\\Windows/System32", "C:\\\\Windows\\a", "C:\\.\\Windows\\a", "C:\\Windows\\Temp", "C:\\Windows\\WinSxS\\x", "C:\\Windows.\\System32", "C:\\Windows \\System32", "C:\\Windows. .\\a", "C:\\ProgramData", "C:\\ProgramData\\Microsoft\\x", "C:\\System Volume Information", "C:\\Recovery\\x", "C:\\Boot\\BCD", "C:\\EFI", "C:\\PerfLogs", "C:\\$Recycle.Bin\\x", "C:\\Documents and Settings", "C:\\Config.Msi", "C:\\pagefile.sys", "C:\\hiberfil.sys", "C:\\swapfile.sys", "C:\\bootmgr", "C:\\DumpStack.log.tmp", "D:\\System Volume Information\\x", "D:\\$RECYCLE.BIN", "D:\\Windows\\System32", "C:\\Users\\me\\NTUSER.DAT", "C:\\Users\\me\\ntuser.ini", "C:\\Users\\me\\AppData\\Local\\Microsoft\\Windows\\x", "C:\\Users\\me\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu"}},
        {P, {"C:\\Program Files", "C:\\Program Files\\Steam\\steam.exe", "C:\\PROGRAM FILES (X86)\\x", "D:\\Program Files", "D:\\WindowsApps\\x", "C:\\Users\\me\\AppData\\Local\\Packages\\x"}},
        {M, {"C:\\Users", "C:\\Users\\", "C:\\Users\\Вася", "C:\\Users\\Public", "C:\\Users\\me\\AppData", "C:\\Users\\me\\AppData\\Local", "C:\\Users\\me\\AppData\\LocalLow", "C:\\Users\\me\\AppData\\Roaming", "C:\\Users\\me\\AppData\\Local\\Temp", "C:\\Users\\me\\AppData\\Local\\Microsoft", "C:\\Users\\me\\Desktop", "C:\\Users\\me\\Documents", "C:\\Users\\me\\Downloads", "C:\\Users\\me\\Pictures", "C:\\Users\\me\\Videos", "C:\\Users\\me\\Music", "C:\\Users\\me\\OneDrive", "C:\\Users\\me\\OneDrive - Работа", "C:\\Users\\me\\.codex", "C:\\Users\\me\\.claude"}},
        {S, {"C:\\Users\\me\\.ssh", "C:\\Users\\me\\.ssh\\id_ed25519", "C:\\Users\\me\\.gnupg\\x", "C:\\Users\\me\\.aws\\credentials", "C:\\Users\\me\\AppData\\Roaming\\Microsoft\\Protect\\x", "C:\\Users\\me\\AppData\\Local\\Microsoft\\Credentials"}},
        {N, {"\\\\server\\share\\x", "\\\\?\\C:\\Windows", "", "x", "Windows", "/etc/passwd", "1:\\x", "\\Windows"}},
        {O, {"C:\\Users\\..\\Windows\\a", "C:\\Игры\\..\\Windows", "C:Windows", "C:\\a.txt:поток", "C:\\*", "C:\\Игры\\?", "D:\\..", "C:\\a\\.."}}};
    for (auto& g : NO) for (const char* p : g.list) { const char* got = protection(p); ok(got && !strncmp(got, WHY[g.why], strlen(WHY[g.why])), "%s: «%s», а ждали «%s»", p, got ? got : "можно удалить", WHY[g.why]); }
    for (const char* p : {"C:\\Users\\me\\Desktop\\старое.zip", "C:\\Users\\me\\Documents\\a.txt", "C:\\Users\\me\\Downloads\\setup.exe", "C:\\Users\\me\\Videos\\2020\\a.mp4", "C:\\Users\\me\\AppData\\Local\\Temp\\x.tmp", "C:\\Users\\me\\AppData\\Local\\CrashDumps", "C:\\Users\\me\\AppData\\Roaming\\npm-cache", "C:\\Users\\me\\project\\node_modules", "C:\\Windows\\Temp\\x.tmp", "C:\\Windows\\Temp\\a\\b", "C:\\Windows.old\\x", "C:\\WindowsApps копия", "C:\\Program Files копия\\x", "D:\\Игры", "D:\\Игры\\Windows\\x", "D:\\Users старые\\x", "D:\\Users\\me\\.ssh", "E:\\a", "C:\\Temp\\x", "D:\\Вася\\Документы\\a.docx", "D:\\фото...\\a.jpg", "D:\\a..b\\c", "C:\\Users\\me\\ntuser копия\\x"}) ok(!protection(p), "зря защищено: %s, %s", p, protection(p) ? protection(p) : "");
    for (const char* p : {"C:\\Windows", "C:\\Windows\\System32\\a.dll", "C:\\Program Files", "C:\\Program Files (x86)", "C:\\Program Files\\", "C:\\Program Files\\Common Files\\x", "C:\\Program Files (x86)\\common files", "C:\\Program Files\\Windows Defender\\x", "C:\\Program Files\\WindowsApps\\x", "C:\\Program Files\\WindowsPowerShell", "C:\\Program Files\\ModifiableWindowsApps", "C:\\Program Files (x86)\\Microsoft", "C:\\Program Files (x86)\\Microsoft\\Edge\\Application", "C:\\Program Files (x86)\\Microsoft\\EdgeWebView\\x", "C:\\Program Files\\Internet Explorer", "C:\\ProgramData", "C:\\ProgramData\\Microsoft\\x", "C:\\ProgramData\\Package Cache\\x", "C:\\ProgramData\\ssh\\x", "C:\\ProgramData\\Start Menu", "C:\\Users\\me\\.ssh\\id", "C:\\Users", "C:\\Recovery\\x", "C:\\Users\\me\\AppData\\Local\\Packages\\x", "D:\\Program Files", "C:\\", "C:\\Program Files\\..\\Windows", "\\\\?\\C:\\x"}) ok(protection(p, true) && protection(p), "руками тоже нельзя: %s", p);
    for (const char* p : {"C:\\Program Files\\JetBrains", "C:\\Program Files\\JetBrains\\CLion 2026.1\\bin\\clion64.exe", "C:\\Program Files (x86)\\Steam", "C:\\PROGRAM FILES\\Старая программа", "C:\\Program Files\\Microsoft VS Code", "C:\\Program Files\\Microsoft Office\\x", "C:\\Program Files\\Commons", "C:\\ProgramData\\Adobe\\x", "C:\\ProgramData\\Microsoftware"}) ok(risky_path(p) && protected_path(p) && !protection(p, true), "руками можно, а сами не предлагаем: %s", p);
    for (const char* p : {"C:\\Users\\me\\Downloads\\a.zip", "D:\\Игры\\x", "D:\\Program Files\\x", "C:\\Windows.old\\x"}) ok(!risky_path(p) && !protection(p) && !protection(p, true), "обычный путь: %s", p);
    { const string deep = "C:\\Windows\\" + string(5900, 'a'), longer = "D:\\" + string(7000, 'a'); ok(protected_path(deep.c_str()) && protected_path(longer.c_str()), "непомерно длинный путь"); }
    for (int i = 0; i < 300; i++) {  // случайные лишние черты, точки, пробелы и регистр не открывают дорогу к системным папкам
        static const char* const DEEP[] = {"Windows", "Program Files", "ProgramData", "Boot", "System Volume Information"}; string s = "C:", plain = DEEP[pick(5)]; for (char& c : plain) if (pick(2)) c = (char)(pick(2) ? toupper(c) : tolower(c)); const auto slash = [&] { string t; for (int k = between(1, 3); k; k--) t += pick(4) ? '\\' : '/'; if (!pick(3)) t += pick(2) ? "./" : ".\\"; return t; };
        s += slash() + plain; for (int k = pick(3); k; k--) s += pick(2) ? '.' : ' '; if (pick(2)) { s += slash() + "x"; if (pick(2)) s += slash() + "Temp"; } ok(protected_path(s.c_str()) && (plain[0] == 'P' || plain[0] == 'p' || protection(s.c_str(), true)), "не защищено: %s", s.c_str());
    }
}
// ---------- Дерево ----------
static void trees() {
    group("Личное и чужое");  // 02.01.2027 версия 2.1 предложила убрать «копии» внутри работающих программ. Пути ниже оттуда
    const auto plant = [](const vector<string>& paths, const char* root = nullptr) {
        std::map<string, int> at; const string top = root ? root : paths[0].substr(0, 3); at[top] = add_node(-1, top.c_str(), 0, true, 0);
        for (const string& p : paths) { int up = at[top]; for (size_t from = top.size() + (top.back() != '\\');;) { const size_t to = p.find('\\', from); const string part = p.substr(from, to == string::npos ? to : to - from), whole_ = p.substr(0, to); if (to == string::npos) { add_node(up, part.c_str(), 5 << 20, false, 0); break; } auto it = at.find(whole_); if (it == at.end()) it = at.emplace(whole_, add_node(up, part.c_str(), 0, true, 0)).first; up = it->second; from = to + 1; } }
        finish_tree(); judge_afresh(); return personal(find_path(paths[0]));
    };
    for (const vector<string>& c : vector<vector<string>>{
        {"C:\\Users\\me\\AppData\\Local\\Programs\\Python\\Python313\\Lib\\site-packages\\PIL\\картинка.png"}, {"C:\\Users\\me\\AppData\\Local\\Programs\\Python\\Python313\\Lib\\site-packages\\PIL\\_imaging.cp313-win_amd64.pyd"}, {"C:\\Users\\me\\AppData\\Roaming\\Adobe\\CCX Welcome\\data\\assets\\ролик.mp4"},
        {"C:\\Users\\me\\AppData\\Roaming\\riot-client-ux\\Cache\\видео.webm"}, {"C:\\Users\\me\\.platformio\\packages\\toolchain\\bin\\gcc.exe"}, {"C:\\Users\\me\\.gradle\\caches\\modules\\архив.zip"}, {"C:\\Users\\me\\.vscode\\extensions\\x\\снимок.png"}, {"C:\\Users\\me\\.cache\\codex-runtimes\\native\\poppler.zip"}, {"C:\\Users\\me\\PycharmProjects\\P1\\.venv\\Scripts\\книга.pdf"},
        {"C:\\Users\\me\\PycharmProjects\\Учёба\\данные.csv", "C:\\Users\\me\\PycharmProjects\\Учёба\\main.py"}, {"C:\\SQL2022\\Developer_ENU\\x64\\Setup\\SQL_AS.MSI", "C:\\SQL2022\\Developer_ENU\\autorun.inf"}, {"C:\\Users\\me\\Downloads\\ffmpeg\\doc\\справка.pdf", "C:\\Users\\me\\Downloads\\ffmpeg\\bin\\ffmpeg.exe", "C:\\Users\\me\\Downloads\\ffmpeg\\avcodec.dll"},
        {"D:\\Игры\\Гонки\\movies\\заставка.mp4"}, {"D:\\Моё\\Гонки\\movies\\заставка.mp4", "D:\\Моё\\Гонки\\race.exe"}, {"D:\\Моё\\Гонки\\музыка.ogg", "D:\\Моё\\Гонки\\race.exe", "D:\\Моё\\Гонки\\настройки.ini"}, {"D:\\Моё\\Квест\\Квест_Data\\кино.mp4"}, {"D:\\Моё\\Прога\\справка.pdf", "D:\\Моё\\Прога\\unins000.exe"}, {"D:\\Монтаж\\фильм\\исходники\\кадр.mp4", "D:\\Монтаж\\фильм\\фильм.prproj"},
        {"D:\\Работы\\сайт\\фоны\\фон.png", "D:\\Работы\\сайт\\index.html"}, {"D:\\Работы\\бот\\backup.zip", "D:\\Работы\\бот\\package.json"}, {"D:\\Модели\\дом\\текстуры\\кирпич.png", "D:\\Модели\\дом\\дом.blend"}, {"D:\\Машина\\win\\образ.iso", "D:\\Машина\\win.vmx"}, {"D:\\Репозиторий\\снимки\\1.png", "D:\\Репозиторий\\.git\\HEAD"},
        {"D:\\Фото\\2019\\library.dll"}, {"D:\\Фото\\2019\\база.dat"}, {"D:\\Фото\\2019\\что-то"}, {"D:\\Фото\\2019\\код.js"}, {"D:\\Музыка\\звук.bank"}, {"D:\\Диски\\windows.vhdx"}})
        ok(!plant(c), "это не личный файл: %s", c[0].c_str());
    for (const vector<string>& c : vector<vector<string>>{
        {"C:\\Users\\me\\Downloads\\архив.zip", "C:\\Users\\me\\Downloads\\prog.dll", "C:\\Users\\me\\Downloads\\tool.exe", "C:\\Users\\me\\Downloads\\data.json"}, {"C:\\Users\\me\\Desktop\\кот.png", "C:\\Users\\me\\Desktop\\index.html"}, {"C:\\Users\\me\\Desktop\\Картинки\\кот.png"}, {"C:\\Users\\me\\Videos\\2020\\море.mp4", "C:\\Users\\me\\package.json"}, {"C:\\Users\\me\\OneDrive\\Документы\\книга.pdf"}, {"C:\\Users\\me\\Downloads\\Telegram Desktop\\ролик.mp4"},
        {"D:\\Фото\\2019\\IMG_1.jpg", "D:\\Фото\\2019\\IMG_1.json"}, {"D:\\Установщики\\game_setup.exe", "D:\\Установщики\\старые\\x.zip"}, {"D:\\Загрузки\\setup.exe", "D:\\Загрузки\\program.exe", "D:\\Загрузки\\x.ini"}, {"C:\\Temp\\фильм.mkv", "C:\\Temp\\a.dll"}, {"D:\\фильм.mkv", "D:\\start.bat"}, {"E:\\Музыка\\альбом\\песня.flac", "E:\\Музыка\\альбом\\desktop.ini"}})
        ok(plant(c), "это личный файл: %s", c[0].c_str());
    ok(!plant({"D:\\Игры\\Гонки\\movies\\заставка.mp4"}, "D:\\Игры\\Гонки\\movies"), "проверили папку внутри игры"); ok(!plant({"C:\\Users\\me\\AppData\\Local\\X\\видео.mp4"}, "C:\\Users\\me\\AppData\\Local\\X"), "проверили папку внутри AppData"); ok(plant({"D:\\Фото\\2019\\море.jpg"}, "D:\\Фото\\2019"), "проверили одну папку с фото");
    const auto modules = [&](const vector<string>& c) { plant(c); find_advice(); for (int i = 0; i < adviceCount; i++) if (!strcmp(advice[i].title, "Забытые node_modules")) return true; return false; };
    ok(modules({"D:\\Проект\\node_modules\\a.js", "D:\\Проект\\package.json"}), "node_modules своего проекта"); ok(!modules({"C:\\Users\\me\\.vscode\\extensions\\x\\node_modules\\a.js", "C:\\Users\\me\\.vscode\\extensions\\x\\package.json"}), "расширение VS Code"); ok(!modules({"D:\\Прога\\resources\\app\\node_modules\\a.js", "D:\\Прога\\resources\\app\\package.json", "D:\\Прога\\x.dll"}), "программа на Electron");
    for (const vector<string>& c : vector<vector<string>>{{"C:\\Users\\me\\Downloads\\portable\\tool.exe", "C:\\Users\\me\\Downloads\\portable\\a.dll"}, {"D:\\Моё\\Гонки\\data.zip", "D:\\Моё\\Гонки\\race.exe", "D:\\Моё\\Гонки\\x.dat"}}) { plant(c); nodes[find_path(c[0])].size = 900ull << 20; finish_tree(); find_advice(); for (int i = 0; i < adviceCount; i++) for (int k = 0; k < advice[i].count; k++) ok(path_text(adviceNodes[advice[i].first + k]) != c[0], "совет убрать часть программы: %s", c[0].c_str()); }
    for (int i = 0; i < 240; i++) {  // стоит положить рядом или выше библиотеку, и файл перестаёт быть личным
        dice.seed(5200u + (unsigned)i); string path = "D:"; vector<string> up; for (int k = 1 + pick(6); k; k--) { path += "\\п" + std::to_string(pick(900)); up.push_back(path); } path += "\\видео.mp4"; static const char* const SIGN[] = {"x.dll", "x.pyd", "package.json", "x.prproj", "x.cpp", "unins001.exe"};
        ok(plant({path}), "личный: %s", path.c_str()); ok(!plant({path, up[(size_t)pick((int)up.size())] + "\\" + SIGN[pick(6)]}), "рядом программа или проект: %s", path.c_str());
    }

    group("Случайные деревья: суммы, даты, состав"); for (int i = 0; i < 130; i++) { if (other_part()) continue; grow((unsigned)i + 1, between(1, i < 100 ? 400 : 6000)); string why = sums(); if (why.empty()) recount(0, why); ok(why.empty(), "дерево %d: %s", i, why.c_str()); }
    group("Перемены на ходу: удаление пачкой, рост, новые файлы");  // так дерево меняет наблюдение за диском
    for (int i = 0; i < 120; i++) {
        if (other_part()) continue;
        grow(11000u + (unsigned)i, between(30, i % 10 ? 500 : 5000)); string why;
        for (int turn = 0; turn < 12 && why.empty(); turn++) {
            const int what = pick(4); vector<int> list; for (int k = between(1, 40); k; k--) { const int n = 1 + pick(count - 1); if (alive(n) || !pick(3)) list.push_back(n); }  // иногда и то, чего на диске уже нет
            if (what == 0) { vector<int> gone; for (int n : list) if (nodes[n].mark != GONE) { nodes[n].mark = GONE; gone.push_back(n); if (!pick(5)) gone.push_back(n); } if (pick(2)) { const int base = list.empty() ? 0 : nodes[list[0]].parent; for (int c = nodes[base].child; c >= 0; c = nodes[c].next) if (nodes[c].mark != GONE && pick(3)) { nodes[c].mark = GONE; gone.push_back(c); } } detach_gone(gone.data(), (int)gone.size()); }
            else if (what < 3) { for (int n : list) if (nodes[n].kin < 0) resize(n, pick(5) ? (u64)pick(1 << 30) : 0, std::min(os::today(), nodes[n].day + pick(300))); }
            else for (int n : list) if (nodes[n].kin >= 0) { const int f = add_node(n, word().c_str(), (u64)pick(1 << 28), false, os::today() - pick(900)); pour(n, mix_of_file(f), nodes[f].day); }
            recount(0, why);
        }
        ok(why.empty(), "дерево %d: %s", i, why.c_str());
    }
    {  // файл ждал в стопке, а папку целиком удалила другая программа
        const int c = dir(-1, "D:\\"), x = dir(c, "папка"), a = put(x, "a.mp4", 700, 5); put(x, "b.mp4", 90, 9); put(c, "c.mp4", 30, 50); finish_tree(); nodes[x].mark = GONE; detach_gone(&x, 1); const u64 left = nodes[0].size; nodes[a].mark = GONE; detach_gone(&a, 1); detach_gone(&x, 1); string why; recount(0, why); ok(left == 30ull << 20 && nodes[0].size == left && nodes[0].files == 1 && why.empty(), "папки уже нет, а файл из неё убрали ещё раз: %s", human(nodes[0].size).s);
    }
    group("Пути"); for (int i = 0; i < 40; i++) { if (other_part()) continue; grow(2000u + (unsigned)i, 300); bool good = true; for (int k = 0; k < 40; k++) { const int n = pick(count); string want; for (int p = n; p > 0; p = ref[(size_t)p].parent) want = "\\" + ref[(size_t)p].name + want; want = "D:" + (want.empty() ? "\\" : want); good &= path_text(n) == want; } ok(good, "дерево %d", i); }
    group("Самые тяжёлые файлы");
    for (int i = 0; i < 60; i++) {
        if (other_part()) continue;
        grow(2500u + (unsigned)i, between(5, 3000)); int root_ = pick(3) ? 0 : pick(count); const int most = between(1, 60); static int out[64]; const int n = heaviest(root_, out, most); vector<u64> want; for (int k = 0; k < count; k++) if (nodes[k].kin < 0 && nodes[k].size && inside(k, root_)) want.push_back(nodes[k].size); std::sort(want.rbegin(), want.rend()); bool good = n == std::min(most, (int)want.size()); std::set<int> once; for (int k = 0; k < n && good; k++) good = nodes[out[k]].size == want[(size_t)k] && once.insert(out[k]).second && inside(out[k], root_); ok(good, "дерево %d: %d файлов", i, n);
    }
}
static void lists() {
    group("Список: порядок и раскрытие");
    for (int i = 0; i < 96; i++) {
        if (other_part()) continue;
        grow(3000u + (unsigned)i, between(5, 700)); close_all(); std::set<int> open; for (int k = 0; k < 25; k++) { const int n = pick(count); if (ref[(size_t)n].dir && n) { set_open(n, true); open.insert(n); } } const SortBy by = (SortBy)(i % 4); const bool down = i / 4 % 2; build_lines(0, by, down); bool good = true; std::map<int, int> last; size_t seen = 0; vector<int> stack = {0};
        for (int k = 0; k < lineCount; k++) {
            const int n = lines[k].node, d = lines[k].depth, p = nodes[n].parent; stack.resize((size_t)d + 1); good &= stack[(size_t)d] == p; stack.push_back(n); seen++; if (last.count(p)) { const int a = last[p]; const auto val = [&](int x) { return by == BY_FILES ? (i64)nodes[x].files : by == BY_DAY ? (i64)nodes[x].day : (i64)nodes[x].size; }; if (by == BY_NAME) { if (ref[(size_t)a].dir != ref[(size_t)n].dir) good &= ref[(size_t)a].dir; } else good &= down ? val(a) >= val(n) : val(a) <= val(n); } last[p] = n;
        }
        size_t want = ref[0].kids.size(); for (int n : open) { bool shown = true; for (int p = ref[(size_t)n].parent; p > 0; p = ref[(size_t)p].parent) shown &= open.count(p) > 0; if (shown) want += ref[(size_t)n].kids.size(); } ok(good && seen == want, "дерево %d: строк %zu, а надо %zu", i, seen, want);
    }
    group("Имена с числами по порядку, как в Проводнике");
    for (int i = 0; i < 60; i++) {
        if (other_part()) continue;
        dice.seed(3500u + (unsigned)i); add_node(-1, "D:\\", 0, true, 0); static const char* const STEM[] = {"файл ", "глава", "IMG_", "Лето", "а", "б", "серия 1 часть "}; for (int k = 0; k < 40; k++) add_node(0, (string(STEM[pick(7)]) + std::to_string(pick(i % 2 ? 30 : 100000))).c_str(), 1, false, 1); finish_tree(); close_all(); build_lines(0, BY_NAME, false);
        int wrong = 0; string pair; for (int k = 1; k < lineCount; k++) { const char *a = name_of(lines[k - 1].node), *b = name_of(lines[k].node); if (StrCmpLogicalW(wide(a).c_str(), wide(b).c_str()) > 0) { wrong++; pair = string(a) + " > " + b; } } ok(!wrong && lineCount == 40, "набор %d: %s", i, pair.c_str());
    }
}
// ---------- Фильтр ----------
static bool glob(const wchar_t* s, const wchar_t* m) { if (!*m) return !*s; if (*m == L'*') return glob(s, m + 1) || (*s && glob(s + 1, m)); return *s && (*m == L'?' || *m == *s) && glob(s + 1, m + 1); }
static void filters() {
    group("Условия поиска: разбор"); const u64 KB = 1024, MB = KB * KB, GB = MB * KB;
    struct Want { const char* text; int words; u64 least, most; int older, newer; };
    for (const Want& w : {Want{"", 0, 0, 0, 0, 0}, {"   ", 0, 0, 0, 0, 0}, {"отпуск", 1, 0, 0, 0, 0}, {"*.mp4 >300мб", 1, 300 * MB, 0, 0, 0}, {">1гб", 0, GB, 0, 0, 0}, {">1 гб", 0, GB, 0, 0, 0}, {"> 1,5 ГБ", 0, GB * 3 / 2, 0, 0, 0}, {">1.5gb", 0, GB * 3 / 2, 0, 0, 0}, {">=2GB", 0, 2 * GB, 0, 0, 0}, {"<100мб", 0, 0, 100 * MB, 0, 0}, {"<10k", 0, 0, 10 * KB, 0, 0}, {">500", 0, 500, 0, 0, 0}, {">2тб", 0, 2 * GB * KB, 0, 0, 0}, {">1г", 0, GB, 0, 0, 0}, {">5м", 0, 5 * MB, 0, 0, 0}, {">2года", 0, 0, 0, 730, 0}, {">1год", 0, 0, 0, 365, 0}, {">2роки", 0, 0, 0, 730, 0}, {">1рік", 0, 0, 0, 365, 0}, {">2years", 0, 0, 0, 730, 0}, {">5 лет", 0, 0, 0, 1825, 0}, {"<3мес", 0, 0, 0, 0, 90}, {"<3міс", 0, 0, 0, 0, 90}, {"<3months", 0, 0, 0, 0, 90}, {"<2нед", 0, 0, 0, 0, 14}, {"<1тиждень", 0, 0, 0, 0, 7}, {"<10дней", 0, 0, 0, 0, 10}, {"<10days", 0, 0, 0, 0, 10}, {">1гб <3гб", 0, GB, 3 * GB, 0, 0}, {">1гб<3гб", 0, GB, 3 * GB, 0, 0}, {"*.jpg;>1mb;<3months", 1, MB, 0, 0, 90}, {"-музыка !фото |*.tmp", 3, 0, 0, 0, 0}, {"-", 1, 0, 0, 0, 0}, {">", 0, 0, 0, 0, 0}, {"<", 0, 0, 0, 0, 0}, {">>>", 0, 0, 0, 0, 0}, {"> гб", 1, 0, 0, 0, 0}, {">99999999999999999999тб", 0, (u64)1e18, 0, 0, 0}, {">0", 0, 1, 0, 0, 0}, {">999999лет", 0, 0, 0, 60000, 0}, {"a b c d e f g h", 6, 0, 0, 0, 0}}) { const Filter f = parse_filter(w.text); ok(f.wordCount == w.words && f.least == w.least && f.most == w.most && f.older == w.older && f.newer == w.newer, "«%s»: слов %d, от %llu, до %llu, старше %d, новее %d", w.text, f.wordCount, f.least, f.most, f.older, f.newer); }
    { const Filter f = parse_filter("-Музыка *.JPG |б"); ok(f.words[0].no && !f.words[0].mask && !strcmp(f.words[0].s, "музыка") && !f.words[1].no && f.words[1].mask && !strcmp(f.words[1].s, "*.jpg") && f.words[2].no, "знаки перед словами"); } { const Filter f = parse_filter(("ы" + string(300, 'x') + " конец").c_str()); wchar_t w[300]; ok(f.wordCount == 2 && win::to_wide(f.words[0].s, w, 300) > 0, "слишком длинное слово"); }
    for (int n = 1; n < 140; n += 3) { string w; for (int k = 0; k < n; k++) w += k % 7 == 3 ? "🦊" : "ы"; const Filter f = parse_filter((w + " x").c_str()); wchar_t t[300]; ok(f.wordCount == 2 && win::to_wide(f.words[0].s, t, 300) > 0 && !w.compare(0, strlen(f.words[0].s), f.words[0].s) && (w.size() > 159 || w == f.words[0].s), "слово из %d букв", n); }
    { add_node(-1, "D:\\", 0, true, 0); const char* name = "Отчёт_о_проделанной_работе_за_июнь_2026_окончательный.docx"; const int n = add_node(0, name, 5, false, 1); ok(passes(n, parse_filter(name)) && passes(n, parse_filter("*_работе_за_июнь_2026_окончательный.docx")), "длинное имя целиком"); }
    for (int i = 0; i < 200; i++) { string s; for (int k = between(1, 60); k; k--) { static const char* const P[] = {">", "<", " ", ";", "*", "?", "-", "|", "!", "1", "9", ",", ".", "г", "б", "м", "лет", "ы", "🦊", "="}; s += P[pick(20)]; } const Filter f = parse_filter(s.c_str()); bool good = f.wordCount >= 0 && f.wordCount <= 6; for (int k = 0; k < f.wordCount; k++) { wchar_t w[300]; good &= f.words[k].s[0] && win::to_wide(f.words[k].s, w, 300) > 0; } ok(good, "мусор вместо условия: %s", s.c_str()); }

    group("Условия поиска: что нашлось и сколько весит");
    for (int i = 0; i < 260; i++) {
        if (other_part()) continue;
        grow(12000u + (unsigned)i, between(20, 900)); string text; struct Need { wide_ s; bool mask, no; }; vector<Need> need; u64 least = 0, most = 0; int older = 0, newer = 0;
        for (int k = between(1, 3); k; k--) { const int what = pick(6); text += text.empty() ? "" : pick(3) ? " " : ";";
            if (what < 2) { wide_ n = wide(name_of(pick(count))); for (wchar_t& c : n) if (c == L' ' || c == L'\\' || c == L':') c = L'а'; const size_t from = (size_t)pick((int)n.size()); wide_ piece = n.substr(from, (size_t)between(1, 4)); const bool no = !pick(4); if (piece[0] == L'-') piece = L"x"; text += (no ? "-" : "") + utf(piece); CharLowerW(piece.data()); need.push_back({piece, false, no}); }
            else if (what == 2) { static const wchar_t* const M[] = {L"*.mp4", L"*.jpg", L"*1*", L"?а*", L"*.*", L"x*", L"*ж*.z?p", L"ё*", L"*"}; const wide_ m = M[pick(9)]; const bool no = !pick(4); text += (no ? "|" : "") + utf(m); need.push_back({m, true, no}); }
            else if (what == 3) { const int v = between(1, 900); least = (u64)v << 10; text += ">" + std::to_string(v) + (pick(2) ? "кб" : " KB"); } else if (what == 4) { const int v = between(1, 90); most = (u64)v << 20; text += "<" + std::to_string(v) + (pick(2) ? "мб" : "mb"); } else if (pick(2)) { const int v = between(1, 3); older = v * 365; text += ">" + std::to_string(v) + "года"; } else { const int v = between(1, 20); newer = v * 30; text += "<" + std::to_string(v) + "мес"; } }
        Filter f = parse_filter(text.c_str()); if (!pick(4)) f.type = 1 + pick(TYPES - 1); if (!pick(4)) f.age = pick(AGES); string why; vector<char> hit((size_t)count);
        for (int n = 0; n < count; n++) { if (nodes[n].kin >= 0) continue; wide_ name = wide(name_of(n)); CharLowerW(name.data()); bool good = true; for (const Need& w : need) good &= (w.mask ? glob(name.c_str(), w.s.c_str()) : name.find(w.s) != wide_::npos) != w.no; const int d = os::today() - nodes[n].day; good &= (!least || nodes[n].size >= least) && (!most || nodes[n].size <= most) && (!older || d >= older) && (!newer || d <= newer) && (f.type < 0 || nodes[n].type == f.type) && (f.age < 0 || age_of(nodes[n].day) == f.age); if (good != passes(n, f)) why = string("файл ") + name_of(n); hit[(size_t)n] = good && nodes[n].size; }
        filter_start(f); ok(!filtered, "пока считаем, показываем всё"); int steps = 0; while (!filter_step(between(1, 300))) steps++; if (!filtered) why = "не досчитал"; vector<u64> sum((size_t)count); vector<int> num((size_t)count); for (int n = count - 1; n >= 0; n--) { if (hit[(size_t)n]) { sum[(size_t)n] = nodes[n].size; num[(size_t)n] = 1; } if (n) { sum[(size_t)nodes[n].parent] += sum[(size_t)n]; num[(size_t)nodes[n].parent] += num[(size_t)n]; } } for (int n = 0; n < count && why.empty(); n++) if (weight(n) != sum[(size_t)n] || (nodes[n].kin >= 0 && files_in(n) != num[(size_t)n])) why = string("вес ") + name_of(n);
        static int out[40]; const int top = heaviest(0, out, 40); u64 last = ~0ull; for (int k = 0; k < top; k++) { if (!hit[(size_t)out[k]] || nodes[out[k]].size > last) why = "самые тяжёлые под фильтром"; last = nodes[out[k]].size; } if (top != std::min(40, num[0])) why = "самых тяжёлых " + std::to_string(top); close_all(); build_lines(0, BY_SIZE, true); for (int k = 0; k < lineCount; k++) if (!weight(lines[k].node)) why = "пустая строка в списке";
        filter_off(); ok(why.empty() && !filtered && weight(0) == nodes[0].size, "дерево %d, «%s»: %s", i, text.c_str(), why.c_str());
    }
}
// ---------- Карта ----------
static string map_faults(int root_, float w, float h, const Look& look) {  // проверяет раскладку, которая сейчас в tiles
    if (tileCount > MAX_TILES) return "плиток слишком много";
    for (int a = 0; a < tileCount; a++) {
        const Tile& t = tiles[a]; if (!(t.r.x >= -.6f && t.r.y >= -.6f && t.r.x + t.r.w <= w + .6f && t.r.y + t.r.h <= h + .6f && t.r.w > 0 && t.r.h > 0)) return "за краем"; if (!inside(t.node, root_) || !inside(t.inner, t.node)) return "чужой узел";
        if (t.kind <= SINGLE && t.size != weight(t.node)) return "чужой размер"; if (t.kind == REST && (t.more < 2 || !t.size)) return "пустая куча"; if (t.kind == FREE && t.size != look.free) return "свободное место"; if (t.kind == HIDDEN && t.size != look.hidden) return "невидимое место"; if ((t.kind == SINGLE) != (t.kind <= SINGLE && nodes[t.node].kin < 0)) return "вид плитки"; if (!t.size) return "пустая плитка";
        if (t.kind == OPEN) { u64 in = 0; for (int b = a + 1; b < tileCount && tiles[b].depth > t.depth; b++) if (tiles[b].depth == t.depth + 1) { const Rect &o = t.r, &i = tiles[b].r; if (i.x < o.x - .1f || i.y < o.y - .1f || i.x + i.w > o.x + o.w + .1f || i.y + i.h > o.y + o.h + .1f) return "содержимое вылезло из папки"; if (tiles[b].kind == REST ? tiles[b].node != t.inner : nodes[tiles[b].node].parent != t.inner) return "чужое внутри папки"; in += tiles[b].size; } if (!in || in > t.size) return "внутри больше, чем весит папка"; continue; }
        if (find_tile(t.r.x + t.r.w / 2, t.r.y + t.r.h / 2) != a) return "мышь попала не туда"; for (int b = 0; b < a; b++) { const Rect &x = t.r, &y = tiles[b].r; if (tiles[b].kind != OPEN && x.x < y.x + y.w - .1f && y.x < x.x + x.w - .1f && x.y < y.y + y.h - .1f && y.y < x.y + x.h - .1f) return "плитки накрыли друг друга"; }
    }
    std::map<int, vector<int>> kids; for (int a = 0; a < tileCount; a++) if (tiles[a].kind <= SINGLE) kids[nodes[tiles[a].node].parent].push_back(a); for (auto& [p, list] : kids) for (int a : list) for (int b : list) if (tiles[a].size > tiles[b].size * 3 && tiles[a].r.w * tiles[a].r.h < tiles[b].r.w * tiles[b].r.h * .8f) return "большой файл меньше маленького";
    return "";
}
static void maps() {
    group("Плитки: места, размеры, попадание мышью");
    for (int i = 0; i < 240; i++) {
        if (other_part()) continue;
        grow(4000u + (unsigned)i, between(1, i % 10 ? 500 : 9000)); const float w = (float)between(40, 1900), h = (float)between(30, 1050); int root_ = 0; if (i % 3 == 0) { root_ = pick(count); while (!ref[(size_t)root_].dir) root_ = ref[(size_t)root_].parent; }
        const Look look = {i % 2 == 1, between(1, 7), i % 4 == 0 ? (u64)(nodes[root_].size * (pick(300) / 100.0)) : 0, i % 5 == 0 ? nodes[root_].size / (u64)between(2, 30) : 0}; for (int d = 0; d < dirCount; d++) if (!pick(12)) fold[d] = (u8)(pick(2) ? BY_HAND_OPEN : BY_HAND_SHUT); if (i % 7 == 0) { filter_start(parse_filter(">100кб")); while (!filter_step(1 << 20)) {} } for (int n = 1; n < count; n++) if (!pick(60)) nodes[n].mark = PILED;
        layout_tiles(root_, w, h, look); string why = map_faults(root_, w, h, look); if (why.empty() && weight(root_) > 0 && w > 60 && h > 60 && !tileCount) why = "пусто"; for (int a = 0; a < tileCount; a++) if (tiles[a].kind == OPEN && (nodes[tiles[a].node].mark == PILED || fold[nodes[tiles[a].node].kin] & BY_HAND_SHUT)) why = "раскрыта папка, которую закрыли"; filter_off(); ok(why.empty(), "дерево %d, %gx%g: %s", i, w, h, why.c_str());
    }
    group("Плитки: ничего не потеряли");
    for (int i = 0; i < 60; i++) {  // плитки верхнего уровня складываются в весь диск
        if (other_part()) continue;
        grow(5000u + (unsigned)i, between(30, 800)); const Look look = {false, 1 + i % DETAILS, nodes[0].size / 3, nodes[0].size / 9}; layout_tiles(0, 1400, 900, look); u64 top = 0, free_ = 0; double area = 0; for (int a = 0; a < tileCount; a++) { if (tiles[a].kind == FREE) { free_ = tiles[a].size; area = tiles[a].r.w * tiles[a].r.h / (1400. * 900); } else if (!tiles[a].depth) top += tiles[a].size; }
        const double all = (double)(nodes[0].size + look.hidden), lost = all ? 1 - (double)top / all : 0; ok(lost >= 0 && lost < .02, "дерево %d: потеряно %.1f%%", i, lost * 100); ok(!look.free || (free_ == look.free && std::fabs(area - (double)look.free / (all + (double)look.free)) < .03), "дерево %d: свободное место занимает %.3f", i, area);
    }
    group("Плитки: чем выше подробность, тем больше видно");
    for (int i = 0; i < 40; i++) {
        if (other_part()) continue;
        grow(5300u + (unsigned)i, between(600, 3000)); int shown[DETAILS + 1] = {}, files = 0; string list; for (int d = 1; d <= DETAILS; d++) { layout_tiles(0, 1400, 900, {false, d, 0, 0}); for (int a = 0; a < tileCount; a++) shown[d] += tiles[a].kind <= SINGLE; list += std::to_string(shown[d]) + " "; } for (int k = 0; k < count; k++) files += nodes[k].kin < 0; ok(shown[1] <= shown[3] && shown[3] * 1.3 < shown[5] && shown[5] * 1.1 < shown[7], "дерево %d, файлов %d, по ступеням %s", i, files, list.c_str());
    }
    { add_node(-1, "D:\\", 0, true, 0); for (int i = 0; i < 20000; i++) add_node(0, ("IMG " + std::to_string(i) + ".jpg").c_str(), i < 3300 ? 9000000 : 90, false, 1); finish_tree(); for (int d = 1; d <= DETAILS; d++) { const Look look = {false, d, 0, 0}; layout_tiles(0, 1900, 1000, look); double area = 0; for (int a = 0; a < tileCount; a++) area += tiles[a].r.w * tiles[a].r.h; const string why = map_faults(0, 1900, 1000, look); ok(why.empty() && tileCount <= MAX_TILES && area > 1900 * 1000 * .8, "3300 одинаковых фото, ступень %d: плиток %d, занято %.2f %s", d, tileCount, area / 1900 / 1000, why.c_str()); } }
    group("Плитки: раскрыть и закрыть рукой");
    for (int i = 0; i < 40; i++) {
        if (other_part()) continue;
        grow(5500u + (unsigned)i, between(40, 500)); const Look look = {false, 1, 0, 0}; layout_tiles(0, 1300, 800, look); int big = -1; for (int a = 0; a < tileCount; a++) if (tiles[a].kind == SHUT && nodes[tiles[a].node].files > 2 && tiles[a].r.w > 200 && tiles[a].r.h > 120 && (big < 0 || tiles[a].size > tiles[big].size)) big = a; if (big < 0) { ok(true, "-"); continue; }
        const int n = tiles[big].node; fold[nodes[n].kin] |= BY_HAND_OPEN; layout_tiles(0, 1300, 800, look); bool open = false; for (int a = 0; a < tileCount; a++) open |= tiles[a].node == n && tiles[a].kind == OPEN; const string why = map_faults(0, 1300, 800, look); fold[nodes[n].kin] = BY_HAND_SHUT; const Look deep = {false, 6, 0, 0}; layout_tiles(0, 1300, 800, deep); bool shut = false; for (int a = 0; a < tileCount; a++) shut |= tiles[a].node == n && tiles[a].kind == SHUT; ok(open && shut && why.empty(), "дерево %d: раскрылась %d, закрылась %d %s", i, open, shut, why.c_str());
    }
    group("Кольца: дуги и попадание мышью"); static u32 px[900 * 700];
    for (int i = 0; i < 90; i++) {
        if (other_part()) continue;
        grow(6000u + (unsigned)i, between(3, 600)); const int w = between(60, 900), h = between(60, 700); draw_rings(px, w, h, 0, i % 2); int miss = 0, seen = 0; for (int n = 1; n < count; n++) { float a0, a1, r0, r1; if (!ring_shape(n, 0, w, h, a0, a1, r0, r1)) continue; if (a1 - a0 < .01f) continue; const float a = (a0 + a1) / 2, r = (r0 + r1) / 2; seen++; miss += find_rings(0, (float)w / 2 + std::sin(a) * r, (float)h / 2 - std::cos(a) * r, w, h) != n || a0 < -.001f || a1 > 2 * PI + .001f; }
        bool solid = true; for (int k = 0; k < w * h; k++) solid &= px[k] >> 24 == 255; ok(!miss && solid && (seen || !nodes[0].size) && find_rings(0, (float)w / 2, (float)h / 2, w, h) == 0 && find_rings(0, 0, 0, w, h) == -1, "дерево %d, %dx%d: мимо %d из %d", i, w, h, miss, seen);
    }
}
// ---------- Рост и советы ----------
static void growth() {
    group("Что выросло"); static Was was[20000];
    for (int i = 0; i < 90; i++) {
        if (other_part()) continue;
        grow(7000u + (unsigned)i * 2 + 1, between(20, 400)); const int n = snapshot(was, 20000); bool sorted = true; for (int k = 1; k < n; k++) sorted &= was[k - 1].key < was[k].key; compare(was, n, 3); const bool quiet = grownCount == 0; const u64 more = (u64)between(20, 3000) << 20; grow(7000u + (unsigned)i * 2 + 1, (int)ref.size(), i * 7, more);
        const int fresh = count - 1; compare(was, n, 3); i64 total = 0; bool chain = grownCount > 0; for (int k = 0; k < grownCount; k++) { total += grown[k].delta; chain &= inside(fresh, grown[k].node); } const bool atRoot = nodes[fresh].parent == 0; ok(sorted && quiet && grownSince == 3 && (atRoot ? grownCount == 0 : chain && total >= (i64)more && total <= (i64)more + (4 << 20)), "дерево %d: папок %d, вышло %lld, а надо %llu", i, grownCount, total, more);
    }
    compare(was, 0, 0); ok(!grownCount && !grownSince, "первая проверка");
    group("Советы не трогают лишнего");
    for (int i = 0; i < 90; i++) {
        if (other_part()) continue;
        dice.seed(8000u + (unsigned)i); const int c = add_node(-1, "C:\\", 0, true, 0); static const char* const D[] = {"Windows", "Program Files", "Users", "Temp", "Проекты", "ProgramData", "Downloads"}; vector<int> dirs = {c}; for (const char* d : D) dirs.push_back(add_node(c, d, 0, true, 0)); const int me = add_node(dirs[3], "me", 0, true, 0); dirs.push_back(me);
        static const char* const DEEP[] = {"AppData", "Local", "Temp", "Downloads", "Загрузки", "node_modules", "User Data", "Cache", "DXCache", "CrashDumps", "npm-cache", ".ssh", "System32", "Desktop", "x"}; for (int k = 0; k < 160; k++) dirs.push_back(add_node(dirs[(size_t)pick((int)dirs.size())], DEEP[pick(15)], 0, true, 0)); static const char* const F[] = {"a.exe", "b.dmp", "c.mkv", "d.iso", "e.tmp", "package.json", "f.sys", "ntuser.dat", "g.zip"}; for (int k = 0; k < 500; k++) add_node(dirs[(size_t)pick((int)dirs.size())], F[pick(9)], (u64)pick(900) << 20, false, os::today() - pick(900));
        finish_tree(); find_advice(); string why; std::set<int> all; for (int a = 0; a < adviceCount; a++) { u64 s = 0, last = ~0ull; for (int k = 0; k < advice[a].count; k++) { const int n = adviceNodes[advice[a].first + k]; const string p = path_text(n); if (protected_path(p.c_str())) why = "защищённое: " + p; if (!all.insert(n).second) why = "дважды одно и то же"; s += nodes[n].size; if (nodes[n].size > last) why = "порядок"; last = nodes[n].size;
            const int old = os::today() - nodes[n].day; const string title = advice[a].title; if (title == "Временные файлы" && old <= 3) why = "свежий временный файл"; if (title == "Старые установщики" && old <= 30) why = "свежий установщик"; if (title == "Большие и давно забытые" && (old <= 365 || nodes[n].size < 500ull << 20)) why = "не такой уж забытый"; if (title == "Забытые node_modules" && old <= 60) why = "живой проект"; } if (s != advice[a].size) why = "сумма"; }
        for (int n : all) for (int p = nodes[n].parent; p >= 0; p = nodes[p].parent) if (all.count(p)) why = "папка и её содержимое в двух советах"; ok(why.empty(), "диск %d: %s", i, why.c_str());
    }
    {  // советы на понятном примере
        const int c = dir(-1, "C:\\"), users = dir(c, "Users"), me = dir(users, "me"), app = dir(me, "AppData"), local = dir(app, "Local"), temp = dir(local, "Temp"), chrome = dir(dir(dir(dir(local, "Google"), "Chrome"), "User Data"), "Default"), cache = dir(chrome, "Cache"), loads = dir(me, "Downloads"), work = dir(c, "Проект"), mods = dir(work, "node_modules"), win_ = dir(c, "Windows"), wtemp = dir(win_, "Temp"), sys = dir(win_, "System32");
        put(temp, "старый.tmp", 50, 10); put(temp, "свежий.tmp", 60, 1); put(cache, "data", 300, 1); put(chrome, "History", 20, 1); put(loads, "setup.exe", 90, 200); put(loads, "новый.exe", 90, 2); put(loads, "отпуск.mp4", 700, 30); put(work, "package.json", 1, 200); put(mods, "a.js", 400, 200); put(wtemp, "w.tmp", 30, 9); put(sys, "ntoskrnl.exe", 900, 800); put(c, "старьё.mkv", 2000, 900); put(c, "pagefile.sys", 9000, 900);
        finish_tree(); find_advice(); std::map<string, std::set<string>> got; for (int a = 0; a < adviceCount; a++) for (int k = 0; k < advice[a].count; k++) got[advice[a].title].insert(name_of(adviceNodes[advice[a].first + k]));
        const std::map<string, std::set<string>> want = {{"Временные файлы", {"старый.tmp", "w.tmp"}}, {"Кэш браузеров", {"Cache"}}, {"Старые установщики", {"setup.exe"}}, {"Забытые node_modules", {"node_modules"}}, {"Большие и давно забытые", {"старьё.mkv"}}}; for (auto& [t, s] : want) { string list; for (const string& n : got[t]) list += n + " "; ok(got[t] == s, "%s: %s", t.c_str(), list.c_str()); } ok(got.size() == want.size(), "советов %zu", got.size()); ok(about(by_name("Windows")) && about(by_name("node_modules")) && !about(by_name("Проект")) && !about(0), "что это такое");
    }
}
// ---------- Глубина и размах ----------
static DWORD WINAPI dive(void*) {  // стек как у потоков программы, 1 МБ
    int at = add_node(-1, "D:\\", 0, true, 0); for (int i = 0; i < 20000; i++) { const int up = at; at = add_node(up, i % 3 ? "a" : "папка", 0, true, 0); if (at < 0) break; if (i % 7 == 0) add_node(up, "сосед.mkv", 600ull << 20, false, os::today() - 500); } const int leaf = add_node(at, "дно.mkv", 900ull << 20, false, os::today() - 800);
    ok(leaf > 20000, "вложенность построилась"); finish_tree(); { Sums s; for (int i = 0; i < count; i++) if (nodes[i].kin < 0) { s.size += nodes[i].size; s.files++; } ok(nodes[0].size == s.size && nodes[0].files == s.files, "суммы на глубине 20 000"); } find_advice(); ok(adviceCount >= 0, "советы"); layout_tiles(0, 1400, 900, {false, 7, 0, 0}); ok(map_faults(0, 1400, 900, {false, 7, 0, 0}).empty() && tileCount > 0, "карта"); layout_tiles(at, 1400, 900, {false, 7, 0, 0}); ok(tileCount == 1, "карта самого дна");
    for (int d = 0; d < dirCount; d++) fold[d] = BY_HAND_OPEN | IN_LIST; layout_tiles(0, 1400, 900, {false, 7, 0, 0}); ok(map_faults(0, 1400, 900, {false, 7, 0, 0}).empty(), "карта, где всё раскрыто"); build_lines(0, BY_NAME, false); ok(lineCount > 200, "список, где всё раскрыто"); static u32 px[400 * 400]; draw_rings(px, 400, 400, 0, false); int out[40]; ok(heaviest(0, out, 40) == 40 && out[0] == leaf, "самые тяжёлые"); static Was was[2000]; const int n = snapshot(was, 2000); compare(was, n, 1); ok(!grownCount, "рост"); filter_start(parse_filter("дно")); while (!filter_step(4000)) {} ok(weight(0) == 900ull << 20, "фильтр"); filter_off(); Path p; ok(!path_of(leaf, p) && !p.n, "путь не поместился"); nodes[leaf].mark = GONE; detach_gone(&leaf, 1); ok(nodes[0].files == 20000 / 7 + 1, "удаление на дне"); return 0;
}
static double spent(const std::function<void()>& run) { LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); double best = 1e9; for (int i = 0; i < 3; i++) { QueryPerformanceCounter(&a); run(); QueryPerformanceCounter(&b); best = std::min(best, (double)(b.QuadPart - a.QuadPart) * 1000 / (double)f.QuadPart); } return best; }
static void big() {
    group("Глубокая вложенность"); { const HANDLE h = CreateThread(nullptr, 1 << 20, dive, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); WaitForSingleObject(h, INFINITE); CloseHandle(h); }
    group("Быстродействие: миллион с лишним файлов");  // пределы с большим запасом, точные числа печатаются ниже
    dice.seed(5); add_node(-1, "D:\\", 0, true, 0); vector<int> dirs = {0}; for (int i = 1; i < 1200000; i++) { const int p = i % 9 ? dirs[dirs.size() - 1 - (size_t)pick(std::min(200, (int)dirs.size()))] : dirs[(size_t)pick((int)dirs.size())]; const bool d = i % 6 == 0; char name[40]; snprintf(name, 40, "%s %d%s", d ? "папка" : "file", i, d ? "" : EXT[pick(11)]); const int n = add_node(p, name, d ? 0 : (u64)std::pow(2, pick(260) / 10.0), d, d ? 0 : os::today() - pick(1500)); if (d) dirs.push_back(n); } const int crowd = add_node(0, "толпа", 0, true, 0); for (int i = 0; i < 60000; i++) add_node(crowd, ("IMG_" + std::to_string(i) + ".jpg").c_str(), 3000000 + (u64)pick(4000000), false, os::today() - pick(900));
    const auto limit = [](const char* what, double most, const std::function<void()>& run) { const double ms = spent(run); printf("  %-34s %7.1f мс, предел %g\n", what, ms, most); ok(ms <= most, "%s: %.1f мс вместо %g", what, ms, most); };
    limit("пересчёт всех сумм", 900, [] { finish_tree(); }); limit("карта диска", 120, [] { layout_tiles(0, 1400, 900, {false, 3, 0, 0}); }); limit("карта папки с 60 000 фото", 120, [&] { layout_tiles(crowd, 1400, 900, {false, 3, 0, 0}); }); static u32 px[700 * 700]; limit("кольца", 250, [] { draw_rings(px, 700, 700, 0, false); }); static int out[40]; limit("самые тяжёлые файлы", 60, [] { heaviest(0, out, 40); }); limit("список из 60 000 строк", 500, [&] { build_lines(crowd, BY_NAME, false); }); limit("советы", 2500, [] { find_advice(); });
    const Filter f = parse_filter("*.mp4 >1мб"); filter_start(f); double worst = 0; LARGE_INTEGER q, a, b; QueryPerformanceFrequency(&q); for (bool done = false; !done;) { QueryPerformanceCounter(&a); done = filter_step(60000); QueryPerformanceCounter(&b); worst = std::max(worst, (double)(b.QuadPart - a.QuadPart) * 1000 / (double)q.QuadPart); } printf("  самый долгий кусочек фильтра %.1f мс\n", worst); ok(worst < 250, "фильтр замирает на %.1f мс", worst); filter_off();
}
int wmain(int argc, wchar_t** argv) {
    start_tests(); if (argc > 2) { myPart = _wtoi(argv[1]); allParts = std::max(1, _wtoi(argv[2])); } const ULONGLONG t0 = GetTickCount64();
    if (!myPart) { numbers(); types(); letters(); words(); guard(); } trees(); lists(); filters(); maps(); growth(); if (myPart == allParts - 1) big();
    printf("деревья, часть %d: %.1f с\n", myPart, (double)(GetTickCount64() - t0) / 1000); return finish_tests();
}
