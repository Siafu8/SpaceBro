// Скорость обхода: только читает. bash test/run.sh speed C:\\Windows
#include "base.h"
namespace os { extern int mostThreads; }
int wmain(int argc, wchar_t** argv) {
    start_tests(); if (argc < 2) return 2; wchar_t temp[300]; GetTempPathW(300, temp); SetEnvironmentVariableW(L"SIAFU_SPACE_DATA", (wide_(temp) + L"siafu-space-speed").c_str());  // размеры папок не кладём к настоящим
    for (const int threads : {16, 4}) {
        os::mostThreads = threads; LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); const Label r(utf(argv[1]).c_str()); os::scan(&r, 1); wait_until([] { return !os::scanning(); }, 600000, 5); QueryPerformanceCounter(&b);
        printf("потоков до %2d: %.2f с, файлов и папок %d, %s, закрытых папок %d\n", threads, (double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart, count, human(nodes[0].size).s, os::denied()); fflush(stdout);
    }
    return 0;
}
