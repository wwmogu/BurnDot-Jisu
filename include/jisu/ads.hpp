#pragma once

// Pure-logic ad scheduler for BurnDot 极速版. No network, no disk I/O except the
// explicit load/save helpers, which write ads.json only when a data folder
// is supplied. The Windows layer is a thin host of these functions.

#include "jisu/product.hpp"
#include "burndot/geometry.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace jisu {

enum class Intensity { Off, Mild, Annoying, Bundleware };

inline const char* intensity_name(Intensity intensity) {
    switch (intensity) {
        case Intensity::Off: return "off";
        case Intensity::Mild: return "mild";
        case Intensity::Annoying: return "annoying";
        case Intensity::Bundleware: return "bundleware";
    }
    return "annoying";
}

inline bool intensity_from_name(std::string_view name, Intensity& out) {
    if (name == "off") out = Intensity::Off;
    else if (name == "mild") out = Intensity::Mild;
    else if (name == "annoying") out = Intensity::Annoying;
    else if (name == "bundleware") out = Intensity::Bundleware;
    else return false;
    return true;
}

struct Settings {
    Intensity intensity = Intensity::Annoying;
    // False after "Disable ads now" or the honest close button on the fake
    // membership page. Choosing a non-Off intensity in Settings turns this back on.
    bool enabled = true;

    bool active() const { return enabled && intensity != Intensity::Off; }
};

struct Timing {
    int splash_ms = 0;
    int min_interval_ms = 0;
    int max_interval_ms = 0;
    int max_visible = 0;
    int cooldown_ms = 0;
    int followup_delay_min_ms = 0;
    int followup_delay_max_ms = 0;
    int followup_chance_pct = 0;
};

inline Timing timing_for(const Settings& settings) {
    Timing timing;
    if (!settings.active()) return timing;
    timing.splash_ms = 5000;
    switch (settings.intensity) {
        case Intensity::Mild:
            timing.min_interval_ms = 90000;
            timing.max_interval_ms = 180000;
            timing.max_visible = 1;
            timing.cooldown_ms = 15000;
            break;
        case Intensity::Annoying:
            timing.min_interval_ms = 40000;
            timing.max_interval_ms = 120000;
            timing.max_visible = 2;
            timing.cooldown_ms = 8000;
            timing.followup_delay_min_ms = 2000;
            timing.followup_delay_max_ms = 5000;
            timing.followup_chance_pct = 40;
            break;
        case Intensity::Bundleware:
            timing.min_interval_ms = 20000;
            timing.max_interval_ms = 50000;
            timing.max_visible = 2;
            timing.cooldown_ms = 5000;
            timing.followup_delay_min_ms = 1000;
            timing.followup_delay_max_ms = 3000;
            timing.followup_chance_pct = 75;
            break;
        case Intensity::Off:
            break;
    }
    return timing;
}

struct Rng {
    std::uint32_t state = 0xA5A5C3C3u;

    std::uint32_t next() {
        std::uint32_t x = state ? state : 0xA5A5C3C3u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    // Inclusive range. lo > hi is swapped.
    int between(int lo, int hi) {
        if (lo > hi) std::swap(lo, hi);
        const int span = hi - lo + 1;
        if (span <= 1) return lo;
        return lo + static_cast<int>(next() % static_cast<std::uint32_t>(span));
    }
};

inline bool rects_overlap(burndot::PxRect a, burndot::PxRect b) {
    return a.x < b.x + b.w && a.x + a.w > b.x && a.y < b.y + b.h && a.y + a.h > b.y;
}

inline bool overlaps_any(burndot::PxRect a, const std::vector<burndot::PxRect>& rects, int gap) {
    for (const auto& b : rects) {
        const burndot::PxRect padded{b.x - gap, b.y - gap, b.w + 2 * gap, b.h + 2 * gap};
        if (rects_overlap(a, padded)) return true;
    }
    return false;
}

// Place a popup near the ball, inside the work area, never covering the ball
// (plus `gap` padding) and never fully overlapping `occupied` popups when
// space allows. `slot` rotates the preferred side so two popups differ.
inline burndot::Placement place_ad_popup(burndot::WorkArea work, burndot::PxRect ball, int w, int h, int gap,
                                         int slot, const std::vector<burndot::PxRect>& occupied = {}) {
    if (gap < 0) gap = 0;
    const int cand[4][2] = {
        {ball.x + ball.w + gap, ball.y},
        {ball.x - gap - w, ball.y},
        {ball.x, ball.y + ball.h + gap},
        {ball.x, ball.y - gap - h},
    };
    const burndot::PxRect blocked{ball.x - gap, ball.y - gap, ball.w + 2 * gap, ball.h + 2 * gap};
    auto usable = [&](const burndot::Placement& placed) {
        return !rects_overlap(placed.outer, blocked) && !overlaps_any(placed.outer, occupied, gap);
    };
    burndot::Placement first = burndot::clamp_outer(work, cand[0][0], cand[0][1], w, h);
    bool have = false;
    for (int i = 0; i < 4; ++i) {
        const int k = ((slot % 4) + 4 + i) % 4;
        auto placed = burndot::clamp_outer(work, cand[k][0], cand[k][1], w, h);
        if (!have) {
            first = placed;
            have = true;
        }
        if (usable(placed)) return placed;
    }
    const int step = std::max(h + gap, 24);
    const int shifts[] = {step, -step, 2 * step, -2 * step, step / 2, -step / 2};
    for (int shift : shifts) {
        for (int i = 0; i < 4; ++i) {
            const int k = ((slot % 4) + 4 + i) % 4;
            const int x = cand[k][0] + (k >= 2 ? shift : 0);
            const int y = cand[k][1] + (k < 2 ? shift : 0);
            auto placed = burndot::clamp_outer(work, x, y, w, h);
            if (usable(placed)) return placed;
        }
    }
    for (const auto& other : occupied) {
        const int cascade[4][2] = {{other.x + 32, other.y + 32},
                                   {other.x - 32, other.y + 32},
                                   {other.x + 32, other.y - 32},
                                   {other.x - 32, other.y - 32}};
        for (const auto& at : cascade) {
            auto placed = burndot::clamp_outer(work, at[0], at[1], w, h);
            if (usable(placed)) return placed;
        }
    }
    const int corners[4][2] = {{work.left, work.top},
                               {work.right - w, work.top},
                               {work.left, work.bottom - h},
                               {work.right - w, work.bottom - h}};
    for (const auto& at : corners) {
        auto placed = burndot::clamp_outer(work, at[0], at[1], w, h);
        if (usable(placed)) return placed;
    }
    const int cx = ball.x + ball.w / 2;
    const int cy = ball.y + ball.h / 2;
    const int mid_x = work.left + work.width() / 2;
    const int mid_y = work.top + work.height() / 2;
    const int x = cx < mid_x ? work.right - w : work.left;
    const int y = cy < mid_y ? work.bottom - h : work.top;
    auto fallback = burndot::clamp_outer(work, x, y, w, h);
    if (usable(fallback)) return fallback;
    return first;
}

enum class Action { None, OpenSplash, CloseSplash, OpenPopup };

struct Event {
    Action action = Action::None;
    int catalog_index = -1;
};

struct Scheduler {
    Settings settings;
    Rng rng;
    bool splash_visible = false;
    std::int64_t splash_deadline_ms = 0;
    int visible_popups = 0;
    std::int64_t last_close_ms = 0;
    std::int64_t next_periodic_ms = 0;
    std::int64_t pending_followup_ms = 0;
    int last_catalog_index = -1;
    bool started = false;

    Timing timing() const { return timing_for(settings); }

    bool can_open_popup(std::int64_t now_ms, bool followup = false) const {
        const Timing t = timing();
        if (t.max_visible <= 0) return false;
        if (visible_popups >= t.max_visible) return false;
        if (!followup && last_close_ms > 0 && now_ms - last_close_ms < t.cooldown_ms) return false;
        return true;
    }

    int pick_catalog(int count) {
        if (count <= 0) return -1;
        if (count == 1) return 0;
        int index = rng.between(0, count - 1);
        if (index == last_catalog_index) index = (index + 1) % count;
        last_catalog_index = index;
        return index;
    }

    void schedule_next(std::int64_t now_ms) {
        const Timing t = timing();
        if (t.max_interval_ms <= 0) {
            next_periodic_ms = 0;
            return;
        }
        next_periodic_ms = now_ms + rng.between(t.min_interval_ms, t.max_interval_ms);
    }

    void start(std::int64_t now_ms, int catalog_count) {
        started = true;
        visible_popups = 0;
        pending_followup_ms = 0;
        last_close_ms = 0;
        splash_visible = false;
        splash_deadline_ms = 0;
        next_periodic_ms = 0;
        (void)catalog_count;
        if (!settings.active()) return;
        const Timing t = timing();
        splash_visible = t.splash_ms > 0;
        if (splash_visible) splash_deadline_ms = now_ms + t.splash_ms;
        schedule_next(now_ms + t.splash_ms);
    }

    Event poll(std::int64_t now_ms, int catalog_count) {
        if (!settings.active()) {
            if (splash_visible) {
                splash_visible = false;
                splash_deadline_ms = 0;
                Event event;
                event.action = Action::CloseSplash;
                return event;
            }
            pending_followup_ms = 0;
            next_periodic_ms = 0;
            return {};
        }
        if (splash_visible && now_ms >= splash_deadline_ms) {
            splash_visible = false;
            splash_deadline_ms = 0;
            Event event;
            event.action = Action::CloseSplash;
            return event;
        }
        if (splash_visible) return {};

        auto open_one = [&]() -> Event {
            Event event;
            event.action = Action::OpenPopup;
            event.catalog_index = pick_catalog(catalog_count);
            visible_popups += 1;
            schedule_next(now_ms);
            return event;
        };

        if (pending_followup_ms > 0 && now_ms >= pending_followup_ms) {
            pending_followup_ms = 0;
            if (can_open_popup(now_ms, true)) return open_one();
        }
        if (next_periodic_ms > 0 && now_ms >= next_periodic_ms) {
            if (can_open_popup(now_ms)) return open_one();
            const Timing t = timing();
            const std::int64_t wait = last_close_ms > 0 ? last_close_ms + t.cooldown_ms - now_ms : 1000;
            next_periodic_ms = now_ms + std::max<std::int64_t>(wait, 1000);
        }
        return {};
    }

    // User or auto-close of the splash. Does not start a follow-up popup.
    void on_splash_closed(std::int64_t now_ms) {
        splash_visible = false;
        splash_deadline_ms = 0;
        last_close_ms = now_ms;
    }

    // Closing a popup may schedule a follow-up after a short delay.
    void on_popup_closed(std::int64_t now_ms) {
        if (visible_popups > 0) visible_popups -= 1;
        last_close_ms = now_ms;
        const Timing t = timing();
        if (t.followup_chance_pct <= 0) return;
        if (rng.between(1, 100) > t.followup_chance_pct) return;
        pending_followup_ms = now_ms + rng.between(t.followup_delay_min_ms, t.followup_delay_max_ms);
    }

    void disable_now() {
        settings.enabled = false;
        splash_visible = false;
        splash_deadline_ms = 0;
        pending_followup_ms = 0;
        next_periodic_ms = 0;
        // visible_popups is left for the host to close; it is reset on start().
    }

    void set_settings(const Settings& next, std::int64_t now_ms, int catalog_count) {
        const bool was = settings.active();
        settings = next;
        if (settings.intensity != Intensity::Off) settings.enabled = true;
        if (!settings.active()) {
            disable_now();
            return;
        }
        if (!was) start(now_ms, catalog_count);
        else if (next_periodic_ms == 0) schedule_next(now_ms);
    }
};

enum class GagKind { Clean, Boost };

struct GagShow {
    bool running = false;
    bool done = false;
    int progress = 0;
    int result_index = 0;
    GagKind kind = GagKind::Clean;
    std::int64_t started_ms = 0;
};

inline constexpr int kGagDurationMs = 2000;

inline void gag_start(GagShow& show, GagKind kind, Rng& rng, std::int64_t now_ms, int result_count) {
    show.running = true;
    show.done = false;
    show.progress = 0;
    show.kind = kind;
    show.started_ms = now_ms;
    show.result_index = result_count > 0 ? rng.between(0, result_count - 1) : 0;
}

inline void gag_tick(GagShow& show, std::int64_t now_ms, bool reduced_motion) {
    if (!show.running || show.done) return;
    const std::int64_t elapsed = now_ms - show.started_ms;
    if (elapsed >= kGagDurationMs) {
        show.progress = 100;
        show.running = false;
        show.done = true;
        return;
    }
    if (reduced_motion) {
        // At most three distinct values, well under 3 updates/second.
        if (elapsed < kGagDurationMs / 2) show.progress = 0;
        else show.progress = 50;
        return;
    }
    show.progress = static_cast<int>(elapsed * 100 / kGagDurationMs);
}

struct TickerState {
    int headline_index = 0;
    int pixel_offset = 0;
};

inline constexpr int kTickerSpeedPxPerSec = 32;
inline constexpr int kTickerReducedMs = 4000;

inline void ticker_tick(TickerState& state, int text_width, int view_width, int dt_ms, bool reduced_motion,
                        int headline_count, std::int64_t now_ms) {
    if (headline_count <= 0) return;
    if (reduced_motion) {
        state.pixel_offset = 0;
        state.headline_index = static_cast<int>((now_ms / kTickerReducedMs) % headline_count);
        return;
    }
    if (dt_ms < 0) dt_ms = 0;
    // Cap a missed tick so a stall does not jump a huge distance.
    if (dt_ms > 250) dt_ms = 250;
    const int gap = 48;
    const int cycle = std::max(text_width + gap, view_width + gap);
    state.pixel_offset += std::max(1, kTickerSpeedPxPerSec * dt_ms / 1000);
    while (state.pixel_offset >= cycle) {
        state.pixel_offset -= cycle;
        state.headline_index = (state.headline_index + 1) % headline_count;
    }
}

struct Copy {
    const char* title_id;
    const char* body_id;
};

// Hard-coded parody copy. This edition of the program always shows Chinese;
// English remains in the table so tests can check both languages.
const char* tr(std::string_view language, std::string_view id);
bool has_string(std::string_view id);
const std::vector<Copy>& popup_catalog();
const std::vector<const char*>& ticker_ids();
const std::vector<const char*>& clean_result_ids();
const std::vector<const char*>& boost_result_ids();
const std::vector<const char*>& all_string_ids();

// ads.json in the chosen data folder. Empty path yields defaults and writes nothing.
Settings load_settings(const std::filesystem::path& data_dir);
bool save_settings(const std::filesystem::path& data_dir, const Settings& settings, std::string& error);

// Hit ids reserved for the panel gag buttons. They sit above 64 (scroll).
inline constexpr int kHitClean = 100;
inline constexpr int kHitBoost = 101;

inline constexpr int kButtonBandDip = 52;
inline constexpr int kTickerBandDip = 22;
inline constexpr int kAdBandDip = kButtonBandDip + kTickerBandDip;

}  // namespace jisu
