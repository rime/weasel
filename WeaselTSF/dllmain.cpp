// dllmain.cpp : Defines the entry point for the DLL application.
#include "stdafx.h"
#include "Globals.h"
#include <stdio.h>
#include <Windows.h>
#include <DbgHelp.h>
#include <tchar.h>
#include <time.h>
#pragma comment(lib, "DbgHelp.lib")

static LPTOP_LEVEL_EXCEPTION_FILTER g_prevExceptionFilter = nullptr;

LONG WINAPI _UnhandledExceptionFilter(EXCEPTION_POINTERS* pExceptionPointers) {
  // Only write a Weasel minidump when the faulting instruction actually resides
  // inside this DLL; never swallow unrelated host-process crashes.
  HMODULE hFaultModule = NULL;
  if (pExceptionPointers && pExceptionPointers->ExceptionRecord &&
      GetModuleHandleExW(
          GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
          reinterpret_cast<LPCWSTR>(
              pExceptionPointers->ExceptionRecord->ExceptionAddress),
          &hFaultModule) &&
      hFaultModule == g_hInst) {
    TCHAR szFileName[MAX_PATH];
    TCHAR szAppName[MAX_PATH];
    TCHAR szDllName[MAX_PATH];
    DWORD dwProcessId = GetCurrentProcessId();
    SYSTEMTIME st;
    TCHAR szDateTime[20];
    GetLocalTime(&st);
    _stprintf_s(szDateTime, 20, _T("%04d%02d%02d-%02d%02d%02d"), st.wYear,
                st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    GetModuleFileName(NULL, szAppName, MAX_PATH);
    TCHAR* pszBaseName = _tcsrchr(szAppName, '\\');
    if (pszBaseName) {
      pszBaseName++;
    } else {
      pszBaseName = szAppName;
    }
    GetModuleFileName(g_hInst, szDllName, MAX_PATH);
    TCHAR* pszDllBaseName = _tcsrchr(szDllName, '\\');
    if (pszDllBaseName) {
      pszDllBaseName++;
    } else {
      pszDllBaseName = szDllName;
    }
    WCHAR _path[MAX_PATH] = {0};
    ExpandEnvironmentStringsW(L"%TEMP%\\rime.weasel", _path, _countof(_path));
    _stprintf_s(szFileName, MAX_PATH, _T("%s\\%s-%s-%s.%lu.dmp"), _path,
                pszBaseName, pszDllBaseName, szDateTime, dwProcessId);
    HANDLE hDumpFile = CreateFile(szFileName, GENERIC_WRITE, 0, NULL,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hDumpFile != INVALID_HANDLE_VALUE) {
      MINIDUMP_EXCEPTION_INFORMATION dumpInfo;
      dumpInfo.ExceptionPointers = pExceptionPointers;
      dumpInfo.ThreadId = GetCurrentThreadId();
      dumpInfo.ClientPointers = TRUE;
      MiniDumpWriteDump(GetCurrentProcess(), dwProcessId, hDumpFile,
                        MiniDumpNormal, &dumpInfo, NULL, NULL);
      CloseHandle(hDumpFile);
    }
  }
  if (g_prevExceptionFilter) {
    return g_prevExceptionFilter(pExceptionPointers);
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID pvReserved) {
  switch (dwReason) {
    case DLL_PROCESS_ATTACH:
      g_hInst = hInstance;
      g_prevExceptionFilter =
          SetUnhandledExceptionFilter(_UnhandledExceptionFilter);
      if (!InitializeCriticalSectionAndSpinCount(&g_cs, 0))
        return FALSE;
      break;
    case DLL_PROCESS_DETACH: {
      LPTOP_LEVEL_EXCEPTION_FILTER cur =
          SetUnhandledExceptionFilter(g_prevExceptionFilter);
      if (cur != _UnhandledExceptionFilter) {
        SetUnhandledExceptionFilter(cur);
      }
      g_prevExceptionFilter = nullptr;
      DeleteCriticalSection(&g_cs);
      break;
    }
  }
  return TRUE;
}
