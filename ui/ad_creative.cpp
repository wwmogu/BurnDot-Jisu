#include "ad_creative.hpp"

#include "dpi.hpp"
#include "jisu/ads.hpp"
#include "theme.hpp"

#include <algorithm>
#include <cstddef>

namespace ui {
namespace {
using Style = jisu::CreativeStyle;
constexpr COLORREF white = RGB(255, 255, 255);
constexpr COLORREF red = RGB(177, 32, 37);
constexpr COLORREF ink = RGB(37, 30, 25);
constexpr COLORREF food_yellow = RGB(255, 210, 46);
constexpr COLORREF box_blue = RGB(18, 64, 150);
constexpr COLORREF film_dark = RGB(21, 17, 27);
constexpr COLORREF voucher_red = RGB(156, 24, 34);
constexpr int action_height = 33;
constexpr int footer_height = 49;
constexpr int margin = 12;

struct Poster {
    HDC dc;
    int saved;
    bool contrast = theme::high_contrast();

    Poster(HDC target, UINT dpi) : dc(target), saved(SaveDC(target)) {
        SetMapMode(dc, MM_ANISOTROPIC);
        SetWindowExtEx(dc, 96, 96, nullptr);
        SetViewportExtEx(dc, static_cast<int>(dpi), static_cast<int>(dpi), nullptr);
        SetBkMode(dc, TRANSPARENT);
    }
    ~Poster() { RestoreDC(dc, saved); }

    void block(RECT r, COLORREF color) const {
        SetDCBrushColor(dc, color);
        FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    }
    void rounded(RECT r, int radius, COLORREF color, COLORREF edge) const {
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, color);
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, edge);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, radius * 2, radius * 2);
    }
    void disc(RECT r, COLORREF color) const {
        SelectObject(dc, GetStockObject(NULL_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, color);
        Ellipse(dc, r.left, r.top, r.right, r.bottom);
    }
    void words(RECT r, const std::wstring& value, int size, int weight, COLORREF color,
               UINT format = DT_LEFT | DT_SINGLELINE | DT_VCENTER, int minimum = 0,
               const wchar_t* family = L"Microsoft YaHei UI") const {
        if (r.right <= r.left || r.bottom <= r.top || value.empty()) return;
        if (!minimum) minimum = size;
        SetTextColor(dc, color);
        format |= DT_NOPREFIX;
        for (; size >= minimum; --size) {
            HFONT font = CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, family);
            auto old = SelectObject(dc, font);
            RECT natural = r;
            DrawTextW(dc, value.c_str(), -1, &natural, format | DT_CALCRECT);
            const bool fits = natural.right <= r.right && natural.bottom <= r.bottom;
            if (fits || size == minimum) DrawTextW(dc, value.c_str(), -1, &r, format | DT_END_ELLIPSIS);
            SelectObject(dc, old);
            DeleteObject(font);
            if (fits) break;
        }
    }
};

// The tint is applied once to the bundled image. It protects the type over the
// left edge of a photograph and leaves the subject on the right unobstructed.
struct Photo {
    HBITMAP bitmap;
    int width = 0, height = 0;
    Photo(int resource, COLORREF tint, bool film)
        : bitmap(static_cast<HBITMAP>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resource), IMAGE_BITMAP, 0,
                                                 0, LR_CREATEDIBSECTION))) {
        DIBSECTION section{};
        if (!bitmap || !GetObjectW(bitmap, sizeof(section), &section)) return;
        const BITMAP& info = section.dsBm;
        width = info.bmWidth;
        height = info.bmHeight;
        const int channels = info.bmBitsPixel / 8;
        if (!info.bmBits || (channels != 3 && channels != 4)) return;
        const int ends_at = width * (film ? 65 : 53) / 100;
        const int solid_to = width * (film ? 5 : 21) / 100;
        const int bgr[] = {GetBValue(tint), GetGValue(tint), GetRValue(tint)};
        for (int row = 0; row < height; ++row) {
            auto* pixel = static_cast<BYTE*>(info.bmBits) + static_cast<std::size_t>(row) * info.bmWidthBytes;
            const int y = section.dsBmih.biHeight < 0 ? row : height - 1 - row;
            const int bottom = film ? std::clamp((y * 100 / height - 53) * 7, 0, 242) : 0;
            for (int x = 0; x < width; ++x, pixel += channels) {
                const int fade = std::clamp((ends_at - x) * 255 / std::max(1, ends_at - solid_to), 0, 255);
                const int left = film ? fade * 220 / 255 : fade;
                const int alpha = bottom + (255 - bottom) * left / 255;
                for (int c = 0; c < 3; ++c)
                    pixel[c] = static_cast<BYTE>((bgr[c] * alpha + pixel[c] * (255 - alpha)) / 255);
            }
        }
    }
    ~Photo() {
        if (bitmap) DeleteObject(bitmap);
    }
    Photo(const Photo&) = delete;
    Photo& operator=(const Photo&) = delete;

    void draw(Poster& p, int w, int h, bool cover) const {
        if (p.contrast || !bitmap || width <= 0 || height <= 0 || w <= 0 || h <= 0) return;
        HDC source = CreateCompatibleDC(p.dc);
        if (!source) return;
        auto old = SelectObject(source, bitmap);
        int sy = cover ? 0 : height / 11;
        int sh = height - 2 * sy;
        int dw = MulDiv(h, width, sh);
        if (cover && dw < w) {
            dw = w;
            sh = std::max(1, MulDiv(h, width, w));
            sy = (height - sh) / 2;
        }
        const int dx = cover ? (w - dw) / 2 : w - dw;
        SetStretchBltMode(p.dc, HALFTONE);
        SetBrushOrgEx(p.dc, 0, 0, nullptr);
        StretchBlt(p.dc, dx, 0, dw, h, source, 0, sy, width, sh, SRCCOPY);
        SelectObject(source, old);
        DeleteDC(source);
    }
};

const Photo& artwork(Style style) {
    if (style == Style::Takeout) {
        static const Photo photo(361, food_yellow, false);
        return photo;
    }
    if (style == Style::Drama) {
        static const Photo photo(362, film_dark, true);
        return photo;
    }
    static const Photo photo(363, box_blue, false);
    return photo;
}

struct Buttons {
    COLORREF base, primary, primary_text, secondary, secondary_text, border;
};
Buttons buttons(Style style, bool contrast) {
    if (contrast)
        return {GetSysColor(COLOR_WINDOW),  GetSysColor(COLOR_HIGHLIGHT), GetSysColor(COLOR_HIGHLIGHTTEXT),
                GetSysColor(COLOR_BTNFACE), GetSysColor(COLOR_BTNTEXT),   GetSysColor(COLOR_BTNTEXT)};
    switch (style) {
        case Style::Takeout:
            return {white, RGB(195, 42, 24), white, white, ink, RGB(176, 164, 155)};
        case Style::Drama:
            return {film_dark, RGB(178, 28, 57), white, film_dark, white, RGB(156, 144, 154)};
        case Style::BlindBox:
            return {white, RGB(255, 130, 42), RGB(45, 22, 14), white, ink, RGB(161, 174, 195)};
        default:
            return {voucher_red, RGB(255, 238, 190), RGB(104, 23, 23), voucher_red, white, RGB(245, 182, 159)};
    }
}

void top_controls(Poster& p, int w, Style style, int remaining) {
    const bool dark = style != Style::Takeout;
    const COLORREF ground = p.contrast ? GetSysColor(COLOR_WINDOW) : dark ? RGB(23, 28, 39) : RGB(255, 249, 218);
    const COLORREF text = p.contrast ? GetSysColor(COLOR_WINDOWTEXT) : dark ? white : ink;
    const COLORREF edge = p.contrast ? text : ground;
    p.rounded({margin, 8, margin + 90, 29}, 5, ground, edge);
    p.words({margin, 8, margin + 90, 29}, L"广告 · 仅为讽刺", 11, FW_SEMIBOLD, text,
            DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    if (remaining >= 0) {
        p.rounded({w - 79, 8, w - 39, 29}, 5, ground, edge);
        p.words({w - 79, 8, w - 39, 29}, std::to_wstring(remaining) + L" 秒", 12, FW_SEMIBOLD, text,
                DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    }
    p.rounded({w - 32, 5, w - 5, 32}, 13, ground, edge);
    p.words({w - 32, 4, w - 5, 32}, L"×", 22, FW_MEDIUM, text, DT_CENTER | DT_SINGLELINE | DT_VCENTER, 22, L"Segoe UI");
}

void product(Poster& p, Style style, int w, int h, const std::wstring& title, const std::wstring& body, bool opened) {
    const bool food = style == Style::Takeout;
    const int hero = h - footer_height - 35;
    const auto window = GetSysColor(COLOR_WINDOW);
    const auto sys_text = GetSysColor(COLOR_WINDOWTEXT);
    const COLORREF bg = p.contrast ? window : food ? food_yellow : box_blue;
    const COLORREF fg = p.contrast ? sys_text : food ? ink : white;
    p.block({0, 0, w, h}, p.contrast ? window : white);
    p.block({0, 0, w, hero}, bg);
    if (!p.contrast) artwork(style).draw(p, w, hero, false);
    const int end = w * 54 / 100;
    if (food) {
        p.words({margin + 1, 33, end, 62}, title, 21, FW_BOLD, fg, DT_SINGLELINE | DT_VCENTER, 15);
        const int top = 59;
        p.words({margin, top, margin + 48, hero - 4}, L"0", 70, FW_HEAVY, fg, DT_SINGLELINE | DT_VCENTER, 51,
                L"Arial Black");
        p.words({margin + 47, top + 8, end, top + 39}, L"元", 23, FW_BOLD, fg);
        p.words({margin + 48, top + 40, end, hero - 4}, L"虚构尝鲜价", 12, FW_SEMIBOLD, fg);
    } else {
        const COLORREF tag = p.contrast ? bg : RGB(222, 239, 255);
        const COLORREF tag_ink = p.contrast ? fg : RGB(17, 55, 120);
        p.rounded({margin, 42, margin + 58, 62}, 2, tag, p.contrast ? fg : tag);
        p.words({margin, 42, margin + 58, 62}, opened ? L"已开盒" : L"未拆封", 12, FW_BOLD, tag_ink,
                DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        auto headline = title;
        const auto cut = headline.find(L'：');
        if (cut != std::wstring::npos) headline.replace(cut, 1, L"\n");
        p.words({margin, 66, end, hero - 5}, headline, 31, FW_HEAVY, fg, DT_LEFT | DT_WORDBREAK, 18);
    }
    const COLORREF strip_ink = p.contrast ? sys_text : food ? RGB(127, 49, 24) : box_blue;
    const COLORREF rule = p.contrast ? sys_text : food ? RGB(236, 210, 183) : RGB(202, 215, 233);
    p.block({0, hero, w, hero + 1}, rule);
    p.words({margin, hero + 2, margin + 56, h - footer_height}, food ? L"本单菜单" : L"盒内明细", 12, FW_BOLD,
            strip_ink);
    p.block({margin + 60, hero + 10, margin + 61, hero + 26}, rule);
    p.words({margin + 69, hero + 1, w - margin, h - footer_height}, body, 13, FW_NORMAL, p.contrast ? sys_text : ink,
            DT_SINGLELINE | DT_VCENTER, 11);
}

void drama(Poster& p, int w, int h, const std::wstring& title, const std::wstring& body, int page) {
    const COLORREF bg = p.contrast ? GetSysColor(COLOR_WINDOW) : film_dark;
    const COLORREF fg = p.contrast ? GetSysColor(COLOR_WINDOWTEXT) : white;
    p.block({0, 0, w, h}, bg);
    if (!p.contrast) artwork(Style::Drama).draw(p, w, h, true);
    const std::wstring episode =
        L"第" + std::wstring(page < 9 ? L"0" : L"") + std::to_wstring(std::max(0, page) + 1) + L"集";
    p.rounded({margin, 41, margin + 56, 61}, 2, p.contrast ? bg : RGB(140, 30, 54), p.contrast ? fg : RGB(140, 30, 54));
    p.words({margin, 41, margin + 56, 61}, episode, 12, FW_BOLD, fg, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    auto headline = title;
    if (page < 0) {
        const auto cut = headline.find(L'，');
        if (cut != std::wstring::npos) headline.insert(cut + 1, L"\n");
    } else if (headline.starts_with(L"第")) {
        const auto separator = headline.find(L"集 · ");
        if (separator != std::wstring::npos) headline.erase(0, separator + 4);
    }
    const int subtitles = h - footer_height - 39;
    p.words({margin, 65, w * 66 / 100, subtitles}, headline, 28, FW_HEAVY, fg, DT_LEFT | DT_WORDBREAK, 17, L"SimSun");
    p.words({margin + 2, subtitles + 1, w - margin, h - footer_height - 1}, body, 14, FW_MEDIUM, fg,
            DT_LEFT | DT_WORDBREAK, 12);
    p.block({0, h - footer_height, w, h}, bg);
}

void voucher(Poster& p, int w, int h, const std::wstring& title, const std::wstring& body, bool opened) {
    const COLORREF bg = p.contrast ? GetSysColor(COLOR_WINDOW) : voucher_red;
    const COLORREF paper = p.contrast ? bg : RGB(255, 246, 224);
    const COLORREF fg = p.contrast ? GetSysColor(COLOR_WINDOWTEXT) : red;
    const int bottom = h - footer_height - 4;
    const int seam = w * 38 / 100;
    p.block({0, 0, w, h}, bg);
    p.rounded({8, 37, w - 8, bottom}, 7, paper, p.contrast ? fg : paper);
    for (int y = 44; y < bottom - 6; y += 7) p.block({seam, y, seam + 1, y + 3}, fg);
    p.disc({seam - 5, 32, seam + 5, 42}, bg);
    p.disc({seam - 5, bottom - 5, seam + 5, bottom + 5}, bg);
    const int mid = (37 + bottom) / 2;
    p.disc({2, mid - 6, 14, mid + 6}, bg);
    p.disc({w - 14, mid - 6, w - 2, mid + 6}, bg);
    p.words({14, 43, seam - 7, bottom - 33}, opened ? L"88" : L"8", 69, FW_HEAVY, fg,
            DT_CENTER | DT_SINGLELINE | DT_VCENTER, 43, L"Arial Black");
    p.words({14, bottom - 38, seam - 7, bottom - 12}, L"分钟", 18, FW_BOLD, fg, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    const int left = seam + 13;
    p.words({left, 44, w - 20, 80}, title, 23, FW_BOLD, fg, DT_SINGLELINE | DT_VCENTER, 15);
    p.words({left, 81, w - 20, 104}, L"上满八小时可领", 14, FW_SEMIBOLD, fg);
    p.block({left, 108, w - 21, 109}, p.contrast ? fg : RGB(211, 158, 135));
    p.words({left, 114, w - 20, bottom - 5}, body, 13, FW_NORMAL, p.contrast ? fg : ink, DT_LEFT | DT_WORDBREAK, 11);
}
}  // namespace

void paint_creative(HDC dc, HWND hwnd, Style style, const std::wstring& title, const std::wstring& body,
                    int remaining_seconds, int episode_page) {
    const UINT dpi = window_dpi(hwnd);
    RECT client{};
    GetClientRect(hwnd, &client);
    const int saved = SaveDC(dc);
    for (HWND child = GetWindow(hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
        RECT bounds{};
        GetWindowRect(child, &bounds);
        MapWindowPoints(nullptr, hwnd, reinterpret_cast<POINT*>(&bounds), 2);
        ExcludeClipRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
    }
    {
        Poster p(dc, dpi);
        const int w = MulDiv(client.right, 96, dpi), h = MulDiv(client.bottom, 96, dpi);
        switch (style) {
            case Style::Takeout:
            case Style::BlindBox:
                product(p, style, w, h, title, body, episode_page >= 0);
                break;
            case Style::Drama:
                drama(p, w, h, title, body, episode_page);
                break;
            case Style::Coupon:
                voucher(p, w, h, title, body, episode_page >= 0);
                break;
        }
        top_controls(p, w, style, remaining_seconds);
    }
    RestoreDC(dc, saved);
}

void paint_activity_notification(HDC dc, HWND hwnd, Style style, const std::wstring& title, const std::wstring& body,
                                 int remaining_seconds) {
    const UINT dpi = window_dpi(hwnd);
    Poster p(dc, dpi);
    RECT client{};
    GetClientRect(hwnd, &client);
    const int w = MulDiv(client.right, 96, dpi);
    const int h = MulDiv(client.bottom, 96, dpi);
    const auto ground = p.contrast ? GetSysColor(COLOR_WINDOW) : RGB(247, 247, 250);
    const auto text = p.contrast ? GetSysColor(COLOR_WINDOWTEXT) : RGB(26, 28, 36);
    const auto secondary = p.contrast ? text : RGB(80, 81, 92);
    p.block({0, 0, w, h}, ground);
    HICON icon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON,
                                               pixels(18, dpi), pixels(18, dpi), LR_SHARED));
    if (icon) DrawIconEx(dc, margin, 9, icon, 18, 18, 0, nullptr, DI_NORMAL);
    p.words({margin + 24, 6, w - 118, 31}, L"BurnDot 极速版 · 活动通知", 12, FW_SEMIBOLD, secondary);
    const std::wstring badge = remaining_seconds < 0 ? L"广告 · 仅为讽刺"
                                                     : L"广告 · 仅为讽刺  " + std::to_wstring(remaining_seconds) + L"秒";
    p.words({w - 144, 6, w - 35, 31}, badge, 11, FW_NORMAL, secondary, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    p.words({w - 32, 5, w - 5, 32}, L"×", 19, FW_NORMAL, text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    const int lower = h - footer_height - 3;
    const int tile = std::max(0, std::min(70, lower - 36));
    const RECT thumb{w - margin - tile, 36, w - margin, 36 + tile};
    if (style == Style::Coupon || p.contrast) {
        const auto bg = p.contrast ? GetSysColor(COLOR_HIGHLIGHT) : voucher_red;
        const auto fg = p.contrast ? GetSysColor(COLOR_HIGHLIGHTTEXT) : white;
        p.rounded(thumb, 6, bg, bg);
        const wchar_t* token = style == Style::Coupon ? L"8 分钟" : style == Style::Drama ? L"短剧"
                             : style == Style::Takeout ? L"餐券" : L"盲盒";
        p.words(thumb, token, 15, FW_BOLD, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        const auto& photo = artwork(style);
        if (photo.bitmap && tile > 0) {
            HDC source = CreateCompatibleDC(dc);
            if (source) {
                auto old = SelectObject(source, photo.bitmap);
                const int side = std::min(photo.width, photo.height);
                SetStretchBltMode(dc, HALFTONE);
                SetBrushOrgEx(dc, 0, 0, nullptr);
                StretchBlt(dc, thumb.left, thumb.top, tile, tile, source, photo.width - side, 0, side, side, SRCCOPY);
                SelectObject(source, old);
                DeleteDC(source);
            }
        }
    }
    p.words({margin, 33, thumb.left - 9, 60}, title, 18, FW_BOLD, text, DT_LEFT | DT_VCENTER | DT_SINGLELINE, 14);
    p.words({margin, 62, thumb.left - 9, lower}, body, 13, FW_NORMAL, secondary, DT_LEFT | DT_WORDBREAK, 11);
}

void paint_creative_action(const DRAWITEMSTRUCT& item, Style style, bool primary, bool notification) {
    const UINT dpi = window_dpi(item.hwndItem);
    Poster p(item.hDC, dpi);
    const int w = MulDiv(item.rcItem.right - item.rcItem.left, 96, dpi);
    const int h = MulDiv(item.rcItem.bottom - item.rcItem.top, 96, dpi);
    auto palette = buttons(style, p.contrast);
    if (notification && !p.contrast) {
        palette = {RGB(247, 247, 250), RGB(47, 56, 86), white, white, ink, RGB(192, 196, 206)};
    }
    const bool pressed = (item.itemState & ODS_SELECTED) != 0;
    auto bg = primary ? palette.primary : palette.secondary;
    auto fg = primary ? palette.primary_text : palette.secondary_text;
    if (pressed) std::swap(bg, fg);
    const int radius = notification ? 5 : style == Style::Coupon ? 3 : style == Style::BlindBox ? 7 : 14;
    p.block({0, 0, w, h}, palette.base);
    p.rounded({0, 0, w, h}, radius, bg, primary ? bg : palette.border);
    wchar_t caption[80]{};
    GetWindowTextW(item.hwndItem, caption, static_cast<int>(std::size(caption)));
    const int left = primary && style == Style::Drama ? 18 : 4;
    p.words({left, 0, w - 4, h}, caption, primary ? 15 : 13, primary ? FW_BOLD : FW_MEDIUM, fg,
            DT_CENTER | DT_SINGLELINE | DT_VCENTER, 11);
    if (primary && style == Style::Drama) {
        const POINT play[] = {{12, h / 2 - 5}, {12, h / 2 + 5}, {20, h / 2}};
        SelectObject(p.dc, GetStockObject(NULL_PEN));
        SelectObject(p.dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(p.dc, fg);
        Polygon(p.dc, play, 3);
    }
    if (item.itemState & ODS_FOCUS) {
        RECT focus{4, 4, w - 4, h - 4};
        DrawFocusRect(item.hDC, &focus);
    }
}

RECT creative_close_rect(HWND hwnd) {
    RECT r{};
    GetClientRect(hwnd, &r);
    const UINT dpi = window_dpi(hwnd);
    return {r.right - pixels(32, dpi), pixels(5, dpi), r.right - pixels(5, dpi), pixels(32, dpi)};
}

void layout_creative_actions(HWND hwnd, int primary_id, int disable_id) {
    RECT r{};
    GetClientRect(hwnd, &r);
    const UINT dpi = window_dpi(hwnd);
    const int pad = pixels(margin, dpi), gap = pixels(8, dpi), height = pixels(action_height, dpi);
    const int y = r.bottom - pixels(8, dpi) - height;
    const int available = std::max(2, static_cast<int>(r.right) - 2 * pad - gap);
    const int first = available * 60 / 100;
    MoveWindow(GetDlgItem(hwnd, primary_id), pad, y, first, height, TRUE);
    MoveWindow(GetDlgItem(hwnd, disable_id), pad + first + gap, y, available - first, height, TRUE);
}
}  // namespace ui
