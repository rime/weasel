#include "stdafx.h"
#include "WeaselTSF.h"
#include "EditSession.h"
#include "ResponseParser.h"
#include "CandidateList.h"
#include <cmath>

namespace {

constexpr DWORD kDwmwaExtendedFrameBounds = 9;

using DwmGetWindowAttributeFunc = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);

bool GetExtendedFrameBounds(HWND hwnd, RECT* out_rect) {
  if (!hwnd || !out_rect)
    return false;
  HMODULE dwmapi = ::GetModuleHandleW(L"dwmapi.dll");
  if (!dwmapi)
    return false;
  const auto pDwmGetWindowAttribute =
      reinterpret_cast<DwmGetWindowAttributeFunc>(
          ::GetProcAddress(dwmapi, "DwmGetWindowAttribute"));
  if (!pDwmGetWindowAttribute)
    return false;
  return SUCCEEDED(pDwmGetWindowAttribute(hwnd, kDwmwaExtendedFrameBounds,
                                          out_rect, sizeof(*out_rect)));
}

BOOL CALLBACK CountIntersectingMonitorsProc(HMONITOR,
                                            HDC,
                                            LPRECT,
                                            LPARAM lParam) {
  auto* count = reinterpret_cast<int*>(lParam);
  ++(*count);
  return TRUE;
}

bool IsWindowOnSingleMonitor(HWND root_hwnd, const RECT& physical_bounds) {
  if (root_hwnd && ::IsZoomed(root_hwnd))
    return true;
  RECT visible_bounds = physical_bounds;
  RECT extended_bounds{};
  if (GetExtendedFrameBounds(root_hwnd, &extended_bounds) &&
      extended_bounds.right > extended_bounds.left &&
      extended_bounds.bottom > extended_bounds.top) {
    visible_bounds = extended_bounds;
  }
  if (visible_bounds.right <= visible_bounds.left ||
      visible_bounds.bottom <= visible_bounds.top) {
    return false;
  }
  int monitor_count = 0;
  if (!::EnumDisplayMonitors(nullptr, &visible_bounds,
                             CountIntersectingMonitorsProc,
                             reinterpret_cast<LPARAM>(&monitor_count))) {
    return false;
  }
  return monitor_count == 1;
}

bool IsRectInsideBounds(const RECT& rc, const RECT& bounds) {
  return rc.left >= bounds.left && rc.right <= bounds.right &&
         rc.top >= bounds.top && rc.bottom <= bounds.bottom;
}

LONG ScaleCoordinateBetweenBounds(LONG value,
                                  LONG src_origin,
                                  LONG src_extent,
                                  LONG dst_origin,
                                  LONG dst_extent) {
  if (src_extent <= 0 || dst_extent <= 0)
    return value;
  const double offset =
      static_cast<double>(value) - static_cast<double>(src_origin);
  const double scaled = static_cast<double>(dst_origin) +
                        (offset * static_cast<double>(dst_extent)) /
                            static_cast<double>(src_extent);
  return static_cast<LONG>(std::llround(scaled));
}

RECT ScaleRectBetweenBounds(const RECT& rc,
                            const RECT& src_bounds,
                            const RECT& dst_bounds) {
  const LONG src_w = src_bounds.right - src_bounds.left;
  const LONG src_h = src_bounds.bottom - src_bounds.top;
  const LONG dst_w = dst_bounds.right - dst_bounds.left;
  const LONG dst_h = dst_bounds.bottom - dst_bounds.top;
  if (src_w <= 0 || src_h <= 0 || dst_w <= 0 || dst_h <= 0)
    return rc;
  RECT out{};
  out.left = ScaleCoordinateBetweenBounds(rc.left, src_bounds.left, src_w,
                                          dst_bounds.left, dst_w);
  out.top = ScaleCoordinateBetweenBounds(rc.top, src_bounds.top, src_h,
                                         dst_bounds.top, dst_h);
  out.right = ScaleCoordinateBetweenBounds(rc.right, src_bounds.left, src_w,
                                           dst_bounds.left, dst_w);
  out.bottom = ScaleCoordinateBetweenBounds(rc.bottom, src_bounds.top, src_h,
                                            dst_bounds.top, dst_h);
  if (out.right < out.left)
    out.right = out.left;
  if (out.bottom < out.top)
    out.bottom = out.top;
  if (rc.bottom > rc.top && out.bottom == out.top)
    out.bottom = out.top + 1;
  return out;
}

bool ConvertRectViaLogicalToPhysical(HWND root_hwnd,
                                     const RECT& rc,
                                     RECT* out_rect) {
  if (!root_hwnd || !out_rect)
    return false;
  const auto& api = weasel::GetUser32DpiApi();
  if (!api.logical_to_physical_point_for_per_monitor_dpi)
    return false;
  POINT lt{rc.left, rc.top};
  POINT rb{rc.right, rc.bottom};
  if (!api.logical_to_physical_point_for_per_monitor_dpi(root_hwnd, &lt) ||
      !api.logical_to_physical_point_for_per_monitor_dpi(root_hwnd, &rb)) {
    return false;
  }
  if (rb.x < lt.x)
    rb.x = lt.x;
  if (rb.y < lt.y)
    rb.y = lt.y;
  if (rc.bottom > rc.top && rb.y == lt.y)
    rb.y = lt.y + 1;
  *out_rect = {lt.x, lt.y, rb.x, rb.y};
  return true;
}

RECT ConvertRectToPhysicalScreen(ITfContextView* context_view, const RECT& rc) {
  const auto& api = weasel::GetUser32DpiApi();
  if (!api.set_thread_dpi_awareness_context ||
      !api.get_thread_dpi_awareness_context ||
      !api.get_awareness_from_dpi_awareness_context) {
    return rc;
  }
  if (weasel::IsCurrentThreadPerMonitorDpiAware())
    return rc;

  HWND view_hwnd = nullptr;
  if (context_view)
    context_view->GetWnd(&view_hwnd);
  if (!view_hwnd)
    view_hwnd = ::GetFocus();
  if (!view_hwnd)
    view_hwnd = ::GetForegroundWindow();
  if (!view_hwnd || !::IsWindow(view_hwnd))
    return rc;

  HWND root_hwnd = ::GetAncestor(view_hwnd, GA_ROOT);
  if (!root_hwnd || !::IsWindow(root_hwnd))
    root_hwnd = view_hwnd;
  if (::IsIconic(root_hwnd))
    return rc;

  RECT logical_bounds{};
  const bool has_logical_bounds =
      ::GetWindowRect(root_hwnd, &logical_bounds) != FALSE &&
      logical_bounds.right > logical_bounds.left &&
      logical_bounds.bottom > logical_bounds.top;

  RECT physical_bounds{};
  bool has_physical_bounds = false;
  bool on_single_monitor = false;
  {
    weasel::ThreadDpiAwarenessScope dpi_scope;
    if (dpi_scope.active() &&
        ::GetWindowRect(root_hwnd, &physical_bounds) != FALSE &&
        physical_bounds.right > physical_bounds.left &&
        physical_bounds.bottom > physical_bounds.top) {
      has_physical_bounds = true;
      on_single_monitor = IsWindowOnSingleMonitor(root_hwnd, physical_bounds);
    }
  }

  if (has_logical_bounds && has_physical_bounds && on_single_monitor &&
      IsRectInsideBounds(rc, logical_bounds)) {
    if (::EqualRect(&logical_bounds, &physical_bounds))
      return rc;
    return ScaleRectBetweenBounds(rc, logical_bounds, physical_bounds);
  }

  RECT converted{};
  if (ConvertRectViaLogicalToPhysical(root_hwnd, rc, &converted))
    return converted;

  if (has_logical_bounds && has_physical_bounds)
    return ScaleRectBetweenBounds(rc, logical_bounds, physical_bounds);

  return rc;
}

}  // namespace

/* Start Composition */
class CStartCompositionEditSession : public CEditSession {
 public:
  CStartCompositionEditSession(com_ptr<WeaselTSF> pTextService,
                               com_ptr<ITfContext> pContext,
                               BOOL fCUASWorkaroundEnabled)
      : CEditSession(pTextService, pContext) {
    _fCUASWorkaroundEnabled = fCUASWorkaroundEnabled;
  }

  /* ITfEditSession */
  STDMETHODIMP DoEditSession(TfEditCookie ec);

 private:
  BOOL _fCUASWorkaroundEnabled;
};

STDMETHODIMP CStartCompositionEditSession::DoEditSession(TfEditCookie ec) {
  HRESULT hr = E_FAIL;
  com_ptr<ITfInsertAtSelection> pInsertAtSelection;
  com_ptr<ITfRange> pRangeComposition;
  if (_pContext->QueryInterface(IID_ITfInsertAtSelection,
                                (LPVOID*)&pInsertAtSelection) != S_OK)
    return hr;
  if (pInsertAtSelection->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, NULL, 0,
                                                &pRangeComposition) != S_OK)
    return hr;

  com_ptr<ITfContextComposition> pContextComposition;
  com_ptr<ITfComposition> pComposition;
  if (_pContext->QueryInterface(IID_ITfContextComposition,
                                (LPVOID*)&pContextComposition) != S_OK)
    return hr;
  if ((pContextComposition->StartComposition(
           ec, pRangeComposition, _pTextService, &pComposition) == S_OK) &&
      (pComposition != NULL)) {
    _pTextService->_SetComposition(pComposition);

    /* set selection */
    TF_SELECTION tfSelection;
    pRangeComposition->Collapse(ec, TF_ANCHOR_END);
    tfSelection.range = pRangeComposition;
    tfSelection.style.ase = TF_AE_NONE;
    tfSelection.style.fInterimChar = FALSE;
    _pContext->SetSelection(ec, 1, &tfSelection);

    // The old composition's range is still visible while its asynchronous
    // end session is pending. Position only after the new composition has
    // actually been created, not from the response handler's stale range.
    _pTextService->_UpdateCompositionWindow(_pContext);
  }

  return hr;
}

void WeaselTSF::_StartComposition(com_ptr<ITfContext> pContext,
                                  BOOL fCUASWorkaroundEnabled) {
  com_ptr<CStartCompositionEditSession> pStartCompositionEditSession;
  pStartCompositionEditSession.Attach(
      new CStartCompositionEditSession(this, pContext, fCUASWorkaroundEnabled));
  _cand->StartUI();
  if (pStartCompositionEditSession != nullptr) {
    HRESULT hr;
    pContext->RequestEditSession(_tfClientId, pStartCompositionEditSession,
                                 TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr);
  }
}

/* End Composition */
class CEndCompositionEditSession : public CEditSession {
 public:
  CEndCompositionEditSession(com_ptr<WeaselTSF> pTextService,
                             com_ptr<ITfContext> pContext,
                             com_ptr<ITfComposition> pComposition,
                             BOOL clear = TRUE)
      : CEditSession(pTextService, pContext), _clear(clear) {
    _pComposition = pComposition;
  }

  /* ITfEditSession */
  STDMETHODIMP DoEditSession(TfEditCookie ec);

 private:
  com_ptr<ITfComposition> _pComposition;
  BOOL _clear;
};

STDMETHODIMP CEndCompositionEditSession::DoEditSession(TfEditCookie ec) {
  /* Clear the dummy text we set before, if any. */
  if (_pComposition == nullptr)
    return S_OK;
  // Avoid null pointer dereference
  if (!_pTextService || !_pContext)
    return S_OK;

  _pTextService->_ClearCompositionDisplayAttributes(ec, _pContext);

  com_ptr<ITfRange> pCompositionRange;
  if (_clear && _pComposition->GetRange(&pCompositionRange) == S_OK)
    pCompositionRange->SetText(ec, 0, L"", 0);

  // Drop ownership before EndComposition(). Some applications notify
  // OnCompositionTerminated synchronously while the old composition ends.
  // Keeping it as the current composition makes that normal notification
  // look like an external abort and can clear a new Rime composition during
  // auto-commit.
  if (_pTextService && _pTextService->_IsCurrentComposition(_pComposition))
    _pTextService->_FinalizeComposition();
  _pComposition->EndComposition(ec);
  return S_OK;
}

void WeaselTSF::_EndComposition(com_ptr<ITfContext> pContext,
                                BOOL clear,
                                BOOL endUI) {
  CEndCompositionEditSession* pEditSession;
  HRESULT hr;
  com_ptr<ITfComposition> pComposition = _pComposition;

  if (endUI)
    _cand->EndUI();
  if ((pEditSession = new CEndCompositionEditSession(
           this, pContext, pComposition, clear)) != NULL) {
    pContext->RequestEditSession(_tfClientId, pEditSession,
                                 TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr);
    pEditSession->Release();
  }
}

/* Get Text Extent */
class CGetTextExtentEditSession : public CEditSession {
 public:
  CGetTextExtentEditSession(com_ptr<WeaselTSF> pTextService,
                            com_ptr<ITfContext> pContext,
                            com_ptr<ITfContextView> pContextView,
                            com_ptr<ITfComposition> pComposition,
                            bool enhancedPosition)
      : CEditSession(pTextService, pContext) {
    _pContextView = pContextView;
    _pComposition = pComposition;
    _enhancedPosition = enhancedPosition;
  }

  /* ITfEditSession */
  STDMETHODIMP DoEditSession(TfEditCookie ec);

 private:
  com_ptr<ITfContextView> _pContextView;
  com_ptr<ITfComposition> _pComposition;
  bool _enhancedPosition;
};

STDMETHODIMP CGetTextExtentEditSession::DoEditSession(TfEditCookie ec) {
  com_ptr<ITfInsertAtSelection> pInsertAtSelection;
  com_ptr<ITfRange> pRangeComposition;
  ITfRange* pRange;
  RECT rc;
  BOOL fClipped;
  TF_SELECTION selection;
  ULONG nSelection;

  if (FAILED(_pContext->QueryInterface(IID_ITfInsertAtSelection,
                                       (LPVOID*)&pInsertAtSelection)))
    return E_FAIL;
  if (FAILED(_pContext->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &selection,
                                     &nSelection)))
    return E_FAIL;

  if (_pComposition != nullptr && _pComposition->GetRange(&pRange) == S_OK) {
    pRange->Collapse(ec, TF_ANCHOR_START);
  } else {
    // composition end
    // note: selection.range is always an empty range
    pRange = selection.range;
  }

  if ((_pContextView->GetTextExt(ec, pRange, &rc, &fClipped)) == S_OK &&
      (rc.left != 0 || rc.top != 0)) {
    // get the foreground window pos and check if rc from GetTextExt is out of
    // window
    if (_enhancedPosition) {
      HWND hwnd = GetForegroundWindow();
      RECT rcForegroundWindow{};
      if (hwnd && ::GetWindowRect(hwnd, &rcForegroundWindow)) {
        if (rc.left < rcForegroundWindow.left ||
            rc.left > rcForegroundWindow.right ||
            rc.top < rcForegroundWindow.top ||
            rc.top > rcForegroundWindow.bottom) {
          POINT pt{};
          bool hasCaret = ::GetCaretPos(&pt);
          int offsetx =
              rcForegroundWindow.left - rc.left + (hasCaret ? pt.x : 0);
          int offsety = rcForegroundWindow.top - rc.top + (hasCaret ? pt.y : 0);
          rc.left += offsetx;
          rc.right += offsetx;
          rc.top += offsety;
          rc.bottom += offsety;
        }
      }
    }
    rc = ConvertRectToPhysicalScreen(_pContextView, rc);
    _pTextService->_SetCompositionPosition(rc);
  }
  return S_OK;
}

/* Composition Window Handling */
BOOL WeaselTSF::_UpdateCompositionWindow(com_ptr<ITfContext> pContext) {
  com_ptr<ITfContextView> pContextView;
  if (pContext->GetActiveView(&pContextView) != S_OK)
    return FALSE;
  com_ptr<CGetTextExtentEditSession> pEditSession;
  pEditSession.Attach(
      new CGetTextExtentEditSession(this, pContext, pContextView, _pComposition,
                                    _cand->style().enhanced_position));
  if (pEditSession == NULL) {
    return FALSE;
  }
  HRESULT hr;
  pContext->RequestEditSession(_tfClientId, pEditSession,
                               TF_ES_ASYNCDONTCARE | TF_ES_READ, &hr);
  return SUCCEEDED(hr);
}

void WeaselTSF::_SetCompositionPosition(const RECT& rc) {
  /* Test if rect is valid.
   * If it is invalid during CUAS test, we need to apply CUAS workaround */
  if (!_fCUASWorkaroundTested) {
    _fCUASWorkaroundTested = TRUE;
    if (rc.top == rc.bottom) {
      _fCUASWorkaroundEnabled = TRUE;
      return;
    }
  }
  RECT _rc;
  _rc.left = _rc.right = rc.left;
  _rc.top = _rc.bottom = rc.bottom;
  m_client.UpdateInputPosition(rc);
  _cand->UpdateInputPosition(rc);
  _FlushPendingUI();
}

void WeaselTSF::_FlushPendingUI() {
  if (!_hasPendingUI || !_pendingUIContext)
    return;
  auto context = std::move(_pendingUIContext);
  auto status = _pendingUIStatus;
  _hasPendingUI = false;
  _UpdateUI(*context, status);
}

/* Inline Preedit */
class CInlinePreeditEditSession : public CEditSession {
 public:
  CInlinePreeditEditSession(com_ptr<WeaselTSF> pTextService,
                            com_ptr<ITfContext> pContext,
                            com_ptr<ITfComposition> pComposition,
                            const std::shared_ptr<weasel::Context> context)
      : CEditSession(pTextService, pContext),
        _pComposition(pComposition),
        _context(context) {}

  /* ITfEditSession */
  STDMETHODIMP DoEditSession(TfEditCookie ec);

 private:
  com_ptr<ITfComposition> _pComposition;
  const std::shared_ptr<weasel::Context> _context;
};

STDMETHODIMP CInlinePreeditEditSession::DoEditSession(TfEditCookie ec) {
  std::wstring preedit = _context->preedit.str;

  com_ptr<ITfRange> pRangeComposition;
  if (_pComposition == nullptr)
    return E_FAIL;
  if ((_pComposition->GetRange(&pRangeComposition)) != S_OK)
    return E_FAIL;

  if ((pRangeComposition->SetText(ec, 0, preedit.c_str(),
                                  static_cast<LONG>(preedit.length()))) != S_OK)
    return E_FAIL;

  /* TODO: Check the availability and correctness of these values */
  int sel_cursor = -1;
  for (size_t i = 0; i < _context->preedit.attributes.size(); i++) {
    if (_context->preedit.attributes.at(i).type == weasel::HIGHLIGHTED) {
      sel_cursor = _context->preedit.attributes.at(i).range.cursor;
      break;
    }
  }

  _pTextService->_SetCompositionDisplayAttributes(ec, _pContext,
                                                  pRangeComposition);

  /* Set caret */
  LONG cch;
  TF_SELECTION tfSelection;
  if (sel_cursor < 0) {
    pRangeComposition->Collapse(ec, TF_ANCHOR_END);
  } else {
    pRangeComposition->Collapse(ec, TF_ANCHOR_START);
    pRangeComposition->ShiftStart(ec, sel_cursor, &cch, NULL);
  }
  tfSelection.range = pRangeComposition;
  tfSelection.style.ase = TF_AE_NONE;
  tfSelection.style.fInterimChar = FALSE;
  _pContext->SetSelection(ec, 1, &tfSelection);

  return S_OK;
}

BOOL WeaselTSF::_ShowInlinePreedit(
    com_ptr<ITfContext> pContext,
    const std::shared_ptr<weasel::Context> context) {
  com_ptr<CInlinePreeditEditSession> pEditSession;
  pEditSession.Attach(
      new CInlinePreeditEditSession(this, pContext, _pComposition, context));
  if (pEditSession != NULL) {
    HRESULT hr;
    pContext->RequestEditSession(_tfClientId, pEditSession,
                                 TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr);
  }
  return TRUE;
}

/* Update Composition */
class CInsertTextEditSession : public CEditSession {
 public:
  CInsertTextEditSession(com_ptr<WeaselTSF> pTextService,
                         com_ptr<ITfContext> pContext,
                         com_ptr<ITfComposition> pComposition,
                         const std::wstring& text)
      : CEditSession(pTextService, pContext),
        _text(text),
        _pComposition(pComposition) {}

  /* ITfEditSession */
  STDMETHODIMP DoEditSession(TfEditCookie ec);

 private:
  std::wstring _text;
  com_ptr<ITfComposition> _pComposition;
};

STDMETHODIMP CInsertTextEditSession::DoEditSession(TfEditCookie ec) {
  com_ptr<ITfRange> pRange;
  TF_SELECTION tfSelection;
  HRESULT hRet = S_OK;

  if (_pComposition == nullptr)
    return E_FAIL;
  if (FAILED(_pComposition->GetRange(&pRange)))
    return E_FAIL;

  if (FAILED(pRange->SetText(ec, 0, _text.c_str(),
                             static_cast<LONG>(_text.length()))))
    return E_FAIL;

  /* update the selection to an insertion point just past the inserted text. */
  pRange->Collapse(ec, TF_ANCHOR_END);

  tfSelection.range = pRange;
  tfSelection.style.ase = TF_AE_NONE;
  tfSelection.style.fInterimChar = FALSE;

  _pContext->SetSelection(ec, 1, &tfSelection);

  return hRet;
}

BOOL WeaselTSF::_InsertText(com_ptr<ITfContext> pContext,
                            const std::wstring& text) {
  CInsertTextEditSession* pEditSession;
  HRESULT hr;

  if ((pEditSession = new CInsertTextEditSession(this, pContext, _pComposition,
                                                 text)) != NULL) {
    pContext->RequestEditSession(_tfClientId, pEditSession,
                                 TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr);
    pEditSession->Release();
  }

  return TRUE;
}

void WeaselTSF::_UpdateComposition(com_ptr<ITfContext> pContext) {
  HRESULT hr;

  _pEditSessionContext = pContext;

  _pEditSessionContext->RequestEditSession(
      _tfClientId, this, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hr);
  _async_edit = !!(hr == TF_S_ASYNC);
}

/* Composition State */
STDMETHODIMP WeaselTSF::OnCompositionTerminated(TfEditCookie ecWrite,
                                                ITfComposition* pComposition) {
  // NOTE:
  // This will be called when an edit session ended up with an empty composition
  // string, Even if it is closed normally. Silly M$.

  // EndComposition() may generate this callback for the composition we just
  // closed. Only an active, matching composition is an external termination.
  if (!_IsCurrentComposition(pComposition))
    return S_OK;

  // A host may terminate the empty TSF composition used for a non-inline
  // preedit. Keep Rime's composing state; the next key will create a fresh
  // TSF composition. Only an inactive Rime session should be aborted here.
  if (_status.composing) {
    _FinalizeComposition();
    return S_OK;
  }

  _AbortComposition();
  return S_OK;
}

void WeaselTSF::_AbortComposition(bool clear) {
  m_client.ClearComposition();
  if (_IsComposing()) {
    _EndComposition(_pEditSessionContext, clear);
  } else {
    // The host may terminate the TSF composition before focus-loss cleanup.
    // End the candidate UI even when the composition pointer is already gone.
    _cand->EndUI();
  }
  _committed = TRUE;
  _cand->Destroy();
}

void WeaselTSF::_FinalizeComposition() {
  _pComposition = nullptr;
}

void WeaselTSF::_SetComposition(com_ptr<ITfComposition> pComposition) {
  _pComposition = pComposition;
}

BOOL WeaselTSF::_IsComposing() {
  return _pComposition != NULL;
}

BOOL WeaselTSF::_IsCurrentComposition(ITfComposition* pComposition) {
  return _pComposition != nullptr && _pComposition == pComposition;
}
