// Готовый SpaceBro.exe целиком: какие библиотеки он берёт, нет ли внутри личного, переживает ли плохие настройки и странные адреса, закрывается ли сам.
// exe.exe <папка проверки> <SpaceBro.exe> <подложенная библиотека>
#include "base.h"

static string file_of(const wchar_t* path) {
    const HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return ""; string s((size_t)GetFileSize(f, nullptr), 0); DWORD n = 0; ReadFile(f, s.data(), (DWORD)s.size(), &n, nullptr); CloseHandle(f); return s;
}
static void inside_of(const string& exe) {
    group("Что внутри файла"); if (!ok(exe.size() > 200000 && exe.size() < 1000000, "размер %zu", exe.size())) return;
    const auto* nt = (const IMAGE_NT_HEADERS64*)(exe.data() + ((const IMAGE_DOS_HEADER*)exe.data())->e_lfanew); const IMAGE_SECTION_HEADER* part = IMAGE_FIRST_SECTION(nt);
    const auto at = [&](DWORD rva) { for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) if (rva >= part[i].VirtualAddress && rva < part[i].VirtualAddress + part[i].SizeOfRawData) return exe.data() + part[i].PointerToRawData + (rva - part[i].VirtualAddress); return (const char*)nullptr; };
    for (const WORD bit : {IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE, IMAGE_DLLCHARACTERISTICS_NX_COMPAT, IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA}) ok(nt->OptionalHeader.DllCharacteristics & bit, "нет защиты %x", bit);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) ok(!(part[i].Characteristics & IMAGE_SCN_MEM_WRITE && part[i].Characteristics & IMAGE_SCN_MEM_EXECUTE), "часть %.8s можно и писать, и исполнять", (const char*)part[i].Name);
    // Эти библиотеки Windows сама берёт только из своей папки. Остальное программа грузит по полному пути, когда уже работает.
    static const std::set<string> KNOWN = {"ADVAPI32.dll", "GDI32.dll", "KERNEL32.dll", "msvcrt.dll", "ole32.dll", "SHELL32.dll", "USER32.dll"}; int seen = 0;
    for (const auto* d = (const IMAGE_IMPORT_DESCRIPTOR*)at(nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress); d && d->Name; d++, seen++) ok(KNOWN.count(at(d->Name)), "лишняя библиотека %s", at(d->Name));
    ok(seen >= 6, "библиотек %d", seen);
    wchar_t user[200] = L"", here[600] = L"", machine[200] = L""; GetEnvironmentVariableW(L"USERNAME", user, 200); GetCurrentDirectoryW(600, here); GetEnvironmentVariableW(L"COMPUTERNAME", machine, 200);
    for (const wide_& w : {wide_(user), wide_(here), wide_(machine)}) if (w.size() > 3) ok(exe.find(utf(w)) == string::npos && exe.find(string((const char*)w.data(), w.size() * 2)) == string::npos, "внутри файла видно «%s»", utf(w).c_str());
    for (const char* s : {"\\Users\\", "/Users/", "test/", "C:/Temp"}) ok(exe.find(s) == string::npos, "внутри файла видно «%s»", s);
}

struct Run { PROCESS_INFORMATION p = {}; HWND w = nullptr; };
static wide_ dataDir;
static Run start(const wide_& args, int wait = 12000) {
    Run r; STARTUPINFOW s = {}; s.cb = sizeof s; s.dwFlags = STARTF_USESHOWWINDOW; s.wShowWindow = SW_SHOWNOACTIVATE; const wide_ exe = root + L"\\SpaceBro.exe"; wide_ line = L"\"" + exe + L"\" " + args; SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", dataDir.c_str());
    if (!ok(CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, root.c_str(), &s, &r.p), "не запустилась, код %lu", GetLastError())) return r;
    struct Want { DWORD pid; HWND found; } want = {r.p.dwProcessId, nullptr};
    wait_until([&] { EnumWindows([](HWND h, LPARAM l) -> BOOL { DWORD pid; GetWindowThreadProcessId(h, &pid); Want& q = *(Want*)l; if (pid == q.pid && IsWindowVisible(h)) { q.found = h; return FALSE; } return TRUE; }, (LPARAM)&want); return want.found || WaitForSingleObject(r.p.hProcess, 0) == WAIT_OBJECT_0; }, wait, 15);
    r.w = want.found; if (r.w) SetWindowPos(r.w, HWND_BOTTOM, -4000, 60, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE); return r;  // человеку не мешаем
}
static void tap(const Run& r, int x, int y) { const float k = (float)GetDpiForWindow(r.w) / 96; const LPARAM at = MAKELPARAM((int)((float)x * k), (int)((float)y * k)); PostMessageW(r.w, WM_MOUSEMOVE, 0, at); Sleep(30); PostMessageW(r.w, WM_LBUTTONDOWN, 1, at); Sleep(40); PostMessageW(r.w, WM_LBUTTONUP, 0, at); Sleep(160); }
static void close(Run& r, const char* what) {
    DWORD code = 1; DWORD_PTR answer; ok(r.w && SendMessageTimeoutW(r.w, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 4000, &answer), "%s: окна нет или не отвечает", what); if (r.w) PostMessageW(r.w, WM_CLOSE, 0, 0);
    const bool gone = WaitForSingleObject(r.p.hProcess, 8000) == WAIT_OBJECT_0; GetExitCodeProcess(r.p.hProcess, &code); ok(gone && !code, "%s: %s, код %lx", what, gone ? "закрылась" : "не закрылась", code);
    if (!gone) TerminateProcess(r.p.hProcess, 1);  // только та копия, которую запустили сами
    CloseHandle(r.p.hProcess); CloseHandle(r.p.hThread); r = {};
}
static string planted() { string s; WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((root + L"\\*.loaded").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do s += utf(f.cFileName) + " "; while (FindNextFileW(h, &f)); FindClose(h); } return s; }

int wmain(int argc, wchar_t** argv) {
    start_tests(); if (argc < 4 || !own_root(argv[1])) { printf("нужны папка проверки, программа и подложенная библиотека\n"); return 2; }
    root = argv[1]; rootUtf = utf(root); CreateDirectoryW(root.c_str(), nullptr); dataDir = root + L"\\data"; inside_of(file_of(argv[2]));

    group("Подложенные библиотеки"); ok(CopyFileW(argv[2], (root + L"\\SpaceBro.exe").c_str(), FALSE), "копия программы");
    for (const wchar_t* n : {L"advapi32", L"apphelp", L"bcrypt", L"bcryptprimitives", L"cfgmgr32", L"clbcatq", L"combase", L"comctl32", L"coremessaging", L"coreuicomponents", L"cryptbase", L"cryptsp", L"d2d1", L"d3d10warp", L"d3d11", L"dbghelp", L"dcomp", L"dwmapi", L"dwrite", L"dxcore", L"dxgi", L"edputil", L"gdi32", L"iertutil", L"imm32", L"kernel.appcore", L"kernel32", L"linkinfo", L"mpr", L"msctf", L"msimg32", L"msvcrt", L"netapi32", L"ntmarta", L"ntshrui", L"ole32", L"oleacc", L"oleaut32", L"powrprof", L"profapi", L"propsys", L"rpcrt4", L"rsaenh", L"secur32", L"setupapi", L"shcore", L"shell32", L"shlwapi", L"sspicli", L"textinputframework", L"textshaping", L"umpdc", L"urlmon", L"user32", L"userenv", L"uxtheme", L"version", L"wldp", L"windows.storage", L"windowscodecs", L"winmm", L"winsta", L"wintypes", L"ws2_32"}) CopyFileW(argv[3], (root + L"\\" + n + L".dll").c_str(), FALSE);
    { Run r = start(L"--demo --ru"); for (const int y : {163, 206, 249, 120}) tap(r, 90, y); close(r, "показ на выдуманном диске"); ok(planted().empty(), "загрузила %s", planted().c_str()); }

    group("Настоящая папка"); make(L"files"); for (int i = 0; i < 40; i++) write(L"files\\файл " + std::to_wstring(i) + L".jpg", 20000 + i * 900, i); write(L"files\\копия.jpg", 20000 + 39 * 900, 39);
    { const ULONGLONG t = GetTickCount64(); Run r = start(L"\"" + root + L"\\files\""); const ULONGLONG took = GetTickCount64() - t; ok(r.w && took < 3000, "окно открылось за %llu мс", took); Sleep(500); tap(r, 90, 206); Sleep(700); tap(r, 90, 120); close(r, "своя папка"); ok(planted().empty(), "загрузила %s", planted().c_str()); int left = 0; for (int i = 0; i < 40; i++) left += exists(L"files\\файл " + std::to_wstring(i) + L".jpg"); ok(left == 40, "файлов было 40, стало %d", left); }
    { Run a = start(L"\"" + root + L"\\files\""), b = start(L"\"" + root + L"\\files\""); close(a, "первое из двух окон"); close(b, "второе из двух окон"); }

    group("Странный запуск"); const wide_ longOne(20000, L'я');
    vector<Run> open; vector<string> what; for (const wide_& args : {wide_(L"Q:\\нет такого"), wide_(L"\"\" \"\""), wide_(L"--demo --ru \xd83d\xdc00 --en"), wide_(L"\\\\?\\"), wide_(L"con"), L"\"" + longOne + L"\"", wide_(L"%USERPROFILE%\\*.*")}) { open.push_back(start(args)); what.push_back(utf(args.substr(0, 40))); }
    for (size_t i = 0; i < open.size(); i++) close(open[i], what[i].c_str());

    group("Испорченные настройки"); vector<wide_> kept; { WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((dataDir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) kept.push_back(f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); } }
    ok(!kept.empty(), "настройки не сохранились");
    open.clear(); const wide_ usual = dataDir;
    for (int i = 0; i < 6; i++) { const wide_ spoiled = L"data " + std::to_wstring(i); make(spoiled); for (const wide_& n : kept) { string s; const int size = i == 0 ? 0 : i == 1 ? 3 : between(20, 90000); for (int k = 0; k < size; k++) s += (char)(i == 2 ? 255 : i == 3 ? '9' : dice()); write(spoiled + L"\\" + n, s); } dataDir = root + L"\\" + spoiled; open.push_back(start(L"\"" + root + L"\\files\"")); if (i % 2) tap(open.back(), 90, 249); }
    for (size_t i = 0; i < open.size(); i++) close(open[i], ("испорченные настройки " + std::to_string(i)).c_str());
    dataDir = usual;
    return finish_tests();
}
