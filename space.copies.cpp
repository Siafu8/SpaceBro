// Одинаковые личные файлы: в программы, игры и проекты не заглядываем, см. personal. Сначала сверяем точную длину, потом начало, середину и конец, и только у подозрительных читаем всё целиком.
#include "space.win.h"
#include <bcrypt.h>

namespace demo { void find_copies(); }
using namespace win;

// ---------- SHA-256 из самой Windows ----------
struct Sum { u64 a, b; };
static bool operator==(const Sum& x, const Sum& y) { return x.a == y.a && x.b == y.b; }
static decltype(&BCryptOpenAlgorithmProvider) openAlgorithm; static decltype(&BCryptCreateHash) createHash; static decltype(&BCryptHashData) hashData; static decltype(&BCryptFinishHash) finishHash; static decltype(&BCryptDestroyHash) destroyHash;
static BCRYPT_ALG_HANDLE sha;
static bool load_sha() {
    if (sha) return true;
    const HMODULE lib = system_library(L"bcrypt.dll"); if (!lib) return false;
    openAlgorithm = (decltype(openAlgorithm))(void*)GetProcAddress(lib, "BCryptOpenAlgorithmProvider"); createHash = (decltype(createHash))(void*)GetProcAddress(lib, "BCryptCreateHash"); hashData = (decltype(hashData))(void*)GetProcAddress(lib, "BCryptHashData"); finishHash = (decltype(finishHash))(void*)GetProcAddress(lib, "BCryptFinishHash"); destroyHash = (decltype(destroyHash))(void*)GetProcAddress(lib, "BCryptDestroyHash");
    return openAlgorithm && createHash && hashData && finishHash && destroyHash && openAlgorithm(&sha, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0;
}

// ---------- Очередь на сверку ----------
struct Item { int node; u64 size, length, stamp; Sum sum; bool fine; };
static Item* items; static int itemCount; static LONG next_, stop_, threads_; static LONG64 done, all; static HANDLE boss;
static enum { LENGTH, EDGES, WHOLE } step_;  // что узнаём у файлов сейчас
static LONG state;  // 0 не искали, 1 ищем, 2 готово
static const u32 PIECE = 65536, BLOCK = 1 << 20, LOOK = 4096;  // LOOK: во сколько байтов полосе хода обходится вопрос о длине
static bool stopped() { return InterlockedCompareExchange(&stop_, 0, 0) != 0; }

u64 win::stamp_of(HANDLE h, u64* length) {  // изменился файл, изменится и отметка
    LARGE_INTEGER size; FILETIME t; if (!GetFileSizeEx(h, &size) || !GetFileTime(h, nullptr, nullptr, &t)) return 0;
    if (length) *length = (u64)size.QuadPart;
    const u64 s = ((u64)size.QuadPart * 0x9e3779b97f4a7c15ull) ^ ((u64)t.dwHighDateTime << 32 | t.dwLowDateTime); return s ? s : 1;
}
static bool read_at(HANDLE h, u64 at, u8* to, u32 n, DWORD& got) { OVERLAPPED o = {}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32); return ReadFile(h, to, n, &got, &o) && got; }
static bool sum_up(Item& it, wchar_t* path, u8* buffer) {
    { AcquireSRWLockShared(&tree); const int n = nodes[it.node].mark == GONE ? 0 : long_path(it.node, path); ReleaseSRWLockShared(&tree); if (!n) return false; }
    if (step_ == LENGTH) {  // места на диске мало: у сжатых файлов и на дисках с другим кластером оно разное при одном содержимом
        InterlockedExchangeAdd64(&done, LOOK); WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(path, GetFileExInfoStandard, &d)) return false;
        it.length = (u64)d.nFileSizeHigh << 32 | d.nFileSizeLow; return it.length > 0;
    }
    const HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_OPEN_NO_RECALL, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
    u64 length = 0; const u64 stamp = stamp_of(h, &length); BCRYPT_HASH_HANDLE hash = nullptr; bool ok = stamp && length && createHash(sha, &hash, nullptr, 0, nullptr, 0, 0) >= 0; DWORD got = 0;
    if (step_ == EDGES) {  // начало, середина и конец
        const u64 from[] = {0, length / 2, length > PIECE ? length - PIECE : 0};
        for (int i = 0; ok && i < 3; i++) ok = read_at(h, from[i], buffer, PIECE, got) && hashData(hash, buffer, got, 0) >= 0;
        InterlockedExchangeAdd64(&done, PIECE * 3);
    } else for (u64 at = 0; ok && at < length; at += got) { ok = !stopped() && read_at(h, at, buffer, BLOCK, got) && hashData(hash, buffer, got, 0) >= 0; if (ok) InterlockedExchangeAdd64(&done, got); }
    u8 out[32]; ok = ok && finishHash(hash, out, 32, 0) >= 0; if (ok) memcpy(&it.sum, out, sizeof it.sum);
    if (hash) destroyHash(hash);
    ok = ok && stamp_of(h) == stamp && it.length == length && (step_ == EDGES || it.stamp == stamp); it.stamp = stamp; CloseHandle(h); return ok;  // пока читали, файл не менялся
}
static DWORD WINAPI reader(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    u8* buffer = (u8*)VirtualAlloc(nullptr, BLOCK + WIDE * 2, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    while (buffer && !stopped()) { const LONG i = InterlockedIncrement(&next_) - 1; if (i >= itemCount) break; items[i].fine = sum_up(items[i], (wchar_t*)(buffer + BLOCK), buffer); if (i % 32 == 0 || step_ == WHOLE) wake(); }
    if (buffer) VirtualFree(buffer, 0, MEM_RELEASE);
    return 0;
}
static void ask_all(decltype(step_) what) {
    step_ = what; InterlockedExchange(&next_, 0); HANDLE crew[4]; int n = 0;
    for (int i = 0; i < threads_; i++) if (HANDLE h = CreateThread(nullptr, 1 << 18, reader, nullptr, 0, nullptr)) crew[n++] = h;
    if (!n) reader(nullptr);
    for (int i = 0; i < n; i++) { WaitForSingleObject(crew[i], INFINITE); CloseHandle(crew[i]); }
    int k = 0; for (int i = 0; i < itemCount; i++) if (items[i].fine) items[k++] = items[i];
    itemCount = k;
}
static bool earlier(const Item& a, const Item& b) {  // одинаковые встают рядом
    if (a.length != b.length) return a.length > b.length;
    if (a.sum.a != b.sum.a) return a.sum.a < b.sum.a;
    return a.sum.b != b.sum.b ? a.sum.b < b.sum.b : a.node < b.node;
}
static void sift(Item* a, int i, int n) { for (;;) { int big = i; for (int c = 2 * i + 1; c < min(n, 2 * i + 3); c++) if (earlier(a[big], a[c])) big = c; if (big == i) return; swap(a[i], a[big]); i = big; } }
static void arrange() { for (int i = itemCount / 2; i >= 0; i--) sift(items, i, itemCount); for (int n = itemCount - 1; n > 0; n--) { swap(items[0], items[n]); sift(items, 0, n); } }
static bool twins(const Item& a, const Item& b) { return a.length == b.length && a.sum == b.sum; }
static void keep_twins() { arrange(); int k = 0; for (int i = 0; i < itemCount;) { int j = i + 1; while (j < itemCount && twins(items[i], items[j])) j++; if (j - i > 1) while (i < j) items[k++] = items[i++]; i = j; } itemCount = k; }

// ---------- Поиск ----------
static u64 stamps[8000];
u64 win::copy_stamp(int node) { for (int c = 0; c < copiesCount; c++) for (int i = 0; i < copies[c].count; i++) if (copyNodes[copies[c].first + i] == node) return stamps[copies[c].first + i]; return 0; }
static bool untouchable(int n) { static thread_local Path p; return !path_of(n, p) || protected_path(p.s); }
static void publish() {
    os::Guard g; copiesCount = 0; int used = 0;
    for (int i = 0; i < itemCount;) {
        int j = i + 1; while (j < itemCount && twins(items[i], items[j])) j++;
        bool free = false; for (int q = i; q < j && !free; q++) free = !untouchable(items[q].node);
        const int n = j - i; const u64 size = nodes[items[i].node].size, extra = size * (u64)(n - 1);
        if (free && size) {  // хоть одну убрать можно, иначе показывать нечего
            int at = copiesCount; while (at > 0 && copies[at - 1].size * (u64)(copies[at - 1].count - 1) < extra) at--;
            if (at < 1000 && used + n <= 8000) { if (copiesCount == 1000) copiesCount--; for (int q = copiesCount++; q > at; q--) copies[q] = copies[q - 1]; copies[at] = {used, n, size}; for (int q = i; q < j; q++) { copyNodes[used] = items[q].node; stamps[used++] = items[q].stamp; } }
        }
        i = j;
    }
}
static DWORD WINAPI compare_all(void*) {
    items = nullptr; itemCount = 0; InterlockedExchange64(&done, 0); InterlockedExchange64(&all, 1); u64 cap = 0;
    if (load_sha()) { AcquireSRWLockShared(&tree); int n = 0; for (int i = 0; i < count; i++) n += nodes[i].kin < 0 && nodes[i].size >= 1 << 20 && nodes[i].mark != GONE; ReleaseSRWLockShared(&tree); cap = (u64)n + 1000; items = (Item*)VirtualAlloc(nullptr, sizeof(Item) * cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }
    if (items) {
        AcquireSRWLockShared(&tree); bool slow = false; judge_afresh(); for (int i = 0; i < count && (u64)itemCount < cap; i++) if (nodes[i].kin < 0 && nodes[i].size >= 1 << 20 && nodes[i].mark != GONE && !(nodes[i].flag & CLOUD) && personal(i)) items[itemCount++] = {i, nodes[i].size, 0, 0, {}, false};
        if (name_of(0)[0]) slow = rotating((wchar_t)name_of(0)[0]); else for (int c = nodes[0].child; c >= 0; c = nodes[c].next) slow |= rotating((wchar_t)name_of(c)[0]);
        ReleaseSRWLockShared(&tree); threads_ = slow ? 1 : 4;
        const auto plan = [](u64 each, bool whole_) { u64 rest = 0; for (int i = 0; i < itemCount; i++) rest += each + (whole_ ? max(items[i].length, items[i].size) : 0); InterlockedExchange64(&all, (LONG64)max((u64)1, (u64)done + rest)); };
        plan(LOOK + PIECE * 3, true); ask_all(LENGTH); keep_twins();
        if (!stopped()) { plan(PIECE * 3, true); ask_all(EDGES); keep_twins(); }
        // Длина и края совпали почти всегда у настоящих копий, но верим только полному чтению.
        if (!stopped()) { plan(0, true); ask_all(WHOLE); keep_twins(); }
        if (!stopped()) publish();
        VirtualFree(items, 0, MEM_RELEASE);
    }
    InterlockedExchange(&state, stopped() ? 0 : 2); wake(); return 0;
}
void win::stop_copies_and_wait() { InterlockedExchange(&stop_, 1); if (boss) { WaitForSingleObject(boss, INFINITE); CloseHandle(boss); boss = nullptr; } InterlockedExchange(&state, 0); }

namespace os {
void find_copies() {
    if (demo) { demo::find_copies(); InterlockedExchange(&state, 2); return; }
    if (InterlockedCompareExchange(&state, 0, 0) == 1 || scanning()) return;
    if (boss) { WaitForSingleObject(boss, INFINITE); }
    InterlockedExchange(&stop_, 0); InterlockedExchange(&state, 1); InterlockedExchange64(&done, 0); copiesCount = 0; if (!start_thread(boss, compare_all)) InterlockedExchange(&state, 0);
}
void stop_copies() { InterlockedExchange(&stop_, 1); if (InterlockedCompareExchange(&state, 0, 0) != 1) InterlockedExchange(&state, 0); }
float copies_progress() { const LONG s = InterlockedCompareExchange(&state, 0, 0); return s == 0 ? -1 : s == 2 ? 1 : min(.99f, (float)((double)InterlockedCompareExchange64(&done, 0, 0) / (double)max((LONG64)1, InterlockedCompareExchange64(&all, 0, 0)))); }
}
