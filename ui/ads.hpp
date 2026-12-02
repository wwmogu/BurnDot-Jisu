#pragma once

#include "jisu/ads.hpp"
#include "dpi.hpp"
#include "panel_window.hpp"
#include "theme.hpp"

#include "burndot/panel_layout.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

namespace ui {

class AdChrome {
public:
    jisu::Scheduler scheduler;
    jisu::GagShow gag;
    jisu::TickerState ticker;
    std::string language = "zh";
    std::filesystem::path folder;
    std::function<void()> on_ads_changed;
    HWND ball = nullptr;
    HWND panel = nullptr;
    HWND splash = nullptr;
    HWND membership = nullptr;
    HWND arcade = nullptr;
    HWND engaged_notice = nullptr;
    HINSTANCE instance = nullptr;
    IDWriteFactory* dwrite = nullptr;
    burndot::DipRect ticker_rect{};
    std::int64_t last_tick_ms = 0;
    int panel_campaign = 0;
    bool classes_ready = false;

    std::vector<HWND> popups;

    void register_classes(HINSTANCE inst);
    void attach(HWND ball_hwnd, HWND panel_hwnd, HINSTANCE inst, IDWriteFactory* write);
    void load(const std::filesystem::path& data_dir);
    void persist(const std::filesystem::path& data_dir);
    void start();
    void tick(bool hold_panel_campaign);
    void disable_now(const std::filesystem::path& data_dir);
    void apply_settings(const jisu::Settings& settings, const std::filesystem::path& data_dir);
    bool handle_escape();
    bool route_ad_message(MSG& message) const;
    bool active() const { return scheduler.settings.active(); }
    void add_panel_extras(burndot::PanelLayout& layout, bool show_footer);
    void paint_ticker(ID2D1RenderTarget& rt, IDWriteTextFormat* font);
    void on_panel_hit(int id);
    void show_membership(HWND owner);
    void show_arcade(bool parcels_first = false);
    void preview_campaign(int index);
    void close_all_ads();
    void reclamp();
    void shutdown();

    static LRESULT CALLBACK notice_proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK member_proc(HWND, UINT, WPARAM, LPARAM);

private:
    int measured_headline = -1;
    int headline_width = 0;
    std::int64_t next_panel_rotation = 0;
    void dismiss_notices();
    void engage_notice(HWND hwnd);
    void open_splash();
    void close_splash();
    void open_popup(int catalog_index, bool preview = false);
    void close_popup(HWND hwnd, bool from_user);
    burndot::PxRect notice_bounds(bool compact, const std::vector<burndot::PxRect>& occupied) const;
    burndot::WorkArea ball_work() const;
    burndot::PxRect ball_rect() const;
    UINT dpi() const;
    std::wstring text(const char* id) const;
    std::int64_t now() const;
};

AdChrome& ads();

}  // namespace ui
