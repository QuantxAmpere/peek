#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

// The little JSON that the protocol needs: flat objects of strings and whole numbers.
namespace peek_thunar::json {

std::string quote(std::string_view text);

using Value = std::variant<std::monostate, long long, std::string>;  // monostate for everything else
using Object = std::map<std::string, Value, std::less<>>;

std::optional<Object> parse(std::string_view text);

std::string stringAt(const Object& object, std::string_view key);  // empty if there is none
long long numberAt(const Object& object, std::string_view key);    // 0 if there is none

}  // namespace peek_thunar::json
