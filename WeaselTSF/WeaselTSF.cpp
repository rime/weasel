#include "stdafx.h"

#include <WeaselIPCData.h>
#include <thread>
#include <vector>
#include <shellapi.h>
#include <tlhelp32.h>
#include "WeaselTSF.h"
#include "CandidateList.h"
#include "LanguageBar.h"
#include "Compartment.h"
#include "ResponseParser.h"

static void error_message(const WCHAR* msg) {
  static DWORD next_tick = 0;
  DWORD now = GetTickCount();
  if (now > next_tick) {
    next_tick = now + 10000;  // (ms)
    MessageBox(NULL, msg, get_weasel_ime_name().c_str(), MB_ICONERROR | MB_OK);
  }
}

WeaselTSF::WeaselTSF() {
  _cRef = 1;

  _dwThreadMgrEventSinkCookie = TF_INVALID_COOKIE;

  _dwTextEditSinkCookie = TF_INVALID_COOKIE;
  _dwTextLayoutSinkCookie = TF_INVALID_COOKIE;
  _dwThreadFocusSinkCookie = TF_INVALID_COOKIE;
  _fTestKeyDownPending = FALSE;
  _fTestKeyUpPending = FALSE;

  _fCUASWorkaroundTested = _fCUASWorkaroundEnabled = FALSE;

  _cand = new CCandidateList(this);

  DllAddRef();
}

WeaselTSF::~WeaselTSF() {
  DllRelease();
}

STDMETHODIMP WeaselTSF::QueryInterface(REFIID riid, void** ppvObject) {
  if (ppvObject == NULL)
    return E_INVALIDARG;

  *ppvObject = NULL;

  if (IsEqualIID(riid, IID_IUnknown) ||
      IsEqualIID(riid, IID_ITfTextInputProcessor))
    *ppvObject = (ITfTextInputProcessor*)this;
  else if (IsEqualIID(riid, IID_ITfTextInputProcessorEx))
    *ppvObject = (ITfTextInputProcessorEx*)this;
  else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink))
    *ppvObject = (ITfThreadMgrEventSink*)this;
  else if (IsEqualIID(riid, IID_ITfTextEditSink))
    *ppvObject = (ITfTextEditSink*)this;
  else if (IsEqualIID(riid, IID_ITfTextLayoutSink))
    *ppvObject = (ITfTextLayoutSink*)this;
  else if (IsEqualIID(riid, IID_ITfKeyEventSink))
    *ppvObject = (ITfKeyEventSink*)this;
  else if (IsEqualIID(riid, IID_ITfCompositionSink))
    *ppvObject = (ITfCompositionSink*)this;
  else if (IsEqualIID(riid, IID_ITfEditSession))
    *ppvObject = (ITfEditSession*)this;
  else if (IsEqualIID(riid, IID_ITfThreadFocusSink))
    *ppvObject = (ITfThreadFocusSink*)this;
  else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider))
    *ppvObject = (ITfDisplayAttributeProvider*)this;

  if (*ppvObject) {
    AddRef();
    return S_OK;
  }
  return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) WeaselTSF::AddRef() {
  return ++_cRef;
}

STDMETHODIMP_(ULONG) WeaselTSF::Release() {
  LONG cr = --_cRef;

  assert(_cRef >= 0);

  if (_cRef == 0)
    delete this;

  return cr;
}

STDMETHODIMP WeaselTSF::Activate(ITfThreadMgr* pThreadMgr,
                                 TfClientId tfClientId) {
  return ActivateEx(pThreadMgr, tfClientId, 0U);
}

STDMETHODIMP WeaselTSF::Deactivate() {
  m_client.EndSession();

  _InitTextEditSink(com_ptr<ITfDocumentMgr>());

  _UninitThreadMgrEventSink();

  _UninitKeyEventSink();
  _UninitPreservedKey();

  _UninitLanguageBar();

  _UninitCompartment();

  _UninitThreadMgrEventSink();

  _pThreadMgr = NULL;

  _tfClientId = TF_CLIENTID_NULL;

  _cand->DestroyAll();

  return S_OK;
}

STDMETHODIMP WeaselTSF::ActivateEx(ITfThreadMgr* pThreadMgr,
                                   TfClientId tfClientId,
                                   DWORD dwFlags) {
  LoadWeaselLogLevelFromRegistry();
  com_ptr<ITfDocumentMgr> pDocMgrFocus;
  _activateFlags = dwFlags;

  _pThreadMgr = pThreadMgr;
  _tfClientId = tfClientId;

  if (!_InitThreadMgrEventSink())
    goto ExitError;

  if ((_pThreadMgr->GetFocus(&pDocMgrFocus) == S_OK) &&
      (pDocMgrFocus != NULL)) {
    _InitTextEditSink(pDocMgrFocus);
  }

  if (!_InitKeyEventSink())
    goto ExitError;

  // if (!_InitDisplayAttributeGuidAtom())
  //	goto ExitError;
  //	some app might init failed because it not provide DisplayAttributeInfo,
  // like some opengl stuff
  _InitDisplayAttributeGuidAtom();

  if (!_InitPreservedKey())
    goto ExitError;

  if (!_InitLanguageBar())
    goto ExitError;

  if (!_IsKeyboardOpen())
    _SetKeyboardOpen(TRUE);

  if (!_InitCompartment())
    goto ExitError;
  if (!_InitThreadFocusSink())
    goto ExitError;

  _EnsureServerConnected();

  return S_OK;

ExitError:
  Deactivate();
  return E_FAIL;
}

STDMETHODIMP WeaselTSF::OnSetThreadFocus() {
  std::wstring _ToggleImeOnOpenClose{};
  RegGetStringValue(HKEY_CURRENT_USER, L"Software\\Rime\\weasel",
                    L"ToggleImeOnOpenClose", _ToggleImeOnOpenClose);
  _isToOpenClose = (_ToggleImeOnOpenClose == L"yes");
  if (m_client.Echo()) {
    m_client.ProcessKeyEvent(0);
    weasel::ResponseParser parser(NULL, NULL, &_status, NULL, &_cand->style());
    bool ok = m_client.GetResponseData(std::ref(parser));
    if (ok)
      _UpdateLanguageBar(_status);
  }
  return S_OK;
}
STDMETHODIMP WeaselTSF::OnKillThreadFocus() {
  _AbortComposition();
  return S_OK;
}
BOOL WeaselTSF::_InitThreadFocusSink() {
  com_ptr<ITfSource> pSource;
  if (FAILED(_pThreadMgr->QueryInterface(&pSource)))
    return FALSE;
  if (FAILED(pSource->AdviseSink(IID_ITfThreadFocusSink,
                                 (ITfThreadFocusSink*)this,
                                 &_dwThreadFocusSinkCookie)))
    return FALSE;
  return TRUE;
}
void WeaselTSF::_UninitThreadFocusSink() {
  com_ptr<ITfSource> pSource;
  if (FAILED(_pThreadMgr->QueryInterface(&pSource)))
    return;
  if (FAILED(pSource->UnadviseSink(_dwThreadFocusSinkCookie)))
    return;
}

STDMETHODIMP WeaselTSF::OnActivated(REFCLSID clsid,
                                    REFGUID guidProfile,
                                    BOOL isActivated) {
  if (!IsEqualCLSID(clsid, c_clsidTextService)) {
    return S_OK;
  }

  if (isActivated) {
    _ShowLanguageBar(TRUE);
    _UpdateLanguageBar(_status);
  } else {
    _DeleteCandidateList();
    _ShowLanguageBar(FALSE);
  }
  return S_OK;
}

void WeaselTSF::_Reconnect() {
  m_client.Disconnect();
  m_client.Connect(NULL);
  m_client.StartSession();
  weasel::ResponseParser parser(NULL, NULL, &_status, NULL, &_cand->style());
  bool ok = m_client.GetResponseData(std::ref(parser));
  if (ok) {
    _UpdateLanguageBar(_status);
  }
}

bool WeaselTSF::_EnsureServerConnected() {
  if (m_client.Echo()) {
    _reconnect_retry = 0;
    _first_ipc_fail_tick = 0;
    return true;
  }

  _Reconnect();
  if (m_client.Echo()) {
    _reconnect_retry = 0;
    _first_ipc_fail_tick = 0;
    return true;
  }

  ++_reconnect_retry;
  const ULONGLONG now = GetTickCount64();
  if (_first_ipc_fail_tick == 0) {
    _first_ipc_fail_tick = now;
  }

  // Never spawn another server while an existing instance is actively
  // initializing/compiling dictionaries or while WeaselDeployer is running.
  std::wstring init_mutex_name = L"WeaselServerInitializing-" + getUsername();
  HANDLE hInit = OpenMutexW(SYNCHRONIZE, FALSE, init_mutex_name.c_str());
  if (hInit != NULL) {
    CloseHandle(hInit);
    _first_ipc_fail_tick = now;
    _reconnect_retry = 0;
    return false;
  }

  const auto count_server_in_session = []() -> int {
    auto get_user_sid = [](HANDLE hProc, std::vector<BYTE>& buf) -> bool {
      HANDLE hToken = NULL;
      if (!::OpenProcessToken(hProc, TOKEN_QUERY, &hToken)) {
        return false;
      }
      DWORD len = 0;
      ::GetTokenInformation(hToken, TokenUser, NULL, 0, &len);
      if (len == 0) {
        ::CloseHandle(hToken);
        return false;
      }
      buf.resize(len);
      BOOL ok = ::GetTokenInformation(hToken, TokenUser, buf.data(), len, &len);
      ::CloseHandle(hToken);
      return ok != FALSE;
    };

    int count = 0;
    DWORD cur_session = 0;
    const bool has_session =
        ::ProcessIdToSessionId(::GetCurrentProcessId(), &cur_session) != 0;
    std::vector<BYTE> cur_sid_buf;
    PSID cur_sid = nullptr;
    if (get_user_sid(::GetCurrentProcess(), cur_sid_buf)) {
      cur_sid =
          reinterpret_cast<const TOKEN_USER*>(cur_sid_buf.data())->User.Sid;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
      return 0;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
      do {
        if (_wcsicmp(pe.szExeFile, L"WeaselServer.exe") == 0) {
          if (has_session) {
            DWORD proc_session = 0;
            if (!::ProcessIdToSessionId(pe.th32ProcessID, &proc_session) ||
                proc_session != cur_session) {
              continue;
            }
          }
          if (cur_sid != nullptr) {
            HANDLE hProc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                         FALSE, pe.th32ProcessID);
            if (hProc == NULL) {
              continue;
            }
            std::vector<BYTE> other_buf;
            bool same_user = false;
            if (get_user_sid(hProc, other_buf)) {
              PSID other_sid =
                  reinterpret_cast<const TOKEN_USER*>(other_buf.data())
                      ->User.Sid;
              same_user =
                  (other_sid != nullptr && ::EqualSid(cur_sid, other_sid));
            }
            ::CloseHandle(hProc);
            if (!same_user) {
              continue;
            }
          }
          count++;
        }
      } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return count;
  };

  const int servers = count_server_in_session();
  // If no server exists, launch after 2 failed attempts (10s cooldown).
  // If a server process exists, require >= 15s continuous wall-clock failure
  // (30s cooldown) so fast typing during startup can never trigger a restart
  // storm against an initializing server.
  const bool should_launch_missing =
      (servers == 0 && _reconnect_retry >= 2 &&
       (_last_server_launch_tick == 0 ||
        (now - _last_server_launch_tick) >= 10000));
  const bool should_recover_hung =
      (servers > 0 && (now - _first_ipc_fail_tick) >= 15000 &&
       (_last_server_launch_tick == 0 ||
        (now - _last_server_launch_tick) >= 30000));

  if (should_launch_missing || should_recover_hung) {
    HANDLE hMutex = CreateMutexW(NULL, TRUE, L"WeaselDeployerExclusiveMutex");
    // Save GetLastError() immediately before any other Win32 / IPC calls.
    const DWORD mutex_err = ::GetLastError();
    HANDLE hDeployer = OpenMutexW(SYNCHRONIZE, FALSE, L"WeaselDeployerMutex");
    const bool deployer_active =
        (mutex_err == ERROR_ALREADY_EXISTS) || (hDeployer != NULL);
    if (hDeployer) {
      CloseHandle(hDeployer);
    }

    // Cross-process launch debounce (named event has no thread ownership, so
    // the detached thread can safely close the handle after the 5s window).
    std::wstring launch_event_name = L"WeaselServerLaunch-" + getUsername();
    HANDLE hLaunch = CreateEventW(NULL, TRUE, FALSE, launch_event_name.c_str());
    const bool another_launching =
        (hLaunch == NULL || ::GetLastError() == ERROR_ALREADY_EXISTS);

    if (!deployer_active && !another_launching) {
      _last_server_launch_tick = now;
      _first_ipc_fail_tick = now;
      _reconnect_retry = 0;
      std::wstring dir = _GetRootDir();
      // Never capture `this` or call _Reconnect() on a detached worker thread:
      // PipeChannel's pipe handle is thread-local (TLS) and `this` can be
      // released while the thread sleeps. Hold hLaunch briefly to debounce
      // sibling processes, and launch with /auto so a healthy or initializing
      // server is never disturbed.
      std::thread th([dir, hLaunch]() {
        std::wstring server_exe = dir + L"\\WeaselServer.exe";
        if (GetFileAttributesW(server_exe.c_str()) != INVALID_FILE_ATTRIBUTES) {
          ShellExecuteW(NULL, L"open", server_exe.c_str(), L"/auto",
                        dir.c_str(), SW_SHOWNORMAL);
        } else {
          ShellExecuteW(NULL, L"open", (dir + L"\\start_service.bat").c_str(),
                        NULL, dir.c_str(), SW_HIDE);
        }
        std::this_thread::sleep_for(std::chrono::seconds(5));
        CloseHandle(hLaunch);
      });
      th.detach();
      hLaunch = NULL;
    }
    if (hLaunch) {
      CloseHandle(hLaunch);
    }
    if (hMutex) {
      CloseHandle(hMutex);
    }
  }
  return false;
}
