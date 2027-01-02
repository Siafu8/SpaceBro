// Окно установщика под проверкой: настоящие ширины букв, три языка, все страницы, случайные щелчки. Ничего не обрезано, не наезжает и не вылезает.
#define NOMINMAX
#include <windows.h>
#include "../setup.cpp"
#include "../../test/count.h"

HWND window; static const float W_ = 880, H_ = 560; struct Word { float x, y, w, size; string s; Rect zone; }; static vector<Word> words; static vector<Rect> clips; static string cut;
static void must(bool good, const char* what) { if (!good) ok(false, "рисунок: %s", what); }
static HDC dc; static std::map<std::pair<int, int>, HFONT> fonts;
namespace gfx {
void rect(Rect r, float k, u32) { must(r.x == r.x && k >= 0, "плохой прямоугольник"); } void stroke(Rect, float, float w, u32) { must(w > 0, "обводка"); } void line(float, float, float, float, float w, u32) { must(w > 0, "линия"); }
float width(const char* s, float size, int weight) { auto& f = fonts[{(int)(size * 2), weight}]; if (!f) f = CreateFontW(-(int)(size * 20), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe UI"); SelectObject(dc, f); wchar_t w[2000]; const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 2000); SIZE z = {}; GetTextExtentPoint32W(dc, w, max(0, n - 1), &z); return (float)z.cx / 20.f; }
void text(const char* s, float x, float y, float size, int weight, u32 c, Align a, float most) { if (!*s || (c & 255) < 90) return; must(size >= 11, s); float tw = width(s, size, weight); if (most > 0 && tw > most + 1.5f) { cut = s; tw = most; } words.push_back({a == LEFT ? x : a == CENTER ? x - tw / 2 : x - tw, y, tw, size, s, clips.empty() ? Rect{0, 0, W_, H_} : clips.back()}); }
void image(const u32* p, int, int, Rect, bool, u32, float a) { must(p && a >= 0 && a <= 1.01f, "картинка"); } void clip(Rect r) { clips.push_back(r); } void unclip() { if (!clips.empty()) clips.pop_back(); } float scale() { return 1; } void cursor(Cursor) {}
}
static Input hand; static void frame(float dt = .05f) { hand.dt = dt; hand.now += dt; words.clear(); cut.clear(); app_frame(hand, W_, H_); hand.pressed = hand.released = false; hand.key = 0; if (later) { const auto run = later; later = nullptr; if (run != nullptr) run(); } }
static void settle() { for (int i = 0; i < 40; i++) frame(); }
static void inspect(const char* where) {
    settle(); ok(cut.empty(), "%s, %d: обрезано «%s»", where, lang, cut.c_str()); int bad = 0; const auto ok = [&](bool good, auto... a) { if (!good) { bad++; ::ok(false, a...); } };
    for (size_t i = 0; i < words.size(); i++) { const Word& a = words[i]; ok(a.x >= 0 && a.x + a.w <= W_ + .5f && a.y - a.size / 2 >= 0 && a.y + a.size / 2 <= H_, "%s, %d: за краем «%s»", where, lang, a.s.c_str()); for (size_t k = i + 1; k < words.size(); k++) { const Word& b = words[k]; const float dx = min(a.x + a.w, b.x + b.w) - max(a.x, b.x), dy = (a.size + b.size) * .5f - (a.y > b.y ? a.y - b.y : b.y - a.y); ok(dx < 1 || dy < 3, "%s, %d: «%s» наезжает на «%s»", where, lang, a.s.c_str(), b.s.c_str()); } }
    ::ok(!bad, "%s, %d: надписи", where, lang);
}
static bool press(const char* ru) { const string want = T(ru); for (const Word& w : words) if (w.s == want || (want.find('%') != string::npos && w.s.find(want.substr(0, want.find('%'))) == 0)) { hand.x = w.x + w.w / 2; hand.y = w.y; hand.pressed = hand.down = true; frame(); hand.down = false; hand.released = true; frame(); return true; } ok(false, "не нашёл кнопку «%s», язык %d", ru, lang); return false; }
static work::Stage until() { for (int i = 0; i < 2000; i++) { frame(.01f); Sleep(5); if (work::stage() != work::WORKING && (page != RUN || work::stage() == work::OPEN_APP)) break; } return work::stage(); }
static void reset(const wchar_t* args) { work::rest(); page = CHOICE; start_ = work::Start(); found = work::Found(); plan = work::Plan(); measured.clear(); removing = settings_ = false; work::read_line(args, start_); app_load(); app_init(); }
static void say_all(const wchar_t* code) { for (int i = 0; i < 3; i++) if (!wcscmp(code, i == RU ? L"ru" : i == UK ? L"uk" : L"en")) lang = plan.lang = i; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { printf("window.test <временная папка> <установщик> <испорченный установщик>\n"); return 2; }
    SetConsoleOutputCP(CP_UTF8); setvbuf(stdout, nullptr, _IOFBF, 1 << 16); CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); dc = CreateCompatibleDC(nullptr); hand.x = hand.y = -1000; group("окно установщика");
    const std::wstring base = argv[1], probe = base + L"\\probe"; CreateDirectoryW(base.c_str(), nullptr); CreateDirectoryW(probe.c_str(), nullptr); work::probe = probe.c_str(); work::self = argv[2]; work::begin(); CHECK(!work::empty());
    for (const Say& w : WORDS) for (int l = 0; l < 3; l++) {  // любое предложение целиком помещается туда, где его показывают
        lang = l; const string s = w.now(); if (s.size() < 50) continue; words.clear(); cut.clear(); wrap(s.c_str(), 0, 20, 468, 14, 0xffffffff, 4); string got; for (const Word& x : words) got += (got.empty() ? "" : " ") + x.s; ok(got == s && cut.empty(), "не поместилось: %s", s.c_str());
    }
    for (const wchar_t* code : {L"ru", L"uk", L"en"}) {
        reset((std::wstring(L"setup --lang ") + code).c_str()); CHECK(page == CHOICE); inspect("выбор"); press("Для всех на этом ПК"); inspect("для всех"); CHECK(plan.all); press("Только для меня"); inspect("для себя"); CHECK(!plan.all); if (*PRODUCT.folders.ru || PRODUCT.autostart) { const bool was = plan.desktop; press("Ярлык на рабочем столе"); CHECK(plan.desktop != was); press("Ярлык на рабочем столе"); }
        const Path good = plan.folder; plan.folder = Path("C:\\Очень длинная папка с программами\\Ещё одна папка, у которой длинное имя\\И последняя\\App"); inspect("длинный путь"); SetEnvironmentVariableW(L"SIAFU_SETUP_FREE", L"1000"); plan.folder = Path("C:\\мало места"); inspect("мало места"); press("Установить"); CHECK(page == CHOICE); CHECK(plan.all); SetEnvironmentVariableW(L"SIAFU_SETUP_FREE", nullptr); plan.folder = good; plan.all = false; inspect("выбор");
        press("Установить"); CHECK(page == RUN); frame(); until(); CHECK(page == END); inspect("готово"); reset((std::wstring(L"setup --lang ") + code).c_str()); CHECK(found.there); inspect("уже стоит"); press("Удалить"); CHECK(page == REMOVE); inspect("удаление"); press("Отмена"); CHECK(page == CHOICE); frame(); found.version = Str<40>("1.0"); inspect("обновление");
        press("Обновить до %"); until(); CHECK(page == END); reset((std::wstring(L"setup --lang ") + code + L" --remove \"" + std::wstring(probe) + L"\\нет\"").c_str()); CHECK(page == REMOVE);
        reset((std::wstring(L"setup --lang ") + code).c_str()); frame(); settle(); press("Удалить"); settle(); press("Убрать"); until(); CHECK(page == GONE_); inspect("убрано");
    }
    // Случайные щелчки и клавиши: окно не падает, надписи на месте. Саму установку тут не запускаю.
    reset(L"setup --lang uk"); for (int i = 0; i < 4000; i++) { const int k = pick(10); if (k < 6) { hand.x = (float)pick(880); hand.y = (float)pick(470); hand.pressed = true; frame(.02f); hand.released = true; later = nullptr; } else if (k < 8) { hand.key = pick(2) ? 9 : KEY_SPACE; } hand.dt = .02f; hand.now += .02f; words.clear(); app_frame(hand, W_, H_); hand.pressed = hand.released = false; hand.key = 0; later = nullptr; if (page != CHOICE) { work::rest(); page = CHOICE; } if (!(i % 200)) inspect("после щелчков"); }
    (void)say_all; return finish_tests();
}
