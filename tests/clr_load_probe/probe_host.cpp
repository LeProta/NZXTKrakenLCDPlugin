#include <windows.h>
#include <cstdio>

int main(int argc, char** argv)
{
    const char* dll = argc > 1 ? argv[1] : "mixed_dll.dll";
    std::printf("clr.dll loaded before: %s\n", GetModuleHandleA("clr.dll") ? "yes" : "no");
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    HMODULE h = LoadLibraryA(dll);
    QueryPerformanceCounter(&b);
    std::printf("LoadLibrary(%s): %s, %.1f ms\n", dll, h ? "ok" : "FAILED",
                double(b.QuadPart - a.QuadPart) * 1000.0 / double(f.QuadPart));
    std::printf("clr.dll loaded after:  %s\n", GetModuleHandleA("clr.dll") ? "yes" : "no");
    return h ? 0 : 1;
}
