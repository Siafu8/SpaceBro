// Счёт проверок и случайные числа, одни на все программы проверок.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>
using std::string; using std::vector;

struct Group { const char* name; int n, bad; }; static vector<Group> groups;
static void group(const char* name) { groups.push_back({name, 0, 0}); }
static bool ok(bool good, const char* f, ...) {
    Group& g = groups.back(); g.n++; if (good) return true;
    if (++g.bad > 6) return false;
    va_list a; va_start(a, f); printf("  НЕ ПРОШЛО [%s] ", g.name); vprintf(f, a); printf("\n"); va_end(a); return false;
}
#define CHECK(x) ok((x), "строка %d: %s", __LINE__, #x)
static int finish_tests() {
    int n = 0, bad = 0; for (const Group& g : groups) { printf("%5d  %s%s\n", g.n, g.name, g.bad ? (", НЕ ПРОШЛО " + std::to_string(g.bad)).c_str() : ""); n += g.n; bad += g.bad; }
    printf("проверок %d, ошибок %d\n", n, bad); return bad != 0;
}

static std::mt19937 dice(20261225);
static int pick(int n) { return (int)(dice() % (unsigned)n); }
static int between(int a, int b) { return a + pick(b - a + 1); }
[[maybe_unused]] static int myPart, allParts = 1, cases;  // набор делят несколько процессов
