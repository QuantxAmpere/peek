#include "Json.hpp"

#include <array>
#include <charconv>
#include <cstdio>

namespace peek_thunar::json {
namespace {

class Parser {
 public:
  explicit Parser(std::string_view text) : rest_(text) {}

  std::optional<Object> object() {
    Object result;
    if (!take('{')) return std::nullopt;
    if (take('}')) return result;
    do {
      auto key = string();
      if (!key || !take(':')) return std::nullopt;
      auto entry = value();
      if (!entry) return std::nullopt;
      result.insert_or_assign(*std::move(key), *std::move(entry));
    } while (take(','));
    if (!take('}')) return std::nullopt;
    return result;
  }

 private:
  void skipSpace() {
    const auto start = rest_.find_first_not_of(" \t\r\n");
    rest_.remove_prefix(start == std::string_view::npos ? rest_.size() : start);
  }

  bool take(char character) {
    skipSpace();
    if (!rest_.starts_with(character)) return false;
    rest_.remove_prefix(1);
    return true;
  }

  std::optional<Value> value() {
    skipSpace();
    if (rest_.starts_with('"')) {
      auto text = string();
      if (!text) return std::nullopt;
      return Value(*std::move(text));
    }
    for (const std::string_view word : {"true", "false", "null"}) {
      if (!rest_.starts_with(word)) continue;
      rest_.remove_prefix(word.size());
      return Value();
    }
    long long number = 0;
    const auto [end, error] = std::from_chars(rest_.data(), rest_.data() + rest_.size(), number);
    if (error != std::errc()) return std::nullopt;
    rest_.remove_prefix(static_cast<std::size_t>(end - rest_.data()));
    return Value(number);
  }

  std::optional<std::string> string() {
    if (!take('"')) return std::nullopt;
    std::string result;
    while (!rest_.empty()) {
      const char character = rest_.front();
      rest_.remove_prefix(1);
      if (character == '"') return result;
      if (character != '\\') {
        result += character;
        continue;
      }
      if (rest_.empty()) return std::nullopt;
      const char escaped = rest_.front();
      // URIs are ASCII, so there is never a \u in them.
      if (escaped != '"' && escaped != '\\' && escaped != '/') return std::nullopt;
      result += escaped;
      rest_.remove_prefix(1);
    }
    return std::nullopt;
  }

  std::string_view rest_;
};

}  // namespace

std::string quote(std::string_view text) {
  std::string result = "\"";
  for (const char character : text) {
    if (character == '"' || character == '\\') {
      result += '\\';
      result += character;
    } else if (static_cast<unsigned char>(character) < 0x20) {
      std::array<char, 8> buffer{};
      std::snprintf(buffer.data(), buffer.size(), "\\u%04x", static_cast<unsigned>(character));
      result += buffer.data();
    } else {
      result += character;
    }
  }
  return result + '"';
}

std::optional<Object> parse(std::string_view text) {
  return Parser(text).object();
}

std::string stringAt(const Object& object, std::string_view key) {
  const auto entry = object.find(key);
  if (entry == object.end()) return {};
  const auto* text = std::get_if<std::string>(&entry->second);
  return text == nullptr ? std::string() : *text;
}

long long numberAt(const Object& object, std::string_view key) {
  const auto entry = object.find(key);
  if (entry == object.end()) return 0;
  const auto* number = std::get_if<long long>(&entry->second);
  return number == nullptr ? 0 : *number;
}

}  // namespace peek_thunar::json
