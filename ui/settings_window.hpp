#pragma once
#include "dialog_paint.hpp"
#include "burndot/burndot.hpp"
#include "jisu/ads.hpp"
#include <atomic>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>
namespace ui {
class SettingsWindow {
public:
    using Path = std::filesystem::path;
    struct Host {
        bool (*persist)(HWND, const burndot::Settings&, const Path&);
        std::optional<Path> (*pick_folder)(HWND);
        void (*prices_changed)(const Path&);
        jisu::Settings ads{};
        bool (*persist_ads)(HWND, const jisu::Settings&, const Path&) = nullptr;
        void (*open_membership)(HWND) = nullptr;
    };
    HWND hwnd{};
    void show(HWND owner, HWND panel, HMONITOR monitor, const DialogStyle&, const burndot::Settings&, const Path&,
              const burndot::ScanStats&, Host);
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    Host host{};
    void sync_ads();

private:
    HWND mode_box{}, zone_box{}, week_box{}, opacity_box{}, top_box{}, path_label{}, status_label{}, face_box{},
        holiday_box{}, intensity_box{}, close_ads_button{};
    HWND zone_error{}, price_label{}, update_button{};
    HWND source_checks[burndot::kSourceCount]{};
    HWND source_status[burndot::kSourceCount]{};
    bool zone_guard = false;
    bool done = false;
    bool zone_ok = true;
    std::atomic<bool> updating{false};
    struct Caption {
        HWND hwnd;
        const char* key;
    };
    struct Child {
        HWND hwnd;
        burndot::DipRect rect;
    };
    std::vector<Caption> captions;
    std::vector<Child> children;
    Path pending_dir;
    burndot::ScanStats scan{};
    const burndot::Settings* settings{};
    ScrollArea scroll{0};
    HFONT font{};
    int content_dip = 860;
    std::thread price_thread;
    void run_modal(HWND window, HWND owner, HWND panel);
    void layout();
    void apply();
    void update_prices();
    void finish_price(bool ok, const std::string& detail);
    void path_caption();
    void price_caption();
    void source_captions();
    void filter_zones(const std::wstring& current);
    void note_zone(const std::wstring& current);
    bool zone_accepted(std::string& stored) const;
    void populate(const burndot::Settings& settings);
    void rebuild_font();
    std::wstring label(const char* key) const;
    std::vector<std::string> zone_catalog() const;
    using Add = std::function<HWND(const wchar_t*, const wchar_t*, DWORD, int, int, int, int, int)>;
    void create_fields(const Add&, const DialogStyle&);
};
}  // namespace ui
