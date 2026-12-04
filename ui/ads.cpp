#include "ads.hpp"
#include "arcade_window.hpp"
#include "ad_creative.hpp"

#include "utf.hpp"
#include "burndot/geometry.hpp"

#include <chrono>
#include <new>
#include <cmath>
#include <algorithm>
#include <windowsx.h>

namespace ui {
namespace {

constexpr int kNotificationW = 350;
constexpr int kNotificationH = 154;
constexpr int kPopupW = 360;
constexpr int kPopupH = 222;
constexpr DWORD kNoticeStyle = WS_POPUP | WS_BORDER | WS_CLIPCHILDREN;
constexpr DWORD kNoticeEx = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
constexpr int kGapDip = 12;
constexpr int kTickerBadgeDip = 92;
constexpr int kPrimaryAction = 21;
constexpr int kDisableAds = 22;

struct Notice {
    AdChrome& host;
    const jisu::Campaign& campaign;
    bool splash;
    bool compact;
    std::int64_t expires_at = 0;
    std::size_t frame = 0;
};

std::int64_t steady_ms() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count();
}

bool high_contrast() { return theme::high_contrast(); }
bool current_chinese = false;

COLORREF bg_color() { return high_contrast() ? GetSysColor(COLOR_WINDOW) : RGB(248, 244, 232); }
COLORREF ink_color() { return high_contrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(40, 36, 30); }
COLORREF muted_color() { return high_contrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(100, 91, 77); }
COLORREF accent_color() { return high_contrast() ? GetSysColor(COLOR_HIGHLIGHT) : RGB(196, 120, 40); }

HFONT make_font(HWND hwnd, int dip, bool bold, bool chinese) {
    const UINT dpi = window_dpi(hwnd);
    return CreateFontW(-pixels(dip, dpi), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                       theme::family(chinese));
}

// A 21x21 cartoon face. Intentionally not a scan code: no finder squares.
const unsigned char kJokeFace[21] = {
    // each bit of the lower 21 isn't used; we draw geometrically instead.
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

void draw_joke_pattern(HDC dc, RECT box) {
    const int size = std::min(box.right - box.left, box.bottom - box.top);
    const int left = box.left + ((box.right - box.left) - size) / 2;
    const int top = box.top + ((box.bottom - box.top) - size) / 2;
    const int cells = 21;
    const int cell = std::max(1, size / cells);
    auto fill = [&](int cx, int cy, COLORREF color) {
        RECT r{left + cx * cell, top + cy * cell, left + (cx + 1) * cell, top + (cy + 1) * cell};
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(dc, &r, brush);
        DeleteObject(brush);
    };
    const COLORREF on = high_contrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(32, 32, 36);
    const COLORREF off = high_contrast() ? GetSysColor(COLOR_WINDOW) : RGB(250, 250, 246);
    RECT back{left, top, left + cells * cell, top + cells * cell};
    HBRUSH bg = CreateSolidBrush(off);
    FillRect(dc, &back, bg);
    DeleteObject(bg);
    FrameRect(dc, &back, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    auto ink = [&](int x, int y) {
        if (x >= 0 && x < cells && y >= 0 && y < cells) fill(x, y, on);
    };
    // Head outline
    for (int i = 5; i <= 15; ++i) {
        ink(i, 3);
        ink(i, 17);
    }
    for (int i = 4; i <= 16; ++i) {
        ink(3, i);
        ink(17, i);
    }
    ink(4, 4);
    ink(16, 4);
    ink(4, 16);
    ink(16, 16);
    // Eyes
    ink(7, 8);
    ink(8, 8);
    ink(7, 9);
    ink(8, 9);
    ink(12, 8);
    ink(13, 8);
    ink(12, 9);
    ink(13, 9);
    // Smile
    ink(7, 13);
    ink(8, 14);
    ink(9, 15);
    ink(10, 15);
    ink(11, 15);
    ink(12, 14);
    ink(13, 13);
    // A big X through the grid so it cannot be mistaken for a real code.
    for (int i = 0; i < cells; ++i) {
        // skip some so the face stays readable
        if (i > 4 && i < 16) continue;
        ink(i, i);
        ink(cells - 1 - i, i);
    }
    (void)kJokeFace;
}

}  // namespace

AdChrome& ads() {
    static AdChrome chrome;
    return chrome;
}

void AdChrome::register_classes(HINSTANCE inst) {
    if (classes_ready) return;
    instance = inst;
    auto add = [&](const wchar_t* name, WNDPROC proc) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        wc.lpszClassName = name;
        RegisterClassExW(&wc);
    };
    add(L"BurnDotJisuSplash", notice_proc);
    add(L"BurnDotJisuPopup", notice_proc);
    add(L"BurnDotJisuMember", member_proc);
    classes_ready = true;
}

void AdChrome::attach(HWND ball_hwnd, HWND panel_hwnd, HINSTANCE inst, IDWriteFactory* write) {
    ball = ball_hwnd;
    panel = panel_hwnd;
    instance = inst;
    dwrite = write;
    register_classes(inst);
}

void AdChrome::load(const std::filesystem::path& data_dir) {
    folder = data_dir;
    scheduler.settings = jisu::load_settings(data_dir);
}

void AdChrome::persist(const std::filesystem::path& data_dir) {
    if (data_dir.empty()) return;
    std::string error;
    jisu::save_settings(data_dir, scheduler.settings, error);
}

std::int64_t AdChrome::now() const { return steady_ms(); }

void AdChrome::start() {
    last_tick_ms = now();
    scheduler.rng.state ^= static_cast<std::uint32_t>(last_tick_ms);
    scheduler.start(last_tick_ms, static_cast<int>(jisu::popup_catalog().size()));
    if (scheduler.splash_visible) open_splash();
}

burndot::PxRect AdChrome::notice_bounds(bool compact, const std::vector<burndot::PxRect>& occupied) const {
    const UINT dpi_now = dpi();
    RECT frame{0, 0, pixels(compact ? kNotificationW : kPopupW, dpi_now),
                     pixels(compact ? kNotificationH : kPopupH, dpi_now)};
    adjust_frame(frame, kNoticeStyle, kNoticeEx, dpi_now);
    return jisu::place_ad_popup(ball_work(), ball_rect(), frame.right - frame.left, frame.bottom - frame.top,
                                pixels(kGapDip, dpi_now), static_cast<int>(occupied.size()), occupied).outer;
}

void AdChrome::open_splash() {
    if (splash || !ball) return;
    const auto placed = notice_bounds(true, {});
    Notice notice{*this, jisu::popup_catalog().front(), true, true};
    splash = CreateWindowExW(kNoticeEx, L"BurnDotJisuSplash", text(notice.campaign.frames.front().title_id).c_str(),
                             kNoticeStyle, placed.x, placed.y, placed.w, placed.h, ball, nullptr, instance, &notice);
    if (splash) ShowWindow(splash, SW_SHOWNOACTIVATE);
}

void AdChrome::close_splash() {
    if (!splash) return;
    HWND hwnd = splash;
    splash = nullptr;
    DestroyWindow(hwnd);
}


std::vector<burndot::PxRect> popup_rects(const std::vector<HWND>& popups) {
    std::vector<burndot::PxRect> rects;
    for (const auto& item : popups) {
        if (!item) continue;
        RECT frame{};
        if (!GetWindowRect(item, &frame)) continue;
        rects.push_back({frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top});
    }
    return rects;
}

void AdChrome::open_popup(int catalog_index, bool preview) {
    if (!ball || popups.size() >= 2) return;
    const auto& catalog = jisu::popup_catalog();
    if (catalog_index < 0 || static_cast<std::size_t>(catalog_index) >= catalog.size()) return;
    Notice notice{*this, catalog[static_cast<std::size_t>(catalog_index)], false, !preview};
    if (!preview) notice.expires_at = now() + (scheduler.settings.intensity == jisu::Intensity::Mild ? 12000 : 36000);
    const auto placed = notice_bounds(notice.compact, popup_rects(popups));
    HWND hwnd = CreateWindowExW(kNoticeEx, L"BurnDotJisuPopup", text(notice.campaign.frames.front().title_id).c_str(),
                                kNoticeStyle, placed.x, placed.y, placed.w, placed.h, ball, nullptr, instance, &notice);
    if (!hwnd) {
        if (!preview) scheduler.on_popup_closed(now());
        return;
    }
    popups.push_back(hwnd);
    if (preview) {
        ++scheduler.visible_popups;
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        engage_notice(hwnd);
    } else {
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    }
}

void AdChrome::close_popup(HWND hwnd, bool from_user) {
    auto it = std::find(popups.begin(), popups.end(), hwnd);
    if (it == popups.end()) return;
    popups.erase(it);
    if (from_user && hwnd != engaged_notice) scheduler.on_popup_closed(now());
    else if (scheduler.visible_popups > 0) --scheduler.visible_popups;
    DestroyWindow(hwnd);
    if (!popups.empty()) reclamp();
}

void AdChrome::preview_campaign(int index) {
    if (!active() || arcade) return;
    dismiss_notices();
    open_popup(index, true);
}

void AdChrome::engage_notice(HWND hwnd) {
    if (engaged_notice == hwnd) return;
    auto* notice = reinterpret_cast<Notice*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!notice) return;
    notice->compact = false;
    notice->expires_at = 0;
    engaged_notice = hwnd;
    if (scheduler.splash_visible) scheduler.on_splash_closed(now());
    if (splash != hwnd) close_splash();
    const auto visible = popups;
    for (HWND other : visible)
        if (other != hwnd) close_popup(other, false);
    scheduler.pending_followup_ms = 0;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & ~static_cast<LONG_PTR>(WS_EX_NOACTIVATE));
    reclamp();
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    SetForegroundWindow(hwnd);
    SetFocus(GetDlgItem(hwnd, kPrimaryAction));
}

void AdChrome::dismiss_notices() {
    if (scheduler.splash_visible) scheduler.on_splash_closed(now());
    close_splash();
    while (!popups.empty()) close_popup(popups.back(), false);
    scheduler.visible_popups = 0;
    scheduler.pending_followup_ms = 0;
}

void AdChrome::close_all_ads() {
    dismiss_notices();
    if (arcade) DestroyWindow(arcade);
    if (membership) DestroyWindow(membership);
}

void AdChrome::show_arcade(bool parcels_first) {
    if (!active()) return;
    if (arcade) {
        ShowWindow(arcade, SW_RESTORE);
        SetForegroundWindow(arcade);
        return;
    }
    arcade = open_arcade(ball, instance, scheduler.rng, [] {
        auto& host = ads();
        host.disable_now(host.folder);
    }, [] {
        auto& host = ads();
        host.arcade = nullptr;
        if (host.active()) host.scheduler.schedule_next(host.now());
    }, parcels_first);
    if (arcade) dismiss_notices();
}

bool AdChrome::route_ad_message(MSG& message) const {
    HWND window = arcade ? arcade : engaged_notice;
    if (!window || (message.hwnd != window && !IsChild(window, message.hwnd))) return false;
    if (engaged_notice && message.message == WM_KEYDOWN) {
        if (message.wParam == VK_ESCAPE) {
            SendMessageW(window, WM_CLOSE, 0, 0);
            return true;
        }
        if (message.wParam == VK_RETURN) {
            HWND control = GetFocus();
            if (IsChild(window, control)) {
                SendMessageW(control, BM_CLICK, 0, 0);
                return true;
            }
        }
    }
    return IsDialogMessageW(window, &message) != FALSE;
}

void AdChrome::tick(bool hold_panel_campaign) {
    const std::int64_t current = now();
    const int dt = last_tick_ms ? static_cast<int>(current - last_tick_ms) : 0;
    last_tick_ms = current;
    if (gag.running) {
        jisu::gag_tick(gag, current, !theme::client_animation());
        if (panel && IsWindowVisible(panel)) {
            // The host repaints the card on its own timer; force a redraw when progress moves.
            InvalidateRect(panel, nullptr, FALSE);
        }
    }
    const bool panel_visible = active() && panel && IsWindowVisible(panel);
    if (!panel_visible || hold_panel_campaign || arcade || engaged_notice) {
        next_panel_rotation = 0;
    } else {
        const auto intensity = scheduler.settings.intensity;
        const int interval = intensity == jisu::Intensity::Mild ? 20000 : intensity == jisu::Intensity::Bundleware ? 6000 : 10000;
        if (!next_panel_rotation) next_panel_rotation = current + interval;
        if (current >= next_panel_rotation) {
            panel_campaign = (panel_campaign + 1) % static_cast<int>(jisu::popup_catalog().size());
            next_panel_rotation = current + interval;
        }
    }
    if (panel_visible) {
        ticker_tick(ticker, headline_width, std::max(1, ticker_rect.w - kTickerBadgeDip), dt,
                    !theme::client_animation(), static_cast<int>(jisu::ticker_ids().size()), current);
    }
    if (arcade || engaged_notice) return;
    for (std::size_t index = popups.size(); index > 0; --index) {
        HWND hwnd = popups[index - 1];
        auto* notice = reinterpret_cast<Notice*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (!notice || !notice->expires_at || current < notice->expires_at) continue;
        RECT frame{};
        POINT cursor{};
        if (GetCursorPos(&cursor) && GetWindowRect(hwnd, &frame) && PtInRect(&frame, cursor))
            notice->expires_at = current + 1500;
        else
            close_popup(hwnd, false);
    }
    if (splash) InvalidateRect(splash, nullptr, FALSE);
    const int count = static_cast<int>(jisu::popup_catalog().size());
    const auto event = scheduler.poll(current, count);
    if (event.action == jisu::Action::CloseSplash) close_splash();
    else if (event.action == jisu::Action::OpenPopup) open_popup(event.catalog_index);
}

void AdChrome::disable_now(const std::filesystem::path& data_dir) {
    scheduler.disable_now();
    close_all_ads();
    persist(data_dir);
    if (on_ads_changed) on_ads_changed();
}

void AdChrome::apply_settings(const jisu::Settings& settings, const std::filesystem::path& data_dir) {
    const bool was = active();
    scheduler.set_settings(settings, now(), static_cast<int>(jisu::popup_catalog().size()));
    if (!active()) close_all_ads();
    else if (!was && scheduler.splash_visible && !splash) open_splash();
    persist(data_dir);
    if (on_ads_changed) on_ads_changed();
}

bool AdChrome::handle_escape() {
    if (membership && IsWindowVisible(membership)) {
        DestroyWindow(membership);
        membership = nullptr;
        return true;
    }
    if (splash) {
        scheduler.on_splash_closed(now());
        close_splash();
        return true;
    }
    if (!popups.empty()) {
        close_popup(popups.back(), true);
        return true;
    }
    return false;
}

void AdChrome::add_panel_extras(burndot::PanelLayout& layout, bool show_footer) {
    ticker_rect = {};
    if (!show_footer) return;
    constexpr int pad = 16;
    ticker_rect = {pad, layout.height - pad + jisu::kButtonBandDip, layout.width - 2 * pad, 18};
    layout.height += jisu::kAdBandDip;
}

void AdChrome::paint_ticker(ID2D1RenderTarget& rt, IDWriteTextFormat* font) {
    if (!active() || ticker_rect.w <= 0 || !font) return;
    const float x = static_cast<float>(ticker_rect.x + theme::shadow);
    const float y = static_cast<float>(ticker_rect.y + theme::shadow);
    const float w = static_cast<float>(ticker_rect.w);
    const float h = static_cast<float>(ticker_rect.h);
    const auto& ids = jisu::ticker_ids();
    if (ids.empty()) return;
    const int index = std::clamp(ticker.headline_index, 0, static_cast<int>(ids.size()) - 1);
    const std::wstring line = text(ids[static_cast<std::size_t>(index)]);
    if (measured_headline != index && dwrite) {
        IDWriteTextLayout* layout = nullptr;
        if (SUCCEEDED(dwrite->CreateTextLayout(line.c_str(), static_cast<UINT32>(line.size()), font, 4096.f, h, &layout))) {
            DWRITE_TEXT_METRICS metrics{};
            if (SUCCEEDED(layout->GetMetrics(&metrics))) {
                headline_width = static_cast<int>(std::ceil(metrics.width));
                measured_headline = index;
            }
            layout->Release();
        }
    }
    ID2D1SolidColorBrush* brush = nullptr;
    if (FAILED(rt.CreateSolidColorBrush(D2D1::ColorF(theme::color(Role::InkMuted)), &brush))) return;
    const std::wstring badge = text("adBadge");
    const D2D1_RECT_F badge_box{x, y, x + kTickerBadgeDip, y + h};
    rt.DrawText(badge.c_str(), static_cast<UINT32>(badge.size()), font, badge_box, brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    D2D1_RECT_F clip{badge_box.right, y, x + w, y + h};
    rt.PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
    const float offset = theme::client_animation() ? static_cast<float>(ticker.pixel_offset) : 0.f;
    D2D1_RECT_F box{clip.left - offset, y, clip.left - offset + std::max(w, static_cast<float>(headline_width + 2)), y + h};
    rt.DrawText(line.c_str(), static_cast<UINT32>(line.size()), font, box, brush);
    rt.PopAxisAlignedClip();
    brush->Release();
}

void AdChrome::on_panel_hit(int id) {
    if (!active()) return;
    if (id != jisu::kHitClean && id != jisu::kHitBoost) return;
    if (gag.running) return;
    const auto kind = id == jisu::kHitClean ? jisu::GagKind::Clean : jisu::GagKind::Boost;
    const int results = static_cast<int>(
        (kind == jisu::GagKind::Clean ? jisu::clean_result_ids() : jisu::boost_result_ids()).size());
    jisu::gag_start(gag, kind, scheduler.rng, now(), results);
}

void AdChrome::show_membership(HWND owner) {
    if (membership) {
        SetForegroundWindow(membership);
        return;
    }
    const UINT dpi_now = owner ? window_dpi(owner) : dpi();
    RECT frame{0, 0, pixels(400, dpi_now), pixels(460, dpi_now)};
    const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    const DWORD ex = WS_EX_DLGMODALFRAME | WS_EX_TOPMOST;
    adjust_frame(frame, style, ex, dpi_now);
    const auto work = owner ? burndot::WorkArea{} : ball_work();
    burndot::WorkArea area = ball_work();
    if (owner) {
        HMONITOR monitor = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info)) {
            area = {info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom};
        }
    }
    (void)work;
    const auto placed = burndot::center_in_work(area, frame.right - frame.left, frame.bottom - frame.top);
    membership = CreateWindowExW(ex, L"BurnDotJisuMember", text("memberTitle").c_str(), style, placed.outer.x, placed.outer.y,
                                 placed.outer.w, placed.outer.h, owner, nullptr, instance, this);
    if (!membership) return;
    const int pad = pixels(16, dpi_now);
    HWND poor = CreateWindowW(L"BUTTON", text("memberPoor").c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                              pad, pixels(360, dpi_now), pixels(360, dpi_now), pixels(32, dpi_now), membership,
                              reinterpret_cast<HMENU>(1), instance, nullptr);
    HWND back = CreateWindowW(L"BUTTON", text("memberBack").c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP, pad,
                              pixels(396, dpi_now), pixels(360, dpi_now), pixels(28, dpi_now), membership,
                              reinterpret_cast<HMENU>(2), instance, nullptr);
    current_chinese = true;
    static HFONT member_font = nullptr;
    if (!member_font) member_font = make_font(membership, 15, false, true);
    if (member_font) {
        if (poor) SendMessageW(poor, WM_SETFONT, reinterpret_cast<WPARAM>(member_font), TRUE);
        if (back) SendMessageW(back, WM_SETFONT, reinterpret_cast<WPARAM>(member_font), TRUE);
    }
    ShowWindow(membership, SW_SHOW);
    SetForegroundWindow(membership);
}

void AdChrome::reclamp() {
    std::vector<burndot::PxRect> occupied;
    const auto place = [&](HWND hwnd) {
        auto* notice = reinterpret_cast<Notice*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (!notice) return;
        const auto p = notice_bounds(notice->compact, occupied);
        occupied.push_back(p);
        RECT frame{};
        if (GetWindowRect(hwnd, &frame) && frame.left == p.x && frame.top == p.y &&
            frame.right - frame.left == p.w && frame.bottom - frame.top == p.h) return;
        SetWindowPos(hwnd, nullptr, p.x, p.y, p.w, p.h, SWP_NOACTIVATE | SWP_NOZORDER);
    };
    if (splash) place(splash);
    for (HWND hwnd : popups) place(hwnd);
}

void AdChrome::shutdown() {
    close_all_ads();
}

UINT AdChrome::dpi() const { return ball ? window_dpi(ball) : 96; }

burndot::WorkArea AdChrome::ball_work() const {
    HMONITOR monitor = ball ? MonitorFromWindow(ball, MONITOR_DEFAULTTONEAREST)
                            : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return {0, 0, 800, 600};
    return {info.rcWork.left, info.rcWork.top, info.rcWork.right, info.rcWork.bottom};
}

burndot::PxRect AdChrome::ball_rect() const {
    RECT r{};
    if (ball) GetWindowRect(ball, &r);
    return {r.left, r.top, r.right - r.left, r.bottom - r.top};
}

std::wstring AdChrome::text(const char* id) const {
    const char* value = jisu::tr(language, id);
    if (!value) value = id;
    return widen(value);
}

LRESULT CALLBACK AdChrome::notice_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        const auto* initial = static_cast<const Notice*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        auto* notice = new (std::nothrow) Notice(*initial);
        if (!notice) return FALSE;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(notice));
    }
    auto* notice = reinterpret_cast<Notice*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!notice) return DefWindowProcW(hwnd, message, wparam, lparam);
    auto& host = notice->host;
    const auto& campaign = notice->campaign;
    const auto& card = campaign.frames[notice->frame];
    switch (message) {
        case WM_CREATE: {
            const auto add = [&](int id, const char* label) {
                return CreateWindowW(L"BUTTON", host.text(label).c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                     0, 0, 0, 0, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                     host.instance, nullptr);
            };
            if (!add(kPrimaryAction, card.action_id) || !add(kDisableAds, "disableAdsNow")) return -1;
            return 0;
        }
        case WM_SIZE:
            layout_creative_actions(hwnd, kPrimaryAction, kDisableAds);
            return 0;
        case WM_DRAWITEM:
            paint_creative_action(*reinterpret_cast<DRAWITEMSTRUCT*>(lparam), campaign.style, wparam == kPrimaryAction, notice->compact);
            return TRUE;
        case WM_PAINT: {
            const int remaining = notice->splash && host.scheduler.splash_visible
                ? static_cast<int>(std::max<std::int64_t>(0, host.scheduler.splash_deadline_ms - host.now() + 999) / 1000)
                : -1;
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            if (notice->compact)
                paint_activity_notification(dc, hwnd, campaign.style, host.text(card.title_id), host.text(card.body_id), remaining);
            else
                paint_creative(dc, hwnd, campaign.style, host.text(card.title_id), host.text(card.body_id),
                               remaining, static_cast<int>(notice->frame) - 1);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_COMMAND:
            if (HIWORD(wparam) != BN_CLICKED) break;
            if (LOWORD(wparam) == kDisableAds) {
                host.disable_now(host.folder);
                return 0;
            }
            if (LOWORD(wparam) == kPrimaryAction) {
                if (notice->frame + 1 < campaign.frames.size()) {
                    host.engage_notice(hwnd);
                    const auto& next = campaign.frames[++notice->frame];
                    SetWindowTextW(hwnd, host.text(next.title_id).c_str());
                    SetWindowTextW(GetDlgItem(hwnd, kPrimaryAction), host.text(next.action_id).c_str());
                    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
                } else if (campaign.style == jisu::CreativeStyle::Drama) {
                    SendMessageW(hwnd, WM_CLOSE, 0, 0);
                } else {
                    host.show_arcade(campaign.style == jisu::CreativeStyle::BlindBox);
                }
                return 0;
            }
            break;
        case WM_MOUSEACTIVATE: return host.engaged_notice == hwnd ? MA_ACTIVATE : MA_NOACTIVATE;
        case WM_LBUTTONUP: {
            POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)};
            RECT close = creative_close_rect(hwnd);
            if (PtInRect(&close, pt)) SendMessageW(hwnd, WM_CLOSE, 0, 0);
            else if (notice->compact) host.engage_notice(hwnd);
            return 0;
        }
        case WM_CLOSE:
            if (notice->splash) {
                host.scheduler.on_splash_closed(host.now());
                host.close_splash();
            } else {
                host.close_popup(hwnd, true);
            }
            return 0;
        case WM_DPICHANGED:
            suggested_rect(hwnd, lparam);
            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            return 0;
        case WM_NCDESTROY:
            if (host.engaged_notice == hwnd) {
                host.engaged_notice = nullptr;
                if (host.active()) host.scheduler.schedule_next(host.now());
            }
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            delete notice;
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT CALLBACK AdChrome::member_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        auto* self = static_cast<AdChrome*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<AdChrome*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
    switch (message) {
        case WM_PAINT: {
            current_chinese = self->language == "zh";
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(hwnd, &paint);
            RECT client{};
            GetClientRect(hwnd, &client);
            HBRUSH bg = CreateSolidBrush(bg_color());
            FillRect(dc, &client, bg);
            DeleteObject(bg);
            const UINT dpi_now = window_dpi(hwnd);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, ink_color());
            HFONT title_font = make_font(hwnd, 16, true, current_chinese);
            HGDIOBJ old = SelectObject(dc, title_font);
            RECT title{pixels(16, dpi_now), pixels(12, dpi_now), client.right - pixels(16, dpi_now), pixels(40, dpi_now)};
            DrawTextW(dc, self->text("memberTitle").c_str(), -1, &title, DT_LEFT | DT_SINGLELINE);
            SelectObject(dc, old);
            DeleteObject(title_font);
            RECT face{pixels(110, dpi_now), pixels(48, dpi_now), pixels(290, dpi_now), pixels(228, dpi_now)};
            draw_joke_pattern(dc, face);
            HFONT body_font = make_font(hwnd, 12, false, current_chinese);
            old = SelectObject(dc, body_font);
            RECT cap{pixels(16, dpi_now), pixels(236, dpi_now), client.right - pixels(16, dpi_now), pixels(280, dpi_now)};
            SetTextColor(dc, accent_color());
            DrawTextW(dc, self->text("memberCaption").c_str(), -1, &cap, DT_CENTER | DT_WORDBREAK);
            RECT note{pixels(16, dpi_now), pixels(288, dpi_now), client.right - pixels(16, dpi_now), pixels(348, dpi_now)};
            SetTextColor(dc, ink_color());
            std::wstring note_text = self->text("memberScan");
            note_text += L"\r\n";
            note_text += self->text("memberNote");
            DrawTextW(dc, note_text.c_str(), -1, &note, DT_CENTER | DT_WORDBREAK);
            SelectObject(dc, old);
            DeleteObject(body_font);
            EndPaint(hwnd, &paint);
            return 0;
        }
        case WM_COMMAND:
            if (HIWORD(wparam) == BN_CLICKED && LOWORD(wparam) == 1) {
                self->scheduler.settings.intensity = jisu::Intensity::Off;
                self->disable_now(self->folder);
                return 0;
            }
            if (HIWORD(wparam) == BN_CLICKED && LOWORD(wparam) == 2) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (self->membership == hwnd) self->membership = nullptr;
            return 0;
        case WM_DPICHANGED:
            suggested_rect(hwnd, lparam);
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

}  // namespace ui
