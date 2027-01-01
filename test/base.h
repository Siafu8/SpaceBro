// Общее для проверок: счёт, случайные числа, временные файлы. Ответ всегда считается вторым, независимым способом.
// Проверки пишут и удаляют только внутри C:\Temp\siafu-space-test-<номер>. Это проверяется перед каждым удалением, а не принимается на веру.
#pragma once
#include "../space.win.h"
#include "count.h"
#include <objbase.h>
#include <shlwapi.h>
#include <winioctl.h>
#include <aclapi.h>
typedef std::wstring wide_;
HWND window; namespace gfx { float scale() { return 1; } }

static LONG WINAPI fell(EXCEPTION_POINTERS* e) { printf("УПАЛО [%s], код %08lx, место для addr2line: 0x%llx\n", groups.empty() ? "начало" : groups.back().name, e->ExceptionRecord->ExceptionCode, (u64)e->ExceptionRecord->ExceptionAddress - (u64)GetModuleHandleW(nullptr) + 0x140000000ull); fflush(stdout); TerminateProcess(GetCurrentProcess(), 3); return 0; }
static void start_tests() { SetConsoleOutputCP(CP_UTF8); setvbuf(stdout, nullptr, _IOFBF, 1 << 16); SetUnhandledExceptionFilter(fell); SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }

static string utf(const wide_& w) { string s(w.size() * 4 + 8, 0); s.resize((size_t)win::to_utf8(w.c_str(), (int)w.size(), s.data(), (int)s.size())); return s; }
static wide_ wide(const string& s) { wide_ w(s.size() + 8, 0); w.resize((size_t)win::to_wide(s.c_str(), w.data(), (int)w.size())); return w; }

// ---------- Дерево руками ----------
static int dir(int parent, const char* name) { return add_node(parent, name, 0, true, 0); }
static int put(int parent, const char* name, u64 mb, int age) { return add_node(parent, name, mb << 20, false, os::today() - age); }
static string path_text(int n) { static Path p; return n >= 0 && path_of(n, p) ? p.s : ""; }
static bool alive(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == GONE) return false; return true; }
static int find_path(const string& path) { for (int i = 0; i < count; i++) if (alive(i) && path_text(i) == path) return i; return -1; }
static int by_name(const char* s) { for (int i = 0; i < count; i++) if (!strcmp(name_of(i), s) && alive(i)) return i; return -1; }

// ---------- Своя папка на диске ----------
static wide_ root; static string rootUtf;  // C:\Temp\siafu-space-test-<номер>\<часть>
static bool own_root(const wide_& path) {  // это точно наша временная папка
    static const wide_ START = L"C:\\Temp\\siafu-space-test-"; if (path.compare(0, START.size(), START)) return false;
    size_t i = START.size(); const size_t digits = i; while (i < path.size() && path[i] >= L'0' && path[i] <= L'9') i++;
    return i > digits && i + 1 < path.size() && path[i] == L'\\' && (path + L"\\").find(L"\\..\\") == wide_::npos && path.find(L'/') == wide_::npos && path.back() != L'\\';
}
static wide_ full(const wide_& rel = L"") { return L"\\\\?\\" + root + (rel.empty() ? L"" : L"\\" + rel); }
static string under(const char* rel) { return rootUtf + "\\" + rel; }
static void make(const wide_& rel) { CreateDirectoryW(full(rel).c_str(), nullptr); }
static void write(const wide_& rel, const string& data, int age = 0) {
    const HANDLE f = CreateFileW(full(rel).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (f == INVALID_HANDLE_VALUE) { printf("не создал %s, код %lu\n", utf(rel).c_str(), GetLastError()); return; }
    DWORD n; for (size_t at = 0; at < data.size(); at += n) if (!WriteFile(f, data.data() + at, (DWORD)std::min<size_t>(data.size() - at, 1 << 24), &n, nullptr) || !n) break;
    if (age) { FILETIME t; GetSystemTimeAsFileTime(&t); ULARGE_INTEGER v; v.LowPart = t.dwLowDateTime; v.HighPart = t.dwHighDateTime; v.QuadPart -= 864000000000ull * (u64)age; t = {v.LowPart, v.HighPart}; SetFileTime(f, nullptr, nullptr, &t); }
    CloseHandle(f);
}
static string blob(int bytes, int fill) { string s((size_t)bytes, (char)fill); for (size_t i = 0; i < s.size(); i += 65536) s[i] = (char)(i >> 12); return s; }
static void write(const wide_& rel, int bytes, int fill, int age = 0) { write(rel, blob(bytes, fill), age); }
static string read(const wide_& rel) { const HANDLE f = CreateFileW(full(rel).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (f == INVALID_HANDLE_VALUE) return "<нет>"; string s((size_t)GetFileSize(f, nullptr), 0); DWORD n = 0; ReadFile(f, s.data(), (DWORD)s.size(), &n, nullptr); CloseHandle(f); return s; }
static bool exists(const wide_& rel) { return GetFileAttributesW(full(rel).c_str()) != INVALID_FILE_ATTRIBUTES; }
static void erase(const wide_& rel) { DeleteFileW(full(rel).c_str()); }
static void clear_folder(const wide_& path) {  // path с \\?\ впереди. По ссылкам не ходим, убираем саму ссылку
    if (path.compare(0, 4, L"\\\\?\\") || !own_root(path.substr(4))) return;
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { const wide_ n = f.cFileName; if (n == L"." || n == L"..") continue; const wide_ p = path + L"\\" + n; if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) clear_folder(p); RemoveDirectoryW(p.c_str()); } else DeleteFileW(p.c_str()); } while (FindNextFileW(h, &f));
    FindClose(h);
}
static void junction(const wide_& link, const wide_& target) {  // ссылка на другую папку, тоже нашу
    make(link); const wide_ to = target.empty() ? root : root + L"\\" + target, real = L"\\??\\" + to;
    struct { DWORD tag; WORD length, reserved, realAt, realSize, shownAt, shownSize; wchar_t text[1200]; } r = {}; DWORD n = 0; const HANDLE h = CreateFileW(full(link).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    r.tag = IO_REPARSE_TAG_MOUNT_POINT; r.realSize = (WORD)(real.size() * 2); r.shownAt = (WORD)(r.realSize + 2); r.shownSize = (WORD)(to.size() * 2); memcpy(r.text, real.c_str(), r.realSize); memcpy(r.text + real.size() + 1, to.c_str(), r.shownSize); r.length = (WORD)(r.realSize + r.shownSize + 12);
    ok(DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &r, 8u + r.length, nullptr, 0, &n, nullptr), "не вышло сделать ссылку %s, код %lu", utf(link).c_str(), GetLastError()); CloseHandle(h);
}
struct Deny {  // на время запрещает всем часть прав на свой файл, потом возвращает как было
    wide_ path; PACL old = nullptr, now = nullptr; PSECURITY_DESCRIPTOR whole_ = nullptr;
    Deny(const wide_& rel, DWORD rights) : path(root + L"\\" + rel) {
        BYTE id[SECURITY_MAX_SID_SIZE]; DWORD n = sizeof id; CreateWellKnownSid(WinWorldSid, nullptr, id, &n); EXPLICIT_ACCESSW e = {}; e.grfAccessPermissions = rights; e.grfAccessMode = DENY_ACCESS; e.Trustee.TrusteeForm = TRUSTEE_IS_SID; e.Trustee.ptstrName = (wchar_t*)id;
        const bool good = own_root(path) && !GetNamedSecurityInfoW(path.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &old, nullptr, &whole_) && !SetEntriesInAclW(1, &e, old, &now) && !SetNamedSecurityInfoW(path.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, now, nullptr); ok(good, "не вышло закрыть доступ к %s", utf(rel).c_str());
    }
    ~Deny() { if (old) SetNamedSecurityInfoW(path.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, old, nullptr); LocalFree(now); LocalFree(whole_); }
};
static u64 room_of(const wide_& path) {  // сколько файл занимает, по словам самого файла
    const HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); FILE_STANDARD_INFO s = {}; GetFileInformationByHandleEx(h, FileStandardInfo, &s, sizeof s); CloseHandle(h); return (u64)s.AllocationSize.QuadPart;
}
struct Real { u64 size = 0; int files = 0, dirs = 0; std::map<string, u64> all; };  // все файлы и папки, второй способ: обычный обход
static void count_disk(const wide_& path, const string& name, Real& r) {
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do {
        const wide_ n = f.cFileName; if (n == L"." || n == L".." || f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        const string one = name + "\\" + utf(n); if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { r.dirs++; r.all[one] = 0; count_disk(path + L"\\" + n, one, r); continue; }
        const u64 s = room_of(path + L"\\" + n); r.files++; r.size += s; r.all[one] = s;
    } while (FindNextFileW(h, &f));
    FindClose(h);
}
static string differs() {  // чем дерево отличается от диска. Пусто: ничем. Звать под замком или когда дерево стоит
    Real r; count_disk(full(), rootUtf, r); size_t seen = 0;
    for (int i = 1; i < count; i++) {
        if (!alive(i)) continue;
        const string p = path_text(i); const auto it = r.all.find(p); if (it == r.all.end()) return "лишнее " + p;
        seen++; if (nodes[i].kin < 0 && nodes[i].size != it->second && !(it->second < 4096 && nodes[i].size <= 4096)) return p + ": " + std::to_string(nodes[i].size) + ", а на диске " + std::to_string(it->second);
    }
    return seen == r.all.size() ? "" : "в дереве " + std::to_string(seen) + ", а на диске " + std::to_string(r.all.size());
}
static bool wait_until(const std::function<bool()>& done, int ms = 15000, DWORD step = 2) { const ULONGLONG t = GetTickCount64(); while (!done()) { if (GetTickCount64() - t > (ULONGLONG)ms) return false; Sleep(step); } return true; }
static bool scanned() { return wait_until([] { return !os::scanning(); }, 40000); }
static bool scan(const string& what) { const Label r(what.c_str()); os::scan(&r, 1); return scanned(); }
static bool compared() { os::find_copies(); return wait_until([] { return os::copies_progress() >= 1; }, 30000); }
// Удаление в проверках идёт только через эту дверь. Путь собираем сами, без path_of: если он вышел за свою папку, программу даже не зовём.
static bool mine(int n) {
    if (n < 0 || n >= count) return false;
    string path; for (int p = n; p >= 0; p = nodes[p].parent) { const string s = name_of(p); if (!s.empty()) path = path.empty() ? s : s + "\\" + path; }
    return own_root(root) && path.size() > rootUtf.size() + 1 && !path.compare(0, rootUtf.size() + 1, rootUtf + "\\") && (path + "\\").find("\\..\\") == string::npos && path.find('/') == string::npos;
}
static vector<Fate> recycle(const vector<int>& list) {
    for (int n : list) if (!mine(n)) { ok(false, "проверка просит удалить не своё: %s", path_text(n).c_str()); return vector<Fate>(list.size(), NO_BIN); }
    os::recycle(list.data(), (int)list.size()); wait_until([] { return os::recycle_progress() >= 1; }, 60000); vector<Fate> f(os::fates, os::fates + list.size()); os::recycle_done(); return f;
}
static Fate recycle(int n) { return recycle(vector<int>{n})[0]; }
