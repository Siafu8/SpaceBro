// Настоящий диск: обход в несколько потоков, поиск копий по содержимому, корзина.
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include "space.h"

namespace demo { void fill(const Label* roots, int n); int drives(Drive* out); void find_copies(); }
extern HWND window;
namespace os {
bool demo = false;

static volatile LONG busy, noAccess, workers, stopping; static volatile LONG64 seen;
static SRWLOCK lock = SRWLOCK_INIT; static CONDITION_VARIABLE more = CONDITION_VARIABLE_INIT;
static int utf8(const wchar_t* w, char* out, int cap) { return WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, nullptr, nullptr); }
static int wide(const char* s, wchar_t* out, int cap) { return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, cap); }
static int day_of(FILETIME t) { const u64 v = (u64)t.dwHighDateTime << 32 | t.dwLowDateTime; return (int)(v / 864000000000ull) - 134774; }
int today() { static int d; if (!d) { FILETIME t; GetSystemTimeAsFileTime(&t); d = demo ? 20812 : day_of(t); } return d; }
static void wake() { PostMessageW(window, WM_APP, 0, 0); }

// ---------- Обход ----------
// Очередь папок общая. Каждый поток читает папку без замка, а в дерево добавляет одной пачкой.
struct Job { int node; wchar_t* path; };
static Job* jobs; static int jobCount, jobCap, waiting; static bool finished; static int threads;
int mostThreads = 12;

static void push(int node, const wchar_t* base, int baseLen, const wchar_t* name) {  // под замком
    if (jobCount == jobCap) { jobCap = jobCap ? jobCap * 2 : 4096; jobs = (Job*)(jobs ? HeapReAlloc(GetProcessHeap(), 0, jobs, sizeof(Job) * jobCap) : HeapAlloc(GetProcessHeap(), 0, sizeof(Job) * jobCap)); }
    const int n = lstrlenW(name); wchar_t* p = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)(baseLen + n + 2) * 2);
    memcpy(p, base, (size_t)baseLen * 2); int at = baseLen; if (at && p[at - 1] != L'\\') p[at++] = L'\\';
    memcpy(p + at, name, (size_t)(n + 1) * 2); jobs[jobCount++] = {node, p};
}
struct Found { u64 size; int name; int wname; int day; bool dir; };
struct Batch { Found list[2048]; char text[400000]; wchar_t wtext[200000]; int n, used, wused; };

static void flush(Batch& b, int node, const wchar_t* path, int n) {
    AcquireSRWLockExclusive(&lock);
    bool dirs = false;
    for (int i = 0; i < b.n; i++) { const Found& f = b.list[i]; const int id = add_node(node, b.text + f.name, f.size, f.dir, f.day); if (id >= 0 && f.dir) { push(id, path, n, b.wtext + f.wname); dirs = true; } }
    ReleaseSRWLockExclusive(&lock);
    if (dirs) WakeAllConditionVariable(&more);
    b.n = b.used = b.wused = 0;
}
static void read_folder(Batch& b, const Job& job) {
    static thread_local wchar_t mask[32800];
    int n = lstrlenW(job.path), k = 0; if (n > 32700) return;
    if (n > 240 && job.path[1] == L':') { memcpy(mask, L"\\\\?\\", 8); k = 4; }  // длинные пути
    memcpy(mask + k, job.path, (size_t)n * 2); k += n; if (mask[k - 1] != L'\\') mask[k++] = L'\\';
    mask[k] = L'*'; mask[k + 1] = 0;
    WIN32_FIND_DATAW f; HANDLE h = FindFirstFileExW(mask, FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_ACCESS_DENIED) InterlockedIncrement(&noAccess); return; }
    u64 sum = 0;
    do {
        if (f.cFileName[0] == L'.' && (!f.cFileName[1] || (f.cFileName[1] == L'.' && !f.cFileName[2]))) continue;
        const bool dir = f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY, link = (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && (f.dwReserved0 == IO_REPARSE_TAG_SYMLINK || f.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
        if (link) continue;  // ссылки ведут в другое место, дважды не считаем
        const bool cloud = f.dwFileAttributes & (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_OFFLINE);  // файл в облаке, на диске его нет
        if (b.n == 2048 || b.used > 398000 || b.wused > 199000) flush(b, job.node, job.path, n);
        Found& e = b.list[b.n++]; e = {dir || cloud ? 0 : (u64)f.nFileSizeHigh << 32 | f.nFileSizeLow, b.used, b.wused, day_of(f.ftLastWriteTime), dir};
        sum += e.size; b.used += utf8(f.cFileName, b.text + b.used, 1100);
        if (dir) { const int c = lstrlenW(f.cFileName) + 1; memcpy(b.wtext + b.wused, f.cFileName, (size_t)c * 2); b.wused += c; }
    } while (!stopping && FindNextFileW(h, &f));
    FindClose(h); flush(b, job.node, job.path, n); InterlockedExchangeAdd64(&seen, (LONG64)sum);
}
static void after_scan();
static DWORD WINAPI worker(void*) {
    Batch* b = (Batch*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Batch));
    for (;;) {
        AcquireSRWLockExclusive(&lock); waiting++;
        while (!jobCount && !finished) { if (waiting == threads) { finished = true; WakeAllConditionVariable(&more); break; } SleepConditionVariableSRW(&more, &lock, INFINITE, 0); }
        if (stopping) { while (jobCount) HeapFree(GetProcessHeap(), 0, jobs[--jobCount].path); finished = true; WakeAllConditionVariable(&more); }
        if (!jobCount) { ReleaseSRWLockExclusive(&lock); break; }
        waiting--; const Job job = jobs[--jobCount]; ReleaseSRWLockExclusive(&lock);
        read_folder(*b, job); HeapFree(GetProcessHeap(), 0, job.path);
    }
    HeapFree(GetProcessHeap(), 0, b);
    if (!InterlockedDecrement(&workers)) after_scan();
    return 0;
}
static float copyWork = -1;
static volatile LONG drawing; static int drawn = -1;
void stop() { if (busy) { InterlockedExchange(&stopping, 1); WakeAllConditionVariable(&more); } }
void scan(const Label* roots, int n) {
    if (busy) return;
    stopping = 0; drawn = -1; copyWork = -1; copiesCount = 0; noAccess = 0; seen = 0; finished = false; jobCount = waiting = 0;
    if (demo) { demo::fill(roots, n); return; }
    busy = 1; count = 0; if (n > 1) add_node(-1, "", 0, true, 0);
    for (int i = 0; i < n; i++) { wchar_t start[1000]; wide(roots[i].s, start, 1000); push(add_node(n > 1 ? 0 : -1, roots[i].s, 0, true, 0), start, lstrlenW(start), L""); }
    SYSTEM_INFO info; GetSystemInfo(&info); threads = clamp((int)info.dwNumberOfProcessors, 1, mostThreads); workers = threads;
    for (int i = 0; i < threads; i++) CloseHandle(CreateThread(nullptr, 1 << 20, worker, nullptr, 0, nullptr));
}
bool scanning() { return busy != 0; }
u64 seen_bytes() { return (u64)seen; }
int denied() { return (int)noAccess; }

// ---------- Размеры прошлого раза ----------
struct Header { u32 magic; int day, n; };
static Was *was, *fresh; static const int WAS = 60000;
static void after_scan() {
    if (stopping) { count = 0; InterlockedExchange(&busy, 0); wake(); return; }  // недосчитанное не запоминаем
    finish_tree(); find_advice();
    if (!was) { was = (Was*)VirtualAlloc(nullptr, sizeof(Was) * WAS * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); fresh = was + WAS; }
    wchar_t file[600]; int n = (int)GetEnvironmentVariableW(L"SIAFU_SPACE_DATA", file, 400);
    if (!n) { n = (int)GetEnvironmentVariableW(L"LOCALAPPDATA", file, 400); if (n) { lstrcatW(file, L"\\SpaceBro"); } }
    if (n && was) {
        CreateDirectoryW(file, nullptr); wchar_t tail[40]; const u64 k = key_of(0); wsprintfW(tail, L"\\%08x%08x.bin", (u32)(k >> 32), (u32)k); lstrcatW(file, tail);
        Header h = {}; DWORD got = 0; HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (f != INVALID_HANDLE_VALUE) { if (!ReadFile(f, &h, sizeof h, &got, nullptr) || got != sizeof h || h.magic != 0x31465053 || h.n < 0 || h.n > WAS || !ReadFile(f, was, (DWORD)(sizeof(Was) * (u32)h.n), &got, nullptr) || got != sizeof(Was) * (u32)h.n) h = {}; CloseHandle(f); }
        compare(was, h.n, h.n ? h.day : 0);
        // Точку отсчёта двигаем раз в неделю, иначе второй запуск за вечер стёр бы всё интересное.
        if (!h.n || today() - h.day >= 7) {
            const Header now = {0x31465053, today(), snapshot(fresh, WAS)};
            f = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (f != INVALID_HANDLE_VALUE) { WriteFile(f, &now, sizeof now, &got, nullptr); WriteFile(f, fresh, (DWORD)(sizeof(Was) * (u32)now.n), &got, nullptr); CloseHandle(f); }
        }
    }
    InterlockedExchange(&busy, 0); wake();
}

// ---------- Копии ----------
// Сначала одинаковый размер, потом начало файла, потом всё содержимое целиком.
struct Hash { u64 a, b; bool operator==(const Hash& o) const { return a == o.a && b == o.b; } bool operator<(const Hash& o) const { return a != o.a ? a < o.a : b < o.b; } };
static u64 turn(u64 v, int r) { return v << r | v >> (64 - r); }
static bool hash_file(int node, u64 limit, Hash& out, u8* buffer, DWORD cap, u64* done) {
    static Path p; static wchar_t w[1300]; path_of(node, p); if (p.n > 1190) return false; memcpy(w, L"\\\\?\\", 8); wide(p.s, w + 4, 1290);
    HANDLE f = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    u64 a = 0x9e3779b97f4a7c15ull ^ nodes[node].size, b = 0xc2b2ae3d27d4eb4full, total = 0; DWORD got = 0; bool ok = true;
    while (total < limit && (ok = ReadFile(f, buffer, (DWORD)min((u64)cap, limit - total), &got, nullptr)) && got) {
        for (DWORD i = got; i % 16; i++) buffer[i] = 0;
        for (DWORD i = 0; i < got; i += 16) { u64 x, y; memcpy(&x, buffer + i, 8); memcpy(&y, buffer + i + 8, 8); a = turn(a ^ x * 0x87c37b91114253d5ull, 31) * 5 + b; b = turn(b ^ y * 0x4cf5ad432745937full, 33) * 5 + a; }
        total += got; if (done) { *done += got; }
        if (!busy && copyWork < 0) break;
    }
    if (ok && limit > 1 << 20 && total != nodes[node].size) ok = false;  // файл изменился на ходу
    BY_HANDLE_FILE_INFORMATION info; if (ok && limit <= 1 << 20 && GetFileInformationByHandle(f, &info) && info.nNumberOfLinks > 1) ok = false;  // жёсткая ссылка места не занимает
    CloseHandle(f); a ^= a >> 33; b ^= b >> 29; out = {a * 0xff51afd7ed558ccdull ^ b, b * 0xc4ceb9fe1a85ec53ull ^ a};
    return ok;
}
struct Row { u64 size; Hash hash; int node; };
template <class F> static void arrange(Row* r, int n, F less) { for (int gap = n / 2; gap; gap = gap == 2 ? 1 : gap * 5 / 11) for (int i = gap; i < n; i++) { const Row v = r[i]; int j = i; for (; j >= gap && less(v, r[j - gap]); j -= gap) r[j] = r[j - gap]; r[j] = v; } }
static bool by_size(const Row& a, const Row& b) { return a.size != b.size ? a.size > b.size : a.node < b.node; }
static bool by_hash(const Row& a, const Row& b) { return a.size != b.size ? a.size > b.size : a.hash < b.hash; }
static DWORD WINAPI copy_worker(void*) {
    int n = 0; for (int i = 0; i < count; i++) if (nodes[i].type != DIR && nodes[i].size >= 1 << 20) n++;
    Row* r = (Row*)VirtualAlloc(nullptr, sizeof(Row) * (size_t)(n + 1), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); u8* buffer = (u8*)VirtualAlloc(nullptr, (4 << 20) + 16, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    n = 0; Path path; for (int i = 0; i < count; i++) if (nodes[i].type != DIR && nodes[i].size >= 1 << 20) { path_of(i, path); if (!protected_path(path.s)) r[n++] = {nodes[i].size, {}, i}; }
    arrange(r, n, by_size);
    const auto pairs = [&](bool hashed) { int k = 0; for (int i = 0; i < n;) { int j = i + 1; while (j < n && r[j].size == r[i].size && (!hashed || r[j].hash == r[i].hash)) j++; if (j - i > 1) while (i < j) r[k++] = r[i++]; i = j; } n = k; };
    pairs(false);
    int k = 0; for (int i = 0; i < n; i++) { if (hash_file(r[i].node, 65536, r[i].hash, buffer, 65536, nullptr)) r[k++] = r[i]; copyWork = .15f * (float)i / (float)n; if (i % 64 == 0) wake(); }
    n = k; arrange(r, n, by_hash); pairs(true);
    u64 all = 1, done = 0; for (int i = 0; i < n; i++) all += r[i].size;
    k = 0; for (int i = 0; i < n; i++) { if (hash_file(r[i].node, ~0ull, r[i].hash, buffer, 4 << 20, &done)) r[k++] = r[i]; copyWork = .15f + .85f * (float)((double)done / (double)all); wake(); }
    n = k; arrange(r, n, by_hash); pairs(true);
    // Сверху те, что впустую занимают больше всего.
    int used = 0; copiesCount = 0;
    for (int i = 0; i < n;) {
        int j = i + 1; while (j < n && r[j].size == r[i].size && r[j].hash == r[i].hash) j++;
        if (used + (j - i) <= 4000 && copiesCount < 400) {
            Copies c = {used, j - i, r[i].size}; for (int q = i; q < j; q++) copyNodes[used++] = r[q].node;
            int at = copiesCount++; for (; at > 0 && copies[at - 1].size * (u64)(copies[at - 1].count - 1) < c.size * (u64)(c.count - 1); at--) copies[at] = copies[at - 1];
            copies[at] = c;
        }
        i = j;
    }
    VirtualFree(r, 0, MEM_RELEASE); VirtualFree(buffer, 0, MEM_RELEASE); copyWork = 1; wake(); return 0;
}
void find_copies() { if (copyWork >= 0) return; copyWork = 0; if (demo) { demo::find_copies(); copyWork = 1; return; } CloseHandle(CreateThread(nullptr, 1 << 20, copy_worker, nullptr, 0, nullptr)); }
float copies_progress() { return copyWork; }

// ---------- Диски, Проводник, корзина ----------
int drives(Drive* out, int cap) {
    if (demo) return demo::drives(out);
    int n = 0; const DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26 && n < cap; i++) {
        if (!(mask >> i & 1)) continue;
        wchar_t root[] = {(wchar_t)(L'A' + i), L':', L'\\', 0}, label[64] = {}; const UINT kind = GetDriveTypeW(root);
        ULARGE_INTEGER total, left; if ((kind != DRIVE_FIXED && kind != DRIVE_REMOVABLE) || !GetDiskFreeSpaceExW(root, nullptr, &total, &left)) continue;
        GetVolumeInformationW(root, label, 64, nullptr, nullptr, nullptr, nullptr, 0);
        Drive& d = out[n++]; char text[200]; utf8(label, text, 200); const char letter[] = {(char)('A' + i), 0};
        d.root = Label(letter).add(":\\"); d.name = Label("Диск ").add(letter); d.note = text[0] ? Label(text) : Label(kind == DRIVE_REMOVABLE ? "Съёмный" : ""); d.usb = kind == DRIVE_REMOVABLE; d.total = total.QuadPart; d.used = total.QuadPart - left.QuadPart;
    }
    return n;
}
void show(const char* path) {
    if (demo) return;
    wchar_t w[1300]; wide(path, w, 1300); PIDLIST_ABSOLUTE id = ILCreateFromPathW(w);
    if (id) { SHOpenFolderAndSelectItems(id, 0, nullptr, 0); ILFree(id); }
}
const char* recycle(const int* list, int n) {
    if (demo) return nullptr;
    IFileOperation* op = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&op)))) return "Корзина Windows не ответила";
    op->SetOwnerWindow(window); op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_WANTNUKEWARNING | FOFX_RECYCLEONDELETE | FOFX_EARLYFAILURE);
    int added = 0;
    for (int i = 0; i < n; i++) {
        Path p; path_of(list[i], p); if (p.n > 1190) continue; wchar_t w[1300]; wide(p.s, w, 1300); const wchar_t root[] = {w[0], L':', L'\\', 0};
        if (protected_path(p.s) || GetDriveTypeW(root) != DRIVE_FIXED) continue;  // на флешке корзины нет
        IShellItem* item = nullptr; if (SUCCEEDED(SHCreateItemFromParsingName(w, nullptr, IID_PPV_ARGS(&item)))) { if (SUCCEEDED(op->DeleteItem(item, nullptr))) added++; item->Release(); }
    }
    BOOL aborted = FALSE; const HRESULT hr = added ? op->PerformOperations() : E_FAIL; op->GetAnyOperationsAborted(&aborted); op->Release();
    return !added ? "Здесь нет корзины, поэтому ничего не удаляю" : FAILED(hr) || aborted ? "Часть файлов занята, они остались на месте" : nullptr;
}
// Картинку просим у Проводника в отдельном потоке: на видео он может думать секунду.
static u32 thumb[256 * 256]; static int thumbW, thumbH; static u32 thumbVersion; static wchar_t thumbPath[1300];
static DWORD WINAPI painter(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); int w = 0, h = 0; IShellItemImageFactory* maker = nullptr; HBITMAP bitmap = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(thumbPath, nullptr, IID_PPV_ARGS(&maker)))) { if (SUCCEEDED(maker->GetImage({256, 160}, SIIGBF_RESIZETOFIT, &bitmap))) { BITMAP b; if (GetObjectW(bitmap, sizeof b, &b) && b.bmWidth > 0 && b.bmWidth <= 256 && b.bmHeight > 0 && b.bmHeight <= 256) { w = b.bmWidth; h = b.bmHeight; } } maker->Release(); }
    if (w) {
        BITMAPINFO info = {}; info.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; HDC dc = GetDC(nullptr); if (!GetDIBits(dc, bitmap, 0, (UINT)h, thumb, &info, DIB_RGB_COLORS)) w = 0;
        ReleaseDC(nullptr, dc); bool clear = false; for (int i = 0; i < w * h; i++) clear |= thumb[i] >> 24 != 0;
        for (int i = 0; i < w * h; i++) { const u32 c = thumb[i], rest = clear ? 255 - (c >> 24) : 0; const auto mix = [&](int shift, u32 under) { return min(255u, (c >> shift & 255) + under * rest / 255); }; thumb[i] = mix(16, 0x20) | mix(8, 0x24) << 8 | mix(0, 0x2a) << 16 | 0xff000000u; }
    }
    if (bitmap) DeleteObject(bitmap);
    CoUninitialize(); thumbW = w; thumbH = h; thumbVersion++; InterlockedExchange(&drawing, 0); wake(); return 0;
}
const u32* preview(int n, int& w, int& h, u32& version) {
    if (demo || drawing || busy) return nullptr;
    if (n != drawn) {
        drawn = n; thumbW = 0; Path p; path_of(n, p); if (!nodes[n].size || p.n > 1190) return nullptr;  // файл в облаке не трогаем, иначе он начнёт скачиваться
        wide(p.s, thumbPath, 1300); drawing = 1; CloseHandle(CreateThread(nullptr, 1 << 20, painter, nullptr, 0, nullptr)); return nullptr;
    }
    w = thumbW; h = thumbH; version = thumbVersion; return thumbW ? thumb : nullptr;
}
bool gone(int n) { if (demo) return true; Path p; path_of(n, p); wchar_t w[1300]; memcpy(w, L"\\\\?\\", 8); wide(p.s, w + 4, 1290); return GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES; }
const char* start_path() {
    static char out[790]; static wchar_t full[1000]; int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; i++) { if (!lstrcmpW(argv[i], L"--demo")) { demo = true; return "D:\\"; } if (GetFullPathNameW(argv[i], 1000, full, nullptr) && utf8(full, out, 790) > 0) return out; }
    return nullptr;
}
void open_bin() { if (!demo) ShellExecuteW(window, L"open", L"shell:RecycleBinFolder", nullptr, nullptr, SW_SHOWNORMAL); }
bool pick_folder(Label& out) {
    IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return false;
    DWORD flags; d->GetOptions(&flags); d->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); bool ok = false; IShellItem* item = nullptr;
    if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&item))) { wchar_t* w = nullptr; if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &w))) { char text[790]; if (utf8(w, text, 790) > 0) { out = Label(text); ok = true; } CoTaskMemFree(w); } item->Release(); }
    d->Release(); return ok;
}
}
