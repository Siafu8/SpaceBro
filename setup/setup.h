// Установщик: один движок для всех программ Siafu. Что ставить и как это выглядит, описано в отдельном файле, у SpaceBro это spacebro.cpp.
#pragma once
#include "../ui.h"

enum { RU, UK, EN };
extern int lang;
struct Say { const char *ru, *uk, *en; const char* now() const { return lang == RU ? ru : lang == UK ? uk : en; } };
typedef Str<900> Path;

struct Product {
    const char *id, *version, *exe;  // id это и папка, и раздел реестра, и имя ярлыка
    const char* quit;                // с чем запустить программу, чтобы она закрылась сама. nullptr: хватит просьбы окну
    const char *site, *appId;
    Say about, folders;              // о программе. Пункт в меню папок, пустой: не нужен
    Say bye, drop, dropNote;         // что скажет страница удаления, что сотрёт её галочка и что будет потом
    bool autostart; const char* autoArgs;
    bool roaming; const char* data;  // папка настроек
    const char* points;              // переменная человека, которая может вести внутрь этой папки: уходит вместе с ней
    struct { u32 back, side, card, card2, edge, text, muted, quiet, accent, ink, good, bad; } look;
    void (*art)(Rect r, float done, float now, int page);
    const char *oldKey, *oldRemover;  // прежний установщик NSIS: его раздел в реестре и его программа удаления. Её и запускаем
    const char* kinds = nullptr;     // какие файлы она открывает, через пробел: попадёт в «Открыть с помощью». Программу по умолчанию человек выбирает сам
    bool many = false;               // программа знает больше языков, чем установщик: язык передаю, только если его выбрали руками
};
extern const Product PRODUCT;

// Вся работа с Windows. Окно только показывает.
namespace work {
struct Plan { Path folder; bool all = false, desktop = true, start = true, menu = true, autostart = false, kinds = true; int lang = EN; };
struct Found { bool there = false, old = false, all = false, desktop = false, start = false, menu = false, autostart = false, kinds = false; Str<40> version; Path folder; };
enum Stage { REST, OPEN_APP, WORKING, DONE, FAILED };
void begin();                          // найти груз в конце своего файла
bool empty();                          // груза нет: это копия для удаления
u64 weight();                          // сколько займёт
void look(Found& out, const char* only = nullptr);  // что уже стоит
void folder_for(bool all, Path& out);
bool room(const char* folder, u64& left, bool& closed);  // closed: в эту папку без прав не записать
bool pick(Path& out);
void install(const Plan& p); void remove(const Found& f, bool settings);
Stage stage(); float done(); const char* note(); void rest();
void close_app(); void open_app(); void open_site(); void open_folder();
bool boss(); bool raise(const Plan& p);  // запустить себя с правами и тем же планом
struct Start { bool quiet = false, go = false, removing = false, settings = false; Plan plan; } ;
void read_line(const wchar_t* line, Start& s);
int windows_language(); Str<40> human(u64 bytes);
const u32* icon(int size, u32 back);   // значок программы на ровном фоне
int quiet(const Start& s);             // без окна: код выхода
bool step_out(Start& s);               // программа удаления уходит из своей папки во временную
void stand_in(Path& show);
extern const wchar_t *probe, *self;    // только в проверках: всё, кроме папки программы, пишется в probe, а груз берётся из self
}
