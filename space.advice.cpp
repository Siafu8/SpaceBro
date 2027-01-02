// Советы, защита системных папок и рост. Здесь решается, что можно предложить удалить, поэтому правила простые и проверяются тестами.
#include "space.h"

// ---------- Что нельзя трогать ----------
enum Why { WINDOWS, PROGRAMS, PERSONAL, SECRETS };
static const char* const WHY[] = {"Это нужно Windows, такое не трогаю", "Программы убирают через «Приложения» в Windows, иначе останутся хвосты", "Это твоя основная папка. Убрать можно то, что внутри", "Тут лежат ключи и пароли, такое не трогаю"};
// Путь без буквы диска. * это любая папка, ~ в конце значит «имя начинается так». deep: вместе со всем, что внутри.
// Папка, в которой лежит защищённое, защищена и сама: удалить её значит удалить и его.
// hand: сами сюда не лезем, но человек может убрать то, что внутри, своими руками, например хвост удалённой программы.
static const struct { const char* path; bool deep, system; Why why; bool hand = false; } GUARD[] = {
    {"windows\\temp", false, false, WINDOWS}, {"windows", true, false, WINDOWS}, {"program files", true, true, PROGRAMS, true}, {"program files (x86)", true, true, PROGRAMS, true}, {"program files", false, false, PROGRAMS}, {"program files (x86)", false, false, PROGRAMS},
    {"program files\\common files", true, true, PROGRAMS}, {"program files\\windows~", true, true, WINDOWS}, {"program files\\modifiablewindowsapps", true, true, PROGRAMS}, {"program files\\internet explorer", true, true, WINDOWS}, {"program files\\reference assemblies", true, true, WINDOWS}, {"program files\\msbuild", true, true, WINDOWS}, {"program files\\uninstall information", true, true, WINDOWS}, {"program files\\microsoft update health tools", true, true, WINDOWS}, {"program files\\ruxim", true, true, WINDOWS}, {"program files\\desktop.ini", true, true, WINDOWS}, {"program files\\microsoft", false, true, WINDOWS}, {"program files\\microsoft\\edge~", true, true, WINDOWS}, {"program files\\microsoft\\temp", true, true, WINDOWS}, {"program files (x86)\\common files", true, true, PROGRAMS}, {"program files (x86)\\windows~", true, true, WINDOWS}, {"program files (x86)\\modifiablewindowsapps", true, true, PROGRAMS}, {"program files (x86)\\internet explorer", true, true, WINDOWS}, {"program files (x86)\\reference assemblies", true, true, WINDOWS}, {"program files (x86)\\msbuild", true, true, WINDOWS}, {"program files (x86)\\uninstall information", true, true, WINDOWS}, {"program files (x86)\\microsoft update health tools", true, true, WINDOWS}, {"program files (x86)\\ruxim", true, true, WINDOWS}, {"program files (x86)\\desktop.ini", true, true, WINDOWS}, {"program files (x86)\\microsoft", false, true, WINDOWS}, {"program files (x86)\\microsoft\\edge~", true, true, WINDOWS}, {"program files (x86)\\microsoft\\temp", true, true, WINDOWS},
    {"programdata", true, true, WINDOWS, true}, {"programdata", false, true, WINDOWS}, {"programdata\\microsoft", true, true, WINDOWS}, {"programdata\\package cache", true, true, PROGRAMS}, {"programdata\\packages", true, true, PROGRAMS}, {"programdata\\windows~", true, true, WINDOWS}, {"programdata\\ssh", true, true, SECRETS}, {"programdata\\usoprivate", true, true, WINDOWS}, {"programdata\\usoshared", true, true, WINDOWS}, {"programdata\\regid~", true, true, WINDOWS}, {"programdata\\softwaredistribution", true, true, WINDOWS}, {"programdata\\ntuser~", true, true, WINDOWS}, {"programdata\\application data", true, true, WINDOWS}, {"programdata\\desktop", true, true, WINDOWS}, {"programdata\\documents", true, true, WINDOWS}, {"programdata\\start menu", true, true, WINDOWS}, {"programdata\\templates", true, true, WINDOWS},
    {"system volume information", true, false, WINDOWS}, {"recovery", true, false, WINDOWS}, {"boot", true, false, WINDOWS}, {"efi", true, false, WINDOWS}, {"perflogs", true, false, WINDOWS}, {"$recycle.bin", true, false, WINDOWS}, {"documents and settings", true, false, WINDOWS}, {"config.msi", true, false, WINDOWS}, {"msocache", true, false, WINDOWS},
    {"$windows.~bt", true, false, WINDOWS}, {"$windows.~ws", true, false, WINDOWS}, {"$winreagent", true, false, WINDOWS}, {"$sysreset", true, false, WINDOWS}, {"windowsapps", true, false, PROGRAMS}, {"wpsystem", true, false, PROGRAMS}, {"wudownloadcache", true, false, WINDOWS},
    {"pagefile.sys", true, false, WINDOWS}, {"hiberfil.sys", true, false, WINDOWS}, {"swapfile.sys", true, false, WINDOWS}, {"bootmgr", true, false, WINDOWS}, {"bootnxt", true, false, WINDOWS}, {"dumpstack.log~", true, false, WINDOWS},
    {"users", false, true, PERSONAL}, {"users\\*", false, true, PERSONAL}, {"users\\*\\appdata\\local", false, true, PERSONAL}, {"users\\*\\appdata\\locallow", false, true, PERSONAL}, {"users\\*\\appdata\\roaming", false, true, PERSONAL}, {"users\\*\\appdata\\local\\temp", false, true, PERSONAL},
    {"users\\*\\desktop", false, true, PERSONAL}, {"users\\*\\documents", false, true, PERSONAL}, {"users\\*\\downloads", false, true, PERSONAL}, {"users\\*\\pictures", false, true, PERSONAL}, {"users\\*\\videos", false, true, PERSONAL}, {"users\\*\\music", false, true, PERSONAL}, {"users\\*\\onedrive~", false, true, PERSONAL}, {"users\\*\\.codex", false, true, PERSONAL}, {"users\\*\\.claude", false, true, PERSONAL},
    {"users\\*\\.ssh", true, true, SECRETS}, {"users\\*\\.gnupg", true, true, SECRETS}, {"users\\*\\.aws", true, true, SECRETS}, {"users\\*\\.kube", true, true, SECRETS}, {"users\\*\\ntuser~", false, true, WINDOWS}, {"users\\*\\appdata\\local\\packages", true, true, PROGRAMS}, {"users\\*\\appdata\\local\\microsoft\\windowsapps", true, true, PROGRAMS},
    {"users\\*\\appdata\\local\\microsoft\\windows", true, true, WINDOWS}, {"users\\*\\appdata\\local\\microsoft\\credentials", true, true, SECRETS}, {"users\\*\\appdata\\local\\microsoft\\vault", true, true, SECRETS}, {"users\\*\\appdata\\local\\microsoft\\protect", true, true, SECRETS}, {"users\\*\\appdata\\local\\microsoft\\tokenbroker", true, true, SECRETS},
    {"users\\*\\appdata\\roaming\\microsoft\\windows", true, true, WINDOWS}, {"users\\*\\appdata\\roaming\\microsoft\\credentials", true, true, SECRETS}, {"users\\*\\appdata\\roaming\\microsoft\\vault", true, true, SECRETS}, {"users\\*\\appdata\\roaming\\microsoft\\protect", true, true, SECRETS}, {"users\\*\\appdata\\roaming\\microsoft\\crypto", true, true, SECRETS}, {"users\\*\\appdata\\roaming\\microsoft\\systemcertificates", true, true, SECRETS},
};
static bool step_fits(const char* a, int an, const char* b, int bn) {
    if (bn == 1 && b[0] == '*') return true;
    const bool start = b[bn - 1] == '~'; if (start) bn--;
    if (start ? an < bn : an != bn) return false;
    for (int i = 0; i < bn; i++) if (a[i] != b[i]) return false;
    return true;
}
const char* protection(const char* full, bool byHand) {
    static const char* const ODD = "Не могу прочитать этот путь, поэтому не трогаю";
    Path low; { char raw[6100]; if (len(full) > 6000) return T(ODD); lower(full, raw, sizeof raw); low = Path(raw); } for (int i = 0; i < low.n; i++) if (low.s[i] == '/') low.s[i] = '\\';
    if (low.n < 2 || low.s[1] != ':' || low.s[0] < 'a' || low.s[0] > 'z') return T("Удаляю только с дисков этого компьютера");  // сеть и непонятное
    if (low.s[2] && low.s[2] != '\\') return T(ODD);
    // C:\\Windows, C:\.\Windows и «Windows.» для системы одно и то же.
    Path path; int depth = 0;
    for (int i = 2; low.s[i];) {
        while (low.s[i] == '\\') i++;
        int from = i; while (low.s[i] && low.s[i] != '\\') i++;
        int end = i; if (end - from == 2 && low.s[from] == '.' && low.s[from + 1] == '.') return T(ODD);
        while (end > from && (low.s[end - 1] == '.' || low.s[end - 1] == ' ')) end--;
        for (int k = from; k < end; k++) if (low.s[k] == ':' || low.s[k] == '*' || low.s[k] == '?') return T(ODD);  // потоки NTFS и маски
        if (end == from) continue;
        if (depth++) path.add('\\');
        for (; from < end; from++) path.add(low.s[from]);
    }
    if (!depth) return T("Это целый диск");
    const bool system = low.s[0] == os::system_drive(); bool inTemp = false;
    for (auto& g : GUARD) {
        if (g.system && !system) continue;
        const char *p = path.s, *q = g.path; bool match = true;
        while (*p && *q) { int n = 0, m = 0; while (p[n] && p[n] != '\\') n++; while (q[m] && q[m] != '\\') m++; if (!step_fits(p, n, q, m)) { match = false; break; } p += n; q += m; if (*p) p++; if (*q) q++; }
        if (!match) continue;
        if (&g == GUARD) { if (*p) inTemp = true; else return T(WHY[g.why]); continue; }  // внутри Windows\Temp чистить можно
        if (byHand && g.hand && *p) continue;
        if (!*p || (g.deep && !(inTemp && &g == GUARD + 1))) return T(WHY[!*p && *q ? PERSONAL : g.why]);
    }
    return nullptr;
}

static bool ends(const char* s, const char* with) { const int a = len(s), b = len(with); if (a < b) return false; for (int i = 0; i < b; i++) if (s[a - b + i] != with[i]) return false; return true; }
static bool holds(const char* low, const char* part) { for (; *low; low++) { int i = 0; while (part[i] && low[i] == part[i]) i++; if (!part[i]) return true; } return false; }

// ---------- Личное или чужое ----------
// Одинаковые файлы внутри программы, игры или проекта лежат не зря: убери «лишний», и она сломается. Поэтому копии и забытое ищу только среди личных файлов. Сомневаюсь, значит не предлагаю.
enum : u8 { UNSEEN, MINE, THEIRS };
static bool listed(const char* s, const char* list) { while (*list) { int i = 0; while (s[i] && s[i] == list[i]) i++; if (!s[i] && (!list[i] || list[i] == '|')) return true; while (*list && *list != '|') list++; if (*list) list++; } return false; }
static const char* ending(const char* low) { const char* dot = nullptr; for (const char* p = low; *p; p++) if (*p == '.') dot = p; return dot && dot != low ? dot + 1 : ""; }
// Сюда складывают всё подряд, поэтому по содержимому этих папок ничего не решаю.
static const char SHELF[] = "downloads|desktop|documents|pictures|videos|music|temp|tmp|telegram desktop|onedrive|dropbox|google drive|загрузки|завантаження|рабочий стол|робочий стіл|документы|документи|изображения|зображення|видео|відео|музыка|музика|фото";
static const char THEIR_FOLDER[] = "appdata|application data|programdata|program files|program files (x86)|windows|windows.old|msocache|perflogs|node_modules|site-packages|dist-packages|vendor|venv|dist|bin|obj|lib|libs|include|src|assets|resources|plugins|packages|dependencies|runtime|runtimes|locales|cache|caches|steam|steamapps|steamlibrary|xboxgames|epic games|gog games|riot games|battle.net|ea games|origin games|ubisoft game launcher|rockstar games|electronic arts|my games|games|игры|ігри|adobe|autodesk|corel|arduino|matlab|overwolf|powershell|windowspowershell";
static const char THEIR_CHILD[] = ".git|.svn|.hg|.idea|.vs|.vscode|.obsidian|.venv|venv|node_modules|__pycache__|site-packages|projectsettings|steamapps";
static const char THEIR_FILE[] = "package.json|project.godot|cargo.toml|go.mod|pyproject.toml|requirements.txt|pipfile|cmakelists.txt|makefile|dockerfile|platformio.ini|pom.xml|composer.json|gemfile|index.html|manifest.json|autorun.inf|steam_appid.txt|draft_content.json|draft_info.json|.gitignore|.gitattributes";
static const char THEIR_ENDING[] = "dll|ocx|sys|pyd|so|dylib|node|jar|asar|pak|pck|vpk|bsa|ba2|ucas|utoc|rpf|forge|assets|bundle|unity3d|wad|class|pdb|drv|cpl|py|pyw|js|mjs|cjs|jsx|tsx|vue|svelte|css|scss|less|php|rb|go|rs|c|cc|cpp|cxx|h|hpp|cs|vb|java|kt|swift|lua|gd|sh|ps1|bat|cmd|sql|dart|asm|ino|ipynb|gradle|cmake|sln|csproj|vcxproj|uproject|unity|xcodeproj|code-workspace|prproj|aep|aet|mogrt|veg|drp|kdenlive|mlt|flp|als|rpp|cpr|ptx|camproj|tscproj|wfp|blend|max|c4d|ma|mb|hip|ztl|spp|indd|idml|xd|tex|sldasm|iam|vbox|vmx|vmcx";
static const char STUFF[] = "ini|cfg|conf|config|json|xml|dat|data|bin|db|manifest|toml|yaml|yml|html|htm|chm|lng|lang|log|res";
static bool their_name(const char* low) { return low[0] == '.' || low[0] == '$' || (low[0] == '_' && low[1] == '_') || ends(low, "_data") || listed(low, THEIR_FOLDER); }
struct Clues {  // что видно внутри папки
    bool sure = false, exe = false, stuff = false;
    void see(const char* name, bool dir) {
        char low[1100]; lower(name, low, sizeof low);
        if (dir) { sure |= listed(low, THEIR_CHILD) || ends(low, "_data"); stuff = true; return; }
        if (same(low, "desktop.ini") || same(low, "thumbs.db")) return;
        const char* e = ending(low); sure |= listed(low, THEIR_FILE) || (*e && listed(e, THEIR_ENDING)) || (same(e, "exe") && holds(low, "unins"));
        exe |= same(e, "exe") && !holds(low, "setup") && !holds(low, "install") && !holds(low, "установ") && !holds(low, "встанов"); stuff |= *e && listed(e, STUFF);
    }
    bool theirs() const { return sure || (exe && stuff); }
};
static void see_clue(void* to, const char* name, bool dir) { ((Clues*)to)->see(name, dir); }
// low это путь или его начало строчными буквами: «d:», «c:\\users\\вася», «d:\\загрузки»
static bool shelf(const char* low) {
    int parts = 0; const char* last = low; for (const char* p = low; *p; p++) if (*p == '\\' && p[1]) { parts++; last = p + 1; }
    return !parts || listed(last, SHELF) || (low[0] && low[1] == ':' && parts < 3 && holds(low + 2, "\\users") && low[2] == '\\' && low[3] == 'u' && (!low[8] || low[8] == '\\'));
}
static bool above_is_theirs(const char* root) {  // проверяют одну папку, а она сама может лежать внутри игры
    char low[6100]; lower(root, low, sizeof low); const int n = len(low);
    for (int i = 3; i <= n; i++) {
        if (low[i] && low[i] != '\\') continue;
        const char was = low[i]; low[i] = 0; const char* name = low; for (const char* p = low; *p; p++) if (*p == '\\') name = p + 1;
        if (*name && their_name(name)) return true;
        if (was && !shelf(low)) { Clues c; Path part; for (int k = 0; k < i; k++) part.add(root[k]); os::peek(part.s, see_clue, &c); if (c.theirs()) return true; }
        low[i] = was; if (!was) break;
    }
    return false;
}
static bool theirs(int n) {
    static thread_local Path p; static thread_local char low[6100]; if (!path_of(n, p)) return true;
    lower(p.s, low, sizeof low); char name[1100]; lower(name_of(n), name, sizeof name); const bool root = !n || (!nodes[n].parent && !name_of(0)[0]);
    if (root ? above_is_theirs(p.s) : their_name(name)) return true;
    if (shelf(low)) return false;
    Clues c; for (int k = nodes[n].child; k >= 0 && !c.sure; k = nodes[k].next) if (nodes[k].mark != GONE) c.see(name_of(k), nodes[k].kin >= 0);
    return c.theirs();
}
void judge_afresh() { for (int i = 0; i < dirCount; i++) verdict[i] = UNSEEN; }
bool own_place(int dir) {  // чужая папка делает чужим всё, что внутри
    u8 v = MINE; int at = dir;
    for (; at >= 0; at = nodes[at].parent) { if (const u8 known = verdict[nodes[at].kin]) { v = known; break; } if (!at && !name_of(0)[0]) break; if (theirs(at)) { v = THEIRS; break; } }
    for (int i = dir; i >= 0; i = nodes[i].parent) { if (i == at && verdict[nodes[i].kin]) break; verdict[nodes[i].kin] = v; if (i == at) break; }
    return v == MINE;
}
bool personal(int n) {
    const Node& me = nodes[n]; if (me.kin >= 0 || me.parent < 0) return false;
    char low[1100]; lower(name_of(n), low, sizeof low); const char* e = ending(low);
    const bool kind = me.type == VIDEO || me.type == AUDIO || me.type == IMAGE || me.type == DOC || me.type == ARCHIVE || me.type == MODEL ? !listed(e, "bik|bk2|usm|bank|bnk|wem|fsb|xwm|jar|war|aar|crate|nupkg|whl|egg|gem|vsix|unitypackage|dds|vtf|txd|ytd|ktx|ktx2|cur|ani|vhdx|avhdx|vhd|vmdk|vdi|qcow2|dff|col|ifp|ydr|ydd|yft|mdl|rbxm|rbxl|chm|hlp|ost|pst")
        : me.type == APP && listed(e, "exe|msi|msix|msixbundle|appx|appxbundle|apk|aab|ipa|deb|rpm|appimage");
    return kind && own_place(me.parent);
}

// ---------- «Что это такое» ----------
const char* about(int n) {
    static const struct { const char* name; const char* text; } KNOWN[] = {
        {"pagefile.sys", "Файл подкачки: Windows складывает сюда то, что не влезло в память"}, {"hiberfil.sys", "Нужен для сна и быстрого запуска, размер держит Windows"}, {"swapfile.sys", "Подкачка для приложений из Магазина"}, {"system volume information", "Точки восстановления Windows"}, {"$recycle.bin", "Корзина. Пока её не очистить, место не освободится"},
        {"winsxs", "Запас частей Windows для обновлений. Чистит его только сама Windows"}, {"installer", "Установщики программ. Без них не выйдет удалить или обновить программу"}, {"softwaredistribution", "Загруженные обновления Windows"}, {"windows.old", "Прошлая версия Windows. Убирается в «Параметрах», раздел «Память»"}, {"system32", "Сердце Windows"}, {"windows", "Сама Windows"},
        {"program files", "Установленные программы. Убирать через «Приложения»"}, {"program files (x86)", "Установленные программы. Убирать через «Приложения»"}, {"programdata", "Общие данные программ"}, {"appdata", "Настройки и данные твоих программ"}, {"packages", "Приложения из Магазина и их данные"}, {"temp", "Временные файлы. Старые обычно никому не нужны"},
        {"node_modules", "Пакеты проекта. Вернутся командой npm install"}, {".gradle", "Кэш сборщика Gradle, скачается снова"}, {".nuget", "Пакеты для .NET, скачаются снова"}, {".cargo", "Пакеты Rust"}, {".rustup", "Сам Rust"}, {".m2", "Пакеты Maven, скачаются снова"}, {"npm-cache", "Кэш npm, скачается снова"}, {"pip", "Кэш пакетов Python"}, {".git", "История проекта. Без неё останутся только файлы"}, {"steamapps", "Игры Steam. Удалять лучше в самом Steam"},
        {"dxcache", "Кэш видеокарты, соберётся заново"}, {"crashdumps", "Снимки памяти после вылетов"}, {"ext4.vhdx", "Диск Linux внутри Windows"}, {"user data", "Профиль браузера: вкладки, пароли, кэш"}, {"cache", "Кэш, программа соберёт его заново"}, {"tdata", "Данные Telegram: переписка и файлы"}, {".android", "Инструменты и эмуляторы Android"},
    };
    if (n <= 0) return nullptr;
    static int last = -1; static const char* text; static Str<300> told;  // папка программы: стоит ли она ещё на компьютере
    if (last != n || !n) { last = n; text = nullptr; Path p; Label name; const int up = nodes[n].parent; if (nodes[n].kin >= 0 && up > 0 && path_of(n, p) && risky_path(p.s) && path_of(up, p) && !risky_path(p.s)) { path_of(n, p); if (os::installed(p.s, name)) { told = Str<300>(T("Установленная программа")).add(": ").add(name.s); text = told.s; } else text = T("В списке установленных программ её не нашёл. Похоже на хвост, но лучше проверь"); } }
    if (text) return text;
    char low[300]; lower(name_of(n), low, sizeof low); for (auto& k : KNOWN) if (same(low, k.name)) return T(k.text);
    return nullptr;
}

// ---------- Советы ----------
Advice advice[12]; int adviceCount; int adviceNodes[24000];
enum { TEMP, BROWSER, SHADERS, DUMPS, DEVCACHE, TEMP_ROOT, MODULES, SETUPS, OLD_BIG, RULES };
static const struct { const char* title; const char* why; bool safe; } RULE[RULES] = {
    {"Временные файлы", "Программы создают их на время и часто забывают убрать. Беру только старше трёх дней.", true},
    {"Кэш браузеров", "Картинки и части сайтов. Первый заход на сайты станет чуть дольше, пароли и вкладки останутся.", true},
    {"Кэш видеокарты", "Подготовленные эффекты игр. Игры соберут их заново при запуске.", true},
    {"Следы сбоев", "Снимки памяти после вылетов. Нужны, только если ты отправляешь их разработчикам.", true},
    {"Кэш для разработки", "Скачанные пакеты npm, pip, Gradle и NuGet. Скачаются снова, когда понадобятся.", true},
    {"Папка Temp на диске", "Её создала не Windows, а ты или программа, поэтому сначала глянь, что внутри.", false},
    {"Забытые node_modules", "Проекты, которые ты не трогаешь больше двух месяцев. Вернутся командой npm install.", false},
    {"Старые установщики", "Файлы из загрузок старше месяца: программы, образы, архивы.", false},
    {"Большие и давно забытые", "Файлы от 500 МБ, которые не менялись больше года.", false},
};
static const int PER_RULE = 2600;
static int found[RULES][PER_RULE], foundCount[RULES];
static void keep(int rule, int n) {  // внутри совета самые большие сверху, при нехватке места выпадают самые мелкие
    int& k = foundCount[rule]; int* list = found[rule]; const u64 size = nodes[n].size; if (!size || (k == PER_RULE && nodes[list[k - 1]].size >= size)) return;
    int lo = 0, hi = k; while (lo < hi) { const int mid = (lo + hi) / 2; if (nodes[list[mid]].size >= size) lo = mid + 1; else hi = mid; }
    if (k < PER_RULE) k++;
    for (int i = k - 1; i > lo; i--) list[i] = list[i - 1];
    list[lo] = n;
}
static bool child_named(int dir, const char* name) { for (int c = nodes[dir].child; c >= 0; c = nodes[c].next) if (same(name_of(c), name)) return true; return false; }
// Какая это папка: номер правила, -1 обычная, -2 внутрь не заходить.
static int match_folder(int n, const char* low, const char* name) {
    static const char* const CACHE[] = {"cache", "code cache", "gpucache", "cachestorage", "media cache"}; for (const char* c : CACHE) if (same(name, c) && (holds(low, "\\user data\\") || holds(low, "\\firefox\\profiles\\") || holds(low, "\\yandexbrowser\\") || holds(low, "\\opera software\\"))) return BROWSER;
    if (same(name, "cache2") && holds(low, "\\firefox\\")) return BROWSER;
    static const char* const GPU[] = {"dxcache", "glcache", "d3dscache", "shadercache", "vkcache"}; for (const char* c : GPU) if (same(name, c)) return SHADERS;
    if (same(name, "crashdumps") || (same(name, "minidump") && !holds(low, "\\windows\\"))) return DUMPS;
    if (same(name, "npm-cache") || same(name, "_cacache") || ends(low, "\\.gradle\\caches") || ends(low, "\\.nuget\\packages") || ends(low, "\\pip\\cache")) return DEVCACHE;
    if (same(name, "node_modules")) {  // только у своего проекта: у расширений редактора и программ такие папки рабочие
        const int project = nodes[n].parent; if (holds(low, "\\appdata\\") || holds(low, "\\program files") || holds(low, "\\.") || project < 0 || !child_named(project, "package.json")) return -2;
        return os::today() - nodes[n].day > 60 && (!project || own_place(nodes[project].parent)) ? MODULES : -2;
    }
    return -1;
}
static void try_keep(int rule, int n) { Path p; if (path_of(n, p) && !protected_path(p.s)) keep(rule, n); }
// Обход без рекурсии: вложенность папок на диске бывает такой, что стека не хватит.
static int walk(int root, int at) { if (nodes[at].child >= 0) return nodes[at].child; while (at != root && nodes[at].next < 0) at = nodes[at].parent; return at == root ? -1 : nodes[at].next; }
static int skip(int root, int at) { while (at != root && nodes[at].next < 0) at = nodes[at].parent; return at == root ? -1 : nodes[at].next; }
void find_advice() {
    for (int& c : foundCount) c = 0;
    judge_afresh();
    Path path; char low[6100]; const int today = os::today();
    for (int n = count ? 0 : -1, loads = -1; n >= 0;) {
        const Node& me = nodes[n];
        if (me.kin < 0) {  // файл
            if (loads >= 0 && !inside(n, loads)) loads = -1;
            const int old = today - me.day; const bool setup = loads >= 0 && old > 30 && me.size > 5 << 20, dump = me.size > 1 << 20, big = me.size >= 500ull << 20 && old > 365 && me.type != SYSTEM && me.type != APP;
            if (setup || dump || big) {
                char name[1100]; lower(name_of(n), name, sizeof name);
                if (dump && ends(name, ".dmp")) try_keep(DUMPS, n);
                else if (setup && (ends(name, ".exe") || ends(name, ".msi") || ends(name, ".iso") || ends(name, ".zip") || ends(name, ".rar") || ends(name, ".7z"))) { if (own_place(me.parent)) try_keep(SETUPS, n); }
                else if (big && own_place(me.parent)) try_keep(OLD_BIG, n);
            }
            n = walk(0, n); continue;
        }
        if (!me.size || !path_of(n, path)) { n = skip(0, n); continue; }
        lower(path.s, low, sizeof low); char name[1100]; lower(name_of(n), name, sizeof name); const int rule = n ? match_folder(n, low, name) : -1;
        // Папка Temp: берём то, что внутри, и только старое.
        if (rule < 0 && n && same(name, "temp")) {
            const bool own = ends(low, "\\appdata\\local\\temp") || ends(low, "\\windows\\temp"), atRoot = low[1] == ':' && same(low + 2, "\\temp");
            if (own || atRoot) { for (int f = me.child; f >= 0; f = nodes[f].next) if (today - nodes[f].day > 3) try_keep(own ? TEMP : TEMP_ROOT, f); n = skip(0, n); continue; }
        }
        if (rule >= 0) { try_keep(rule, n); n = skip(0, n); continue; }
        if (rule == -2) { n = skip(0, n); continue; }
        if (ends(low, "\\downloads") || ends(low, "\\загрузки") || ends(low, "\\завантаження")) loads = n;
        n = walk(0, n);
    }
    adviceCount = 0; int used = 0;
    for (int r = 0; r < RULES; r++) {
        u64 size = 0; for (int i = 0; i < foundCount[r]; i++) size += nodes[found[r][i]].size;
        if (size < 1 << 20) continue;
        advice[adviceCount++] = {RULE[r].title, RULE[r].why, RULE[r].safe, used, foundCount[r], size};
        for (int i = 0; i < foundCount[r]; i++) adviceNodes[used++] = found[r][i];
    }
}

// ---------- Рост папок ----------
Copies copies[1000]; int copiesCount; int copyNodes[8000];
Grown grown[60]; int grownCount, grownSince;
u64 key_of(int n) { static thread_local Path p; static thread_local char low[6100]; path_of(n, p); lower(p.s, low, sizeof low); u64 h = 14695981039346656037ull; for (const char* c = low; *c; c++) h = (h ^ (u8)*c) * 1099511628211ull; return h; }
static int depth_of(int n) { int d = 0; for (; nodes[n].parent >= 0; n = nodes[n].parent) d++; return d; }
int snapshot(Was* out, int cap) {
    int n = 0;
    for (int d = 0; d < dirCount && n < cap; d++) { const int i = whole[d].node; if (nodes[i].size > 4 << 20 && depth_of(i) <= 7) out[n++] = {key_of(i), nodes[i].size}; }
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
        for (int c = nodes[n].child; c >= 0; c = nodes[c].next) { if (nodes[c].kin < 0 || nodes[c].size <= 4 << 20) continue; const i64 d = change(c); if (d <= 10 << 20) continue; int i = k < 24 ? k++ : 24; if (i == 24) { if (by[23] >= d) continue; i = 23; explained -= by[23]; } for (; i > 0 && by[i - 1] < d; i--) { kids[i] = kids[i - 1]; by[i] = by[i - 1]; } kids[i] = c; by[i] = d; explained += d; }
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
    for (int c = nodes[0].child; c >= 0; c = nodes[c].next) if (nodes[c].kin >= 0 && nodes[c].size > 4 << 20) { const i64 d = change(c); if (!name_of(0)[0] && d == (i64)nodes[c].size) continue; if (d > 10 << 20) blame(c, d, 1); }  // новый диск целиком не «вырос»
}
