// SpaceBro, карта диска. Модель: дерево папок, советы, копии, рост.
// space.tree.cpp считает, space.map.cpp рисует карту, space.cpp это окно,
// space.win.cpp работает с настоящим диском, space.demo.cpp с выдуманным.
#pragma once
#include "ui.h"

#ifdef WEB
static const int MAX_NODES = 24000, NAMES = 600000;
#else
static const int MAX_NODES = 3000000, NAMES = 120000000;
#endif

enum Type : u8 { DIR, VIDEO, AUDIO, IMAGE, DOC, CODE, ARCHIVE, APP, SYSTEM, MODEL, OTHER, TYPES };
static const int AGES = 5;

struct Node {
    int name, parent, child, next;  // name это смещение в общем буфере имён
    u64 size;
    int files;
    float x, y, w, h;               // куда узел попал на карте
    u16 day;                        // день последнего изменения, счёт с 1970 года
    Type type;
    u8 mark;                        // лежит в стопке на удаление
};
extern Node nodes[MAX_NODES];
extern int count;

typedef Str<800> Label;  // вмещает самое длинное имя файла и путь к выбранной папке
typedef Str<1200> Path;

// ---------- Дерево ----------
int add_node(int parent, const char* name, u64 size, bool dir, int day);  // вызывать под замком
void finish_tree();                      // суммы, даты, порядок
const char* name_of(int n);
void path_of(int n, Path& out);          // полный путь через обратную черту
bool inside(int n, int dir);
void detach(int n);                      // убрать из дерева вместе с размером
void attach(int n);                      // вернуть обратно
bool has_letters(const char* s, const char* lower);  // поиск без учёта регистра, кириллица тоже
void lower(const char* s, char* out, int cap);
Label human(u64 bytes);
Label ago(int day);
extern const struct TypeInfo { const char* title; int color; } TYPE[TYPES], AGE[AGES];
int age_of(int day);

// ---------- Советы ----------
struct Advice { const char* title; const char* why; bool safe; int first, count; u64 size; };
extern Advice advice[8]; extern int adviceCount;
extern int adviceNodes[20000];
void find_advice();
bool protected_path(const char* path);   // системное не предлагаем и не даём удалить

// ---------- Копии и рост ----------
struct Copies { int first, count; u64 size; };       // size одного файла
extern Copies copies[400]; extern int copiesCount;
extern int copyNodes[4000];
struct Grown { int node; i64 delta; };
extern Grown grown[60]; extern int grownCount, grownSince;
struct Was { u64 key, size; };                       // размеры папок в прошлый раз
u64 key_of(int n);
int snapshot(Was* out, int max);
void compare(const Was* was, int n, int day);

// ---------- Карта ----------
struct Look { bool byAge; int focus; };              // раскраска и выбранная строка легенды
// Плитки: открытая папка с заголовком, закрытая папка, файл и «ещё столько-то мелких».
enum Kind : u8 { OPEN, FOLD, SINGLE, REST };
struct Tile { int node, more; u64 size; Rect r, from; float born; Kind kind; u8 depth, group, mix[12]; };  // group у «мелких»: 0 вперемешку, 1 + тип, 20 + давность  // from и born нужны движению, mix это состав папки в процентах
#ifdef WEB
static const int MAX_TILES = 1600;
#else
static const int MAX_TILES = 3000;
#endif
extern Tile tiles[MAX_TILES], ghosts[MAX_TILES]; extern int tileCount, ghostCount;  // ghosts это прошлая раскладка
void layout_tiles(int root, float w, float h, bool byAge);
int find_tile(float x, float y);
void draw_rings(u32* pixels, int w, int h, int root, Look look);
int find_rings(int root, float x, float y, int w, int h);
void ring_shape(int n, int root, int w, int h, float& a0, float& a1, float& r0, float& r1);

// ---------- Список файлов ----------
struct Line { int node, depth; };                    // видимые строки раскрытого дерева
#ifdef WEB
static const int MAX_LINES = 20000;
#else
static const int MAX_LINES = 400000;
#endif
extern Line lines[MAX_LINES]; extern int lineCount;
enum SortBy { BY_NAME, BY_FILES, BY_DAY, BY_SIZE };
void build_lines(int root, SortBy by, bool down);
bool is_open(int n);
void set_open(int n, bool on);
void close_all();

// ---------- То, что умеет система ----------
struct Drive { Label name, root; u64 total, used; Label note = {}; bool usb = false; };
namespace os {
int drives(Drive* out, int max);
void scan(const Label* roots, int n);    // один диск, папка или сразу несколько дисков. Работает в фоне
void stop();                             // бросить обход
bool scanning();
u64 seen_bytes();
int denied();                            // папки, куда не пустили
int today();
void find_copies();
float copies_progress();                 // -1 ещё не искали, 1 готово
void show(const char* path);
const char* recycle(const int* list, int n);  // nullptr если всё ушло в корзину, иначе причина
const u32* preview(int n, int& w, int& h, u32& version);  // картинка файла, как в Проводнике. nullptr, пока не готова
bool gone(int n);                        // файла больше нет на диске
void open_bin();
bool pick_folder(Label& out);
const char* start_path();                // путь из командной строки или nullptr
extern bool demo;
}
