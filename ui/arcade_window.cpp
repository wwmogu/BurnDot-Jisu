#include "arcade_window.hpp"
#include "dpi.hpp"
#include "jisu/arcade.hpp"
#include "theme.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <string>

namespace ui {
namespace {

enum Control { Title = 200, Disclosure, Coupon, Parcel, Goal, Hint, Tile, Restart = Tile + 6, Disable, Status };
constexpr UINT_PTR conceal_timer = 1;
constexpr int design_width = 430;
constexpr int design_height = 426;
constexpr wchar_t title[] = L"摸鱼营业厅";
constexpr std::array<const wchar_t*, 6> goods = {L"铅笔", L"胶带", L"便签", L"本子", L"印章", L"信封"};
constexpr std::array<const wchar_t*, 3> parcels = {L"搪瓷杯", L"帆布袋", L"小台灯"};

struct Palette {
    COLORREF paper, ink, secondary, line, tile, selected, on_selected;
};

Palette colors() {
    if (theme::high_contrast())
        return {GetSysColor(COLOR_WINDOW),       GetSysColor(COLOR_WINDOWTEXT), GetSysColor(COLOR_WINDOWTEXT),
                GetSysColor(COLOR_WINDOWTEXT),   GetSysColor(COLOR_BTNFACE),    GetSysColor(COLOR_HIGHLIGHT),
                GetSysColor(COLOR_HIGHLIGHTTEXT)};
    return {RGB(250, 246, 234), RGB(41, 43, 36), RGB(95, 81, 62),   RGB(151, 134, 105),
            RGB(255, 253, 246), RGB(36, 78, 64), RGB(255, 253, 243)};
}

enum class Icon { Pencil, Tape, Memo, Notebook, Stamp, Envelope, Box, Mug, Tote, Lamp };
constexpr std::array goods_icons{Icon::Pencil, Icon::Tape, Icon::Memo, Icon::Notebook, Icon::Stamp, Icon::Envelope};
constexpr std::array parcel_icons{Icon::Mug, Icon::Tote, Icon::Lamp};

void draw_icon(HDC dc, int x, int y, int size, Icon icon, bool signed_for, COLORREF ink, COLORREF fill) {
    const int saved = SaveDC(dc);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 24, 24, nullptr);
    SetViewportExtEx(dc, size, size, nullptr);
    SetViewportOrgEx(dc, x, y, nullptr);
    HPEN pen = CreatePen(PS_SOLID, 2, ink);
    SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, fill);
    auto line = [&](std::initializer_list<POINT> points) {
        Polyline(dc, points.begin(), static_cast<int>(points.size()));
    };
    auto shape = [&](std::initializer_list<POINT> points) {
        Polygon(dc, points.begin(), static_cast<int>(points.size()));
    };
    switch (icon) {
        case Icon::Pencil:
            shape({{3, 21}, {5, 14}, {16, 3}, {21, 8}, {10, 19}});
            line({{13, 6}, {18, 11}});
            line({{5, 14}, {10, 19}});
            break;
        case Icon::Tape:
            shape({{10, 14}, {20, 14}, {22, 19}, {11, 19}});
            Ellipse(dc, 2, 3, 19, 20);
            Ellipse(dc, 7, 8, 14, 15);
            break;
        case Icon::Memo:
            shape({{3, 3}, {21, 3}, {21, 14}, {14, 21}, {3, 21}});
            line({{14, 20}, {14, 14}, {20, 14}});
            line({{6, 8}, {15, 8}});
            break;
        case Icon::Notebook:
            RoundRect(dc, 4, 2, 21, 22, 4, 4);
            line({{8, 3}, {8, 21}});
            line({{11, 8}, {17, 8}});
            break;
        case Icon::Stamp:
            shape({{5, 15},
                   {9, 12},
                   {10, 9},
                   {8, 7},
                   {8, 4},
                   {10, 2},
                   {14, 2},
                   {16, 4},
                   {16, 7},
                   {14, 9},
                   {15, 12},
                   {19, 15},
                   {19, 18},
                   {5, 18}});
            line({{3, 21}, {21, 21}});
            break;
        case Icon::Envelope:
            Rectangle(dc, 2, 5, 22, 20);
            line({{3, 6}, {12, 13}, {21, 6}});
            break;
        case Icon::Box:
            shape({{2, 7}, {12, 2}, {22, 7}, {22, 17}, {12, 22}, {2, 17}});
            line({{2, 7}, {12, 12}, {22, 7}});
            line({{12, 12}, {12, 22}});
            line({{7, 4}, {17, 9}, {17, 12}});
            break;
        case Icon::Mug:
            RoundRect(dc, 13, 7, 23, 16, 5, 5);
            RoundRect(dc, 3, 4, 17, 20, 5, 5);
            line({{4, 7}, {16, 7}});
            break;
        case Icon::Tote:
            RoundRect(dc, 7, 2, 17, 15, 6, 6);
            shape({{5, 8}, {19, 8}, {21, 21}, {3, 21}});
            line({{8, 8}, {8, 11}});
            line({{16, 8}, {16, 11}});
            break;
        case Icon::Lamp:
            line({{7, 20}, {7, 16}, {15, 8}});
            shape({{11, 7}, {16, 3}, {21, 8}, {18, 13}});
            line({{3, 21}, {14, 21}});
            break;
    }
    if (signed_for) {
        SetDCBrushColor(dc, ink);
        Ellipse(dc, 12, 12, 25, 25);
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, fill);
        line({{15, 18}, {17, 20}, {22, 15}});
    }
    RestoreDC(dc, saved);
    DeleteObject(pen);
}

struct Options {
    jisu::Rng& rng;
    void (*disable_ads)();
    void (*on_close)();
    bool parcels_first;
};

struct Arcade {
    HWND hwnd;
    Options options;
    jisu::CouponRound coupon{};
    jisu::ParcelRound parcel{};
    bool sorting = false;
    UINT dpi = 0;
    HFONT body_font{}, heading_font{}, goal_font{};

    ~Arcade() {
        for (HFONT font : {body_font, heading_font, goal_font})
            if (font) DeleteObject(font);
    }

    HWND item(int id) const { return GetDlgItem(hwnd, id); }

    void caption(int id, const std::wstring& text) const {
        SetWindowTextW(item(id), text.c_str());
        InvalidateRect(item(id), nullptr, TRUE);
    }

    bool add(int id, const wchar_t* label, bool button, DWORD align = SS_LEFT) const {
        const DWORD style = WS_CHILD | WS_VISIBLE | (button ? WS_TABSTOP | BS_OWNERDRAW : align | SS_CENTERIMAGE);
        return CreateWindowExW(0, button ? L"BUTTON" : L"STATIC", label, style, 0, 0, 1, 1, hwnd,
                               reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                               reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(hwnd, GWLP_HINSTANCE)),
                               nullptr) != nullptr;
    }

    bool create_controls() {
        if (!add(Title, title, false) || !add(Disclosure, L"广告 · 仅为讽刺", false, SS_RIGHT) ||
            !add(Coupon, L"凑单刚刚好", true) || !add(Parcel, L"驿站翻翻牌", true) || !add(Goal, L"", false) ||
            !add(Hint, L"", false))
            return false;
        for (int i = 0; i < 6; ++i)
            if (!add(Tile + i, L"", true)) return false;
        if (!add(Status, L"", false) || !add(Restart, L"再来一局", true) || !add(Disable, L"立即关闭广告", true))
            return false;
        sorting = options.parcels_first;
        coupon.reset(options.rng);
        parcel.reset(options.rng);
        refresh();
        return true;
    }

    void set_fonts(UINT current) {
        auto make = [&](int height, int weight) {
            return CreateFontW(-pixels(height, current), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                               theme::family(true));
        };
        const std::array old = {body_font, heading_font, goal_font};
        body_font = make(14, FW_MEDIUM);
        heading_font = make(26, FW_BOLD);
        goal_font = make(20, FW_BOLD);
        for (int id = Title; id <= Status; ++id) {
            HFONT font = id == Title ? heading_font : id == Goal ? goal_font : body_font;
            SendMessageW(item(id), WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
        }
        for (HFONT font : old)
            if (font) DeleteObject(font);
        dpi = current;
    }

    void layout() {
        RECT client{};
        GetClientRect(hwnd, &client);
        const auto current = window_dpi(hwnd);
        if (dpi != current) set_fonts(current);
        const int width = MulDiv(client.right, 96, dpi);
        const int inner = width - 44;
        auto place = [&](int id, int left, int top, int w, int height) {
            const int y = MulDiv(top, client.bottom, design_height);
            MoveWindow(item(id), pixels(left, dpi), y, pixels(w, dpi),
                       MulDiv(top + height, client.bottom, design_height) - y, TRUE);
        };
        const int half = (inner - 8) / 2;
        place(Title, 22, 10, inner - 120, 39);
        place(Disclosure, width - 148, 15, 126, 29);
        place(Coupon, 22, 66, half, 33);
        place(Parcel, 30 + half, 66, inner - half - 8, 33);
        place(Goal, 22, 114, inner, 33);
        place(Hint, 22, 148, inner, 25);
        for (int i = 0; i < 6; ++i) {
            const int col = i % 3;
            const int x = col * (inner + 8) / 3;
            const int next = (col + 1) * (inner + 8) / 3;
            place(Tile + i, 22 + x, 186 + (i / 3) * 61, next - x - 8, 53);
        }
        place(Status, 22, 312, inner, 34);
        place(Restart, 22, 370, half, 36);
        place(Disable, 30 + half, 370, inner - half - 8, 36);
        InvalidateRect(hwnd, nullptr, TRUE);
    }

    bool marked(int id) const {
        if (id == Coupon) return !sorting;
        if (id == Parcel) return sorting;
        if (id < Tile || id >= Tile + 6) return false;
        return sorting ? parcel.revealed(id - Tile) || parcel.matched(id - Tile) : coupon.selected(id - Tile);
    }

    void refresh() {
        const int sum = coupon.total();
        if (sorting) {
            caption(Goal, L"签收三对相同的包裹");
            caption(Hint, L"每次打开两个柜门，记住包裹的位置。");
            const auto turns = std::to_wstring(parcel.turns());
            caption(Status, parcel.won()
                                ? L"全部签收，用了 " + turns + L" 次！今日驿站提前打烊。"
                                : L"已翻 " + turns + L" 次" + (parcel.waiting() ? L"　这两个包裹不同。" : L""));
        } else {
            caption(Goal, L"凑到 " + std::to_wstring(coupon.target) + L" 元整");
            caption(Hint, L"点选商品凑单，再点一次就能放回。");
            std::wstring status = L"已选 " + std::to_wstring(sum) + L" 元";
            if (coupon.won())
                status += L"　刚刚好！获得空气优惠券一张。";
            else if (sum > coupon.target)
                status += L"　多了 " + std::to_wstring(sum - coupon.target) + L" 元";
            else
                status += L"　还差 " + std::to_wstring(coupon.target - sum) + L" 元";
            caption(Status, status);
        }
        for (int i = 0; i < 6; ++i) {
            std::wstring label;
            if (sorting) {
                label = std::to_wstring(i + 1) + L" 号柜";
                if (parcel.matched(i)) label += L" · 已签收";
                label += L"\n";
                label += marked(Tile + i) ? parcels[parcel.symbols[i]] : L"待拆件";
            } else {
                label = goods[i];
                if (coupon.selected(i)) label += L" · 已选";
                label += L"\n" + std::to_wstring(coupon.prices[i]) + L" 元";
            }
            caption(Tile + i, label);
        }
        InvalidateRect(item(Coupon), nullptr, FALSE);
        InvalidateRect(item(Parcel), nullptr, FALSE);
    }

    void play(int id) {
        if (id == Coupon || id == Parcel) {
            sorting = id == Parcel;
        } else if (id == Restart) {
            if (sorting) {
                KillTimer(hwnd, conceal_timer);
                parcel.reset(options.rng);
            } else {
                coupon.reset(options.rng);
            }
        } else if (id >= Tile && id < Tile + 6) {
            const int index = id - Tile;
            if (sorting) {
                if (parcel.waiting()) return;
                parcel.flip(index);
                if (parcel.waiting() && !SetTimer(hwnd, conceal_timer, 900, nullptr)) parcel.conceal();
            } else {
                coupon.toggle(index);
            }
        } else {
            return;
        }
        refresh();
    }

    void draw_button(const DRAWITEMSTRUCT& draw) const {
        const auto p = colors();
        const bool active = marked(draw.CtlID) || (draw.itemState & ODS_SELECTED);
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        const int saved = SaveDC(draw.hDC);
        SetDCBrushColor(draw.hDC, active ? p.selected : p.tile);
        FillRect(draw.hDC, &draw.rcItem, brush);
        SetDCBrushColor(draw.hDC, active ? p.selected : p.line);
        FrameRect(draw.hDC, &draw.rcItem, brush);
        const COLORREF text = active ? p.on_selected : theme::high_contrast() ? GetSysColor(COLOR_BTNTEXT) : p.ink;
        SetTextColor(draw.hDC, text);
        SetBkMode(draw.hDC, TRANSPARENT);
        SelectObject(draw.hDC, body_font);
        wchar_t label[96]{};
        GetWindowTextW(draw.hwndItem, label, static_cast<int>(std::size(label)));
        RECT box = draw.rcItem;
        std::wstring display = label;
        UINT flags = DT_CENTER | DT_NOPREFIX | DT_WORDBREAK;
        if (draw.CtlID >= Tile && draw.CtlID < Tile + 6) {
            const int i = static_cast<int>(draw.CtlID) - Tile;
            const bool signed_for = sorting && parcel.matched(i);
            // The complete status stays in the native button's accessible name.
            const std::wstring compact =
                signed_for ? std::to_wstring(i + 1) + L"号柜 · 签收\n" + parcels[parcel.symbols[i]] : display;
            RECT natural{};
            DrawTextW(draw.hDC, compact.c_str(), -1, &natural, DT_CALCRECT | DT_NOPREFIX);
            const int inset = pixels(8, dpi), size = pixels(21, dpi), gap = pixels(6, dpi);
            if (box.right - box.left >= inset * 2 + size + gap + natural.right &&
                box.bottom - box.top >= natural.bottom + pixels(4, dpi)) {
                const Icon icon = !sorting             ? goods_icons[i]
                                  : parcel.revealed(i) ? parcel_icons[parcel.symbols[i]]
                                                       : Icon::Box;
                const bool system = theme::high_contrast();
                const COLORREF ink = active || system ? text : RGB(132, 67, 31);
                const COLORREF paper = active ? p.selected : system ? p.tile : RGB(252, 230, 181);
                draw_icon(draw.hDC, box.left + inset, (box.top + box.bottom - size) / 2, size, icon, signed_for, ink,
                          paper);
                box.left += inset + size + gap;
                box.right -= inset;
                display = compact;
                flags = DT_LEFT | DT_NOPREFIX | DT_WORDBREAK;
            }
        }
        RECT measured = box;
        DrawTextW(draw.hDC, display.c_str(), -1, &measured, flags | DT_CALCRECT);
        box.top += std::max(0L, (box.bottom - box.top - (measured.bottom - measured.top)) / 2);
        DrawTextW(draw.hDC, display.c_str(), -1, &box, flags);
        if (draw.itemState & ODS_FOCUS) {
            RECT ring = draw.rcItem;
            const int inset = pixels(3, dpi);
            InflateRect(&ring, -inset, -inset);
            DrawFocusRect(draw.hDC, &ring);
        }
        RestoreDC(draw.hDC, saved);
    }

    void paint() const {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT client{};
        GetClientRect(hwnd, &client);
        const auto p = colors();
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, p.paper);
        FillRect(dc, &ps.rcPaint, brush);
        SetDCBrushColor(dc, p.line);
        // Perforations separate the heading and the detachable action stub.
        const int inset = pixels(16, dpi);
        const int dash = pixels(4, dpi);
        for (int along : {55, 356}) {
            const int y = MulDiv(along, client.bottom, design_height);
            for (int x = inset; x < client.right - inset; x += 2 * dash) {
                RECT mark{x, y, x + dash, y + 1};
                FillRect(dc, &mark, brush);
            }
        }
        EndPaint(hwnd, &ps);
    }
};

INT_PTR CALLBACK dialog_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* game = reinterpret_cast<Arcade*>(GetWindowLongPtrW(hwnd, DWLP_USER));
    if (msg == WM_INITDIALOG) {
        game = new Arcade{hwnd, *reinterpret_cast<const Options*>(lp)};
        SetWindowLongPtrW(hwnd, DWLP_USER, reinterpret_cast<LONG_PTR>(game));
        SetWindowTextW(hwnd, title);
        if (!game->create_controls()) {
            DestroyWindow(hwnd);
            return FALSE;
        }
        const auto monitor = MonitorFromWindow(GetWindow(hwnd, GW_OWNER), MONITOR_DEFAULTTOPRIMARY);
        const UINT dpi = dpi_for_monitor(monitor);
        RECT frame{0, 0, pixels(design_width, dpi), pixels(design_height, dpi)};
        adjust_frame(frame, static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE)),
                     static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)), dpi);
        const auto pos =
            burndot::center_in_work(work_of(monitor), frame.right - frame.left, frame.bottom - frame.top).outer;
        SetWindowPos(hwnd, nullptr, pos.x, pos.y, pos.w, pos.h, SWP_NOACTIVATE | SWP_NOZORDER);
        game->layout();
        SetFocus(game->item(game->sorting ? Parcel : Coupon));
        return FALSE;
    }
    if (!game) return FALSE;
    switch (msg) {
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id == IDCANCEL) {
                DestroyWindow(hwnd);
            } else if (HIWORD(wp) == BN_CLICKED) {
                if (id == IDOK) id = GetDlgCtrlID(GetFocus());
                if (id == Disable) {
                    const auto disable = game->options.disable_ads;
                    if (disable) disable();
                } else {
                    game->play(id);
                }
            }
            return TRUE;
        }
        case WM_TIMER:
            if (wp != conceal_timer) return FALSE;
            KillTimer(hwnd, conceal_timer);
            game->parcel.conceal();
            if (game->sorting) game->refresh();
            return TRUE;
        case WM_SIZE:
            game->layout();
            return TRUE;
        case WM_DPICHANGED:
            suggested_rect(hwnd, lp);
            game->layout();
            return TRUE;
        case WM_CTLCOLORSTATIC: {
            const auto p = colors();
            auto dc = reinterpret_cast<HDC>(wp);
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
            SetTextColor(dc, id == Hint || id == Disclosure ? p.secondary : p.ink);
            SetBkColor(dc, p.paper);
            SetDCBrushColor(dc, p.paper);
            return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
        }
        case WM_DRAWITEM:
            game->draw_button(*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
            return TRUE;
        case WM_PAINT:
            game->paint();
            return TRUE;
        case WM_SYSCOLORCHANGE:
        case WM_SETTINGCHANGE:
            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            return FALSE;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return TRUE;
        case WM_NCDESTROY: {
            const auto notify = game->options.on_close;
            SetWindowLongPtrW(hwnd, DWLP_USER, 0);
            delete game;
            if (notify) notify();
            return FALSE;
        }
    }
    return FALSE;
}

}  // namespace

HWND open_arcade(HWND owner, HINSTANCE instance, jisu::Rng& rng, void (*disable_ads)(), void (*on_close)(),
                 bool parcels_first) {
    struct alignas(DWORD) Template {
        DLGTEMPLATE dialog;
        WORD menu, window_class, caption;
    } layout{};
    layout.dialog.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN | DS_MODALFRAME;
    Options options{rng, disable_ads, on_close, parcels_first};
    HWND window =
        CreateDialogIndirectParamW(instance, &layout.dialog, owner, dialog_proc, reinterpret_cast<LPARAM>(&options));
    if (window) ShowWindow(window, SW_SHOW);
    return window;
}
}  // namespace ui
