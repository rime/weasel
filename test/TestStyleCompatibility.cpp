#include <ResponseParser.h>
#include <WeaselStyleProtocol.h>
#include <boost/archive/text_woarchive.hpp>
#include <boost/archive/text_wiarchive.hpp>
#include <string>
#include <vector>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace weasel;
namespace {
// Mirror the old reader: it stops after linespacing, not at EOF.
struct Reader174 : UIStyle {
  template <class Archive>
  void serialize(Archive& ar, unsigned int) {
    SerializeStyleFields<false>(ar, *this);
  }
};
int n = 0;
void check(bool ok, const char* name) {
  if (!ok)
    throw std::runtime_error(name);
  ++n;
}
template <class T>
std::wstring encode(T& val) {
  std::wostringstream ss;
  boost::archive::text_woarchive ar(ss);
  ar << val;
  return ss.str();
}
// Captured with Boost 1.84 text_woarchive and unmodified release headers.
// Keep these independent of the production field order.
std::wstring fixture(std::string version, int test) {
  static const wchar_t* const samples[2][3] = {
      {
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0",
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 1 160 640 32 0 0 0 0 0 0 0 0 0 0 0 0 0 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 5 7",
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 4 0 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0",
      },
      {
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0",
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 0 1 160 640 32 0 0 0 0 0 0 0 0 0 0 0 0 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 5 7",
          L"22 serialization::archive 20 0 0 0  0  0  0 0 0 0 0 0 0 0 0  0 0 0 "
          L"0  0  0  0  0 0 3 %s. 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 4 "
          L"0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0",
      },
  };
  return samples[version == "0.18.0"][test];
}
void feed(UIStyle& s, std::wstring data, Context* ctx = nullptr) {
  std::wstring commit;
  ResponseParser parser(&commit, ctx, nullptr, nullptr, &s);
  std::wstring msg = L"action=style,ctx,commit\n" + data + L"\ncommit=ok\n.\n";
  check(parser(msg.data(), (UINT)msg.size()), "parse");
  check(commit == L"ok", "commit");
}
}  // namespace
int main() {
  try {
    for (int i = 0; i < 3; ++i) {
      UIStyle expected;
      if (i == 1) {
        expected.min_width = 160;
        expected.max_width = 640;
        expected.min_height = 32;
        expected.linespacing = 7;
        expected.baseline = 5;
        expected.paging_on_scroll = true;
      }
      if (i == 2)
        expected.shadow_offset_y = 4;
      // Boost writes its own library version into the header.
      auto encoded = encode(expected);
      auto reference = fixture("0.18.0", i);
      const auto fields = [](const std::wstring& text) {
        return text.substr(text.find(L' ', text.find(L"archive ") + 8));
      };
      check(fields(encoded) == fields(reference), "wire changed");
      for (auto ver : {"0.17.4", "0.18.0"}) {
        UIStyle s;
        s.min_width = 777;
        s.vertical_right_to_left = true;
        feed(s, L"style=" + fixture(ver, i));
        check(!(s != expected), "cross-version mismatch");
      }
    }
    UIStyle s, full;
    full.vertical_right_to_left = true;
    full.font_face = L"中文 字体";
    full.label_text_format = L"选项 %s =";
    full.shadow_offset_y = -4;
    full.min_width = 160;
    full.linespacing = 9;
    full.client_caps = 42;
    StyleProtocol capable, unmarked;
    capable.ReadClientInfo(kStyleCapability);
    for (auto line : {L"session.client_type=tsf", L"session.style_format=20",
                      L"session.style_format=1", L"session.style_format=3"})
      unmarked.ReadClientInfo(line);
    std::vector<std::string> actions{"commit"};
    std::wstring body = L"commit=ok\n";
    auto writer = [](const UIStyle& style) { return encode(style); };
    unmarked.AppendStyle(actions, body, full, writer);
    check(
        actions.back() == "style" && body.find(L"style=") != std::wstring::npos,
        "cold client needs a style");
    UIStyle fallback;
    feed(fallback, body.substr(body.find(L"style=")));
    check(fallback.font_point > 0 && !fallback.font_face.empty() &&
              fallback.shadow_offset_y == 0 &&
              !fallback.vertical_right_to_left &&
              fallback.candidate_text_color != fallback.candidate_back_color &&
              fallback.hilited_candidate_text_color !=
                  fallback.hilited_candidate_back_color,
          "unsafe compatibility style");
    std::wistringstream legacy(body.substr(body.find(L"style=") + 6));
    boost::archive::text_wiarchive input(legacy);
    Reader174 old;
    input >> old;
    int unused = -1;
    check((legacy >> unused) && unused == 0 && (legacy >> std::ws).eof(),
          "unexpected legacy tail");
    for (const UIStyle* view : {&fallback, static_cast<UIStyle*>(&old)}) {
      auto readable = [](int fg, int bg) {
        return (fg & 0xff000000) && (bg & 0xff000000) && fg != bg;
      };
      check(view->font_point > 0 && !view->font_face.empty() &&
                view->max_width == 0 && view->max_height == 0 &&
                readable(view->candidate_text_color,
                         view->candidate_back_color) &&
                readable(view->hilited_candidate_text_color,
                         view->hilited_candidate_back_color) &&
                readable(view->hilited_text_color, view->hilited_back_color),
            "unreadable legacy candidate panel");
    }
    body = L"commit=ok\n";
    actions.resize(1);
    capable.AppendStyle(actions, body, full, writer);
    check(actions.back() == "style" &&
              body.find(kStyleResponse) != std::wstring::npos,
          "style not emitted");
    std::wstring frame = L"action=commit,style\n" + body + L".\n";
    std::wstring commit;
    ResponseParser negotiated(&commit, nullptr, nullptr, nullptr, &s);
    check(negotiated(frame.data(), static_cast<UINT>(frame.size())) &&
              commit == L"ok" && !(s != full),
          "negotiated frame");
    check(!unmarked.accepts_v2, "capability leaked across sessions");
    for (auto key : {L"style=", L"style.v2="}) {
      s = UIStyle();
      feed(s, key + encode(full));
      check(!(s != full), "modern flag or unicode lost");
    }
    auto sample = fixture("0.18.0", 0);
    auto cut = sample.substr(0, sample.rfind(L' '));
    for (auto msg : std::vector<std::wstring>{
             L"style=", L"style=invalid", L"style=" + sample + L" 77",
             L"style.v2=" + cut, L"style.v2=" + fixture("0.17.4", 1),
             L"style.v3=" + sample,
             L"style=" + sample.substr(0, sample.size() / 2)}) {
      feed(s, msg);
      check(!(s != full), "bad style mutated state");
    }
    Context ctx;
    CandidateInfo ci;
    ci.totalPages = 3;
    ci.candies.emplace_back(L"候选一");
    ci.labels.emplace_back(L"1");
    ci.comments.emplace_back(L"注释");
    feed(s, L"ctx.cand=" + encode(ci), &ctx);
    check(ctx.cinfo == ci, "candidate roundtrip");
    for (auto msg : std::vector<std::wstring>{
             L"ctx.cand=invalid", L"ctx.cand=" + encode(ci) + L" extra",
             L"ctx.cand=" + encode(ci).substr(0, 32)}) {
      feed(s, msg, &ctx);
      check(ctx.cinfo == ci, "bad candidates mutated state");
    }
    for (int i = 0; i < 100; ++i) {
      feed(s, L"style=" + fixture("0.17.4", 1));
      check(s.min_width == 160 && !s.vertical_right_to_left, "legacy switch");
      feed(s, L"style.v2=" + encode(full));
      check(!(s != full), "modern switch");
    }
    std::cout << n << " checks passed\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << n << " checks, failed: " << e.what() << "\n";
    return 1;
  }
}
