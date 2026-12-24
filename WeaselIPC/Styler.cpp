#include "stdafx.h"
#include "Deserializer.h"
#include "Styler.h"

using namespace weasel;

namespace {
// Read the old wire layout into a new style with the missing flag defaulted
// to false. Both archives carry the same class version, so try current first.
struct LegacyStyle : UIStyle {
  template <class Archive>
  void serialize(Archive& ar, unsigned int) {
    SerializeStyleFields<false>(ar, *this);
  }
};
}  // namespace

Styler::Styler(weasel::ResponseParser* pTarget) : Deserializer(pTarget) {}

Styler::~Styler() {}

void Styler::Store(weasel::Deserializer::KeyType const& key,
                   std::wstring const& value) {
  if (!m_pTarget->p_style)
    return;

  // Never publish a partially decoded style or show a modal dialog on a key.
  if (key.size() == 2 && key[1] == L"v2") {
    if (!TryDeserialize<UIStyle>(value, *m_pTarget->p_style))
      OutputDebugStringW(L"Weasel: invalid style.v2 response\n");
  } else if (key.size() == 1 &&
             !TryDeserialize<UIStyle>(value, *m_pTarget->p_style) &&
             !TryDeserialize<LegacyStyle>(value, *m_pTarget->p_style)) {
    OutputDebugStringW(L"Weasel: invalid style response\n");
  }
}

weasel::Deserializer::Ptr Styler::Create(weasel::ResponseParser* pTarget) {
  return Deserializer::Ptr(new Styler(pTarget));
}
