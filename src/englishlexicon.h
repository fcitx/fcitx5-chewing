// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "dailywords.h"
#include "powerwords.h"
#include "standardwords.h"
#include "storywords.h"
#include <algorithm>
#include <cstdlib>
#include <fcitx-utils/standardpaths.h>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <string_view>

namespace fcitx {
class EnglishLexicon {
public:
  static std::filesystem::path configRoot() {
    if (const char *value = std::getenv("FCITX_CONFIG_HOME"); value && *value) {
      const std::filesystem::path root(value);
      if (root.is_absolute()) {
        return root;
      }
    }
    const auto &root =
        StandardPaths::global().userDirectory(StandardPathsType::Config);
    return root.empty() ? std::filesystem::path{} : root / "fcitx5";
  }
  void reload(const std::filesystem::path &root = configRoot()) {
    std::string userWords;
    if (!root.empty()) {
      std::ifstream source(root / "mixed-chewing/english.txt");
      userWords.assign(std::istreambuf_iterator<char>(source), {});
    }
    // Activating/focusing must not rebuild a 100k-word dictionary each time.
    // Exact file-content comparison also catches same-size/mtime edits.
    if (loaded_ && loadedRoot_ == root && loadedUserWords_ == userWords)
      return;
    words_ = builtinWords();
    excluded_.clear();
    {
      std::istringstream file(userWords);
      std::string line, word;
      while (std::getline(file, line)) {
        std::istringstream row(line);
        if (!(row >> word) || word[0] == '#') {
          continue;
        }
        const bool remove = word[0] == '-';
        if (remove) {
          word.erase(0, 1);
        }
        word = lower(word);
        if (word.empty() || word.size() > 64 || word.front() == '\'' ||
            word.back() == '\'' ||
            !(word.front() >= 'a' && word.front() <= 'z') ||
            word.find("''") != std::string::npos ||
            !std::all_of(word.begin(), word.end(), [](char c) {
              return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                     c == '\'';
            })) {
          continue;
        }
        if (remove) {
          words_.erase(word);
          excluded_.insert(word);
        } else {
          words_.insert(word);
          excluded_.erase(word);
        }
      }
    }
    loadedRoot_ = root;
    loadedUserWords_ = std::move(userWords);
    loaded_ = true;
  }
  bool isWord(const std::string &word) const {
    const auto value = lower(word);
    if (excluded_.contains(value)) {
      return false;
    }
    return words_.contains(value) || isIdentifier(value) ||
           (value.ends_with("'s") &&
            possessiveBase(value.substr(0, value.size() - 2)));
  }
  bool isPrefix(const std::string &prefix) const {
    const auto value = lower(prefix);
    if (isIdentifier(value))
      return !excluded_.contains(value);
    const auto it = words_.lower_bound(value);
    if (it != words_.end() && it->starts_with(value)) {
      return true;
    }
    const auto apostrophe = value.find('\'');
    if (apostrophe == std::string::npos) {
      return false;
    }
    const auto base = value.substr(0, apostrophe);
    const auto suffix = value.substr(apostrophe);
    return (suffix == "'" || suffix == "'s") && possessiveBase(base) &&
           !excluded_.contains(base + "'s");
  }

private:
  static const std::set<std::string> &builtinWords() {
    static const std::set<std::string> result = [] {
      std::set<std::string> entries;
      std::istringstream builtins(
          "abc api app bash browser bug build chat chrome clang client code "
          "commit gpt "
          "config cpp css database debug desktop docker email error fcitx "
          "firefox "
          "git github google gpu html http https input is java javascript json "
          "kernel keyboard linux log markdown node npm openai package pip "
          "plugin project python react readme release rust script server "
          "shell source sql ssh sudo terminal test token typescript ubuntu "
          "unicode update url user version vscode wayland website windows word "
          "words "
          "can't couldn't don't doesn't didn't isn't aren't wasn't weren't "
          "hasn't haven't hadn't won't wouldn't shouldn't mustn't "
          "i'm i've i'll i'd you're you've you'll you'd he's he'll he'd "
          "she's she'll she'd it's it'll we're we've we'll we'd "
          "they're they've they'll they'd that's there's here's what's "
          "who's where's when's why's how's let's");
      std::string word;
      while (builtins >> word) {
        entries.insert(word);
      }
      std::istringstream daily{std::string(dailyEnglishWords)};
      while (daily >> word) {
        entries.insert(word);
      }
      std::istringstream story{std::string(storyEnglishWords)};
      while (story >> word) {
        entries.insert(word);
      }
      std::istringstream power{std::string(powerEnglishWords)};
      while (power >> word) {
        entries.insert(word);
      }
      std::istringstream standard{std::string(standardEnglishWords)};
      while (standard >> word) {
        entries.insert(word);
      }
      return entries;
    }();
    return result;
  }
  static bool isIdentifier(const std::string &value) {
    if (value.empty() || value.size() > 64 || value.front() < 'a' ||
        value.front() > 'z')
      return false;
    bool digit = false;
    for (char c : value) {
      if (c >= '0' && c <= '9')
        digit = true;
      else if (c < 'a' || c > 'z')
        return false;
    }
    return digit;
  }
  bool possessiveBase(const std::string &base) const {
    return !base.empty() && base.find('\'') == std::string::npos &&
           words_.contains(base);
  }
  static std::string lower(std::string value) {
    for (auto &c : value) {
      if (c >= 'A' && c <= 'Z') {
        c += 'a' - 'A';
      }
    }
    return value;
  }
  bool loaded_ = false;
  std::filesystem::path loadedRoot_;
  std::string loadedUserWords_;
  std::set<std::string> words_;
  std::set<std::string> excluded_;
};
} // namespace fcitx
