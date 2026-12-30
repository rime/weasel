#pragma once
#include <ResponseParser.h>
#include <boost/archive/text_wiarchive.hpp>
#include <functional>
#include <sstream>
#include <utility>

namespace weasel {

// Decode into a temporary: a failed archive may already have changed fields.
// Include the archive header in the try block and reject unread fields.
template <typename Wire, typename Target>
bool TryDeserialize(const std::wstring& value, Target& destination) {
  try {
    std::wistringstream stream(value);
    boost::archive::text_wiarchive archive(stream);
    Wire candidate;
    archive >> candidate;
    if (!(stream >> std::ws).eof())
      return false;
    destination = std::move(candidate);
    return true;
  } catch (const boost::archive::archive_exception&) {
    return false;
  }
}

class Deserializer {
 public:
  typedef std::vector<std::wstring> KeyType;
  typedef std::shared_ptr<Deserializer> Ptr;
  typedef std::function<Ptr(ResponseParser* pTarget)> Factory;

  Deserializer(ResponseParser* pTarget) : m_pTarget(pTarget) {}
  virtual ~Deserializer() {}
  virtual void Store(KeyType const& key, std::wstring const& value) {}

  static void Initialize(ResponseParser* pTarget);
  static void Define(std::wstring const& action, Factory factory);
  static bool Require(std::wstring const& action, ResponseParser* pTarget);

 protected:
  ResponseParser* m_pTarget;

 private:
  static std::map<std::wstring, Factory> s_factories;
};

}  // namespace weasel
