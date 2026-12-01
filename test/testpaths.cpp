// SPDX-License-Identifier: LGPL-2.1-or-later
#include "englishlexicon.h"
#include "testdir.h"
#include <fcitx-utils/log.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
using namespace fcitx;
int main() {
  const auto root = std::filesystem::path(TESTING_BINARY_DIR) / "path-fixture";
  std::filesystem::remove_all(root);
  const auto xdg = root / "xdg";
  const auto fcitx = xdg / "fcitx5";
  std::filesystem::create_directories(fcitx / "mixed-chewing");
  setenv("XDG_CONFIG_HOME", xdg.c_str(), 1);
  unsetenv("FCITX_CONFIG_HOME");
  unsetenv("SKIP_FCITX_USER_PATH");
  FCITX_ASSERT(EnglishLexicon::configRoot() == fcitx);
  std::ofstream(fcitx / "mixed-chewing/english.txt") << "pathsentinel\n-english\n";
  EnglishLexicon lexicon;
  lexicon.reload();
  FCITX_ASSERT(lexicon.isWord("pathsentinel"));
  FCITX_ASSERT(!lexicon.isWord("english"));
  // Editing the actual default path, then reloading, must change behavior.
  std::ofstream(fcitx / "mixed-chewing/english.txt") << "english\n-pathsentinel\n";
  lexicon.reload();
  FCITX_ASSERT(lexicon.isWord("english"));
  FCITX_ASSERT(!lexicon.isWord("pathsentinel"));
  const auto userFile = fcitx / "mixed-chewing/english.txt";
  std::ofstream(userFile) << "sentinela\n";
  lexicon.reload();
  const auto savedTime = std::filesystem::last_write_time(userFile);
  std::ofstream(userFile) << "sentinelb\n";
  std::filesystem::last_write_time(userFile, savedTime);
  lexicon.reload();
  FCITX_ASSERT(!lexicon.isWord("sentinela"));
  FCITX_ASSERT(lexicon.isWord("sentinelb"));
  // The unchanged-file cache must retain additions on repeated activation.
  lexicon.reload();
  FCITX_ASSERT(lexicon.isWord("sentinelb"));
  const auto override = root / "custom-fcitx";
  std::filesystem::create_directories(override / "mixed-chewing");
  std::ofstream(override / "mixed-chewing/english.txt") << "overridesentinel\n-english\n";
  setenv("FCITX_CONFIG_HOME", override.c_str(), 1);
  FCITX_ASSERT(EnglishLexicon::configRoot() == override);
  lexicon.reload();
  FCITX_ASSERT(lexicon.isWord("overridesentinel"));
  FCITX_ASSERT(!lexicon.isWord("english"));
}
