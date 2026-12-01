/* Copyright Vital Audio, LLC
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#pragma once

#include "popup_menu.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace visage {
  // An empty query keeps the menu hierarchy. Otherwise, a matching category includes its leaves.
  inline std::vector<PopupMenu> popupSearchResults(const PopupMenu& menu, std::string_view query) {
    if (query.empty())
      return menu.options();

    // Names use UTF-32, while aliases and the input query use UTF-8. Fold ASCII
    // during comparison without copying names or individual aliases.
    const auto label_query = String::convertToUtf32(std::string(query));
    auto fold_ascii = [](char32_t c) { return c >= U'A' && c <= U'Z' ? c + (U'a' - U'A') : c; };
    auto ascii_equal = [fold_ascii](char32_t a, char32_t b) { return fold_ascii(a) == fold_ascii(b); };
    auto byte_equal = [ascii_equal](unsigned char a, unsigned char b) { return ascii_equal(a, b); };
    auto matches_option = [&](const PopupMenu& option) {
      const auto& name = option.name().toUtf32();
      if (!label_query.empty() &&
          std::search(name.begin(), name.end(), label_query.begin(), label_query.end(), ascii_equal) !=
              name.end())
        return true;

      auto keywords = option.searchKeywords();
      while (!keywords.empty()) {
        const auto separator = keywords.find('|');
        const auto alias = keywords.substr(0, separator);
        if (std::search(alias.begin(), alias.end(), query.begin(), query.end(), byte_equal) != alias.end())
          return true;
        if (separator == std::string_view::npos)
          break;
        keywords.remove_prefix(separator + 1);
      }
      return false;
    };

    std::vector<PopupMenu> results;
    auto visit = [&](auto&& self, const PopupMenu& option, bool ancestor_matches,
                     bool enabled) -> void {
      if (option.isBreak())
        return;

      const bool matches = ancestor_matches || matches_option(option);
      enabled = enabled && option.enabled();
      if (option.hasOptions()) {
        for (const auto& child : option.options())
          self(self, child, matches, enabled);
      }
      else if (matches)
        results.emplace_back(option).enable(enabled);
    };

    for (const auto& option : menu.options())
      visit(visit, option, false, menu.enabled());
    return results;
  }
}
