#include "text/Languages.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;

TEST_CASE("The language of a file") {
  CHECK(languageOf(QStringLiteral("a.cpp"), {}) == "cpp");
  CHECK(languageOf(QStringLiteral("A.PY"), {}) == "python");
  CHECK(languageOf(QStringLiteral("CMakeLists.txt"), {}) == "cmake");
  CHECK(languageOf(QStringLiteral(".gitignore"), {}) == "gitignore");
  CHECK(languageOf(QStringLiteral("Dockerfile.dev"), {}) == "dockerfile");
  CHECK(languageOf(QStringLiteral("part.scad"), {}) == "c");
  CHECK(languageOf(QStringLiteral("notes.txt"), "hello").isEmpty());
}

TEST_CASE("The language of a script by its first line") {
  CHECK(languageOf(QStringLiteral("run"), "#!/bin/sh") == "bash");
  CHECK(languageOf(QStringLiteral("run"), "#!/usr/bin/env python3") == "python");
  CHECK(languageOf(QStringLiteral("run"), "#!/usr/bin/env -S python3.13 -u") == "python");
  CHECK(languageOf(QStringLiteral("run"), "no program").isEmpty());
}

TEST_CASE("The language of a code block in Markdown") {
  CHECK(languageCalled(QStringLiteral("c++")) == "cpp");
  CHECK(languageCalled(QStringLiteral("sh")) == "bash");
  CHECK(languageCalled(QStringLiteral("Rust")) == "rust");
  CHECK(languageCalled(QStringLiteral("js")) == "javascript");
  CHECK(languageCalled(QStringLiteral("whatever")).isEmpty());
  CHECK(languageCalled({}).isEmpty());
}

TEST_CASE("The language of a copy is that of the original") {
  CHECK(languageOf(QStringLiteral("code.py.bak"), {}) == "python");
  CHECK(languageOf(QStringLiteral("CMakeLists.txt.orig"), {}) == "cmake");
  CHECK(languageOf(QStringLiteral("main.cpp~"), {}) == "cpp");
  CHECK(languageOf(QStringLiteral("a.rs.old.bak"), {}) == "rust");
  CHECK(languageOf(QStringLiteral("~"), {}).isEmpty());
  CHECK(languageOf(QStringLiteral(".bak"), {}).isEmpty());
}
