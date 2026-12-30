// From a VS Developer Command Prompt:
//   cl /nologo /std:c++17 /EHsc test\TestWeaselStartupShortcut.cpp ^
//      ole32.lib shell32.lib uuid.lib
//   TestWeaselStartupShortcut.exe <new directory> <old server> <new server>
#include "../WeaselServer/StartupShortcut.h"

#include <fstream>
#include <iostream>
#include <tuple>

namespace fs = std::filesystem;

bool SaveLink(const fs::path& shortcut,
              const fs::path& target,
              const wchar_t* args) {
  Microsoft::WRL::ComPtr<IShellLinkW> link;
  Microsoft::WRL::ComPtr<IPersistFile> file;
  return SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr,
                                    CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(link.GetAddressOf()))) &&
         SUCCEEDED(link->SetPath(target.c_str())) &&
         SUCCEEDED(link->SetArguments(args)) && SUCCEEDED(link.As(&file)) &&
         SUCCEEDED(file->Save(shortcut.c_str(), TRUE));
}

bool Check(const fs::path& root, const fs::path& older, const fs::path& newer) {
  if (!fs::create_directory(root))
    return false;
  const auto current = root / L"Rime" / L"weasel-0.18.0" / L"WeaselServer.exe";
  const auto old = root / L"Rime" / L"weasel-0.17.4" / L"WeaselServer.exe";
  const auto outside = root / L"other" / L"weasel-0.17.4" / L"WeaselServer.exe";
  const auto other = old.parent_path() / L"other.exe";
  const auto missing = root / L"Rime" / L"weasel-0.16.3" / L"WeaselServer.exe";
  const auto same = root / L"Rime" / L"weasel-other" / L"WeaselServer.exe";
  for (const auto& f : {current, old, outside, other, same}) {
    fs::create_directories(f.parent_path());
    if (!fs::copy_file(f == current || f == same ? newer : older, f))
      return false;
  }

  const auto shortcut = root / L"WeaselServer.lnk";
  const auto check = [&](const char* label, bool expected) {
    const bool actual = weasel::HasOtherStartupServer(shortcut, current);
    std::cout << (actual == expected ? "PASS " : "FAIL ") << label << '\n';
    return actual == expected;
  };
  if (!check("missing shortcut", false))
    return false;
  for (const auto& test : {
           std::tuple{old, L"", true, "different live sibling installation"},
           std::tuple{current, L"", false, "current installation"},
           std::tuple{same, L"", false, "same version in a different folder"},
           std::tuple{other, L"", false, "unrelated executable"},
           std::tuple{old, L"/q", false, "shortcut with arguments"},
           std::tuple{outside, L"", false, "outside installation root"},
           std::tuple{missing, L"", false, "missing target"},
       }) {
    const auto& [target, args, expected, label] = test;
    if (!SaveLink(shortcut, target, args) || !check(label, expected))
      return false;
  }
  const auto backup = root / L"WeaselServer.lnk.bak";
  if (!SaveLink(shortcut, current, L"") ||
      weasel::HasOtherStartupServer(shortcut, old) ||
      weasel::BackupStartupShortcut(shortcut, current, backup))
    return false;
  if (!SaveLink(shortcut, old, L""))
    return false;
  const auto size = fs::file_size(shortcut);
  if (!weasel::BackupStartupShortcut(shortcut, current, backup) ||
      fs::exists(shortcut) || fs::file_size(backup) != size ||
      !SaveLink(shortcut, old, L"") ||
      weasel::BackupStartupShortcut(shortcut, current, backup) ||
      !fs::exists(shortcut) || fs::file_size(backup) != size)
    return false;
  std::cout << "PASS newer target, recheck, backup and collision\n";
  return true;
}

int wmain(int argc, wchar_t** argv) {
  if (argc != 4 || FAILED(CoInitialize(nullptr)))
    return 1;
  const bool passed = Check(argv[1], argv[2], argv[3]);
  CoUninitialize();
  return passed ? 0 : 1;
}
