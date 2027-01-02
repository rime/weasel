#pragma once
#include <atomic>
#include <filesystem>
#include <string>
#include <sstream>
#ifndef _WINDOWS_
#include <windows.h>
#endif
#include <wrl/client.h>
using namespace Microsoft::WRL;

namespace fs = std::filesystem;

inline int utf8towcslen(const char* utf8_str, int utf8_len) {
  return MultiByteToWideChar(CP_UTF8, 0, utf8_str, utf8_len, NULL, 0);
}

inline std::wstring getUsername() {
  DWORD len = 0;
  GetUserName(NULL, &len);

  if (len <= 0) {
    return L"";
  }

  wchar_t* username = new wchar_t[len + 1];

  GetUserName(username, &len);
  if (len <= 0) {
    delete[] username;
    return L"";
  }
  auto res = std::wstring(username);
  delete[] username;
  return res;
}

// data directories
std::filesystem::path WeaselSharedDataPath();
std::filesystem::path WeaselUserDataPath();
inline fs::path WeaselLogPath() {
  WCHAR _path[MAX_PATH] = {0};
  // default location
  ExpandEnvironmentStringsW(L"%TEMP%\\rime.weasel", _path, _countof(_path));
  fs::path path = fs::path(_path);
  if (!fs::exists(path)) {
    fs::create_directories(path);
  }
  return path;
}

inline BOOL IsUserDarkMode() {
  constexpr const LPCWSTR key =
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
  constexpr const LPCWSTR value = L"AppsUseLightTheme";

  DWORD type;
  DWORD data;
  DWORD size = sizeof(DWORD);
  LSTATUS st = RegGetValue(HKEY_CURRENT_USER, key, value, RRF_RT_REG_DWORD,
                           &type, &data, &size);

  if (st == ERROR_SUCCESS && type == REG_DWORD)
    return data == 0;
  return false;
}

inline std::wstring string_to_wstring(const std::string& str,
                                      int code_page = CP_ACP) {
  // support CP_ACP and CP_UTF8 only
  if (code_page != 0 && code_page != CP_UTF8)
    return L"";
  // calc len
  int len =
      MultiByteToWideChar(code_page, 0, str.c_str(), (int)str.size(), NULL, 0);
  if (len <= 0)
    return L"";
  std::wstring res;
  TCHAR* buffer = new TCHAR[len + 1];
  MultiByteToWideChar(code_page, 0, str.c_str(), (int)str.size(), buffer, len);
  buffer[len] = '\0';
  res.append(buffer);
  delete[] buffer;
  return res;
}

inline std::string wstring_to_string(const std::wstring& wstr,
                                     int code_page = CP_ACP) {
  // support CP_ACP and CP_UTF8 only
  if (code_page != 0 && code_page != CP_UTF8)
    return "";
  int len = WideCharToMultiByte(code_page, 0, wstr.c_str(), (int)wstr.size(),
                                NULL, 0, NULL, NULL);
  if (len <= 0)
    return "";
  std::string res;
  char* buffer = new char[len + 1];
  WideCharToMultiByte(code_page, 0, wstr.c_str(), (int)wstr.size(), buffer, len,
                      NULL, NULL);
  buffer[len] = '\0';
  res.append(buffer);
  delete[] buffer;
  return res;
}

inline BOOL is_wow64() {
  DWORD errorCode;
  if (GetSystemWow64DirectoryW(NULL, 0) == 0)
    if ((errorCode = GetLastError()) == ERROR_CALL_NOT_IMPLEMENTED)
      return FALSE;
    else
      ExitProcess((UINT)errorCode);
  else
    return TRUE;
}

template <typename CharT>
struct EscapeChar {
  static const CharT escape;
  static const CharT linefeed;
  static const CharT tab;
  static const CharT linefeed_escape;
  static const CharT tab_escape;
};

template <>
const char EscapeChar<char>::escape = '\\';
template <>
const char EscapeChar<char>::linefeed = '\n';
template <>
const char EscapeChar<char>::tab = '\t';
template <>
const char EscapeChar<char>::linefeed_escape = 'n';
template <>
const char EscapeChar<char>::tab_escape = 't';

template <>
const wchar_t EscapeChar<wchar_t>::escape = L'\\';
template <>
const wchar_t EscapeChar<wchar_t>::linefeed = L'\n';
template <>
const wchar_t EscapeChar<wchar_t>::tab = L'\t';
template <>
const wchar_t EscapeChar<wchar_t>::linefeed_escape = L'n';
template <>
const wchar_t EscapeChar<wchar_t>::tab_escape = L't';

template <typename CharT>
inline std::basic_string<CharT> escape_string(
    const std::basic_string<CharT>& input) {
  using Esc = EscapeChar<CharT>;
  std::basic_stringstream<CharT> res;
  for (auto p = input.begin(); p != input.end(); ++p) {
    if (*p == Esc::escape) {
      res << Esc::escape << Esc::escape;
    } else if (*p == Esc::linefeed) {
      res << Esc::escape << Esc::linefeed_escape;
    } else if (*p == Esc::tab) {
      res << Esc::escape << Esc::tab_escape;
    } else {
      res << *p;
    }
  }
  return res.str();
}

template <typename CharT>
inline std::basic_string<CharT> unescape_string(
    const std::basic_string<CharT>& input) {
  using Esc = EscapeChar<CharT>;
  std::basic_stringstream<CharT> res;
  for (auto p = input.begin(); p != input.end(); ++p) {
    if (*p == Esc::escape) {
      if (++p == input.end()) {
        break;
      } else if (*p == Esc::linefeed_escape) {
        res << Esc::linefeed;
      } else if (*p == Esc::tab_escape) {
        res << Esc::tab;
      } else {  // \a => a
        res << *p;
      }
    } else {
      res << *p;
    }
  }
  return res.str();
}

// resource
std::string GetCustomResource(const char* name, const char* type);

inline std::wstring get_weasel_ime_name() {
  LANGID langId = GetUserDefaultUILanguage();

  if (langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL) ||
      langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED) ||
      langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_HONGKONG) ||
      langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SINGAPORE) ||
      langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_MACAU)) {
    return L"小狼毫";
  } else {
    return L"Weasel";
  }
}

inline LONG RegGetStringValue(HKEY key,
                              LPCWSTR lpSubKey,
                              LPCWSTR lpValue,
                              std::wstring& value) {
  TCHAR szValue[MAX_PATH];
  DWORD dwBufLen = MAX_PATH;

  LONG lRes = RegGetValue(key, lpSubKey, lpValue, RRF_RT_REG_SZ, NULL, szValue,
                          &dwBufLen);
  if (lRes == ERROR_SUCCESS) {
    value = std::wstring(szValue);
  }
  return lRes;
}

inline LANGID get_language_id() {
  std::wstring lang{};
  if (RegGetStringValue(HKEY_CURRENT_USER, L"Software\\Rime\\Weasel",
                        L"Language", lang) == ERROR_SUCCESS) {
    if (lang == L"chs")
      return MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED);
    else if (lang == L"cht")
      return MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL);
    else if (lang == L"eng")
      return MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
  }
  LANGID langId = GetUserDefaultUILanguage();
  if (langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED) ||
      langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SINGAPORE)) {
    langId = MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED);
  } else if (langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL) ||
             langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_HONGKONG) ||
             langId == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_MACAU)) {
    langId = MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL);
  } else {
    langId = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
  }
  return langId;
}

#define wtou8(x) wstring_to_string(x, CP_UTF8)
#define wtoacp(x) wstring_to_string(x, CP_ACP)
#define u8tow(x) string_to_wstring(x, CP_UTF8)
#define acptow(x) string_to_wstring(x, CP_ACP)
#define u8toacp(x) wtoacp(u8tow(x))

inline std::atomic<int>& WeaselLogLevelStorage() {
  static std::atomic<int> level{0};
  return level;
}

inline int GetWeaselLogLevel() {
  return WeaselLogLevelStorage().load(std::memory_order_relaxed);
}

inline void SetWeaselLogLevel(int level) {
  WeaselLogLevelStorage().store(level < 0 ? 0 : level,
                                std::memory_order_relaxed);
}

inline void LoadWeaselLogLevelFromRegistry() {
  constexpr const LPCWSTR key = L"Software\\Rime\\Weasel";
  constexpr const LPCWSTR value = L"LogLevel";
  DWORD type = 0;
  DWORD data = 0;
  DWORD size = sizeof(data);
  const LSTATUS status = RegGetValue(HKEY_CURRENT_USER, key, value,
                                     RRF_RT_REG_DWORD, &type, &data, &size);
  if (status == ERROR_SUCCESS && type == REG_DWORD)
    SetWeaselLogLevel(static_cast<int>(data));
  else
    SetWeaselLogLevel(0);
}

inline bool IsWeaselLogEnabled() {
  return GetWeaselLogLevel() > 0;
}

inline std::string current_time();

class DebugStream {
 public:
  DebugStream() : enabled_(IsWeaselLogEnabled()) {}
  DebugStream(const char* file, int line) : enabled_(IsWeaselLogEnabled()) {
    if (enabled_)
      *this << "[" << current_time() << " " << file << ":" << line << "] ";
  }
  ~DebugStream() {
    if (enabled_)
      OutputDebugString(ss.str().c_str());
  }

  template <typename T>
  DebugStream& operator<<(const T& value) {
    if (enabled_)
      ss << value;
    return *this;
  }
  DebugStream& operator<<(const char* value) {
    if (enabled_ && value) {
      std::wstring wvalue(u8tow(value));  // utf-8
      ss << wvalue;
    }
    return *this;
  }
  DebugStream& operator<<(const std::string& value) {
    if (!enabled_)
      return *this;
    std::wstring wvalue(acptow(value));  // utf-8
    ss << wvalue;
    return *this;
  }

 private:
  bool enabled_;
  std::wstringstream ss;
};
inline std::string current_time() {
  using namespace std::chrono;
  auto now = system_clock::now();
  auto time_point = system_clock::to_time_t(now);
  auto ns = duration_cast<microseconds>(now.time_since_epoch());
  std::tm tm;
  localtime_s(&tm, &time_point);
  std::ostringstream oss;
  oss << std::put_time(&tm, "%Y%m%d %H:%M:%S");
  oss << "." << std::setw(6) << std::setfill('0') << ns.count() % 1000000;
  return oss.str();
}

#define DEBUG DebugStream(__FILE__, __LINE__)

#define LOG(x) DEBUG << #x << ": "
#define DLOG(x) LOG(x)

using wstring = std::wstring;
using string = std::string;
template <typename T>
using vector = std::vector<T>;

inline string HRESULTToString(HRESULT hr) {
  if (SUCCEEDED(hr))
    return "Success";
  char buffer[512];
  DWORD dwFlags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
  DWORD dwSize =
      FormatMessageA(dwFlags, nullptr, hr, 0, buffer, sizeof(buffer), nullptr);
  if (dwSize == 0)
    return "Unknown HRESULT error";
  return string(buffer);
}

struct ComException {
  HRESULT result;
  ComException(HRESULT const value) : result(value) {}
};

#define HR(result) HR_Impl(result, __FILE__, __LINE__)

inline void HR_Impl(HRESULT const result, const char* file, int line) {
  if (S_OK != result) {
    DebugStream() << "[" << current_time() << " " << file << ":" << line << "] "
                  << HRESULTToString(result);
    throw ComException(result);
  }
}

namespace weasel {

using DpiAwarenessContext = void*;
constexpr int kDpiAwarenessPerMonitorAware = 2;

inline DpiAwarenessContext PerMonitorAwareContext() {
  return reinterpret_cast<DpiAwarenessContext>(static_cast<INT_PTR>(-3));
}

inline DpiAwarenessContext PerMonitorAwareV2Context() {
  return reinterpret_cast<DpiAwarenessContext>(static_cast<INT_PTR>(-4));
}

struct User32DpiApi {
  using SetThreadDpiAwarenessContextFunc =
      DpiAwarenessContext(WINAPI*)(DpiAwarenessContext);
  using GetThreadDpiAwarenessContextFunc = DpiAwarenessContext(WINAPI*)();
  using GetAwarenessFromDpiAwarenessContextFunc =
      int(WINAPI*)(DpiAwarenessContext);
  using GetDpiForWindowFunc = UINT(WINAPI*)(HWND);
  using LogicalToPhysicalPointForPerMonitorDpiFunc = BOOL(WINAPI*)(HWND,
                                                                   LPPOINT);

  SetThreadDpiAwarenessContextFunc set_thread_dpi_awareness_context;
  GetThreadDpiAwarenessContextFunc get_thread_dpi_awareness_context;
  GetAwarenessFromDpiAwarenessContextFunc
      get_awareness_from_dpi_awareness_context;
  GetDpiForWindowFunc get_dpi_for_window;
  LogicalToPhysicalPointForPerMonitorDpiFunc
      logical_to_physical_point_for_per_monitor_dpi;
};

inline BOOL WINAPI InitUser32DpiApi(PINIT_ONCE, PVOID param, PVOID*) {
  using Api = User32DpiApi;
  auto* api = static_cast<Api*>(param);
  HMODULE user32 = GetModuleHandleW(L"user32.dll");
  if (!user32)
    return FALSE;
  api->set_thread_dpi_awareness_context =
      reinterpret_cast<Api::SetThreadDpiAwarenessContextFunc>(
          GetProcAddress(user32, "SetThreadDpiAwarenessContext"));
  api->get_thread_dpi_awareness_context =
      reinterpret_cast<Api::GetThreadDpiAwarenessContextFunc>(
          GetProcAddress(user32, "GetThreadDpiAwarenessContext"));
  api->get_awareness_from_dpi_awareness_context =
      reinterpret_cast<Api::GetAwarenessFromDpiAwarenessContextFunc>(
          GetProcAddress(user32, "GetAwarenessFromDpiAwarenessContext"));
  api->get_dpi_for_window = reinterpret_cast<Api::GetDpiForWindowFunc>(
      GetProcAddress(user32, "GetDpiForWindow"));
  api->logical_to_physical_point_for_per_monitor_dpi =
      reinterpret_cast<Api::LogicalToPhysicalPointForPerMonitorDpiFunc>(
          GetProcAddress(user32, "LogicalToPhysicalPointForPerMonitorDPI"));
  return TRUE;
}

inline const User32DpiApi& GetUser32DpiApi() {
  static INIT_ONCE init_once = INIT_ONCE_STATIC_INIT;
  static User32DpiApi api = {};
  InitOnceExecuteOnce(&init_once, InitUser32DpiApi, &api, nullptr);
  return api;
}

class ThreadDpiAwarenessScope {
 public:
  ThreadDpiAwarenessScope() {
    const auto& api = GetUser32DpiApi();
    if (!api.set_thread_dpi_awareness_context)
      return;
    old_context_ =
        api.set_thread_dpi_awareness_context(PerMonitorAwareV2Context());
    if (!old_context_) {
      old_context_ =
          api.set_thread_dpi_awareness_context(PerMonitorAwareContext());
    }
    if (old_context_)
      setter_ = api.set_thread_dpi_awareness_context;
  }

  ~ThreadDpiAwarenessScope() {
    if (setter_ && old_context_) {
      setter_(old_context_);
    }
  }

  ThreadDpiAwarenessScope(const ThreadDpiAwarenessScope&) = delete;
  ThreadDpiAwarenessScope& operator=(const ThreadDpiAwarenessScope&) = delete;

  bool active() const { return setter_ != nullptr; }

 private:
  DpiAwarenessContext old_context_ = nullptr;
  User32DpiApi::SetThreadDpiAwarenessContextFunc setter_ = nullptr;
};

inline bool IsCurrentThreadPerMonitorDpiAware() {
  const auto& api = GetUser32DpiApi();
  if (!api.get_thread_dpi_awareness_context ||
      !api.get_awareness_from_dpi_awareness_context) {
    return false;
  }
  const int awareness = api.get_awareness_from_dpi_awareness_context(
      api.get_thread_dpi_awareness_context());
  return awareness == kDpiAwarenessPerMonitorAware;
}

}  // namespace weasel
