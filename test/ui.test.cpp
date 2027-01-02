// Настоящее окно без экрана: те же кадры и щелчки, только рисование и Windows подменены. Дисков эта программа не касается вовсе.
// Запуск: bash test/run.sh ui. Можно разделить на части: ui.exe 0 3, ui.exe 1 3, ui.exe 2 3.
#include "count.h"
#include "../space.cpp"
#include <csignal>
namespace demo { extern int slow, lively, stubborn, guarded; extern bool bare; extern Str<900> asked; extern Label picked; void tick(); }

// ---------- Подставной экран ----------
struct Word { float x, y, w, size; bool seen; string s; Rect zone; }; struct Pic { Rect r; u32 c; };
static vector<Word> words; static vector<Rect> clips; static string mess, cutOwn; static float W, H; static int frames, session; static bool strict;  // strict: чужих букв на экране быть не должно
static void bad(const char* what, const char* text = "") { if (mess.empty()) mess = string(what) + " " + text + ", кадр " + std::to_string(frames); }
static bool fine(float v) { return std::isfinite(v) && std::fabs(v) < 60000; }
static void look_at(Rect r) { if (!fine(r.x) || !fine(r.y) || !fine(r.w) || !fine(r.h)) bad("нечисло в координатах"); }
static bool whole_letters(const char* s) { for (; *s; s++) { const u8 c = (u8)*s; const int more = c < 0x80 ? 0 : c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 ? 1 : -1; if (more < 0) return false; for (int i = 0; i < more; i++) if (((u8)*++s & 0xc0) != 0x80) return false; } return true; }
static int letters(const char* s) { int n = 0; for (; *s; s++) n += ((u8)*s & 0xc0) != 0x80; return n; }
static bool foreign(const char* s) {  // русская буква в английском или буква, которой нет в украинском
    for (; *s; s++) { const u8 a = (u8)*s, b = (u8)s[1]; if (lang == EN && (a == 0xd0 || a == 0xd1)) return true; if (lang == UK && ((a == 0xd1 && (b == 0x8b || b == 0x8d || b == 0x8a || b == 0x91)) || (a == 0xd0 && (b == 0xab || b == 0xad || b == 0xaa || b == 0x81)))) return true; } return false;
}
struct Phrase { const char *ru, *uk, *en; }; extern const Phrase WORDS[]; extern const int WORD_COUNT;
static bool own(const char* s) { for (int i = 0; i < WORD_COUNT; i++) if (!strcmp(lang == RU ? WORDS[i].ru : lang == UK ? WORDS[i].uk : WORDS[i].en, s)) return true; return false; }  // фраза самой программы, а не имя файла
static Rect zone_now() { Rect z = {0, 0, W, H}; for (const Rect& c : clips) { const float x = max(z.x, c.x), y = max(z.y, c.y); z = {x, y, max(0.f, min(z.x + z.w, c.x + c.w) - x), max(0.f, min(z.y + z.h, c.y + c.h) - y)}; } return z; }
namespace gfx {
void rect(Rect r, float radius, u32 c) { look_at(r); if (!fine(radius) || radius < -.01f) bad("радиус"); if (r.w >= W && r.h >= H && (c & 255) > 150) { for (Word& t : words) t.seen = false; return; }  // затемнили всё окно под вопросом: прежние надписи теперь просто фон
    if ((c & 255) < 250 || r.w < 20 || r.h < 15) return; const Rect z = zone_now(); for (Word& t : words) if (r.has(t.x + t.w / 2, t.y) && z.has(t.x + t.w / 2, t.y)) t.seen = false; }  // что закрасили поверх, того не видно
void stroke(Rect r, float radius, float width, u32) { look_at(r); if (!(width > 0) || radius < -.01f) bad("обводка"); }
void line(float a, float b, float c, float d, float width, u32) { look_at({a, b, c, d}); if (!(width > 0)) bad("толщина линии"); }
float width(const char* s, float size, int weight) { return (float)letters(s) * size * (weight > 600 ? .56f : .52f); }
void text(const char* s, float x, float y, float size, int weight, u32 color, Align a, float most) {
    look_at({x, y, size, most}); if (!whole_letters(s)) bad("порванная буква:", s); if (size < 9 || size > 60) bad("размер шрифта"); if (most < 0) bad("ширина меньше нуля:", s); if (strict && foreign(s)) bad("не на том языке:", s); if ((color & 255) < 90 || !*s) return;
    float tw = width(s, size, weight); if (most > 0 && tw > most * 1.04f && own(s)) cutOwn = s; if (most > 0) tw = min(tw, most); const float x0 = a == LEFT ? x : a == CENTER ? x - tw / 2 : x - tw; const Rect z = zone_now(); words.push_back({x0, y, tw, size, z.has(x0 + tw / 2, y), s, z});
}
void image(const u32* p, int w, int h, Rect to, bool, u32, float alpha) { look_at(to); if (!p || w < 1 || h < 1 || alpha < -.01f || alpha > 1.01f) bad("картинка"); }
void clip(Rect r) { look_at(r); clips.push_back(r); if (clips.size() > 8) bad("обрезка не закрыта"); }
void unclip() { if (clips.empty()) bad("лишнее закрытие обрезки"); else clips.pop_back(); }
float scale() { return 1; }
void cursor(Cursor) {}
}
// ---------- Рука ----------
static Input hand;
static void frame(float dt = .016f) {
    hand.dt = dt; hand.now += dt; words.clear(); clips.clear(); cutOwn.clear(); frames++; demo::tick(); app_frame(hand, W, H); if (!clips.empty()) bad("обрезка осталась открытой");
    hand.pressed = hand.released = hand.menu = false; hand.wheel = 0; hand.key = 0; hand.typed[0] = 0; if (later) { const auto run = later; later = nullptr; run(); }
}
static bool working() { return os::scanning() || os::recycle_progress() >= 0 || filterBusy || searchAt >= 0 || (os::copies_progress() >= 0 && os::copies_progress() < 1); }
static bool rest() { int left = 1500; do { repaint = false; frame(.03f); } while ((repaint || working()) && --left); return left > 0; }  // дождаться, пока всё доедет
static void pass(float seconds) { for (float t = 0; t < seconds; t += .1f) frame(.1f); }
static void press(float x, float y, bool twice = false) { hand.x = x; hand.y = y; frame(); hand.twice = twice; hand.down = hand.pressed = true; frame(); hand.down = false; hand.released = true; frame(); }
static void twice(float x, float y) { press(x, y); press(x, y, true); rest(); }
static void right_click(float x, float y) { hand.x = x; hand.y = y; hand.menu = true; frame(); rest(); }
static void key_(int k) { hand.key = k; frame(); rest(); }
static void wheel(float v, float x, float y) { pass(.5f); hand.x = x; hand.y = y; hand.wheel = v; frame(); rest(); }
static void type(const char* s) { snprintf(hand.typed, sizeof hand.typed, "%s", s); frame(); rest(); }
static void away() { hand.x = hand.y = -50; rest(); }
static bool find_word(const string& s, Word& out) { for (size_t i = words.size(); i--;) if (words[i].seen && words[i].s == s) { out = words[i]; return true; } return false; }  // последняя нарисованная лежит сверху
static bool has(const char* ru) { const string s = T(ru); for (const Word& t : words) if (t.seen && t.s.find(s) != string::npos) return true; return false; }
static bool shown(const char* ru) { Word t; return find_word(T(ru), t); }
static bool tap(const char* ru) { rest(); Word t; if (!find_word(T(ru), t)) return false; press(t.x + t.w / 2, t.y); rest(); return true; }  // щёлкнуть по надписи
static void open_window(float w_ = 1280, float h_ = 780, int l = RU, bool real = false, bool bare = false) {
    W = w_; H = h_; hand.x = hand.y = -50; hand.down = false; hand.now += 20; demo::slow = demo::lively = demo::stubborn = demo::guarded = 0; demo::bare = bare; demo::asked.clear(); os::demo = !real; lang = l; mess.clear(); strict = false; calm = false;
    view = TILES; look = {false, 3, 0, 0}; showFree = showHidden = knowsMap = false; sortBy = BY_SIZE; sortDown = true; openAdvice = -1; page = MAP; finished = ready = everything = false; os::stop_copies(); firstPath = os::start_path(); app_init(); rest();
}
// ---------- Что должно быть верно всегда ----------
static u64 leaves(int n, int& files) { if (nodes[n].kin < 0) { files++; return nodes[n].size; } u64 s = 0; for (int c = nodes[n].child; c >= 0; c = nodes[c].next) s += leaves(c, files); return s; }
static string faults() {
    if (!mess.empty()) return mess; if (picking || !ready) return "";
    int files = 0; if (leaves(0, files) != nodes[0].size || files != nodes[0].files) return "сумма диска разошлась"; if (gone(root)) return "открыта папка, которой уже нет"; if (sel >= 0 && gone(sel)) return "выбрано то, чего уже нет";
    u64 all = 0; std::set<int> once; for (int i = 0; i < pileCount; i++) { const int n = pile[i]; if (!once.insert(n).second) return "в стопке дважды одно и то же"; if (gone(n)) return "в стопке то, чего уже нет"; if (nodes[n].mark != PILED) return "в стопке без отметки"; if (blocked(n)) return string("в стопке защищённое: ") + name_of(n); for (int p = nodes[n].parent; p >= 0; p = nodes[p].parent) if (nodes[p].mark == PILED) return "в стопке и папка, и то, что внутри"; all += nodes[n].size; } if (all != pileSize) return "размер стопки";
    for (int i = 0; i < count; i++) if (nodes[i].mark == PILED && !once.count(i)) return "отметка есть, а в стопке нет"; return "";
}
static string layout_faults() {  // ничего не вылезло за окно, не легло друг на друга, а свои надписи видны целиком
    if (!cutOwn.empty()) return "обрезано: «" + cutOwn + "»";
    for (const Word& t : words) if (t.seen && (t.x < -2 || t.x + t.w > W + 3 || t.y < 2 || t.y > H - 2)) return "за окном «" + t.s + "», x " + std::to_string((int)t.x) + ".." + std::to_string((int)(t.x + t.w)) + ", y " + std::to_string((int)t.y);
    for (size_t i = 0; i < words.size(); i++) for (size_t k = 0; k < i; k++) { const Word &a = words[i], &b = words[k]; if (a.seen && b.seen && a.x + 3 < b.x + b.w && b.x + 3 < a.x + a.w && std::fabs(a.y - b.y) < (a.size + b.size) * .36f) return "«" + a.s + "» поверх «" + b.s + "», x " + std::to_string((int)a.x) + ", y " + std::to_string((int)a.y); }
    return "";
}
static vector<int> folders(float w_, float h_) { vector<int> out; for (int i = 0; i < tileCount; i++) if (tiles[i].kind == SHUT && !piled(tiles[i].node) && tiles[i].r.w >= w_ && tiles[i].r.h >= h_) out.push_back(i); return out; }
static float mid_x(const Tile& t) { return board.x + t.r.x + t.r.w / 2; } static float mid_y(const Tile& t) { return board.y + t.r.y + t.r.h / 2 + (t.r.h > 90 ? 12.f : 0); }
static string path_text(int n) { static Path p; return n >= 0 && path_of(n, p) ? p.s : ""; }

// ---------- Сценарии ----------
static void beginning() {
    group("Начало: диски, папки, все сразу"); open_window(1280, 780, RU, true, true); CHECK(picking && !ready); for (const char* d : {"Диск C", "Диск D", "Диск E"}) CHECK(shown(d)); CHECK(shown("Все диски сразу") && shown("Выбрать папку")); CHECK(tap("Диск E")); CHECK(ready && !picking && !strcmp(name_of(0), "E:\\") && !strcmp(title_of(0), "Диск E")); CHECK(faults().empty());
    press(90, 50); rest(); CHECK(modal == DISK_MENU && shown("Диск C") && shown("Сохранить список в файл, Ctrl+S")); CHECK(tap("Диск C")); CHECK(modal == NOTHING && !strcmp(name_of(0), "C:\\")); press(90, 50); CHECK(tap("Все диски сразу")); CHECK(everything && root == 0); int kids = 0; for (int c = nodes[0].child; c >= 0; c = nodes[c].next) kids++; ok(kids == 3, "дисков на общей карте %d", kids); CHECK(nodes[0].size == nodes[1].size + nodes[nodes[0].child].size + nodes[nodes[nodes[0].child].next].size + (nodes[nodes[nodes[0].child].next].next >= 0 && nodes[nodes[nodes[0].child].next].next != 1 ? nodes[nodes[nodes[nodes[0].child].next].next].size : 0));
    { const u32 was = versions[0]; (void)was; press(90, 50); CHECK(tap("Диск E")); ok(everything && root > 0 && !strcmp(name_of(root), "E:\\"), "диск из общей карты открыт без новой проверки: %s", name_of(root)); press(90, 50); CHECK(tap("Все диски сразу")); CHECK(root == 0); }
    open_window(1280, 780, RU, true, true); demo::picked = Label("D:\\Игры"); CHECK(tap("Выбрать папку")); CHECK(ready && !strcmp(name_of(0), "D:\\Игры") && !strcmp(title_of(0), "Игры")); demo::picked.clear(); press(90, 50); rest(); CHECK(tap("Выбрать папку")); CHECK(ready && modal == NOTHING);
    open_window(1280, 780, RU, true); { const int n = ::find_path("D:\\Видео"); CHECK(n > 0); app_drop("D:\\Видео"); rest(); CHECK(root == n && count > 1000); app_drop("E:\\"); rest(); CHECK(!strcmp(name_of(0), "E:\\")); }
    for (const int l : {RU, UK, EN}) { open_window(900, 600, l, true, true); strict = true; rest(); ok(mess.empty() && layout_faults().empty(), "начальный экран: %s %s", mess.c_str(), layout_faults().c_str()); } strict = false;
}
static void mapping() {
    group("Карта: раскрыть, зайти, вернуться"); open_window(); CHECK(ready && tileCount > 20 && !faults().size());
    for (int i = 0; i < 40; i++) {
        if (i % 8 == 0) { open_window(i % 16 ? 1280.f : 1000.f, 780); } const vector<int> list = folders(62, 62); if (list.empty()) { key_(KEY_BACK); continue; } const Tile t = tiles[list[(size_t)pick((int)list.size())]]; const int n = t.node, was = root; pass(.5f); press(mid_x(t), mid_y(t)); rest(); const Tile* now = tile_of(n); const bool open = root == was && now && now->kind == OPEN; ok(open || root == n, "щелчок по «%s» %dx%d: открыта %s", name_of(n), (int)t.r.w, (int)t.r.h, name_of(root));
        if (open) { const Tile o = *now; pass(.5f); press(board.x + o.r.x + o.r.w / 2, board.y + o.r.y + 9); rest(); now = tile_of(n); ok(root == was && now && now->kind == SHUT, "второй щелчок закрывает «%s»", name_of(n)); } else { pass(.5f); key_(KEY_BACK); ok(root == nodes[n].parent, "Backspace вернул в «%s»", name_of(root)); }
    }
    group("Карта: двойной щелчок и история"); open_window();
    for (int i = 0; i < 40; i++) {
        if (i % 10 == 0) open_window(1280, 780); const vector<int> list = folders(20, 20); if (list.empty()) { key_(KEY_BACK); continue; } const Tile t = tiles[list[(size_t)pick((int)list.size())]]; const int was = root, steps = trailAt; const float x = mid_x(t), y = mid_y(t); pass(.5f); twice(x, y); ok(root != was && inside(root, t.node) && (root == t.node || inside(t.inner, root) || weight(root) == weight(t.node)), "двойной по «%s»: открыта «%s»", name_of(t.node), name_of(root)); const int in_ = root;
        key_(KEY_PAST); ok(root == was && trailAt <= steps + 1, "назад: «%s», а было «%s»", name_of(root), name_of(was)); key_(KEY_NEXT); ok(root == in_, "вперёд: «%s»", name_of(root)); if (pick(2)) key_(KEY_PAST); ok(faults().empty(), "%s", faults().c_str());
    }
    group("Карта: колесо, строка пути, стрелки"); open_window();
    for (int i = 0; i < 12; i++) { const vector<int> list = folders(40, 40); if (list.empty()) { key_(KEY_BACK); continue; } const Tile t = tiles[list[(size_t)pick((int)list.size())]]; const int was = root; wheel(1, mid_x(t), mid_y(t)); ok(root != was && inside(t.node, root == t.node || inside(root, t.node) ? t.node : root), "колесо внутрь: «%s»", name_of(root)); wheel(-1, mid_x(t), mid_y(t)); ok(inside(was, root) && root != t.node, "колесо наружу: «%s»", name_of(root)); enter(was); rest(); if (i % 3 == 2 && !list.empty()) enter(t.node); rest(); }
    enter(::find_path("D:\\Игры\\Ночная трасса")); rest(); { Word t; CHECK(find_word("Диск D", t)); for (const Word& q : words) if (q.seen && q.s == "Диск D" && q.x > 212) t = q; press(t.x + 8, t.y); rest(); CHECK(root == 0); }
    sel = -1; key_(KEY_RIGHT); CHECK(sel >= 0); { std::set<int> been; for (int i = 0; i < 40; i++) { static const int K[] = {KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN}; key_(K[pick(4)]); been.insert(sel); ok(sel >= 0 && tile_of(sel), "стрелки держатся за плитки"); } ok(been.size() > 8, "стрелками обошли %d плиток", (int)been.size()); }
    for (int i = 0; i < tileCount; i++) if (tiles[i].kind == SHUT) { sel = tiles[i].node; break; } { const int n = sel, was = root; key_(KEY_SPACE); ok((tile_of(n) && tile_of(n)->kind == OPEN) || root == n, "пробел раскрывает"); enter(was); sel = n; key_(KEY_ENTER); CHECK(root == n); }
    { open_window(); const int d = look.detail; key_(KEY_MORE); CHECK(look.detail == d + 1); const int many_ = tileCount; key_(KEY_LESS); key_(KEY_LESS); ok(look.detail == d - 1 && tileCount < many_, "подробность %d, плиток было %d, стало %d", look.detail, many_, tileCount); hand.ctrl = true; wheel(1, 600, 400); hand.ctrl = false; CHECK(look.detail == d && root == 0); }
    { open_window(); const u64 was = nodes[0].size; away(); CHECK(tap("Свободно")); int at = -1; for (int i = 0; i < tileCount; i++) if (tiles[i].kind == FREE) at = i; ok(showFree && at >= 0 && tiles[at].size == free_space() && nodes[0].size == was, "плитка «Свободно»"); if (at >= 0) { press(mid_x(tiles[at]), mid_y(tiles[at])); rest(); CHECK(toast.n > 0 && root == 0); } away(); pass(6); rest(); bool side = false; for (const Word& t : words) if (t.seen && t.s == "Свободно" && t.x > W - 260) { const Word q = t; press(q.x + 10, q.y); side = true; break; } rest(); CHECK(side && !showFree); }
    { open_window(); away(); CHECK(tap("Понятно")); CHECK(knowsMap && !shown("Понятно")); }
}
static void piling() {
    group("Стопка: положить, передумать, убрать"); open_window(1280, 780, RU, true);
    { const vector<int> list = folders(80, 80); CHECK(!list.empty()); const Tile t = tiles[list[0]]; press(board.x + t.r.x + t.r.w - 17, board.y + t.r.y + 17); rest(); ok(pileCount == 1 && pile[0] == t.node && nodes[t.node].mark == PILED && pileSize == nodes[t.node].size, "плюс в углу: в стопке %d", pileCount); away(); CHECK(shown("Стопка на удаление") && shown("В корзину")); press(board.x + t.r.x + t.r.w - 17, board.y + t.r.y + 17); rest(); CHECK(!pileCount && nodes[t.node].mark == NONE); }
    for (int i = 0; i < 24; i++) {  // складываем вразнобой, убираем, сверяем размер диска
        if (i % 6 == 0) open_window(1280, 780, RU, true); demo::stubborn = i % 3 == 2 ? 50 : 0; demo::slow = i % 2 ? 1 : 0;
        for (int k = between(1, 9); k; k--) { const int n = 1 + pick(count - 1); if (!gone(n)) { sel = n; key_(KEY_DEL); } } ok(faults().empty(), "после складывания: %s", faults().c_str()); if (!pileCount) continue; const vector<int> mine(pile, pile + pileCount); const u64 was = nodes[0].size, take_ = pileSize; away();
        CHECK(tap("В корзину")); CHECK(modal == ASK); if (i % 4 == 1) { key_(KEY_ESC); CHECK(modal == NOTHING && pileCount == (int)mine.size() && nodes[0].size == was); CHECK(tap("В корзину")); } if (i % 4 == 2) { CHECK(tap("Отмена")); CHECK(modal == NOTHING && nodes[0].size == was); CHECK(tap("В корзину")); }
        hand.key = KEY_ENTER; frame(); if (demo::slow) { frame(); CHECK(busy_removing()); CHECK(!app_close()); sel = ::find_path("D:\\pagefile.sys"); key_(KEY_DEL); } rest(); int left = 0; u64 kept_ = 0; for (int n : mine) if (!gone(n)) { left++; kept_ += nodes[n].size; if (nodes[n].mark != NONE) left += 1000; }
        ok(nodes[0].size == was - take_ + kept_ && !pileCount && !pileSize && failedAll == left && (left ? modal == REPORT : modal == NOTHING), "убрали %d из %d, осталось %d, окно %d", (int)mine.size() - left, (int)mine.size(), left, modal); ok(faults().empty(), "после уборки: %s", faults().c_str()); if (left) { CHECK(has("Осталось на месте")); CHECK(tap("Понятно")); CHECK(modal == NOTHING); } else CHECK(has("В корзине ещё"));
    }
    group("Стопка: чего туда не положить"); open_window(1280, 780, RU, true, true); CHECK(tap("Диск C")); for (const char* p : {"C:\\Windows", "C:\\Windows\\System32", "C:\\Program Files", "C:\\Users", "C:\\Users\\user", "C:\\Users\\user\\Downloads"}) { const int n = ::find_path(p); CHECK(n > 0); sel = n; key_(KEY_DEL); ok(!pileCount && toast.n && nodes[n].mark == NONE && in.now < toastEnd, "%s: «%s»", p, toast.s); } sel = 0; key_(KEY_DEL); CHECK(!pileCount);
    { const int n = ::find_path("C:\\Users\\user\\AppData\\Local\\Temp"), f = nodes[n].child; CHECK(f > 0); sel = f; key_(KEY_DEL); CHECK(pileCount == 1); const int b = ::find_path("C:\\Users\\user\\Documents"); int inner = nodes[b].child; sel = inner; key_(KEY_DEL); CHECK(pileCount == 2); CHECK(faults().empty()); }
    open_window(1280, 780, RU, true); { const int d = ::find_path("D:\\Игры\\Песочница"), f = nodes[d].child; sel = f; key_(KEY_DEL); CHECK(pileCount == 1); sel = d; key_(KEY_DEL); ok(pileCount == 1 && pile[0] == d && nodes[f].mark == NONE, "папка забрала своё содержимое"); sel = f; key_(KEY_DEL); ok(pileCount == 1 && toast.n, "файл из папки, которая уже в стопке: %s", toast.s); }
    group("Стопка: папку удалили раньше нас"); open_window(1280, 780, RU, true); demo::slow = 1;
    { const int d = ::find_path("D:\\Temp"), f = nodes[d].child; const u64 was = nodes[0].size, lost = nodes[d].size; sel = f; key_(KEY_DEL); CHECK(pileCount == 1); away(); CHECK(tap("В корзину")); hand.key = KEY_ENTER; frame(); frame(); CHECK(busy_removing()); nodes[d].mark = GONE; detach_gone(&d, 1); rest(); ok(nodes[0].size == was - lost && faults().empty(), "размер диска %s, а надо %s. %s", human(nodes[0].size).s, human(was - lost).s, faults().c_str()); }
    open_window(1280, 780, RU, true); { const int d = ::find_path("D:\\Temp"), f = nodes[d].child; sel = f; key_(KEY_DEL); CHECK(pileCount == 1 && nodes[f].mark == PILED); nodes[d].mark = GONE; detach_gone(&d, 1); prune(); redraw(); rest(); ok(!pileCount && !pileSize && nodes[f].mark == NONE && faults().empty(), "файл ждал в стопке, а его папку стёрли: %s", faults().c_str()); }
}
static void asking() {
    group("Папки программ: только руками и с галочкой"); open_window(1280, 780, RU, true, true); CHECK(tap("Диск C")); const int inside_ = ::find_path("C:\\Program Files\\Монтаж"), code = ::find_path("C:\\Program Files\\Среда разработки"); CHECK(inside_ > 0 && code > 0);
    for (int i = 0; i < adviceCount; i++) for (int k = 0; k < advice[i].count; k++) CHECK(!risky(adviceNodes[advice[i].first + k])); ok(!add_pile(inside_, false) && !pileCount, "советы и копии папку программы не кладут");
    sel = inside_; key_(KEY_DEL); ok(pileCount == 1 && !strncmp(toast.s, "Это из папки программ", 30), "руками легла, и об этом сказано: %s", toast.s); modal = ASK; rest(); ok(has("В списке установленных их нет") && shown("Понимаю, эти программы могут перестать работать"), "в вопросе есть предупреждение");
    key_(KEY_ENTER); ok(modal == ASK && !busy_removing() && pileCount == 1, "без галочки Enter не удаляет"); CHECK(tap("В корзину") && modal == ASK && pileCount == 1); CHECK(tap("Понимаю, эти программы могут перестать работать") && care.sure); key_(KEY_ESC); CHECK(modal == NOTHING && pileCount == 1); pass(1); modal = ASK; rest(); ok(!care.sure, "в новом вопросе галочку ставят заново");
    sel = code; modal = NOTHING; rest(); key_(KEY_DEL); CHECK(pileCount == 2); modal = ASK; rest(); ok(has("Тут есть установленные программы") && has("«Среда разработки»"), "установленная названа по имени"); CHECK(tap("Понимаю, эти программы могут перестать работать")); key_(KEY_ENTER); rest(); ok(!pileCount && gone(inside_) && gone(code) && faults().empty(), "с галочкой ушло: %s", faults().c_str());
    group("Права администратора: вопрос и второй заход"); open_window(1280, 780, RU, true); const int d = ::find_path("D:\\Видео"); CHECK(d > 0); int f = nodes[d].child; sel = f; key_(KEY_DEL); CHECK(pileCount == 1); modal = ASK; rest(); ok(!has("администратора"), "прав хватает: о них ни слова"); modal = NOTHING; rest();
    demo::guarded = 100; pass(1); modal = ASK; rest(); ok(shown("Нужны права администратора"), "нехватка прав видна до удаления"); demo::asked.clear(); key_(KEY_ENTER); rest(); ok(!strcmp(demo::asked.s, "права ") && !pileCount && gone(f), "согласие сразу с правами: %s", demo::asked.s);
    open_window(1280, 780, RU, true); demo::guarded = 100; f = nodes[::find_path("D:\\Видео")].child; sel = f; key_(KEY_DEL); demo::asked.clear(); os::recycle(pile, pileCount); rest(); ok(modal == REPORT && has("нужны права администратора") && !gone(f) && !pileCount && againCount == 1, "в отчёте сказано про права"); key_(KEY_ENTER); ok(modal == NOTHING && !demo::asked.n, "Enter прав не просит"); modal = REPORT; rest(); CHECK(tap("Удалить от администратора")); rest(); ok(!strcmp(demo::asked.s, "права ") && gone(f) && modal == NOTHING && faults().empty(), "второй заход: %s, %s", demo::asked.s, faults().c_str());
    open_window(1280, 780, RU, true); demo::stubborn = 100; f = nodes[::find_path("D:\\Видео")].child; sel = f; key_(KEY_DEL); os::recycle(pile, pileCount); rest(); ok(modal == REPORT && !shown("Удалить от администратора"), "когда права не помогут, кнопки нет"); modal = NOTHING;
}
static void hovering() {
    group("Правая панель: рассказывает о том, что под мышью"); open_window(1280, 780, RU, true); away();
    ok(has("Диск D") && shown("Показать"), "мышь в стороне: панель об открытой папке");
    int files = 0, dirs = 0; for (int i = 0; i < tileCount && files + dirs < 24; i++) {
        const Tile t = tiles[i]; if (t.kind >= REST || t.node <= 0 || t.r.w < 30 || t.r.h < 30 || gone(t.node)) continue; const bool dir = nodes[t.node].kin >= 0; (dir ? dirs : files)++;
        hand.x = t.r.x + board.x + 9; hand.y = t.r.y + board.y + 9; rest(); if (hot != t.node) continue;
        ok(has(human(weight(t.node)).s), "%s: размер в панели", name_of(t.node)); ok(sel < 0, "наведение ничего не выбирает");
    }
    ok(files > 3 && dirs > 3, "на карте навели на %d файлов и %d папок", files, dirs);
    away(); ok(has("Диск D"), "мышь ушла: снова об открытой папке");
    { const int n = ::find_path("D:\\Видео"); CHECK(n > 0); sel = nodes[n].child; redraw(); rest(); ok(shown(name_of(sel)) || has(name_of(sel)), "выбранное остаётся в панели, когда мышь ушла"); }
}
static void filtering() {
    group("Поиск и фильтр"); const auto mine = [](const char* end, u64 least) { u64 s = 0; int n = 0; for (int i = 0; i < count; i++) if (nodes[i].kin < 0 && !gone(i) && nodes[i].size >= least && has_letters(name_of(i), end)) { s += nodes[i].size; n++; } return std::pair<u64, int>(s, n); };
    for (const auto& [text, end, least] : {std::tuple<const char*, const char*, u64>{"*.mp4 >200мб", ".mp4", 200ull << 20}, {"*.zip", ".zip", 0}, {"IMG", "img", 0}, {"запись", "запись", 0}, {"*.JPG >5мб", ".jpg", 5ull << 20}}) {
        open_window(); const auto want_ = mine(end, least); key_(KEY_FIND); CHECK(typing); type(text); ok(resultAll >= want_.second && resultSize == want_.first, "«%s»: нашлось %d, %s, а надо %d, %s", text, resultAll, human(resultSize).s, want_.second, human(want_.first).s); ok(has("Нашлось"), "итог поиска виден"); key_(KEY_ENTER); ok(filtered && !query.n && weight(0) == want_.first && files_in(0) == want_.second, "на карте %s, файлов %d", human(weight(0)).s, files_in(0)); bool good = true; for (int i = 0; i < tileCount; i++) if (tiles[i].kind == SINGLE) good &= has_letters(name_of(tiles[i].node), end); ok(good && tileCount > 0, "на карте только подходящее");
        CHECK(shown("Только")); key_(KEY_ESC); ok(!filtered && filter.empty() && weight(0) == nodes[0].size && !shown("Только"), "Esc снимает фильтр");
    }
    open_window(); key_(KEY_FIND); type("нет такого файла ни за что"); CHECK(!resultAll && shown("Ничего не нашлось")); for (int i = 0; i < 40; i++) key_(KEY_BACK); CHECK(!query.n && typing); key_(KEY_ESC); CHECK(!typing);
    for (int t = 1; t < TYPES; t++) { open_window(); away(); if (!whole[0].type[t]) continue; Word q; if (!find_word(T(TYPE[t].title), q)) continue; press(q.x + 4, q.y); rest(); ok(filter.type == t && filtered && weight(0) == whole[0].type[t], "легенда «%s»: %s, а надо %s", TYPE[t].title, human(weight(0)).s, human(whole[0].type[t]).s); away(); if (!find_word(T(TYPE[t].title), q)) continue; press(q.x + 4, q.y); rest(); CHECK(!filtered && filter.type < 0); }
    open_window(); away(); CHECK(tap("Давность")); CHECK(look.byAge); for (int a = 0; a < AGES; a++) { away(); Word q; if (!whole[0].age[a] || !find_word(T(AGE[a].title), q)) continue; press(q.x + 4, q.y); rest(); ok(filter.age == a && weight(0) == whole[0].age[a], "давность «%s»", AGE[a].title); key_(KEY_ESC); }
}
static void advising() {
    group("Советы: отметить и убрать"); open_window(1280, 780, RU, true); CHECK(tap("Что убрать")); CHECK(page == ADVICE && adviceCount > 2); std::set<int> safe; u64 size = 0; for (int i = 0; i < adviceCount; i++) if (advice[i].safe) for (int k = 0; k < advice[i].count; k++) if (safe.insert(adviceNodes[advice[i].first + k]).second) size += nodes[adviceNodes[advice[i].first + k]].size;
    CHECK(tap("Отметить всё безопасное")); ok(pileCount == (int)safe.size() && pileSize == size, "в стопке %d, а безопасного %d", pileCount, (int)safe.size()); CHECK(shown("Всё уже в стопке")); CHECK(faults().empty()); const u64 was = nodes[0].size; CHECK(tap("В корзину")); key_(KEY_ENTER); ok(nodes[0].size == was - size && !pileCount, "после уборки %s", human(nodes[0].size).s); ok(faults().empty(), "%s", faults().c_str()); u64 left = 0; for (int i = 0; i < adviceCount; i++) if (advice[i].safe) left += advice[i].size; CHECK(!left);
    open_window(1280, 780, RU, true); CHECK(tap("Что убрать")); for (int i = 0; i < adviceCount; i++) { const int k = i; away(); scroll[ADVICE] = {}; Word q; if (!find_word(T(advice[k].title), q)) continue; press(q.x + 6, q.y); rest(); ok(openAdvice == k, "совет «%s» раскрылся", advice[k].title); away(); const int n = adviceNodes[advice[k].first]; bool row_ = false; for (const Word& t : words) if (t.seen && t.s == title_of(n) && t.x > 280) row_ = true; ok(row_, "в совете виден «%s»", title_of(n)); find_word(T(advice[k].title), q); press(q.x + 6, q.y); rest(); CHECK(openAdvice == -1); }
    CHECK(tap("Очистить корзину")); ok(demo::asked == Str<900>("очистить D:\\"), "%s", demo::asked.s); hand.x = 700; hand.y = 500; scroll[ADVICE].to = 1e6f; rest(); CHECK(tap("Ещё место найдёт сама Windows: «Память» в Параметрах")); ok(demo::asked == Str<900>("настройки storagesense"), "%s", demo::asked.s);
    group("Копии: одна всегда остаётся"); open_window(1280, 780, RU, true); CHECK(tap("Копии")); CHECK(page == COPIES && os::copies_progress() < 0); CHECK(tap("Найти копии")); CHECK(copiesCount >= 2 && shown("Оставить по одной")); for (int i = 0; i < copiesCount; i++) for (int k = 0; k < copies[i].count; k++) { const int n = copyNodes[copies[i].first + k]; ok(personal(n) && path_text(n).find("старый бот") == string::npos, "в копиях файл проекта: %s", path_text(n).c_str()); } CHECK(tap("Оставить по одной")); for (int i = 0; i < copiesCount; i++) { ok(staying(copies[i]) == 1, "в наборе %d остаётся %d", i, staying(copies[i])); } for (int i = 0; i < copiesCount; i++) for (int k = 0; k < copies[i].count; k++) { const int n = copyNodes[copies[i].first + k]; ok((nodes[n].mark == PILED) == (n != keeper(copies[i])) && (piled(n) || !strchr(name_of(n), '(')), "остаётся не та копия: %s", name_of(n)); } CHECK(shown("Лишние уже в стопке") && faults().empty());
    for (int i = 0; i < copiesCount; i++) { int last = -1; for (int k = 0; k < copies[i].count; k++) if (!piled(copyNodes[copies[i].first + k])) last = copyNodes[copies[i].first + k]; away(); for (const Word& t : words) if (t.seen && t.s == title_of(last) && t.x > 280 && t.x < 300) { const Word q = t; press(q.x - 55, q.y + 9); rest(); break; } ok(staying(copies[i]) >= 1 && nodes[last].mark != PILED, "последнюю копию не отдаёт"); }
    CHECK(tap("В корзину")); key_(KEY_ENTER); CHECK(!shown("Оставить по одной") && faults().empty());
    group("Что выросло"); open_window(); CHECK(tap("Что выросло")); CHECK(page == GROWN && grownCount > 2); { const int n = grown[0].node; away(); Word q; CHECK(find_word(title_of(n), q)); press(q.x + 6, q.y); rest(); ok(page == MAP && root == n, "щелчок показал «%s»", name_of(root)); }
}
static void listing() {
    group("Список и кольца"); open_window(); CHECK(tap("Список")); CHECK(view == LIST && lineCount > 3); for (int i = 1; i < lineCount; i++) CHECK(nodes[lines[i - 1].node].size >= nodes[lines[i].node].size);
    for (int i = 0; i < 12; i++) { away(); int at = -1; for (int k = 0; k < lineCount && k < 14; k++) if (nodes[lines[k].node].kin >= 0 && (at < 0 || pick(2))) at = k; if (at < 0) break; const int n = lines[at].node, was = lineCount; const bool open = is_open(n); Word q; bool there = false; for (const Word& t : words) if (t.seen && t.s == title_of(n) && t.x < W - 300 && t.x > 290) { q = t; there = true; } if (!there) continue; pass(.5f); press(q.x + 5, q.y); rest(); ok(sel == n && is_open(n) == !open && (open ? lineCount < was : lineCount > was), "строка «%s»: было %d, стало %d", name_of(n), was, lineCount); }
    for (const char* h_ : {"Имя", "Файлов", "Изменён", "Размер"}) { away(); CHECK(tap(h_)); const SortBy by = sortBy; const bool down = sortDown; away(); CHECK(tap(h_)); ok(sortBy == by && sortDown == !down, "«%s» меняет направление", h_); }
    open_window(); CHECK(tap("Список")); sel = -1; away(); for (int i = 0; i < 60; i++) { static const int K[] = {KEY_DOWN, KEY_DOWN, KEY_UP, KEY_RIGHT, KEY_LEFT, KEY_SPACE, KEY_PGDN, KEY_HOME, KEY_END}; key_(K[pick(9)]); bool there = sel < 0; for (int k = 0; k < lineCount; k++) there |= lines[k].node == sel; ok(there || root == nodes[sel].parent || sel < 0 || inside(sel, root), "клавиши в списке"); } CHECK(faults().empty());
    open_window(); CHECK(tap("Кольца")); CHECK(view == RINGS && cw > 300); for (int i = 0; i < 20; i++) { away(); int n = -1; float x = 0, y = 0; for (int k = 0; k < 60 && n <= 0; k++) { x = (float)between((int)board.x, (int)(board.x + board.w)); y = (float)between(70, 700); hand.x = x; hand.y = y; rest(); n = hot; } if (n <= 0) break; const int was = root; press(x, y); rest(); ok(n == was ? root == (nodes[was].parent < 0 ? was : nodes[was].parent) : nodes[n].kin >= 0 ? root == n : sel == n && root == was, "кольца: щелчок по «%s», открыта «%s»", name_of(n), name_of(root)); if (i % 5 == 4) { enter(0); rest(); } }
    group("Меню правой кнопки"); open_window(1280, 780, RU, true); int at = -1; for (int i = 0; i < tileCount; i++) if (tiles[i].kind == SHUT && tiles[i].r.w > 60) at = i; { const int n = tiles[at].node; const float x = mid_x(tiles[at]), y = mid_y(tiles[at]); const string p = path_text(n);
        right_click(x, y); CHECK(modal == FILE_MENU && target.node == n); CHECK(tap("Скопировать путь")); ok(demo::asked.s == "скопировать " + p && modal == NOTHING, "%s", demo::asked.s); right_click(x, y); CHECK(tap("Показать в Проводнике")); ok(demo::asked.s == "показать " + p, "%s", demo::asked.s); right_click(x, y); CHECK(tap("Ещё действия Windows…")); ok(demo::asked.s == "меню " + p, "%s", demo::asked.s);
        right_click(x, y); CHECK(tap("В стопку на удаление")); CHECK(pileCount == 1 && pile[0] == n); right_click(x, y); CHECK(tap("Убрать из стопки")); CHECK(!pileCount); right_click(x, y); CHECK(tap("Зайти внутрь")); CHECK(root == n); key_(KEY_PAST); right_click(x, y); key_(KEY_ESC); CHECK(modal == NOTHING); right_click(x, y); press(20, 400); rest(); CHECK(modal == NOTHING && root == 0); sel = n; key_(KEY_COPY); CHECK(demo::asked.s == "скопировать " + p); key_(KEY_MENU); CHECK(modal == FILE_MENU && target.node == n); key_(KEY_ESC); }
}
static void remembering() {
    group("Настройки и клавиши"); open_window(1280, 780, EN, true); view = LIST; look.byAge = true; look.detail = 5; showFree = true; knowsMap = true; sortBy = BY_NAME; sortDown = false; CHECK(app_close()); view = TILES; look = {false, 3, 0, 0}; showFree = knowsMap = false; sortBy = BY_SIZE; sortDown = true; lang = RU; app_load(); ok(lang == EN && view == LIST && look.byAge && look.detail == 5 && showFree && knowsMap && sortBy == BY_NAME && !sortDown, "настройки вернулись");
    open_window(1280, 780, RU, true); { const int n = ::find_path("D:\\Игры\\Песочница"); enter(n); rest(); key_(KEY_F5); ok(ready && path_text(root) == "D:\\Игры\\Песочница", "F5 проверил заново и вернулся в ту же папку: %s", path_text(root).c_str()); key_(KEY_SAVE); ok(demo::asked == Str<900>("таблица Песочница") && toast == Str<240>("Список сохранён"), "Ctrl+S: %s, %s", demo::asked.s, toast.s); }
    press(90, 50); rest(); CHECK(tap("Сохранить список в файл, Ctrl+S")); CHECK(demo::asked == Str<900>("таблица Песочница")); { const u64 hide = 40ull << 30; disk.used = nodes[0].size + hide; enter(0); rest(); }
    for (const int l : {UK, EN, RU}) { open_window(); away(); CHECK(tap(l == UK ? "UK" : l == EN ? "EN" : "UK")); if (l == RU) CHECK(tap("RU")); ok(lang == l && ready && root == 0, "язык переключился"); strict = true; rest(); ok(mess.empty(), "%s", mess.c_str()); }
    group("Проверка идёт"); open_window(1280, 780, RU, true, true); demo::slow = 150; away(); { Word t; CHECK(find_word("Диск D", t)); press(t.x + 5, t.y); } for (int i = 0; i < 12; i++) frame(.05f); CHECK(ready && os::scanning() && !shown("Тут пусто")); { const u64 was = nodes[0].size; for (int i = 0; i < 10; i++) frame(.05f); CHECK(nodes[0].size > was); CHECK(has("Проверяю")); hand.key = KEY_SAVE; frame(); frame(); CHECK(demo::asked.s != string("таблица") && toast == Str<240>("Сначала досчитаю диск")); Filter f; f.type = VIDEO; apply_filter(f, ""); frame(); CHECK(filter.empty() && toast.n); hand.key = KEY_F5; frame(); frame(); CHECK(os::scanning() && nodes[0].size > was); }
    { const vector<int> list = folders(50, 50); if (!list.empty()) { const Tile t = tiles[list[0]]; press(mid_x(t), mid_y(t)); CHECK(root == t.node || (tile_of(t.node) && tile_of(t.node)->kind == OPEN)); } } press(182, 56); frame(); rest(); ok(!os::scanning() && os::stopped_early() && toast.n, "остановка: «%s»", toast.s); CHECK(faults().empty());
    open_window(1280, 780, RU, true, true); demo::slow = 400; away(); CHECK(tap("Диск D")); CHECK(ready && !os::scanning() && !os::stopped_early()); { const u64 slowly = nodes[0].size; const int files = nodes[0].files; open_window(); ok(nodes[0].size == slowly && nodes[0].files == files, "по кусочкам и сразу выходит одно и то же"); }
    group("Диск меняется сам"); open_window(1280, 780, RU, true); { const int n = ::find_path("D:\\Игры\\Песочница"); enter(n); rest(); for (int p = nodes[n].parent; p >= 0; p = -1) { nodes[p].mark = GONE; detach_gone(&p, 1); } demo::lively = 100; for (int i = 0; i < 60; i++) frame(.1f); demo::lively = 0; pass(3); rest(); ok(!gone(root), "папку удалили, а окно осталось в «%s»", path_text(root).c_str()); ok(faults().empty(), "%s", faults().c_str()); }
    for (int i = 0; i < 10; i++) { open_window(1280, 780, RU, true); demo::lively = 60; demo::slow = 1; demo::stubborn = i * 5; for (int k = 0; k < 40; k++) { const int n = 1 + pick(count - 1); if (!gone(n)) { sel = n; hand.key = KEY_DEL; frame(.05f); } if (k % 13 == 12 && pileCount && modal == NOTHING) { modal = ASK; frame(.3f); hand.key = KEY_ENTER; frame(.05f); for (int q = 0; q < 20; q++) frame(.05f); if (modal == REPORT) { hand.key = KEY_ESC; frame(.3f); } } if (!pick(6)) enter(1 + pick(count - 1)); frame(.2f); } demo::lively = 0; rest(); pass(4); rest(); ok(faults().empty(), "живой диск %d: %s", i, faults().c_str()); }
}
static void looking() {  // каждая страница на трёх языках и в разных окнах
    group("Надписи: свой язык, внутри окна, без наложений"); static const int SIZES[][2] = {{760, 500}, {900, 620}, {1024, 768}, {1280, 780}, {1600, 900}, {1920, 1040}};
    for (auto& z : SIZES) for (const int l : {RU, UK, EN}) {
        if (cases++ % allParts != myPart) continue;
        open_window((float)z[0], (float)z[1], l, true); strict = true; const auto see = [&](const char* what) { rest(); const string why = mess.empty() ? layout_faults() : mess; ok(why.empty(), "%s, %dx%d, язык %d: %s", what, z[0], z[1], l, why.c_str()); mess.clear(); };
        away(); see("карта"); look.byAge = true; redraw(); see("карта по давности"); look.byAge = false; showFree = showHidden = true; redraw(); see("карта со свободным местом"); showFree = showHidden = false; view = RINGS; redraw(); see("кольца"); view = LIST; redraw(); see("список"); view = TILES; redraw(); enter(::find_path(l == RU ? "D:\\Игры" : l == UK ? "D:\\Ігри" : "D:\\Games")); see("папка"); enter(0);
        open_page(ADVICE); see("советы"); openAdvice = 0; see("совет раскрыт"); openAdvice = -1; if (pileCount == 0) for (int i = 0; i < adviceCount; i++) mark_advice(advice[i], true); see("советы со стопкой"); open_page(COPIES); see("копии до поиска"); os::find_copies(); see("копии"); open_page(GROWN); see("рост"); open_page(MAP);
        for (const Modal m : {DISK_MENU, ASK, ADMIN}) { modal = m; see(m == DISK_MENU ? "меню дисков" : m == ASK ? "вопрос" : "не видно"); modal = NOTHING; rest(); } target = {::find_path(l == RU ? "D:\\Музыка" : l == UK ? "D:\\Музика" : "D:\\Music"), 500, 300}; modal = FILE_MENU; see("меню файла"); modal = NOTHING; demo::stubborn = 100; os::recycle(pile, pileCount); rest(); CHECK(modal == REPORT); see("что не вышло"); modal = NOTHING; rest(); demo::stubborn = 0; demo::guarded = 100; for (int i = nodes[1].child, k = 0; i >= 0 && k < 9; i = nodes[i].next, k++) add_pile(i); CHECK(pileCount); modal = ASK; see("вопрос о правах"); modal = NOTHING; rest(); os::recycle(pile, pileCount); rest(); CHECK(modal == REPORT); see("не хватило прав"); modal = NOTHING; demo::guarded = 0; rest(); say(with("В корзине ещё %. Место вернётся, когда её очистишь", human(128ull << 30).s).s, true); frame(.3f); frame(.3f); see("подсказка снизу"); pass(10); key_(KEY_FIND); see("поиск пуст"); type(l == EN ? "*.mp4 >100mb" : "*.mp4 >100мб"); see("поиск"); key_(KEY_ENTER); see("фильтр"); key_(KEY_ESC);
        sel = nodes[1].child; see("выбрано"); hand.x = 20; hand.y = H - 20; rest();
        strict = false; open_window((float)z[0], (float)z[1], l, true, true); strict = true; away(); { Word t; for (size_t i = words.size(); i--;) if (words[i].s.size() > 2 && words[i].s.substr(words[i].s.size() - 2) == " C") { t = words[i]; break; } press(t.x + 5, t.y); rest(); } const int apps_ = ::find_path("C:\\Program Files"); CHECK(apps_ > 0); if (apps_ > 0) { for (int i = nodes[apps_].child; i >= 0; i = nodes[i].next) add_pile(i); CHECK(pileCount >= 3); enter(apps_); demo::guarded = 60; modal = ASK; see("вопрос о программах"); care.sure = true; see("с галочкой"); modal = NOTHING; demo::guarded = 0; rest(); }
    }
    strict = false;
}
// ---------- Случайные люди ----------
static void wild() {
    static const int SIZES[][2] = {{760, 500}, {819, 600}, {960, 700}, {1024, 768}, {1240, 760}, {1366, 768}, {1440, 900}, {1920, 1040}}; static const char* const NAMES[] = {"Случайные щелчки: рисование без мусора", "Случайные щелчки: движение заканчивается", "Случайные щелчки: всё внутри окна", "Случайные щелчки: дерево и стопка целы"}; vector<string> why[4];
    for (session = 0; session < 130; session++) {
        if (session % allParts != myPart) continue;
        dice.seed(77u + (unsigned)session); seed() = 1u + (u32)session * 7919u; float w_ = (float)SIZES[session % 8][0], h_ = (float)SIZES[session % 8][1]; if (session > 60) { w_ = (float)between(760, 2200); h_ = (float)between(500, 1200); } open_window(w_, h_, pick(3), session % 2, session % 4 == 3); calm = session % 9 == 8; demo::slow = pick(3) ? 0 : between(20, 900); demo::lively = pick(2) ? 0 : between(1, 30); demo::stubborn = pick(2) ? 0 : pick(100); for (int i = 0; i < 20; i++) frame(.03f);
        for (int step_ = 0; step_ < 130; step_++) {
            const int what = pick(100); const vector<Word> seen_ = words; const auto anyX = [] { return (float)pick((int)W); }; const auto anyY = [] { return (float)pick((int)H); };
            if (what < 45 && !seen_.empty()) { const Word& t = seen_[(size_t)pick((int)seen_.size())]; press(t.x + t.w / 2, t.y, !pick(5)); } else if (what < 58) press(anyX(), anyY()); else if (what < 64) { const float x = anyX(), y = anyY(); press(x, y); press(x, y, true); }
            else if (what < 70) { hand.x = anyX(); hand.y = anyY(); hand.menu = true; frame(); } else if (what < 77) { hand.wheel = (float)(pick(9) - 4); hand.ctrl = !pick(4); hand.x = anyX(); hand.y = anyY(); frame(); hand.ctrl = false; }
            else if (what < 88) { static const int K[] = {KEY_BACK, KEY_ENTER, KEY_ESC, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_DEL, KEY_F5, KEY_FIND, KEY_PAST, KEY_NEXT, KEY_MORE, KEY_LESS, KEY_COPY, KEY_MENU, KEY_SAVE, KEY_SPACE, KEY_PGDN, KEY_PGUP, KEY_HOME, KEY_END}; hand.key = K[pick(22)]; frame(); }
            else if (what < 92) { static const char* const S[] = {"а", "игр", "z", ".zip", "Ё", "🦊", " ", "длинный запрос", ">1гб", "<3мес", "-музыка", "*.mp4"}; snprintf(hand.typed, sizeof hand.typed, "%s", S[pick(12)]); frame(); }
            else if (what < 97) { hand.x = anyX(); hand.y = anyY(); hand.down = hand.pressed = true; frame(); for (int k = 0; k < 6; k++) { hand.x += (float)(pick(90) - 45); hand.y += (float)(pick(160) - 80); frame(); } hand.down = false; hand.released = true; frame(); }
            else if (what < 98) { disksMoved = true; frame(); } else { W = (float)between(760, 1900); H = (float)between(500, 1100); frame(); }
            for (int k = pick(12); k; k--) frame(pick(20) ? .016f : .25f); if (words.empty()) bad("пустой экран");
        }
        demo::lively = 0; hand.down = false; away(); pass(3); const bool quiet = rest(); pass(12); rest(); string f = faults(); const string t = mess; mess.clear(); if (f == t) f = faults(); char at[90]; snprintf(at, 90, "сеанс %d, %gx%g, язык %d: ", session, W, H, lang);
        const string l = modal == NOTHING ? layout_faults() : ""; why[0].push_back(t.empty() ? "" : at + t); why[1].push_back(quiet ? "" : string(at) + "через 45 секунд ещё что-то движется"); why[2].push_back(l.empty() ? "" : at + l); why[3].push_back(f.empty() ? "" : at + f);
    }
    for (int k = 0; k < 4; k++) { group(NAMES[k]); for (const string& s : why[k]) ok(s.empty(), "%s", s.c_str()); }
}
static void crash(int) { printf("УПАЛО: %s, сеанс %d, кадр %d, окно %gx%g\n", groups.empty() ? "начало" : groups.back().name, session, frames, W, H); fflush(stdout); _Exit(3); }
int wmain(int argc, wchar_t** argv) {
    for (const int s : {SIGILL, SIGSEGV, SIGFPE, SIGABRT}) signal(s, crash); setvbuf(stdout, nullptr, _IOFBF, 1 << 16); if (argc > 2) { myPart = _wtoi(argv[1]); allParts = max(1, _wtoi(argv[2])); } hand.now = 1;
    void (*const PARTS[])() = {beginning, mapping, piling, filtering, advising, listing, remembering, hovering, asking}; for (int i = 0; i < 9; i++) if (i % allParts == myPart) { dice.seed(500u + (unsigned)i); PARTS[i](); } looking(); wild(); return finish_tests();
}
