/* Loads dexter.dll the way the host does, waits, exits without FreeLibrary.
 * Catches missing imports, DllMain bugs and bad thread starts.
 * Usage: smoke_host.exe path\to\dexter.dll [seconds] */
#include <windows.h>
#include <stdio.h>

int wmain(int argc, wchar_t **argv) {
    const wchar_t *dll = argc > 1 ? argv[1] : L"dexter.dll";
    int secs = argc > 2 ? _wtoi(argv[2]) : 6;
    HMODULE h = LoadLibraryW(dll);
    if (!h) {
        wprintf(L"LoadLibrary(%ls) FAILED, error %lu\n", dll, GetLastError());
        return 1;
    }
    wprintf(L"loaded %ls at %p, waiting %d s\n", dll, (void *)h, secs);
    Sleep(secs * 1000);
    wprintf(L"still alive, exiting\n");
    ExitProcess(0);
}
