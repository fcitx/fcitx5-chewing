// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include <algorithm>
#include <deque>
#include <string>
#include <string_view>
namespace fcitx {
// Session-local evidence only: never reads surrounding application text.
class EnglishContext {
public:
  void clear() { recent_.clear(); }
  bool active() const { return !recent_.empty(); }
  bool preferEnglish(std::string word) const {
    const bool capital = !word.empty() && word.front() >= 'A' && word.front() <= 'Z';
    for (auto &c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    int score = word.size() >= 3 ? 2 : 0;
    if (std::any_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; })) score += 2;
    if (capital) score += 2;
    if (word == "is") score += 2; // Explicit user preference / regression.
    if (word.find('\'') != std::string::npos) score += 2;
    if (active()) score += 2;
    if (!recent_.empty()) {
      const auto &last = recent_.back();
      if ((last == "want" && word == "to") ||
          (last == "this" && word == "is") ||
          (last == "thank" && word == "you") ||
          (last == "going" && word == "to")) score += 2;
    }
    if (recent_.size() == 2 &&
        ((recent_[0] == "i" && recent_[1] == "want" && word == "to") ||
         (recent_[0] == "going" && recent_[1] == "to" && word == "be"))) score += 2;
    return score >= 2;
  }
  void english(std::string word) {
    for (auto &c : word) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    recent_.push_back(std::move(word));
    if (recent_.size() > 2) recent_.pop_front();
  }
private:
  std::deque<std::string> recent_;
};
}
