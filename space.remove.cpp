// Удаление. Только в корзину и только то, что человек видел на карте: перед этим каждый файл узнаём заново.
#include "space.win.h"
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <initializer_list>

using namespace win;
Fate os::fates[20000];

struct Task { int node; wchar_t* path; u64 id, stamp; bool dir; };
static Task* tasks; static int total; static LONG stage, doneItems; static HANDLE worker;

// ---------- Тот ли это файл ----------
struct Face { u64 volume, a, b; };
static bool look(HANDLE h, Face& f, DWORD& attr) {
    BY_HANDLE_FILE_INFORMATION i; if (!GetFileInformationByHandle(h, &i)) return false;
    attr = i.dwFileAttributes; f = {i.dwVolumeSerialNumber, (u64)i.nFileIndexHigh << 32 | i.nFileIndexLow, 0};
    FILE_ID_INFO wide; if (GetFileInformationByHandleEx(h, FileIdInfo, &wide, sizeof wide)) { f.volume = wide.VolumeSerialNumber; memcpy(&f.a, &wide.FileId, 16); }
    return true;
}
static HANDLE open_it(const wchar_t* path, DWORD access = FILE_READ_ATTRIBUTES) { return CreateFileW(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr); }
static bool link(HANDLE h, DWORD attr) { FILE_ATTRIBUTE_TAG_INFO t = {}; return attr & FILE_ATTRIBUTE_REPARSE_POINT && (!GetFileInformationByHandleEx(h, FileAttributeTagInfo, &t, sizeof t) || t.ReparseTag & 0x20000000); }
static Fate closed() { return os::admin() ? REFUSED : RIGHTS; }  // Windows не пускает: администратора попросить ещё можно, а если мы и есть администратор, то всё
static Fate verdict_of(DWORD e) { return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? ABSENT : e == ERROR_SHARING_VIOLATION ? LOCKED : e == ERROR_ACCESS_DENIED ? closed() : REFUSED; }
static Fate inside_of(wchar_t* path, int n, int& left) {  // что в папке не отдают: занятое важнее закрытого, права тут не помогут
    if (n + 3 >= WIDE) return REMOVED;
    lstrcpyW(path + n, L"\\*"); WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileExW(path, FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, 0); path[n] = 0; if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_ACCESS_DENIED ? closed() : REMOVED;
    Fate worst = REMOVED;
    do {
        if (!lstrcmpW(f.cFileName, L".") || !lstrcmpW(f.cFileName, L"..")) continue;
        const int m = lstrlenW(f.cFileName); if (--left < 0 || n + m + 4 >= WIDE) break;
        path[n] = L'\\'; lstrcpyW(path + n + 1, f.cFileName); Fate one = REMOVED; const HANDLE o = open_it(path, DELETE); if (o == INVALID_HANDLE_VALUE) one = verdict_of(GetLastError()); else CloseHandle(o);
        if (one == REMOVED && f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) one = inside_of(path, n + 1 + m, left);
        path[n] = 0; if (one == LOCKED) { worst = LOCKED; break; } if (one == RIGHTS || one == REFUSED) worst = one;
    } while (FindNextFileW(h, &f));
    FindClose(h); return worst;
}
static Fate why_not(const wchar_t* path) {  // почему он остался на месте
    const HANDLE h = open_it(path, DELETE); if (h == INVALID_HANDLE_VALUE) return verdict_of(GetLastError());
    BY_HANDLE_FILE_INFORMATION i = {}; const bool dir = GetFileInformationByHandle(h, &i) && i.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !(i.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT); CloseHandle(h); if (!dir) return LOCKED;
    static wchar_t deep[WIDE]; int left = 4000; lstrcpynW(deep, path, WIDE); const Fate f = inside_of(deep, lstrlenW(deep), left); return f == REMOVED ? LOCKED : f;  // саму папку удалить можно, значит мешает что-то внутри
}
static bool recognise(const Task& t, Face& face, Fate& fate) {
    static wchar_t real[WIDE]; const HANDLE h = open_it(t.path); if (h == INVALID_HANDLE_VALUE) { fate = verdict_of(GetLastError()); if (fate == LOCKED) fate = REFUSED; return false; }
    DWORD attr = 0; BY_HANDLE_FILE_INFORMATION i = {}; fate = CHANGED;
    const bool same_ = look(h, face, attr) && GetFileInformationByHandle(h, &i) && !!(attr & FILE_ATTRIBUTE_DIRECTORY) == t.dir && !link(h, attr) && final_path(h, real) && CompareStringOrdinal(real, -1, t.path, -1, TRUE) == CSTR_EQUAL
        && (!t.id || win::face(t.path[4], (u64)i.nFileIndexHigh << 32 | i.nFileIndexLow) == t.id) && (!t.stamp || stamp_of(h) == t.stamp);
    CloseHandle(h); return same_;
}
// Пока Проводник работает, папки выше файла держим открытыми: подменить их ссылкой в это время нельзя.
static HANDLE held[3000]; static u64 heldKey[3000]; static int heldCount;
static void let_go() { while (heldCount) CloseHandle(held[--heldCount]); }
static bool hold_parents(const wchar_t* path, Fate& fate) {
    fate = REFUSED;
    static wchar_t part[WIDE]; u64 key = 14695981039346656037ull;
    for (int i = 0; path[i]; i++) {
        part[i] = path[i]; key = (key ^ path[i]) * 1099511628211ull; if (path[i] != L'\\' || i < 6) continue;
        bool known = false; for (int k = 0; k < heldCount && !known; k++) known = heldKey[k] == key;
        if (known) continue;
        if (heldCount == 3000) return false;
        part[i + (i == 6)] = 0; HANDLE h = INVALID_HANDLE_VALUE; for (const DWORD access : {FILE_LIST_DIRECTORY, FILE_TRAVERSE}) if (h == INVALID_HANDLE_VALUE) h = CreateFileW(part, access, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        part[i] = L'\\';
        if (h == INVALID_HANDLE_VALUE) { fate = verdict_of(GetLastError()); if (fate != RIGHTS) fate = REFUSED; return false; }
        held[heldCount] = h; heldKey[heldCount++] = key; Face f; DWORD attr = 0; if (!look(h, f, attr) || link(h, attr)) return false;
    }
    return true;
}

// ---------- Разговор с Проводником ----------
// Проводник правит пути по-своему: «папка.» для него «папка». Поэтому его находку сверяем с нашим файлом.
static bool matches(IShellItem* item, const Face& want) {
    wchar_t* w = nullptr; if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &w)) || !w) return false;
    const HANDLE h = open_it(w); CoTaskMemFree(w); if (h == INVALID_HANDLE_VALUE) return false;
    Face f; DWORD attr; const bool ok = look(h, f, attr) && f.volume == want.volume && f.a == want.a && f.b == want.b; CloseHandle(h); return ok;
}
static IShellItem* shell_item(const wchar_t* path, const Face& face) {
    static wchar_t small_[WIDE]; IShellItem* item = nullptr;
    for (int turn = 0; turn < 2; turn++) {
        const wchar_t* ask = path + 4; if (turn) { const DWORD n = GetShortPathNameW(path, small_, WIDE); if (!n || n >= (DWORD)WIDE) break; ask = small_[0] == L'\\' ? small_ + 4 : small_; }  // длинное или странное имя: пробуем короткое, как в старой Windows
        if (lstrlenW(ask) < 259 && SUCCEEDED(SHCreateItemFromParsingName(ask, nullptr, IID_PPV_ARGS(&item)))) { if (matches(item, face)) return item; item->Release(); item = nullptr; }
    }
    return nullptr;
}
static HANDLE line = INVALID_HANDLE_VALUE; static bool helping;  // канал между программой и её помощником с правами. helping: мы и есть помощник
static bool put_(const void* p, DWORD n) { for (DWORD got = 0; n; n -= got, p = (const char*)p + got) if (!WriteFile(line, p, min(n, (DWORD)60000), &got, nullptr) || !got) return false; return true; }
static bool take(void* p, DWORD n) { for (DWORD got = 0; n; n -= got, p = (char*)p + got) if (!ReadFile(line, p, min(n, (DWORD)60000), &got, nullptr) || !got) return false; return true; }
enum Word : u32 { HELLO = 0x52425053, STEP = 1, ANSWER = 2 };
static void moved_on() { if (!helping) { wake(); return; } const u32 m[2] = {STEP, (u32)InterlockedCompareExchange(&doneItems, 0, 0)}; put_(m, sizeof m); }
struct Sink : IFileOperationProgressSink {  // если файл не поместится в корзину, Windows молча стёрла бы его насовсем. Не даём
    bool tooBig = false; wchar_t where[1200] = {};
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override { if (IsEqualIID(id, __uuidof(IUnknown)) || IsEqualIID(id, __uuidof(IFileOperationProgressSink))) { *out = this; return S_OK; } *out = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE StartOperations() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem* item) override {
        if (flags & TSF_DELETE_RECYCLE_IF_POSSIBLE) return S_OK;
        tooBig = true; wchar_t* w = nullptr; if (item && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &w)) && w) lstrcpynW(where, w, 1200);
        CoTaskMemFree(w); return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem*, HRESULT, IShellItem*) override { InterlockedIncrement(&doneItems); moved_on(); return S_OK; }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResetTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE PauseTimer() override { return S_OK; }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override { return S_OK; }
};
static const int BATCH = 400;
static int perform(const int* list, int n) {  // возвращает, сколько дел из списка разобрано
    IFileOperation* op = nullptr; Sink sink; DWORD cookie = 0; static wchar_t asked[BATCH][260]; int added[BATCH], k = 0;
    if (FAILED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&op)))) { for (int i = 0; i < n; i++) os::fates[list[i]] = REFUSED; return n; }
    op->SetOwnerWindow(window); op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | FOFX_RECYCLEONDELETE); op->Advise(&sink, &cookie);
    for (int i = 0; i < n; i++) {
        const int t = list[i]; Fate& fate = os::fates[t]; Face face; if (!recognise(tasks[t], face, fate)) continue;
        if (!hold_parents(tasks[t].path, fate)) continue;
        if (!recognise(tasks[t], face, fate)) continue;  // ещё раз, уже при закреплённых папках
        fate = REFUSED; IShellItem* item = shell_item(tasks[t].path, face); if (!item) continue;
        wchar_t* w = nullptr; if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &w)) && SUCCEEDED(op->DeleteItem(item, nullptr))) { lstrcpynW(asked[k], w, 260); added[k++] = i; }
        CoTaskMemFree(w); item->Release();
    }
    int seen = n;
    if (k) {
        op->PerformOperations(); int stuck = -1;
        if (sink.tooBig) for (int i = 0; i < k && stuck < 0; i++) { const int l = lstrlenW(asked[i]); if (CompareStringOrdinal(sink.where, min(l, lstrlenW(sink.where)), asked[i], l, TRUE) == CSTR_EQUAL && (!sink.where[l] || sink.where[l] == L'\\')) stuck = i; }
        for (int i = 0; i < k; i++) {
            const int t = list[added[i]]; if (missing(tasks[t].path)) { os::fates[t] = REMOVED; continue; }
            if (i == stuck || (sink.tooBig && stuck < 0)) { os::fates[t] = NO_BIN; continue; }
            if (stuck >= 0 && i > stuck) { seen = added[i]; break; }  // отказ остановил и остальных, берём их заново
            os::fates[t] = why_not(tasks[t].path);
        }
    }
    op->Unadvise(cookie); op->Release(); let_go(); return seen;
}
static bool twin_lives(int node) {  // у копии должен остаться настоящий близнец. Если человек выбрал все сами, это его решение
    static wchar_t path[WIDE]; bool others = false;
    for (int c = 0; c < copiesCount; c++) {
        bool mine = false; for (int i = 0; i < copies[c].count; i++) mine |= copyNodes[copies[c].first + i] == node;
        if (!mine) continue;
        for (int i = 0; i < copies[c].count; i++) {
            const int n = copyNodes[copies[c].first + i]; bool leaving = n == node; for (int p = n; p >= 0; p = nodes[p].parent) leaving |= nodes[p].mark != NONE;
            if (leaving) continue;
            others = true; if (!long_path(n, path)) continue;
            const HANDLE h = open_it(path); const bool ok = h != INVALID_HANDLE_VALUE && stamp_of(h) == copy_stamp(n); if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
            if (ok) return true;
        }
    }
    return !others;
}
static void work(const int* list, int n) {  // сами дела, по порядку
    int noBin[32] = {}; const LONG before = InterlockedCompareExchange(&doneItems, 0, 0);
    for (int at = 0; at < n;) {
        int k = min(BATCH, n - at); if (noBin[tasks[list[at]].path[4] & 31] >= 3) { os::fates[list[at++]] = NO_BIN; continue; }  // корзина на этом диске выключена
        k = max(1, perform(list + at, k)); for (int i = at; i < at + k; i++) { int& bad = noBin[tasks[list[i]].path[4] & 31]; if (os::fates[list[i]] == NO_BIN) bad++; else if (os::fates[list[i]] == REMOVED) bad = 0; }
        at += k; InterlockedExchange(&doneItems, before + (LONG)at); moved_on();
    }
}

// ---------- Права администратора ----------
// Сама программа работает без прав. Когда они нужны, Windows запускает ещё одну SpaceBro без окна. Та получает список по каналу, проверяет в нём всё заново, кладёт в ту же корзину и закрывается.
struct Order { u64 id, stamp; u32 dir, length; };  // следом путь
static HANDLE raise_(const wchar_t* args) {
    wchar_t exe[1000]; const DWORD n = GetModuleFileNameW(nullptr, exe, 1000); if (!n || n >= 1000) return nullptr;
    SHELLEXECUTEINFOW i = {}; i.cbSize = sizeof i; i.fMask = SEE_MASK_NOASYNC | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI; i.hwnd = window; i.lpVerb = L"runas"; i.lpFile = exe; i.lpParameters = args; i.nShow = SW_HIDE; return ShellExecuteExW(&i) ? i.hProcess : nullptr;
}
HANDLE (*win::raise)(const wchar_t*) = raise_;
static bool same_program(DWORD pid) {  // на том конце тоже SpaceBro, причём из этого же файла
    wchar_t a[1000], b[1000]; DWORD n = 1000; const HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return false;
    const bool ok = QueryFullProcessImageNameW(p, 0, a, &n); CloseHandle(p); if (!ok) return false;
    n = 1000; return QueryFullProcessImageNameW(GetCurrentProcess(), 0, b, &n) && CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}
static bool same_person(DWORD pid) {  // права мог дать другой человек, тогда файлы ушли бы в его корзину
    alignas(16) BYTE two[2][128]; const HANDLE other = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); bool good = other != nullptr;
    for (int i = 0; i < 2 && good; i++) { HANDLE t; DWORD got; good = OpenProcessToken(i ? other : GetCurrentProcess(), TOKEN_QUERY, &t); if (good) { good = GetTokenInformation(t, TokenUser, two[i], sizeof two[i], &got); CloseHandle(t); } }
    if (other) CloseHandle(other);
    return good && EqualSid(((TOKEN_USER*)two[0])->User.Sid, ((TOKEN_USER*)two[1])->User.Sid);
}
static void through_boss(const int* list, int n) {  // остаток отдаём помощнику с правами
    u64 dice[2] = {}; typedef BOOLEAN(APIENTRY * Random)(PVOID, ULONG); const HMODULE lib = system_library(L"advapi32.dll"); const auto random = lib ? (Random)(void*)GetProcAddress(lib, "SystemFunction036") : nullptr; if (!random || !random(dice, sizeof dice)) return;
    wchar_t name[90], args[140]; wsprintfW(name, L"\\\\.\\pipe\\spacebro-%08x%08x%08x%08x", (u32)(dice[0] >> 32), (u32)dice[0], (u32)(dice[1] >> 32), (u32)dice[1]); wsprintfW(args, L"--remove %s %u", name, GetCurrentProcessId());
    line = CreateNamedPipeW(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 1 << 16, 1 << 16, 0, nullptr); if (line == INVALID_HANDLE_VALUE) return;
    bool good = false; const HANDLE boss = raise(args);  // здесь Windows спрашивает человека. Отказ: всё остаётся на месте
    if (boss) {
        for (const u64 end = GetTickCount64() + 30000; GetTickCount64() < end;) { if (ConnectNamedPipe(line, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED) { good = true; break; } if (GetLastError() == ERROR_NO_DATA || WaitForSingleObject(boss, 15) != WAIT_TIMEOUT) break; }
        ULONG who = 0; DWORD mode = PIPE_READMODE_BYTE | PIPE_WAIT; good = good && GetNamedPipeClientProcessId(line, &who) && who == GetProcessId(boss) && SetNamedPipeHandleState(line, &mode, nullptr, nullptr);
        const u32 head[2] = {HELLO, (u32)n}; good = good && put_(head, sizeof head);
        for (int i = 0; i < n && good; i++) { const Task& t = tasks[list[i]]; const Order o = {t.id, t.stamp, t.dir, (u32)lstrlenW(t.path)}; good = put_(&o, sizeof o) && put_(t.path, o.length * 2); }
        const LONG before = InterlockedCompareExchange(&doneItems, 0, 0); static u8 said[20000]; bool answered = false;
        for (u32 m[2]; good && take(m, sizeof m);) {
            if (m[0] == STEP) { InterlockedExchange(&doneItems, before + (LONG)min(m[1], (u32)n)); wake(); continue; }
            answered = m[0] == ANSWER && m[1] == (u32)n && take(said, (DWORD)n); break;
        }
        for (int i = 0; i < n && good; i++) { Fate& f = os::fates[list[i]]; if (missing(tasks[list[i]].path)) f = answered && said[i] == ABSENT ? ABSENT : REMOVED; else if (answered && said[i] <= STRANGER) f = said[i] == REMOVED || said[i] == RIGHTS ? REFUSED : (Fate)said[i]; }  // помощник оборвался: верим только диску
        CloseHandle(boss);
    }
    CloseHandle(line); line = INVALID_HANDLE_VALUE;
}
bool win::sane_order(const wchar_t* path, int length) {  // защита та же, что в окне, и путь только буквальный
    static char plain[WIDE * 3];
    return length > 7 && length < WIDE && lstrlenW(path) == length && CompareStringOrdinal(path, 4, L"\\\\?\\", 4, FALSE) == CSTR_EQUAL && path[5] == L':' && path[6] == L'\\' && to_utf8(path + 4, length - 4, plain, sizeof plain) > 0 && !protection(plain, true);
}
int win::serve_removal(const wchar_t* text) {  // --remove <канал> <номер процесса>
    static const wchar_t KEY[] = L"--remove \\\\.\\pipe\\spacebro-"; const int k = lstrlenW(KEY); const wchar_t* at = text; while (*at && (lstrlenW(at) < k || CompareStringOrdinal(at, k, KEY, k, FALSE) != CSTR_EQUAL)) at++;
    if (!*at) return -1;
    wchar_t name[90]; int n = 0; for (const wchar_t* s = at + 9; *s && *s != L' ' && n < 80; s++) { const bool tail = n >= k - 9; if (tail && !((*s >= L'0' && *s <= L'9') || (*s >= L'a' && *s <= L'f'))) return 2; name[n++] = *s; } name[n] = 0;
    DWORD boss = 0; for (const wchar_t* s = at + 9 + n + 1; *s >= L'0' && *s <= L'9'; s++) boss = boss * 10 + (DWORD)(*s - L'0'); if (n != k - 9 + 32 || !boss) return 2;
    line = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr); ULONG who = 0; if (line == INVALID_HANDLE_VALUE) return 3;
    if (!GetNamedPipeServerProcessId(line, &who) || who != boss || !same_program(boss)) return 4;
    u32 head[2]; if (!take(head, sizeof head) || head[0] != HELLO || !head[1] || head[1] > 20000) return 5;
    total = (int)head[1]; tasks = (Task*)VirtualAlloc(nullptr, sizeof(Task) * (size_t)total, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!tasks) return 6;
    const bool own = same_person(boss); static wchar_t path[WIDE]; static int list[20000]; int ready = 0; helping = true;
    for (int i = 0; i < total; i++) {
        Order o; if (!take(&o, sizeof o) || o.length < 8 || o.length >= (u32)WIDE || !take(path, o.length * 2)) return 5;
        path[o.length] = 0; Task& t = tasks[i]; t.id = o.id; t.stamp = o.stamp; t.dir = o.dir; os::fates[i] = own ? REFUSED : STRANGER; const wchar_t root[] = {path[4], L':', L'\\', 0};
        if (!own || !sane_order(path, (int)o.length) || !t.id) continue;  // без приметы не узнать, тот ли это файл
        if (GetDriveTypeW(root) != DRIVE_FIXED) { os::fates[i] = NO_BIN; continue; }
        if (!(t.path = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)o.length + 1) * 2))) continue;
        memcpy(t.path, path, ((size_t)o.length + 1) * 2); list[ready++] = i;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); work(list, ready); CoUninitialize();
    static u8 said[20000]; for (int i = 0; i < total; i++) said[i] = os::fates[i];
    const u32 m[2] = {ANSWER, (u32)total}; return put_(m, sizeof m) && put_(said, (DWORD)total) && FlushFileBuffers(line) ? 0 : 7;
}

static bool withBoss;
static DWORD WINAPI remove_all(void*) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); static wchar_t path[WIDE]; static int list[20000]; int n = 0;
    for (int i = 0; i < total; i++) {
        Task& t = tasks[i]; os::fates[i] = REFUSED; Path p; int k; { AcquireSRWLockShared(&tree); k = path_of(t.node, p) && !protection(p.s, true) ? long_path(t.node, path) : 0; t.id = k && ids ? ids[t.node] : 0; t.dir = nodes[t.node].kin >= 0; ReleaseSRWLockShared(&tree); }
        if (!k || !(t.path = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, ((SIZE_T)k + 1) * 2))) continue;
        memcpy(t.path, path, ((size_t)k + 1) * 2); const wchar_t root[] = {path[4], L':', L'\\', 0}; if (GetDriveTypeW(root) != DRIVE_FIXED) { os::fates[i] = NO_BIN; continue; }  // на флешке корзины нет
        t.stamp = copy_stamp(t.node); if (t.stamp && !twin_lives(t.node)) { os::fates[i] = CHANGED; continue; }
        list[n++] = i;
    }
    InterlockedExchange(&doneItems, (LONG)(total - n)); work(list, n);
    if (withBoss && !os::admin()) { int k = 0; for (int i = 0; i < n; i++) if (os::fates[list[i]] == RIGHTS) list[k++] = list[i]; InterlockedExchange(&doneItems, (LONG)(total - k)); if (k) through_boss(list, k); }
    for (int i = 0; i < total; i++) if (tasks[i].path) HeapFree(GetProcessHeap(), 0, tasks[i].path);
    VirtualFree(tasks, 0, MEM_RELEASE); tasks = nullptr; CoUninitialize(); InterlockedExchange(&stage, 2); wake(); return 0;
}
// Ещё до вопроса «Убрать?» смотрю, что без прав не уйдёт, чтобы сказать об этом сразу. Только спрашиваю у Windows, ничего не трогаю.
static int asked_[20000], askedCount; static LONG weighTurn, weighNeed, weighDone = 1; static HANDLE scales;
static DWORD WINAPI weigh_all(void* turn) {
    static wchar_t path[WIDE]; LONG need = 0;
    for (int i = 0; i < askedCount && InterlockedCompareExchange(&weighTurn, 0, 0) == (LONG)(LONG_PTR)turn; i++) {
        AcquireSRWLockShared(&tree); const int k = asked_[i] < count ? long_path(asked_[i], path) : 0; ReleaseSRWLockShared(&tree); if (!k) continue;
        const HANDLE h = open_it(path, DELETE); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); else if (GetLastError() == ERROR_ACCESS_DENIED) { InterlockedExchange(&weighNeed, ++need); if (need < 3) wake(); }
    }
    InterlockedExchange(&weighDone, 1); wake(); return 0;
}
namespace os {
static bool fake_lock(int n) { Path p; return path_of(n, p) && risky_path(p.s); }  // на выдуманном диске права нужны там же, где в жизни
void weigh(const int* list, int n) {
    const LONG turn = InterlockedIncrement(&weighTurn); if (scales) { WaitForSingleObject(scales, INFINITE); CloseHandle(scales); scales = nullptr; }
    InterlockedExchange(&weighNeed, 0); InterlockedExchange(&weighDone, 1); if (admin() || n < 1) return;
    if (demo) { int need = 0; for (int i = 0; i < n; i++) need += fake_lock(list[i]); InterlockedExchange(&weighNeed, need); return; }
    askedCount = min(n, 20000); memcpy(asked_, list, sizeof(int) * (size_t)askedCount); InterlockedExchange(&weighDone, 0); if (!start_thread(scales, weigh_all, (void*)(LONG_PTR)turn)) InterlockedExchange(&weighDone, 1);
}
int weighed(bool* sure) { if (sure) *sure = InterlockedCompareExchange(&weighDone, 0, 0); return (int)InterlockedCompareExchange(&weighNeed, 0, 0); }
void recycle(const int* list, int n, bool boss) {
    if (InterlockedCompareExchange(&stage, 0, 0) || n < 1) return;
    total = min(n, 20000); withBoss = boss; InterlockedExchange(&doneItems, 0);
    if (demo) { for (int i = 0; i < total; i++) fates[i] = !boss && fake_lock(list[i]) ? RIGHTS : REMOVED; InterlockedExchange(&stage, 2); wake(); return; }
    tasks = (Task*)VirtualAlloc(nullptr, sizeof(Task) * (size_t)total, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); for (int i = 0; i < total; i++) { fates[i] = REFUSED; if (tasks) tasks[i].node = list[i]; }
    InterlockedExchange(&stage, 1); if (!tasks || !start_thread(worker, remove_all)) InterlockedExchange(&stage, 2);
}
float recycle_progress() { const LONG s = InterlockedCompareExchange(&stage, 0, 0); return s == 0 ? -1 : s == 2 ? 1 : min(.99f, (float)InterlockedCompareExchange(&doneItems, 0, 0) / (float)max(1, total)); }
void recycle_done() { InterlockedExchange(&stage, 0); }
}
