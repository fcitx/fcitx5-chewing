// SPDX-License-Identifier: LGPL-2.1-or-later
#include "testdir.h"
#include "dailywords.h"
#include "powerwords.h"
#include "standardwords.h"
#include <sstream>
#include <iostream>
#include <vector>
#include <utility>
#include <fcitx-utils/log.h>
#include "testfrontend_public.h"
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <filesystem>
#include <fstream>
using namespace fcitx;
int main() {
  Log::setLogRule("default=1");
  std::filesystem::remove_all(TESTING_BINARY_DIR "/isolated-testmixed.cpp");
  setupTestingEnvironment(TESTING_BINARY_DIR, {TESTING_BINARY_DIR "/src"},
                          {TESTING_BINARY_DIR "/test"});

  setenv("MIXED_CHEWING_DATA_HOME",
         TESTING_BINARY_DIR "/isolated-testmixed.cpp/data", 1);
  setenv("FCITX_CONFIG_HOME",
         TESTING_BINARY_DIR "/isolated-testmixed.cpp/config", 1);

  const auto userConfig = std::filesystem::path(TESTING_BINARY_DIR) /
      "isolated-testmixed.cpp/config/mixed-chewing";
  std::filesystem::create_directories(userConfig);
  std::ofstream(userConfig / "english.txt") << "pathsentinel\n";

  char a[] = "testmixed", b[] = "--disable=all",
       c[] = "--enable=testim,testfrontend,mixedchewing";
  char *argv[] = {a, b, c};
  Instance instance(3, argv);
  instance.addonManager().registerDefaultLoader(nullptr);
  std::vector<std::string> actualCommits, expectedCommits;
  auto commitWatcher = instance.watchEvent(
      EventType::InputContextCommitString, EventWatcherPhase::PreInputMethod,
      [&](Event &event) {
        actualCommits.push_back(static_cast<CommitStringEvent &>(event).text());
      });
  instance.eventDispatcher().schedule([&]() {
    auto *engine = instance.addonManager().addon("mixedchewing", true);
    FCITX_ASSERT(engine);
    auto group = instance.inputMethodManager().currentGroup();
    group.inputMethodList().clear();
    group.inputMethodList().emplace_back("keyboard-us");
    group.inputMethodList().emplace_back("mixed-chewing");
    group.setDefaultInputMethod("");
    instance.inputMethodManager().setGroup(group);
    auto *frontend = instance.addonManager().addon("testfrontend");
    auto uuid = frontend->call<ITestFrontend::createInputContext>("mixed-test");
    auto *ic = instance.inputContextManager().findByUUID(uuid);
    auto key = [&](const char *s) {
      return frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(s), false);
    };
    auto type = [&](std::string_view s) {
      for (auto c : s) {
        FCITX_ASSERT(frontend->call<ITestFrontend::sendKeyEvent>(
            uuid, Key(static_cast<KeySym>(c)), false));
      }
    };
    auto expect = [&](const std::string &s) {
      expectedCommits.push_back(s);
      frontend->call<ITestFrontend::pushCommitExpectation>(s);
    };
    FCITX_ASSERT(key("Control+space"));
    FCITX_ASSERT(instance.inputMethod(ic) == "mixed-chewing");
    for (auto word : {"Python", "API", "Linux", "python", "git", "desktop", "Desktop",
                      "word", "words", "Words", "english", "English", "ENGLISH", "pathsentinel"}) {
      type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word);
      expect(std::string(word) + " ");
      FCITX_ASSERT(key("space"));
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    std::istringstream standard{std::string(standardEnglishWords)};
    std::string standardWord;
    size_t standardCount = 0;
    while (standard >> standardWord) {
      type(standardWord);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == standardWord) << standardWord;
      expect(standardWord + " "); key("space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
      ++standardCount;
    }
    FCITX_ASSERT(standardCount == 107648);
    std::cout << "Standard dictionary forms: " << standardCount << std::endl;
    // Domain terminology must survive actual keys, case changes and spaces.
    std::istringstream power{std::string(powerEnglishWords)};
    std::string term;
    size_t powerTerms = 0;
    while (power >> term) {
      for (int variant = 0; variant < 2; ++variant) {
        auto input = term;
        if (variant) for (auto &c : input) if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        type(input);
        FCITX_ASSERT(ic->inputPanel().preedit().toString() == input) << input;
        expect(input + " "); key("space");
        FCITX_ASSERT(ic->inputPanel().preedit().empty());
      }
      ++powerTerms;
    }
    FCITX_ASSERT(powerTerms >= 1000);
    std::cout << "Power terms: " << powerTerms << "; lowercase/uppercase variants: " << powerTerms * 2 << std::endl;
    type("ICCP"); expect("ICCP/"); key("slash");
    type("TASE"); expect("TASE."); key("period");
    expect("2"); type("2"); expect(" "); key("space");
    // Alphanumeric identifiers stay one editable preedit until committed.
    for (const auto word : {"python3", "Python312", "win11", "abc123", "B2B", "a1b2", "GPT4o", "node20"}) {
      type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word) << word;
      expect(std::string(word) + " "); key("space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    type("python312"); key("BackSpace"); key("BackSpace"); key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "python");
    type("3"); expect("python3"); key("Return");
    type("abc123"); key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    type("python3"); expect("python3,"); key("comma");
    type("fa"); key("Tab"); key("space");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "非");
    expect("非"); key("Return");
    // Regression: short English must be committed, not disappear on space.
    for (const auto word : {"is", "Is", "IS"}) {
      type(word);
      const auto before = actualCommits.size();
      expect(std::string(word) + " ");
      key("space");
      FCITX_ASSERT(actualCommits.size() == before + 1) << "Missing commit for " << word;
      FCITX_ASSERT(actualCommits.back() == std::string(word) + " ");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    for (const auto word : {"tea's", "Tea's", "TEA'S", "desktop's", "it's", "don't", "can't", "I'm", "we're", "they've"}) {
      type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word) << word;
      expect(std::string(word) + " "); key("space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    type("tea's"); key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "tea'");
    key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "tea");
    type("'s"); expect("tea's"); key("Return");
    for (const auto ending : {",", ".", "!", "?", ":", ";"}) {
      type("dog");
      expect(std::string("dog") + ending);
      type(ending);
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    // Exercise actual Fcitx key handling for every daily word, including
    // all prefix overlaps, rather than just testing set membership.
    std::istringstream daily{std::string(dailyEnglishWords)};
    std::string dailyWord;
    size_t testedWords = 0;
    while (daily >> dailyWord) {
      type(dailyWord);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == dailyWord);
      expect(dailyWord + " ");
      FCITX_ASSERT(key("space"));
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
      type(dailyWord + "'s");
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == dailyWord + "'s");
      expect(dailyWord + "'s "); key("space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
      ++testedWords;
    }
    FCITX_ASSERT(testedWords >= 2000);
    // Case variants and reverse editing traverse every prefix boundary.
    std::istringstream variants{std::string(dailyEnglishWords)};
    std::string base;
    size_t caseChecks = 0;
    while (variants >> base) {
      for (int variant = 0; variant < 3; ++variant) {
        auto word = base;
        for (size_t i = 0; i < word.size(); ++i) {
          if (variant == 0 || (variant == 1 && i == 0) ||
              (variant == 2 && i % 2 == 0)) {
            word[i] -= 'a' - 'A';
          }
        }
        type(word);
        FCITX_ASSERT(ic->inputPanel().preedit().toString() == word) << word;
        expect(word); // Enter must not add an extra space.
        key("Return");
        FCITX_ASSERT(ic->inputPanel().preedit().empty());
        ++caseChecks;
      }
      type(base);
      for (size_t remaining = base.size(); remaining > 0; --remaining) {
        key("BackSpace");
        FCITX_ASSERT(ic->inputPanel().preedit().toString() ==
                     base.substr(0, remaining - 1));
      }
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    std::cout << "Daily words: " << testedWords << "; case variants: "
              << caseChecks << "; complete backspace traversals: "
              << testedWords << std::endl;
    // Real keyboards emit separate modifier events between letters.
    type("e");
    key("Shift_L");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "e");
    FCITX_ASSERT(frontend->call<ITestFrontend::sendKeyEvent>(
        uuid, Key(FcitxKey_N, KeyState::Shift), false));
    frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(FcitxKey_Shift_L), true);
    type("glish");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "eNglish");
    expect("eNglish ");
    key("space");
    // Releasing letter keys must not append text a second time.
    for (char c : std::string("english")) {
      frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(static_cast<KeySym>(c)), false);
      frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(static_cast<KeySym>(c)), true);
    }
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "english");
    expect("english "); key("space");
    type("word"); key("BackSpace"); type("ds");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "words");
    expect("words "); key("space");
    // Cancelling English must retain preceding Chinese.
    type("fa"); key("Tab"); key("space"); type("english"); key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "非");
    expect("非"); key("Return");

    for (auto phrase : {"hello world", "good morning", "thank you", "this is good", "fox jump dog",
                        "the quick brown fox jumps over the lazy dog",
                        "please help", "english input works",
                        "open desktop settings", "check these words",
                        "today feels great", "please send message",
                        "where are these files"}) {
      std::istringstream sentence(phrase);
      std::string word;
      while (sentence >> word) {
        type(word);
        FCITX_ASSERT(ic->inputPanel().preedit().toString() == word);
        expect(word + " ");
        key("space");
      }
    }
    // These Hsu syllables remain Chinese when space completes them.
    for (const auto &[keys, expected] : {
             std::pair{"fa", "非"}, std::pair{"ce", "吸"},
             std::pair{"de", "低"}, std::pair{"ba", "背"}, std::pair{"go", "勾"}}) {
      type(keys);
      // Newly supported short English forms remain explicitly selectable as Hsu.
      key("Tab");
      key("space");
      auto text = ic->inputPanel().preedit().toString();
      FCITX_ASSERT(text == expected);
      expect(text);
      key("Return");
    }
    // English words can overlap with Hsu: Tab must still resolve to Chinese.
    type("can");
    key("Tab");
    key("space");
    auto resolved = ic->inputPanel().preedit().toString();
    FCITX_ASSERT(!resolved.empty() && resolved != "can");
    expect(resolved);
    key("Return");
    type("Pytho");
    key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "Pyth");
    key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    type("API");
    expect("API");
    key("Return");
    // A Chinese syllable followed by English must retain commit order,
    // even if switching input methods is configured to discard preedit.
    RawConfig config;
    config.setValueByPath("SwitchInputMethodBehavior", "Clear");
    engine->setConfig(config);
    type("fa");
    key("Tab");
    key("space");
    const auto chinese = ic->inputPanel().preedit().toString();
    FCITX_ASSERT(!chinese.empty() && chinese != "fa");
    type("Python");
    expect(chinese);
    expect("Python ");
    key("space");
    type("fa");
    key("Tab");
    key("space");
    const auto nextChinese = ic->inputPanel().preedit().toString();
    FCITX_ASSERT(!nextChinese.empty());
    expect(nextChinese);
    key("Return");
    // Tab explicitly resolves an ambiguous word as Hsu, without a mode switch.
    type("git");
    key("Tab");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() != "git");
    key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    // Incomplete English prefix must fall back to Chinese on space.
    type("py");
    key("space");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() != "py");
    key("Escape");
    config.setValueByPath("SwitchInputMethodBehavior",
                          "Commit default selection");
    engine->setConfig(config);
    type("Linux");
    expect("Linux");
    key("Control+space");
    // A user dictionary edit must be picked up when activating again.
    std::ofstream(userConfig / "english.txt") << "activationsentinel\n";
    key("Control+space");
    type("activationsentinel");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "activationsentinel");
    expect("activationsentinel ");
    key("space");
    // Physical Caps Lock state must preserve uppercase letters.
    for (char c : std::string("ENGLISH")) {
      frontend->call<ITestFrontend::sendKeyEvent>(uuid, Key(static_cast<KeySym>(c), KeyState::CapsLock), false);
    }
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "ENGLISH");
    expect("ENGLISH "); key("space");
    // Exercise the supported 64-letter custom-word boundary end to end.
    std::string maxWord(64, 'a');
    std::ofstream(userConfig / "english.txt") << maxWord << "\n";
    engine->reloadConfig();
    type(maxWord);
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == maxWord);
    expect(maxWord + " "); key("space");
    for (auto policy : {"Clear", "Commit default selection", "Commit current preedit"}) {
      RawConfig switchConfig;
      switchConfig.setValueByPath("SwitchInputMethodBehavior", policy);
      engine->setConfig(switchConfig);
      type("eng");
      if (std::string(policy) != "Clear") { expect("eng"); }
      key("Control+space");
      key("Control+space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
    FCITX_ASSERT(actualCommits == expectedCommits)
        << "Expected " << expectedCommits.size() << " commits, observed " << actualCommits.size();
    std::cout << "Verified ordered commits: " << actualCommits.size() << std::endl;
    instance.exit();
  });
  instance.exec();
}
