// Общий слой: программа не знает, чем её рисуют. win32.cpp рисует через Direct2D,
// проверки окна подставляют свой слой и следят, что на экран не попадает мусор.
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;

constexpr u32 rgb(int hex) { return (u32)hex << 8 | 255; }
constexpr u32 rgba(int hex, float a) { return (u32)hex << 8 | (u32)(a * 255); }

struct Rect {
    float x, y, w, h;
    bool has(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
};

struct Input {
    float x, y, wheel;
    bool down, pressed, released;  // держат, только нажали, только отпустили
    bool twice;                    // это второй щелчок подряд
    bool menu;                     // щёлкнули правой кнопкой
    bool ctrl;
    float dt, now;                 // секунды с прошлого кадра и с запуска
    int key;                       // клавиша этого кадра, см. ниже
    char typed[160];               // что напечатали или вставили, UTF-8
};
enum Key { KEY_BACK = 8, KEY_ENTER = 13, KEY_ESC = 27, KEY_SPACE = 32, KEY_PGUP = 33, KEY_PGDN, KEY_END, KEY_HOME, KEY_LEFT = 37, KEY_UP = 38, KEY_RIGHT = 39, KEY_DOWN = 40, KEY_DEL = 46, KEY_F5 = 116,
           KEY_FIND = 1000, KEY_PAST, KEY_NEXT, KEY_MORE, KEY_LESS, KEY_COPY, KEY_MENU, KEY_SAVE };  // поиск, назад, вперёд, подробнее, проще, скопировать путь, меню, сохранить список

enum Align { LEFT, CENTER, RIGHT };
enum Cursor { ARROW, HAND, BEAM };

// То, что обязана уметь платформа.
namespace gfx {
void rect(Rect r, float radius, u32 color);
void stroke(Rect r, float radius, float width, u32 color);
void line(float x0, float y0, float x1, float y1, float width, u32 color);
void text(const char* s, float x, float y, float size, int weight, u32 color, Align a = LEFT, float maxWidth = 0);
float width(const char* s, float size, int weight);
void image(const u32* pixels, int w, int h, Rect to, bool smooth, u32 version = 0, float alpha = 1);  // version не изменилась: картинку можно не загружать заново
void clip(Rect r);
void unclip();
float scale();          // сколько настоящих пикселей в одном логическом
void cursor(Cursor c);  // на этот кадр
}

// То, что обязана уметь программа.
extern const char* const APP_TITLE;
void app_load();              // до появления окна: прочитать настройки
void app_init();
void app_frame(const Input& in, float w, float h);
void app_drop(const char* path);  // на окно бросили папку
bool app_close();             // окно закрывают. false: ещё рано
inline bool repaint = false;  // программе нужен ещё один кадр, иначе окно спит
inline float nap = 0;         // или кадр через столько секунд
inline void (*later)() = nullptr;  // выполнить после кадра: чужие окна и меню внутри кадра открывать нельзя
inline bool calm = false;     // человек попросил систему не двигать картинку
inline bool disksMoved = false;  // подключили или вынули диск
inline int place[5] = {};     // где было окно: слева, сверху, ширина, высота, развёрнуто ли

// Мелочи без стандартной библиотеки.
template <class T> T min(T a, T b) { return a < b ? a : b; }
template <class T> T max(T a, T b) { return a > b ? a : b; }
template <class T> T clamp(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }
template <class T> void swap(T& a, T& b) { T t = a; a = b; b = t; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float ease(float t) { t = clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }

inline u32& seed() { static u32 s = 2463534242u; return s; }
inline u32 rnd() { u32& s = seed(); s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
inline int rnd(int n) { return (int)(rnd() % (u32)n); }

inline int len(const char* s) { int n = 0; while (s[n]) n++; return n; }

// Строка фиксированного размера: не выделяет память и не умеет выйти за край.
// Копируется только занятая часть, а буква UTF-8 никогда не рвётся пополам.
template <int N> struct Str {
    char s[N]; int n;
    Str() : n(0) { s[0] = 0; }
    Str(const char* v) : n(0) { s[0] = 0; add(v); }
    Str(const Str& o) : n(o.n) { for (int i = 0; i <= n; i++) s[i] = o.s[i]; }
    Str& operator=(const Str& o) { n = o.n; for (int i = 0; i <= n; i++) s[i] = o.s[i]; return *this; }
    Str& add(char c) { if (n < N - 1) { s[n++] = c; s[n] = 0; } return *this; }
    Str& add(const char* v) {
        while (*v && n < N - 1) s[n++] = *v++;
        if (*v) { while (n > 0 && ((u8)*v & 0xc0) == 0x80 && ((u8)s[n - 1] & 0xc0) == 0x80) n--; if (n > 0 && ((u8)*v & 0xc0) == 0x80) n--; }
        s[n] = 0; return *this;
    }
    Str& add(i64 v) { char b[24]; int k = 0; const bool neg = v < 0; u64 u = neg ? 0 - (u64)v : (u64)v; do b[k++] = (char)('0' + u % 10); while (u /= 10); if (neg) add('-'); while (k) add(b[--k]); return *this; }
    void clear() { n = 0; s[0] = 0; }
    void pop() { while (n > 0 && ((u8)s[--n] & 0xc0) == 0x80) {} s[n] = 0; }  // последняя буква целиком
    bool operator==(const Str& o) const { if (n != o.n) return false; for (int i = 0; i < n; i++) if (s[i] != o.s[i]) return false; return true; }
};

inline u32 blend(u32 a, u32 b, float t) {
    u32 out = 0;
    for (int shift = 0; shift < 32; shift += 8) out |= (u32)lerp((float)(a >> shift & 255), (float)(b >> shift & 255), t) << shift;
    return out;
}

// Тригонометрия без стандартной библиотеки. Точности хватает для пикселей.
constexpr float PI = 3.14159265f;
inline float arctan(float y, float x) {  // угол от 0 до 2 PI
    const float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, big = max(ax, ay);
    if (big == 0) return 0;
    const float z = min(ax, ay) / big, q = z * z;
    float a = z * (.99997726f + q * (-.33262347f + q * (.19354346f + q * (-.11643287f + q * (.05265332f - .0117212f * q)))));
    if (ay > ax) a = PI / 2 - a;
    if (x < 0) a = PI - a;
    return y < 0 ? 2 * PI - a : a;
}
inline float sine(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    const float p = 4 / PI * a - 4 / (PI * PI) * a * (a < 0 ? -a : a);
    return .225f * (p * (p < 0 ? -p : p) - p) + p;
}
inline float cosine(float a) { return sine(a + PI / 2); }
