// Настоящий диск: обход, наблюдение, копии, корзина, таблица, настройки. Всё происходит в своей временной папке, системные пути здесь только читаются как строки.
// Запуск: bash test/run.sh. Каждая найденная когда-то ошибка оставила здесь свою проверку.
#include "base.h"

static const int KB = 1024, MB = 1 << 20;
static void fresh(const char* name) { group(name); clear_folder(full()); }

// ---------- Обход ----------
static void walking() {
    fresh("Обход: размеры, имена, даты");
    make(L"а"); make(L"а\\вложенная"); make(L"b"); make(L"пустая"); write(L"а\\копия 1.bin", 3 * MB, 7); write(L"а\\вложенная\\почти.bin", 3 * MB, 8); write(L"b\\старый.txt", 9000, 1, 400); write(L"b\\новый.txt", 9000, 1, 3);
    CHECK(scan(rootUtf)); CHECK(differs().empty()); ok(nodes[0].files == 4, "файлов %d", nodes[0].files); CHECK(!os::stopped_early() && !os::scan_error() && !os::denied()); CHECK(by_name("пустая") > 0);
    CHECK(!strcmp(ago(nodes[by_name("старый.txt")].day).s, "1 год назад")); CHECK(!strcmp(ago(nodes[by_name("новый.txt")].day).s, "3 дня назад")); CHECK(nodes[by_name("а")].size == nodes[by_name("копия 1.bin")].size + nodes[by_name("почти.bin")].size);
    CHECK(os::length_of(by_name("старый.txt")) == 9000); CHECK(win::missing(full(L"нет такого").c_str()) && !win::missing(full().c_str()));

    fresh("Обход: случайные папки против отдельного подсчёта");
    static const wchar_t* const N[] = {L"обычная", L"с пробелом в конце имени x", L"Їжак і ґава", L"日本語", L"émoji 🦊", L"a&b;c=d", L"%TEMP%", L"100% [копия] (2)", L"'кавычки'", L"точка.", L"#хэш", L"тире — длинное"};
    for (int i = 0; i < 60; i++) {
        clear_folder(full()); dice.seed(9000u + (unsigned)i); vector<wide_> dirs = {L""}; const auto spot = [&](int k) { const wide_& p = dirs[(size_t)pick((int)dirs.size())]; return p + (p.empty() ? L"" : L"\\") + N[pick(12)] + std::to_wstring(k); };
        for (int k = between(0, 14); k; k--) { const wide_ p = spot(k); make(p); dirs.push_back(p); }
        for (int k = between(0, 60); k; k--) { const wide_ p = spot(k) + L".bin"; write(p, pick(20000), 'x', pick(900)); if (!pick(6)) SetFileAttributesW(full(p).c_str(), pick(2) ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_READONLY); }
        Real r; count_disk(full(), rootUtf, r); const bool done = scan(rootUtf); const string why = differs(); ok(done && why.empty() && nodes[0].files == r.files && count == r.files + r.dirs + 1, "папка %d: файлов %d, а надо %d. %s", i, nodes[0].files, r.files, why.c_str());
    }

    fresh("Обход: жёсткие ссылки считаются один раз");
    make(L"раз"); make(L"два"); make(L"WinSxS"); write(L"раз\\общий.zip", 2 * MB, 3); CreateHardLinkW(full(L"два\\второе имя.zip").c_str(), full(L"раз\\общий.zip").c_str(), nullptr); CreateHardLinkW(full(L"WinSxS\\запас.zip").c_str(), full(L"раз\\общий.zip").c_str(), nullptr); write(L"два\\один.zip", 1 * MB, 4);
    string counted; for (int turn = 0; turn < 6; turn++) {
        CHECK(scan(rootUtf)); ok(nodes[0].size == 3ull * MB, "всего %llu", nodes[0].size); int linked = 0; string now; for (const char* n : {"общий.zip", "второе имя.zip", "запас.zip"}) { const int i = by_name(n); if (nodes[i].flag & LINKED) { linked++; ok(!nodes[i].size, "второе имя не занимает места"); } else now = n; }
        ok(linked == 2 && now != "запас.zip" && (counted.empty() || counted == now), "размер у «%s», а раньше был у «%s»", now.c_str(), counted.c_str()); counted = now;
    }

    fresh("Обход: сжатые и дырявые файлы");
    { string s((size_t)(4 * MB), 0); for (size_t i = 0; i < s.size(); i++) s[i] = i / 65536 % 2 ? (char)dice() : 'a'; write(L"обычный.zip", s); write(L"сжатый.zip", s); }
    { const HANDLE h = CreateFileW(full(L"сжатый.zip").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); USHORT how = COMPRESSION_FORMAT_DEFAULT; DWORD n; DeviceIoControl(h, FSCTL_SET_COMPRESSION, &how, sizeof how, nullptr, 0, &n, nullptr); CloseHandle(h); }
    { const HANDLE h = CreateFileW(full(L"дыра.zip").c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD n; DeviceIoControl(h, FSCTL_SET_SPARSE, nullptr, 0, nullptr, 0, &n, nullptr); LARGE_INTEGER to; to.QuadPart = 300ll * MB; SetFilePointerEx(h, to, nullptr, FILE_BEGIN); SetEndOfFile(h); CloseHandle(h); }
    CHECK(scan(rootUtf)); CHECK(differs().empty()); CHECK(nodes[by_name("обычный.zip")].size == 4ull * MB); ok(nodes[by_name("сжатый.zip")].size < 3ull * MB, "сжатый занимает %llu", nodes[by_name("сжатый.zip")].size); ok(nodes[by_name("дыра.zip")].size < 1ull * MB, "дыра занимает %llu", nodes[by_name("дыра.zip")].size); CHECK(os::length_of(by_name("дыра.zip")) == 300ull * MB);
    CHECK(compared()); ok(copiesCount == 1 && copies[0].count == 2, "сжатый файл и обычный одинаковы внутри, групп %d", copiesCount);  // раньше сравнивалось место, а не длина

    fresh("Обход: длинные пути");
    { wide_ p; for (int i = 0; i < 44; i++) { p += (i ? L"\\" : L"") + wide_(180, L'д') + std::to_wstring(i); make(p); } write(p + L"\\дно.bin", 20000, 5); write(L"рядом.bin", 20000, 5); }
    CHECK(scan(rootUtf)); ok(nodes[0].files == 2 && by_name("дно.bin") > 0, "файлов %d", nodes[0].files); { Path p; const int n = by_name("дно.bin"); CHECK(!path_of(n, p) && !p.n); ok(recycle(n) == REFUSED && nodes[n].size > 0, "непомерно длинный путь не трогаем"); CHECK(!strcmp(name_of(n), "дно.bin")); }

    fresh("Обход: ссылки на папки не уводят в сторону"); make(L"цель"); write(L"цель\\a.bin", 50000, 1); junction(L"ссылка", L"цель"); make(L"петля"); junction(L"петля\\назад", L"");
    CHECK(scan(rootUtf)); CHECK(nodes[0].files == 1); CHECK(by_name("ссылка") < 0 && by_name("назад") < 0);

    fresh("Обход: начало по ссылке, короткому имени, с лишними чертами"); make(L"Настоящая папка"); write(L"Настоящая папка\\a.bin", 50000, 1); junction(L"вход", L"Настоящая папка"); const string real = under("Настоящая папка");
    // Защита смотрит на имя начала. Если оно чужое, системная папка по ссылке выглядела бы обычной.
    CHECK(scan(under("вход"))); ok(real == name_of(0) && nodes[0].files == 1, "вместо ссылки %s", name_of(0));
    { wchar_t small_[1000]; if (GetShortPathNameW((root + L"\\Настоящая папка").c_str(), small_, 1000)) { CHECK(scan(utf(small_))); ok(real == name_of(0), "вместо %s вышло %s", utf(small_).c_str(), name_of(0)); } }
    for (string s : {real + "\\", real + "\\\\", real}) { CHECK(scan(s)); ok(real == name_of(0), "%s стало %s", s.c_str(), name_of(0)); for (char& c : s) if (c == '\\') c = '/'; CHECK(scan(s)); ok(real == name_of(0), "%s стало %s", s.c_str(), name_of(0)); }
    for (const char* odd : {"Настоящая папка\\.\\", "Настоящая папка\\..\\Настоящая папка", ".", ".."}) CHECK(scan(under(odd)));

    fresh("Обход: чего нет и куда не пускают"); CHECK(scan(under("нет такой"))); CHECK(nodes[0].size == 0 && os::scan_error() == 2); CHECK(scan("Ы:\\")); CHECK(os::scan_error() != 0); write(L"файл.txt", 9000, 1); CHECK(scan(under("файл.txt"))); CHECK(nodes[0].files == 0 && os::scan_error() != 0);
    make(L"открыта"); write(L"открыта\\a.bin", 9000, 1); make(L"закрыта"); write(L"закрыта\\b.bin", 9000, 1); { Deny no(L"закрыта", FILE_LIST_DIRECTORY); CHECK(scan(rootUtf)); ok(os::denied() == 1 && nodes[by_name("закрыта")].flag & CLOSED && by_name("a.bin") > 0, "закрытых %d", os::denied()); } CHECK(scan(rootUtf)); CHECK(!os::denied() && by_name("b.bin") > 0);

    fresh("Обход: два места сразу"); make(L"а"); make(L"б"); write(L"а\\1.bin", 50000, 1); write(L"б\\2.bin", 90000, 1); { const Label two[] = {Label(under("а").c_str()), Label(under("б").c_str())}; os::scan(two, 2); CHECK(scanned()); CHECK(!name_of(0)[0] && nodes[0].files == 2 && find_path(under("б\\2.bin")) > 0 && nodes[0].size == nodes[1].size + nodes[2].size); CHECK(!protected_path(path_text(by_name("2.bin")).c_str())); }
    { const Label two[] = {Label(under("а").c_str()), Label(under("нету").c_str())}; os::scan(two, 2); CHECK(scanned()); CHECK(nodes[0].files == 1 && os::scan_error() == 2); }
}
// ---------- Отмены и наложения ----------
static void interrupting() {
    fresh("Отмена и новая проверка посреди старой"); make(L"много"); make(L"мало"); write(L"мало\\один.zip", 50000, 1); for (int d = 0; d < 24; d++) { const wide_ p = L"много\\" + std::to_wstring(d); make(p); for (int i = 0; i < 40; i++) write(p + L"\\" + std::to_wstring(i) + L".zip", i < 2 ? MB + MB / 2 : 9000, i); }
    const Label many_(under("много").c_str()), few(under("мало").c_str());
    for (int k = 0; k < 24; k++) { os::scan(&many_, 1); if (k % 3) Sleep((DWORD)(k % 7)); const ULONGLONG t = GetTickCount64(); os::stop(); if (k % 2) ok(scanned() && GetTickCount64() - t < 3000, "отмена %d", k); else { os::scan(&few, 1); const bool done = scanned(); ok(done && nodes[0].files == 1 && !os::stopped_early(), "после отмены другая папка %d: файлов %d", k, nodes[0].files); } }
    { int early = 0; for (int k = 0; k < 20; k++) { os::scan(&many_, 1); os::stop(); const bool done = scanned(); ok(done && (os::stopped_early() || nodes[0].files == 960), "остановка сразу после начала %d", k); early += os::stopped_early(); } ok(early >= 15, "остановка сразу после начала сработала %d раз из 20", early); }
    CHECK(scan(many_.s)); CHECK(nodes[0].files == 960 && !os::stopped_early()); { const u64 all = nodes[0].size; for (int k = 0; k < 8; k++) { os::scan(&few, 1); os::scan(&many_, 1); const bool done = scanned(); ok(done && nodes[0].size == all, "последнее слово за последней проверкой %d", k); } }
    for (int k = 0; k < 16; k++) { CHECK(scan(many_.s)); os::find_copies(); if (k % 4) Sleep((DWORD)(k * 3)); if (k % 3 == 1) os::stop_copies(); os::scan(&few, 1); const bool done = scanned(); ok(done && nodes[0].files == 1 && os::copies_progress() < 0 && !copiesCount, "проверка во время сравнения копий %d", k); }
    CHECK(scan(many_.s)); CHECK(compared()); ok(copiesCount == 2 && copies[0].count == 24, "после всех отмен копии находятся: %d", copiesCount);
    for (int k = 0; k < 6; k++) { CHECK(scan(many_.s)); os::watch(true); write(L"много\\1\\свежий" + std::to_wstring(k), 90000, 1); Sleep((DWORD)(k * 200)); os::scan(&few, 1); const bool done = scanned(); ok(done && nodes[0].files == 1, "проверка во время наблюдения %d", k); os::watch(k % 2); } os::watch(false);
    for (int k = 0; k < 6; k++) { CHECK(scan(many_.s)); win::start_table(0, Filter(), full(L"список.csv").c_str()); os::scan(&few, 1); const bool done = scanned(); ok(done && nodes[0].files == 1 && os::table_state() == 0 && !exists(L"список.csv.part0"), "проверка во время записи таблицы %d", k); }
}
// ---------- Наблюдение ----------
static void same_as_disk(const char* what) { string why; const bool good = wait_until([&] { os::Guard g; return (why = differs()).empty(); }, 12000, 120); ok(good, "%s: %s", what, why.c_str()); }
static void watching() {
    fresh("Наблюдение: дерево повторяет диск"); for (const wchar_t* d : {L"а", L"б", L"б\\внутри", L"толпа"}) make(d); for (int i = 0; i < 12; i++) write((i % 2 ? L"а\\" : L"б\\внутри\\") + std::to_wstring(i) + L".bin", 100000 + i * 5000, i); for (int i = 0; i < 2600; i++) write(L"толпа\\" + std::to_wstring(i), 10, i);
    CHECK(scan(rootUtf)); os::watch(true); Sleep(150); const u32 was = os::changes(); int spots[64]; os::changed(spots, 64);
    write(L"а\\новый.bin", 5 * MB, 1); erase(L"а\\1.bin"); write(L"б\\внутри\\0.bin", 900000, 2); make(L"ветка"); make(L"ветка\\глубже"); write(L"ветка\\глубже\\лист.bin", 3 * MB, 1); write(L"толпа\\ещё один", 2 * MB, 1); same_as_disk("появилось, пропало, выросло"); CHECK(os::changes() > was);
    { const int n = os::changed(spots, 64); bool found = false; for (int i = 0; i < n; i++) found |= spots[i] == by_name("а"); ok(found, "место изменения известно, всего %d", n); }
    MoveFileW(full(L"ветка").c_str(), full(L"б\\переехала").c_str()); MoveFileW(full(L"а\\3.bin").c_str(), full(L"а\\другое имя.bin").c_str()); same_as_disk("переезд и новое имя"); { os::Guard g; CHECK(find_path(under("б\\переехала\\глубже\\лист.bin")) > 0); }
    clear_folder(full(L"б")); RemoveDirectoryW(full(L"б").c_str()); for (int i = 0; i < 300; i++) erase(L"толпа\\" + std::to_wstring(i)); same_as_disk("удалили папку и сотни файлов");
    { os::Guard g; CHECK(by_name("переехала") < 0); u64 s = 0; int f = 0; for (int i = 0; i < count; i++) if (nodes[i].kin < 0 && alive(i)) { s += nodes[i].size; f++; } ok(s == nodes[0].size && f == nodes[0].files, "суммы после всех перемен: %llu и %llu", s, nodes[0].size); }
    os::watch(false); CHECK(scan(rootUtf)); CHECK(differs().empty());
}
static void changing() {
    fresh("Наблюдение: случайные перемены"); dice.seed(77); vector<wide_> dirs = {L""}; for (int i = 0; i < 8; i++) { const wide_ p = dirs[(size_t)pick((int)dirs.size())] + (i ? L"\\п" : L"п") + std::to_wstring(i); const wide_ q = p[0] == L'\\' ? p.substr(1) : p; make(q); dirs.push_back(q); } CHECK(scan(rootUtf)); os::watch(true); Sleep(150); int serial = 0;
    for (int turn = 0; turn < 12; turn++) {
        for (int k = between(3, 25); k; k--) { const wide_& d = dirs[(size_t)pick((int)dirs.size())]; const wide_ base = d + (d.empty() ? L"" : L"\\"); WIN32_FIND_DATAW f; wide_ some; const HANDLE h = FindFirstFileW((full(d) + L"\\*.bin").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { int skip = pick(4); do some = f.cFileName; while (skip-- && FindNextFileW(h, &f)); FindClose(h); }
            const int what = pick(10); if (what < 5 || some.empty()) write(base + std::to_wstring(serial++) + L".bin", 5000 + pick(3 * MB), 1, pick(900)); else if (what < 7) erase(base + some); else if (what < 8) write(base + some, 5000 + pick(MB), 2, pick(900)); else MoveFileW(full(base + some).c_str(), full(dirs[(size_t)pick((int)dirs.size())] + L"\\" + std::to_wstring(serial++) + L".bin").c_str()); }
        same_as_disk(("круг " + std::to_string(turn)).c_str());
    }
    os::watch(false);
}
// ---------- Копии ----------
static void twins() {
    fresh("Копии: сравнение содержимого"); make(L"а"); make(L"б"); write(L"а\\копия 1.zip", 3 * MB, 7); write(L"б\\совсем другое имя.zip", 3 * MB, 7); write(L"а\\почти.zip", 3 * MB, 8); write(L"а\\маленький.zip", 500 * KB, 7); write(L"б\\маленький.zip", 500 * KB, 7);
    { string t = blob(3 * MB, 7); t[700000] = 9; write(L"б\\разница в середине.zip", t); string s = blob(3 * MB, 7); s.pop_back(); write(L"б\\короче на байт.zip", s); }  // края и место на диске те же, внутри другое
    CHECK(scan(rootUtf)); CHECK(os::copies_progress() < 0); CHECK(compared()); ok(copiesCount == 1 && copies[0].count == 2 && copies[0].size == 3ull * MB, "групп %d", copiesCount); for (int i = 0; copiesCount && i < copies[0].count; i++) { const string n = name_of(copyNodes[copies[0].first + i]); ok(n == "копия 1.zip" || n == "совсем другое имя.zip", "в копиях %s", n.c_str()); }

    group("Копии: последняя всегда остаётся"); const int one = by_name("копия 1.zip"), two = by_name("совсем другое имя.zip");
    write(L"б\\совсем другое имя.zip", 3 * MB, 5); ok(recycle(one) == CHANGED && exists(L"а\\копия 1.zip"), "близнец изменился, пока на него не смотрели: оставляем"); ok(recycle(two) == CHANGED && exists(L"б\\совсем другое имя.zip"), "и сам изменённый файл тоже не трогаем");
    write(L"б\\совсем другое имя.zip", 3 * MB, 7); CHECK(scan(rootUtf)); CHECK(compared()); erase(L"б\\совсем другое имя.zip"); ok(recycle(by_name("копия 1.zip")) == CHANGED && exists(L"а\\копия 1.zip"), "близнеца удалили мимо программы: оставляем");
    write(L"б\\совсем другое имя.zip", 3 * MB, 7); CHECK(scan(rootUtf)); CHECK(compared()); ok(recycle(by_name("копия 1.zip")) == REMOVED && !exists(L"а\\копия 1.zip") && exists(L"б\\совсем другое имя.zip"), "пока близнец цел, лишнюю убираем");
    {  // человек сам сложил в стопку обе: это его решение
        write(L"а\\копия 1.zip", 3 * MB, 7); write(L"б\\совсем другое имя.zip", 3 * MB, 7); CHECK(scan(rootUtf)); CHECK(compared()); const int a = by_name("копия 1.zip"), b = by_name("совсем другое имя.zip"); { os::Guard g; nodes[a].mark = nodes[b].mark = PILED; }
        const vector<Fate> f = recycle({a, b}); const int left = exists(L"а\\копия 1.zip") + exists(L"б\\совсем другое имя.zip"); ok(!left && f[0] == REMOVED && f[1] == REMOVED, "обе копии из стопки: осталось %d", left);
    }
    write(L"а\\копия 1.zip", 3 * MB, 7); write(L"б\\совсем другое имя.zip", 3 * MB, 7); CHECK(scan(rootUtf)); CHECK(compared()); { const int a = by_name("копия 1.zip"); { os::Guard g; nodes[a].mark = PILED; } write(L"б\\совсем другое имя.zip", 3 * MB, 5); ok(recycle(a) == CHANGED && exists(L"а\\копия 1.zip"), "из стопки: близнец изменился, оставляем"); }

    fresh("Копии: программы, игры и проекты в стороне"); for (const wchar_t* d : {L"Прога", L"Прога\\внутри", L"Личное", L"Сайт", L"Сайт\\картинки"}) make(d);
    write(L"Прога\\библиотека.dll", 2 * MB, 3); write(L"Прога\\внутри\\кино.mp4", 3 * MB, 7); write(L"Сайт\\index.html", 900, 1); write(L"Сайт\\картинки\\кино.mp4", 3 * MB, 7); write(L"Личное\\кино.mp4", 3 * MB, 7);
    CHECK(scan(rootUtf)); CHECK(compared()); ok(!copiesCount, "личная копия одна, остальные внутри программы и сайта: групп %d", copiesCount);
    make(L"Загрузки"); write(L"Загрузки\\кино (1).mp4", 3 * MB, 7); write(L"Загрузки\\библиотека.dll", 2 * MB, 3); CHECK(scan(rootUtf)); CHECK(compared()); ok(copiesCount == 1 && copies[0].count == 2, "в группе только две личные, групп %d", copiesCount); for (int i = 0; copiesCount && i < copies[0].count; i++) { const string at = path_text(copyNodes[copies[0].first + i]); ok(at.find("Прога") == string::npos && at.find("Сайт") == string::npos, "чужой файл в копиях: %s", at.c_str()); }
    write(L"Прога\\внутри\\ещё раз.mp4", 3 * MB, 7); CHECK(scan(under("Прога\\внутри"))); CHECK(compared()); ok(!copiesCount, "проверяли одну папку, а программа лежит выше: групп %d", copiesCount); CHECK(scan(under("Личное"))); CHECK(compared()); CHECK(!copiesCount);
    fresh("Копии: случайные наборы"); make(L"а"); make(L"б");
    for (int i = 0; i < 20; i++) {
        clear_folder(full(L"а")); clear_folder(full(L"б")); dice.seed(9500u + (unsigned)i); std::map<int, int> kind; const int n = between(2, 9), size = MB + pick(3) * 777777 + 11;
        for (int k = 0; k < n; k++) { const int v = pick(4); kind[v]++; string s((size_t)size, 'a'); if (v) s[(size_t)(v == 1 ? 0 : v == 2 ? size / 3 : size - 1)] = 'z'; write((k % 2 ? L"а\\" : L"б\\") + std::to_wstring(k) + L".zip", s); }
        int want = 0, files = 0, got = 0; for (auto& [v, c] : kind) if (c > 1) { want++; files += c; } CHECK(scan(rootUtf) && compared()); for (int k = 0; k < copiesCount; k++) got += copies[k].count; ok(copiesCount == want && got == files, "набор %d: групп %d и файлов %d, а надо %d и %d", i, copiesCount, got, want, files);
    }
}
// ---------- Корзина ----------
static void removing() {
    fresh("Корзина: убираем и проверяем"); make(L"папка"); write(L"папка\\а.bin", 90000, 1); make(L"папка\\ещё"); write(L"папка\\ещё\\б.bin", 90000, 1); write(L"файл.bin", 90000, 1); write(L"сосед.bin", 90000, 1); write(L"только чтение.bin", 90000, 1); SetFileAttributesW(full(L"только чтение.bin").c_str(), FILE_ATTRIBUTE_READONLY); write(L"скрытый.bin", 90000, 1); SetFileAttributesW(full(L"скрытый.bin").c_str(), FILE_ATTRIBUTE_HIDDEN); write(L"пропал.bin", 90000, 1);
    CHECK(scan(rootUtf)); erase(L"пропал.bin"); CHECK(os::recycle_progress() < 0);
    const vector<Fate> f = recycle({by_name("папка"), by_name("файл.bin"), by_name("пропал.bin"), by_name("только чтение.bin"), by_name("скрытый.bin")}); ok(f[0] == REMOVED && f[1] == REMOVED && f[2] == ABSENT && f[3] == REMOVED && f[4] == REMOVED, "итоги %d %d %d %d %d", f[0], f[1], f[2], f[3], f[4]);
    CHECK(!exists(L"папка") && !exists(L"файл.bin") && !exists(L"только чтение.bin") && !exists(L"скрытый.bin") && exists(L"сосед.bin")); CHECK(os::recycle_progress() < 0);

    fresh("Корзина: занятые и запретные файлы остаются"); write(L"занят.bin", 90000, 1); make(L"папка"); write(L"папка\\занят тоже.bin", 90000, 1); write(L"папка\\свободен.bin", 90000, 1); make(L"запрет"); write(L"запрет\\нельзя.bin", 90000, 1); CHECK(scan(rootUtf));
    { const HANDLE a = CreateFileW(full(L"занят.bin").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr), b = CreateFileW(full(L"папка\\занят тоже.bin").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      const Fate x = recycle(by_name("занят.bin")), y = recycle(by_name("папка")); ok(x == LOCKED && exists(L"занят.bin"), "занятый файл: %d", x); ok(y == LOCKED && exists(L"папка\\занят тоже.bin"), "папка с занятым внутри: %d", y); CloseHandle(a); CloseHandle(b); }
    CHECK(recycle(by_name("занят.bin")) == REMOVED && recycle(by_name("папка")) == REMOVED);
    { Deny a(L"запрет\\нельзя.bin", DELETE), b(L"запрет", FILE_DELETE_CHILD); const Fate x = recycle(by_name("нельзя.bin")); ok(x == (os::admin() ? REFUSED : RIGHTS) && exists(L"запрет\\нельзя.bin"), "без прав: %d", x); }

    fresh("Корзина: похожие имена не путаются");  // Проводник считает «папка.» и «папка» одним местом
    static const struct { const wchar_t *odd, *near_; bool sure; } ODD[] = {{L"точка.", L"точка", false}, {L"две точки..", L"две точки", false}, {L"пробел ", L"пробел", false}, {L"con", L"con1", false}, {L"nul.txt", L"nul1.txt", false}, {L" спереди", L"спереди", true}, {L"a%TEMP%b", L"ab", true}, {L"!важно! (1)", L"!важно!", true}, {L"тире — длинное", L"тире - длинное", true}, {L"日本語 🦊", L"日本語", true}, {L"ТОТ ЖЕ", L"тот  же", true}};
    for (auto& o : ODD) for (const wchar_t* n : {o.odd, o.near_}) { make(n); write(wide_(n) + L"\\x.bin", 90000, 1); }
    CHECK(scan(rootUtf)); CHECK(differs().empty()); for (auto& o : ODD) { const int n = find_path(rootUtf + "\\" + utf(o.odd)); const Fate got = recycle(n); const bool gone = !exists(o.odd); ok(n > 0 && gone == (got == REMOVED) && exists(wide_(o.near_) + L"\\x.bin") && (!o.sure || gone) && (gone || exists(wide_(o.odd) + L"\\x.bin")), "«%s»: итог %d, исчез %d, сосед цел %d", utf(o.odd).c_str(), got, gone, exists(wide_(o.near_) + L"\\x.bin")); }
    { const wide_ broken = wide_(L"обломок ") + (wchar_t)0xd83e + L".bin"; write(broken, 90000, 1); CHECK(scan(rootUtf)); bool found = false; for (int i = 1; i < count; i++) { static wchar_t p[WIDE]; if (nodes[i].kin < 0 && win::long_path(i, p) && full(broken) == p) { found = true; const Fate got = recycle(i); ok((got == REMOVED) == !exists(broken), "имя с обломком буквы: %d", got); } } ok(found, "имя с обломком буквы читается без потерь"); }

    fresh("Корзина: подмена после проверки"); make(L"дом"); make(L"дом\\внутри"); write(L"дом\\внутри\\важное.bin", 90000, 1); make(L"чужое"); write(L"чужое\\важное.bin", 90000, 1); write(L"тот.bin", 90000, 1); make(L"была папка"); write(L"с потоком.bin", 90000, 1); CHECK(scan(rootUtf));
    const int inner = find_path(under("дом\\внутри\\важное.bin")), swapped = by_name("тот.bin"), wasDir = by_name("была папка"), folder = by_name("внутри");
    MoveFileW(full(L"дом\\внутри").c_str(), full(L"дом\\старое").c_str()); junction(L"дом\\внутри", L"чужое"); { const Fate a = recycle(inner), b = recycle(folder); ok(a == CHANGED && b == CHANGED && exists(L"чужое\\важное.bin") && exists(L"дом\\старое\\важное.bin") && exists(L"дом\\внутри"), "папку подменили ссылкой: %d %d", a, b); }
    MoveFileW(full(L"тот.bin").c_str(), full(L"уехал.bin").c_str()); write(L"тот.bin", 90000, 1); { const Fate a = recycle(swapped); ok(a == CHANGED && exists(L"тот.bin") && exists(L"уехал.bin"), "на месте файла другой: %d", a); }
    RemoveDirectoryW(full(L"была папка").c_str()); write(L"была папка", 90000, 1); { const Fate a = recycle(wasDir); ok(a == CHANGED && exists(L"была папка"), "вместо папки файл: %d", a); }
    write(L"с потоком.bin:тайное", 5000, 1); { os::Guard g; add_node(0, "с потоком.bin:тайное", 5000, false, 1); add_node(0, "с поток?м.bin", 5000, false, 1); add_node(0, "*", 5000, false, 1); } for (const char* odd : {"с потоком.bin:тайное", "с поток?м.bin", "*"}) { const Fate a = recycle(by_name(odd)); ok(a == REFUSED && exists(L"с потоком.bin") && exists(L"с потоком.bin:тайное"), "непонятное имя %s: %d", odd, a); }

    fresh("Корзина: сотни файлов сразу"); { vector<int> list; make(L"куча"); for (int i = 0; i < 460; i++) write(L"куча\\" + std::to_wstring(i) + L".bin", 9000, i); write(L"куча\\остаётся.bin", 9000, 1); CHECK(scan(rootUtf)); for (int i = 0; i < count; i++) if (nodes[i].kin < 0 && strcmp(name_of(i), "остаётся.bin")) list.push_back(i); const ULONGLONG t = GetTickCount64(); const vector<Fate> got = recycle(list); int good = 0; for (Fate x : got) good += x == REMOVED; Real r; count_disk(full(), rootUtf, r); ok(good == 460 && r.files == 1 && exists(L"куча\\остаётся.bin"), "убрано %d, осталось %d, первый из них %s", good, r.files, r.all.empty() ? "" : r.all.begin()->first.c_str()); printf("460 файлов в корзину: %.1f с\n", (double)(GetTickCount64() - t) / 1000); }
}
// ---------- Таблица ----------
static vector<vector<string>> cells(const string& csv) { vector<vector<string>> t; vector<string> row; string c; bool in = false; for (size_t i = 3; i < csv.size(); i++) { const char x = csv[i]; if (in) { if (x != '"') c += x; else if (csv[i + 1] == '"') { c += '"'; i++; } else in = false; } else if (x == '"') in = true; else if (x == ';' || x == ',') { row.push_back(c); c.clear(); } else if (x == '\n') { row.push_back(c); c.clear(); t.push_back(row); row.clear(); } else if (x != '\r') c += x; } return t; }
static int written() { int s = 0; wait_until([&] { s = os::table_state(); return s != 1; }); return s; }
static void table() {
    fresh("Таблица CSV"); make(L"файлы"); make(L"файлы\\а; б, в"); for (int i = 0; i < 14; i++) write(L"файлы\\" + wide_(i % 2 ? L"а; б, в\\" : L"") + L"=формула " + std::to_wstring(i) + (i % 3 ? L".mp4" : L".txt"), 9000 + i * 70000, 1, i * 97); CHECK(scan(under("файлы"))); const wide_ to = full(L"список.csv");
    win::start_table(0, Filter(), to.c_str()); CHECK(written() == 2); const string csv = read(L"список.csv"); CHECK(csv.substr(0, 3) == "\xef\xbb\xbf"); const auto t = cells(csv); Real r; count_disk(full(L"файлы"), under("файлы"), r); ok((int)t.size() == r.files + 2 + 1, "строк %zu", t.size()); CHECK(t[0][0] == "Путь" && t[0].size() == 5);
    u64 sum = 0, last = ~0ull; string why; for (size_t i = 1; i < t.size(); i++) {
        const auto& c = t[i]; if (c.size() != 5) { why = "столбцов " + std::to_string(c.size()); break; } const u64 s = strtoull(c[2].c_str(), nullptr, 10); if (s > last) why = "порядок"; last = s; const auto it = r.all.find(c[0]); if (c[1] == "Папка") continue;
        sum += s; if (it == r.all.end() || it->second != s) why = "не тот файл " + c[0]; else if (c[3] != "1") why = "число файлов";
        WIN32_FILE_ATTRIBUTE_DATA d; SYSTEMTIME st; GetFileAttributesExW((L"\\\\?\\" + wide(c[0])).c_str(), GetFileExInfoStandard, &d); FileTimeToSystemTime(&d.ftLastWriteTime, &st); char day[40]; snprintf(day, 40, "%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay); if (c[4] != day) why = c[4] + " вместо " + day;
    }
    ok(why.empty(), "%s", why.c_str()); ok(sum == nodes[0].size && t[1][0] == under("файлы") && strtoull(t[1][2].c_str(), nullptr, 10) == nodes[0].size, "сумма");
    for (const auto& c : t) ok(c[0][0] != '=' && c[0][0] != '+' && c[0][0] != '-' && c[0][0] != '@', "Excel не примет путь за формулу");
    win::start_table(0, parse_filter("*.mp4 >100кб"), to.c_str()); CHECK(written() == 2); { const auto f = cells(read(L"список.csv")); int want = 0; for (auto& [p, s] : r.all) want += p.size() > 4 && p.substr(p.size() - 4) == ".mp4" && s > 100 * KB; ok((int)f.size() == want + 1, "под фильтром строк %zu, а надо %d", f.size(), want + 1); }
    win::start_table(by_name("а; б, в"), Filter(), to.c_str()); CHECK(written() == 2); CHECK(cells(read(L"список.csv")).size() == 7 + 1 + 1);
    lang = EN; win::start_table(0, Filter(), to.c_str()); CHECK(written() == 2); CHECK(cells(read(L"список.csv"))[0][0] == "Path" && cells(read(L"список.csv"))[1][1] == "Folder"); lang = RU;
    write(L"список.csv", "прежняя таблица"); { const HANDLE h = CreateFileW(to.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); win::start_table(0, Filter(), to.c_str()); ok(written() == 3, "файл занят, и об этом сказано"); CloseHandle(h); } ok(read(L"список.csv") == "прежняя таблица" && !exists(L"список.csv.part0"), "прежняя таблица цела, обрывков нет");
    win::start_table(0, Filter(), full(L"нет папки\\список.csv").c_str()); CHECK(written() == 3); write(L"список.csv.part0", "чужой файл"); win::start_table(0, Filter(), to.c_str()); ok(written() == 2 && read(L"список.csv.part0") == "чужой файл", "чужой файл рядом не задет");
    { os::Guard g; for (int i = 0; i < 4000; i++) add_node(0, ("придуманный " + std::to_string(i)).c_str(), 5000, false, 1); finish_tree(); } for (int k = 0; k < 10; k++) { win::start_table(0, Filter(), to.c_str()); if (k % 2) Sleep((DWORD)k); os::stop_table(); CHECK(os::table_state() == 0 && !exists(L"список.csv.part1")); }
    for (int day : {0, 1, 31, 59, 60, 365, 730, 789, 11016, 11017, 20454, 20812, 24855, 47540, 65535}) {  // число дней в дату, проверяем временем Windows
        { os::Guard g; add_node(-1, rootUtf.c_str(), 0, true, 0); add_node(0, "день", 5000, false, day); finish_tree(); } win::start_table(0, Filter(), to.c_str()); CHECK(written() == 2); ULARGE_INTEGER v; v.QuadPart = (u64)(day + 134774) * 864000000000ull; const FILETIME ft = {v.LowPart, v.HighPart}; SYSTEMTIME st; FileTimeToSystemTime(&ft, &st); char want[40]; snprintf(want, 40, "%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay); const auto c = cells(read(L"список.csv")); ok(c.size() == 3 && c[2][4] == want, "день %d: %s, а надо %s", day, c.size() == 3 ? c[2][4].c_str() : "-", want);
    }
}
// ---------- Память программы ----------
static void memory() {
    fresh("Настройки и размеры прошлого раза"); wchar_t old[2000]; GetEnvironmentVariableW(L"SIAFU_SPACE_DATA", old, 2000); const auto at = [](const wide_& p) { SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", p.c_str()); };
    const int some[5] = {2, 1, -7, 1 << 30, 5}; int got[64] = {}; at(root + L"\\данные"); CHECK(os::load_settings(got, 64) == 0); os::save_settings(some, 5); CHECK(os::load_settings(got, 64) == 5 && !memcmp(some, got, sizeof some)); CHECK(os::load_settings(got, 3) == 3);
    for (const string& s : {string(), string("мусор"), string(8, 0), string("\x31\x50\x42\x53\xff\xff\xff\x7f", 8), string("\x31\x50\x42\x53\x05\0\0\0\1\2", 10), string("\x31\x50\x42\x53\xff\xff\xff\xff", 8)}) { write(L"данные\\settings.bin", s); ok(os::load_settings(got, 64) == 0, "испорченные настройки, байт %zu", s.size()); }
    make(L"чужая"); write(L"чужая\\settings.bin", "важное"); junction(L"подмена", L"чужая"); at(root + L"\\подмена"); os::save_settings(some, 5); ok(read(L"чужая\\settings.bin") == "важное", "папка программы подменена ссылкой: не пишем"); CHECK(os::load_settings(got, 64) == 0);
    make(L"данные2"); write(L"жертва.txt", "важное"); CreateHardLinkW(full(L"данные2\\settings.bin").c_str(), full(L"жертва.txt").c_str(), nullptr); at(root + L"\\данные2"); os::save_settings(some, 5); ok(read(L"жертва.txt") == "важное", "файл настроек подменён жёсткой ссылкой: не пишем");
    make(L"данные3"); at(root + L"\\данные3"); make(L"диск"); make(L"диск\\растёт"); make(L"диск\\тихо"); write(L"диск\\растёт\\a.bin", 12 * MB, 1); write(L"диск\\тихо\\b.bin", 12 * MB, 1); CHECK(scan(under("диск"))); CHECK(!grownSince && !grownCount); CHECK(scan(under("диск"))); CHECK(grownSince == os::today() && !grownCount);
    write(L"диск\\растёт\\c.bin", 30 * MB, 1); CHECK(scan(under("диск"))); ok(grownCount == 1 && grown[0].node == by_name("растёт") && grown[0].delta == 30 * MB, "выросло папок %d", grownCount);
    WIN32_FIND_DATAW f = {}; const HANDLE h = FindFirstFileW((full(L"данные3") + L"\\*.bin").c_str(), &f); if (!CHECK(h != INVALID_HANDLE_VALUE)) return; FindClose(h); const wide_ snap = L"данные3\\" + wide_(f.cFileName); const string good = read(snap); { string s = good; int day = os::today() - 9; memcpy(&s[4], &day, 4); write(snap, s); } CHECK(scan(under("диск"))); ok(grownSince == os::today() - 9 && grownCount == 1, "сравниваем с прошлой неделей"); CHECK(scan(under("диск"))); ok(grownSince == os::today() && !grownCount, "и начинаем отсчёт заново");
    for (int k = 0; k < 24; k++) { string s = good; if (k < 8) s.resize(s.size() * (size_t)k / 8); else for (int q = 0; q < 6; q++) s[(size_t)pick((int)s.size())] = (char)pick(256); write(snap, s); const bool done = scan(under("диск")); ok(done && grownCount >= 0 && grownCount <= 60, "испорченный снимок %d", k); }
    at(old);
}
// ---------- Запуск с путём ----------
static string answer(const wide_& args, const wide_& data = L"") {  // запускаем себя же и спрашиваем, как понята строка запуска
    wchar_t exe[1000]; GetModuleFileNameW(nullptr, exe, 1000); HANDLE r, w; SECURITY_ATTRIBUTES a = {sizeof a, nullptr, TRUE}; CreatePipe(&r, &w, &a, 0); SetHandleInformation(r, HANDLE_FLAG_INHERIT, 0); SetEnvironmentVariableW(L"SIAFU_SPACE_ASK", L"1"); wchar_t old[2000] = {}; GetEnvironmentVariableW(L"SIAFU_SPACE_DATA", old, 2000); if (!data.empty()) SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", data.c_str());
    STARTUPINFOW s = {}; s.cb = sizeof s; s.dwFlags = STARTF_USESTDHANDLES; s.hStdOutput = s.hStdError = w; PROCESS_INFORMATION p = {}; wide_ line = L"\"" + wide_(exe) + L"\" " + args; const bool ran = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &s, &p); CloseHandle(w); string out; char b[4096]; DWORD n; while (ran && ReadFile(r, b, sizeof b, &n, nullptr) && n) out.append(b, n); CloseHandle(r);
    DWORD code = 99; if (ran) { WaitForSingleObject(p.hProcess, 10000); GetExitCodeProcess(p.hProcess, &code); CloseHandle(p.hProcess); CloseHandle(p.hThread); } SetEnvironmentVariableW(L"SIAFU_SPACE_ASK", nullptr); SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", old); return code ? "код " + std::to_string(code) : out;
}
static void starting() {
    fresh("Строка запуска"); make(L"папка с пробелом"); write(L"файл.txt", 10, 1); const wide_ p = root + L"\\папка с пробелом"; const string u = utf(p), own = std::to_string(os::system_language());
    const struct { wide_ args; string want; } CASES[] = {{L"", "-"}, {L"C:\\", "C:\\"}, {L"\"C:\\\"", "C:\\"}, {L"\"C:\\\" --что-то", "C:\\"}, {L"C:", "C:\\"}, {L"c:/", "c:\\"}, {L"\"" + p + L"\"", u}, {L"\"" + p + L"\\\"", u}, {L"\"" + p + L"\\\\\"", u}, {p.substr(0, p.find(L' ')), "-"}, {L"\"" + p + L"\\.\\..\\папка с пробелом\"", u}, {L"\"" + root + L"\\файл.txt\"", "-"}, {L"\"" + root + L"\\нет\"", "-"}, {L"/?", "-"}, {L"\"\"", "-"}, {L"\"" + root + L"\\нет\" \"" + p + L"\"", u}, {wide_(20000, L'я'), "-"}, {L"\"" + wide_(3000, L'a') + L"\\b\"", "-"}, {L"--demo", "D:\\ пример " + own}, {L"--demo --ru", "D:\\ пример 0"}, {L"--demo --uk", "D:\\ пример 1"}, {L"--demo --en", "D:\\ пример 2"}, {L"\"C:\\*\"", "-"}};
    for (auto& c : CASES) { const string got = answer(c.args); ok(got == c.want, "[%s]: вышло [%s], а надо [%s]", utf(c.args.substr(0, 60)).c_str(), got.c_str(), c.want.c_str()); }
    for (const int n : {1000, 1019, 1020, 1021, 1099, 1100, 1101, 5000, 30000}) ok(answer(L"C:\\", L"C:\\" + wide_((size_t)n, L'x')) == "C:\\", "очень длинная папка настроек: %d", n);
    // Язык, выбранный в установщике, лежит рядом с настройками. Мусор вместо него ничего не ломает.
    wchar_t was[1200]; const DWORD had = GetEnvironmentVariableW(L"SIAFU_SPACE_DATA", was, 1200); make(L"язык"); SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", (root + L"\\язык").c_str()); const int usual = os::system_language();
    const struct { const char* text; int want; } SAID[] = {{"ru", RU}, {"uk", UK}, {"en", EN}, {"", usual}, {"x", usual}, {"zz", usual}, {"uk и ещё что-то", UK}}; for (const auto& c : SAID) { write(L"язык\\language", string(c.text)); ok(os::system_language() == c.want, "язык из установщика: [%s]", c.text); }
    erase(L"язык\\language"); CHECK(os::system_language() == usual); SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", had ? was : nullptr);
}
static void machine() {
    group("Диски и система"); Drive d[26]; const int n = os::drives(d, 26); CHECK(n > 0); for (int i = 0; i < n; i++) ok(d[i].total > 0 && d[i].used <= d[i].total && d[i].root.n == 3 && d[i].root.s[1] == ':', "%s", d[i].root.s); CHECK(os::drives(d, 1) == 1); { const char c = os::system_drive(); CHECK(c >= 'a' && c <= 'z'); } win::rotating(L'C'); CHECK(!win::rotating(L'Ы'));
    { bool sys = false; const int k = os::drives(d, 26); for (int i = 0; i < k; i++) sys |= (d[i].root.s[0] | 32) == os::system_drive(); CHECK(sys); } os::bin_size(nullptr); CHECK(os::bin_size("неправильно") == 0);
    group("Имена Windows без потерь"); for (int i = 0; i < 400; i++) { wide_ w; const int k = between(1, 40); for (int q = 0; q < k; q++) w += (wchar_t)(pick(4) ? between(32, 0x2fff) : pick(3) ? between(0xd800, 0xdfff) : between(0xe000, 0xffff)); const wide_ back = wide(utf(w)); ok(back == w, "строка %d", i); } { char tiny[7]; ok(win::to_utf8(L"длинно", 6, tiny, 7) < 0, "не поместилось, и об этом сказано"); wchar_t small_[4]; ok(win::to_wide("длинно", small_, 4) == 0 && !small_[0], "половину пути не отдаём"); for (const char* bad : {"\xff", "a\xd0", "\xc0\xaf", "\xf8\x88\x80\x80\x80", "\x80"}) { wchar_t o[20]; ok(win::to_wide(bad, o, 20) == 0, "испорченный UTF-8"); } }
}
// ---------- Права администратора ----------
// Настоящих прав проверка не просит. Вместо окна Windows она снимает свой же запрет с файлов, будто права дали, и запускает помощником саму себя.
static vector<Deny*> locks; static int raised; static wide_ raisedWith;
static void lock(const wchar_t* dir, std::initializer_list<const wchar_t*> files) { for (const wchar_t* f : files) locks.push_back(new Deny(wide_(dir) + L"\\" + f, DELETE)); locks.push_back(new Deny(dir, FILE_DELETE_CHILD)); }
static void unlock() { for (Deny* d : locks) delete d; locks.clear(); }
static HANDLE launch(const wide_& args) { wchar_t exe[1000]; GetModuleFileNameW(nullptr, exe, 1000); wide_ all = L"\"" + wide_(exe) + L"\" " + args; STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p; if (!CreateProcessW(exe, all.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) return nullptr; CloseHandle(p.hThread); return p.hProcess; }
static HANDLE agree(const wchar_t* args) { raised++; raisedWith = args; unlock(); return launch(args); }
static HANDLE decline(const wchar_t* args) { raised++; raisedWith = args; return nullptr; }
static HANDLE stumble(const wchar_t* args) { raised++; raisedWith = args; return launch(L"ерунда"); }
static LONG strangerGot; static HANDLE impostor(const wchar_t* args) {  // на канал первым приходит чужой
    raised++; static wide_ name; name = args; name = name.substr(9, name.find(L' ', 9) - 9); strangerGot = 0;
    CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { const HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); char b[64]; DWORD n = 0; if (h != INVALID_HANDLE_VALUE) { ReadFile(h, b, sizeof b, &n, nullptr); CloseHandle(h); } InterlockedExchange(&strangerGot, (LONG)n + 1); return 0; }, nullptr, 0, nullptr));
    wchar_t ping[] = L"C:\\Windows\\System32\\PING.EXE -n 2 127.0.0.1"; STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p; if (!CreateProcessW(nullptr, ping, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &s, &p)) return nullptr; CloseHandle(p.hThread); return p.hProcess;
}
static vector<Fate> recycle_as(const vector<int>& list, HANDLE (*how)(const wchar_t*), bool boss = true) {
    const auto was = win::raise; win::raise = how; raised = 0; for (const int n : list) if (!mine(n)) { ok(false, "чужой путь"); win::raise = was; return vector<Fate>(list.size(), REFUSED); }
    os::recycle(list.data(), (int)list.size(), boss); const ULONGLONG end = GetTickCount64() + 40000; while (os::recycle_progress() < 1 && GetTickCount64() < end) Sleep(5);
    vector<Fate> f(os::fates, os::fates + list.size()); ok(os::recycle_progress() == 1, "удаление закончилось"); os::recycle_done(); win::raise = was; return f;
}
struct Plain { u64 id, stamp; u32 dir, length; };
static int talk(const vector<std::pair<Plain, wide_>>& orders, vector<u8>& said, u32 hello = 0x52425053, int count_ = -1, DWORD parent = GetCurrentProcessId(), const wchar_t* tail = L"0123456789abcdef0123456789abcdef") {  // сами говорим с помощником, в том числе ерунду
    const wide_ name = wide_(L"\\\\.\\pipe\\spacebro-") + tail; const HANDLE pipe = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_NOWAIT, 1, 65536, 65536, 0, nullptr); const HANDLE p = launch(L"--remove " + name + L" " + std::to_wstring(parent)); DWORD code = 99;
    for (int i = 0; i < 400 && WaitForSingleObject(p, 10) == WAIT_TIMEOUT; i++) if (ConnectNamedPipe(pipe, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED) break;
    DWORD mode = PIPE_WAIT, n; SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr); const u32 head[2] = {hello, count_ < 0 ? (u32)orders.size() : (u32)count_}; bool good = WriteFile(pipe, head, sizeof head, &n, nullptr);
    for (auto& o : orders) good = good && WriteFile(pipe, &o.first, sizeof o.first, &n, nullptr) && WriteFile(pipe, o.second.data(), (DWORD)o.second.size() * 2, &n, nullptr);
    for (u32 m[2]; good && ReadFile(pipe, m, sizeof m, &n, nullptr) && n == sizeof m;) if (m[0] == 2) { said.resize(m[1]); ReadFile(pipe, said.data(), m[1], &n, nullptr); break; }
    if (!good || said.empty()) { CloseHandle(pipe); WaitForSingleObject(p, 8000); } else { WaitForSingleObject(p, 8000); CloseHandle(pipe); } GetExitCodeProcess(p, &code); TerminateProcess(p, 98); CloseHandle(p); return (int)code;
}
static void rights() {
    const auto plant = [] { clear_folder(full()); make(L"закрыто"); for (const wchar_t* f : {L"а.bin", L"б.bin", L"в.bin"}) write(wide_(L"закрыто\\") + f, 90000, 1); write(L"свободно.bin", 90000, 1); write(L"пропал.bin", 90000, 1); CHECK(scan(rootUtf)); lock(L"закрыто", {L"а.bin", L"б.bin"}); };
    const auto all = [] { return vector<int>{by_name("свободно.bin"), by_name("а.bin"), by_name("б.bin"), by_name("пропал.bin")}; };
    fresh("Права: без них файлы остаются"); plant(); { const vector<Fate> f = recycle_as({by_name("а.bin"), by_name("б.bin")}, agree, false); ok(f[0] == RIGHTS && f[1] == RIGHTS && !raised && exists(L"закрыто\\а.bin") && exists(L"закрыто\\б.bin"), "%d %d, просили %d раз", f[0], f[1], raised); }
    { const vector<int> l = all(); os::weigh(l.data(), 4); bool sure = false; for (int i = 0; i < 300 && !sure; i++) { Sleep(5); os::weighed(&sure); } ok(sure && os::weighed() == 2, "прав не хватит для %d, а должно для 2", os::weighed()); os::weigh(l.data(), 1); for (sure = false; !sure;) { Sleep(5); os::weighed(&sure); } ok(!os::weighed(), "свободному файлу права не нужны"); CHECK(exists(L"свободно.bin")); }
    group("Права: человек отказался, помощник упал, пришёл чужой");
    { const vector<Fate> f = recycle_as({by_name("а.bin"), by_name("б.bin")}, decline); ok(f[0] == RIGHTS && f[1] == RIGHTS && raised == 1 && exists(L"закрыто\\а.bin"), "отказ: %d %d", f[0], f[1]); CHECK(raisedWith.rfind(L"--remove \\\\.\\pipe\\spacebro-", 0) == 0); }
    { const wide_ was = raisedWith; const ULONGLONG t = GetTickCount64(); const vector<Fate> f = recycle_as({by_name("а.bin")}, stumble); ok(f[0] == RIGHTS && exists(L"закрыто\\а.bin") && GetTickCount64() - t < 9000, "помощник упал: %d за %llu мс", f[0], GetTickCount64() - t); ok(was != raisedWith, "имя канала каждый раз новое"); }
    { const vector<Fate> f = recycle_as({by_name("а.bin")}, impostor); for (int i = 0; i < 300 && !InterlockedCompareExchange(&strangerGot, 0, 0); i++) Sleep(10); ok(f[0] == RIGHTS && exists(L"закрыто\\а.bin") && strangerGot == 1, "чужой на канале: %d, узнал %ld байт", f[0], strangerGot - 1); }
    group("Права: с ними всё уходит в корзину"); erase(L"пропал.bin"); { const vector<Fate> f = recycle_as(all(), agree); ok(f[0] == REMOVED && f[1] == REMOVED && f[2] == REMOVED && f[3] == ABSENT && raised == 1, "%d %d %d %d", f[0], f[1], f[2], f[3]); CHECK(!exists(L"свободно.bin") && !exists(L"закрыто\\а.bin") && !exists(L"закрыто\\б.bin") && exists(L"закрыто\\в.bin")); }
    { const vector<Fate> f = recycle_as({by_name("в.bin")}, agree); ok(f[0] == REMOVED && !raised, "права не нужны, и не спрашиваем: %d", f[0]); }
    fresh("Права: много файлов через помощника"); make(L"куча"); { vector<wide_> names; for (int i = 0; i < 60; i++) { names.push_back(L"ф" + std::to_wstring(i) + L".bin"); write(L"куча\\" + names.back(), 5000, 1); } CHECK(scan(rootUtf)); vector<int> l; for (auto& s : names) { l.push_back(by_name(utf(s).c_str())); locks.push_back(new Deny(L"куча\\" + s, DELETE)); } locks.push_back(new Deny(L"куча", FILE_DELETE_CHILD)); const vector<Fate> f = recycle_as(l, agree); int gone_ = 0; for (size_t i = 0; i < l.size(); i++) gone_ += f[i] == REMOVED && !exists((L"куча\\" + names[i]).c_str()); ok(gone_ == 60, "ушло %d из 60", gone_); }

    fresh("Права: помощник не верит на слово"); write(L"цель.bin", 90000, 1); make(L"папка"); CHECK(scan(rootUtf));
    { static wchar_t path[WIDE]; const int n = by_name("цель.bin"), k = win::long_path(n, path); const wide_ right(path, (size_t)k); const u64 id = win::ids[n]; vector<u8> said; CHECK(k > 0 && id);
      const auto one = [&](u64 i, u64 stamp, u32 dir, const wide_& p) { said.clear(); return talk({{{i, stamp, dir, (u32)p.size()}, p}}, said); };
      { const int code = one(id + 1, 0, 0, right); ok(code == 0 && said.size() == 1 && said[0] == CHANGED, "другой файл под тем же именем: код %d, ответов %d", code, (int)said.size()); } ok(one(id, 12345, 0, right) == 0 && said[0] == CHANGED, "файл изменился"); ok(one(id, 0, 1, right) == 0 && said[0] == CHANGED, "вместо папки файл"); ok(one(0, 0, 0, right) == 0 && said[0] == REFUSED, "без приметы"); ok(one(id, 0, 0, right.substr(4)) == 0 && said[0] == REFUSED, "путь без приставки"); ok(one(id, 0, 0, right.substr(0, right.size() - 8) + L"..\\цель.bin") == 0 && said[0] == REFUSED, "путь с переходом вверх"); ok(one(id, 0, 0, right + wide_(1, L'\0') + L"x") == 0 && said[0] == REFUSED, "нуль внутри пути");
      said.clear(); ok(talk({}, said, 0x11111111, 1) == 5, "чужое приветствие"); ok(talk({}, said, 0x52425053, 0) == 5, "пустой список"); ok(talk({}, said, 0x52425053, 20001) == 5, "слишком длинный список"); ok(talk({{{id, 0, 0, 40000}, L"x"}}, said) == 5, "слишком длинный путь"); ok(talk({}, said, 0x52425053, 1, GetCurrentProcessId() + 4) == 4, "номер процесса не тот"); ok(talk({}, said, 0x52425053, 1, GetCurrentProcessId(), L"0123456789abcdef0123456789ABCDEF") == 2, "чужое имя канала"); CHECK(said.empty() && exists(L"цель.bin"));
      for (const wchar_t* p : {L"\\\\?\\C:\\Windows\\x", L"\\\\?\\C:\\Windows\\System32\\a.dll", L"\\\\?\\C:\\Program Files", L"\\\\?\\C:\\Program Files\\Common Files\\x", L"\\\\?\\C:\\ProgramData\\Microsoft\\x", L"\\\\?\\C:\\Users", L"\\\\?\\C:\\", L"\\\\?\\UNC\\a\\b\\c", L"\\\\.\\C:\\x\\y", L"C:\\Temp\\x", L"\\\\?\\C:\\a\\..\\Windows", L""}) ok(!win::sane_order(p, lstrlenW(p)), "помощник не взял бы %s", utf(p).c_str());  // только читаем ответ
      ok(win::sane_order(right.c_str(), (int)right.size()) && !win::sane_order(right.c_str(), (int)right.size() - 1), "свой путь берёт"); }

    fresh("Права: что внутри папки мешает"); make(L"с закрытым"); write(L"с закрытым\\х.bin", 9000, 1); make(L"с занятым"); make(L"с занятым\\глубже"); write(L"с занятым\\глубже\\у.bin", 9000, 1); CHECK(scan(rootUtf));
    { const HANDLE h = CreateFileW(full(L"с занятым\\глубже\\у.bin").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); const Fate f = recycle(by_name("с занятым")); ok(f == LOCKED && exists(L"с занятым\\глубже\\у.bin"), "занятый файл глубоко: %d", f); CloseHandle(h); }
    { lock(L"с закрытым", {L"х.bin"}); const Fate f = recycle(by_name("с закрытым")); const bool there = exists(L"с закрытым\\х.bin"); ok(f == (there ? RIGHTS : REMOVED), "закрытый файл внутри: %d, на месте %d", f, there); if (there) unlock(); else { for (Deny* d : locks) { d->old = nullptr; delete d; } locks.clear(); } }

    group("Установленные программы"); { Label l; const ULONGLONG t = GetTickCount64(); CHECK(!os::installed("C:\\Program Files\\нет такой программы 8241", l)); const ULONGLONG spent = GetTickCount64() - t; ok(spent < 1500, "список читается %llu мс", spent); CHECK(!os::installed("C:\\Program Files", l) || l.n); int n = 0, bad = 0;
      HKEY key; if (!RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | KEY_WOW64_64KEY, &key)) { wchar_t k[260], v[700]; DWORD s = 260; for (DWORD i = 0; !RegEnumKeyExW(key, i, k, &s, nullptr, nullptr, nullptr, nullptr); i++, s = 260) { DWORD size = sizeof v; if (RegGetValueW(key, k, L"DisplayName", RRF_RT_REG_SZ, nullptr, v, &size) || !v[0]) continue; size = sizeof v; if (RegGetValueW(key, k, L"InstallLocation", RRF_RT_REG_SZ, nullptr, v, &size) || !v[0] || v[1] != L':' || lstrlenW(v) < 5) continue; n++; wide_ p = v; while (p.back() == L'\\') p.pop_back(); bad += !os::installed(utf(p).c_str(), l) || !l.n; } RegCloseKey(key); }
      ok(!bad, "не узнал %d программ из %d", bad, n); }
}
int wmain(int argc, wchar_t** argv) {
    if (const int code = win::serve_removal(GetCommandLineW()); code >= 0) return code;  // та же роль, что у готовой программы
    if (GetEnvironmentVariableW(L"SIAFU_SPACE_ASK", nullptr, 0)) { SetConsoleOutputCP(CP_UTF8); int v[20]; const char* p = os::start_path(); os::load_settings(v, 20); printf("%s", p ? p : "-"); if (os::demo) printf(" пример %d", os::system_language()); return 0; }
    start_tests(); if (argc < 2 || !own_root(argv[1])) { printf("Нужна своя папка C:\\Temp\\siafu-space-test-<номер>\\<имя>, её даёт test/run.sh\n"); return 2; } root = argv[1]; rootUtf = utf(root); CreateDirectoryW(root.c_str(), nullptr); SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", (root + L"-data").c_str());
    const ULONGLONG t0 = GetTickCount64(); static const struct { const char* name; void (*run)(); } PARTS[] = {{"machine", machine}, {"walking", walking}, {"interrupting", interrupting}, {"watching", watching}, {"changing", changing}, {"twins", twins}, {"removing", removing}, {"rights", rights}, {"table", table}, {"memory", memory}, {"starting", starting}};
    for (auto& p : PARTS) { bool want = argc < 3; for (int i = 2; i < argc; i++) want |= utf(argv[i]) == p.name; if (!want) continue; const ULONGLONG t = GetTickCount64(); p.run(); printf("%-13s %.1f с\n", p.name, (double)(GetTickCount64() - t) / 1000); fflush(stdout); }
    clear_folder(full()); printf("всего %.1f с\n", (double)(GetTickCount64() - t0) / 1000); return finish_tests();
}
