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
    HINSTANCE instance = nullptr;
    IDWriteFactory* dwrite = nullptr;
    burndot::DipRect ticker_rect{};
    std::int64_t last_tick_ms = 0;
    bool classes_ready = false;

    struct Popup {
        HWND hwnd = nullptr;
        int catalog_index = 0;
    };
    std::vector<Popup> popups;

    void register_classes(HINSTANCE inst);
    void attach(HWND ball_hwnd, HWND panel_hwnd, HINSTANCE inst, IDWriteFactory* write);
    void load(const std::filesystem::path& data_dir);
    void persist(const std::filesystem::path& data_dir);
    void start();
    void tick();
    void disable_now(const std::filesystem::path& data_dir);
    void apply_settings(const jisu::Settings& settings, const std::filesystem::path& data_dir);
    bool handle_escape();
    bool active() const { return scheduler.settings.active(); }
    int extra_panel_dip() const { return active() ? jisu::kAdBandDip : 0; }
    void add_panel_extras(burndot::PanelLayout& layout);
    void paint_ticker(ID2D1RenderTarget& rt, IDWriteTextFormat* font);
    void on_panel_hit(int id);
    void show_membership(HWND owner);
    void close_all_ads();
    void reclamp();
    void shutdown();

    static LRESULT CALLBACK splash_proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK popup_proc(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK member_proc(HWND, UINT, WPARAM, LPARAM);

private:
    void open_splash();
    void close_splash();
    void open_popup(int catalog_index);
    void close_popup(HWND hwnd, bool from_user);
    void paint_notice(HWND hwnd, bool splash, int catalog_index, int remaining_s);
    burndot::WorkArea ball_work() const;
    burndot::PxRect ball_rect() const;
    UINT dpi() const;
    std::wstring text(const char* id) const;
    std::int64_t now() const;
};

AdChrome& ads();

}  // namespace ui
