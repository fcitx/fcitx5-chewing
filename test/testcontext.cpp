// SPDX-License-Identifier: LGPL-2.1-or-later
#include "testdir.h"
#include "englishcontext.h"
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
  EnglishContext context;
  FCITX_ASSERT(!context.preferEnglish("to"));
  FCITX_ASSERT(context.preferEnglish("a1"));
  FCITX_ASSERT(context.preferEnglish("I"));
  context.english("want"); FCITX_ASSERT(context.preferEnglish("to"));
  context.english("to"); FCITX_ASSERT(context.preferEnglish("go"));
  context.clear(); FCITX_ASSERT(!context.preferEnglish("go"));
  Log::setLogRule("default=1");
  const auto root=std::filesystem::path(TESTING_BINARY_DIR)/"context-fixture";
  std::filesystem::remove_all(root);
  setupTestingEnvironment(TESTING_BINARY_DIR,{TESTING_BINARY_DIR "/src"},{TESTING_BINARY_DIR "/test"});
  setenv("MIXED_CHEWING_DATA_HOME",(root/"data").c_str(),1);
  setenv("FCITX_CONFIG_HOME",(root/"config").c_str(),1);
  char a[]="testcontext",b[]="--disable=all",c[]="--enable=testim,testfrontend,mixedchewing";
  char *argv[]={a,b,c};Instance instance(3,argv);
  instance.addonManager().registerDefaultLoader(nullptr);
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
    auto expect=[&](const std::string &s){frontend->call<ITestFrontend::pushCommitExpectation>(s);};
    key("Control+space");
    auto *engine=instance.inputMethodEngine(ic);
    auto reset=[&](){InputContextEvent e(ic,EventType::InputContextReset);engine->reset(*instance.inputMethodEntry(ic),e);};
    type("["); key("BackSpace");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    type("\""); key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    type("eng");key("Control+c");
    FCITX_ASSERT(ic->inputPanel().preedit().toString()=="eng");
    key("Escape");
    reset(); type("iccp"); expect("iccp "); key("space");
    FCITX_ASSERT(!ic->inputPanel().candidateList());
    reset(); type("a1"); expect("a1 "); key("space");
    FCITX_ASSERT(!ic->inputPanel().candidateList());
    reset();
    // Neutral short word: two interpretations, Chinese first, explicit English.
    type("to"); key("space");
    FCITX_ASSERT(ic->inputPanel().candidateList());
    FCITX_ASSERT(ic->inputPanel().candidateList()->size()==2);
    FCITX_ASSERT(ic->inputPanel().candidateList()->cursorIndex()==0);
    expect("to ");key("2");
    // The preceding English word is sufficient evidence for another short word.
    type("go");expect("go ");key("space");
    FCITX_ASSERT(!ic->inputPanel().candidateList());
    reset();
    type("to"); key("space");key("Right");
    FCITX_ASSERT(ic->inputPanel().candidateList()->cursorIndex()==1);
    expect("to ");key("Return");
    reset();
    type("to");key("space");expect("to ");
    auto list = std::dynamic_pointer_cast<CommonCandidateList>(ic->inputPanel().candidateList());
    list->setCursorIndex(1); key("Return");
    reset();
    type("to");key("space");expect("to ");
    ic->inputPanel().candidateList()->candidate(1).select(ic);
    reset();
    // Tab preserves the native Hsu interpretation for overlapping short words.
    type("go"); key("space");key("1");
    FCITX_ASSERT(ic->inputPanel().preedit().toString()=="勾");
    expect("勾");key("Return");
    // Chinese evidence clears the preceding English preference.
    type("Python");expect("Python ");key("space");
    type("fa");key("Tab");key("space");
    FCITX_ASSERT(ic->inputPanel().preedit().toString()=="非");
    expect("非");key("Return");
    type("to");key("space");
    FCITX_ASSERT(ic->inputPanel().candidateList());
    key("Escape");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    reset();
    for(auto word:{"I","want","to","go"}){type(word);expect(std::string(word)+" ");key("space");}
    // Input-method switches must not carry the preference into a new session.
    key("Control+space");key("Control+space");
    type("to");key("space");FCITX_ASSERT(ic->inputPanel().candidateList());key("Escape");
    reset();
    type("English"); expect("English"); key("Left");
    FCITX_ASSERT(ic->inputPanel().preedit().empty());
    type("to");key("space");FCITX_ASSERT(ic->inputPanel().candidateList());key("Escape");
    type("English");expect("English ");key("space");
    key("BackSpace");
    type("to");key("space");FCITX_ASSERT(ic->inputPanel().candidateList());key("Escape");
    type("English");expect("English ");key("space");
    key("Control+v");
    type("to");key("space");FCITX_ASSERT(ic->inputPanel().candidateList());key("Escape");
    type("English");expect("English ");key("space");
    const auto second=frontend->call<ITestFrontend::createInputContext>("another-app");
    auto *secondIC=instance.inputContextManager().findByUUID(second);
    if(instance.inputMethod(secondIC)!="mixed-chewing") {
      frontend->call<ITestFrontend::sendKeyEvent>(second,Key("Control+space"),false);
    }
    for(char c:std::string("to")) frontend->call<ITestFrontend::sendKeyEvent>(second,Key(static_cast<KeySym>(c)),false);
    frontend->call<ITestFrontend::sendKeyEvent>(second,Key("space"),false);
    FCITX_ASSERT(secondIC->inputPanel().candidateList());
    FCITX_ASSERT(secondIC->inputPanel().candidateList()->size()==2);
    frontend->call<ITestFrontend::sendKeyEvent>(second,Key("Escape"),false);
    instance.exit();
  });
  instance.exec();
}
