#pragma once

#include <windows.h>
#include <string>

namespace weasel {

inline constexpr wchar_t kGameCompatibilityName[] = L"拼音输入法";
inline constexpr wchar_t kGameCompatibilityProfileKey[] =
    L"SOFTWARE\\Microsoft\\CTF\\TIP\\{A3F4CDED-B1E9-41EE-9CA6-7B4D0DE6CB0A}"
    L"\\LanguageProfile\\0x00000804\\{3D02CAB6-2B8E-4781-BA20-1C9267529467}";

inline bool ReadGameCompatibilityProfileName(std::wstring& name) {
  wchar_t value[256] = {};
  DWORD size = sizeof(value);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, kGameCompatibilityProfileKey,
                   L"Description", RRF_RT_REG_SZ, nullptr, value,
                   &size) != ERROR_SUCCESS ||
      !value[0]) {
    return false;
  }
  name = value;
  return true;
}

}  // namespace weasel
