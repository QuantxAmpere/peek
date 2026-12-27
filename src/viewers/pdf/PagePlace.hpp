#pragma once

namespace peek {

// Where someone is in a document. Survives another window, another screen, and a new version of the file.
struct PagePlace {
  int page = 0;
  double offset = 0;  // of the upper edge of the view, in heights of the page
  double zoom = 0;    // 1 is the size on paper; 0 fits the width, -1 the whole page

  bool operator==(const PagePlace&) const = default;
};

}  // namespace peek
