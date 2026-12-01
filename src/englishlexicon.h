// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <algorithm>
#include <cstdlib>
#include "dailywords.h"
#include <fcitx-utils/standardpaths.h>
#include <fstream>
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
    const auto &root = StandardPaths::global().userDirectory(StandardPathsType::Config);
    return root.empty() ? std::filesystem::path{} : root / "fcitx5";
  }
  void reload(const std::filesystem::path &root = configRoot()) {
    words_.clear();
    // Exclude short words by default to limit Hsu collisions.
    // User additions and removals are applied after both built-in lists.
    std::istringstream builtins(
        "api app bash browser bug build chat chrome clang client code commit "
        "config cpp css database debug desktop docker email error fcitx firefox "
        "git github google gpu html http https input java javascript json "
        "kernel keyboard linux log markdown node npm openai package pip "
        "plugin project python react readme release rust script server "
        "shell source sql ssh sudo terminal test token typescript ubuntu "
        "unicode update url user version vscode wayland website windows word words");
    std::string word;
    while (builtins >> word) {
      words_.insert(word);
    }
    std::istringstream daily{std::string(dailyEnglishWords)};
    while (daily >> word) {
      words_.insert(word);
    }
    if (!root.empty()) {
      std::ifstream file(root / "mixed-chewing/english.txt");
      std::string line;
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
        if (word.empty() || word.size() > 64 ||
            !std::all_of(word.begin(), word.end(),
                         [](char c) { return c >= 'a' && c <= 'z'; })) {
          continue;
        }
        if (remove) {
          words_.erase(word);
        } else {
          words_.insert(word);
        }
      }
    }
  }
  bool isWord(const std::string &word) const {
    return words_.contains(lower(word));
  }
  bool isPrefix(const std::string &prefix) const {
    auto value = lower(prefix);
    auto it = words_.lower_bound(value);
    return it != words_.end() && it->starts_with(value);
  }

private:
  static std::string lower(std::string value) {
    for (auto &c : value) {
      if (c >= 'A' && c <= 'Z') {
        c += 'a' - 'A';
      }
    }
    return value;
  }
  std::set<std::string> words_;
};
} // namespace fcitx
