#include "stdafx.h"
#include "SwitcherSettingsDialog.h"
#include "Configurator.h"
#include <algorithm>
#include <set>
#include <rime_levers_api.h>
#include <WeaselGameCompatibility.h>
#include <WeaselUtility.h>
#include "WeaselDeployer.h"

SwitcherSettingsDialog::SwitcherSettingsDialog(RimeSwitcherSettings* settings)
    : settings_(settings), loaded_(false), modified_(false) {
  api_ = (RimeLeversApi*)rime_get_api()->find_module("levers")->get_api();
}

SwitcherSettingsDialog::~SwitcherSettingsDialog() {}

void SwitcherSettingsDialog::Populate() {
  if (!settings_)
    return;
  RimeSchemaList available = {0};
  api_->get_available_schema_list(settings_, &available);
  RimeSchemaList selected = {0};
  api_->get_selected_schema_list(settings_, &selected);
  schema_list_.DeleteAllItems();
  size_t k = 0;
  std::set<RimeSchemaInfo*> recruited;
  for (size_t i = 0; i < selected.size; ++i) {
    const char* schema_id = selected.list[i].schema_id;
    for (size_t j = 0; j < available.size; ++j) {
      RimeSchemaListItem& item(available.list[j]);
      RimeSchemaInfo* info = (RimeSchemaInfo*)item.reserved;
      if (!strcmp(item.schema_id, schema_id) &&
          recruited.find(info) == recruited.end()) {
        recruited.insert(info);
        std::wstring itemwstr = u8tow(item.name);
        schema_list_.AddItem(k, 0, itemwstr.c_str());
        schema_list_.SetItemData(k, (DWORD_PTR)info);
        schema_list_.SetCheckState(k, TRUE);
        ++k;
        break;
      }
    }
  }
  for (size_t i = 0; i < available.size; ++i) {
    RimeSchemaListItem& item(available.list[i]);
    RimeSchemaInfo* info = (RimeSchemaInfo*)item.reserved;
    if (recruited.find(info) == recruited.end()) {
      recruited.insert(info);
      std::wstring itemwstr = u8tow(item.name);
      schema_list_.AddItem(k, 0, itemwstr.c_str());
      schema_list_.SetItemData(k, (DWORD_PTR)info);
      ++k;
    }
  }
  auto hotkeys_str = api_->get_hotkeys(settings_);
  if (hotkeys_str) {
    std::wstring txt = u8tow(hotkeys_str);
    hotkeys_.SetWindowTextW(txt.c_str());
  }
  loaded_ = true;
  modified_ = false;
}

void SwitcherSettingsDialog::ShowDetails(RimeSchemaInfo* info) {
  if (!info)
    return;
  std::string details;
  if (const char* name = api_->get_schema_name(info)) {
    details += name;
  }
  if (const char* author = api_->get_schema_author(info)) {
    (details += "\n\n") += author;
  }
  if (const char* description = api_->get_schema_description(info)) {
    (details += "\n\n") += description;
  }
  std::wstring txt = u8tow(details.c_str());
  description_.SetWindowTextW(txt.c_str());
}

LRESULT SwitcherSettingsDialog::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&) {
  schema_list_.SubclassWindow(GetDlgItem(IDC_SCHEMA_LIST));
  schema_list_.SetExtendedListViewStyle(LVS_EX_FULLROWSELECT,
                                        LVS_EX_FULLROWSELECT);

  CString schema_name;
  schema_name.LoadStringW(IDS_STR_SCHEMA_NAME);
  schema_list_.AddColumn(schema_name, 0);
  CRect rc;
  schema_list_.GetClientRect(&rc);
  schema_list_.SetColumnWidth(0, rc.Width() - 20);

  description_.Attach(GetDlgItem(IDC_SCHEMA_DESCRIPTION));

  hotkeys_.Attach(GetDlgItem(IDC_HOTKEYS));
  hotkeys_.EnableWindow(FALSE);

  get_schemata_.Attach(GetDlgItem(IDC_GET_SCHEMATA));
  get_schemata_.EnableWindow(TRUE);

  if (game_compatibility_tooltip_.Create(m_hWnd, nullptr, nullptr,
                                         TTS_ALWAYSTIP | TTS_NOPREFIX)) {
    CToolInfo tool(TTF_SUBCLASS, GetDlgItem(IDC_GAME_COMPATIBILITY), 0, nullptr,
                   MAKEINTRESOURCEW(IDS_STR_GAME_COMPAT_TOOLTIP));
    game_compatibility_tooltip_.SetMaxTipWidth(380);
    game_compatibility_tooltip_.AddTool(&tool);
  }

  Populate();
  InitCtrlRects();

  CenterWindow();
  BringWindowToTop();
  return TRUE;
}

LRESULT SwitcherSettingsDialog::OnClose(UINT, WPARAM, LPARAM, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnGetSchemata(WORD, WORD, HWND hWndCtl, BOOL&) {
  HKEY hKey;
  std::wstring hPath;
  if (is_wow64())
    hPath = _T("Software\\WOW6432Node\\Rime\\Weasel");
  else
    hPath = _T("Software\\Rime\\Weasel");
  LSTATUS ret = RegOpenKey(HKEY_LOCAL_MACHINE, hPath.c_str(), &hKey);
  if (ret == ERROR_SUCCESS) {
    WCHAR value[MAX_PATH];
    DWORD len = sizeof(value);
    DWORD type = 0;
    DWORD data = 0;
    ret =
        RegQueryValueExW(hKey, L"WeaselRoot", NULL, &type, (LPBYTE)value, &len);
    if (ret == ERROR_SUCCESS && type == REG_SZ) {
      WCHAR parameters[MAX_PATH + 37];
      wcscpy_s<_countof(parameters)>(
          parameters,
          (std::wstring(L"/k \"") + value + L"\\rime-install.bat\"").c_str());
      SHELLEXECUTEINFOW cmd = {sizeof(SHELLEXECUTEINFO),
                               SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC,
                               hWndCtl,
                               L"open",
                               L"cmd",
                               parameters,
                               NULL,
                               SW_SHOW,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL,
                               NULL};
      ShellExecuteExW(&cmd);
      WaitForSingleObject(cmd.hProcess, INFINITE);
      CloseHandle(cmd.hProcess);
      api_->load_settings(reinterpret_cast<RimeCustomSettings*>(settings_));
      Populate();
    }
  }
  RegCloseKey(hKey);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnGameCompatibility(WORD, WORD, HWND, BOOL&) {
  CString title, explanation, error;
  title.LoadStringW(IDS_STR_GAME_COMPATIBILITY);
  explanation.LoadStringW(IDS_STR_GAME_COMPAT_RULE);
  error.LoadStringW(IDS_STR_GAME_COMPAT_FAILED);

  for (;;) {
    std::wstring profile_name;
    if (!weasel::ReadGameCompatibilityProfileName(profile_name)) {
      CString unavailable;
      unavailable.LoadStringW(IDS_STR_GAME_COMPAT_UNAVAILABLE);
      MessageBoxW(unavailable, title, MB_OK | MB_ICONINFORMATION);
      return 0;
    }

    const bool enabled = profile_name == weasel::kGameCompatibilityName;
    CString status_format, status, action;
    status_format.LoadStringW(enabled ? IDS_STR_GAME_COMPAT_ENABLED
                                      : IDS_STR_GAME_COMPAT_DISABLED);
    status.Format(status_format, profile_name.c_str());
    action.LoadStringW(enabled ? IDS_STR_GAME_COMPAT_DISABLE
                               : IDS_STR_GAME_COMPAT_ENABLE);
    const TASKDIALOG_BUTTON change_button = {IDOK, action};
    TASKDIALOGCONFIG dialog = {sizeof(dialog)};
    dialog.hwndParent = m_hWnd;
    dialog.dwFlags =
        TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    dialog.pszWindowTitle = title;
    dialog.pszMainInstruction = status;
    dialog.pszContent = explanation;
    dialog.cButtons = 1;
    dialog.pButtons = &change_button;
    dialog.nDefaultButton = IDCLOSE;
    int button = IDCLOSE;
    if (FAILED(TaskDialogIndirect(&dialog, &button, nullptr, nullptr)) ||
        button != IDOK) {
      return 0;
    }

    wchar_t module_path[MAX_PATH];
    const DWORD path_length =
        GetModuleFileNameW(nullptr, module_path, _countof(module_path));
    if (!path_length || path_length >= _countof(module_path)) {
      MessageBoxW(error, title, MB_OK | MB_ICONERROR);
      return 0;
    }
    const auto setup_path =
        std::filesystem::path(module_path).parent_path() / L"WeaselSetup.exe";
    SHELLEXECUTEINFOW request = {sizeof(request)};
    request.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    request.hwnd = m_hWnd;
    request.lpVerb = L"runas";
    request.lpFile = setup_path.c_str();
    request.lpParameters = enabled ? L"/disable-game-compatibility"
                                   : L"/enable-game-compatibility";
    request.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&request)) {
      if (GetLastError() != ERROR_CANCELLED)
        MessageBoxW(error, title, MB_OK | MB_ICONERROR);
      continue;
    }
    DWORD exit_code = ERROR_GEN_FAILURE;
    if (request.hProcess) {
      if (WaitForSingleObject(request.hProcess, INFINITE) == WAIT_OBJECT_0)
        GetExitCodeProcess(request.hProcess, &exit_code);
      CloseHandle(request.hProcess);
    }
    std::wstring updated_name;
    if (exit_code != ERROR_SUCCESS ||
        !weasel::ReadGameCompatibilityProfileName(updated_name) ||
        (updated_name == weasel::kGameCompatibilityName) == enabled) {
      MessageBoxW(error, title, MB_OK | MB_ICONERROR);
    }
  }
}

LRESULT SwitcherSettingsDialog::OnOK(WORD, WORD code, HWND, BOOL&) {
  if (modified_ && settings_ && schema_list_.GetItemCount() != 0) {
    const char** selection = new const char*[schema_list_.GetItemCount()];
    int count = 0;
    for (int i = 0; i < schema_list_.GetItemCount(); ++i) {
      if (!schema_list_.GetCheckState(i))
        continue;
      RimeSchemaInfo* info = (RimeSchemaInfo*)(schema_list_.GetItemData(i));
      if (info) {
        selection[count++] = api_->get_schema_id(info);
      }
    }
    if (count == 0) {
      // MessageBox(_T("至少要選用一項吧。"), _T("小狼毫不是這般用法"), MB_OK |
      // MB_ICONEXCLAMATION);
      MSG_BY_IDS(IDS_STR_ERR_AT_LEAST_ONE_SEL, IDS_STR_NOT_REGULAR,
                 MB_OK | MB_ICONEXCLAMATION);
      delete selection;
      return 0;
    }
    api_->select_schemas(settings_, selection, count);
    delete selection;
  }
  EndDialog(code);
  return 0;
}

LRESULT SwitcherSettingsDialog::OnSchemaListItemChanged(int, LPNMHDR p, BOOL&) {
  LPNMLISTVIEW lv = reinterpret_cast<LPNMLISTVIEW>(p);
  if (!loaded_ || !lv || lv->iItem < 0 ||
      lv->iItem >= schema_list_.GetItemCount())
    return 0;
  if ((lv->uNewState & LVIS_STATEIMAGEMASK) !=
      (lv->uOldState & LVIS_STATEIMAGEMASK)) {
    modified_ = true;
  } else if ((lv->uNewState & LVIS_SELECTED) &&
             !(lv->uOldState & LVIS_SELECTED)) {
    ShowDetails((RimeSchemaInfo*)(schema_list_.GetItemData(lv->iItem)));
  }
  return 0;
}
