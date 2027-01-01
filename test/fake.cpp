// Подложенная библиотека. Если программа её загрузила, рядом появится пометка, и проверка готового файла её найдёт.
#include <windows.h>
BOOL WINAPI DllMain(HINSTANCE me, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) { wchar_t p[600]; GetModuleFileNameW(me, p, 580); lstrcatW(p, L".loaded"); CloseHandle(CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr)); }
    return TRUE;
}
