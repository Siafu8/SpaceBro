// Общее для частей, которые разговаривают с Windows.
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "space.h"

extern HWND window;
typedef Str<6000> Long;
static const int WIDE = 32800;  // самый длинный путь в Windows

namespace win {
// Имена в NTFS бывают с обломками букв. Обычный перевод в UTF-8 их портит, и путь начинает вести в другое место, поэтому перевод свой, без потерь.
int to_utf8(const wchar_t* w, int n, char* out, int cap);  // длина или -1, если не поместилось
int to_wide(const char* s, wchar_t* out, int cap);         // длина или 0
int long_path(int node, wchar_t* out);                     // путь узла с \\?\ впереди: Windows берёт его буквально, без своих поправок. 0: не вышло
int day_of(FILETIME t);
void wake();                                               // попросить окно нарисоваться
extern SRWLOCK tree;                                       // дерево, суммы и ids
extern u64* ids;                                           // приметы файлов, чтобы перед удалением узнать тот самый файл
u64 face(wchar_t letter, u64 id);                          // номер файла вместе с диском
bool final_path(HANDLE h, wchar_t* out);                   // куда путь ведёт на самом деле, с \\?\ впереди
bool missing(const wchar_t* path);                         // файла точно нет. Нет доступа не значит «нет файла»
bool start_thread(HANDLE& out, LPTHREAD_START_ROUTINE run, void* what = nullptr);
HANDLE own_file(const wchar_t* name, bool write);          // файл в папке программы, без перехода по ссылкам
HMODULE system_library(const wchar_t* name);               // только из System32, чтобы рядом с программой не подложили свою
bool rotating(wchar_t letter);                             // обычный жёсткий диск, ему вредно читать в много потоков
void stop_copies_and_wait();
void start_table(int root, const Filter& f, const wchar_t* path);  // записать список файлов в таблицу
u64 stamp_of(HANDLE h, u64* length = nullptr);              // меняется вместе с файлом
extern HANDLE (*raise)(const wchar_t* args);               // запустить ещё одну SpaceBro с правами администратора. Проверки ставят сюда своё
int serve_removal(const wchar_t* line);                    // эта SpaceBro и есть помощник с правами: код выхода. -1: обычный запуск
bool sane_order(const wchar_t* path, int length);           // такой путь помощник с правами возьмёт в работу
u64 copy_stamp(int node);                                  // какой была копия, когда её сравнили. 0: это не копия
}
