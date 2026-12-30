// Run on a Windows desktop with xmake run TestCandidateDelay (debug mode).
#include <ResponseParser.h>
#include <WeaselUI.h>
#include <boost/core/lightweight_test.hpp>

namespace {
void PumpMessages(DWORD millis) {
  const auto end = GetTickCount64() + millis;
  while (GetTickCount64() < end) {
    MSG msg;
    if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    } else {
      Sleep(1);
    }
  }
}

void TestCandidateDelay() {
  weasel::Status status;
  weasel::ResponseParser parser(nullptr, nullptr, &status);
  parser.Feed(L"action=status");
  parser.Feed(L"status.composing=1");
  parser.Feed(L"status.schema_id=test");
  parser.Feed(L"status.candidate_delay=100");
  parser.Feed(L"status.input_serial=1");
  BOOST_TEST_EQ(status.candidate_delay, 100u);
  BOOST_TEST_EQ(status.input_serial, 1u);

  weasel::UI ui;
  auto& style = ui.style();
  style.font_face = style.label_font_face = style.comment_font_face =
      L"Microsoft YaHei";
  style.font_point = style.label_font_point = style.comment_font_point = 12;
  style.margin_x = style.margin_y = 5;
  style.inline_preedit = true;
  style.client_caps = weasel::INLINE_PREEDIT_CAPABLE;
  if (!ui.Create(nullptr)) {
    BOOST_ERROR("Could not create the candidate window");
    return;
  }
  weasel::Context ctx;
  ctx.preedit.str = L"a";
  ctx.cinfo.candies.emplace_back(L"A");
  ctx.cinfo.labels.emplace_back(L"1");
  ctx.cinfo.comments.emplace_back();
  auto show = [&] {
    ui.Update(ctx, status);
    SetWindowPos(ui.hwnd(), nullptr, -30000, -30000, 0, 0,
                 SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    ui.Show();
  };

  show();
  BOOST_TEST(!ui.IsShown());
  ui.Hide();
  PumpMessages(200);
  BOOST_TEST(!ui.IsShown());

  // Queue a timer without dispatching it. A new key with the same preview
  // must supersede the old deadline, even if its message is already queued.
  show();
  Sleep(150);
  MSG msg;
  PeekMessage(&msg, ui.hwnd(), WM_TIMER, WM_TIMER, PM_NOREMOVE);
  ++status.input_serial;
  show();
  PumpMessages(20);
  BOOST_TEST(!ui.IsShown());
  PumpMessages(200);
  BOOST_TEST(ui.IsShown());
  ++status.input_serial;
  show();
  BOOST_TEST(ui.IsShown());
  ui.Hide();

  style.margin_y = -1;
  ++status.input_serial;
  show();
  PumpMessages(200);
  BOOST_TEST(!ui.IsShown());
  status.schema_id = L".default";
  show();
  BOOST_TEST(ui.IsShown());
  style.margin_y = 5;
  status.schema_id = L"test";
  show();
  BOOST_TEST(!ui.IsShown());

  // A response without the optional fields restores immediate display.
  parser.Feed(L"action=status");
  BOOST_TEST_EQ(status.candidate_delay, 0u);
  BOOST_TEST_EQ(status.input_serial, 0u);
  show();
  BOOST_TEST(ui.IsShown());
  ui.Hide();
  parser.Feed(L"status.candidate_delay=-1");
  BOOST_TEST_EQ(status.candidate_delay, 0u);
}
}  // namespace

int main() {
  const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  TestCandidateDelay();
  if (SUCCEEDED(hr))
    CoUninitialize();
  return boost::report_errors();
}
