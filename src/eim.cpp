/*
 * SPDX-FileCopyrightText: 2012~2012 Tai-Lin Chu <tailinchu@gmail.com>
 * SPDX-FileCopyrightText: 2012~2017 CSSlayer <wengxt@gmail.com>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 */
#include "eim.h"
#include <array>
#include <chewing.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <fcitx-config/iniparser.h>
#include <fcitx-utils/capabilityflags.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/keysym.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/standardpaths.h>
#include <fcitx-utils/textformatflags.h>
#include <fcitx-utils/utf8.h>
#include <fcitx/addoninstance.h>
#include <fcitx/candidatelist.h>
#include <fcitx/event.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>
#include <fcitx/statusarea.h>
#include <fcitx/text.h>
#include <fcitx/userinterface.h>
#include <fcitx/userinterfacemanager.h>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

FCITX_DEFINE_LOG_CATEGORY(chewing_log, "chewing");
#define CHEWING_DEBUG() FCITX_LOGC(chewing_log, Debug)

namespace fcitx {

namespace {

// Conservative standard-Zhuyin shape: consonant, medial, final, in order.
// A plausible Chinese syllable keeps its tone keys even if it is also English
// (for example sup3). Capitals or Tab let the user state the intended language.
bool standardZhuyinSyllable(std::string_view keys) {
  if (keys.empty()) return false;
  int previous = -1;
  for (char c : keys) {
    int category = -1;
    if (std::string_view("1qaz2wsxedcrfv5tgbyhn").find(c) != std::string_view::npos) category = 0;
    else if (std::string_view("ujm").find(c) != std::string_view::npos) category = 1;
    else if (std::string_view("8ik,9ol.0p;/-").find(c) != std::string_view::npos) category = 2;
    if (category <= previous) return false;
    previous = category;
  }
  return true;
}

bool changesClientText(const Key &key) {
  if (!key.states().test(KeyState::Ctrl)) return false;
  auto sym = static_cast<unsigned int>(key.sym());
  if (sym >= 'A' && sym <= 'Z') sym += 'a' - 'A';
  return sym == 'v' || sym == 'x' || sym == 'z' || sym == 'y';
}

constexpr int CHEWING_MAX_LEN = 18;

constexpr auto builtin_selectkeys = std::to_array<std::string_view>({
    "1234567890",
    "asdfghjkl;",
    "asdfzxcv89",
    "asdfjkl789",
    "aoeuhtn789",
    "1234qweras",
    "dstnaeo789",
});

static_assert(builtin_selectkeys.size() ==
                  MixedChewingSelectionKeyI18NAnnotation::enumLength,
              "Enum mismatch");

#define DEFINE_SAFE_CHEWING_STRING_GETTER(NAME)                                \
  static inline std::string safeMixedChewing_##NAME##_String(                  \
      ChewingContext *ctx) {                                                   \
    if (chewing_##NAME##_Check(ctx)) {                                         \
      return chewing_##NAME##_String_static(ctx);                              \
    }                                                                          \
    return "";                                                                 \
  }

DEFINE_SAFE_CHEWING_STRING_GETTER(aux);
DEFINE_SAFE_CHEWING_STRING_GETTER(buffer);
DEFINE_SAFE_CHEWING_STRING_GETTER(bopomofo);
DEFINE_SAFE_CHEWING_STRING_GETTER(commit);

class LanguageCandidateWord : public CandidateWord {
public:
  LanguageCandidateWord(MixedChewingEngine *engine, bool english, std::string text)
      : CandidateWord(Text(std::move(text))), engine_(engine), english_(english) {}
  void select(InputContext *ic) const override { engine_->chooseLanguage(ic, english_); }
private:
  MixedChewingEngine *engine_;
  bool english_;
};

class MixedChewingCandidateWord : public CandidateWord {
public:
  MixedChewingCandidateWord(MixedChewingEngine *engine, std::string str,
                            int index)
      : CandidateWord(Text(std::move(str))), engine_(engine), index_(index) {}

  void select(InputContext *inputContext) const override {
    auto *ctx = engine_->context();
    auto pageSize = chewing_get_candPerPage(ctx);
    int page = (index_ / pageSize) + chewing_cand_CurrentPage(ctx);
    int off = index_ % pageSize;
    if (page < 0 || page >= chewing_cand_TotalPage(ctx)) {
      return;
    }
    int lastPage = chewing_cand_CurrentPage(ctx);
    while (page != chewing_cand_CurrentPage(ctx)) {
      if (page < chewing_cand_CurrentPage(ctx)) {
        chewing_handle_Left(ctx);
      }
      if (page > chewing_cand_CurrentPage(ctx)) {
        chewing_handle_Right(ctx);
      }
      /* though useless, but take care if there is a bug cause freeze */
      if (lastPage == chewing_cand_CurrentPage(ctx)) {
        break;
      }
      lastPage = chewing_cand_CurrentPage(ctx);
    }
    chewing_handle_Default(ctx, builtin_selectkeys[static_cast<int>(
                                    *engine_->config().SelectionKey)][off]);

    if (chewing_keystroke_CheckIgnore(ctx)) {
      return;
    }

    if (chewing_commit_Check(ctx)) {
      inputContext->commitString(safeMixedChewing_commit_String(ctx));
    }
    engine_->updateUI(inputContext);
  }

private:
  MixedChewingEngine *engine_;
  int index_;
};

class MixedChewingCandidateList : public CandidateList,
                                  public PageableCandidateList,
                                  public CursorMovableCandidateList,
                                  public CursorModifiableCandidateList {
public:
  MixedChewingCandidateList(MixedChewingEngine *engine, InputContext *ic)
      : engine_(engine), ic_(ic) {
    setPageable(this);
    setCursorMovable(this);
    setCursorModifiable(this);

    fillCandidate();
  }

  const Text &label(int idx) const override {
    if (idx < 0 || idx >= size()) {
      throw std::invalid_argument("Invalid index");
    }
    return labels_[idx];
  }
  const CandidateWord &candidate(int idx) const override {
    if (idx < 0 || idx >= size()) {
      throw std::invalid_argument("Invalid index");
    }
    return *candidateWords_[idx];
  }

  void fillCandidate() {
    auto *ctx = engine_->context();
    candidateWords_.clear();
    labels_.clear();
    cursor_ = 0;

    int index = 0;
    // get candidate word
    int pageSize = chewing_cand_ChoicePerPage(ctx);
    if (pageSize <= 0) {
      return;
    }
    chewing_cand_Enumerate(ctx);
    while (chewing_cand_hasNext(ctx) && index < pageSize) {
      candidateWords_.emplace_back(std::make_unique<MixedChewingCandidateWord>(
          engine_, chewing_cand_String_static(ctx), index));
      if (index < 10) {
        const char label[] = {builtin_selectkeys[static_cast<int>(
                                  *engine_->config().SelectionKey)][index],
                              '.', '\0'};
        labels_.emplace_back(label);
      } else {
        labels_.emplace_back();
      }
      index++;
    }
  }

  int size() const override { return candidateWords_.size(); }
  int cursorIndex() const override {
    if (empty() || !*engine_->config().selectCandidateWithArrowKey) {
      return -1;
    }
    return cursor_;
  }
  CandidateLayoutHint layoutHint() const override {
    switch (*engine_->config().CandidateLayout) {
    case MixedChewingCandidateLayout::Horizontal:
      return CandidateLayoutHint::Horizontal;
    case MixedChewingCandidateLayout::Vertical:
      return CandidateLayoutHint::Vertical;
    }
    return CandidateLayoutHint::Horizontal;
  }

  // Need for paging, allow rotating pages.
  bool hasPrev() const override { return true; }
  bool hasNext() const override { return true; }
  void prev() override { paging(true); }
  void next() override { paging(false); }

  bool usedNextBefore() const override { return true; }

  void prevCandidate() override {
    if (cursor_ == 0) {
      prev();
      // We do not reset cursor to the last on purpose.
      // This way it could be easily to change the range of current word.
    } else {
      cursor_ -= 1;
      ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
  }

  void nextCandidate() override {
    if (cursor_ + 1 == size()) {
      next();
      cursor_ = 0;
    } else {
      cursor_ += 1;
      ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
  }

  void setCursorIndex(int cursor) override {
    if (cursor < 0 || cursor >= size()) {
      return;
    }
    cursor_ = cursor;
  }

private:
  void paging(bool prev) {
    if (candidateWords_.empty()) {
      return;
    }

    auto *ctx = engine_->context();
    const int currentPage = chewing_cand_CurrentPage(ctx);
    if (prev) {
      const int hasNext = chewing_cand_list_has_next(ctx);
      const int hasPrev = chewing_cand_list_has_prev(ctx);
      if ((currentPage == 0) && (hasNext == 1 || hasPrev == 1)) {
        chewing_handle_Down(ctx);
      } else {
        chewing_handle_PageUp(ctx);
      }
    } else {
      const int totalPage = chewing_cand_TotalPage(ctx);
      if (currentPage == totalPage - 1) {
        chewing_handle_Down(ctx);
      } else {
        chewing_handle_PageDown(ctx);
      }
    }

    if (chewing_keystroke_CheckAbsorb(ctx)) {
      fillCandidate();
      engine_->updatePreedit(ic_);
      ic_->updatePreedit();
      ic_->updateUserInterface(UserInterfaceComponent::InputPanel);
    }
  }

  MixedChewingEngine *engine_;
  InputContext *ic_;
  std::vector<std::unique_ptr<MixedChewingCandidateWord>> candidateWords_;
  std::vector<Text> labels_;
  int cursor_ = 0;
};

void logger(void * /*context*/, int /*level*/, const char *fmt, ...) {
  if (!chewing_log().checkLogLevel(Debug)) {
    return;
  }
  std::va_list argp;
  va_start(argp, fmt);
  char onechar[1];
  int len = std::vsnprintf(onechar, 1, fmt, argp);
  va_end(argp);
  if (len < 1) {
    return;
  }
  std::vector<char> buf;
  buf.resize(len + 1);
  buf.back() = 0;
  va_start(argp, fmt);
  std::vsnprintf(buf.data(), len, fmt, argp);
  va_end(argp);
  CHEWING_DEBUG() << buf.data();
}

} // namespace

ChewingContext *getChewingContext() {
  const auto &sp = StandardPaths::global();
  // Explicit override also permits fully isolated frontend integration tests.
  const char *overrideDir = std::getenv("MIXED_CHEWING_DATA_HOME");
  const auto root = overrideDir && *overrideDir
                        ? std::filesystem::path(overrideDir)
                        : sp.userDirectory(StandardPathsType::Data);
  if (root.empty()) {
    throw std::runtime_error(
        "Mixed Chewing requires a writable data directory");
  }
  const auto userDir = root / "mixed-chewing";
  std::filesystem::create_directories(userDir);
  const auto userFile = (userDir / "chewing.sqlite3").string();
  const auto dictData =
      sp.locate(StandardPathsType::Data, "libchewing/tsi.dat");
  const auto sysPath = dictData.parent_path().string();
  auto *ctx = chewing_new2(sysPath.empty() ? nullptr : sysPath.c_str(),
                           userFile.c_str(), nullptr, nullptr);
  if (!ctx) {
    throw std::runtime_error("Could not create isolated Mixed Chewing context");
  }
  return ctx;
}

MixedChewingEngine::MixedChewingEngine(Instance *instance)
    : instance_(instance), context_(getChewingContext()) {
  chewing_set_maxChiSymbolLen(context_.get(), CHEWING_MAX_LEN);
  chewing_set_logger(context_.get(), logger, nullptr);
  reloadConfig();
  // Fcitx may bypass the engine for application shortcuts; observe without
  // consuming these events so pasted/undone text cannot leave stale evidence.
  contextKeyWatcher_ = instance_->watchEvent(
      EventType::InputContextKeyEvent, EventWatcherPhase::PreInputMethod,
      [this](Event &event) {
        auto &keyEvent = static_cast<KeyEvent &>(event);
        const auto key = keyEvent.key();
        if (keyEvent.isRelease() ||
            instance_->inputMethod(keyEvent.inputContext()) != "mixed-chewing") return;
        if (changesClientText(key)) {
          englishContext_.clear();
        }
      });
}

MixedChewingEngine::~MixedChewingEngine() = default;

void MixedChewingEngine::reloadConfig() {
  readAsIni(config_, "conf/mixed-chewing.conf");
  englishLexicon_.reload();
  populateConfig();
}

void MixedChewingEngine::populateConfig() {
  ChewingContext *ctx = context_.get();

  CHEWING_DEBUG() << "Set layout to: "
                  << builtin_keymaps[static_cast<int>(*config_.Layout)];
  chewing_set_KBType(
      ctx,
      chewing_KBStr2Num(builtin_keymaps[static_cast<int>(*config_.Layout)]));

  chewing_set_ChiEngMode(ctx, CHINESE_MODE);

  int selkey[10];
  for (size_t i = 0; i < 10; i++) {
    selkey[i] = static_cast<unsigned char>(
        builtin_selectkeys[static_cast<int>(*config_.SelectionKey)][i]);
  }

  chewing_set_selKey(ctx, selkey, 10);
  chewing_set_candPerPage(ctx, *config_.PageSize);
  chewing_set_addPhraseDirection(ctx, *config_.AddPhraseForward ? 0 : 1);
  chewing_set_phraseChoiceRearward(ctx, *config_.ChoiceBackward ? 1 : 0);
  chewing_set_autoShiftCur(ctx, *config_.AutoShiftCursor ? 1 : 0);
  chewing_set_spaceAsSelection(ctx, *config_.SpaceAsSelection ? 1 : 0);
  chewing_set_escCleanAllBuf(ctx, 1);
}

void MixedChewingEngine::reset(const InputMethodEntry & /*entry*/,
                               InputContextEvent &event) {
  englishContext_.clear();
  doReset(event);
}

void MixedChewingEngine::doReset(InputContextEvent &event) {
  english_.clear();
  punctuationPrefix_.clear();
  choosingLanguage_ = false;
  choiceEnding_.clear();
  ChewingContext *ctx = context_.get();
  chewing_cand_close(ctx);
  chewing_clean_preedit_buf(ctx);
  chewing_clean_bopomofo_buf(ctx);
  chewing_Reset(ctx);
  updateUI(event.inputContext());
}

void MixedChewingEngine::save() {}

void MixedChewingEngine::activate(const InputMethodEntry & /*entry*/,
                                  InputContextEvent &event) {
  // Switching back or refocusing also picks up user dictionary edits.
  englishLexicon_.reload();
  // Request chttrans.
  // Fullwidth is not required for chewing.
  chttrans();
  auto *inputContext = event.inputContext();
  if (auto *action =
          instance_->userInterfaceManager().lookupAction("chttrans")) {
    inputContext->statusArea().addAction(StatusGroup::InputMethod, action);
  }
  auto *ic = event.inputContext();
  if (!ic_.isNull() && ic_.get() != ic) {
    doReset(event);
  }
  if (ic_.isNull() || ic_.get() != ic) englishContext_.clear();
  ic_ = ic->watch();
}

void MixedChewingEngine::deactivate(const InputMethodEntry &entry,
                                    InputContextEvent &event) {
  if (event.type() == EventType::InputContextSwitchInputMethod) {
    flushBuffer(event);
  } else {
    reset(entry, event);
  }
  englishContext_.clear();
}

bool MixedChewingEngine::handleCandidateKeyEvent(
    const KeyEvent &keyEvent) const {
  auto *ic = keyEvent.inputContext();
  auto candidateList = std::dynamic_pointer_cast<MixedChewingCandidateList>(
      ic->inputPanel().candidateList());
  if (!candidateList) {
    return false;
  }

  const KeyList keypadKeys{Key{FcitxKey_KP_1}, Key{FcitxKey_KP_2},
                           Key{FcitxKey_KP_3}, Key{FcitxKey_KP_4},
                           Key{FcitxKey_KP_5}, Key{FcitxKey_KP_6},
                           Key{FcitxKey_KP_7}, Key{FcitxKey_KP_8},
                           Key{FcitxKey_KP_9}, Key{FcitxKey_KP_0}};
  if (*config_.UseKeypadAsSelectionKey) {
    if (int index = keyEvent.key().keyListIndex(keypadKeys);
        index >= 0 && index < candidateList->size()) {
      candidateList->candidate(index).select(ic);
      return true;
    }
  }

  if (!*config_.selectCandidateWithArrowKey) {
    return false;
  }

  if (keyEvent.key().check(FcitxKey_Right)) {
    if (*config_.CandidateLayout == MixedChewingCandidateLayout::Horizontal) {
      candidateList->nextCandidate();
    } else {
      candidateList->next();
    }
    return true;
  }
  if (keyEvent.key().check(FcitxKey_Left)) {
    if (*config_.CandidateLayout == MixedChewingCandidateLayout::Horizontal) {
      candidateList->prevCandidate();
    } else {
      candidateList->prev();
    }
    return true;
  }
  if (keyEvent.key().check(FcitxKey_Up)) {
    if (*config_.CandidateLayout == MixedChewingCandidateLayout::Horizontal) {
      candidateList->prev();
    } else {
      candidateList->prevCandidate();
    }
    return true;
  }
  if (keyEvent.key().check(FcitxKey_Down)) {
    if (*config_.CandidateLayout == MixedChewingCandidateLayout::Horizontal) {
      candidateList->next();
    } else {
      candidateList->nextCandidate();
    }
    return true;
  }
  if ((keyEvent.key().check(FcitxKey_Return) ||
       keyEvent.key().check(FcitxKey_KP_Enter))) {
    if (int index = candidateList->cursorIndex();
        index >= 0 && index < candidateList->size()) {
      candidateList->candidate(index).select(ic);
    }
    return true;
  }
  if (keyEvent.key().check(FcitxKey_space)) {
    candidateList->next();
    return true;
  }
  return false;
}

void MixedChewingEngine::replayEnglish(const InputMethodEntry &entry,
                                       InputContext *ic) {
  auto pending = std::exchange(punctuationPrefix_, {}) + std::exchange(english_, {});
  choosingLanguage_ = false;
  englishContext_.clear();
  replaying_ = true;
  for (unsigned char c : pending) {
    KeyEvent event(ic, Key(static_cast<KeySym>(c)));
    keyEvent(entry, event);
    // An ignored key must not disappear just because it was buffered.
    if (!event.accepted()) {
      InputContextEvent flush(ic, EventType::InputContextReset);
      flushBuffer(flush);
      ic->commitString(std::string(1, c));
    }
  }
  replaying_ = false;
}

bool MixedChewingEngine::commitEnglish(InputContext *ic, const std::string &ending) {
  auto *ctx = context_.get();
  if (chewing_buffer_Check(ctx)) {
    if (chewing_commit_preedit_buf(ctx) != 0) return false;
    ic->commitString(safeMixedChewing_commit_String(ctx));
  }
  auto word = english_;
  auto prefix = punctuationPrefix_;
  InputContextEvent resetEvent(ic, EventType::InputContextReset);
  doReset(resetEvent);
  englishContext_.english(word);
  ic->commitString(prefix + word + ending);
  updateUI(ic);
  return true;
}

void MixedChewingEngine::chooseLanguage(InputContext *ic, bool english) {
  if (!choosingLanguage_) return;
  auto ending = choiceEnding_;
  choosingLanguage_ = false;
  if (english) { commitEnglish(ic, ending); return; }
  const auto *entry = instance_->inputMethodEntry(ic);
  if (!entry) return;
  ic->inputPanel().setCandidateList(nullptr);
  replayEnglish(*entry, ic);
  // Resolve the same boundary as native Chewing, not as a Latin commit.
  for (unsigned char c : ending) {
    KeyEvent boundary(ic, Key(static_cast<KeySym>(c)));
    replaying_ = true;
    keyEvent(*entry, boundary);
    replaying_ = false;
    if (!boundary.accepted()) ic->commitString(std::string(1, c));
  }
  updateUI(ic);
}

bool MixedChewingEngine::handleMixedKey(const InputMethodEntry &entry, KeyEvent &event) {
  auto *ic = event.inputContext();
  const auto key = event.key();
  const auto sym = key.sym();
  const bool letter = key.isSimple() && ((sym >= 'a' && sym <= 'z') || (sym >= 'A' && sym <= 'Z'));
  // Tab also ends English context before a digit/punctuation-led Chinese syllable.
  if (key.check(FcitxKey_Tab)) {
    englishContext_.clear();
    if (english_.empty() && punctuationPrefix_.empty() && !choosingLanguage_ &&
        !chewing_bopomofo_Check(context_.get()) &&
        !chewing_buffer_Check(context_.get()) && !ic->inputPanel().candidateList()) {
      event.filterAndAccept();
      return true;
    }
  }
  // Modifier-only events and application shortcuts do not decide language.
  if (key.isModifier()) return false;
  if (key.hasModifier() && !key.isSimple() && !key.check(FcitxKey_space, KeyState::Shift)) {
    if (changesClientText(key)) {
      englishContext_.clear();
    }
    return false;
  }
  if (!choosingLanguage_ && key.isCursorMove() && !english_.empty() &&
      englishLexicon_.isWord(english_)) {
    if (commitEnglish(ic, "")) { englishContext_.clear(); return false; }
  }
  if (english_.empty() && punctuationPrefix_.empty() &&
      (key.isCursorMove() || key.check(FcitxKey_BackSpace) || key.check(FcitxKey_Delete) ||
       key.check(FcitxKey_Return) || key.check(FcitxKey_KP_Enter))) {
    englishContext_.clear();
  }
  if (!english_.empty() && key.check(FcitxKey_Delete)) return false;
  if (english_.empty() && !punctuationPrefix_.empty()) {
    if (key.check(FcitxKey_BackSpace)) {
      punctuationPrefix_.pop_back(); updateUI(ic); event.filterAndAccept(); return true;
    }
    if (key.check(FcitxKey_Escape)) {
      punctuationPrefix_.clear(); updateUI(ic); event.filterAndAccept(); return true;
    }
    if (key.check(FcitxKey_Tab)) {
      replayEnglish(entry, ic); event.filterAndAccept(); return true;
    }
  }
  if (choosingLanguage_) {
    if (key.check(FcitxKey_1) || key.check(FcitxKey_Tab)) {
      chooseLanguage(ic, false); event.filterAndAccept(); return true;
    }
    if (key.check(FcitxKey_2)) {
      chooseLanguage(ic, true); event.filterAndAccept(); return true;
    }
    if (key.check(FcitxKey_Left) || key.check(FcitxKey_Up) ||
        key.check(FcitxKey_Right) || key.check(FcitxKey_Down)) {
      languageCursor_ = 1 - languageCursor_; updateUI(ic);
      event.filterAndAccept(); return true;
    }
    if (key.check(FcitxKey_Return) || key.check(FcitxKey_KP_Enter) || key.check(FcitxKey_space)) {
      const auto list = ic->inputPanel().candidateList();
      const int cursor = list ? list->cursorIndex() : languageCursor_;
      chooseLanguage(ic, cursor == 1); event.filterAndAccept(); return true;
    }
    choosingLanguage_ = false;
    choiceEnding_.clear();
  }
  const bool noChinese = !chewing_bopomofo_Check(context_.get()) &&
      !chewing_buffer_Check(context_.get()) && !ic->inputPanel().candidateList();
  if (english_.empty()) {
    if (key.isSimple() && !letter && noChinese) {
      const bool ascii = sym >= 0x20 && sym <= 0x7e;
      if (ascii && englishContext_.active()) {
        ic->commitString(std::string(1, static_cast<char>(sym)));
        event.filterAndAccept(); return true;
      }
      const bool opening = sym == '[' || sym == '(' || sym == '{' || sym == '"' || sym == '\'';
      if (opening) {
        punctuationPrefix_ += static_cast<char>(sym);
        updateUI(ic); event.filterAndAccept(); return true;
      }
    }
    if (!letter || chewing_bopomofo_Check(context_.get()) ||
        ic->inputPanel().candidateList() ||
        chewing_cursor_Current(context_.get()) != chewing_buffer_Len(context_.get())) {
      return false;
    }
    if (!englishLexicon_.isPrefix(std::string(1, static_cast<char>(sym)))) {
      if (!punctuationPrefix_.empty()) replayEnglish(entry, ic);
      return false;
    }
  }
  // Standard Zhuyin uses digits for both phonemes and tones. Only an
  // established English word (or an explicit capital) may claim a digit.
  // Plausible lowercase syllables such as su3 / ji3 / sup3 stay native.
  const bool standardLayout = *config_.Layout == MixedChewingLayout::Default;
  const bool capitalized = !english_.empty() && english_.front() >= 'A' && english_.front() <= 'Z';
  const bool identifierStarted = english_.find_first_of("0123456789") != std::string::npos;
  const bool standardIdentifier = standardLayout && !english_.empty() &&
      (identifierStarted || capitalized ||
       (!standardZhuyinSyllable(english_) && englishLexicon_.isWord(english_)));
  // A digit can extend an English preedit, never an active native candidate list.
  const bool hsuLayout = *config_.Layout == MixedChewingLayout::Hsu ||
      *config_.Layout == MixedChewingLayout::DvorakHsu;
  const bool digit = (hsuLayout || standardIdentifier) && !english_.empty() && key.isSimple() && sym >= '0' && sym <= '9';
  const bool apostrophe = !english_.empty() && key.check(FcitxKey_apostrophe) &&
      englishLexicon_.isPrefix(english_ + "'");
  if (letter || apostrophe || digit) {
    english_ += static_cast<char>(sym);
    if (!englishLexicon_.isPrefix(english_)) replayEnglish(entry, ic);
    else updateUI(ic);
    event.filterAndAccept(); return true;
  }
  if (key.check(FcitxKey_BackSpace)) {
    if (!english_.empty()) english_.pop_back();
    else if (!punctuationPrefix_.empty()) punctuationPrefix_.pop_back();
    updateUI(ic); event.filterAndAccept(); return true;
  }
  if (key.check(FcitxKey_Escape)) {
    english_.clear(); punctuationPrefix_.clear();
    updateUI(ic); event.filterAndAccept(); return true;
  }
  if (key.check(FcitxKey_Tab)) {
    replayEnglish(entry, ic); event.filterAndAccept(); return true;
  }
  // A trailing apostrophe can close a quote rather than begin a possessive.
  if (!english_.empty() && english_.back() == '\'' && !letter &&
      englishLexicon_.isWord(english_.substr(0, english_.size() - 1))) {
    english_.pop_back();
    if (commitEnglish(ic, "'")) {
      return handleMixedKey(entry, event);
    }
  }
  if (standardLayout && !english_.empty() &&
      !capitalized && !englishContext_.active() && key.isSimple() &&
      standardZhuyinSyllable(english_ + static_cast<char>(sym)) &&
      (sym == ',' || sym == '.' || sym == ';' || sym == '/' || sym == '-')) {
    replayEnglish(entry, ic);
    return false;
  }
  const bool punctuation = key.isSimple() && sym >= 0x21 && sym <= 0x7e &&
      !((sym >= 'a' && sym <= 'z') || (sym >= 'A' && sym <= 'Z') || (sym >= '0' && sym <= '9'));
  if ((key.check(FcitxKey_space) || key.check(FcitxKey_Return) ||
       key.check(FcitxKey_KP_Enter) || punctuation) && englishLexicon_.isWord(english_)) {
    const auto ending = key.check(FcitxKey_space) ? std::string(" ") :
        (punctuation ? std::string(1, static_cast<char>(sym)) : std::string{});
    if (!englishContext_.preferEnglish(english_)) {
      choosingLanguage_ = true; choiceEnding_ = ending; languageCursor_ = 0;
      updateUI(ic); event.filterAndAccept(); return true;
    }
    if (commitEnglish(ic, ending)) { event.filterAndAccept(); return true; }
  }
  if (!english_.empty() || !punctuationPrefix_.empty()) replayEnglish(entry, ic);
  return false;
}

void MixedChewingEngine::keyEvent(const InputMethodEntry &entry,
                                  KeyEvent &keyEvent) {
  if (keyEvent.isRelease()) {
    return;
  }
  auto *ctx = context_.get();
  auto *ic = keyEvent.inputContext();

  if (!replaying_ && handleMixedKey(entry, keyEvent)) {
    return;
  }
  chewing_set_easySymbolInput(ctx, 0);
  CHEWING_DEBUG() << "KeyEvent: " << keyEvent.key().toString();

  if (handleCandidateKeyEvent(keyEvent)) {
    keyEvent.filterAndAccept();
    return;
  }

  int chewingReturnValue = 0;
  if (keyEvent.key().check(FcitxKey_space)) {
    chewingReturnValue = chewing_handle_Space(ctx);
  } else if (keyEvent.key().check(FcitxKey_Tab)) {
    chewingReturnValue = chewing_handle_Tab(ctx);
  } else if (keyEvent.key().isSimple()) {
    if (keyEvent.rawKey().states().test(KeyState::Shift)) {
      chewing_set_easySymbolInput(ctx, *config_.EasySymbolInput ? 1 : 0);
    }
    int scan_code = keyEvent.key().sym() & 0xff;
    if (*config_.Layout == MixedChewingLayout::HanYuPinYin) {
      auto zuin = safeMixedChewing_bopomofo_String(ctx);
      // Workaround a bug in libchewing fixed in 2017 but never has
      // stable release.
      if (zuin.size() >= 9) {
        keyEvent.filterAndAccept();
        return;
      }
    }
    chewingReturnValue = chewing_handle_Default(ctx, scan_code);
    chewing_set_easySymbolInput(ctx, 0);
  } else if (keyEvent.key().check(FcitxKey_BackSpace)) {
    if ((chewing_buffer_Check(ctx)) == 0 &&
        (chewing_bopomofo_Check(ctx) == 0)) {
      return;
    }
    chewingReturnValue = chewing_handle_Backspace(ctx);
    if ((chewing_buffer_Check(ctx)) == 0 &&
        (chewing_bopomofo_Check(ctx) == 0)) {
      keyEvent.filterAndAccept();
      reset(entry, keyEvent);
      return;
    }
  } else if (keyEvent.key().check(FcitxKey_Escape)) {
    chewingReturnValue = chewing_handle_Esc(ctx);
  } else if (keyEvent.key().check(FcitxKey_Delete)) {
    if ((chewing_buffer_Check(ctx)) == 0 &&
        (chewing_bopomofo_Check(ctx) == 0)) {
      return;
    }
    chewingReturnValue = chewing_handle_Del(ctx);
    if ((chewing_buffer_Check(ctx)) == 0 &&
        (chewing_bopomofo_Check(ctx) == 0)) {
      keyEvent.filterAndAccept();
      reset(entry, keyEvent);
      return;
    }
  } else if (keyEvent.key().check(FcitxKey_Up)) {
    chewingReturnValue = chewing_handle_Up(ctx);
  } else if (keyEvent.key().check(FcitxKey_Down)) {
    chewingReturnValue = chewing_handle_Down(ctx);
  } else if (keyEvent.key().check(FcitxKey_Page_Down)) {
    chewingReturnValue = chewing_handle_PageDown(ctx);
  } else if (keyEvent.key().check(FcitxKey_Page_Up)) {
    chewingReturnValue = chewing_handle_PageUp(ctx);
  } else if (keyEvent.key().check(FcitxKey_Right)) {
    chewingReturnValue = chewing_handle_Right(ctx);
  } else if (keyEvent.key().check(FcitxKey_Left)) {
    chewingReturnValue = chewing_handle_Left(ctx);
  } else if (keyEvent.key().check(FcitxKey_Home)) {
    chewingReturnValue = chewing_handle_Home(ctx);
  } else if (keyEvent.key().check(FcitxKey_End)) {
    chewingReturnValue = chewing_handle_End(ctx);
  } else if (keyEvent.key().check(FcitxKey_space, KeyState::Shift)) {
    chewingReturnValue = chewing_handle_ShiftSpace(ctx);
  } else if (keyEvent.key().check(FcitxKey_Left, KeyState::Shift)) {
    chewingReturnValue = chewing_handle_ShiftLeft(ctx);
  } else if (keyEvent.key().check(FcitxKey_Right, KeyState::Shift)) {
    chewingReturnValue = chewing_handle_ShiftRight(ctx);
  } else if ((keyEvent.key().check(FcitxKey_Return) ||
              keyEvent.key().check(FcitxKey_KP_Enter))) {
    chewingReturnValue = chewing_handle_Enter(ctx);
  } else if (keyEvent.key().states() == KeyState::Ctrl &&
             Key(keyEvent.key().sym()).isDigit()) {
    chewingReturnValue = chewing_handle_CtrlNum(ctx, keyEvent.key().sym());
  } else {
    // to do: more chewing_handle
    return;
  }

  CHEWING_DEBUG() << "MixedChewing return value: " << chewingReturnValue;
  if (chewing_keystroke_CheckIgnore(ctx)) {
    CHEWING_DEBUG() << "Keystroke ignored";
    return;
  }
  if (chewing_keystroke_CheckAbsorb(ctx)) {
    CHEWING_DEBUG() << "Keystroke absorbed";
    keyEvent.filterAndAccept();
  }
  if (chewing_buffer_Check(ctx) || chewing_bopomofo_Check(ctx) || chewing_commit_Check(ctx)) {
    englishContext_.clear();
  }
  if (chewing_commit_Check(ctx)) {
    keyEvent.filterAndAccept();
    ic->commitString(safeMixedChewing_commit_String(ctx));
  }
  updateUI(ic);
}

void MixedChewingEngine::filterKey(const InputMethodEntry & /*entry*/,
                                   KeyEvent &keyEvent) {
  if (keyEvent.isRelease()) {
    return;
  }
  auto *ic = keyEvent.inputContext();
  if (ic->inputPanel().candidateList() &&
      (keyEvent.key().isSimple() || keyEvent.key().isCursorMove() ||
       keyEvent.key().check(FcitxKey_space, KeyState::Shift) ||
       keyEvent.key().check(FcitxKey_Tab) ||
       keyEvent.key().check(FcitxKey_Return, KeyState::Shift))) {
    keyEvent.filterAndAccept();
    return;
  }

  if (!ic->inputPanel().candidateList()) {
    // Check if this key will produce something, if so, flush
    if (!keyEvent.key().hasModifier() &&
        Key::keySymToUnicode(keyEvent.key().sym())) {
      flushBuffer(keyEvent);
    }
  }
}

void MixedChewingEngine::updatePreeditImpl(InputContext *ic) {
  if (!english_.empty() || !punctuationPrefix_.empty()) {
    Text preedit(safeMixedChewing_buffer_String(context_.get()) + punctuationPrefix_ + english_,
                 TextFormatFlag::Underline);
    preedit.setCursor(preedit.toString().size());
    if (ic->capabilityFlags().test(CapabilityFlag::Preedit)) {
      ic->inputPanel().setClientPreedit(preedit);
      ic->inputPanel().setPreedit(Text());
    } else {
      ic->inputPanel().setPreedit(preedit);
      ic->inputPanel().setClientPreedit(Text());
    }
    ic->inputPanel().setAuxDown(
        Text(choosingLanguage_ ? "中英皆可能：1 中文；2 英文；方向鍵選擇後 Enter" :
             "英文暫存：空白送出；Tab 改用注音"));
    return;
  }
  ic->inputPanel().setClientPreedit(Text());
  ic->inputPanel().setPreedit(Text());
  ic->inputPanel().setAuxDown(Text());

  ChewingContext *ctx = context_.get();
  std::string buffer = safeMixedChewing_buffer_String(ctx);
  std::string_view text = buffer;
  std::string zuin = safeMixedChewing_bopomofo_String(ctx);

  CHEWING_DEBUG() << "Text: " << text << " Zuin: " << zuin;

  /* there is nothing */
  if (zuin.empty() && text.empty()) {
    return;
  }

  auto len = utf8::lengthValidated(text);
  if (len == utf8::INVALID_LENGTH) {
    return;
  }
  const auto useClientPreedit =
      ic->capabilityFlags().test(CapabilityFlag::Preedit);
  const auto format =
      useClientPreedit ? TextFormatFlag::Underline : TextFormatFlag::NoFlag;
  Text preedit;

  int cur = chewing_cursor_Current(ctx);
  int rcur = text.size();
  if (cur >= 0 && static_cast<size_t>(cur) < len) {
    rcur = utf8::ncharByteLength(text.begin(), cur);
  }
  preedit.setCursor(rcur);

  // insert zuin in the middle
  preedit.append(std::string(text.substr(0, rcur)), format);
  preedit.append(std::move(zuin), {TextFormatFlag::HighLight, format});
  preedit.append(std::string(text.substr(rcur)), format);

  if (auto aux = safeMixedChewing_aux_String(ctx); !aux.empty()) {
    ic->inputPanel().setAuxDown(Text(std::move(aux)));
  }

  if (useClientPreedit) {
    ic->inputPanel().setClientPreedit(preedit);
  } else {
    ic->inputPanel().setPreedit(preedit);
  }
}

void MixedChewingEngine::updatePreedit(InputContext *ic) {
  updatePreeditImpl(ic);
  ic->updatePreedit();
}

void MixedChewingEngine::updateUI(InputContext *ic) {
  CHEWING_DEBUG() << "updateUI";
  // clean up window asap
  ic->inputPanel().reset();
  if (choosingLanguage_) {
    auto candidates = std::make_unique<CommonCandidateList>();
    candidates->setSelectionKey({Key(FcitxKey_1), Key(FcitxKey_2)});
    candidates->setPageSize(2);
    candidates->append<LanguageCandidateWord>(this, false, "中文（目前鍵位）：" + english_);
    candidates->append<LanguageCandidateWord>(this, true, "English: " + english_);
    candidates->setCursorIndex(languageCursor_);
    ic->inputPanel().setCandidateList(std::move(candidates));
    updatePreedit(ic);
    ic->updateUserInterface(UserInterfaceComponent::InputPanel);
    return;
  }
  ic->inputPanel().setCandidateList(
      std::make_unique<MixedChewingCandidateList>(this, ic));
  if (ic->inputPanel().candidateList()->empty()) {
    ic->inputPanel().setCandidateList(nullptr);
  }

  updatePreedit(ic);
  ic->updateUserInterface(UserInterfaceComponent::InputPanel);
}

void MixedChewingEngine::flushBuffer(InputContextEvent &event) {
  auto pendingEnglish = std::exchange(punctuationPrefix_, {}) + std::exchange(english_, {});
  auto *ctx = context_.get();
  std::string text;
  if (*config_.switchInputMethodBehavior ==
          SwitchInputMethodBehavior::CommitPreedit ||
      *config_.switchInputMethodBehavior ==
          SwitchInputMethodBehavior::CommitDefault) {
    chewing_cand_close(ctx);
    if (chewing_buffer_Check(ctx)) {
      // When not success, chewing_commit_preedit_buf will not change the
      // output value. while chewing_handle_* will always update button
      // result.
      if (chewing_commit_preedit_buf(ctx) == 0) {
        text.append(safeMixedChewing_commit_String(ctx));
      }
    }
  }

  if (*config_.switchInputMethodBehavior ==
      SwitchInputMethodBehavior::CommitPreedit) {
    text.append(safeMixedChewing_buffer_String(ctx));
    text.append(safeMixedChewing_bopomofo_String(ctx));
  }
  if (*config_.switchInputMethodBehavior != SwitchInputMethodBehavior::Clear) {
    text.append(pendingEnglish);
  }
  if (!text.empty()) {
    event.inputContext()->commitString(text);
  }
  doReset(event);
}

} // namespace fcitx

FCITX_ADDON_FACTORY_V2(mixedchewing, fcitx::MixedChewingEngineFactory);
