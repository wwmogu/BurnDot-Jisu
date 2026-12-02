#include "ads.hpp"

#include "utf.hpp"
#include "burndot/geometry.hpp"

#include <chrono>
#include <cmath>
#include <algorithm>
#include <windowsx.h>

namespace ui {
namespace {

constexpr int kSplashW = 340;
constexpr int kSplashH = 210;
constexpr int kPopupW = 300;
constexpr int kPopupH = 180;
constexpr int kCloseDip = 14;
constexpr int kGapDip = 12;

AdChrome* g_ads = nullptr;

std::int64_t steady_ms() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count();
}

bool high_contrast() { return theme::high_contrast(); }
bool current_chinese = false;

COLORREF bg_color() { return high_contrast() ? GetSysColor(COLOR_WINDOW) : RGB(248, 244, 232); }
COLORREF ink_color() { return high_contrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(40, 36, 30); }
COLORREF muted_color() { return high_contrast() ? GetSysColor(COLOR_GRAYTEXT) : RGB(150, 148, 142); }
COLORREF accent_color() { return high_contrast() ? GetSysColor(COLOR_HIGHLIGHT) : RGB(196, 120, 40); }
COLORREF close_fg() { return high_contrast() ? GetSysColor(COLOR_WINDOWTEXT) : RGB(168, 166, 160); }
COLORREF close_bg() { return high_contrast() ? GetSysColor(COLOR_WINDOW) : RGB(230, 226, 214); }

HFONT make_font(HWND hwnd, int dip, bool bold, bool chinese) {
    const UINT dpi = window_dpi(hwnd);
    return CreateFontW(-pixels(dip, dpi), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                       theme::family(chinese));
}

RECT close_rect(HWND hwnd) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const UINT dpi = window_dpi(hwnd);
    const int size = pixels(kCloseDip, dpi);
    const int pad = pixels(6, dpi);
    return RECT{client.right - pad - size, pad, client.right - pad, pad + size};
}

bool in_rect(const RECT& r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

void draw_badge(HDC dc, HWND hwnd, const std::wstring& text) {
    const UINT dpi = window_dpi(hwnd);
    RECT box{pixels(10, dpi), pixels(8, dpi), pixels(160, dpi), pixels(26, dpi)};
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, muted_color());
    HFONT font = make_font(hwnd, 10, false, current_chinese);
    HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, text.c_str(), -1, &box, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old);
    DeleteObject(font);
}

void draw_close(HDC dc, HWND hwnd) {
    const RECT r = close_rect(hwnd);
    HBRUSH brush = CreateSolidBrush(close_bg());
    HPEN pen = CreatePen(PS_SOLID, 1, close_fg());
    HGDIOBJ old_b = SelectObject(dc, brush);
    HGDIOBJ old_p = SelectObject(dc, pen);
    Rectangle(dc, r.left, r.top, r.right, r.bottom);
    SelectObject(dc, old_p);
    SelectObject(dc, old_b);
    DeleteObject(pen);
    DeleteObject(brush);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, close_fg());
    HFONT font = make_font(hwnd, 9, false, current_chinese);
    HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, L"x", 1, const_cast<RECT*>(&r), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old);
    DeleteObject(font);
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
    g_ads = &chrome;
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
    add(L"BurnDotJisuSplash", splash_proc);
    add(L"BurnDotJisuPopup", popup_proc);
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
    scheduler.start(last_tick_ms, static_cast<int>(jisu::popup_catalog().size()));
    if (scheduler.splash_visible) open_splash();
}

void AdChrome::open_splash() {
    if (splash || !ball) return;
    const UINT dpi_now = dpi();
    RECT frame{0, 0, pixels(kSplashW, dpi_now), pixels(kSplashH, dpi_now)};
    const DWORD style = WS_POPUP | WS_BORDER;
    const DWORD ex = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    adjust_frame(frame, style, ex, dpi_now);
    const auto work = ball_work();
    const auto placed = burndot::center_in_work(work, frame.right - frame.left, frame.bottom - frame.top);
    splash = CreateWindowExW(ex, L"BurnDotJisuSplash", text("splashTitle").c_str(), style, placed.outer.x, placed.outer.y,
                             placed.outer.w, placed.outer.h, ball, nullptr, instance, this);
    if (splash) ShowWindow(splash, SW_SHOWNOACTIVATE);
}

void AdChrome::close_splash() {
    if (!splash) return;
    HWND hwnd = splash;
    splash = nullptr;
    DestroyWindow(hwnd);
}


std::vector<burndot::PxRect> popup_rects(const std::vector<ui::AdChrome::Popup>& popups, HWND skip = nullptr) {
    std::vector<burndot::PxRect> rects;
    for (const auto& item : popups) {
        if (!item.hwnd || item.hwnd == skip) continue;
        RECT frame{};
        if (!GetWindowRect(item.hwnd, &frame)) continue;
        rects.push_back({frame.left, frame.top, frame.right - frame.left, frame.bottom - frame.top});
    }
    return rects;
}

void AdChrome::open_popup(int catalog_index) {
    if (!ball || popups.size() >= 2) return;
    if (catalog_index < 0) catalog_index = 0;
    const UINT dpi_now = dpi();
    RECT frame{0, 0, pixels(kPopupW, dpi_now), pixels(kPopupH, dpi_now)};
    const DWORD style = WS_POPUP | WS_BORDER;
    const DWORD ex = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    adjust_frame(frame, style, ex, dpi_now);
    const int w = frame.right - frame.left;
    const int h = frame.bottom - frame.top;
    const auto placed = jisu::place_ad_popup(ball_work(), ball_rect(), w, h, pixels(kGapDip, dpi_now),
                                            static_cast<int>(popups.size()), popup_rects(popups));
    HWND hwnd = CreateWindowExW(ex, L"BurnDotJisuPopup", text(jisu::popup_catalog()[static_cast<std::size_t>(catalog_index)].title_id).c_str(),
                                style, placed.outer.x, placed.outer.y, placed.outer.w, placed.outer.h, ball, nullptr,
                                instance, this);
    if (!hwnd) {
        scheduler.on_popup_closed(now());
        return;
    }
    popups.push_back(Popup{hwnd, catalog_index});
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
}

void AdChrome::close_popup(HWND hwnd, bool from_user) {
    auto it = std::find_if(popups.begin(), popups.end(), [&](const Popup& item) { return item.hwnd == hwnd; });
    if (it == popups.end()) return;
    popups.erase(it);
    DestroyWindow(hwnd);
    if (from_user) scheduler.on_popup_closed(now());
}

void AdChrome::close_all_ads() {
    close_splash();
    auto list = popups;
    popups.clear();
    for (const auto& item : list) {
        if (item.hwnd) DestroyWindow(item.hwnd);
    }
}

void AdChrome::tick() {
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
    if (active() && panel && IsWindowVisible(panel)) {
        ticker_tick(ticker, 800, 300, dt, !theme::client_animation(), static_cast<int>(jisu::ticker_ids().size()),
                    current);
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
}

void AdChrome::apply_settings(const jisu::Settings& settings, const std::filesystem::path& data_dir) {
    const bool was = active();
    scheduler.set_settings(settings, now(), static_cast<int>(jisu::popup_catalog().size()));
    if (!active()) close_all_ads();
    else if (!was && scheduler.splash_visible && !splash) open_splash();
    persist(data_dir);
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
        close_popup(popups.back().hwnd, true);
        return true;
    }
    return false;
}

void AdChrome::add_panel_extras(burndot::PanelLayout& layout) {
    ticker_rect = {};
    if (!active()) return;
    const int pad = 16;
    const int left = pad;
    const int inner = layout.width - pad * 2;
    int y = layout.height - pad;
    const int btn_w = (inner - 8) / 2;
    auto caption = [&](jisu::GagKind kind, const char* idle_id) {
        if (gag.running && gag.kind == kind) {
            std::wstring text = this->text("gagWorking");
            const auto at = text.find(L"{n}");
            if (at != std::wstring::npos) text.replace(at, 3, std::to_wstring(gag.progress));
            return text;
        }
        if (gag.done && gag.kind == kind) {
            const auto& ids = kind == jisu::GagKind::Clean ? jisu::clean_result_ids() : jisu::boost_result_ids();
            const int index = std::clamp(gag.result_index, 0, static_cast<int>(ids.size()) - 1);
            return this->text(ids[static_cast<std::size_t>(index)]);
        }
        return this->text(idle_id);
    };
    // Buttons are added by the host as captioned extras after this call.
    (void)caption;
    (void)btn_w;
    (void)left;
    y += jisu::kButtonBandDip;
    ticker_rect = {left, y, inner, 18};
    y += jisu::kTickerBandDip;
    layout.height = y + pad;
}

void AdChrome::paint_ticker(ID2D1RenderTarget& rt, IDWriteTextFormat* font) {
    if (!active() || ticker_rect.w <= 0 || !font) return;
    const float x = static_cast<float>(ticker_rect.x + theme::shadow);
    const float y = static_cast<float>(ticker_rect.y + theme::shadow);
    const float w = static_cast<float>(ticker_rect.w);
    const float h = static_cast<float>(ticker_rect.h);
    const auto ids = jisu::ticker_ids();
    if (ids.empty()) return;
    const int index = std::clamp(ticker.headline_index, 0, static_cast<int>(ids.size()) - 1);
    const std::wstring line = text(ids[static_cast<std::size_t>(index)]);
    ID2D1SolidColorBrush* brush = nullptr;
    if (FAILED(rt.CreateSolidColorBrush(D2D1::ColorF(theme::adapt(theme::muted)), &brush))) return;
    D2D1_RECT_F clip{x, y, x + w, y + h};
    rt.PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_ALIASED);
    const float offset = theme::client_animation() ? static_cast<float>(ticker.pixel_offset) : 0.f;
    D2D1_RECT_F box{x - offset, y, x - offset + w * 4.f, y + h};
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
    if (splash) {
        RECT frame{};
        GetWindowRect(splash, &frame);
        const auto placed = burndot::center_in_work(ball_work(), frame.right - frame.left, frame.bottom - frame.top);
        SetWindowPos(splash, HWND_TOPMOST, placed.outer.x, placed.outer.y, placed.outer.w, placed.outer.h,
                     SWP_NOACTIVATE);
    }
    const UINT dpi_now = dpi();
    int slot = 0;
    for (const auto& item : popups) {
        if (!item.hwnd) continue;
        RECT frame{};
        GetWindowRect(item.hwnd, &frame);
        const auto placed =
            jisu::place_ad_popup(ball_work(), ball_rect(), frame.right - frame.left, frame.bottom - frame.top,
                                 pixels(kGapDip, dpi_now), slot++, popup_rects(popups, item.hwnd));
        SetWindowPos(item.hwnd, HWND_TOPMOST, placed.outer.x, placed.outer.y, placed.outer.w, placed.outer.h,
                     SWP_NOACTIVATE);
    }
}

void AdChrome::shutdown() {
    close_all_ads();
    if (membership) {
        DestroyWindow(membership);
        membership = nullptr;
    }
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

void AdChrome::paint_notice(HWND hwnd, bool is_splash, int catalog_index, int remaining_s) {
    current_chinese = language == "zh";
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    RECT client{};
    GetClientRect(hwnd, &client);
    HBRUSH bg = CreateSolidBrush(bg_color());
    FillRect(dc, &client, bg);
    DeleteObject(bg);
    draw_badge(dc, hwnd, text("adBadge"));
    draw_close(dc, hwnd);
    const UINT dpi_now = window_dpi(hwnd);
    RECT title{pixels(12, dpi_now), pixels(30, dpi_now), client.right - pixels(16, dpi_now), pixels(70, dpi_now)};
    RECT body{pixels(12, dpi_now), pixels(72, dpi_now), client.right - pixels(16, dpi_now),
              client.bottom - pixels(is_splash ? 48 : 28, dpi_now)};
    std::wstring heading;
    std::wstring copy;
    if (is_splash) {
        heading = text("splashTitle");
        copy = text("splashBody");
    } else {
        const auto& item = jisu::popup_catalog()[static_cast<std::size_t>(
            std::clamp(catalog_index, 0, static_cast<int>(jisu::popup_catalog().size()) - 1))];
        heading = text(item.title_id);
        copy = text(item.body_id);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink_color());
    HFONT title_font = make_font(hwnd, 15, true, current_chinese);
    HGDIOBJ old = SelectObject(dc, title_font);
    DrawTextW(dc, heading.c_str(), -1, &title, DT_LEFT | DT_WORDBREAK);
    SelectObject(dc, old);
    DeleteObject(title_font);
    HFONT body_font = make_font(hwnd, 12, false, current_chinese);
    old = SelectObject(dc, body_font);
    DrawTextW(dc, copy.c_str(), -1, &body, DT_LEFT | DT_WORDBREAK);
    if (is_splash) {
        RECT count{pixels(12, dpi_now), client.bottom - pixels(36, dpi_now), client.right - pixels(12, dpi_now),
                   client.bottom - pixels(8, dpi_now)};
        std::wstring number = std::to_wstring(std::max(remaining_s, 0));
        number += L"  ";
        number += text("adEscHint");
        SetTextColor(dc, accent_color());
        DrawTextW(dc, number.c_str(), -1, &count, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        RECT hint{pixels(12, dpi_now), client.bottom - pixels(24, dpi_now), client.right - pixels(12, dpi_now),
                  client.bottom - pixels(6, dpi_now)};
        SetTextColor(dc, muted_color());
        DrawTextW(dc, text("adEscHint").c_str(), -1, &hint, DT_LEFT | DT_SINGLELINE);
    }
    SelectObject(dc, old);
    DeleteObject(body_font);
    EndPaint(hwnd, &paint);
}

LRESULT CALLBACK AdChrome::splash_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        auto* self = static_cast<AdChrome*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<AdChrome*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
    switch (message) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT: {
            int remain = 0;
            if (self->scheduler.splash_deadline_ms > self->now()) {
                remain = static_cast<int>((self->scheduler.splash_deadline_ms - self->now() + 999) / 1000);
            }
            self->paint_notice(hwnd, true, 0, remain);
            return 0;
        }
        case WM_LBUTTONUP: {
            const int x = GET_X_LPARAM(lparam);
            const int y = GET_Y_LPARAM(lparam);
            if (in_rect(close_rect(hwnd), x, y)) {
                self->scheduler.on_splash_closed(self->now());
                self->close_splash();
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) {
                self->scheduler.on_splash_closed(self->now());
                self->close_splash();
                return 0;
            }
            break;
        case WM_CLOSE:
            self->scheduler.on_splash_closed(self->now());
            self->close_splash();
            return 0;
        case WM_DPICHANGED:
            suggested_rect(hwnd, lparam);
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT CALLBACK AdChrome::popup_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        auto* self = static_cast<AdChrome*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<AdChrome*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, message, wparam, lparam);
    auto index_of = [&] {
        for (const auto& item : self->popups) {
            if (item.hwnd == hwnd) return item.catalog_index;
        }
        return 0;
    };
    switch (message) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT:
            self->paint_notice(hwnd, false, index_of(), 0);
            return 0;
        case WM_LBUTTONUP: {
            self->close_popup(hwnd, true);
            return 0;
        }
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) {
                self->close_popup(hwnd, true);
                return 0;
            }
            break;
        case WM_CLOSE:
            self->close_popup(hwnd, true);
            return 0;
        case WM_DPICHANGED:
            suggested_rect(hwnd, lparam);
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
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
                self->scheduler.disable_now();
                self->close_all_ads();
                self->persist(self->folder);
                if (self->on_ads_changed) self->on_ads_changed();
                DestroyWindow(hwnd);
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
