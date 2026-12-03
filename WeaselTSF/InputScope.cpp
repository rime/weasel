#include "stdafx.h"
#include "EditSession.h"
#include "WeaselTSF.h"
// InputScope.h only declares GUID_PROP_INPUTSCOPE; no import library defines
// it. Included last so that initguid.h affects no other header.
#include <initguid.h>
#include <InputScope.h>

namespace {

DWORD ReadInputPrivacy(ITfContext* pContext, TfEditCookie ec) {
  com_ptr<ITfReadOnlyProperty> pProperty;
  if (FAILED(pContext->GetAppProperty(GUID_PROP_INPUTSCOPE, &pProperty)) ||
      !pProperty)
    return 0;

  com_ptr<ITfRange> pRange;
  TF_SELECTION sel;
  ULONG fetched = 0;
  if (SUCCEEDED(pContext->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel,
                                       &fetched)) &&
      fetched == 1) {
    pRange.Attach(sel.range);
  } else if (FAILED(pContext->GetStart(ec, &pRange))) {
    return 0;
  }

  DWORD privacy = 0;
  VARIANT var;
  VariantInit(&var);
  if (SUCCEEDED(pProperty->GetValue(ec, pRange, &var)) &&
      var.vt == VT_UNKNOWN && var.punkVal) {
    com_ptr<ITfInputScope> pInputScope;
    if (SUCCEEDED(var.punkVal->QueryInterface(IID_PPV_ARGS(&pInputScope)))) {
      InputScope* scopes = nullptr;
      UINT count = 0;
      if (SUCCEEDED(pInputScope->GetInputScopes(&scopes, &count)) && scopes) {
        for (UINT i = 0; i < count; ++i) {
          if (scopes[i] == IS_PRIVATE)
            privacy |= weasel::INPUT_PRIVACY_PRIVATE;
          else if (scopes[i] == IS_PASSWORD)
            privacy |= weasel::INPUT_PRIVACY_PASSWORD;
        }
        CoTaskMemFree(scopes);
      }
    }
  }
  VariantClear(&var);
  return privacy;
}

}  // namespace

class CInputPrivacyEditSession : public CEditSession {
 public:
  CInputPrivacyEditSession(com_ptr<WeaselTSF> pTextService,
                           com_ptr<ITfContext> pContext)
      : CEditSession(pTextService, pContext) {}

  STDMETHODIMP DoEditSession(TfEditCookie ec) {
    _pTextService->_SetInputPrivacy(ReadInputPrivacy(_pContext, ec));
    return S_OK;
  }
};

void WeaselTSF::_UpdateInputPrivacy(com_ptr<ITfContext> pContext) {
  // Learning happens on commit, so the field's privacy only needs to be known
  // before a composition starts. It is read again for every composition:
  // Chromium serves all plain text fields of a process, private or not,
  // through one TSF document, so a document focus change cannot be relied on.
  if (!pContext || _status.composing || _status.ascii_mode)
    return;
  com_ptr<CInputPrivacyEditSession> pEditSession;
  pEditSession.Attach(new CInputPrivacyEditSession(this, pContext));
  HRESULT hr;
  pContext->RequestEditSession(_tfClientId, pEditSession,
                               TF_ES_ASYNCDONTCARE | TF_ES_READ, &hr);
}

void WeaselTSF::_SetInputPrivacy(DWORD privacy) {
  m_client.SetInputPrivacy(privacy);
}
