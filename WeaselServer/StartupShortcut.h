#pragma once

#include <windows.h>
#include <winver.h>
#include <shlobj.h>
#include <wrl/client.h>

#include <filesystem>
#include <vector>
#include <cstdint>
#pragma comment(lib, "version.lib")

namespace weasel {

inline uint64_t ServerFileVersion(const std::filesystem::path& file) {
  DWORD ignored = 0;
  DWORD size = GetFileVersionInfoSizeW(file.c_str(), &ignored);
  if (!size)
    return 0;
  std::vector<BYTE> data(size);
  VS_FIXEDFILEINFO* info = nullptr;
  UINT length = 0;
  if (!GetFileVersionInfoW(file.c_str(), 0, size, data.data()) ||
      !VerQueryValueW(data.data(), L"\\", reinterpret_cast<void**>(&info),
                      &length) ||
      length < sizeof(*info) || info->dwSignature != VS_FFI_SIGNATURE)
    return 0;
  return (uint64_t(info->dwFileVersionMS) << 32) | info->dwFileVersionLS;
}

// Never resolve or execute a shortcut target. Only read sibling installations.
inline bool HasOtherStartupServer(
    const std::filesystem::path& shortcut,
    const std::filesystem::path& installed_server) {
  const auto attributes_link = GetFileAttributesW(shortcut.c_str());
  if (attributes_link == INVALID_FILE_ATTRIBUTES ||
      (attributes_link &
       (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
    return false;
  Microsoft::WRL::ComPtr<IShellLinkW> link;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(link.GetAddressOf()))))
    return false;

  Microsoft::WRL::ComPtr<IPersistFile> file;
  if (FAILED(link.As(&file)) || FAILED(file->Load(shortcut.c_str(), STGM_READ)))
    return false;

  wchar_t path[MAX_PATH] = {};
  wchar_t args[MAX_PATH] = {};
  if (link->GetPath(path, _countof(path), nullptr, SLGP_RAWPATH) != S_OK ||
      FAILED(link->GetArguments(args, _countof(args))) || args[0] != L'\0')
    return false;

  const auto target = std::filesystem::path(path).lexically_normal();
  const auto current = installed_server.lexically_normal();
  const auto equal_path = [](const auto& a, const auto& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) ==
           CSTR_EQUAL;
  };
  // Limit the check to sibling installations; do not probe unrelated targets.
  if (!target.is_absolute() || equal_path(target, current) ||
      target.parent_path().filename().wstring().find(L"weasel-") != 0 ||
      !equal_path(target.filename(), current.filename()) ||
      !equal_path(target.parent_path().parent_path(),
                  current.parent_path().parent_path()))
    return false;

  const DWORD attributes = GetFileAttributesW(target.c_str());
  if (attributes == INVALID_FILE_ATTRIBUTES ||
      (attributes &
       (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
      (GetFileAttributesW(target.parent_path().c_str()) &
       FILE_ATTRIBUTE_REPARSE_POINT))
    return false;
  const auto old = ServerFileVersion(target);
  return old && old < ServerFileVersion(current);
}

inline bool BackupStartupShortcut(const std::filesystem::path& shortcut,
                                  const std::filesystem::path& installed,
                                  const std::filesystem::path& backup) {
  // Recheck after the prompt. No overwrite, no cross-volume copy or deletion.
  return HasOtherStartupServer(shortcut, installed) &&
         MoveFileExW(shortcut.c_str(), backup.c_str(), 0) != FALSE;
}

// Caller initializes COM. Use the installed executable for comparison.
inline bool HandleUserStartupServer(bool backup) {
  wchar_t startup[MAX_PATH] = {};
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr,
                              SHGFP_TYPE_CURRENT, startup)))
    return false;

  wchar_t server[MAX_PATH] = {};
  const DWORD length = GetModuleFileNameW(nullptr, server, _countof(server));
  if (!length || length >= _countof(server))
    return false;

  const auto shortcut = std::filesystem::path(startup) / L"WeaselServer.lnk";
  if (!backup)
    return HasOtherStartupServer(shortcut, server);
  wchar_t local[MAX_PATH] = {};
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr,
                              SHGFP_TYPE_CURRENT, local)))
    return false;
  return BackupStartupShortcut(
      shortcut, server, std::filesystem::path(local) / L"WeaselServer.lnk.bak");
}

}  // namespace weasel
