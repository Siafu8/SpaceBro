// SpaceBro, карта диска. Общие описания для всех частей:
// space.tree.cpp    дерево: размеры, состав папок, фильтр
// space.advice.cpp  советы, защита системных папок, рост
// space.map.cpp     плитки и кольца, space.list.cpp список
// space.cpp         окно, его страницы лежат в space.*.h
// space.words.cpp   русский, украинский и английский
// space.win.cpp     настоящий диск, space.remove.cpp корзина, space.copies.cpp копии, space.table.cpp таблица CSV
// space.demo.cpp    выдуманный диск для снимков и проверок
#pragma once
#include "ui.h"

#ifdef DEMO  // сборка для проверки окна: в ней нет кода, который умеет трогать диск
static const int MAX_NODES = 24000, MAX_DIRS = 5000, NAMES = 700000;
#else
static const int MAX_NODES = 24000000, MAX_DIRS = 6000000, NAMES = 1500000000;  // место берётся у системы по мере надобности
#endif

enum Type : u8 { DIR, VIDEO, AUDIO, IMAGE, DOC, CODE, ARCHIVE, APP, SYSTEM, MODEL, OTHER, TYPES };
static const int AGES = 5;
enum Mark : u8 { NONE, PILED, GONE };            // лежит в стопке на удаление, больше нет на диске
enum Flag : u8 { LINKED = 1, CLOUD = 2, CLOSED = 4, LOST = 8 };  // второе имя уже посчитанного файла, файл только в облаке, папка не открылась, размер уже вычтен из папок выше

struct Node {
    int name, parent, child, next;  // name это смещение в общем буфере имён
    u64 size;                       // сколько занято на диске
    int files, kin;                 // у папки: сколько файлов внутри и номер её состава. У файла kin = -1
    u16 day;                        // день последнего изменения, счёт с 1970 года
    Type type; u8 mark, flag;
};
// Состав папки. Суммы всегда готовы, поэтому карту можно листать, пока диск ещё читается.
struct Mix { u64 size, type[TYPES], age[AGES]; int files, best, node; };  // best это самый тяжёлый файл внутри
extern Node* nodes; extern Mix *whole, *part;    // part то же самое, но только для файлов, прошедших фильтр
extern u8* verdict;                              // личная папка или чужая, по номеру состава: см. own_place
extern u8* fold;                                 // что человек раскрыл: см. Fold
extern int count, dirCount;
enum Fold : u8 { BY_HAND_OPEN = 1, BY_HAND_SHUT = 2, IN_LIST = 4 };

typedef Str<800> Label;  // вмещает самое длинное имя файла
typedef Str<6000> Path;

// ---------- Дерево ----------
int add_node(int parent, const char* name, u64 size, bool dir, int day, Type type = TYPES);  // под замком. Суммы не трогает
Mix mix_of_file(int n);
void pour(int dir, const Mix& m, int day);       // добавить к папке и всем, кто выше
void finish_tree();                              // пересчитать все суммы заново
void detach_gone(const int* list, int n);        // убрать из дерева всё, что помечено GONE, вместе с размером
void resize(int n, u64 size, int day);           // файл изменился
const char* name_of(int n);
bool path_of(int n, Path& out);                  // полный путь через обратную черту. false: не поместился, out пуст
bool inside(int n, int dir);
int heaviest(int dir, int* out, int most);       // самые тяжёлые файлы внутри
Type type_of(const char* name, u64 size);
int age_of(int day);
extern const struct TypeInfo { const char* title; int color; } TYPE[TYPES], AGE[AGES];

// ---------- Слова ----------
void lower(const char* s, char* out, int cap);   // строчные буквы, кириллица тоже
bool has_letters(const char* s, const char* lower);
bool same(const char* a, const char* b);
Label human(u64 bytes);
Label ago(int day);
Label grouped(i64 n);                            // 1 035 372
Label many(i64 n, const char* forms);            // «5 файлов» из «файл|файла|файлов»
enum Lang { RU, UK, EN }; extern int lang;
const char* T(const char* ru);                   // перевод строки интерфейса, ключом служит русский текст

// ---------- Фильтр ----------
// «отпуск», «*.mp4», «>1гб», «<100мб», «>2года», «<3мес», минус впереди исключает. Всё через пробел.
struct Filter {
    struct Word { char s[160]; bool mask, no; } words[6]; int wordCount;
    u64 least, most; int older, newer;           // в байтах и днях, 0 это «не важно»
    int type, age;                               // строка легенды, -1 любая
    Filter() : wordCount(0), least(0), most(0), older(0), newer(0), type(-1), age(-1) {}
    bool empty() const { return !wordCount && !least && !most && !older && !newer && type < 0 && age < 0; }
};
Filter parse_filter(const char* text);
bool passes(int n, const Filter& f);
extern bool filtered;                            // карта, кольца и список показывают только прошедшее
void filter_start(const Filter& f);
bool filter_step(int budget);                    // считает по кусочку, чтобы окно не замирало. true: готово
void filter_off();
bool passed(int n);
inline const Mix& mix_of(int dir) { return (filtered ? part : whole)[nodes[dir].kin]; }
inline u64 weight(int n) { return !filtered ? nodes[n].size : nodes[n].kin >= 0 ? part[nodes[n].kin].size : passed(n) ? nodes[n].size : 0; }
inline int files_in(int n) { return nodes[n].kin >= 0 ? mix_of(n).files : 1; }

// ---------- Советы ----------
struct Advice { const char* title; const char* why; bool safe; int first, count; u64 size; };
extern Advice advice[12]; extern int adviceCount;
extern int adviceNodes[24000];
void find_advice();
const char* protection(const char* path, bool byHand = false);  // почему это нельзя удалить. nullptr: можно. byHand: человек сам положил в стопку папку программы
inline bool protected_path(const char* path) { return protection(path) != nullptr; }
inline bool risky_path(const char* path) { return protection(path) && !protection(path, true); }  // папки программ: сами не предлагаем, а руками можно
void judge_afresh();                             // забыть, что решили о папках: дерево могло поменяться
bool own_place(int dir);                         // личная папка, а не часть программы, игры или проекта
bool personal(int n);                            // личный файл. В копиях бывают только такие
const char* about(int n);                        // «что это такое» простыми словами или nullptr

// ---------- Копии и рост ----------
struct Copies { int first, count; u64 size; };   // size одного файла
extern Copies copies[1000]; extern int copiesCount;
extern int copyNodes[8000];
struct Grown { int node; i64 delta; };
extern Grown grown[60]; extern int grownCount, grownSince;
struct Was { u64 key, size; };                   // размеры папок в прошлый раз
u64 key_of(int n);
int snapshot(Was* out, int max);
void compare(const Was* was, int n, int day);

// ---------- Карта ----------
static const int DETAILS = 7;                    // ступеней подробности
struct Look { bool byAge; int detail; u64 free, hidden; };  // раскраска, подробность, плитки «Свободно» и «Не видно»
// Плитки: открытая папка с заголовком, закрытая папка, файл, «ещё столько-то мелких», свободное и невидимое место.
enum Kind : u8 { OPEN, SHUT, SINGLE, REST, FREE, HIDDEN };
struct Tile { int node, more, inner; u64 size; Rect r, from; float born; Kind kind; u8 depth, group; };  // inner: чьё содержимое внутри рамки, у цепочки «Unity › Hub › Editor» это Editor. group у «мелких»: 0 вперемешку, 1 + тип, 20 + давность. from и born нужны движению
static const int MAX_TILES = 3000;
extern Tile tiles[MAX_TILES], ghosts[MAX_TILES]; extern int tileCount, ghostCount;  // ghosts это прошлая раскладка
void layout_tiles(int root, float w, float h, const Look& look);
int find_tile(float x, float y);
void draw_rings(u32* pixels, int w, int h, int root, bool byAge);
int find_rings(int root, float x, float y, int w, int h);
bool ring_shape(int n, int root, int w, int h, float& a0, float& a1, float& r0, float& r1);

// ---------- Список файлов ----------
struct Line { int node, depth; };                // видимые строки раскрытого дерева
static const int MAX_LINES = 400000;
extern Line lines[MAX_LINES]; extern int lineCount;
enum SortBy { BY_NAME, BY_FILES, BY_DAY, BY_SIZE };
void build_lines(int root, SortBy by, bool down);
bool is_open(int n);
void set_open(int n, bool on);
void close_all();

// ---------- То, что умеет система ----------
struct Drive { Label name, root; u64 total, used; Label note = {}; bool usb = false; };
enum Fate : u8 { REMOVED, ABSENT, LOCKED, CHANGED, REFUSED, NO_BIN, RIGHTS, STRANGER };  // что стало с файлом из стопки
namespace os {
extern bool demo;
void* reserve(u64 bytes); bool commit(void* at, u64 bytes);
int today();
char system_drive();                             // буква диска с Windows, строчная
struct Guard { Guard(); ~Guard(); };             // дерево меняют и другие потоки: перед обходом взять замок

int drives(Drive* out, int max);
void scan(const Label* roots, int n);            // один диск, папка или сразу несколько дисков. Работает в фоне
void stop();
bool scanning();
bool tree_ready();                               // дерево новой проверки уже можно показывать, даже если она ещё идёт
bool stopped_early();                            // проверку остановили на середине
void look_first(int n);                          // человек смотрит сюда: эту папку досчитать первой
int denied();                                    // папки, куда не пустили
int scan_error();                                // 0 или код Windows, если не открылось само начало
u32 changes();                                   // растёт, когда дерево поменялось само: диск под наблюдением
int changed(int* out, int max);                  // где именно
void watch(bool on);

void find_copies(); void stop_copies();
float copies_progress();                         // -1 ещё не искали, 1 готово

void recycle(const int* list, int n, bool boss = false);  // в корзину, в фоне. boss: для чего не хватит прав, попросить администратора
void weigh(const int* list, int n); int weighed(bool* sure = nullptr);  // скольким из списка нужны права администратора. sure: посчитано всё
bool installed(const char* path, Label& name);   // какая установленная программа живёт в этой папке
float recycle_progress();                        // -1 ничего не делаем, 1 закончили: забрать fates и вызвать recycle_done
void recycle_done();
extern Fate fates[20000];

void show(const char* path);                     // в Проводнике
void copy_text(const char* s);
bool system_menu(const char* path, float x, float y);  // родное меню Проводника
void open_bin(); bool empty_bin(const char* root); u64 bin_size(const char* root);
void open_settings(const char* page);            // «Параметры» Windows
const u32* preview(int n, int& w, int& h, u32& version, bool ask = true);  // картинка файла, как в Проводнике. nullptr, пока не готова. ask = false: только то, что уже помним
u64 length_of(int n);                            // сам файл, без сжатия и округления
bool pick_folder(Label& out);
void peek(const char* folder, void (*see)(void* to, const char* name, bool dir), void* to);  // имена в папке, которой нет в дереве
void save_table(int root, const char* name, const Filter& f);  // спросить, куда, и записать список файлов
int table_state();                               // 1 пишем, 2 записали, 3 не вышло. Об итоге говорит один раз
void stop_table();
const char* start_path();                        // путь из командной строки или nullptr
bool admin(); bool run_as_admin(const char* path);
int load_settings(int* values, int max); void save_settings(const int* values, int n);
int system_language();                           // Lang
}
