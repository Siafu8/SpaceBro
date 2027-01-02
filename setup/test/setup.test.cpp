// Проверки установщика. Реестр, ярлыки и меню идут в отдельный раздел SiafuSetupProbe-<номер> и временную папку, настоящих программ и настроек проверка не касается.
#include "../setup.win.cpp"
#include "../../test/count.h"

HWND window; int lang = RU; const char* const APP_TITLE = "test";
const Product PRODUCT = {"SiafuSetupTest", "3.4", "App.exe", nullptr, "https://example.test", nullptr, {"о программе", "про програму", "about"}, {"Открыть тут", "Відкрити тут", "Open here"}, {}, {}, {}, true, "--hidden", false, "SiafuSetupTest", "SIAFU_TEST_DIR", {}, nullptr, "siafu-old-key", "Uninstall App.exe", "mkv mp4  mk3d"};
typedef std::wstring S; typedef std::map<S, std::string> Tree;
static S base, packer, app; static const wchar_t LIST_[] = L"Software\\RegisteredApplications", OWN_[] = L"Software\\SiafuSetupTest\\Capabilities\\FileAssociations", FILE_[] = L"Software\\Classes\\SiafuSetupTest.File\\shell\\open\\command";

static std::string read_all(const S& p) { std::string out; const HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, 7, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return "<нет>"; LARGE_INTEGER n; GetFileSizeEx(f, &n); out.resize((size_t)n.QuadPart); DWORD got = 0; if (n.QuadPart) ReadFile(f, out.data(), (DWORD)out.size(), &got, nullptr); CloseHandle(f); return out; }
static void write_all(const S& p, const std::string& s) { folders_for(W(p.c_str())); const HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD got = 0; if (f == INVALID_HANDLE_VALUE) { ok(false, "не записал файл проверки"); return; } if (!s.empty()) WriteFile(f, s.data(), (DWORD)s.size(), &got, nullptr); CloseHandle(f); }
static void tree(const S& root, const S& in, Tree& out) { WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((root + L"\\" + in + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do { const S n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) { out[in + n + L"\\"] = ""; tree(root, in + n + L"\\", out); } else out[in + n] = f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ? "<ссылка>" : read_all(root + L"\\" + in + n); } while (FindNextFileW(h, &f)); FindClose(h); }
static Tree tree(const S& root) { Tree t; tree(root, L"", t); return t; }
static std::string noise(size_t n, unsigned s, int kind) { std::string out(n, 0); for (size_t i = 0; i < n; i++) { s = s * 1664525 + 1013904223; out[i] = (char)(kind ? "abcd efgh\n"[s >> 24 & 7] : s >> 24); } return out; }
static bool run(const S& line, DWORD* code = nullptr, DWORD wait = 60000) { S c = line; STARTUPINFOW i = {}; i.cb = sizeof i; PROCESS_INFORMATION p; if (!CreateProcessW(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &i, &p)) return false; const bool done = WaitForSingleObject(p.hProcess, wait) == WAIT_OBJECT_0; DWORD k = 999; GetExitCodeProcess(p.hProcess, &k); if (!done) TerminateProcess(p.hProcess, 1); if (code) *code = k; CloseHandle(p.hThread); CloseHandle(p.hProcess); return done; }
static S pack(const char* name, const Tree& files) {  // настоящий сборщик, заготовкой служит сама программа-пустышка
    const S from = base + L"\\src-" + S(name, name + strlen(name)), to = base + L"\\" + S(name, name + strlen(name)) + L".exe"; for (const auto& f : files) write_all(from + L"\\" + f.first, f.second);
    DWORD code = 1; if (!run(L"\"" + packer + L"\" \"" + app + L"\" \"" + from + L"\" \"" + to + L"\"", &code) || code) ok(false, "сборщик не сработал: %s", name); return to;
}
static void use(const S& file) { static S keep; if (cargo) UnmapViewOfFile(cargo); cargo = nullptr; tail = nullptr; list_ = nullptr; keep = file; work::self = keep.c_str(); work::begin(); }
static work::Stage finish(int limit = 30000) { for (int t = 0; t < limit; t += 10) { const auto s = work::stage(); if (s == work::DONE || s == work::FAILED || s == work::OPEN_APP) return s; Sleep(10); } return work::stage(); }
static work::Plan plan_for(const S& folder) { work::Plan p; p.folder = utf(folder.c_str()); p.lang = UK; return p; }
static work::Stage put(const work::Plan& p) { work::install(p); const auto s = finish(); return s; }
static S value(const wchar_t* key, const wchar_t* name, bool all = false) { W out; read(all, W(key), name, out); return out.s; }
static const S UNINSTALL = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SiafuSetupTest";
static void over() { work::rest(); }

static Tree first() { return {{L"App.exe", read_all(app)}, {L"data\\a.txt", "one"}, {L"data\\глубже\\ї є ґ.txt", noise(5000, 7, 1)}, {L"empty.bin", ""}, {L"gone.txt", "уйдёт с новой версией"}, {L"old\\only.txt", "и папка вместе с ним"}, {L"big.bin", noise(3 << 20, 99, 0) + std::string(5 << 20, 'z')}}; }
static Tree second() { return {{L"App.exe", read_all(app)}, {L"data\\a.txt", "two, новее"}, {L"data\\глубже\\ї є ґ.txt", noise(4000, 8, 1)}, {L"new\\b.txt", "новый"}, {L"empty.bin", ""}}; }
static bool holds(const Tree& have, const Tree& want) { for (const auto& f : want) { const auto it = have.find(f.first); if (it == have.end() || it->second != f.second) return false; } return true; }

static void installing() {
    const S one = pack("one", first()), two = pack("two", second()), at = base + L"\\Программы тут\\SiafuSetupTest"; use(one); CHECK(!work::empty()); CHECK(tail && tail->files == 7); CHECK(work::weight() > (8u << 20));
    work::Found f; work::look(f); CHECK(!f.there); auto p = plan_for(at); p.autostart = true; CHECK(put(p) == work::DONE); CHECK(work::done() == 1); over();
    Tree t = tree(at); CHECK(holds(t, first())); CHECK(t.count(L"setup.list")); CHECK(t.count(L"Uninstall.exe")); CHECK(!t.count(L".siafu-setup\\")); CHECK(t[L"Uninstall.exe"].size() == tail->stub);
    work::look(f); CHECK(f.there && !f.all && f.desktop && f.start && f.menu && f.autostart); CHECK(f.version == Str<40>("3.4")); CHECK(same(W(f.folder.s), at.c_str()));
    const S exe = at + L"\\App.exe"; CHECK(same(leads_to(desk(false)), exe.c_str())); CHECK(same(leads_to(menu_(false)), exe.c_str())); CHECK(value((S(MENUS[0]) + L"SiafuSetupTest\\command").c_str(), L"") == L"\"" + exe + L"\" \"%1\"");
    CHECK(f.kinds && value(LIST_, L"SiafuSetupTest") == L"Software\\SiafuSetupTest\\Capabilities"); for (const wchar_t* k : {L".mkv", L".mp4", L".mk3d"}) { CHECK(value(OWN_, k) == L"SiafuSetupTest.File"); } CHECK(value(FILE_, L"") == L"\"" + exe + L"\" \"%1\"");
    CHECK(value((S(MENUS[2]) + L"SiafuSetupTest\\command").c_str(), L"") == L"\"" + exe + L"\" \"%V\"");
    CHECK(value((S(MENUS[1]) + L"SiafuSetupTest").c_str(), L"") == L"Відкрити тут"); CHECK(value(RUN_KEY, L"SiafuSetupTest") == L"\"" + exe + L"\" --hidden"); CHECK(value(UNINSTALL.c_str(), L"UninstallString") == L"\"" + at + L"\\Uninstall.exe\""); CHECK(read_all(S(own_data()) + L"\\language") == "uk");
    // Обновление: старое уходит, чужое и настройки остаются.
    write_all(at + L"\\data\\мой файл.txt", "не трогать"); write_all(at + L"\\моё\\заметки.txt", "не трогать"); write_all(S(own_data()) + L"\\settings", "мои настройки"); use(two); p.desktop = p.menu = p.autostart = p.kinds = false; CHECK(put(p) == work::DONE); over(); t = tree(at);
    CHECK(holds(t, second())); CHECK(!t.count(L"gone.txt") && !t.count(L"old\\") && !t.count(L"big.bin")); CHECK(t[L"data\\мой файл.txt"] == "не трогать"); CHECK(t[L"моё\\заметки.txt"] == "не трогать"); CHECK(!there(desk(false)) && there(menu_(false))); CHECK(value((S(MENUS[0]) + L"SiafuSetupTest").c_str(), L"").empty()); CHECK(value(RUN_KEY, L"SiafuSetupTest").empty());
    // Один файл заняли: всё возвращается до байта.
    const Tree before = tree(at); use(one); const HANDLE held = CreateFileW((at + L"\\data\\a.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(put(p) == work::FAILED); CHECK(work::note() && strstr(work::note(), "держит")); over(); CloseHandle(held); CHECK(tree(at) == before);
    for (const wchar_t* name : {L"App.exe", L"empty.bin", L"setup.list", L"Uninstall.exe"}) { const HANDLE h = CreateFileW((at + L"\\" + name).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); const bool isApp = !wcscmp(name, L"App.exe"); work::install(p); auto s = finish(); if (isApp && s == work::OPEN_APP) { over(); s = work::FAILED; } CHECK(s == work::FAILED); over(); CloseHandle(h); CHECK(tree(at) == before); }
    CHECK(put(p) == work::DONE); over(); CHECK(holds(tree(at), first()));
    // Удаление: своё уходит, чужое остаётся вместе с папкой.
    work::look(f); work::remove(f, false); CHECK(finish() == work::DONE); CHECK(!work::note()); over(); t = tree(at); CHECK(t.size() == 4); CHECK(t[L"data\\мой файл.txt"] == "не трогать"); CHECK(!there(menu_(false))); CHECK(value(LIST_, L"SiafuSetupTest").empty() && value(OWN_, L".mkv").empty() && value(FILE_, L"").empty()); CHECK(value(UNINSTALL.c_str(), L"DisplayName").empty()); CHECK(read_all(S(own_data()) + L"\\settings") == "мои настройки"); work::look(f); CHECK(!f.there);
    // Для всех: свои разделы и общие ярлыки.
    auto every = plan_for(base + L"\\общая\\SiafuSetupTest"); every.all = true; every.autostart = true; CHECK(put(every) == work::DONE); over(); work::look(f); CHECK(f.there && f.all && f.desktop && f.start && f.menu && f.kinds && f.autostart); CHECK(value(OWN_, L".mp4", true) == L"SiafuSetupTest.File" && value(OWN_, L".mp4").empty()); CHECK(value(UNINSTALL.c_str(), L"DisplayName", true) == L"SiafuSetupTest"); CHECK(value(UNINSTALL.c_str(), L"DisplayName").empty()); work::remove(f, false); CHECK(finish() == work::DONE); over(); CHECK(value(UNINSTALL.c_str(), L"DisplayName", true).empty()); CHECK(!there(desk(true)) && !there(menu_(true)));
    const S clean = base + L"\\чисто\\SiafuSetupTest"; CHECK(put(plan_for(clean)) == work::DONE); over(); work::look(f); work::remove(f, true); CHECK(finish() == work::DONE); over(); CHECK(!there(W(clean.c_str()))); CHECK(!there(own_data()));
}
static void damage() {
    const S one = pack("whole", second()), at = base + L"\\порча\\SiafuSetupTest"; use(one); CHECK(put(plan_for(at)) == work::DONE); over(); const Tree before = tree(at); const std::string good = read_all(one); Trailer t; memcpy(&t, good.data() + good.size() - sizeof t, sizeof t); int caught = 0; unsigned r = 12345;
    const auto attempt = [&](const std::string& bytes, int i) { const S f = base + L"\\bad" + std::to_wstring(i % 2) + L".exe"; if (cargo) UnmapViewOfFile(cargo); cargo = nullptr; write_all(f, bytes); use(f); const auto s = put(plan_for(at)); over(); return s; };
    for (int i = 0; i < 60; i++) {  // любой испорченный байт груза замечен, а прежняя версия цела
        std::string b = good; r = r * 1664525 + 1013904223; const size_t where = (size_t)t.stub + r % (good.size() - (size_t)t.stub); b[where] = (char)(b[where] ^ (1 << (r >> 29))); const bool spare = where >= good.size() - 8 || (where >= t.index + t.indexSize && where < good.size() - sizeof t); const auto s = attempt(b, i); if (s == work::FAILED) caught++; else ok(spare, "порча в байте %zu не замечена", where); ok(s != work::FAILED || tree(at) == before, "порча в байте %zu задела программу", where);
    }
    ok(caught > 50, "поймано порч: %d", caught); for (const size_t cut : {(size_t)1, sizeof t, good.size() / 3, good.size() - (size_t)t.stub - 1}) { ok(attempt(good.substr(0, good.size() - cut), 1) == work::FAILED, "обрезан на %zu, а установился", cut); CHECK(tree(at) == before); }
    for (int pad = 0; pad < 16; pad += 5) { use(one); ok(attempt(good + std::string((size_t)pad, '\0'), pad) == work::DONE, "хвост из %d нулей помешал", pad); }
    // Имена внутри груза: сумма верная, а путь ведёт наружу.
    for (const char* evil : {"..\\b.txt", "C:\\b.txt", "\\\\x\\b.tx", "new\\..\\b", "new/b.txt", "ne:\\b.txt", "new\\b\n.tx"}) {
        std::string b = good; const size_t k = b.find("new\\b.txt", (size_t)t.index); CHECK(k != std::string::npos); std::string name = evil; name.resize(9, 'x'); b.replace(k, 9, name); Trailer c = t; c.indexSum = sum_of((const BYTE*)b.data() + t.index, t.indexSize); memcpy(b.data() + b.size() - sizeof c, &c, sizeof c);
        if (name.find("..") == std::string::npos || name[0] == '.' || name.find("\\..\\") != std::string::npos) ok(attempt(b, 0) == work::FAILED, "плохое имя прошло: %s", evil);
    }
    CHECK(!there(W((base + L"\\порча\\b.txt").c_str()))); CHECK(!there(W((base + L"\\порча\\SiafuSetupTest\\.siafu-setup").c_str()))); use(one); work::Found f; work::look(f); work::remove(f, true); finish(); over();
}
static void links() {  // внутри папки подложили ссылку на чужую папку
    const S one = pack("linked", first()), at = base + L"\\ссылки\\SiafuSetupTest", other = base + L"\\чужое"; use(one); CHECK(put(plan_for(at)) == work::DONE); over(); write_all(other + L"\\a.txt", "чужой"); write_all(other + L"\\глубже\\ї є ґ.txt", "чужой"); const Tree theirs = tree(other);
    DeleteFileW((at + L"\\data\\a.txt").c_str()); DeleteFileW((at + L"\\data\\глубже\\ї є ґ.txt").c_str()); RemoveDirectoryW((at + L"\\data\\глубже").c_str()); RemoveDirectoryW((at + L"\\data").c_str()); CHECK(run(L"cmd /d /c mklink /J \"" + at + L"\\data\" \"" + other + L"\"")); CHECK(tree(at)[L"data"] == "<ссылка>");
    CHECK(put(plan_for(at)) == work::FAILED); over(); CHECK(tree(other) == theirs); work::Found f; work::look(f); CHECK(f.there); work::remove(f, false); CHECK(finish() == work::DONE); over(); CHECK(tree(other) == theirs); RemoveDirectoryW((at + L"\\data").c_str());
    // Ярлык с тем же именем ведёт к другой программе: он чужой.
    const S mine = base + L"\\ярлыки\\SiafuSetupTest"; CHECK(put(plan_for(mine)) == work::DONE); over(); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); CHECK(shortcut(desk(false), W((other + L"\\a.txt").c_str()), W(other.c_str()))); work::look(f); CHECK(!f.desktop && f.start); work::remove(f, true); CHECK(finish() == work::DONE); over(); CHECK(there(desk(false))); CHECK(!there(menu_(false))); DeleteFileW(desk(false));
}
static void open_app() {  // программа открыта: просим закрыть и продолжаем
    const S one = pack("open", first()), at = base + L"\\открыта\\SiafuSetupTest"; use(one); CHECK(put(plan_for(at)) == work::DONE); over(); CHECK(launch(W((at + L"\\App.exe").c_str()), L"")); DWORD pids[65]; for (int i = 0; i < 100 && !users_of(W((at + L"\\App.exe").c_str()), pids, 64); i++) Sleep(30);
    Sleep(300); const Tree before = tree(at); CHECK(put(plan_for(at)) == work::OPEN_APP); over(); CHECK(tree(at) == before); CHECK(work::stage() == work::REST); work::install(plan_for(at)); CHECK(finish() == work::OPEN_APP); work::close_app(); for (int i = 0; i < 500 && work::stage() != work::DONE; i++) Sleep(20); CHECK(work::stage() == work::DONE); over(); CHECK(!users_of(W((at + L"\\App.exe").c_str()), pids, 64));
    CHECK(launch(W((at + L"\\App.exe").c_str()), L"")); Sleep(500); work::Found f; work::look(f); work::remove(f, true); CHECK(finish() == work::OPEN_APP); work::close_app(); for (int i = 0; i < 500 && work::stage() != work::DONE; i++) Sleep(20); CHECK(work::stage() == work::DONE); over(); CHECK(!there(W(at.c_str())));
}
static void lines() {
    const auto parse = [](const wchar_t* l) { work::Start s; work::read_line(l, s); return s; };
    auto s = parse(L"\"C:\\x y\\setup.exe\" /S /D=D:\\Мои программы\\Space Bro"); CHECK(s.quiet && !s.go); CHECK(same(W(s.plan.folder.s), L"D:\\Мои программы\\Space Bro")); CHECK(s.plan.desktop && s.plan.start && s.plan.menu && !s.plan.all && s.plan.lang == -1);
    s = parse(L"setup --go --lang uk --all --no-desktop --no-start --no-menu --no-kinds --autostart --to \"D:\\a b\\\""); CHECK(s.go && s.plan.all && !s.plan.desktop && !s.plan.start && !s.plan.menu && !s.plan.kinds && s.plan.autostart && s.plan.lang == UK);
    s = parse(L"setup --remove \"D:\\a b\" --settings"); CHECK(s.removing && s.settings); CHECK(same(W(s.plan.folder.s), L"D:\\a b")); s = parse(L"setup --lang xx --to"); CHECK(s.plan.lang == -1 && !s.plan.folder.n); s = parse(L"setup"); CHECK(!s.quiet && !s.go && !s.removing);
    for (const wchar_t* p : {L"a.txt", L"a\\b.txt", L"a..b\\c", L"ї\\ё.txt", L"..a", L"a\\..b"}) ok(good_name(p), "хорошее имя не прошло: %ls", p);
    for (const wchar_t* p : {L"", L"\\a", L"/a", L"..", L"..\\a", L"a\\..\\b", L"a\\..", L"C:\\a", L"C:a", L"a:b", L"a/b", L"a\nb"}) ok(!good_name(p), "плохое имя прошло: %ls", p);
    unsigned r = 777; for (int i = 0; i < 20000; i++) {  // что бы ни пришло, путь остаётся внутри папки
        W n; static const wchar_t A[] = L"ab..\\\\/:.\t "; const int k = (int)(r >> 20) % 14; for (int j = 0; j < k; j++) { r = r * 1664525 + 1013904223; n.s[j] = A[(r >> 24) % 11]; } n.s[k] = 0; r = r * 1664525 + 1013904223; if (!good_name(n)) continue;
        wchar_t full[ROOM]; const S q = S(L"C:\\корень\\папка\\") + n.s; if (GetFullPathNameW(q.c_str(), ROOM, full, nullptr)) ok(!wcsncmp(full, L"C:\\корень\\папка", 15), "имя вышло наружу: %ls", n.s); }
    u64 left = 0; bool closed = true; CHECK(work::room(utf((base + L"\\нет\\такой\\ещё").c_str()).s, left, closed)); CHECK(left > 0 && !closed); CHECK(!work::room("Q:\\нет диска", left, closed) || there(L"Q:\\"));
}
static void older() {  // стоит версия от прежнего установщика: её убирает её же программа удаления, потом ставится наша
    const S one = pack("newer", first()), key = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\siafu-old-key"; use(one); SetEnvironmentVariableW(L"SIAFU_OLD_KEY", ((probe_key() + L"\\me\\") + key.c_str()).s);
    for (const bool sameFolder : {false, true}) for (const bool busy : {false, true}) {  // busy: файл прежней версии держит другая программа
        const S was = base + (sameFolder ? L"\\Одна\\SiafuSetupTest" : L"\\Старая\\App"), at = sameFolder ? was : base + L"\\Новая\\SiafuSetupTest"; write_all(was + L"\\App.exe", read_all(app)); write_all(was + L"\\res\\old.dat", "старый"); write_all(was + L"\\res\\глубже\\ещё.dat", "старый"); write_all(was + L"\\Uninstall App.exe", read_all(app)); write(false, W(key.c_str()), L"UninstallString", (S(L"\"") + was + L"\\Uninstall App.exe\" /currentuser").c_str()); write(false, W(key.c_str()), L"DisplayVersion", L"1.1.7"); const Tree whole = tree(was);
        work::Found f; work::look(f); CHECK(!f.there && f.old); CHECK(f.version == Str<40>("1.1.7"));
        if (busy) {
            const HANDLE h = CreateFileW((was + L"\\res\\old.dat").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); CHECK(h != INVALID_HANDLE_VALUE); CHECK(put(plan_for(at)) == (sameFolder ? work::FAILED : work::DONE)); over(); CloseHandle(h);
            CHECK(tree(was) == whole); CHECK(value(key.c_str(), L"DisplayVersion", false) == L"1.1.7"); work::look(f); CHECK(f.there == !sameFolder); if (!sameFolder) CHECK(holds(tree(at), first()));  // прежняя цела вместе со своей программой удаления, и следующая установка её уберёт
        }
        CHECK(put(plan_for(at)) == work::DONE); over(); CHECK(holds(tree(at), first())); CHECK(!tree(at).count(L"res\\old.dat") && !tree(at).count(L"res\\глубже\\ещё.dat")); if (!sameFolder) CHECK(!there(W(was.c_str()))); CHECK(value(key.c_str(), L"DisplayVersion", false).empty());
        CHECK(!there(W((was + L"\\Uninstall App.exe").c_str()))); CHECK(!there(W((at + L".siafu-setup").c_str()))); CHECK(!there(W((at + L"\\.siafu-setup").c_str()))); work::look(f); CHECK(f.there && !f.old); work::remove(f, true); finish(); over(); wipe_key(false, W(key.c_str()));
    }
    // Чужая запись под тем же ключом: программа удаления с другим именем не запускается.
    write(false, W(key.c_str()), L"UninstallString", L"\"C:\\Windows\\System32\\notepad.exe\" /S"); write(false, W(key.c_str()), L"DisplayVersion", L"1"); work::Found f; work::look(f); CHECK(!f.old); wipe_key(false, W(key.c_str()));
}
static void moving() {  // программа переезжает: прежняя не остаётся второй копией
    const S one = pack("moved", first()), a = base + L"\\Первая\\SiafuSetupTest", b = base + L"\\Вторая\\SiafuSetupTest"; use(one); work::Found f; auto p = plan_for(a); p.autostart = true; CHECK(put(p) == work::DONE); over(); write_all(a + L"\\моё.txt", "чужой файл");
    p = plan_for(b); p.desktop = false; CHECK(put(p) == work::DONE); over(); CHECK(holds(tree(b), first())); const Tree left = tree(a); CHECK(left.size() == 1 && left.count(L"моё.txt")); work::look(f); CHECK(f.there && !f.all && !f.desktop && f.start && !f.autostart); CHECK(same(W(f.folder.s), W(b.c_str()))); CHECK(!there(desk(false)));
    p = plan_for(b); p.all = true; CHECK(put(p) == work::DONE); over(); work::look(f); CHECK(f.there && f.all && f.desktop && f.start); CHECK(value(UNINSTALL.c_str(), L"DisplayName", false).empty()); CHECK(!there(menu_(false))); CHECK(holds(tree(b), first()));  // та же папка, но теперь для всех
    p = plan_for(a); CHECK(put(p) == work::DONE); over(); work::look(f); CHECK(f.there && !f.all); CHECK(!there(W(b.c_str()))); CHECK(value(UNINSTALL.c_str(), L"DisplayName", true).empty()); CHECK(!there(desk(true)) && !there(menu_(true)));
    // Тихое обновление ничего не включает и не выключает за человека.
    p = plan_for(a); p.desktop = false; p.autostart = true; CHECK(put(p) == work::DONE); over(); work::Start s; work::read_line(L"setup /S", s); CHECK(work::quiet(s) == 0); over(); work::look(f); CHECK(f.there && !f.desktop && f.start && f.menu && f.autostart); CHECK(same(W(f.folder.s), W(a.c_str())));
    work::read_line(L"setup /S --no-start", s); CHECK(work::quiet(s) == 0); over(); work::look(f); CHECK(f.there && !f.desktop && !f.start && f.autostart);
    // Настройки: файл только для чтения, очень длинный путь, ссылка наружу. Переменная уходит, только если вела внутрь.
    const S data = own_data().s; write_all(data + L"\\git\\object", "только чтение"); SetFileAttributesW((data + L"\\git\\object").c_str(), FILE_ATTRIBUTE_READONLY); S deep = L"\\\\?\\" + data; for (int i = 0; i < 6; i++) { deep += L"\\" + S(60, L'д'); CreateDirectoryW(deep.c_str(), nullptr); } CHECK(there(W(deep.c_str())));
    const S other = base + L"\\чужие данные"; write_all(other + L"\\a.txt", "чужой"); CHECK(run(L"cmd /d /c mklink /J \"" + data + L"\\link\" \"" + other + L"\""));
    write(false, W(L"Environment"), L"SIAFU_TEST_DIR", (data + L"\\profiles\\1").c_str()); work::remove(f, false); CHECK(finish() == work::DONE); over(); CHECK(there(own_data())); CHECK(!value(L"Environment", L"SIAFU_TEST_DIR", false).empty());
    for (const S& to : {data + L"Другая\\1", data, other}) { write(false, W(L"Environment"), L"SIAFU_TEST_DIR", to.c_str()); forget_variable(); CHECK(!value(L"Environment", L"SIAFU_TEST_DIR", false).empty()); }
    write(false, W(L"Environment"), L"SIAFU_TEST_DIR", (data + L"\\profiles\\1").c_str()); CHECK(put(plan_for(a)) == work::DONE); over(); work::look(f); work::remove(f, true); CHECK(finish() == work::DONE); over(); CHECK(!there(own_data())); CHECK(value(L"Environment", L"SIAFU_TEST_DIR", false).empty()); CHECK(there(W((other + L"\\a.txt").c_str()))); CHECK(there(W((a + L"\\моё.txt").c_str())));
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 5) { printf("setup.test <временная папка> <сборщик> <пустышка> <часть>\n"); return 2; }
    base = argv[1]; packer = argv[2]; app = argv[3]; if (base.find(L"C:\\Temp\\siafu-setup-test-") != 0) { printf("проверка работает только в своей папке\n"); return 2; }
    make_dirs(W(base.c_str())); const S probe = base + L"\\probe"; work::probe = probe.c_str(); make_dirs(W(probe.c_str())); const S part = argv[4]; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); SetConsoleOutputCP(CP_UTF8); setvbuf(stdout, nullptr, _IOFBF, 1 << 16); group(part == L"install" ? "установка, обновление, откат, удаление" : part == L"damage" ? "испорченный установщик" : part == L"links" ? "ссылки и чужие ярлыки" : part == L"open" ? "программа открыта" : part == L"older" ? "прежний установщик" : part == L"moving" ? "переезд, тихое обновление, настройки" : "командная строка и пути");
    if (part == L"install") installing(); else if (part == L"damage") damage(); else if (part == L"links") links(); else if (part == L"open") open_app(); else if (part == L"older") older(); else if (part == L"moving") moving(); else lines();
    RegDeleteTreeW(HKEY_CURRENT_USER, probe_key()); RegDeleteKeyW(HKEY_CURRENT_USER, probe_key()); return finish_tests();
}
