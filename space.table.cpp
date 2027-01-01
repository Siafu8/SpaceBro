// Список файлов в таблицу CSV, её открывает Excel. Сверху самые тяжёлые: даже если таблица обрежет хвост, пропадёт только мелочь.
#include "space.win.h"
#include <shlobj.h>
#include <shobjidl.h>
#include <stdlib.h>

using namespace win;
struct Row { u64 size; int node; };
static HANDLE worker; static LONG stage, stop_; static wchar_t target[WIDE + 8], draft[WIDE + 16]; static int from; static Filter only;
static const int SHEET = 1 << 20;
struct Sheet { HANDLE file; char* s; int n; bool ok; };

static void flush(Sheet& t) { DWORD got = 0; if (t.n && (!WriteFile(t.file, t.s, (DWORD)t.n, &got, nullptr) || got != (DWORD)t.n)) t.ok = false; t.n = 0; }
static void add(Sheet& t, const char* v) { while (*v) t.s[t.n++] = *v++; }
static void quoted(Sheet& t, const char* v) {
    add(t, "\"");
    for (; *v; v++) { if ((u8)*v == 0xed && (u8)v[1] >= 0xa0) { add(t, "\xef\xbf\xbd"); v += 2; continue; } if (*v == '"') add(t, "\""); t.s[t.n++] = *v; }  // обломок буквы в таблицу не пишем, иначе её не прочтут
    add(t, "\"");
}
static void date(Sheet& t, int day) {  // 2026-12-25 из числа дней с 1970 года
    const int z = day + 719468, era = z / 146097, d = z - era * 146097, year = (d - d / 1460 + d / 36524 - d / 146096) / 365, rest = d - (365 * year + year / 4 - year / 100), m = (5 * rest + 2) / 153, month = m < 10 ? m + 3 : m - 9, number = rest - (153 * m + 2) / 5 + 1;
    const auto two = [](int v) { return Label(v < 10 ? "0" : "").add((i64)v); }; add(t, Label().add((i64)(year + era * 400 + (month < 3))).add("-").add(two(month).s).add("-").add(two(number).s).s);
}
static int bigger(const void* a, const void* b) { const Row &x = *(const Row*)a, &y = *(const Row*)b; return x.size != y.size ? x.size > y.size ? -1 : 1 : x.node < y.node ? -1 : 1; }
static bool alive(int n) { for (; n >= 0; n = nodes[n].parent) if (nodes[n].mark == GONE) return false; return true; }
static bool write_rows(Sheet& t) {
    Row* rows = (Row*)VirtualAlloc(nullptr, ((SIZE_T)count + 1) * sizeof(Row), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!rows) return false;
    const bool files = !only.empty(); int n = 0; const int most = count;  // под фильтром нужны сами файлы, без папок вокруг них
    AcquireSRWLockShared(&tree); for (int i = from; i < most; i++) if (nodes[i].size && (!files || (nodes[i].kin < 0 && passes(i, only))) && inside(i, from) && alive(i)) rows[n++] = {nodes[i].size, i}; ReleaseSRWLockShared(&tree);
    qsort(rows, (size_t)n, sizeof(Row), bigger);
    wchar_t mark[8] = {}; GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SLIST, mark, 8); const char* next = mark[0] == L';' ? ";" : ",";  // чем делят столбцы на этом компьютере
    add(t, "\xef\xbb\xbf"); const char* const HEAD[] = {"Путь", "Вид", "Занято, байт", "Файлов", "Изменён"}; for (int i = 0; i < 5; i++) { if (i) add(t, next); quoted(t, T(HEAD[i])); } add(t, "\r\n");
    Path p;
    for (int i = 0; i < n && t.ok && !InterlockedCompareExchange(&stop_, 0, 0); i++) {
        AcquireSRWLockShared(&tree); const Node f = nodes[rows[i].node]; const bool here = alive(rows[i].node) && path_of(rows[i].node, p); ReleaseSRWLockShared(&tree); if (!here) continue;
        quoted(t, p.s); add(t, next); quoted(t, T(f.kin >= 0 ? "Папка" : TYPE[f.type].title)); add(t, next); add(t, Label().add((i64)f.size).s); add(t, next); add(t, Label().add((i64)f.files).s); add(t, next); date(t, f.day); add(t, "\r\n");
        if (t.n > SHEET - 2 * (int)sizeof p.s - 2000) flush(t);
    }
    flush(t); VirtualFree(rows, 0, MEM_RELEASE); return t.ok && !InterlockedCompareExchange(&stop_, 0, 0);
}
static DWORD WINAPI write_all(void*) {  // сначала в соседний файл: если что-то пойдёт не так, прежняя таблица останется целой
    Sheet t = {INVALID_HANDLE_VALUE, (char*)VirtualAlloc(nullptr, SHEET, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), 0, true}; const int n = lstrlenW(target); bool good = false;
    for (wchar_t c = L'0'; c <= L'9' && t.file == INVALID_HANDLE_VALUE; c++) { lstrcpyW(draft, target); lstrcpyW(draft + n, L".part"); draft[n + 5] = c; draft[n + 6] = 0; t.file = CreateFileW(draft, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr); if (t.file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) break; }
    if (t.file != INVALID_HANDLE_VALUE) { good = t.s && write_rows(t); CloseHandle(t.file); good = good && MoveFileExW(draft, target, MOVEFILE_REPLACE_EXISTING); if (!good) DeleteFileW(draft); }
    if (t.s) VirtualFree(t.s, 0, MEM_RELEASE);
    InterlockedExchange(&stage, good ? 2 : 3); wake(); return 0;
}
void win::start_table(int root, const Filter& f, const wchar_t* path) {
    if (InterlockedCompareExchange(&stage, 1, 0)) return;
    lstrcpynW(target, path, WIDE); from = root; only = f; InterlockedExchange(&stop_, 0); if (!start_thread(worker, write_all)) InterlockedExchange(&stage, 3);
}
namespace os {
void save_table(int root, const char* name, const Filter& f) {
    IFileSaveDialog* d = nullptr; IShellItem* item = nullptr; wchar_t* path = nullptr; if (demo || FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return;
    wchar_t w[300] = L"SpaceBro "; const int n = to_wide(name, w + 9, 260); for (wchar_t* c = w; *c; c++) for (const wchar_t* no = L"\\/:*?\"<>|"; *no; no++) if (*c == *no) *c = L' ';
    if (!n) w[8] = 0;
    const COMDLG_FILTERSPEC kind = {L"CSV", L"*.csv"}; d->SetFileTypes(1, &kind); d->SetDefaultExtension(L"csv"); d->SetFileName(w); DWORD flags = 0; d->GetOptions(&flags); d->SetOptions(flags | FOS_FORCEFILESYSTEM);
    if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&item))) { if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && !scanning()) start_table(root, f, path); CoTaskMemFree(path); item->Release(); }
    d->Release();
}
int table_state() { const LONG s = InterlockedCompareExchange(&stage, 0, 0); if (s > 1) InterlockedExchange(&stage, 0); return (int)s; }
void stop_table() { InterlockedExchange(&stop_, 1); if (worker) { WaitForSingleObject(worker, INFINITE); CloseHandle(worker); worker = nullptr; } InterlockedExchange(&stage, 0); }
}
