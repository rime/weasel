// WeaselServer.cpp : main source file for WeaselServer.exe
//
//	WTL MessageLoop 封装了消息循环. 实现了 getmessage/dispatchmessage....

#include "stdafx.h"
#include "resource.h"
#include "WeaselService.h"
#include <WeaselIPC.h>
#include <WeaselUI.h>
#include <RimeWithWeasel.h>
#include <WeaselUtility.h>
#include <winsparkle.h>
#include <functional>
#include <ShellScalingApi.h>
#include <TlHelp32.h>
#include <WinUser.h>
#include <memory>
#include <vector>
#include <atlstr.h>
#pragma comment(lib, "Shcore.lib")
CAppModule _Module;

namespace {

std::vector<DWORD> FindOtherWeaselServersInSession() {
  std::vector<DWORD> pids;
  const DWORD current_pid = ::GetCurrentProcessId();
  DWORD current_session = 0;
  if (!::ProcessIdToSessionId(current_pid, &current_session)) {
    return pids;
  }
  HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE) {
    return pids;
  }
  PROCESSENTRY32W pe = {};
  pe.dwSize = sizeof(pe);
  if (::Process32FirstW(snap, &pe)) {
    do {
      if (pe.th32ProcessID != current_pid &&
          _wcsicmp(pe.szExeFile, L"WeaselServer.exe") == 0) {
        DWORD proc_session = 0;
        if (::ProcessIdToSessionId(pe.th32ProcessID, &proc_session) &&
            proc_session == current_session) {
          pids.push_back(pe.th32ProcessID);
        }
      }
    } while (::Process32NextW(snap, &pe));
  }
  ::CloseHandle(snap);
  return pids;
}

void PostGracefulCloseToServers(const std::vector<DWORD>& pids) {
  struct CloseCtx {
    const std::vector<DWORD>* pids;
  } ctx{&pids};

  ::EnumWindows(
      [](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* c = reinterpret_cast<CloseCtx*>(lParam);
        DWORD wpid = 0;
        ::GetWindowThreadProcessId(hwnd, &wpid);
        for (DWORD pid : *c->pids) {
          if (pid == wpid) {
            wchar_t cls[64] = {0};
            if (::GetClassNameW(hwnd, cls, _countof(cls)) > 0 &&
                wcscmp(cls, WEASEL_IPC_WINDOW) == 0) {
              // Asynchronous WM_CLOSE triggers ServerImpl::OnClose() -> Stop()
              // without blocking in ReadFile() if the old server is hung.
              ::PostMessageW(hwnd, WM_CLOSE, 0, 0);
            }
            break;
          }
        }
        return TRUE;
      },
      reinterpret_cast<LPARAM>(&ctx));
}

void StopExistingWeaselServers() {
  std::vector<DWORD> pids = FindOtherWeaselServersInSession();
  if (pids.empty()) {
    return;
  }

  // Phase 1: request graceful shutdown asynchronously so a deadlocked or
  // suspended old server cannot block this process in a synchronous pipe read.
  PostGracefulCloseToServers(pids);

  // Phase 2: wait for existing WeaselServer.exe instances in this session to
  // flush LevelDB and exit so the single-instance mutex is cleanly released.

  std::vector<HANDLE> handles;
  handles.reserve(pids.size());
  for (DWORD pid : pids) {
    HANDLE hProc = ::OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pid);
    if (hProc != NULL) {
      handles.push_back(hProc);
      if (handles.size() >= MAXIMUM_WAIT_OBJECTS) {
        break;
      }
    }
  }
  if (handles.empty()) {
    return;
  }

  constexpr DWORD kGracefulExitTimeoutMs = 4000;
  constexpr DWORD kPollSliceMs = 500;
  DWORD waited_ms = 0;
  DWORD wait_res = WAIT_TIMEOUT;
  while (waited_ms < kGracefulExitTimeoutMs) {
    DWORD slice = (kGracefulExitTimeoutMs - waited_ms < kPollSliceMs)
                      ? (kGracefulExitTimeoutMs - waited_ms)
                      : kPollSliceMs;
    wait_res = ::WaitForMultipleObjects(static_cast<DWORD>(handles.size()),
                                        handles.data(), TRUE, slice);
    if (wait_res != WAIT_TIMEOUT) {
      break;
    }
    waited_ms += slice;
    // Re-post WM_CLOSE in case a concurrently starting instance created its
    // WEASEL_IPC_WINDOW after our initial EnumWindows pass.
    PostGracefulCloseToServers(pids);
  }

  // Phase 3: if an existing instance is still alive after graceful timeout,
  // it is hung/deadlocked; terminate it so restart can reliably recover.
  if (wait_res == WAIT_TIMEOUT) {
    for (HANDLE hProc : handles) {
      if (::WaitForSingleObject(hProc, 0) == WAIT_TIMEOUT) {
        LOG(WARNING) << "terminating unresponsive WeaselServer instance";
        if (::TerminateProcess(hProc, 1)) {
          ::WaitForSingleObject(hProc, 2000);
        }
      }
    }
  }

  for (HANDLE hProc : handles) {
    ::CloseHandle(hProc);
  }
}

}  // namespace

int WINAPI _tWinMain(HINSTANCE hInstance,
                     HINSTANCE /*hPrevInstance*/,
                     LPTSTR lpstrCmdLine,
                     int nCmdShow) {
  LoadWeaselLogLevelFromRegistry();
  LANGID langId = get_language_id();
  SetThreadUILanguage(langId);
  SetThreadLocale(langId);

  if (!IsWindowsBlueOrLaterEx()) {
    CString info, cap;
    info.LoadStringW(IDS_STR_SYSTEM_VERSION_WARNING);
    cap.LoadStringW(IDS_STR_SYSTEM_VERSION_WARNING_CAPTION);
    MessageBoxExW(NULL, info, cap, MB_ICONERROR, langId);
    return 0;
  }
  SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);

  // 防止服务进程开启输入法
  ImmDisableIME(-1);

  WCHAR user_name[20] = {0};
  DWORD size = _countof(user_name);
  GetUserName(user_name, &size);
  if (!_wcsicmp(user_name, L"SYSTEM")) {
    return 1;
  }

  HRESULT hRes = ::CoInitialize(NULL);
  // If you are running on NT 4.0 or higher you can use the following call
  // instead to make the EXE free threaded. This means that calls come in on a
  // random RPC thread.
  // HRESULT hRes = ::CoInitializeEx(NULL, COINIT_MULTITHREADED);
  ATLASSERT(SUCCEEDED(hRes));

  // this resolves ATL window thunking problem when Microsoft Layer for Unicode
  // (MSLU) is used
  ::DefWindowProc(NULL, 0, 0, 0L);

  AtlInitCommonControls(
      ICC_BAR_CLASSES);  // add flags to support other controls

  hRes = _Module.Init(NULL, hInstance);
  ATLASSERT(SUCCEEDED(hRes));

  if (!wcscmp(L"/userdir", lpstrCmdLine)) {
    CreateDirectory(WeaselUserDataPath().c_str(), NULL);
    WeaselServerApp::explore(WeaselUserDataPath());
    return 0;
  }
  if (!wcscmp(L"/weaseldir", lpstrCmdLine)) {
    WeaselServerApp::explore(WeaselServerApp::install_dir());
    return 0;
  }
  if (!wcscmp(L"/ascii", lpstrCmdLine) || !wcscmp(L"/nascii", lpstrCmdLine)) {
    weasel::Client client;
    bool ascii = !wcscmp(L"/ascii", lpstrCmdLine);
    if (client.Connect())  // try to connect to running server
    {
      if (ascii)
        client.TrayCommand(ID_WEASELTRAY_ENABLE_ASCII);
      else
        client.TrayCommand(ID_WEASELTRAY_DISABLE_ASCII);
    }
    return 0;
  }

  // command line option /q stops the running server
  bool quit = !wcscmp(L"/q", lpstrCmdLine) || !wcscmp(L"/quit", lpstrCmdLine);
  // Gracefully stop any running instance in this session (and recover from
  // hung/zombie instances after timeout) instead of silently bailing out.
  StopExistingWeaselServers();
  if (quit) {
    return 0;
  }

  bool check_updates = !wcscmp(L"/update", lpstrCmdLine);
  if (check_updates) {
    WeaselServerApp::check_update();
  }

  CreateDirectory(WeaselUserDataPath().c_str(), NULL);

  int nRet = 0;
  try {
    LOG(INFO) << "constructing WeaselServerApp";
    WeaselServerApp app;
    RegisterApplicationRestart(NULL, 0);
    LOG(INFO) << "starting WeaselServerApp";
    nRet = app.Run();
    LOG(INFO) << "WeaselServerApp::Run returned: " << nRet;
  } catch (DWORD error) {
    LOG(ERROR) << "WeaselServer failed with Win32 error: " << error;
    nRet = -1;
  } catch (const std::exception& ex) {
    LOG(ERROR) << "WeaselServer failed with exception: " << ex.what();
    nRet = -1;
  } catch (...) {
    LOG(ERROR) << "WeaselServer failed with unknown exception";
    nRet = -1;
  }

  _Module.Term();
  ::CoUninitialize();

  return nRet;
}
