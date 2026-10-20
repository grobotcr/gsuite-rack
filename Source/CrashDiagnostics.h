#pragma once
#include "Diagnostics.h"
#if JUCE_WINDOWS
#include <windows.h>
#include <dbghelp.h>
namespace gsuite {
inline wchar_t dumpPath[32768] {};
inline wchar_t crashLogPath[32768] {};
inline LONG WINAPI recordNativeCrash(EXCEPTION_POINTERS* pointers)
{
    HANDLE file = CreateFileW(dumpPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE)
    {
        MINIDUMP_EXCEPTION_INFORMATION info { GetCurrentThreadId(), pointers, FALSE };
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, &info, nullptr, nullptr);
        CloseHandle(file);
    }
    HANDLE logFile = CreateFileW(crashLogPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (logFile != INVALID_HANDLE_VALUE)
    {
        const char text[] = "NATIVE CRASH: check ultimo-fallo.dmp and the last EDITOR/LOAD entry.\r\n";
        DWORD written = 0; WriteFile(logFile, text, sizeof(text) - 1, &written, nullptr); CloseHandle(logFile);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
inline void installCrashDiagnostics()
{
    const auto dir = diagnosticsFolder();
    lstrcpynW(dumpPath, dir.getChildFile("ultimo-fallo.dmp").getFullPathName().toWideCharPointer(), 32768);
    lstrcpynW(crashLogPath, dir.getChildFile("diagnostico.log").getFullPathName().toWideCharPointer(), 32768);
    SetUnhandledExceptionFilter(recordNativeCrash);
}
}
#else
namespace gsuite { inline void installCrashDiagnostics() {} }
#endif
