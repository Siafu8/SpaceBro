// Список файлов деревом: что раскрыто, в каком порядке, какие строки сейчас видны.
#include "space.h"

Line lines[MAX_LINES]; int lineCount;
static u32 opened[MAX_NODES / 32 + 1];
static int order[MAX_LINES], spare[MAX_LINES], top;
static SortBy how; static bool falling;

bool is_open(int n) { return opened[n / 32] >> (n % 32) & 1; }
void set_open(int n, bool on) { const u32 bit = 1u << (n % 32); if (on) opened[n / 32] |= bit; else opened[n / 32] &= ~bit; }
void close_all() { for (u32& v : opened) v = 0; }

// «файл 2» стоит раньше, чем «файл 10»: числа сравниваются как числа.
static int natural(const char* a, const char* b) {
    static char x[600], y[600]; lower(a, x, sizeof x); lower(b, y, sizeof y);
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    const char *p = x, *q = y;
    while (*p && *q) {
        if (digit(*p) && digit(*q)) {
            while (*p == '0') p++;
            while (*q == '0') q++;
            int n = 0, m = 0; while (digit(p[n])) n++;
            while (digit(q[m])) m++;
            if (n != m) return n - m;
            for (; n; n--, p++, q++) if (*p != *q) return *p - *q;
        } else { if (*p != *q) return (int)(u8)*p - (int)(u8)*q; p++; q++; }
    }
    return (int)(u8)*p - (int)(u8)*q;
}
static bool before(int a, int b) {
    const Node &x = nodes[a], &y = nodes[b]; i64 d = 0;
    if (how == BY_NAME) { if ((x.type == DIR) != (y.type == DIR)) return x.type == DIR; d = natural(name_of(a), name_of(b)); }
    if (how == BY_FILES) d = x.files - y.files;
    if (how == BY_DAY) d = (int)x.day - (int)y.day;
    if (how == BY_SIZE || (!d && how != BY_NAME)) d = x.size > y.size ? 1 : x.size < y.size ? -1 : 0;
    return falling ? d > 0 : d < 0;
}
static void arrange(int from, int n) {  // слияние снизу вверх, равные строки не меняются местами
    int *a = order + from, *b = spare + from;
    for (int step = 1; step < n; step *= 2) {
        for (int i = 0; i < n; i += 2 * step) { int l = i, r = min(n, i + step), k = i; const int le = r, re = min(n, i + 2 * step); while (l < le || r < re) b[k++] = r >= re || (l < le && !before(a[r], a[l])) ? a[l++] : a[r++]; }
        for (int i = 0; i < n; i++) a[i] = b[i];
    }
}
static void add(int dir, int depth) {
    const int from = top; for (int c = nodes[dir].child; c >= 0 && top < MAX_LINES; c = nodes[c].next) order[top++] = c;
    const int n = top - from; if (how != BY_SIZE || !falling) arrange(from, n);  // по размеру дети уже стоят
    for (int i = 0; i < n && lineCount < MAX_LINES; i++) { const int c = order[from + i]; lines[lineCount++] = {c, depth}; if (nodes[c].type == DIR && is_open(c)) add(c, depth + 1); }
    top = from;
}
void build_lines(int root, SortBy by, bool down) { how = by; falling = down; lineCount = top = 0; add(root, 0); }
