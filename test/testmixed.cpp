// SPDX-License-Identifier: LGPL-2.1-or-later
#include "testdir.h"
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
using namespace fcitx;
int main() {
  std::filesystem::remove_all(TESTING_BINARY_DIR "/isolated-testmixed.cpp");
  setupTestingEnvironment(TESTING_BINARY_DIR, {TESTING_BINARY_DIR "/src"},
                          {TESTING_BINARY_DIR "/test"});

  setenv("MIXED_CHEWING_DATA_HOME",
         TESTING_BINARY_DIR "/isolated-testmixed.cpp/data", 1);
  setenv("FCITX_CONFIG_HOME",
         TESTING_BINARY_DIR "/isolated-testmixed.cpp/config", 1);

  char a[] = "testmixed", b[] = "--disable=all",
       c[] = "--enable=testim,testfrontend,mixedchewing";
  char *argv[] = {a, b, c};
  Instance instance(3, argv);
  instance.addonManager().registerDefaultLoader(nullptr);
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
      frontend->call<ITestFrontend::pushCommitExpectation>(s);
    };
    FCITX_ASSERT(key("Control+space"));
    FCITX_ASSERT(instance.inputMethod(ic) == "mixed-chewing");
    for (auto word : {"Python", "API", "Linux", "python", "git"}) {
      type(word);
      FCITX_ASSERT(ic->inputPanel().preedit().toString() == word);
      expect(std::string(word) + " ");
      FCITX_ASSERT(key("space"));
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
    }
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
    key("space");
    const auto chinese = ic->inputPanel().preedit().toString();
    FCITX_ASSERT(!chinese.empty() && chinese != "fa");
    type("Python");
    expect(chinese);
    expect("Python ");
    key("space");
    type("fa");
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
    instance.exit();
  });
  instance.exec();
}
