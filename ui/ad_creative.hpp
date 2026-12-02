#pragma once

#include <string>
#include <windows.h>

namespace jisu {
enum class CreativeStyle;
}

namespace ui {
void paint_creative(HDC dc, HWND hwnd, jisu::CreativeStyle style, const std::wstring& title, const std::wstring& body,
                    int remaining_seconds, int episode_page = -1);
void paint_activity_notification(HDC, HWND, jisu::CreativeStyle, const std::wstring& title, const std::wstring& body,
                                 int remaining_seconds);
void paint_creative_action(const DRAWITEMSTRUCT& item, jisu::CreativeStyle style, bool primary, bool notification);
RECT creative_close_rect(HWND hwnd);
void layout_creative_actions(HWND hwnd, int primary_id, int disable_id);
}  // namespace ui
