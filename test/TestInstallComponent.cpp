// Use a new disposable directory. No system DLL, registry or reboot operation.
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
// Exercise real renames, but never enqueue a machine-wide reboot deletion.
static BOOL WINAPI TestMove(LPCWSTR from, LPCWSTR to, DWORD flags) {
  if (flags == MOVEFILE_DELAY_UNTIL_REBOOT)
    return TRUE;
  return MoveFileExW(from, to, flags);
}
#define MoveFileExW TestMove
#include "../WeaselSetup/InstallComponent.h"
#undef MoveFileExW
namespace fs = std::filesystem;
void Require(bool value, const char* name) {
  if (!value)
    throw std::runtime_error(name);
  std::cout << "PASS " << name << '\n';
}
int wmain(int argc, wchar_t** argv) {
  if (argc != 2 || !fs::create_directory(argv[1]))
    return 1;
  const fs::path root(argv[1]);
  const auto a = root / L"old.dll", b = root / L"new.dll",
             target = root / L"installed.dll";
  const auto install = [&](const fs::path& src) {
    return weasel::InstallComponent(src.wstring(), target.wstring());
  };
  const auto same = [&](const fs::path& src) {
    return weasel::SameComponent(src.wstring(), target.wstring());
  };
  std::ofstream(a, std::ios::binary) << std::string(16384, 'a') << 'a';
  std::ofstream(b, std::ios::binary) << std::string(16384, 'a') << 'b';
  Require(install(a) && same(a) && !same(b), "new installation and final byte");
  Require(!install(root / L"missing.dll") && same(a), "missing source");
  std::ofstream(root / L"empty.dll");
  Require(!install(root / L"empty.dll") && same(a), "empty source");
  HANDLE lock = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ,
                            nullptr, OPEN_EXISTING, 0, nullptr);
  Require(lock != INVALID_HANDLE_VALUE && install(a) && !install(b) && same(a),
          "locked destination unchanged");
  CloseHandle(lock);
  std::ofstream(root / L"installed.dll.old.0") << "keep";
  Require(install(b) && same(b) &&
              fs::file_size(root / L"installed.dll.old.0") == 4,
          "upgrade respects previous backup");
  Require(install(b) && same(b), "idempotent reinstall");
  const auto extra = root / L"second.dll";
  {
    weasel::ComponentBatch batch;
    Require(batch.Install(a, target) && same(a), "first replacement staged");
    Require(batch.Install(b, extra), "new component staged");
    Require(!batch.Install(root / L"missing.dll", root / L"third.dll"),
            "later component fails");
  }
  Require(same(b) && !fs::exists(extra),
          "batch rollback restores old and removes new");
  {
    // Map a copy of this test image without executing its entry point.
    weasel::ComponentBatch batch;
    wchar_t image[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, image, MAX_PATH);
    Require(n && n < MAX_PATH && batch.Install(image, target),
            "stage PE image");
    HMODULE mapped = LoadLibraryExW(fs::absolute(target).c_str(), nullptr,
                                    DONT_RESOLVE_DLL_REFERENCES);
    Require(mapped && batch.Rollback() && same(b), "rollback mapped image");
    FreeLibrary(mapped);
  }
  {
    weasel::ComponentBatch batch;
    Require(batch.Install(a, target), "stage before registration failure");
    HANDLE held = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ,
                              nullptr, OPEN_EXISTING, 0, nullptr);
    Require(held != INVALID_HANDLE_VALUE && !batch.Rollback() && same(a) &&
                weasel::SameComponent(b, root / L"installed.dll.old.1"),
            "blocked rollback retains original backup");
    CloseHandle(held);
  }
  Require(install(b) && same(b), "retry after rollback obstruction");
  for (int i = 1; i < 10; ++i)
    std::ofstream(root / (L"installed.dll.old." + std::to_wstring(i)))
        << "keep";
  Require(!install(a) && same(b), "all backup slots occupied");
  return 0;
}
