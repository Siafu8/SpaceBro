// Окно под случайными кликами: сотни размеров, клавиш и прокруток. Собирается без кода, который умеет трогать диск (-DWEB).
#include <algorithm>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include "../space.h"
static std::mt19937 dice; static int pick(int n) { return (int)(dice() % (unsigned)n); }
struct Word { float x, y, w, size; bool clipped; std::string s; };
static std::vector<Word> words; static std::vector<Rect> clips; static std::string trouble; static float W, H; static int session, frameNo, shown;
static void bad(const char* what, const char* text = "") { if (trouble.empty()) trouble = std::string(what) + " " + text; }
static bool fine(float v) { return std::isfinite(v) && std::fabs(v) < 60000; }
static void check(Rect r) { if (!fine(r.x) || !fine(r.y) || !fine(r.w) || !fine(r.h)) bad("нечисло в координатах"); shown++; }
static bool utf8_ok(const char* s) { for (; *s; s++) { const u8 c = (u8)*s; const int more = c < 0x80 ? 0 : c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 ? 1 : -1; if (more < 0) return false; for (int i = 0; i < more; i++) if (((u8)*++s & 0xc0) != 0x80) return false; } return true; }
static int letters(const char* s) { int n = 0; for (; *s; s++) n += ((u8)*s & 0xc0) != 0x80; return n; }
namespace gfx {
void rect(Rect r, float radius, u32) { check(r); if (!fine(radius) || radius < -.01f) bad("радиус"); }
void gradient(Rect r, float radius, u32, u32) { check(r); if (radius < 0) bad("радиус"); }
void stroke(Rect r, float radius, float width, u32) { check(r); if (!(width > 0) || radius < -.01f) bad("обводка"); }
void line(float a, float b, float c, float d, float width, u32) { check({a, b, c, d}); if (!(width > 0)) bad("толщина линии"); }
float width(const char* s, float size, int weight) { return (float)letters(s) * size * (weight > 600 ? .56f : .52f); }
void text(const char* s, float x, float y, float size, int weight, u32 color, Align a, float most) {
    check({x, y, size, most}); if (!utf8_ok(s)) bad("порванная буква:", s); if (size < 9 || size > 60) bad("размер шрифта"); if (most < 0) bad("ширина меньше нуля:", s); if ((color & 255) < 90) return;
    float w = width(s, size, weight); if (most > 0) w = std::min(w, most); words.push_back({a == LEFT ? x : a == CENTER ? x - w / 2 : x - w, y, w, size, !clips.empty(), s});
}
void image(const u32* p, int w, int h, Rect to, bool, u32, float alpha) { check(to); if (!p || w < 1 || h < 1 || alpha < -.01f || alpha > 1.01f) bad("картинка"); }
void clip(Rect r) { check(r); clips.push_back(r); if (clips.size() > 8) bad("обрезка не закрыта"); }
void unclip() { if (clips.empty()) bad("лишнее закрытие обрезки"); else clips.pop_back(); }
float scale() { return 1; }
void scrolls(bool) {}
}
static Input in;
static void frame(float dt) { in.dt = dt; words.clear(); clips.clear(); frameNo++; app_frame(in, W, H); if (!clips.empty()) bad("обрезка осталась"); in.pressed = in.released = false; in.wheel = 0; in.key = 0; in.typed[0] = 0; }
static void click(float x, float y) { in.x = x; in.y = y; frame(.016f); in.down = in.pressed = true; frame(.016f); in.down = false; in.released = true; frame(.016f); }
static u64 leaves(int n, int& files) { if (nodes[n].type != DIR) { files++; return nodes[n].size; } u64 s = 0; for (int c = nodes[n].child; c >= 0; c = nodes[c].next) s += leaves(c, files); return s; }
static void crash(int) { printf("УПАЛО: сеанс %d, кадр %d, окно %gx%g\n", session, frameNo, W, H); fflush(stdout); _Exit(3); }
int main(int argc, char** argv) {
    signal(SIGILL, crash); signal(SIGSEGV, crash); signal(SIGFPE, crash); signal(SIGABRT, crash); setvbuf(stdout, nullptr, _IOFBF, 1 << 15);
    static const int SIZES[][2] = {{320, 568}, {360, 640}, {390, 844}, {430, 932}, {600, 960}, {768, 1024}, {819, 600}, {820, 600}, {900, 620}, {959, 700}, {960, 700}, {1024, 768}, {1240, 760}, {1366, 768}, {1440, 900}, {1600, 900}, {1920, 1040}, {844, 390}};
    const int from = argc > 1 ? atoi(argv[1]) : 0, to = argc > 2 ? atoi(argv[2]) : 110; int tests = 0, failed = 0; const char* const NAMES[] = {"рисование без мусора", "анимации заканчиваются", "текст не вылезает за окно", "дерево цело"}; int sums[4] = {}, fails[4] = {};
    const auto test = [&](int kind, bool good, const std::string& why) { tests++; sums[kind]++; if (good) return; failed++; if (fails[kind]++ < 5) printf("  НЕ ПРОШЛО [%s] сеанс %d, %gx%g: %s\n", NAMES[kind], session, W, H, why.c_str()); };
    for (session = from; session < to; session++) {
        dice.seed(77u + (unsigned)session); trouble.clear(); frameNo = 0; W = (float)SIZES[session % 18][0]; H = (float)SIZES[session % 18][1]; if (session >= 72) { W = (float)(300 + pick(1700)); H = (float)(380 + pick(700)); }
        calm = session % 9 == 8; in = {}; in.x = in.y = -1; app_init(); for (int i = 0; i < 20; i++) frame(.03f);
        for (int step = 0; step < 90; step++) {
            const int what = pick(100); const auto seen = words;
            if (what < 55 && !seen.empty()) { const Word& t = seen[(size_t)pick((int)seen.size())]; click(t.x + t.w / 2, t.y); }
            else if (what < 72) click((float)pick((int)W), (float)pick((int)H));
            else if (what < 80) { in.wheel = (float)(pick(9) - 4); in.x = (float)pick((int)W); in.y = (float)pick((int)H); frame(.016f); }
            else if (what < 88) { static const int K[] = {KEY_BACK, KEY_ENTER, KEY_ESC, KEY_UP, KEY_DOWN, KEY_DEL, KEY_F5, KEY_FIND}; in.key = K[pick(8)]; frame(.016f); }
            else if (what < 93) { static const char* const T[] = {"а", "игр", "z", ".zip", "Ё", "🦊", " ", "длинный запрос"}; strcpy(in.typed, T[pick(8)]); frame(.016f); }
            else if (what < 98) { in.x = (float)pick((int)W); in.y = (float)pick((int)H); in.down = in.pressed = true; frame(.016f); for (int k = 0; k < 6; k++) { in.x += (float)(pick(90) - 45); in.y += (float)(pick(160) - 80); frame(.016f); } in.down = false; in.released = true; frame(.016f); }
            else { W = (float)(300 + pick(1600)); H = (float)(380 + pick(700)); frame(.016f); }
            for (int k = pick(12); k; k--) frame(pick(20) ? .016f : .25f);
            if (words.empty()) bad("пустой экран");
        }
        in.x = in.y = -50; int left = 900; do { repaint = false; frame(.02f); } while (repaint && --left);
        test(0, trouble.empty(), trouble); test(1, left > 0, "через 18 секунд ещё что-то движется");
        std::string out; for (const Word& t : words) if (!t.clipped && (t.x < -2 || t.x + t.w > W + 3 || t.y < 2 || t.y > H - 2)) { out = "«" + t.s + "» x " + std::to_string((int)t.x) + ".." + std::to_string((int)(t.x + t.w)) + " y " + std::to_string((int)t.y); break; } test(2, out.empty(), out);
        int files = 0; const u64 sum = leaves(0, files); test(3, sum == nodes[0].size && files == nodes[0].files, "сумма разошлась");
    }
    for (int i = 0; i < 4; i++) printf("%5d  Окно: %s%s\n", sums[i], NAMES[i], fails[i] ? (", НЕ ПРОШЛО " + std::to_string(fails[i])).c_str() : ""); printf("проверок %d, ошибок %d\n", tests, failed); return failed != 0;
}
