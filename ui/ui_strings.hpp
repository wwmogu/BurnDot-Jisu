#pragma once
#include "burndot/i18n.hpp"
namespace ui {
inline const char* ui_string(std::string_view /*language*/, std::string_view key) {
    struct Entry {
        std::string_view key;
        const char* en;
        const char* zh;
    };
    static constexpr Entry entries[] = {{"graphicsUnavailable", "Direct2D is not available.", "Direct2D 不可用。"},
                                        {"membershipPage", "View parody membership", "查看假会员页"},
                                        {"claudeFull", "Claude Code", "Claude Code"},
                                        {"grokFull", "Grok Build", "Grok Build"},
                                        {"dshFull", "DeepSeek Harness", "DeepSeek Harness"}};
    for (const auto& entry : entries)
        if (entry.key == key) return entry.zh;
    return burndot::tr("zh", key);
}
}  // namespace ui
