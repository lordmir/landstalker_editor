// GoogleTest catches SEH faults on Windows but normally reports only the exception
// code. Print the failing location and callers before control unwinds to GoogleTest.
#include <windows.h>
#include <dbghelp.h>

#include <cstdio>

namespace
{
LONG WINAPI ReportAccessViolation(EXCEPTION_POINTERS* exception)
{
    if (exception->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;

    static thread_local bool reporting = false;
    if (reporting)
        return EXCEPTION_CONTINUE_SEARCH;
    reporting = true;

    void* frames[48] = {exception->ExceptionRecord->ExceptionAddress};
    const auto count = CaptureStackBackTrace(1, 47, frames + 1, nullptr);
    const auto process = GetCurrentProcess();
    SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    if (SymInitialize(process, nullptr, TRUE))
    {
        std::fprintf(stderr, "Access violation at %p\n", frames[0]);
        for (unsigned i = 0; i <= count; ++i)
        {
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(line);
            DWORD offset = 0;
            if (SymGetLineFromAddr64(process, reinterpret_cast<DWORD64>(frames[i]), &offset, &line))
                std::fprintf(stderr, "  %s(%lu)\n", line.FileName, line.LineNumber);
        }
        SymCleanup(process);
    }
    std::fflush(stderr);
    reporting = false;
    return EXCEPTION_CONTINUE_SEARCH;
}

struct TestDiagnostics
{
    void* handler = AddVectoredExceptionHandler(1, ReportAccessViolation);
    ~TestDiagnostics()
    {
        if (handler)
            RemoveVectoredExceptionHandler(handler);
    }
} diagnostics;
}
