#pragma once
#include <windows.h>
#include <string>
#include <cstring>
#include <vector>

namespace weasel {
inline bool SameComponent(const std::wstring& source,
                          const std::wstring& target) {
  const auto open = [](const std::wstring& name) {
    return CreateFileW(name.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                       OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  };
  HANDLE a = open(source);
  if (a == INVALID_HANDLE_VALUE)
    return false;
  HANDLE b = open(target);
  bool match = false;
  if (b != INVALID_HANDLE_VALUE) {
    char left[8192], right[8192];
    DWORD n = 0, m = 0;
    bool nonempty = false;
    while (ReadFile(a, left, sizeof(left), &n, nullptr) &&
           ReadFile(b, right, sizeof(right), &m, nullptr) && n == m &&
           std::memcmp(left, right, n) == 0) {
      if (!n) {
        match = nonempty;
        break;
      }
      nonempty = true;
    }
    CloseHandle(b);
  }
  CloseHandle(a);
  return match;
}

// Keep backups until every component in the current filesystem view has
// registered. Roll back in reverse order, before restoring WOW64 redirection.
class ComponentBatch {
 public:
  ComponentBatch() = default;
  ComponentBatch(const ComponentBatch&) = delete;
  ComponentBatch& operator=(const ComponentBatch&) = delete;
  ~ComponentBatch() { Rollback(); }

  bool Install(const std::wstring& source, const std::wstring& target) {
    const auto attrs = GetFileAttributesW(target.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES &&
        GetLastError() != ERROR_FILE_NOT_FOUND)
      return false;
    if (attrs != INVALID_FILE_ATTRIBUTES &&
        (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
      return false;
    if (SameComponent(source, target))
      return true;
    const auto staged =
        target + L".new." + std::to_wstring(GetCurrentProcessId());
    if (!CopyFileW(source.c_str(), staged.c_str(), TRUE))
      return false;
    if (!SameComponent(source, staged)) {
      DeleteFileW(staged.c_str());
      return false;
    }
    changes_.push_back(
        {target,
         {},
         target + L".rollback." + std::to_wstring(GetCurrentProcessId())});
    auto& old = changes_.back().backup;
    if (attrs != INVALID_FILE_ATTRIBUTES) {
      for (int i = 0; i < 10; ++i) {
        auto path = target + L".old." + std::to_wstring(i);
        if (MoveFileW(target.c_str(), path.c_str())) {
          old.swap(path);
          break;
        }
      }
      if (old.empty()) {
        changes_.pop_back();
        DeleteFileW(staged.c_str());
        return false;
      }
    }
    if (!MoveFileW(staged.c_str(), target.c_str())) {
      if (!old.empty() && !MoveFileW(old.c_str(), target.c_str()))
        OutputDebugStringW(L"Weasel: original DLL retained in backup\n");
      changes_.pop_back();
      DeleteFileW(staged.c_str());
      return false;
    }
    return SameComponent(source, target);
  }

  bool Rollback() {
    bool ok = true;
    while (!changes_.empty()) {
      const auto& c = changes_.back();
      bool restored = c.backup.empty()
                          ? DeleteFileW(c.target.c_str())
                          : MoveFileExW(c.backup.c_str(), c.target.c_str(),
                                        MOVEFILE_REPLACE_EXISTING);
      // A host may have loaded the replacement already. Windows can allow
      // renaming a mapped DLL while refusing to overwrite or delete it.
      if (!restored && MoveFileW(c.target.c_str(), c.displaced.c_str())) {
        restored =
            c.backup.empty() || MoveFileW(c.backup.c_str(), c.target.c_str());
        if (!restored)
          MoveFileW(c.displaced.c_str(), c.target.c_str());
        else
          Discard(c.displaced);
      }
      if (!restored) {
        OutputDebugStringW(L"Weasel: DLL rollback incomplete\n");
        ok = false;
      }
      changes_.pop_back();
    }
    return ok;
  }

  void Commit() {
    for (const auto& c : changes_) {
      if (!c.backup.empty())
        Discard(c.backup);
    }
    changes_.clear();
  }

 private:
  static void Discard(const std::wstring& path) {
    if (!DeleteFileW(path.c_str()) &&
        !MoveFileExW(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
      OutputDebugStringW(L"Weasel: DLL cleanup deferred to manual repair\n");
  }
  struct Change {
    std::wstring target, backup, displaced;
  };
  std::vector<Change> changes_;
};

inline bool InstallComponent(const std::wstring& source,
                             const std::wstring& target) {
  ComponentBatch batch;
  if (!batch.Install(source, target))
    return false;
  batch.Commit();
  return true;
}
}  // namespace weasel
