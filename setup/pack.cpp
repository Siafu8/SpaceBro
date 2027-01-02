// Собирает установщик: pack <заготовка> <папка с программой> <результат>. Запускается только при сборке.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <compressapi.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "payload.h"
typedef unsigned long long u64; typedef unsigned u32;

static u64 sum_of(const BYTE* p, u64 n) { u64 h = 14695981039346656037ull, i = 0; for (; i + 8 <= n; i += 8) { u64 v; memcpy(&v, p + i, 8); h = (h ^ v) * 1099511628211ull; h ^= h >> 32; } for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
static std::string utf(const std::wstring& w) { std::string s((size_t)WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), (int)s.size(), nullptr, nullptr); return s; }
static bool read(const std::wstring& path, std::vector<BYTE>& out) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); LARGE_INTEGER size; if (f == INVALID_HANDLE_VALUE || !GetFileSizeEx(f, &size)) return false;
    out.resize((size_t)size.QuadPart); bool ok = true; for (size_t at = 0; at < out.size() && ok;) { DWORD got = 0; ok = ReadFile(f, out.data() + at, (DWORD)std::min<size_t>(out.size() - at, 1 << 26), &got, nullptr) && got; at += got; } CloseHandle(f); return ok;
}
static void walk(const std::wstring& root, const std::wstring& in, std::vector<std::wstring>& out) {
    WIN32_FIND_DATAW f; const HANDLE h = FindFirstFileW((root + L"\\" + in + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do { const std::wstring n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) walk(root, in + n + L"\\", out); else out.push_back(in + n); } while (FindNextFileW(h, &f));
    FindClose(h);
}
struct Job { std::vector<BYTE> plain, packed; bool ok = false; };
static DWORD WINAPI press(void* p) {
    Job& j = *(Job*)p; COMPRESSOR_HANDLE c = nullptr; if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &c)) return 1;
    DWORD whole = BLOCK; SetCompressorInformation(c, COMPRESS_INFORMATION_CLASS_BLOCK_SIZE, &whole, sizeof whole);  // без этого LZMS режет на куски по мегабайту и сжимает заметно хуже
    j.packed.resize(j.plain.size() + (1 << 20)); SIZE_T got = 0; j.ok = Compress(c, j.plain.data(), j.plain.size(), j.packed.data(), j.packed.size(), &got); j.packed.resize(got); CloseCompressor(c); return 0;
}
int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { printf("pack <stub.exe> <folder> <setup.exe>\n"); return 2; }
    std::vector<BYTE> out; if (!read(argv[1], out)) { printf("no stub\n"); return 1; }
    while (out.size() % 8) out.push_back(0);
    Trailer t = {}; memcpy(t.magic, MAGIC, 8); t.version = 1; t.stub = out.size(); std::vector<std::wstring> names; walk(argv[2], L"", names); if (names.empty()) { printf("no files\n"); return 1; }
    // Похожее кладём рядом: так сжимается лучше.
    const auto tail = [](const std::wstring& s) { const size_t d = s.rfind(L'.'); return d == std::wstring::npos ? std::wstring() : s.substr(d); };
    std::sort(names.begin(), names.end(), [&](const std::wstring& a, const std::wstring& b) { const auto x = tail(a), y = tail(b); return x != y ? x < y : a < b; });
    std::vector<BYTE> index, list; std::vector<Job> jobs(1); const auto put = [](std::vector<BYTE>& v, const void* p, size_t n) { v.insert(v.end(), (const BYTE*)p, (const BYTE*)p + n); };
    for (const auto& n : names) {
        std::vector<BYTE> f; if (!read(std::wstring(argv[2]) + L"\\" + n, f)) { printf("cannot read a file\n"); return 1; }
        const u64 size = f.size(); const std::string u = utf(n); const u32 k = (u32)u.size(); put(list, &size, 8); put(list, &k, 4); put(list, u.data(), k); t.total += size;
        for (size_t at = 0; at < f.size();) { if (jobs.back().plain.size() == BLOCK) jobs.emplace_back(); auto& p = jobs.back().plain; const size_t step = std::min<size_t>(BLOCK - p.size(), f.size() - at); p.insert(p.end(), f.begin() + (long long)at, f.begin() + (long long)(at + step)); at += step; }
    }
    if (jobs.back().plain.empty()) jobs.pop_back();
    SYSTEM_INFO si; GetSystemInfo(&si); const size_t threads = std::max<size_t>(1, std::min<size_t>(4, si.dwNumberOfProcessors / 2));  // половина процессора, чтобы компьютер не вставал
    for (size_t i = 0; i < jobs.size(); i += threads) { std::vector<HANDLE> h; for (size_t k = i; k < std::min(jobs.size(), i + threads); k++) h.push_back(CreateThread(nullptr, 0, press, &jobs[k], 0, nullptr)); for (const HANDLE x : h) { WaitForSingleObject(x, INFINITE); CloseHandle(x); } }
    const u32 blocks = (u32)jobs.size(), files = (u32)names.size(); put(index, &blocks, 4);
    for (const Job& j : jobs) { if (!j.ok) { printf("compression failed\n"); return 1; } const Block b = {out.size(), sum_of(j.packed.data(), j.packed.size()), (u32)j.packed.size(), (u32)j.plain.size()}; put(index, &b, sizeof b); put(out, j.packed.data(), j.packed.size()); }
    put(index, &files, 4); put(index, list.data(), list.size()); t.files = files; t.index = out.size(); t.indexSize = index.size(); t.indexSum = sum_of(index.data(), index.size()); put(out, index.data(), index.size()); while (out.size() % 8) out.push_back(0); put(out, &t, sizeof t);
    const HANDLE f = CreateFileW(argv[3], GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); DWORD got = 0; if (f == INVALID_HANDLE_VALUE || !WriteFile(f, out.data(), (DWORD)out.size(), &got, nullptr) || got != out.size()) { printf("cannot write\n"); return 1; }
    CloseHandle(f); printf("%u files, %.1f MB -> %.1f MB\n", files, (double)t.total / 1048576, (double)out.size() / 1048576); return 0;
}
