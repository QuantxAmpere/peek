#include "worker/XmlTags.hpp"

#include <algorithm>
#include <charconv>

namespace peek {
namespace {

constexpr std::string_view kSpace = " \t\r\n";

template <typename Number>
Number parse(std::string_view text, Number otherwise) {
  const std::size_t from = text.find_first_not_of(" \t\r\n+");
  if (from == std::string_view::npos) return otherwise;
  Number number{};
  const auto [end, problem] = std::from_chars(text.data() + from, text.data() + text.size(), number);
  return problem == std::errc() ? number : otherwise;
}

std::string_view withoutPrefix(std::string_view name) {
  const std::size_t colon = name.find(':');
  return colon == std::string_view::npos ? name : name.substr(colon + 1);
}

}  // namespace

bool XmlTags::next() {
  while (true) {
    const std::size_t from = text_.find('<', at_);
    if (from == std::string_view::npos || from + 1 >= text_.size()) return false;
    if (text_.substr(from).starts_with("<!--")) {
      const std::size_t end = text_.find("-->", from);
      if (end == std::string_view::npos) return false;
      at_ = end + 3;
      continue;
    }
    // A > inside of a value is allowed, but nobody writes one.
    const std::size_t to = text_.find('>', from);
    if (to == std::string_view::npos) return false;
    at_ = to + 1;
    std::string_view tag = text_.substr(from + 1, to - from - 1);
    if (tag.starts_with('?') || tag.starts_with('!')) continue;
    isEnd_ = tag.starts_with('/');
    if (isEnd_) tag.remove_prefix(1);
    isEmpty_ = tag.ends_with('/');
    if (isEmpty_) tag.remove_suffix(1);
    const std::size_t length = std::min(tag.find_first_of(kSpace), tag.size());
    name_ = withoutPrefix(tag.substr(0, length));
    attributes_ = tag.substr(length);
    return true;
  }
}

std::string_view XmlTags::find(std::string_view name, bool withPrefix) const {
  std::string_view rest = attributes_;
  while (true) {
    const std::size_t from = rest.find_first_not_of(kSpace);
    const std::size_t equals = rest.find('=');
    if (from == std::string_view::npos || equals == std::string_view::npos || equals < from) return {};
    std::string_view key = rest.substr(from, equals - from);
    key = key.substr(0, std::min(key.find_first_of(kSpace), key.size()));
    const std::size_t open = rest.find_first_of("\"'", equals);
    if (open == std::string_view::npos) return {};
    const std::size_t close = rest.find(rest[open], open + 1);
    if (close == std::string_view::npos) return {};
    if ((withPrefix ? key : withoutPrefix(key)) == name) return rest.substr(open + 1, close - open - 1);
    rest.remove_prefix(close + 1);
  }
}

std::string_view XmlTags::attribute(std::string_view name) const {
  return find(name, true);
}

std::string_view XmlTags::attributeOfAny(std::string_view name) const {
  return find(name, false);
}

double XmlTags::number(std::string_view name, double otherwise) const {
  return parse(attribute(name), otherwise);
}

int XmlTags::integer(std::string_view name, int otherwise) const {
  return parse(attribute(name), otherwise);
}

}  // namespace peek
