#pragma once

#include <windows.h>
#include <shlobj.h>
#include <wrl/client.h>

#include <filesystem>

namespace weasel {

// Inspect only the known shortcut in the installing user's Startup folder.
// Never resolve or execute the shortcut, or modify the user's startup items.
inline bool HasOtherStartupServer(
    const std::filesystem::path& shortcut,
    const std::filesystem::path& installed_server) {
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
      !equal_path(target.filename(), current.filename()) ||
      !equal_path(target.parent_path().parent_path(),
                  current.parent_path().parent_path()))
    return false;

  const DWORD attributes = GetFileAttributesW(target.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES &&
         !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

// Caller initializes COM. Use this executable's path for the comparison, not
// the path of the installer or the 32-bit setup helper.
inline bool HasOtherUserStartupServer() {
  wchar_t startup[MAX_PATH] = {};
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr,
                              SHGFP_TYPE_CURRENT, startup)))
    return false;

  wchar_t server[MAX_PATH] = {};
  const DWORD length = GetModuleFileNameW(nullptr, server, _countof(server));
  if (!length || length >= _countof(server))
    return false;

  return HasOtherStartupServer(
      std::filesystem::path(startup) / L"WeaselServer.lnk",
      std::filesystem::path(server));
}

}  // namespace weasel
