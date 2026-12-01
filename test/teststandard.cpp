// SPDX-License-Identifier: LGPL-2.1-or-later
#include "testdir.h"
#include "standardwords.h"
#include <chewing.h>
#include <sstream>
#include <vector>
#include <iostream>
#include <memory>
#include <fcitx-config/rawconfig.h>
#include "testfrontend_public.h"
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/inputmethodengine.h>
#include <filesystem>
using namespace fcitx;
int main() {
  Log::setLogRule("default=1");
  const auto root=std::filesystem::path(TESTING_BINARY_DIR)/"standard-fixture";
  std::filesystem::remove_all(root);
  setupTestingEnvironment(TESTING_BINARY_DIR,{TESTING_BINARY_DIR "/src"},{TESTING_BINARY_DIR "/test"});
  setenv("MIXED_CHEWING_DATA_HOME",(root/"data").c_str(),1);
  setenv("FCITX_CONFIG_HOME",(root/"config").c_str(),1);
  char a[]="teststandard",b[]="--disable=all",c[]="--enable=testim,testfrontend,mixedchewing";
  char *argv[]={a,b,c};Instance instance(3,argv);
  instance.addonManager().registerDefaultLoader(nullptr);
  std::vector<std::string> actualCommits, expectedCommits;
  auto watcher = instance.watchEvent(
      EventType::InputContextCommitString, EventWatcherPhase::PreInputMethod,
      [&](Event &event) {
        actualCommits.push_back(static_cast<CommitStringEvent &>(event).text());
      });
  instance.eventDispatcher().schedule([&]() {
    auto group=instance.inputMethodManager().currentGroup();
    group.inputMethodList().clear();
    group.inputMethodList().emplace_back("keyboard-us");
    group.inputMethodList().emplace_back("mixed-chewing");
    group.setDefaultInputMethod("");instance.inputMethodManager().setGroup(group);
    auto *frontend=instance.addonManager().addon("testfrontend");
    auto uuid=frontend->call<ITestFrontend::createInputContext>("context-test");
    auto *ic=instance.inputContextManager().findByUUID(uuid);
    auto key=[&](const char *s){return frontend->call<ITestFrontend::sendKeyEvent>(uuid,Key(s),false);};
    auto type=[&](const std::string &s){for(unsigned char c:s)frontend->call<ITestFrontend::sendKeyEvent>(uuid,Key(static_cast<KeySym>(c)),false);};
    auto expect=[&](const std::string &s){expectedCommits.push_back(s);frontend->call<ITestFrontend::pushCommitExpectation>(s);};
    key("Control+space");
    auto *engine=instance.inputMethodEngine(ic);
    auto reset=[&](){InputContextEvent e(ic,EventType::InputContextReset);engine->reset(*instance.inputMethodEntry(ic),e);};
    RawConfig config;
    config.setValueByPath("Layout", "Default Keyboard");
    engine->setConfig(config);
    auto chinese = [&](const std::string &keys, const std::string &expected) {
      reset(); type(keys);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == expected)
          << keys << ": " << ic->inputPanel().preedit().toString() << " vs " << expected;
      expect(expected); key("Return");
    };
    chinese("su3cl3", "你好");
    chinese("ji3", "我");
    // Compare native libchewing at every valid generated tone boundary.
    const auto userdb = (root / "oracle.sqlite3").string();
    std::unique_ptr<ChewingContext, decltype(&chewing_delete)> oracle(
        chewing_new2(nullptr, userdb.c_str(), nullptr, nullptr), chewing_delete);
    FCITX_ASSERT(oracle);
    chewing_set_KBType(oracle.get(), chewing_KBStr2Num("KB_DEFAULT"));
    size_t syllables = 0;
    for (char initial : std::string(" 1qaz2wsxedcrfv5tgbyhn")) {
      for (char medial : std::string(" ujm")) {
        for (char final : std::string(" 8ik,9ol.0p;/-")) {
          for (char tone : std::string(" 3467")) {
            std::string keys;
            for (char c : {initial, medial, final}) if (c != ' ') keys += c;
            if (keys.empty()) continue;
            keys += tone;
            chewing_Reset(oracle.get());
            for (char c : keys) {
              if (c == ' ') chewing_handle_Space(oracle.get());
              else chewing_handle_Default(oracle.get(), c);
            }
            if (!chewing_buffer_Check(oracle.get()) || chewing_bopomofo_Check(oracle.get())) continue;
            char *buffer = chewing_buffer_String(oracle.get());
            std::string expected(buffer); chewing_free(buffer);
            reset();
            if (tone == ' ') {
              type(keys.substr(0, keys.size() - 1)); key("Tab"); key("space");
            } else type(keys);
            FCITX_ASSERT(ic->inputPanel().preedit().toString() == expected)
                << keys << ": " << ic->inputPanel().preedit().toString() << " vs native " << expected;
            ++syllables;
          }
        }
      }
    }
    FCITX_ASSERT(syllables > 500);
    std::cout << "Standard Zhuyin native tone comparisons: " << syllables << std::endl;
    reset();
    // All standard English forms remain typable on the standard layout too.
    type("English"); expect("English "); key("space");
    std::istringstream words{std::string(standardEnglishWords)};
    std::string word;
    size_t count = 0;
    while (words >> word) {
      type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word) << word;
      expect(word + " "); key("space");
      FCITX_ASSERT(ic->inputPanel().preedit().empty()) << word;
      ++count;
    }
    FCITX_ASSERT(count == 107648);
    for (auto word : {"python3", "win11", "abc123", "B2B", "GPT4o", "ICCP104", "Sup3", "A1b2"}) {
      reset(); type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word) << word;
      expect(std::string(word) + " "); key("space");
    }
    reset(); type("English"); expect("English "); key("space");
    for (auto word : {"tea's", "don't", "I'm", "is"}) {
      type(word); expect(std::string(word) + " "); key("space");
    }
    type("desktop"); expect("desktop,"); key("comma");
    type("words"); expect("words."); key("period");
    reset(); type("python312"); key("BackSpace"); key("BackSpace"); key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "python");
    key("Escape"); FCITX_ASSERT(ic->inputPanel().preedit().empty());
    // English context must not swallow the tone of the next Chinese syllable.
    type("English"); expect("English "); key("space");
    type("su3"); FCITX_ASSERT(ic->inputPanel().preedit().toString() == "你");
    expect("你"); key("Return");
    type("English"); expect("English "); key("space");
    chewing_Reset(oracle.get());
    for (char c : std::string("1u3")) chewing_handle_Default(oracle.get(), c);
    char *nativeBuffer = chewing_buffer_String(oracle.get());
    std::string nativeChinese(nativeBuffer); chewing_free(nativeBuffer);
    key("Tab"); type("1u3");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == nativeChinese);
    expect(nativeChinese); key("Return");
    reset(); type("to"); key("space");
    FCITX_ASSERT(ic->inputPanel().candidateList()); expect("to "); key("2");
    reset(); type("su"); key("Tab"); key("3");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "你");
    key("space");
    FCITX_ASSERT(ic->inputPanel().candidateList());
    key("1"); FCITX_ASSERT(!ic->inputPanel().preedit().empty());
    reset();
    // Selecting standard layout must not change the Hsu layout setting/value.
    config.setValueByPath("Layout", "Hsu's Keyboard"); engine->setConfig(config);
    type("fa"); key("Tab"); key("space");
    FCITX_ASSERT(ic->inputPanel().preedit().toString() == "非");
    expect("非"); key("Return");
    FCITX_ASSERT(actualCommits == expectedCommits);
    instance.exit();
  });
  instance.exec();
}
