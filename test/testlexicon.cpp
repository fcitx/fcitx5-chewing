// SPDX-License-Identifier: LGPL-2.1-or-later
#include "englishlexicon.h"
#include "powerwords.h"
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
      << "# custom terms\nCodex\n-python\n123\n";
  EnglishLexicon standardLexicon;
  standardLexicon.reload(std::filesystem::path{});
  std::istringstream standard{std::string(standardEnglishWords)};
  std::string standardWord;
  while (standard >> standardWord) {
    FCITX_ASSERT(standardLexicon.isWord(standardWord)) << standardWord;
    for (size_t n = 1; n <= standardWord.size(); ++n)
      FCITX_ASSERT(standardLexicon.isPrefix(standardWord.substr(0, n))) << standardWord;
  }
  EnglishLexicon lexicon;
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("CODEX"));
  FCITX_ASSERT(lexicon.isPrefix("cod"));
  FCITX_ASSERT(!lexicon.isWord("Python"));
  for (auto shortWord : {"a", "i", "in", "to", "of", "on", "go"}) {
    FCITX_ASSERT(lexicon.isWord(shortWord));
  }
  FCITX_ASSERT(!lexicon.isWord("123"));
  FCITX_ASSERT(lexicon.isWord("API"));
  std::istringstream power{std::string(powerEnglishWords)};
  std::string powerTerm;
  while (power >> powerTerm) {
    FCITX_ASSERT(lexicon.isWord(powerTerm)) << powerTerm;
    for (size_t n = 1; n <= powerTerm.size(); ++n) {
      FCITX_ASSERT(lexicon.isPrefix(powerTerm.substr(0, n))) << powerTerm;
    }
  }
  FCITX_ASSERT(lexicon.isWord("iccp"));
  FCITX_ASSERT(lexicon.isWord("ICCP"));
  for (const std::string word : {"python3", "abc123", "win11", "a1b2", "GPT4o"}) {
    FCITX_ASSERT(lexicon.isWord(word)) << word;
    FCITX_ASSERT(lexicon.isPrefix(word)) << word;
  }
  FCITX_ASSERT(!lexicon.isWord("123abc"));
  FCITX_ASSERT(!lexicon.isWord("abc-123"));
  FCITX_ASSERT(lexicon.isWord("is"));
  for (const std::string word : {"tea's", "Tea's", "it's", "don't", "I'm"}) {
    FCITX_ASSERT(lexicon.isWord(word)) << word;
    for (size_t n = 1; n <= word.size(); ++n) {
      FCITX_ASSERT(lexicon.isPrefix(word.substr(0, n))) << word;
    }
  }
  FCITX_ASSERT(lexicon.isWord("IS"));
  for (auto word : {"english", "hello", "world", "thank", "you", "please",
                    "breakfast", "lunch", "dinner", "restaurant", "groceries",
                    "tomorrow", "morning", "afternoon", "evening", "monday",
                    "family", "friends", "children", "meeting", "schedule",
                    "files", "settings", "browser", "windows", "laptop",
                    "read", "reading", "wrote", "written", "went", "gone",
                    "better", "best", "beautiful", "happy", "birthday"}) {
    FCITX_ASSERT(lexicon.isWord(word)) << "Missing daily word: " << word;
    const std::string text(word);
    for (size_t length = 1; length <= text.size(); ++length) {
      FCITX_ASSERT(lexicon.isPrefix(text.substr(0, length)));
    }
  }
  // Expanding the built-ins must still respect explicit user exclusions.
  std::ofstream(root / "mixed-chewing/english.txt", std::ios::app) << "-english\n";
  lexicon.reload(root);
  FCITX_ASSERT(!lexicon.isWord("english"));
  FCITX_ASSERT(lexicon.isWord("desktop"));
  FCITX_ASSERT(lexicon.isWord("word"));
  FCITX_ASSERT(lexicon.isWord("words"));
  FCITX_ASSERT(lexicon.isWord("Words"));
  for (const auto prefix : {"w", "wo", "wor", "word", "words"}) {
    FCITX_ASSERT(lexicon.isPrefix(prefix));
  }
  for (const auto prefix : {"d", "de", "des", "desk", "deskt", "deskto", "desktop"}) {
    FCITX_ASSERT(lexicon.isPrefix(prefix));
  }
  FCITX_ASSERT(!lexicon.isPrefix("zzzz"));
  const std::string maxWord(64, 'a'), tooLong(65, 'a');
  std::ofstream(root / "mixed-chewing/english.txt")
      << "  \n# comment\r\nenglish\r\n-English\r\nEnglish\r\n"
      << "-desktop\n\ninvalid-word\ncafé\n"
      << maxWord << "\n" << tooLong << "\n";
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("english"));
  FCITX_ASSERT(!lexicon.isWord("desktop"));
  FCITX_ASSERT(lexicon.isWord(maxWord));
  FCITX_ASSERT(!lexicon.isWord(tooLong));
  FCITX_ASSERT(!lexicon.isPrefix(tooLong));
  FCITX_ASSERT(!lexicon.isWord("invalid-word"));
  FCITX_ASSERT(!lexicon.isWord("café"));
  std::ofstream(root / "mixed-chewing/english.txt")
      << "codex's\n-tea's\n'bad\nbad'\nbad''word\n-don't\n";
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("codex's"));
  FCITX_ASSERT(lexicon.isWord("tea"));
  FCITX_ASSERT(!lexicon.isWord("tea's"));
  FCITX_ASSERT(!lexicon.isPrefix("tea'"));
  FCITX_ASSERT(!lexicon.isWord("don't"));
  FCITX_ASSERT(!lexicon.isWord("'bad"));
  FCITX_ASSERT(!lexicon.isWord("bad'"));
  FCITX_ASSERT(!lexicon.isWord("bad''word"));
  std::ofstream(root / "mixed-chewing/english.txt") << "mycustomvar123\n-abc123\n";
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("mycustomvar123"));
  FCITX_ASSERT(lexicon.isPrefix("mycustomvar"));
  FCITX_ASSERT(!lexicon.isWord("abc123"));
  FCITX_ASSERT(!lexicon.isPrefix("abc123"));
  std::ofstream(root / "mixed-chewing/english.txt") << "-iccp\n";
  lexicon.reload(root);
  FCITX_ASSERT(!lexicon.isWord("ICCP"));
  // Removing the file restores built-ins and discards custom additions.
  std::filesystem::remove(root / "mixed-chewing/english.txt");
  lexicon.reload(root);
  FCITX_ASSERT(lexicon.isWord("desktop"));
  FCITX_ASSERT(!lexicon.isWord(maxWord));
}
