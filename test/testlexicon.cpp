// SPDX-License-Identifier: LGPL-2.1-or-later
#include "englishlexicon.h"
#include "testdir.h"
#include <fcitx-utils/log.h>
#include <filesystem>
#include <fstream>
using namespace fcitx;
int main() {
  const auto root =
      std::filesystem::path(TESTING_BINARY_DIR) / "lexicon-fixture";
  std::filesystem::create_directories(root / "mixed-chewing");
  std::ofstream(root / "mixed-chewing/english.txt")
      << "# custom terms\nCodex\n-python\n-invalid\n123\n";
  EnglishLexicon lexicon;
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("CODEX"));
  FCITX_ASSERT(lexicon.isPrefix("cod"));
  FCITX_ASSERT(!lexicon.isWord("Python"));
  FCITX_ASSERT(!lexicon.isWord("in"));
  FCITX_ASSERT(!lexicon.isWord("123"));
  FCITX_ASSERT(lexicon.isWord("API"));
  FCITX_ASSERT(!lexicon.isPrefix("zzzz"));
}
