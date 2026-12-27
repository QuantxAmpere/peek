#pragma once

#include <string_view>

namespace peek {

// Goes through the tags of an XML file and skips the text between them. Much faster than a real parser, and
// enough for files that consist of millions of <vertex> and <triangle>.
class XmlTags {
 public:
  explicit XmlTags(std::string_view text) : text_(text) {}

  // Moves to the next tag. False at the end.
  bool next();

  std::string_view name() const { return name_; }  // without prefix

  bool isEnd() const { return isEnd_; }  // </name>

  bool isEmpty() const { return isEmpty_; }  // <name/>

  // The value as it is written, or nothing. `name` with its prefix, if it has one.
  std::string_view attribute(std::string_view name) const;
  // The same without looking at prefixes.
  std::string_view attributeOfAny(std::string_view name) const;

  double number(std::string_view name, double otherwise = 0) const;
  int integer(std::string_view name, int otherwise = -1) const;

  std::size_t position() const { return at_; }

 private:
  std::string_view find(std::string_view name, bool withPrefix) const;

  std::string_view text_;
  std::size_t at_ = 0;
  std::string_view name_;
  std::string_view attributes_;
  bool isEnd_ = false;
  bool isEmpty_ = false;
};

}  // namespace peek
