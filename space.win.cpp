// Настоящий диск: обход в несколько потоков, наблюдение за изменениями, диски и Проводник.
#include "space.win.h"
#include <winioctl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

namespace demo { void fill(const Label* roots, int n); int drives(Drive* out); void find_copies(); const u32* picture(int n, int& w, int& h, u32& version); bool installed(const char* path, Label& name); }

namespace win {
int to_utf8(const wchar_t* w, int n, char* out, int cap) {
    int k = 0;
    for (int i = 0; i < n; i++) {
        u32 c = w[i]; if (k + 5 > cap) return -1;
        if (c < 0x80) { out[k++] = (char)c; continue; }
        if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && w[i + 1] >= 0xdc00 && w[i + 1] < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (w[++i] - 0xdc00); out[k++] = (char)(0xf0 | c >> 18); out[k++] = (char)(0x80 | (c >> 12 & 63)); }
        else if (c < 0x800) { out[k++] = (char)(0xc0 | c >> 6); out[k++] = (char)(0x80 | (c & 63)); continue; }
        else out[k++] = (char)(0xe0 | c >> 12);
        out[k++] = (char)(0x80 | (c >> 6 & 63)); out[k++] = (char)(0x80 | (c & 63));
    }
    out[k] = 0; return k;
}
int to_wide(const char* s, wchar_t* out, int cap) {
    int k = 0;
    while (*s) {
        u32 c = (u8)*s++; if (k + 3 > cap) { out[0] = 0; return 0; }
        const int more = c < 0x80 ? 0 : c >= 0xf0 && c < 0xf5 ? 3 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xc2 && c < 0xe0 ? 1 : -1; if (more < 0) { out[0] = 0; return 0; }
        if (more) c &= 63u >> more;
        for (int i = 0; i < more; i++) { if (((u8)*s & 0xc0) != 0x80) { out[0] = 0; return 0; } c = c << 6 | ((u8)*s++ & 63); }
        if (c >= 0x10000) { c -= 0x10000; out[k++] = (wchar_t)(0xd800 + (c >> 10)); out[k++] = (wchar_t)(0xdc00 + (c & 1023)); } else out[k++] = (wchar_t)c;
    }
    out[k] = 0; return k;
}
static int literal(const wchar_t* path, int n, wchar_t* out) {  // C:\x → \\?\C:\x, \\сервер\x → \\?\UNC\сервер\x
    const bool net = n > 2 && path[0] == L'\\' && path[1] == L'\\', done = net && n > 4 && path[2] == L'?' && path[3] == L'\\'; const wchar_t* head = done ? L"" : net ? L"\\\\?\\UNC" : L"\\\\?\\";
    int k = 0; while (*head) out[k++] = *head++;
    for (int i = net && !done ? 1 : 0; i < n && k < WIDE - 1; i++) out[k++] = path[i];
    out[k] = 0; return k;
}
int long_path(int node, wchar_t* out) { Path p; if (!path_of(node, p) || !p.n) return 0; static thread_local wchar_t w[WIDE]; const int n = to_wide(p.s, w, WIDE); return n ? literal(w, n, out) : 0; }
int day_of(FILETIME t) { const u64 v = (u64)t.dwHighDateTime << 32 | t.dwLowDateTime; return (int)(v / 864000000000ull) - 134774; }
void wake() { PostMessageW(window, WM_APP, 0, 0); }
SRWLOCK tree = SRWLOCK_INIT; u64* ids;
u64 face(wchar_t letter, u64 id) { if (!id) return 0; u64 h = id * 0x9e3779b97f4a7c15ull ^ (u64)((letter | 32) - L'a' + 1) * 0xc2b2ae3d27d4eb4full; h ^= h >> 29; return h ? h : 1; }
bool final_path(HANDLE h, wchar_t* out) { const DWORD n = GetFinalPathNameByHandleW(h, out, WIDE, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS); return n > 0 && n < (DWORD)WIDE; }
bool missing(const wchar_t* path) {
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) return false;
    const DWORD e = GetLastError(); return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}
bool start_thread(HANDLE& out, LPTHREAD_START_ROUTINE run, void* what) { if (out) CloseHandle(out); out = CreateThread(nullptr, 1 << 20, run, what, 0, nullptr); return out != nullptr; }
HMODULE system_library(const wchar_t* name) { return LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); }

static int data_folder(wchar_t* out, int cap) {
    const DWORD n = GetEnvironmentVariableW(L"SIAFU_SPACE_DATA", out, (DWORD)cap - 80); if (n && n < (DWORD)cap - 80) return (int)n;
    PWSTR local = nullptr; int k = 0; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) && lstrlenW(local) < cap - 80) { lstrcpyW(out, local); lstrcatW(out, L"\\SpaceBro"); k = lstrlenW(out); }
    CoTaskMemFree(local); return k;
}
static bool plain(HANDLE h, bool folder) {  // не ссылка и без вторых имён: пишем именно в свой файл
    BY_HANDLE_FILE_INFORMATION i; return GetFileInformationByHandle(h, &i) && !(i.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && !!(i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == folder && (folder || i.nNumberOfLinks == 1);
}
HANDLE own_file(const wchar_t* name, bool write) {
    wchar_t path[1200]; const int n = data_folder(path, 1100); if (!n) return INVALID_HANDLE_VALUE;
    if (write) CreateDirectoryW(path, nullptr);
    const HANDLE dir = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (dir == INVALID_HANDLE_VALUE) return dir;
    HANDLE f = INVALID_HANDLE_VALUE;
    if (plain(dir, true)) {
        path[n] = L'\\'; lstrcpynW(path + n + 1, name, 70); f = CreateFileW(path, write ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ, nullptr, write ? OPEN_ALWAYS : OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (f != INVALID_HANDLE_VALUE && !plain(f, false)) { CloseHandle(f); f = INVALID_HANDLE_VALUE; }
        if (f != INVALID_HANDLE_VALUE && write) SetEndOfFile(f);
    }
    CloseHandle(dir); return f;
}
bool rotating(wchar_t letter) {
    const wchar_t path[] = {L'\\', L'\\', L'.', L'\\', letter, L':', 0}; const HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    STORAGE_PROPERTY_QUERY q = {}; q.PropertyId = StorageDeviceSeekPenaltyProperty; q.QueryType = PropertyStandardQuery; DEVICE_SEEK_PENALTY_DESCRIPTOR d = {}; DWORD got = 0;
    const bool slow = DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, &d, sizeof d, &got, nullptr) && got >= sizeof d && d.IncursSeekPenalty; CloseHandle(h); return slow;
}
}
using namespace win;

namespace os {
bool demo = false;
void* reserve(u64 bytes) { return VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_READWRITE); }
bool commit(void* at, u64 bytes) { return VirtualAlloc(at, bytes, MEM_COMMIT, PAGE_READWRITE) != nullptr; }
int today() { static int d; if (!d) { FILETIME t; GetSystemTimeAsFileTime(&t); d = demo ? 20812 : day_of(t); } return d; }
char system_drive() { static char c; if (!c) { wchar_t w[MAX_PATH]; c = GetWindowsDirectoryW(w, MAX_PATH) ? (char)(w[0] | 32) : 'c'; } return c; }
static thread_local int held;
Guard::Guard() { if (!held++) AcquireSRWLockExclusive(&tree); }
Guard::~Guard() { if (!--held) ReleaseSRWLockExclusive(&tree); }

// ---------- Обход ----------
// Очередь папок общая. Каждый поток читает папку без замка, а в дерево добавляет одной пачкой сразу с суммами.
struct Job { int node, len; wchar_t* path; };
struct Queue { Job* list; int from, n, cap; };
static Queue nearby, deep;  // верхние папки идут первыми, чтобы карта сразу была узнаваемой
static CONDITION_VARIABLE more = CONDITION_VARIABLE_INIT;
static LONG busy, noAccess, workers, stopping, treeReady = 1, failure; static int waiting, threads, focus; static bool finished, partial, hasIds[26];
static int slot(wchar_t letter) { const int i = (letter | 32) - L'a'; return i >= 0 && i < 26 ? i : 25; }
int mostThreads = 16;
static bool off() { return InterlockedCompareExchange(&stopping, 0, 0) != 0; }

static bool put(Queue& q, const Job& j) {
    if (q.n == q.cap) { const int cap = q.cap ? q.cap * 2 : 4096; Job* list = (Job*)(q.list ? HeapReAlloc(GetProcessHeap(), 0, q.list, sizeof(Job) * (size_t)cap) : HeapAlloc(GetProcessHeap(), 0, sizeof(Job) * (size_t)cap)); if (!list) return false; q.list = list; q.cap = cap; }
    q.list[q.n++] = j; return true;
}
static void forget(Queue& q) { while (q.n > q.from) HeapFree(GetProcessHeap(), 0, q.list[--q.n].path); q.n = q.from = 0; }
static void push(Queue& q, int node, const wchar_t* base, int baseLen, const wchar_t* name, int n) {
    if (baseLen + n + 2 > WIDE) return;
    wchar_t* p = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(baseLen + n + 2) * 2); if (!p) return;
    memcpy(p, base, (size_t)baseLen * 2); int at = baseLen; if (n && at && p[at - 1] != L'\\') p[at++] = L'\\';
    memcpy(p + at, name, (size_t)n * 2); at += n; p[at] = 0; if (!put(q, {node, at, p})) HeapFree(GetProcessHeap(), 0, p);
}
static Job next_job() {  // под замком
    if (nearby.n > nearby.from) { const Job j = nearby.list[nearby.from++]; if (nearby.from == nearby.n) nearby.from = nearby.n = 0; return j; }
    if (focus > 0) for (int i = deep.n - 1, tries = 0; i >= 0 && tries < 48; i--, tries++) if (inside(deep.list[i].node, focus)) { const Job j = deep.list[i]; deep.list[i] = deep.list[--deep.n]; return j; }  // человек зашёл в папку: сначала досчитаем её
    return deep.list[--deep.n];
}
struct Found { u64 size, id; int name, wname, wlen, day; Type type; bool dir; u8 flag; };
struct Batch { Found* list; char* text; wchar_t* wtext; int most, textMost, wideMost, n, used, wused; wchar_t path[WIDE]; alignas(16) char raw[1 << 18]; };
static Batch* new_batch(int most) {
    const SIZE_T head = (sizeof(Batch) + 63) & ~(SIZE_T)63, list = sizeof(Found) * (SIZE_T)most, text = (SIZE_T)most * 200 + 4000, wide = (SIZE_T)most * 96 + 1000;
    char* at = (char*)VirtualAlloc(nullptr, head + list + wide * 2 + text, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!at) return nullptr;
    Batch* b = (Batch*)at; b->list = (Found*)(at + head); b->wtext = (wchar_t*)(at + head + list); b->text = at + head + list + wide * 2; b->most = most; b->textMost = (int)text - 1500; b->wideMost = (int)wide - 300; return b;
}

static bool keep_ids(int n) {  // под замком
    static u64 ready; if (!ids) ids = (u64*)reserve((u64)MAX_NODES * 8);
    while (ids && ready < ((u64)n + 1) * 8) { if (!commit((char*)ids + ready, 1 << 20)) return false; ready += 1 << 20; }
    return ids != nullptr;
}
static int insert(int parent, const Batch& b, const Found& f, Mix& sum, int& day) {  // под замком
    const int id = add_node(parent, b.text + f.name, f.size, f.dir, f.day, f.type); if (id < 0) return id;
    nodes[id].flag = f.flag; if (keep_ids(id)) ids[id] = f.id;
    day = max(day, f.day); if (f.dir) return id;
    sum.size += f.size; sum.type[f.type] += f.size; sum.age[age_of(f.day)] += f.size; sum.files++; if (sum.best < 0 || f.size > nodes[sum.best].size) sum.best = id;
    return id;
}
static void flush(Batch& b, const Job& job, Queue& to, bool top) {
    if (!b.n) return;
    Mix sum = {}; sum.best = -1; int day = 0, dirs = 0;
    AcquireSRWLockExclusive(&tree);
    for (int i = 0; i < b.n; i++) { const Found& f = b.list[i]; const int id = insert(job.node, b, f, sum, day); if (id >= 0 && f.dir) { push(to, id, job.path, job.len, b.wtext + f.wname, f.wlen); dirs++; } }
    pour(job.node, sum, day);
    ReleaseSRWLockExclusive(&tree);
    if (dirs && top) { if (dirs == 1) WakeConditionVariable(&more); else WakeAllConditionVariable(&more); }
    b.n = b.used = b.wused = 0;
}
// Записи о файлах с вторыми именами и у сжатых файлов врут про место. Спрашиваем сам файл.
static u64 ask_file(Batch& b, const Job& job, const wchar_t* name, int n, u64 length) {
    if (job.len + n + 2 > WIDE) return length;
    memcpy(b.path, job.path, (size_t)job.len * 2); int k = job.len; if (b.path[k - 1] != L'\\') b.path[k++] = L'\\';
    memcpy(b.path + k, name, (size_t)n * 2); b.path[k + n] = 0;
    const HANDLE h = CreateFileW(b.path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr); if (h == INVALID_HANDLE_VALUE) return length;
    FILE_STANDARD_INFO s; const bool ok = GetFileInformationByHandleEx(h, FileStandardInfo, &s, sizeof s); CloseHandle(h); return ok ? (u64)s.AllocationSize.QuadPart : length;
}
static void take(Batch& b, const Job& job, Queue& to, bool top, const wchar_t* name, int n, DWORD attr, DWORD tag, u64 length, u64 room, FILETIME t, u64 id) {
    if (n <= 0 || (name[0] == L'.' && (n == 1 || (n == 2 && name[1] == L'.')))) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT && tag & 0x20000000) return;  // ссылки ведут в другое место, дважды не считаем
    if (b.n == b.most || b.used > b.textMost || b.wused > b.wideMost) flush(b, job, to, top);
    const bool dir = attr & FILE_ATTRIBUTE_DIRECTORY, cloud = attr & (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_OFFLINE);
    if (!dir && !room && length && !cloud) room = length >= 65536 ? ask_file(b, job, name, n, length) : (length + 4095) & ~4095ull;
    Found& f = b.list[b.n]; const int used = to_utf8(name, n, b.text + b.used, 1400); if (used < 0) return;
    f = {dir ? 0 : room, id, b.used, b.wused, n, day_of(t), dir ? DIR : type_of(b.text + b.used, length), dir, (u8)(cloud && !room && !dir ? CLOUD : 0)};
    b.used += used + 1; b.n++; if (dir) { memcpy(b.wtext + b.wused, name, (size_t)n * 2); b.wused += n; }
}
// Читает одну папку. false: не открылась, причина в GetLastError.
static bool read_folder(Batch& b, const Job& job, Queue& to, bool top) {
    const HANDLE h = CreateFileW(job.path, FILE_LIST_DIRECTORY | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    const wchar_t letter = job.len > 5 && job.path[5] == L':' ? job.path[4] : 0; const bool faces = letter && hasIds[slot(letter)]; bool any = false, other = false;
    while (!off()) {
        if (!GetFileInformationByHandleEx(h, FileIdBothDirectoryInfo, b.raw, sizeof b.raw)) { const DWORD e = GetLastError(); other = !any && e != ERROR_NO_MORE_FILES && e != ERROR_FILE_NOT_FOUND; break; }
        any = true;
        for (const char* at = b.raw;;) { const auto* e = (const FILE_ID_BOTH_DIR_INFO*)at; take(b, job, to, top, e->FileName, (int)(e->FileNameLength / 2), e->FileAttributes, e->EaSize, (u64)e->EndOfFile.QuadPart, (u64)e->AllocationSize.QuadPart, {e->LastWriteTime.LowPart, (DWORD)e->LastWriteTime.HighPart}, faces ? face(letter, (u64)e->FileId.QuadPart) : 0); if (!e->NextEntryOffset) break; at += e->NextEntryOffset; }
    }
    CloseHandle(h);
    if (other && job.len + 3 < WIDE) {  // файловая система не умеет отдавать пачкой, читаем по старинке
        memcpy(b.path, job.path, (size_t)job.len * 2); int k = job.len; if (b.path[k - 1] != L'\\') b.path[k++] = L'\\';
        b.path[k] = L'*'; b.path[k + 1] = 0; WIN32_FIND_DATAW f; const HANDLE find = FindFirstFileExW(b.path, FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (find == INVALID_HANDLE_VALUE) return false;
        do { const u64 length = (u64)f.nFileSizeHigh << 32 | f.nFileSizeLow; take(b, job, to, top, f.cFileName, lstrlenW(f.cFileName), f.dwFileAttributes, f.dwReserved0, length, (length + 4095) & ~4095ull, f.ftLastWriteTime, 0); } while (!off() && FindNextFileW(find, &f));
        FindClose(find);
    }
    flush(b, job, to, top); return true;
}
static void after_scan();
static DWORD WINAPI worker(void*) {
    Batch* b = new_batch(2048); LONG64 last = 0;
    for (; b;) {
        AcquireSRWLockExclusive(&tree); waiting++;
        while (nearby.n == nearby.from && !deep.n && !finished) { if (waiting == threads) { finished = true; WakeAllConditionVariable(&more); break; } SleepConditionVariableSRW(&more, &tree, INFINITE, 0); }
        if (off()) { forget(nearby); forget(deep); finished = true; WakeAllConditionVariable(&more); }
        if (nearby.n == nearby.from && !deep.n) { ReleaseSRWLockExclusive(&tree); break; }
        waiting--; const Job job = next_job(); int d = 0; for (int p = job.node; p >= 0 && d < 4; p = nodes[p].parent) d++; ReleaseSRWLockExclusive(&tree);
        if (!read_folder(*b, job, d < 4 ? nearby : deep, true)) { const DWORD e = GetLastError(); if (e == ERROR_ACCESS_DENIED) { InterlockedIncrement(&noAccess); AcquireSRWLockExclusive(&tree); nodes[job.node].flag |= CLOSED; ReleaseSRWLockExclusive(&tree); } if (nodes[job.node].parent < 0 || (!name_of(0)[0] && nodes[job.node].parent == 0)) InterlockedExchange(&failure, (LONG)e); }
        HeapFree(GetProcessHeap(), 0, job.path); if (const LONG64 now = (LONG64)GetTickCount64(); now - last > 100) { last = now; wake(); }
    }
    if (b) VirtualFree(b, 0, MEM_RELEASE); else { AcquireSRWLockExclusive(&tree); threads--; if (waiting >= threads) { finished = true; WakeAllConditionVariable(&more); } ReleaseSRWLockExclusive(&tree); }
    if (!InterlockedDecrement(&workers)) after_scan();
    return 0;
}

// ---------- Начало и конец проверки ----------
static struct { Label roots[26]; int n; } want; static LONG request, running, halted; static bool starting;  // номера: последняя проверка, идущая сейчас, остановленная человеком
static SRWLOCK desk = SRWLOCK_INIT;
static HANDLE crew[64], starterThread, watcher, watchStop; static int crewCount;
static void stop_watching() { if (watcher) { SetEvent(watchStop); WaitForSingleObject(watcher, INFINITE); CloseHandle(watcher); watcher = nullptr; } }
static int open_root(const Label& root, wchar_t* out) {  // настоящее имя папки: короткие имена, subst и ссылки обходят защиту системных папок
    static wchar_t w[WIDE], full[WIDE]; int n = 0; if (!to_wide(root.s, w, WIDE)) return 0;
    for (int i = 0; w[i]; i++) { const wchar_t c = w[i] == L'/' ? L'\\' : w[i]; if (c != L'\\' || n < 2 || w[n - 1] != L'\\') w[n++] = c; }  // две черты подряд Windows прощает, а буквальный путь нет
    w[n] = 0;
    win::literal(w, n, full); HANDLE h = CreateFileW(full, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) { InterlockedExchange(&failure, (LONG)GetLastError()); return 0; }
    const bool ok = final_path(h, out); if (!ok) lstrcpyW(out, full);
    CloseHandle(h); int k = lstrlenW(out); while (k > 7 && out[k - 1] == L'\\') out[--k] = 0;
    return k;
}
static DWORD WINAPI starter(void*) {
    static wchar_t path[WIDE]; static char name[6100];
    for (;;) {
        AcquireSRWLockExclusive(&desk); const LONG mine = request; ReleaseSRWLockExclusive(&desk);
        stop_watching(); stop_copies_and_wait(); stop_table(); for (int i = 0; i < crewCount; i++) { WaitForSingleObject(crew[i], INFINITE); CloseHandle(crew[i]); } crewCount = 0;
        AcquireSRWLockExclusive(&desk); if (mine != request) { ReleaseSRWLockExclusive(&desk); continue; }
        forget(nearby); forget(deep); finished = partial = false; waiting = 0; focus = 0; adviceCount = copiesCount = grownCount = grownSince = 0;
        running = mine; InterlockedExchange(&stopping, 0); if (InterlockedCompareExchange(&halted, 0, 0) == mine) InterlockedExchange(&stopping, 1); InterlockedExchange(&noAccess, 0); InterlockedExchange(&failure, 0);
        bool slow = false; AcquireSRWLockExclusive(&tree); if (want.n > 1) add_node(-1, "", 0, true, 0); else add_node(-1, want.roots[0].s, 0, true, 0);
        for (int i = 0; i < want.n; i++) {
            const int k = open_root(want.roots[i], path); if (!k) { if (want.n > 1) add_node(0, want.roots[i].s, 0, true, 0); continue; }
            const bool net = k > 8 && path[4] == L'U' && path[5] == L'N' && path[6] == L'C'; const wchar_t* shown = net ? path + 6 : path + 4; to_utf8(shown, lstrlenW(shown), name, sizeof name); if (net) name[0] = '\\';
            Str<6000> title = net ? Str<6000>("\\") : Str<6000>(""); title.add(name); if (title.n == 2 && title.s[1] == ':') title.add('\\');
            if (!net) { const wchar_t volume[] = {path[4], L':', L'\\', 0}; wchar_t fs[32] = {}; GetVolumeInformationW(volume, nullptr, 0, nullptr, nullptr, nullptr, fs, 32); hasIds[slot(path[4])] = !lstrcmpW(fs, L"NTFS"); slow |= rotating(path[4]); }
            if (path[k - 1] == L':') { path[k] = L'\\'; path[k + 1] = 0; }
            push(nearby, want.n > 1 ? add_node(0, title.s, 0, true, 0) : add_node(-1, title.s, 0, true, 0), path, lstrlenW(path), L"", 0);
        }
        ReleaseSRWLockExclusive(&tree);
        SYSTEM_INFO info; GetSystemInfo(&info); threads = slow ? min(3, mostThreads) : clamp((int)info.dwNumberOfProcessors, 2, min(64, mostThreads)); workers = threads; InterlockedExchange(&treeReady, 1); starting = false;
        for (int i = 0; i < threads; i++) { HANDLE h = CreateThread(nullptr, 1 << 19, worker, nullptr, 0, nullptr); if (h) { crew[crewCount++] = h; continue; } AcquireSRWLockExclusive(&tree); threads--; i--; ReleaseSRWLockExclusive(&tree); if (!InterlockedDecrement(&workers)) after_scan(); }
        ReleaseSRWLockExclusive(&desk); wake(); return 0;
    }
}
void scan(const Label* roots, int n) {
    if (demo) { copiesCount = 0; stop_copies(); demo::fill(roots, n); return; }
    AcquireSRWLockExclusive(&desk); want.n = min(n, 26); for (int i = 0; i < want.n; i++) want.roots[i] = roots[i];
    InterlockedExchange(&busy, ++request); InterlockedExchange(&treeReady, 0); InterlockedExchange(&stopping, 1); WakeAllConditionVariable(&more); stop_copies();
    if (!starting) { starting = start_thread(starterThread, starter); if (!starting) { InterlockedExchange(&busy, 0); InterlockedExchange(&treeReady, 1); } }
    ReleaseSRWLockExclusive(&desk);
}
void stop() { if (InterlockedCompareExchange(&busy, 0, 0)) { InterlockedExchange(&halted, request); InterlockedExchange(&stopping, 1); WakeAllConditionVariable(&more); } }
bool scanning() { return InterlockedCompareExchange(&busy, 0, 0) != 0; }
bool tree_ready() { return InterlockedCompareExchange(&treeReady, 0, 0) != 0; }
bool stopped_early() { return partial; }
void look_first(int n) { focus = n; }
int denied() { return (int)noAccess; }
int scan_error() { return (int)failure; }

// У файла бывает несколько имён, а место он занимает один раз. Оставляем размер за одним, причём всегда за одним и тем же.
static bool better(int a, int b) {
    static Path p; const auto store = [](int n) { return path_of(n, p) && has_letters(p.s, "\\winsxs\\"); };  // запас Windows уступает: у рабочего файла размер понятнее
    const bool x = store(a), y = store(b); return x != y ? y : key_of(a) < key_of(b);
}
static void settle_links() {
    u64 size = 4096; while (size < (u64)count * 2) size *= 2;
    int* table = (int*)VirtualAlloc(nullptr, size * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!table || !ids) return;
    for (int i = 0; i < count && !off();) {
        AcquireSRWLockExclusive(&tree);
        for (const int end = min(count, i + 20000); i < end; i++) {
            if (nodes[i].kin >= 0 || !nodes[i].size || !ids[i] || nodes[i].mark == GONE) continue;
            u64 at = ids[i] & (size - 1); while (table[at] && ids[table[at]] != ids[i]) at = (at + 1) & (size - 1);
            if (!table[at]) { table[at] = i; continue; }
            const int had = table[at], win = better(i, had) ? i : had, out = win == i ? had : i; table[at] = win; nodes[out].flag |= LINKED; resize(out, 0, nodes[out].day);
        }
        ReleaseSRWLockExclusive(&tree);
    }
    VirtualFree(table, 0, MEM_RELEASE);
}
struct Header { u32 magic; int day, n; }; static const u32 MAGIC = 0x32465053;
static const int WAS = 60000;
static void remember_sizes() {  // размеры папок прошлого раза
    static Was *was, *fresh; if (!was) { was = (Was*)VirtualAlloc(nullptr, sizeof(Was) * WAS * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!was) return; fresh = was + WAS; }
    wchar_t name[60]; const u64 k = key_of(0) ^ (admin() ? 0x5bd1e995 : 0); wsprintfW(name, L"%08x%08x.bin", (u32)(k >> 32), (u32)k);  // от администратора видно больше папок, такие размеры сравниваем отдельно
    Header h = {}; DWORD got = 0; HANDLE f = own_file(name, false);
    if (f != INVALID_HANDLE_VALUE) { if (!ReadFile(f, &h, sizeof h, &got, nullptr) || got != sizeof h || h.magic != MAGIC || h.n < 0 || h.n > WAS || h.day < 0 || h.day > today() || !ReadFile(f, was, (DWORD)(sizeof(Was) * (u32)h.n), &got, nullptr) || got != sizeof(Was) * (u32)h.n) h = {}; CloseHandle(f); }
    for (int i = 1; i < h.n; i++) if (was[i - 1].key > was[i].key) { h = {}; break; }
    compare(was, h.n, h.n ? h.day : 0);
    // Точку отсчёта двигаем раз в неделю, иначе второй запуск за вечер стёр бы всё интересное.
    if (h.n && today() - h.day < 7) return;
    const Header now = {MAGIC, today(), snapshot(fresh, WAS)}; f = own_file(name, true);
    if (f != INVALID_HANDLE_VALUE) { WriteFile(f, &now, sizeof now, &got, nullptr); WriteFile(f, fresh, (DWORD)(sizeof(Was) * (u32)now.n), &got, nullptr); CloseHandle(f); }
}
static DWORD WINAPI watch_worker(void*);
static void after_scan() {
    partial = off(); if (InterlockedCompareExchange(&treeReady, 0, 0)) { if (!partial) settle_links(); find_advice(); if (!partial && !failure) remember_sizes(); }
    InterlockedCompareExchange(&busy, 0, running);  // другой номер значит, что уже ждут новую проверку
    wake();
}

// ---------- Наблюдение ----------
// Windows сама рассказывает, где на диске что-то поменялось. Перечитываем только эти папки.
struct Eye { HANDLE dir; OVERLAPPED o; int node; wchar_t path[1000]; int len; alignas(8) char raw[1 << 16]; };
static LONG changeCount; static int spots[64], spotCount;
u32 changes() { return (u32)InterlockedCompareExchange(&changeCount, 0, 0); }
int changed(int* out, int most) { Guard g; const int n = min(most, spotCount); for (int i = 0; i < n; i++) out[i] = spots[i]; spotCount = 0; return n; }
static bool listen(Eye& e) { return ReadDirectoryChangesW(e.dir, e.raw, sizeof e.raw, TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE, nullptr, &e.o, nullptr); }
static int find_node(int from, const wchar_t* rel, int n) {  // под замком
    for (int at = 0; at < n;) {
        int end = at; while (end < n && rel[end] != L'\\') end++;
        char name[1400]; if (to_utf8(rel + at, end - at, name, sizeof name) < 0) return -1;
        int c = nodes[from].child; while (c >= 0 && !(nodes[c].kin >= 0 && same(name_of(c), name))) c = nodes[c].next;
        if (c < 0) return -1;
        from = c; at = end + 1;
    }
    return from;
}
static const int CROWD = 60000;  // папка больше этой обновится только новой проверкой
static u64 name_key(const char* s) { u64 h = 14695981039346656037ull; while (*s) h = (h ^ (u8)*s++) * 1099511628211ull; return h; }
static void look_again(Batch& b, int node) {  // что в папке появилось, пропало и выросло
    static wchar_t path[WIDE]; int n; { AcquireSRWLockShared(&tree); n = long_path(node, path); ReleaseSRWLockShared(&tree); } if (!n) return;
    const HANDLE list = CreateFileW(path, FILE_LIST_DIRECTORY | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); if (list == INVALID_HANDLE_VALUE) return;  // саму папку удалили: об этом скажет папка выше
    // Читаем в ту же пачку, но вместо добавления сверяем. Слишком большая папка не влезет, её покажет новая проверка.
    static Queue inner; const Job job = {node, n, path}; b.n = b.used = b.wused = 0;
    const wchar_t letter = n > 5 && path[5] == L':' ? path[4] : 0; bool full = false, any = false, good = true;
    while (!full) {
        if (!GetFileInformationByHandleEx(list, FileIdBothDirectoryInfo, b.raw, sizeof b.raw)) { good = any || GetLastError() == ERROR_NO_MORE_FILES; break; }
        any = true;
        for (const char* at = b.raw; !full;) { const auto* e = (const FILE_ID_BOTH_DIR_INFO*)at; if (b.n >= b.most - 1 || b.used > b.textMost - 1500 || b.wused > b.wideMost - 300) { full = true; break; } take(b, job, inner, false, e->FileName, (int)(e->FileNameLength / 2), e->FileAttributes, e->EaSize, (u64)e->EndOfFile.QuadPart, (u64)e->AllocationSize.QuadPart, {e->LastWriteTime.LowPart, (DWORD)e->LastWriteTime.HighPart}, letter && hasIds[slot(letter)] ? face(letter, (u64)e->FileId.QuadPart) : 0); if (!e->NextEntryOffset) break; at += e->NextEntryOffset; }
    }
    CloseHandle(list); if (full || !good) { b.n = b.used = b.wused = 0; return; }
    static int order[CROWD], lost[CROWD]; static u64 keys[CROWD]; static bool seen[CROWD]; for (int i = 0; i < b.n; i++) { keys[i] = name_key(b.text + b.list[i].name); order[i] = i; seen[i] = false; }
    for (int gap = b.n / 2; gap; gap /= 2) for (int i = gap; i < b.n; i++) { const int v = order[i]; int j = i; for (; j >= gap && keys[order[j - gap]] > keys[v]; j -= gap) order[j] = order[j - gap]; order[j] = v; }
    bool moved = false; int gone = 0; Mix sum = {}; sum.best = -1; int day = 0; u64 was;
    AcquireSRWLockExclusive(&tree); was = nodes[node].size;
    for (int c = nodes[node].child, next; c >= 0; c = next) {
        next = nodes[c].next; const u64 k = name_key(name_of(c)); int lo = 0, hi = b.n; while (lo < hi) { const int mid = (lo + hi) / 2; if (keys[order[mid]] < k) lo = mid + 1; else hi = mid; }
        int hit = -1; for (; lo < b.n && keys[order[lo]] == k; lo++) { const Found& f = b.list[order[lo]]; if (!seen[order[lo]] && f.dir == (nodes[c].kin >= 0) && same(b.text + f.name, name_of(c))) { hit = order[lo]; break; } }
        if (hit < 0) { if (gone < CROWD) { nodes[c].mark = GONE; lost[gone++] = c; } continue; }
        seen[hit] = true; const Found& f = b.list[hit]; if (f.dir || nodes[c].flag & LINKED) continue;
        if (ids) ids[c] = f.id;
        if (nodes[c].size != f.size || nodes[c].day != f.day) { resize(c, f.size, f.day); moved = true; }
    }
    if (gone) { detach_gone(lost, gone); moved = true; }
    for (int i = 0; i < b.n; i++) if (!seen[i]) { const Found& f = b.list[i]; const int id = insert(node, b, f, sum, day); if (id >= 0 && f.dir) push(inner, id, path, n, b.wtext + f.wname, f.wlen); moved = true; }
    pour(node, sum, day); ReleaseSRWLockExclusive(&tree); b.n = b.used = b.wused = 0;
    while (inner.n && !off() && WaitForSingleObject(watchStop, 0) != WAIT_OBJECT_0) { const Job j = inner.list[--inner.n]; read_folder(b, j, inner, false); HeapFree(GetProcessHeap(), 0, j.path); }
    forget(inner); if (!moved) return;
    AcquireSRWLockExclusive(&tree); const u64 now = nodes[node].size; if (spotCount < 64 && (now > was ? now - was : was - now) > 1 << 20) spots[spotCount++] = node; ReleaseSRWLockExclusive(&tree); InterlockedIncrement(&changeCount);
}
static DWORD WINAPI watch_worker(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Batch* b = new_batch(CROWD); Eye* eyes = (Eye*)VirtualAlloc(nullptr, sizeof(Eye) * 26, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); int n = 0; HANDLE events[27]; static wchar_t path[WIDE];
    if (b && eyes) for (int r = name_of(0)[0] ? 0 : nodes[0].child; r >= 0 && n < 26; r = name_of(0)[0] ? -1 : nodes[r].next) {
        AcquireSRWLockShared(&tree); const int k = long_path(r, path); ReleaseSRWLockShared(&tree); if (!k || k > 900) continue;
        Eye& e = eyes[n]; e.node = r; e.dir = CreateFileW(path, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr); if (e.dir == INVALID_HANDLE_VALUE) continue;
        e.o = {}; e.o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); if (!e.o.hEvent || !listen(e)) { CloseHandle(e.dir); if (e.o.hEvent) CloseHandle(e.o.hEvent); continue; }
        events[n++] = e.o.hEvent;
    }
    events[n] = watchStop; static struct { int eye, n; u64 key; wchar_t rel[600]; } spot[200]; int dirty = 0; ULONGLONG last = GetTickCount64();
    while (n) {
        const DWORD got = WaitForMultipleObjects((DWORD)n + 1, events, FALSE, dirty ? 400 : INFINITE); if (got == WAIT_OBJECT_0 + (DWORD)n || got == WAIT_FAILED) break;
        if (got < WAIT_OBJECT_0 + (DWORD)n) {
            Eye& e = eyes[got - WAIT_OBJECT_0]; DWORD bytes = 0; const BOOL ok = GetOverlappedResult(e.dir, &e.o, &bytes, FALSE); ResetEvent(e.o.hEvent);
            if (ok && bytes) for (const char* at = e.raw;;) {
                const auto* i = (const FILE_NOTIFY_INFORMATION*)at; int l = (int)(i->FileNameLength / 2); while (l > 0 && i->FileName[l - 1] != L'\\') l--;
                if (l > 0) l--;  // нужна папка, где это случилось
                if (l < 600) { u64 k = (u64)(got + 1); for (int c = 0; c < l; c++) k = (k ^ i->FileName[c]) * 1099511628211ull; int s = 0; while (s < dirty && spot[s].key != k) s++; if (s == dirty && dirty < 200) { spot[s].eye = (int)(got - WAIT_OBJECT_0); spot[s].n = l; spot[s].key = k; memcpy(spot[s].rel, i->FileName, (size_t)l * 2); dirty++; } }
                if (!i->NextEntryOffset) break;
                at += i->NextEntryOffset;
            }
            if (!listen(e)) break;
        }
        const ULONGLONG now = GetTickCount64(); if (!dirty || now - last < 900 || IsIconic(window)) continue;  // окно свёрнуто: подождём, пока на него посмотрят
        const u32 was = changes();
        for (int s = 0; s < dirty && WaitForSingleObject(watchStop, 0) != WAIT_OBJECT_0; s++) { AcquireSRWLockShared(&tree); const int node = find_node(eyes[spot[s].eye].node, spot[s].rel, spot[s].n); ReleaseSRWLockShared(&tree); if (node >= 0) look_again(*b, node); }
        dirty = 0; const ULONGLONG spent = GetTickCount64() - now; last = now + spent * 4; if (changes() != was) wake();  // на шумном диске отдыхаем дольше, чем работаем
    }
    for (int i = 0; i < n; i++) { CancelIo(eyes[i].dir); DWORD bytes; GetOverlappedResult(eyes[i].dir, &eyes[i].o, &bytes, TRUE); CloseHandle(eyes[i].dir); CloseHandle(eyes[i].o.hEvent); }
    if (b) VirtualFree(b, 0, MEM_RELEASE);
    if (eyes) VirtualFree(eyes, 0, MEM_RELEASE);
    return 0;
}
void watch(bool on) {
    if (demo || on == (watcher != nullptr) || scanning()) return;
    if (!on) { stop_watching(); return; }
    if (!watchStop) watchStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!watchStop) return;
    ResetEvent(watchStop); start_thread(watcher, watch_worker);
}

// ---------- Диски и Проводник ----------
int drives(Drive* out, int cap) {
    if (demo) return demo::drives(out);
    int n = 0; const DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26 && n < cap; i++) {
        if (!(mask >> i & 1)) continue;
        const wchar_t root[] = {(wchar_t)(L'A' + i), L':', L'\\', 0}; wchar_t label[64] = {}; const UINT kind = GetDriveTypeW(root);
        ULARGE_INTEGER total, left; if ((kind != DRIVE_FIXED && kind != DRIVE_REMOVABLE) || !GetDiskFreeSpaceExW(root, nullptr, &total, &left) || !total.QuadPart) continue;
        GetVolumeInformationW(root, label, 64, nullptr, nullptr, nullptr, nullptr, 0);
        Drive& d = out[n++]; char text[200]; to_utf8(label, lstrlenW(label), text, 200); const char letter[] = {(char)('A' + i), 0};
        d.root = Label(letter).add(":\\"); d.name = Label(T("Диск")).add(" ").add(letter); d.note = text[0] ? Label(text) : Label(kind == DRIVE_REMOVABLE ? T("Съёмный") : ""); d.usb = kind == DRIVE_REMOVABLE; d.total = total.QuadPart; d.used = total.QuadPart - min(total.QuadPart, left.QuadPart);
    }
    return n;
}
static DWORD WINAPI shower(void* what) { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); wchar_t* w = (wchar_t*)what; if (PIDLIST_ABSOLUTE id = ILCreateFromPathW(w)) { SHOpenFolderAndSelectItems(id, 0, nullptr, 0); ILFree(id); } HeapFree(GetProcessHeap(), 0, w); CoUninitialize(); return 0; }
void show(const char* path) {  // Проводник может думать секунду, поэтому в стороне от окна
    if (demo) return;
    wchar_t* w = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, WIDE * 2); if (!w) return;
    HANDLE h = nullptr; if (!to_wide(path, w, WIDE) || !start_thread(h, shower, w)) HeapFree(GetProcessHeap(), 0, w); else CloseHandle(h);
}
void copy_text(const char* s) {
    if (demo || !OpenClipboard(window)) return;
    EmptyClipboard(); if (HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, WIDE * 2)) { wchar_t* w = (wchar_t*)GlobalLock(h); to_wide(s, w, WIDE); GlobalUnlock(h); if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h); }
    CloseClipboard();
}
// Картинку просим у Проводника в отдельном потоке: на видео он может думать секунду. Последние помним, к ним часто возвращаются.
struct Shot { int node, w, h, day; LONG scan; u64 size; u32 version, used; u32 px[256 * 160]; };
static Shot shots[12], *canvas; static LONG drawing; static wchar_t shotPath[1300];
static DWORD WINAPI painter(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); int w = 0, h = 0; IShellItemImageFactory* maker = nullptr; HBITMAP bitmap = nullptr; u32* px = canvas->px;
    if (SUCCEEDED(SHCreateItemFromParsingName(shotPath, nullptr, IID_PPV_ARGS(&maker)))) { if (SUCCEEDED(maker->GetImage({256, 160}, admin() ? SIIGBF_RESIZETOFIT | SIIGBF_ICONONLY : SIIGBF_RESIZETOFIT, &bitmap))) { BITMAP b; if (GetObjectW(bitmap, sizeof b, &b) && b.bmWidth > 0 && b.bmWidth <= 256 && b.bmHeight > 0 && b.bmHeight <= 160) { w = b.bmWidth; h = b.bmHeight; } } maker->Release(); }
    if (w) {
        BITMAPINFO info = {}; info.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; HDC dc = GetDC(nullptr); if (!GetDIBits(dc, bitmap, 0, (UINT)h, px, &info, DIB_RGB_COLORS)) w = 0;
        ReleaseDC(nullptr, dc); bool clear = false; for (int i = 0; i < w * h; i++) clear |= px[i] >> 24 != 0;
        for (int i = 0; i < w * h; i++) { const u32 c = px[i], rest = clear ? 255 - (c >> 24) : 0; const auto mix = [&](int shift, u32 under) { return min(255u, (c >> shift & 255) + under * rest / 255); }; px[i] = mix(16, 0x20) | mix(8, 0x24) << 8 | mix(0, 0x2a) << 16 | 0xff000000u; }
    }
    if (bitmap) DeleteObject(bitmap);
    CoUninitialize(); canvas->w = w; canvas->h = h; InterlockedExchange(&drawing, 0); wake(); return 0;
}
const u32* preview(int n, int& w, int& h, u32& version, bool ask) {
    static u32 clock; if (demo) return demo::picture(n, w, h, version);
    if (scanning() || nodes[n].flag & CLOUD) return nullptr;  // файл в облаке не трогаем, иначе он начнёт скачиваться
    const bool busy_ = InterlockedCompareExchange(&drawing, 0, 0) != 0; Shot* old = shots;
    for (Shot& s : shots) {
        if (s.version && s.node == n && s.scan == request && s.size == nodes[n].size && s.day == nodes[n].day) { if (busy_ && canvas == &s) return nullptr; s.used = ++clock; w = s.w; h = s.h; version = s.version; return s.w ? s.px : nullptr; }
        if (s.used < old->used) old = &s;
    }
    Path p; if (!ask || busy_ || !path_of(n, p) || p.n > 1190 || !to_wide(p.s, shotPath, 1300)) return nullptr;
    static HANDLE h_; static u32 made; old->node = n; old->scan = request; old->size = nodes[n].size; old->day = nodes[n].day; old->w = 0; old->version = ++made; old->used = ++clock; canvas = old; drawing = 1; if (!start_thread(h_, painter)) drawing = 0;
    return nullptr;
}
u64 length_of(int n) { static int last = -1; static u64 was; static u32 at; if (demo) return nodes[n].size; if (n == last && at == changes()) return was; last = n; at = changes(); was = nodes[n].size; static wchar_t w[WIDE]; WIN32_FILE_ATTRIBUTE_DATA d; if (long_path(n, w) && GetFileAttributesExW(w, GetFileExInfoStandard, &d)) was = (u64)d.nFileSizeHigh << 32 | d.nFileSizeLow; return was; }
static int spoken = -1;  // язык из командной строки, нужен для снимков
const char* start_path() {
    static char out[3200]; static wchar_t given[WIDE], full[WIDE]; int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc); const char* found = nullptr;
    for (int i = 1; argv && i < argc && !found; i++) {
        if (!lstrcmpW(argv[i], L"--demo")) { demo = true; found = "D:\\"; for (int k = i + 1; k < argc; k++) spoken = !lstrcmpW(argv[k], L"--ru") ? RU : !lstrcmpW(argv[k], L"--uk") ? UK : !lstrcmpW(argv[k], L"--en") ? EN : spoken; break; }
        int n = 0; for (const wchar_t* p = argv[i]; *p && *p != L'"' && n < WIDE - 2; p++) given[n++] = *p;  // Проводник пишет "C:\", и кавычка вместе с хвостом строки прилипает к пути
        given[n] = 0; if (n == 2 && given[1] == L':') { given[2] = L'\\'; given[3] = 0; }
        DWORD k = n ? GetFullPathNameW(given, WIDE, full, nullptr) : 0; if (!k || k >= (DWORD)WIDE) continue;
        while (k > 3 && full[k - 1] == L'\\') full[--k] = 0;
        const DWORD attr = GetFileAttributesW(full); if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (to_utf8(full, (int)k, out, 790) > 0) found = out;
    }
    LocalFree(argv); return found;
}
void open_bin() { if (!demo) ShellExecuteW(window, L"open", L"shell:RecycleBinFolder", nullptr, nullptr, SW_SHOWNORMAL); }
void open_settings(const char* page) { wchar_t w[200] = L"ms-settings:"; if (!demo && to_wide(page, w + 12, 180)) ShellExecuteW(window, L"open", w, nullptr, nullptr, SW_SHOWNORMAL); }
u64 bin_size(const char* root) { wchar_t w[10]; SHQUERYRBINFO i = {}; i.cbSize = sizeof i; return !demo && (!root || to_wide(root, w, 10)) && SUCCEEDED(SHQueryRecycleBinW(root ? w : nullptr, &i)) ? (u64)i.i64Size : 0; }
static DWORD WINAPI emptier(void* what) { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); wchar_t root[] = {(wchar_t)(u64)what, L':', L'\\', 0}; SHEmptyRecycleBinW(window, root[0] ? root : nullptr, 0); CoUninitialize(); InterlockedIncrement(&changeCount); wake(); return 0; }
bool empty_bin(const char* root) { static HANDLE h; return !demo && (!h || WaitForSingleObject(h, 0) == WAIT_OBJECT_0) && start_thread(h, emptier, (void*)(u64)(root ? (u8)root[0] : 0)); }  // спросит сама Windows
void peek(const char* folder, void (*see)(void* to, const char* name, bool dir), void* to) {
    static thread_local wchar_t w[WIDE]; if (demo) return;
    lstrcpyW(w, L"\\\\?\\"); int n = to_wide(folder, w + 4, WIDE - 8); if (!n) return;
    n += 4; if (w[n - 1] != L'\\') w[n++] = L'\\'; w[n++] = L'*'; w[n] = 0;
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileExW(w, FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) return;
    char name[1100]; int left = 20000;
    do if (lstrcmpW(f.cFileName, L".") && lstrcmpW(f.cFileName, L"..") && to_utf8(f.cFileName, lstrlenW(f.cFileName), name, sizeof name) > 0) see(to, name, f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY); while (--left && FindNextFileW(h, &f));
    FindClose(h);
}
bool pick_folder(Label& out) {
    IFileOpenDialog* d = nullptr; if (demo || FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return false;
    DWORD flags = 0; d->GetOptions(&flags); d->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); bool ok = false; IShellItem* item = nullptr;
    if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&item))) { wchar_t* w = nullptr; if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &w))) { char text[790]; if (to_utf8(w, lstrlenW(w), text, 790) > 0) { out = Label(text); ok = true; } CoTaskMemFree(w); } item->Release(); }
    d->Release(); return ok;
}
bool admin() {
    static int known = -1; if (known >= 0) return known;
    HANDLE t; known = 0; if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_ADJUST_PRIVILEGES, &t)) return false;
    TOKEN_ELEVATION e = {}; DWORD got = 0; known = GetTokenInformation(t, TokenElevation, &e, sizeof e, &got) && e.TokenIsElevated;
    TOKEN_PRIVILEGES p = {}; p.PrivilegeCount = 1; p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; if (known && LookupPrivilegeValueW(nullptr, SE_BACKUP_NAME, &p.Privileges[0].Luid)) AdjustTokenPrivileges(t, FALSE, &p, 0, nullptr, nullptr);  // только читать закрытые папки
    CloseHandle(t); return known;
}
bool run_as_admin(const char* path) {
    wchar_t exe[1000], args[1700] = L"\"", w[1600]; const DWORD n = GetModuleFileNameW(nullptr, exe, 1000); if (demo || !n || n >= 1000) return false;
    const int k = path ? to_wide(path, w, 1600) : 0; if (k) { lstrcatW(args, w); if (w[k - 1] == L'\\') lstrcatW(args, L"\\"); lstrcatW(args, L"\""); } else args[0] = 0;
    SHELLEXECUTEINFOW i = {}; i.cbSize = sizeof i; i.fMask = SEE_MASK_NOASYNC; i.hwnd = window; i.lpVerb = L"runas"; i.lpFile = exe; i.lpParameters = args; i.nShow = SW_SHOWNORMAL; return ShellExecuteExW(&i);
}
// ---------- Установленные программы ----------
// Папку из Program Files убирают руками, когда программы уже нет. Поэтому смотрю, не числится ли она в «Приложениях», в службах и среди запускаемых по имени.
static struct App { Label name; Str<600> where; } *apps; static int appCount = -1;
static void learn_app(const Label& name, const wchar_t* from, bool file) {
    wchar_t w[1000]; int n = 0; while (*from == L' ' || *from == L'"') from++;
    if (!ExpandEnvironmentStringsW(from, w, 1000)) return;
    const wchar_t* s = w;
    if (CompareStringOrdinal(s, min(4, lstrlenW(s)), L"\\??\\", 4, TRUE) == CSTR_EQUAL) s += 4;
    if (!s[0] || s[1] != L':' || s[2] != L'\\') return;
    for (int i = 0; s[i] && s[i] != L'"' && s[i] != L',' && s[i] != L'/'; i++) if (s[i] == L'\\') n = i; else if (!file) n = i + 1;
    while (n > 3 && (s[n - 1] == L'\\' || s[n - 1] == L' ')) n--;
    char u[3100], low[3100]; if (n < 4 || appCount >= 3000 || to_utf8(s, n, u, sizeof u) <= 0 || len(u) > 590) return;
    lower(u, low, sizeof low); App& a = apps[appCount++]; a.name = name; a.where = Str<600>(low);
}
static void learn_apps() {
    apps = (App*)VirtualAlloc(nullptr, sizeof(App) * 3000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); appCount = 0; if (!apps) return;
    static const struct { HKEY root; const wchar_t* path; REGSAM view; int kind; } WHERE_[] = {
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", KEY_WOW64_64KEY, 0}, {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", KEY_WOW64_32KEY, 0}, {HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, 0},
        {HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths", KEY_WOW64_64KEY, 1}, {HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services", 0, 2}};
    for (const auto& q : WHERE_) {
        HKEY list; if (RegOpenKeyExW(q.root, q.path, 0, KEY_READ | q.view, &list)) continue;
        wchar_t key[260], v[1000]; char u[790];
        for (DWORD i = 0, n = 260; !RegEnumKeyExW(list, i, key, &n, nullptr, nullptr, nullptr, nullptr) && i < 5000; i++, n = 260) {
            const auto ask = [&](const wchar_t* name) { DWORD size = sizeof v - 2; v[0] = 0; return !RegGetValueW(list, key, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND | (q.view ? q.view == KEY_WOW64_64KEY ? RRF_SUBKEY_WOW6464KEY : RRF_SUBKEY_WOW6432KEY : 0), nullptr, v, &size) && v[0]; };
            if (!ask(q.kind == 1 ? L"" : L"DisplayName") || v[0] == L'@' || q.kind == 1) { lstrcpynW(v, key, 260); if (q.kind == 0) continue; }
            if (to_utf8(v, min(lstrlenW(v), 250), u, sizeof u) <= 0) continue;
            const Label name(u);
            if (q.kind == 0) { if (ask(L"InstallLocation")) learn_app(name, v, false); if (ask(L"DisplayIcon")) learn_app(name, v, true); if (ask(L"UninstallString")) learn_app(name, v, true); }
            else if (ask(q.kind == 1 ? L"" : L"ImagePath")) learn_app(name, v, true);
        }
        RegCloseKey(list);
    }
}
static bool begins(const char* s, const char* with) { while (*with) if (*s++ != *with++) return false; return true; }
bool installed(const char* path, Label& name) {
    if (demo) return demo::installed(path, name);
    if (appCount < 0) learn_apps();
    char low[3100]; if (len(path) >= 1000) return false; lower(path, low, sizeof low); const int n = len(low);
    for (int i = 0; i < appCount; i++) { const int m = apps[i].where.n; const char *a = apps[i].where.s; if (begins(a, low) && (!a[n] || a[n] == '\\')) { name = apps[i].name; return true; } if (m > 22 && begins(low, a) && low[m] == '\\') { name = apps[i].name; return true; } }
    return false;
}

int load_settings(int* v, int most) { const HANDLE f = own_file(L"settings.bin", false); if (f == INVALID_HANDLE_VALUE) return 0; int head[2] = {}; DWORD got = 0; int n = 0; if (ReadFile(f, head, sizeof head, &got, nullptr) && got == sizeof head && head[0] == 0x53425031 && head[1] > 0 && head[1] <= 64) { n = min(most, head[1]); if (!ReadFile(f, v, (DWORD)n * 4, &got, nullptr) || got != (DWORD)n * 4) n = 0; } CloseHandle(f); return n; }
void save_settings(const int* v, int n) { const HANDLE f = own_file(L"settings.bin", true); if (f == INVALID_HANDLE_VALUE) return; const int head[2] = {0x53425031, n}; DWORD got; WriteFile(f, head, sizeof head, &got, nullptr); WriteFile(f, v, (DWORD)n * 4, &got, nullptr); CloseHandle(f); }

int system_language() {
    if (spoken >= 0) return spoken;
    if (const HANDLE f = own_file(L"language", false); f != INVALID_HANDLE_VALUE) { char c[2] = {}; DWORD got = 0; ReadFile(f, c, 2, &got, nullptr); CloseHandle(f); if (got == 2) { if (c[0] == 'r' && c[1] == 'u') return RU; if (c[0] == 'u' && c[1] == 'k') return UK; if (c[0] == 'e' && c[1] == 'n') return EN; } }  // выбрали в установщике
    const LANGID l = PRIMARYLANGID(GetUserDefaultUILanguage()); return l == LANG_UKRAINIAN ? UK : l == LANG_RUSSIAN || l == LANG_BELARUSIAN || l == LANG_KAZAK ? RU : EN; }

// Родное меню Проводника: копировать, свойства, архиваторы. Чужие дополнения в окно с правами администратора не пускаем.
static IContextMenu2* menu2; static IContextMenu3* menu3;
bool menu_message(UINT m, WPARAM w, LPARAM l, LRESULT* r) { *r = 0; if (menu3) return SUCCEEDED(menu3->HandleMenuMsg2(m, w, l, r)); return menu2 && m != WM_MENUCHAR && SUCCEEDED(menu2->HandleMenuMsg(m, w, l)); }
bool system_menu(const char* path, float x, float y) {
    static wchar_t w[WIDE]; if (demo || admin() || !to_wide(path, w, WIDE)) return false;
    PIDLIST_ABSOLUTE id = ILCreateFromPathW(w); if (!id) return false;
    IShellFolder* dir = nullptr; PCUITEMID_CHILD child = nullptr; IContextMenu* m = nullptr; bool ok = false;
    if (SUCCEEDED(SHBindToParent(id, IID_PPV_ARGS(&dir), &child)) && SUCCEEDED(dir->GetUIObjectOf(window, 1, &child, IID_IContextMenu, nullptr, (void**)&m))) {
        m->QueryInterface(IID_PPV_ARGS(&menu3)); m->QueryInterface(IID_PPV_ARGS(&menu2)); const HMENU list = CreatePopupMenu();
        if (list && SUCCEEDED(m->QueryContextMenu(list, 0, 1, 0x7fff, CMF_NORMAL))) {
            POINT p = {(LONG)(x * gfx::scale()), (LONG)(y * gfx::scale())}; ClientToScreen(window, &p); ok = true;
            if (const int pick = (int)TrackPopupMenuEx(list, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, window, nullptr)) { CMINVOKECOMMANDINFOEX i = {}; i.cbSize = sizeof i; i.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE; i.hwnd = window; i.lpVerb = MAKEINTRESOURCEA(pick - 1); i.lpVerbW = MAKEINTRESOURCEW(pick - 1); i.nShow = SW_SHOWNORMAL; i.ptInvoke = p; m->InvokeCommand((CMINVOKECOMMANDINFO*)&i); }
        }
        if (list) DestroyMenu(list);
        if (menu3) menu3->Release();
        if (menu2) menu2->Release();
        menu3 = nullptr; menu2 = nullptr;
    }
    if (m) m->Release();
    if (dir) dir->Release();
    ILFree(id); return ok;
}
}
