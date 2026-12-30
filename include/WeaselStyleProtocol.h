#pragma once
#include <WeaselIPCData.h>
#include <string_view>

namespace weasel {
// 0.17.4 and 0.18.0 advertise identical client info but read different
// archives. A missing capability must not be taken as a specific version.
inline constexpr wchar_t kStyleCapability[] = L"session.style_format=2";
inline constexpr wchar_t kStyleResponse[] = L"style.v2=";

struct StyleProtocol {
  bool accepts_v2 = false;

  void ReadClientInfo(std::wstring_view line) {
    if (line == kStyleCapability)
      accepts_v2 = true;
  }

  // The 0.17.4 reader consumes one fewer token, ignoring the final zero.
  // From vertical_right_to_left on, each token serves two purposes. Keep
  // the geometry neutral and both sets of foreground/backgrounds legible.
  // Never send arbitrary theme values in this overlapping part of the wire.
  static UIStyle CompatibilityStyle(const UIStyle& source) {
    UIStyle s;
    s.inline_preedit = source.inline_preedit;
    s.preedit_type =
        source.inline_preedit ? source.preedit_type : UIStyle::COMPOSITION;
    s.font_face = s.label_font_face = s.comment_font_face = L"Microsoft YaHei";
    s.font_point = 14;
    s.label_font_point = s.comment_font_point = 12;
    s.margin_x = s.margin_y = s.spacing = s.candidate_spacing = 8;
    s.hilite_spacing = 4;
    s.hilite_padding_x = s.hilite_padding_y = 3;
    // shadow_offset_y must remain zero: 0.17.4 reads it as a bool.
    constexpr int black = static_cast<int>(0xff000000u);
    constexpr int gray = static_cast<int>(0xff757575u);
    constexpr int white = static_cast<int>(0xffffffffu);
    // 0.18: gray on white, selected white on black.
    // 0.17: black on gray, selected black on white.
    s.text_color = black;
    s.candidate_text_color = gray;
    s.candidate_back_color = white;
    s.candidate_border_color = black;
    s.label_text_color = s.comment_text_color = black;
    s.back_color = s.border_color = white;
    s.hilited_text_color = black;
    s.hilited_back_color = white;
    s.hilited_shadow_color = black;
    s.hilited_candidate_text_color = white;
    s.hilited_candidate_back_color = black;
    s.hilited_candidate_border_color = black;
    s.hilited_label_text_color = gray;
    s.hilited_comment_text_color = white;
    return s;
  }

  template <class Actions, class Body, class Encode>
  void AppendStyle(Actions& actions,
                   Body& body,
                   const UIStyle& style,
                   Encode encode) const {
    actions.push_back("style");
    if (accepts_v2)
      body.append(kStyleResponse).append(encode(style));
    else
      body.append(L"style=").append(encode(CompatibilityStyle(style)));
    body.append(L"\n");
  }
};
}  // namespace weasel
