// Работа установщика с Windows. Правила простые: сначала всё распаковать рядом, потом поменять файлы местами, а если хоть один не дался, вернуть как было.
// Удаляются только файлы из своего списка setup.list. Чужое в папке программы остаётся на месте.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <propsys.h>
#include <compressapi.h>
#include <restartmanager.h>
#include <initializer_list>
#include "payload.h"
#include "setup.h"

extern HWND window;
void setup_quit() { DestroyWindow(window); }
const wchar_t* work::probe;
static const int ROOM = 1400;
struct W {
    wchar_t s[ROOM];
    W() { s[0] = 0; } W(const wchar_t* v) { lstrcpynW(s, v, ROOM); } W(const char* u) { if (!MultiByteToWideChar(CP_UTF8, 0, u, -1, s, ROOM)) s[0] = 0; }
    int n() const { return lstrlenW(s); }
    W& add(const wchar_t* v) { const int k = n(); lstrcpynW(s + k, v, ROOM - k); return *this; } W& add(const char* u) { return add(W(u).s); }
    template <class A> W operator+(A v) const { W t(s); return t.add(v); }
    operator const wchar_t*() const { return s; }
};
// Эти две библиотеки Windows ищет сначала рядом с программой, а установщик лежит в «Загрузках». Поэтому беру их сам и только из System32.
template <class F> static F system(const wchar_t* lib, const char* name) { const HMODULE m = LoadLibraryExW(lib, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); return m ? (F)(void*)GetProcAddress(m, name) : nullptr; }
#define CAB(name) static const auto name##_ = system<decltype(&name)>(L"cabinet.dll", #name)
#define RST(name) static const auto name##_ = system<decltype(&name)>(L"rstrtmgr.dll", #name)
static bool same(const wchar_t* a, const wchar_t* b) { return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL; }
static Path utf(const wchar_t* w) { char u[900]; if (WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, nullptr, nullptr) <= 0) u[0] = 0; return Path(u); }
static bool there(const wchar_t* p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static bool plain_dir(const wchar_t* p) { const DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY && !(a & FILE_ATTRIBUTE_REPARSE_POINT); }
static bool good_name(const wchar_t* p) {  // путь внутри папки программы: без диска, без выхода наверх, без потоков
    if (!*p || *p == L'\\' || *p == L'/') return false;
    for (const wchar_t* q = p; *q; q++) { if (*q == L':' || *q == L'/' || *q < 32) return false; if (*q == L'.' && q[1] == L'.' && (q == p || q[-1] == L'\\') && (!q[2] || q[2] == L'\\')) return false; }
    return lstrlenW(p) < 600;
}

// ---------- Груз ----------
static const BYTE* cargo; static u64 cargoSize; static const Trailer* tail; static const BYTE* list_;
static u64 sum_of(const BYTE* p, u64 n) { u64 h = 14695981039346656037ull; u64 i = 0; for (; i + 8 <= n; i += 8) { u64 v; memcpy(&v, p + i, 8); h = (h ^ v) * 1099511628211ull; h ^= h >> 32; } for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
const wchar_t* work::self;
#ifdef PROBE
void work::stand_in(Path& show) { static wchar_t at_[600], text[600]; if (GetEnvironmentVariableW(L"SIAFU_SETUP_PROBE", at_, 600)) probe = at_; else ExitProcess(9); if (GetEnvironmentVariableW(L"SIAFU_SETUP_SHOW", text, 600)) show = utf(text); }
#endif
static W me() { if (work::self) return W(work::self); W p; GetModuleFileNameW(nullptr, p.s, ROOM); return p; }
static W up(W p) { int k = p.n(); while (k > 3 && p.s[k - 1] != L'\\') k--; p.s[k > 3 ? k - 1 : 3] = 0; return p; }
void work::begin() {
    if (cargo) return;
    const HANDLE f = CreateFileW(me(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER size; if (f == INVALID_HANDLE_VALUE || !GetFileSizeEx(f, &size)) return;
    const HANDLE m = CreateFileMappingW(f, nullptr, PAGE_READONLY, 0, 0, nullptr); cargo = m ? (const BYTE*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : nullptr; cargoSize = (u64)size.QuadPart; if (m) CloseHandle(m); CloseHandle(f); if (!cargo) return;
    u64 end = cargoSize; const auto* dos = (const IMAGE_DOS_HEADER*)cargo; const auto* pe = (const IMAGE_NT_HEADERS64*)(cargo + dos->e_lfanew); if (const DWORD at = pe->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY].VirtualAddress; at && at < end) end = at;  // подпись дописывают в самый конец
    for (u64 k = 0; k < 16 && end > sizeof(Trailer) + k; k++) {
        const auto* t = (const Trailer*)(cargo + end - sizeof(Trailer) - k); Trailer c; memcpy(&c, t, sizeof c);
        if (memcmp(c.magic, MAGIC, 8) || c.version != 1 || c.index + c.indexSize > end || c.stub > c.index || sum_of(cargo + c.index, c.indexSize) != c.indexSum) continue;
        static Trailer keep; keep = c; tail = &keep; list_ = cargo + c.index; break;
    }
}
bool work::empty() { return !tail; }
u64 work::weight() { return tail ? tail->total + tail->stub : 0; }

// ---------- Что уже стоит ----------
static W probe_key() { W k(work::probe); for (wchar_t* p = k.s; *p; p++) if (*p == L'\\' || *p == L':') *p = L'-'; return W(L"Software\\SiafuSetupProbe\\") + k.s; }  // у каждой проверки свой раздел
static HKEY hive(bool all, W& path) { if (work::probe) { path = (probe_key() + (all ? L"\\all\\" : L"\\me\\")) + path.s; return HKEY_CURRENT_USER; } return all ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER; }
static W record() { return W(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\") + PRODUCT.id; }
static bool read(bool all, W key, const wchar_t* name, W& out) { const HKEY h = hive(all, key); DWORD size = sizeof out.s - 2; out.s[0] = 0; return !RegGetValueW(h, key, name, RRF_RT_REG_SZ, nullptr, out.s, &size) && out.s[0]; }
static bool write(bool all, W key, const wchar_t* name, const wchar_t* v) { const HKEY h = hive(all, key); return !RegSetKeyValueW(h, key, name, REG_SZ, v, (DWORD)(lstrlenW(v) + 1) * 2); }
static bool write(bool all, W key, const wchar_t* name, DWORD v) { const HKEY h = hive(all, key); return !RegSetKeyValueW(h, key, name, REG_DWORD, &v, 4); }
static void wipe_key(bool all, W key) { const HKEY h = hive(all, key); RegDeleteTreeW(h, key); RegDeleteKeyW(h, key); }
static void wipe_value(bool all, W key, const wchar_t* name) { const HKEY h = hive(all, key); RegDeleteKeyValueW(h, key, name); }
static const wchar_t RUN_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"; static const wchar_t* const MENUS[] = {L"Software\\Classes\\Directory\\shell\\", L"Software\\Classes\\Drive\\shell\\", L"Software\\Classes\\Directory\\Background\\shell\\"};
static W special(const KNOWNFOLDERID& id, const wchar_t* name) { if (work::probe) return (W(work::probe) + L"\\") + name; wchar_t* p = nullptr; W out; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) out = W(p); CoTaskMemFree(p); return out; }
static W run_name() { return W(PRODUCT.appId ? PRODUCT.appId : PRODUCT.id); }  // под этим именем автозапуск ведёт и сама программа
static W desk(bool all) { return (special(all ? FOLDERID_PublicDesktop : FOLDERID_Desktop, all ? L"desktop-all" : L"desktop") + L"\\" + PRODUCT.id) + L".lnk"; }
static W menu_(bool all) { return (special(all ? FOLDERID_CommonPrograms : FOLDERID_Programs, all ? L"start-all" : L"start") + L"\\" + PRODUCT.id) + L".lnk"; }
static W own_data() { return special(PRODUCT.roaming ? FOLDERID_RoamingAppData : FOLDERID_LocalAppData, L"data") + L"\\" + PRODUCT.data; }
static W leads_to(const wchar_t* lnk) {
    W out; IShellLinkW* l = nullptr; IPersistFile* f = nullptr; if (!there(lnk) || FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) return out;
    if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f))) && SUCCEEDED(f->Load(lnk, STGM_READ))) l->GetPath(out.s, ROOM, nullptr, SLGP_RAWPATH);
    if (f) f->Release();
    l->Release(); return out;
}
static bool old_one(W& folder, W& remover, W& version) {  // стоит версия от прежнего установщика, только у этого человека
    if (!PRODUCT.oldKey) return false;
    const W key = W(L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\") + PRODUCT.oldKey; W line; if (!read(false, key, L"UninstallString", line) || line.s[0] != L'"' || !read(false, key, L"DisplayVersion", version)) return false;
    remover = W(line.s + 1); int k = 0; while (remover.s[k] && remover.s[k] != L'"') k++; remover.s[k] = 0; folder = up(remover); return there(remover) && folder.n() > 8 && same(remover.s + folder.n() + 1, W(PRODUCT.oldRemover));
}
void work::look(Found& out, const char* only) {  // only: нужна именно эта папка
    out = Found(); const W want(only ? only : ""); for (const bool all : {false, true}) {
        W folder, version, how; if (!read(all, record(), L"InstallLocation", folder) || !read(all, record(), L"DisplayVersion", version) || !there(folder + L"\\setup.list") || (only && !same(folder, want))) continue;
        out.there = true; out.all = all; out.folder = utf(folder); out.version = Str<40>(utf(version).s); const W exe = (folder + L"\\") + PRODUCT.exe;
        out.desktop = same(leads_to(desk(all)), exe); out.start = same(leads_to(menu_(all)), exe); out.menu = read(all, W(MENUS[0]) + PRODUCT.id, L"", how); out.autostart = read(all, RUN_KEY, run_name(), how); out.kinds = read(all, W(L"Software\\RegisteredApplications"), W(PRODUCT.id), how); return;
    }
    W at_, remover, version; if (!only && old_one(at_, remover, version)) { out.old = true; out.version = Str<40>(utf(version).s); out.folder = utf(at_); const W exe = (at_ + L"\\") + PRODUCT.exe; out.desktop = same(leads_to(desk(false)), exe); out.start = out.menu = out.kinds = true; W how; out.autostart = read(false, RUN_KEY, run_name(), how); }
    if (only && there(want + L"\\setup.list")) { out.there = true; out.folder = Path(only); }  // запись в Windows пропала, а файлы есть
}
void work::folder_for(bool all, Path& out) { if (probe) { out = utf(W(probe) + (all ? L"\\all\\" : L"\\me\\") + PRODUCT.id); return; } out = utf(((all ? special(FOLDERID_ProgramFiles, L"") : special(FOLDERID_LocalAppData, L"") + L"\\Programs") + L"\\") + PRODUCT.id); }
static W standing(W p) { while (p.n() > 3 && !there(p)) p = up(p); return p; }  // ближайшая папка, которая уже есть
bool work::room(const char* folder, u64& left, bool& closed) {
    const W up = standing(W(folder)); ULARGE_INTEGER mine; left = 0; closed = false; if (!GetDiskFreeSpaceExW(up, &mine, nullptr, nullptr)) return false;
    left = mine.QuadPart; wchar_t given[32]; if (probe && GetEnvironmentVariableW(L"SIAFU_SETUP_FREE", given, 32)) { left = 0; for (const wchar_t* p = given; *p; p++) left = left * 10 + (u64)(*p - L'0'); }
    const HANDLE h = CreateFileW(up, FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); closed = h == INVALID_HANDLE_VALUE; if (!closed) CloseHandle(h);
    return true;
}
bool work::pick(Path& out) {
    IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return false;
    DWORD flags = 0; d->GetOptions(&flags); d->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); IShellItem* item = nullptr; bool ok = false; if (SUCCEEDED(SHCreateItemFromParsingName(standing(W(out.s)), nullptr, IID_PPV_ARGS(&item)))) { d->SetFolder(item); item->Release(); item = nullptr; }
    if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&item))) {
        wchar_t* w = nullptr; if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &w)) && lstrlenW(w) < 700) { W p(w); const W id(PRODUCT.id); const int n = p.n(), k = id.n(); if (!(n > k && p.s[n - k - 1] == L'\\' && same(p.s + n - k, id))) { if (p.s[n - 1] != L'\\') p.add(L"\\"); p.add(id.s); } out = utf(p); ok = true; }  // выбрали «D:\Программы»: ставим в «D:\Программы\SpaceBro»
        CoTaskMemFree(w); item->Release();
    }
    d->Release(); return ok;
}
int work::windows_language() { const LANGID l = PRIMARYLANGID(GetUserDefaultUILanguage()); return l == LANG_UKRAINIAN ? UK : l == LANG_RUSSIAN || l == LANG_BELARUSIAN || l == LANG_KAZAK ? RU : EN; }
const u32* work::icon(int size, u32 back) {
    const HICON i = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, 0); if (!i) return nullptr;
    BITMAPINFO b = {}; b.bmiHeader.biSize = sizeof b.bmiHeader; b.bmiHeader.biWidth = size; b.bmiHeader.biHeight = -size; b.bmiHeader.biPlanes = 1; b.bmiHeader.biBitCount = 32; void* px = nullptr; const HDC dc = CreateCompatibleDC(nullptr); const HBITMAP m = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &px, nullptr, 0); if (!m) return nullptr;
    const HGDIOBJ old = SelectObject(dc, m); const HBRUSH paint = CreateSolidBrush(RGB(back >> 24, back >> 16 & 255, back >> 8 & 255)); const RECT r = {0, 0, size, size}; FillRect(dc, &r, paint); DrawIconEx(dc, 0, 0, i, size, size, 0, nullptr, DI_NORMAL); GdiFlush();
    u32* out = (u32*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)size * (SIZE_T)size * 4); for (int k = 0; out && k < size * size; k++) { const u32 c = ((const u32*)px)[k]; out[k] = (c & 255) << 16 | (c & 0xff00) | (c >> 16 & 255) | 0xff000000; }
    SelectObject(dc, old); DeleteObject(m); DeleteObject(paint); DeleteDC(dc); DestroyIcon(i); return out;
}

// ---------- Ход работы ----------
static LONG stage_, part; static const char* said; static work::Plan plan; static work::Found gone; static bool dropSettings; static LONG closing, cancelled; static HANDLE worker;
work::Stage work::stage() { return (Stage)InterlockedCompareExchange(&stage_, 0, 0); }
float work::done() { return (float)InterlockedCompareExchange(&part, 0, 0) / 10000.f; }
const char* work::note() { return said; }
static void wake() { PostMessageW(window, WM_APP, 0, 0); }
static void at(float v, const char* what = nullptr) { InterlockedExchange(&part, (LONG)(v * 10000)); if (what) said = what; wake(); }
static void turn(work::Stage s) { InterlockedExchange(&stage_, s); wake(); }
static bool fail(const char* why) { said = why; turn(work::FAILED); return false; }
static void wipe(const W& dir, int depth = 0) {  // только своя временная папка, по ссылкам не хожу
    if (!plain_dir(dir) || depth > 30) return;
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(dir + L"\\*", &f); if (h != INVALID_HANDLE_VALUE) { do { if (!lstrcmpW(f.cFileName, L".") || !lstrcmpW(f.cFileName, L"..")) continue; const W p = (dir + L"\\") + f.cFileName; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) { wipe(p, depth + 1); continue; } if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); if (!DeleteFileW(p)) RemoveDirectoryW(p); } while (FindNextFileW(h, &f)); FindClose(h); }
    if (!RemoveDirectoryW(dir)) { SetFileAttributesW(dir, FILE_ATTRIBUTE_NORMAL); RemoveDirectoryW(dir); }
}
static bool make_dirs(const W& path) { W p = path; for (int i = 3; p.s[i]; i++) if (p.s[i] == L'\\') { p.s[i] = 0; CreateDirectoryW(p, nullptr); p.s[i] = L'\\'; } return CreateDirectoryW(p, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS; }
static void folders_for(const W& file) { make_dirs(up(file)); }
static bool solid(const W& folder, const wchar_t* name) {  // по дороге к файлу нет ссылок, которые увели бы в чужое место
    W p(name); for (int k = 0; p.s[k]; k++) if (p.s[k] == L'\\') { p.s[k] = 0; const DWORD a = GetFileAttributesW((folder + L"\\") + p.s); p.s[k] = L'\\'; if (a == INVALID_FILE_ATTRIBUTES) return true; if (a & FILE_ATTRIBUTE_REPARSE_POINT || !(a & FILE_ATTRIBUTE_DIRECTORY)) return false; }
    return true;
}
static void prune_dirs(const W& folder, const wchar_t* name) { W p(name); for (int k = p.n(); k > 0; k--) if (p.s[k] == L'\\') { p.s[k] = 0; if (!RemoveDirectoryW((folder + L"\\") + p.s)) return; } }  // опустевшие папки, пустая удаляется только пустой

static int users_of(const W& exe, DWORD* pids, int most) {  // кто держит программу открытой
    RST(RmStartSession); RST(RmRegisterResources); RST(RmGetList); RST(RmEndSession); if (!RmStartSession_ || !RmRegisterResources_ || !RmGetList_ || !RmEndSession_) return 0;
    DWORD session; WCHAR key[CCH_RM_SESSION_KEY + 1] = {}; int n = 0; if (RmStartSession_(&session, 0, key)) return 0;
    LPCWSTR files[] = {exe.s}; UINT need = 0, got = 64; static RM_PROCESS_INFO info[64]; DWORD why; if (!RmRegisterResources_(session, 1, files, 0, nullptr, 0, nullptr) && !RmGetList_(session, &need, &got, info, &why)) for (UINT i = 0; i < got && n < most; i++) pids[n++] = info[i].Process.dwProcessId;
    RmEndSession_(session); return n;
}
static BOOL CALLBACK ask_to_close(HWND h, LPARAM to) { DWORD pid; GetWindowThreadProcessId(h, &pid); const DWORD* p = (const DWORD*)to; for (int i = 1; i <= (int)p[0]; i++) if (p[i] == pid && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) PostMessageW(h, WM_CLOSE, 0, 0); return TRUE; }
static bool launch(const W& exe, const wchar_t* args) { W line = ((W(L"\"") + exe.s) + L"\" ") + args; STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p; if (!CreateProcessW(exe, line.s, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return false; CloseHandle(p.hThread); CloseHandle(p.hProcess); return true; }
static void force_closed(const W& exe, const DWORD* pids) {  // просили по-хорошему, прошло шесть секунд. Закрываю только процессы этого самого файла
    for (DWORD i = 1; i <= pids[0]; i++) { const HANDLE p = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]); W at_; DWORD n = ROOM; if (p && QueryFullProcessImageNameW(p, 0, at_.s, &n) && same(at_, exe)) TerminateProcess(p, 0); if (p) CloseHandle(p); }
}
static bool wait_closed(const W& exe) {
    u64 asked = 0; DWORD pids[65]; for (;;) {
        if (!there(exe) || !(pids[0] = (DWORD)users_of(exe, pids + 1, 64))) { if (work::stage() == work::OPEN_APP) turn(work::WORKING); return true; }
        if (work::stage() != work::OPEN_APP) turn(work::OPEN_APP);
        if (InterlockedExchange(&cancelled, 0)) return false;
        if (asked && GetTickCount64() - asked > 6000) { force_closed(exe, pids); asked = 0; }
        if (InterlockedExchange(&closing, 0)) { asked = GetTickCount64(); if (PRODUCT.quit) launch(exe, W(PRODUCT.quit)); else EnumWindows(ask_to_close, (LPARAM)pids); }
        Sleep(200);
    }
}
void work::close_app() { InterlockedExchange(&closing, 1); }
void work::rest() { InterlockedExchange(&cancelled, 1); if (worker) { WaitForSingleObject(worker, 3000); CloseHandle(worker); worker = nullptr; } InterlockedExchange(&stage_, REST); InterlockedExchange(&cancelled, 0); InterlockedExchange(&closing, 0); InterlockedExchange(&part, 0); said = nullptr; }

struct Files { W* name; int n = 0, cap = 0; bool add(const wchar_t* s) { if (n == cap) { const int big = cap ? cap * 2 : 256; W* more = (W*)HeapAlloc(GetProcessHeap(), 0, sizeof(W) * (SIZE_T)big); if (!more) return false; for (int i = 0; i < n; i++) more[i] = name[i]; if (name) HeapFree(GetProcessHeap(), 0, name); name = more; cap = big; } name[n++] = W(s); return true; } void clear() { if (name) HeapFree(GetProcessHeap(), 0, name); name = nullptr; n = cap = 0; } };
static void read_list(const W& folder, Files& out) {  // первая строка это версия, дальше файлы
    out.clear(); const HANDLE f = CreateFileW(folder + L"\\setup.list", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size; if (GetFileSizeEx(f, &size) && size.QuadPart < 8 << 20) { const DWORD n = (DWORD)size.QuadPart; char* b = (char*)HeapAlloc(GetProcessHeap(), 0, n + 1); DWORD got = 0; if (b && ReadFile(f, b, n, &got, nullptr)) { b[got] = 0; bool first = true; for (char* p = b; *p;) { char* e = p; while (*e && *e != '\n') e++; const char was = *e; *e = 0; if (!first) { const W w(p); if (good_name(w)) out.add(w); } first = false; p = was ? e + 1 : e; } } if (b) HeapFree(GetProcessHeap(), 0, b); }
    CloseHandle(f);
}
static bool save(const W& path, const void* p, DWORD n) { const HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD got = 0; if (f == INVALID_HANDLE_VALUE) return false; const bool ok = !n || (WriteFile(f, p, n, &got, nullptr) && got == n); CloseHandle(f); return ok; }
static bool unpack(const W& to, Files& names) {  // груз в папку to, имена по порядку
    const BYTE* p = list_; u32 blocks; memcpy(&blocks, p, 4); p += 4; const BYTE* where = p; p += (u64)blocks * sizeof(Block); u32 files; memcpy(&files, p, 4); p += 4; if (files != tail->files) return false;
    CAB(CreateDecompressor); CAB(Decompress); CAB(CloseDecompressor); if (!CreateDecompressor_ || !Decompress_ || !CloseDecompressor_) return false;
    DECOMPRESSOR_HANDLE d = nullptr; if (!CreateDecompressor_(COMPRESS_ALGORITHM_LZMS, nullptr, &d)) return false;
    BYTE* b = (BYTE*)VirtualAlloc(nullptr, BLOCK, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); bool ok = b != nullptr; HANDLE f = INVALID_HANDLE_VALUE; u64 left = 0, total = 0; u32 seen = 0;
    const auto next = [&]() -> bool {  // открыть следующий файл, пустые сразу закрываются
        while (!left && seen < files) {
            if (f != INVALID_HANDLE_VALUE) { CloseHandle(f); f = INVALID_HANDLE_VALUE; }
            u64 size; u32 n; memcpy(&size, p, 8); memcpy(&n, p + 8, 4); p += 12; char name[2000]; if (n >= sizeof name) return false;
            memcpy(name, p, n); name[n] = 0; p += n; const W w(name); if (!good_name(w) || !names.add(w)) return false;
            const W path = (to + L"\\") + w.s; folders_for(path); f = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return false;
            left = size; seen++;
        }
        return true;
    };
    for (u32 i = 0; i < blocks && ok; i++) {
        Block k; memcpy(&k, where + i * sizeof k, sizeof k); SIZE_T got = 0; ok = k.at + k.packed <= tail->index && k.plain <= BLOCK && sum_of(cargo + k.at, k.packed) == k.sum && Decompress_(d, (void*)(cargo + k.at), k.packed, b, k.plain, &got) && got == k.plain;
        for (u32 at_ = 0; ok && at_ < k.plain;) { ok = next() && left; if (!ok) break; const u32 n = (u32)min((u64)(k.plain - at_), left); DWORD wrote = 0; ok = WriteFile(f, b + at_, n, &wrote, nullptr) && wrote == n; at_ += n; left -= n; total += n; at(.04f + .82f * (float)((double)total / (double)max(tail->total, (u64)1)), "Распаковываю"); }
    }
    ok = ok && next() && !left && seen == files && total == tail->total; if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (b) VirtualFree(b, 0, MEM_RELEASE);
    CloseDecompressor_(d); return ok;
}
static bool shortcut(const W& lnk, const W& exe, const W& folder) {
    folders_for(lnk); IShellLinkW* l = nullptr; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)))) return false;
    l->SetPath(exe); l->SetWorkingDirectory(folder); l->SetDescription(W(PRODUCT.about.now())); l->SetIconLocation(exe, 0); IPropertyStore* store = nullptr;
    if (PRODUCT.appId && SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&store)))) { static const PROPERTYKEY ID = {{0x9f4c2855, 0x9f79, 0x4b39, {0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3}}, 5}; W id(PRODUCT.appId); PROPVARIANT v = {}; v.vt = VT_LPWSTR; v.pwszVal = id.s; store->SetValue(ID, v); store->Commit(); store->Release(); }
    IPersistFile* f = nullptr; bool ok = SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f))) && SUCCEEDED(f->Save(lnk, TRUE)); if (f) f->Release();
    l->Release(); return ok;
}
static void drop_shortcut(const W& lnk, const W& folder) { const W to = leads_to(lnk); const int n = folder.n(); if (to.n() > n && CompareStringOrdinal(to, n, folder, n, TRUE) == CSTR_EQUAL && to.s[n] == L'\\') DeleteFileW(lnk); }  // чужой ярлык с тем же именем не трогаю
static void menus(bool all, bool on, const W& exe) {
    for (int i = 0; i < 3; i++) {
        const W key = W(MENUS[i]) + PRODUCT.id; if (!on) { wipe_key(all, key); continue; }
        write(all, key, L"", W(PRODUCT.folders.now())); write(all, key, L"Icon", (W(L"\"") + exe.s) + L"\",0"); write(all, key + L"\\command", L"", ((W(L"\"") + exe.s) + L"\" \"") + (i == 2 ? L"%V\"" : L"%1\""));
    }
}
static void kinds(bool all, bool on, const W& exe) {  // «Открыть с помощью» и список в «Приложениях по умолчанию». Саму программу по умолчанию не меняю
    if (!PRODUCT.kinds) return;
    const W soft(L"Software\\"), file = ((soft + L"Classes\\") + PRODUCT.id) + L".File", app = (soft + L"Classes\\Applications\\") + PRODUCT.exe, own = soft + PRODUCT.id, can = own + L"\\Capabilities", list = soft + L"RegisteredApplications", name(PRODUCT.id);
    wipe_key(all, file); wipe_key(all, app); wipe_key(all, own); wipe_value(all, list, name); if (!on) return;
    const W icon = (W(L"\"") + exe.s) + L"\",0", run = (W(L"\"") + exe.s) + L"\" \"%1\""; write(all, file, L"", name); write(all, file + L"\\DefaultIcon", L"", icon); write(all, file + L"\\shell\\open\\command", L"", run);
    write(all, app, L"FriendlyAppName", name); write(all, app + L"\\shell\\open\\command", L"", run); write(all, can, L"ApplicationName", name); write(all, can, L"ApplicationDescription", W(PRODUCT.about.now())); write(all, can, L"ApplicationIcon", icon);
    for (const char* p = PRODUCT.kinds; *p;) { Str<24> k("."); while (*p && *p != ' ') k.add(*p++); while (*p == ' ') p++; write(all, app + L"\\SupportedTypes", W(k.s), L""); write(all, can + L"\\FileAssociations", W(k.s), (name + L".File")); }
    write(all, list, name, can);
}
static int drop_old(const W& remover, const W& folder, const wchar_t* spare) {  // прежняя программа удаления сама убирает свои файлы и ярлыки. Ключи те же, с какими её зовёт свой установщик: --updated значит «данные человека не трогать». Ответ: 1 убрала, 0 не смогла и всё оставила, -1 программу не закрыли
    const W exe = (folder + L"\\") + PRODUCT.exe, copy = W(spare) + L"\\old-uninstaller.exe"; if (!wait_closed(exe)) return -1;
    if (!CopyFileW(remover, copy, FALSE)) return 0;  // только копией: свой файл она держит открытым, поэтому из собственной папки не уберёт ничего и молча отступит
    for (int i = 0; i < 4 && there(exe); i++) {
        Sleep(i ? 500 : 0); W line = ((W(L"\"") + copy.s) + L"\" /S /KEEP_APP_DATA /currentuser --updated _?=") + folder.s; STARTUPINFOW s = {}; s.cb = sizeof s; PROCESS_INFORMATION p; if (!CreateProcessW(copy, line.s, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, spare, &s, &p)) break;
        const DWORD w = WaitForSingleObject(p.hProcess, 60000); CloseHandle(p.hThread); CloseHandle(p.hProcess); if (w != WAIT_OBJECT_0) break;
    }
    if (there(exe)) return 0;
    DeleteFileW(remover); RemoveDirectoryW(folder); return 1;
}
static int take_files(const W& folder, float from, float span) {  // только файлы из списка. Сколько не поддалось
    Files names = {}; read_list(folder, names); int stuck = 0;
    for (int i = 0; i < names.n; i++) { const W p = (folder + L"\\") + names.name[i].s; if (!solid(folder, names.name[i])) continue; for (int k = 0; k < 15 && there(p) && !DeleteFileW(p); k++) { SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); Sleep(k ? 100 : 0); } if (there(p)) stuck++; if (span > 0) at(from + span * (float)(i + 1) / (float)max(1, names.n)); }
    for (int i = 0; i < names.n; i++) prune_dirs(folder, names.name[i]);
    if (!stuck) DeleteFileW(folder + L"\\setup.list");
    names.clear(); RemoveDirectoryW(folder); return stuck;  // папка уйдёт, только если пуста
}
static void take_traces(bool all, const W& folder) {  // запись в Windows, меню папок, автозапуск и ярлыки
    wipe_key(all, record()); menus(all, false, W()); kinds(all, false, W()); wipe_value(all, RUN_KEY, run_name()); wipe_key(all, W(L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + PRODUCT.exe); drop_shortcut(desk(all), folder); drop_shortcut(menu_(all), folder);
}
static void forget_variable() {  // переменная ведёт в стёртую папку: без неё та программа вернётся к обычному месту
    W v; const W data = own_data(); const int n = data.n(); if (!PRODUCT.points || !read(false, W(L"Environment"), W(PRODUCT.points), v) || v.n() <= n || CompareStringOrdinal(v, n, data, n, TRUE) != CSTR_EQUAL || v.s[n] != L'\\') return;
    wipe_value(false, W(L"Environment"), W(PRODUCT.points)); if (!work::probe) SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment", SMTO_ABORTIFHUNG, 1000, nullptr);
}
static DWORD WINAPI install_all(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); W oldAt, oldRemover, oldVersion; const bool old_ = old_one(oldAt, oldRemover, oldVersion);
    const W folder(plan.folder.s), stage = folder + (old_ && same(oldAt, folder) ? L".siafu-setup" : L"\\.siafu-setup"), fresh = stage + L"\\new", old = stage + L"\\old", exe = (folder + L"\\") + PRODUCT.exe; Files names = {}, before = {};
    W was[2]; for (const bool all : {false, true}) if (read(all, record(), L"InstallLocation", was[all]) && !there(was[all] + L"\\setup.list")) was[all] = W();  // где программа стояла до этого
    const auto run = [&]() -> bool {
        at(.01f, "Готовлю место"); if (!tail) return fail("Файл установщика повреждён. Скачай его ещё раз.");
        if (folder.n() < 4 || folder.s[1] != L':' || !make_dirs(folder)) return fail("В эту папку нельзя записать. Выбери другую.");
        if (!wait_closed(exe) || (old_ && !wait_closed((oldAt + L"\\") + PRODUCT.exe))) return fail("Остановлено. Ничего не изменилось.");
        for (const W& w : was) if (w.s[0] && !same(w, folder) && !wait_closed((w + L"\\") + PRODUCT.exe)) return fail("Остановлено. Ничего не изменилось.");
        wipe(stage); if (!CreateDirectoryW(stage, nullptr) || !CreateDirectoryW(fresh, nullptr) || !CreateDirectoryW(old, nullptr)) return fail("В эту папку нельзя записать. Выбери другую.");
        SetFileAttributesW(stage, FILE_ATTRIBUTE_HIDDEN); ULARGE_INTEGER left; if (GetDiskFreeSpaceExW(folder, &left, nullptr, nullptr) && left.QuadPart < work::weight() + (8u << 20)) return fail("На диске не хватило места. Прежняя версия не тронута.");
        if (!unpack(fresh, names)) { const DWORD e = GetLastError(); return fail(e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL ? "На диске не хватило места. Прежняя версия не тронута." : "Файл установщика повреждён. Скачай его ещё раз."); }
        // Список своих файлов и программа удаления: это тот же установщик, но без груза.
        if (!names.add(L"Uninstall.exe") || !save(fresh + L"\\Uninstall.exe", cargo, (DWORD)tail->stub)) return fail("На диске не хватило места. Прежняя версия не тронута.");
        { char* b = (char*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(names.n + 2) * 2000); int n = 0; if (!b) return fail("На диске не хватило места. Прежняя версия не тронута."); for (const char* p = PRODUCT.version; *p; p++) b[n++] = *p; b[n++] = '\n'; for (int i = 0; i < names.n; i++) { const Path u = utf(names.name[i]); memcpy(b + n, u.s, (size_t)u.n); n += u.n; b[n++] = '\n'; } const bool ok = save(fresh + L"\\setup.list", b, (DWORD)n); HeapFree(GetProcessHeap(), 0, b); if (!ok) return fail("На диске не хватило места. Прежняя версия не тронута."); }
        names.add(L"setup.list"); read_list(folder, before); if (old_) { at(.87f, "Убираю прежнюю версию"); const int gone_ = drop_old(oldRemover, oldAt, stage); if (gone_ < 0) return fail("Остановлено. Ничего не изменилось."); if (!gone_ && same(oldAt, folder)) return fail("Не смог заменить файлы: их держит другая программа. Прежняя версия не тронута."); make_dirs(folder); }
        if (!wait_closed(exe)) return fail("Остановлено. Ничего не изменилось.");
        at(.88f, "Ставлю на место"); int moved = 0; bool good = true;
        for (int i = 0; i < names.n && good; i++) good = solid(folder, names.name[i]);
        for (; moved < names.n && good; moved++) {
            const W to = (folder + L"\\") + names.name[moved].s; wchar_t num[16]; wsprintfW(num, L"\\%d", moved); const W away = old + num; folders_for(to);
            if (there(to) && !MoveFileExW(to, away, 0)) { good = false; break; }
            if (!MoveFileExW((fresh + L"\\") + names.name[moved].s, to, 0)) { if (there(away)) MoveFileExW(away, to, 0); good = false; break; }
        }
        if (!good) {  // возвращаю всё, что успел поменять
            at(.5f, "Возвращаю как было"); for (int i = moved - 1; i >= 0; i--) { const W to = (folder + L"\\") + names.name[i].s; wchar_t num[16]; wsprintfW(num, L"\\%d", i); const W away = old + num; DeleteFileW(to); if (there(away)) MoveFileExW(away, to, 0); else prune_dirs(folder, names.name[i]); }
            return fail("Не смог заменить файлы: их держит другая программа. Прежняя версия не тронута.");
        }
        for (int i = 0; i < before.n; i++) { bool keep = false; for (int k = 0; k < names.n && !keep; k++) keep = same(before.name[i], names.name[k]); if (!keep && solid(folder, before.name[i])) { DeleteFileW((folder + L"\\") + before.name[i].s); prune_dirs(folder, before.name[i]); } }  // от прежней версии ничего лишнего
        at(.95f, "Добавляю ярлыки"); const bool all = plan.all; lang = plan.lang;
        for (const bool a : {false, true}) if (was[a].s[0] && (a != all || !same(was[a], folder))) { const bool moved_ = !same(was[a], folder); if (moved_ && take_files(was[a], 0, 0)) continue; take_traces(a, was[a]); }  // переехала в другую папку или из «для меня» в «для всех»: прежняя не остаётся второй копией
        if (plan.desktop) shortcut(desk(all), exe, folder); else drop_shortcut(desk(all), folder);
        if (plan.start) shortcut(menu_(all), exe, folder); else drop_shortcut(menu_(all), folder);
        if (*PRODUCT.folders.ru) menus(all, plan.menu, exe);
        kinds(all, plan.kinds, exe);
        if (PRODUCT.autostart) { if (plan.autostart) write(all, RUN_KEY, run_name(), ((W(L"\"") + exe.s) + L"\" ") + PRODUCT.autoArgs); else wipe_value(all, RUN_KEY, run_name()); }
        const W paths = W(L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\") + PRODUCT.exe; write(all, paths, L"", exe); write(all, paths, L"Path", folder);
        const W r = record(), un = (W(L"\"") + folder.s) + L"\\Uninstall.exe\""; SYSTEMTIME t; GetLocalTime(&t); wchar_t day[16]; wsprintfW(day, L"%04d%02d%02d", t.wYear, t.wMonth, t.wDay);
        bool listed = write(all, r, L"DisplayName", W(PRODUCT.id)) && write(all, r, L"DisplayVersion", W(PRODUCT.version)) && write(all, r, L"InstallLocation", folder) && write(all, r, L"UninstallString", un); write(all, r, L"QuietUninstallString", un + L" /S"); write(all, r, L"DisplayIcon", exe); write(all, r, L"Publisher", L"Siafu"); write(all, r, L"URLInfoAbout", W(PRODUCT.site)); write(all, r, L"HelpLink", W(PRODUCT.site)); write(all, r, L"InstallDate", day); write(all, r, L"EstimatedSize", (DWORD)(work::weight() / 1024)); write(all, r, L"NoModify", 1ul); write(all, r, L"NoRepair", 1ul);
        const W data = own_data(); make_dirs(data); static const char* const CODE[] = {"ru", "uk", "en"}; if (PRODUCT.many && lang == work::windows_language()) DeleteFileW(data + L"\\language"); else save(data + L"\\language", CODE[lang], 2);  // язык, который выбрали здесь, программа подхватит при первом запуске
        if (!work::probe) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
        at(.98f, "Прибираю за собой"); wipe(stage); if (!listed) return fail("Windows не дала записать программу в список установленных.");
        at(1); turn(work::DONE); return true;
    };
    if (!run()) wipe(stage);
    names.clear(); before.clear(); CoUninitialize(); return 0;
}
static DWORD WINAPI remove_all(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); const W folder(gone.folder.s), exe = (folder + L"\\") + PRODUCT.exe; at(.05f, "Готовлю место");
    if (!wait_closed(exe)) fail("Остановлено. Ничего не изменилось.");
    else {
        at(.1f, "Убираю"); const int stuck = take_files(folder, .1f, .7f);
        for (const bool all : {false, true}) { W at_; if (read(all, record(), L"InstallLocation", at_) && same(at_, folder)) take_traces(all, folder); }
        kinds(false, false, W());  // могла записаться и сама, из своих настроек
        if (dropSettings) { forget_variable(); wipe(W(L"\\\\?\\") + own_data()); }  // \\?\ для длинных путей
        if (!work::probe) SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
        said = stuck ? "Часть файлов занята другой программой, они остались в папке." : nullptr; at(1); turn(work::DONE);
    }
    CoUninitialize(); return 0;
}
static void start(LPTHREAD_START_ROUTINE what) { if (worker) CloseHandle(worker); InterlockedExchange(&stage_, work::WORKING); InterlockedExchange(&part, 0); said = nullptr; worker = CreateThread(nullptr, 4 << 20, what, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr); if (!worker) InterlockedExchange(&stage_, work::FAILED); }
void work::install(const Plan& p) { plan = p; start(install_all); }
static bool raise_(const wchar_t* args) {
    if (work::probe) return false;  // проверки и снимки прав администратора не просят никогда
    SHELLEXECUTEINFOW i = {}; i.cbSize = sizeof i; i.fMask = SEE_MASK_NOASYNC; i.hwnd = window; i.lpVerb = L"runas"; const W exe = me(); i.lpFile = exe; i.lpParameters = args; i.nShow = SW_SHOWNORMAL; return ShellExecuteExW(&i);
}
static const wchar_t* const LANGS[] = {L"ru", L"uk", L"en"};
void work::remove(const Found& f, bool settings) {
    if (f.all && !boss() && !probe) { const W args = ((((W(L"--go --lang ") + LANGS[lang]) + (settings ? L" --settings" : L"")) + L" --remove \"") + f.folder.s) + L"\""; if (raise_(args)) { later = setup_quit; } else { said = "Остановлено. Ничего не изменилось."; InterlockedExchange(&stage_, FAILED); } return; }
    gone = f; dropSettings = settings; start(remove_all);
}
bool work::raise(const Plan& p) { const W args = ((((((((W(L"--go --lang ") + LANGS[p.lang]) + (p.all ? L" --all" : L"")) + (p.desktop ? L"" : L" --no-desktop")) + (p.start ? L"" : L" --no-start")) + (p.menu ? L"" : L" --no-menu")) + (p.kinds ? L"" : L" --no-kinds")) + (p.autostart ? L" --autostart" : L"")) + L" --to \"" + p.folder.s) + L"\""; return raise_(args); }
bool work::boss() { static int known = -1; if (known < 0) { HANDLE t; TOKEN_ELEVATION e = {}; DWORD got; known = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t) && GetTokenInformation(t, TokenElevation, &e, sizeof e, &got) && e.TokenIsElevated; } return known; }
void work::open_app() { const W exe = (W(plan.folder.s) + L"\\") + PRODUCT.exe; if (boss()) ShellExecuteW(window, L"open", L"explorer.exe", (W(L"\"") + exe.s) + L"\"", nullptr, SW_SHOWNORMAL); else launch(exe, L""); }  // через Проводник программа открывается без наших прав
void work::open_site() { ShellExecuteW(window, L"open", W(PRODUCT.site), nullptr, nullptr, SW_SHOWNORMAL); }
void work::open_folder() { ShellExecuteW(window, L"open", W(plan.folder.s), nullptr, nullptr, SW_SHOWNORMAL); }

// ---------- Командная строка ----------
// /S тихо, /D=папка куда, --all для всех, --no-desktop --no-start --no-menu --no-kinds --autostart --lang ru, --remove папка
void work::read_line(const wchar_t* line, Start& s) {
    int n = 0; LPWSTR* a = CommandLineToArgvW(line, &n); s.plan.lang = -1;
    for (int i = 1; a && i < n; i++) {
        const auto is = [&](const wchar_t* k) { return same(a[i], k); };
        if (is(L"/S") || is(L"--quiet")) s.quiet = true; else if (is(L"--go")) s.go = true; else if (is(L"--all")) s.plan.all = true; else if (is(L"--no-desktop")) s.plan.desktop = false; else if (is(L"--no-start")) s.plan.start = false; else if (is(L"--no-menu")) s.plan.menu = false; else if (is(L"--no-kinds")) s.plan.kinds = false; else if (is(L"--autostart")) s.plan.autostart = true; else if (is(L"--settings")) s.settings = true;
        else if (is(L"--lang") && i + 1 < n) { i++; for (int k = 0; k < 3; k++) if (same(a[i], LANGS[k])) s.plan.lang = k; } else if (is(L"--to") && i + 1 < n) s.plan.folder = utf(a[++i]); else if (is(L"--remove") && i + 1 < n) { s.removing = true; s.plan.folder = utf(a[++i]); }
        else if (CompareStringOrdinal(a[i], min(3, lstrlenW(a[i])), L"/D=", 3, TRUE) == CSTR_EQUAL) { s.plan.folder = utf(a[i] + 3); for (int k = i + 1; k < n; k++) s.plan.folder.add(' ').add(utf(a[k]).s); break; }
    }
    if (a) LocalFree(a);
    while (s.plan.folder.n > 3 && s.plan.folder.s[s.plan.folder.n - 1] == '\\') s.plan.folder.pop();
}
int work::quiet(const Start& s) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Found f; look(f, s.removing ? s.plan.folder.s : nullptr);
    if (s.removing) { if (!f.there) return 2; if (f.all && !boss() && !probe) return ERROR_ELEVATION_REQUIRED; gone = f; dropSettings = s.settings; start(remove_all); }
    else {
        if (empty()) return 2;
        Plan p = s.plan; if (!p.folder.n) { if (f.there) { p.folder = f.folder; p.all = f.all; } else folder_for(p.all, p.folder); } if (p.lang < 0) p.lang = windows_language();
        if (f.there || f.old) { p.desktop &= f.desktop; p.start &= f.start; p.menu &= f.menu; p.kinds &= f.kinds; p.autostart |= f.autostart; }  // тихое обновление оставляет всё, как настроил человек
        if (p.all && !boss() && !probe) return ERROR_ELEVATION_REQUIRED;
        install(p);
    }
    for (int asked = 0; WaitForSingleObject(worker, 100) == WAIT_TIMEOUT;) if (stage() == OPEN_APP) { if (!(asked++ % 50)) close_app(); if (asked > 200) InterlockedExchange(&cancelled, 1); }  // программу прошу закрыться, через 20 секунд сдаюсь
    return stage() == DONE ? 0 : 1;
}
// Программа удаления лежит в той самой папке, которую убирает. Поэтому работает её копия из временной папки.
// Открытый файл стереть нельзя, так что последняя копия ждёт там следующего запуска или перезагрузки.
static void drop_copies(const wchar_t* temp) { WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW(W(temp) + L"siafu-????????????????.exe", &f); if (h == INVALID_HANDLE_VALUE) return; do if (lstrlenW(f.cFileName) == 26) DeleteFileW(W(temp) + f.cFileName); while (FindNextFileW(h, &f)); FindClose(h); }
bool work::step_out(Start& s) {
    wchar_t temp[MAX_PATH + 2], name[64]; const DWORD n = GetTempPathW(MAX_PATH + 1, temp); if (!n || n > MAX_PATH) temp[0] = 0; if (temp[0]) drop_copies(temp); if (!empty() || s.removing) return false;
    const W self = me(); s.removing = true; s.plan.folder = utf(up(self)); if (!temp[0]) return false;
    LARGE_INTEGER t; QueryPerformanceCounter(&t); wsprintfW(name, L"siafu-%08x%08x.exe", GetCurrentProcessId() * 2654435761u, t.LowPart); const W copy = W(temp) + name; if (!CopyFileW(self, copy, TRUE)) return false;
    MoveFileExW(copy, nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);  // получится только с правами администратора
    W line = ((W(L"\"") + copy.s) + L"\"") + (s.quiet ? L" /S" : L""); if (s.settings) line.add(L" --settings"); line.add(L" --remove \"").add(s.plan.folder.s).add(L"\"");
    STARTUPINFOW i = {}; i.cb = sizeof i; PROCESS_INFORMATION p; const bool ok = CreateProcessW(copy, line.s, nullptr, nullptr, FALSE, 0, nullptr, temp, &i, &p); if (ok) { AllowSetForegroundWindow(p.dwProcessId); CloseHandle(p.hThread); CloseHandle(p.hProcess); } return ok;
}
