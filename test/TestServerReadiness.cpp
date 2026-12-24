#include "../WeaselServer/ServerReadiness.h"
#include <cstdio>

int wmain() {
  const auto name = L"WeaselTest" + std::to_wstring(GetCurrentProcessId());
  const auto pipe = L"\\\\.\\pipe\\" + name;
  WNDCLASSW wc = {};
  wc.lpfnWndProc = DefWindowProcW;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = name.c_str();
  if (!RegisterClassW(&wc))
    return 1;
  if (weasel::ServerReady(name.c_str(), pipe))
    return 2;
  HWND hwnd = CreateWindowW(name.c_str(), L"", 0, 0, 0, 0, 0, nullptr, nullptr,
                            wc.hInstance, nullptr);
  if (!hwnd || weasel::WaitForServer(name.c_str(), pipe, 150))
    return 3;
  HANDLE server =
      CreateNamedPipeW(pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE, 1,
                       4096, 4096, 0, nullptr);
  if (server == INVALID_HANDLE_VALUE ||
      !weasel::WaitForServer(name.c_str(), pipe, 500))
    return 4;
  CloseHandle(server);
  server = CreateNamedPipeW(pipe.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE,
                            1, 4096, 4096, 0, nullptr);
  wchar_t self[MAX_PATH];
  if (server == INVALID_HANDLE_VALUE ||
      !GetModuleFileNameW(nullptr, self, MAX_PATH) ||
      weasel::ServerReady(name.c_str(), pipe, L"wrong.exe") ||
      !weasel::ServerReady(name.c_str(), pipe, self))
    return 6;
  CloseHandle(server);
  if (weasel::ServerReady(name.c_str(), pipe))
    return 5;
  DestroyWindow(hwnd);
  puts(
      "PASS: no window, missing pipe, ready, wrong image, previous image, "
      "disconnected");
  return 0;
}
