#pragma once
#include <windows.h>
#include <string>

namespace weasel {
// The listener starts after UI and handler initialization. Do not start a
// session or use Client::Connect here: a busy pipe can block it indefinitely.
inline bool ServerReady(const wchar_t* window_class,
                        const std::wstring& pipe_name,
                        const wchar_t* expected = nullptr) {
  HWND window = FindWindowW(window_class, nullptr);
  DWORD pid = 0;
  if (!window || !GetWindowThreadProcessId(window, &pid))
    return false;
  HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!process)
    return false;
  wchar_t image[MAX_PATH], self[MAX_PATH];
  DWORD size = MAX_PATH;
  DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH);
  bool matches = n && n < MAX_PATH &&
                 QueryFullProcessImageNameW(process, 0, image, &size) &&
                 !_wcsicmp(image, expected ? expected : self);
  CloseHandle(process);
  if (!matches)
    return false;
  HANDLE pipe = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                            nullptr, OPEN_EXISTING, 0, nullptr);
  if (pipe == INVALID_HANDLE_VALUE)
    return false;
  ULONG owner = 0;
  matches = GetNamedPipeServerProcessId(pipe, &owner) && owner == pid;
  CloseHandle(pipe);
  DWORD_PTR result = 0;
  return matches &&
         SendMessageTimeoutW(window, WM_NULL, 0, 0,
                             SMTO_ABORTIFHUNG | SMTO_BLOCK, 250, &result);
}

inline bool WaitForServer(const wchar_t* window_class,
                          const std::wstring& pipe_name,
                          DWORD timeout,
                          const wchar_t* expected = nullptr) {
  const auto start = GetTickCount64();
  do {
    if (ServerReady(window_class, pipe_name, expected))
      return true;
    Sleep(100);
  } while (GetTickCount64() - start < timeout);
  return false;
}
}  // namespace weasel
