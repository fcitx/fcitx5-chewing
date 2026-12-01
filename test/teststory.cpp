// SPDX-License-Identifier: LGPL-2.1-or-later
#include "testdir.h"
#include "testfrontend_public.h"
#include <fcitx-utils/eventdispatcher.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/testing.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
using namespace fcitx;
std::string read(const std::filesystem::path &path) {
  std::ifstream in(path); FCITX_ASSERT(in.good()) << path;
  return {std::istreambuf_iterator<char>(in), {}};
}
std::string normalize(const std::string &source) {
  std::istringstream in(source); std::string result, token;
  while (in >> token) { result += token + " "; }
  return result;
}
int main() {
  Log::setLogRule("default=1");
  const auto root = std::filesystem::path(TESTING_BINARY_DIR) / "story-fixture";
  std::filesystem::remove_all(root);
  setupTestingEnvironment(TESTING_BINARY_DIR, {TESTING_BINARY_DIR "/src"}, {TESTING_BINARY_DIR "/test"});
  setenv("MIXED_CHEWING_DATA_HOME", (root / "data").c_str(), 1);
  setenv("FCITX_CONFIG_HOME", (root / "config").c_str(), 1);
  std::filesystem::create_directories(root / "config/mixed-chewing");
  // Use the embedded vocabulary, not a test-only personal dictionary.
  char a[]="teststory", b[]="--disable=all", c[]="--enable=testim,testfrontend,mixedchewing";
  char *argv[]={a,b,c}; Instance instance(3,argv);
  instance.addonManager().registerDefaultLoader(nullptr);
  instance.eventDispatcher().schedule([&]() {
    auto group=instance.inputMethodManager().currentGroup();
    group.inputMethodList().clear();
    group.inputMethodList().emplace_back("keyboard-us");
    group.inputMethodList().emplace_back("mixed-chewing");
    group.setDefaultInputMethod(""); instance.inputMethodManager().setGroup(group);
    auto *frontend=instance.addonManager().addon("testfrontend");
    auto uuid=frontend->call<ITestFrontend::createInputContext>("story-test");
    auto *ic=instance.inputContextManager().findByUUID(uuid);
    std::string delivered;
    // Accept arbitrary commit chunking in TestFrontend; verify the complete
    // delivered client document against independent source text below.
    auto watcher=instance.watchEvent(EventType::InputContextCommitString,
      EventWatcherPhase::PreInputMethod,[&](Event &e) {
        auto text=static_cast<CommitStringEvent &>(e).text();
        delivered+=text;
        frontend->call<ITestFrontend::pushCommitExpectation>(text);
      });
    frontend->call<ITestFrontend::sendKeyEvent>(uuid,Key("Control+space"),false);
    for (const auto file : {"carroll-alice.txt", "chesterton-brown.txt"}) {
      auto expected=normalize(read(std::filesystem::path(TESTING_SOURCE_DIR)/"test/corpora"/file));
      delivered.clear();
      for (unsigned char ch : expected) {
        FCITX_ASSERT(ch<128);
        const bool accepted=frontend->call<ITestFrontend::sendKeyEvent>(uuid,Key(static_cast<KeySym>(ch)),false);
        if (!accepted) { delivered+=static_cast<char>(ch); }
      }
      if (delivered!=expected) {
        size_t i=0;
        while(i<delivered.size()&&i<expected.size()&&delivered[i]==expected[i])++i;
        std::cerr<<file<<" mismatch at "<<i<<" expected: "<<expected.substr(i,100)
                 <<" actual: "<<delivered.substr(i,100)<<std::endl;
      }
      FCITX_ASSERT(delivered==expected) << file;
      FCITX_ASSERT(ic->inputPanel().preedit().empty());
      std::cout<<file<<": "<<expected.size()<<" normalized ASCII characters verified"<<std::endl;
    }
    instance.exit();
  });
  instance.exec();
}
