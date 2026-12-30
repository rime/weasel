#pragma once
#include <windows.h>
#include <winver.h>
#include <cstdint>
#include <filesystem>
#include <vector>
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

}  // namespace weasel
