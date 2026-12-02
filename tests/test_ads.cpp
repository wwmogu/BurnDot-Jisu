#include "test_runner.hpp"

#include "jisu/ads.hpp"

#include <filesystem>
#include <fstream>
#include <string>

namespace {

std::filesystem::path scratch(const char* name) {
    auto root = std::filesystem::temp_directory_path() / "burndot-jisu-ads" / name;
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    return root;
}

jisu::Scheduler make_scheduler(jisu::Intensity intensity, std::uint32_t seed = 1) {
    jisu::Scheduler scheduler;
    scheduler.settings.intensity = intensity;
    scheduler.settings.enabled = intensity != jisu::Intensity::Off;
    scheduler.rng.state = seed;
    return scheduler;
}

int catalog() { return static_cast<int>(jisu::popup_catalog().size()); }

}  // namespace

TEST(ad_strings_have_english_and_chinese) {
    CHECK(!jisu::popup_catalog().empty());
    CHECK(!jisu::ticker_ids().empty());
    CHECK(!jisu::clean_result_ids().empty());
    CHECK(!jisu::boost_result_ids().empty());
    for (const char* id : jisu::all_string_ids()) {
        CHECK(jisu::has_string(id));
        const char* en = jisu::tr("en", id);
        const char* zh = jisu::tr("zh", id);
        CHECK(en && en[0]);
        CHECK(zh && zh[0]);
        CHECK(std::string(en).find("http") == std::string::npos);
        CHECK(std::string(zh).find("http") == std::string::npos);
        CHECK(std::string(en).find("https") == std::string::npos);
        CHECK(std::string(zh).find("https") == std::string::npos);
    }
    CHECK(std::string(jisu::tr("en", "adBadge")).find("parody") != std::string::npos);
    CHECK(std::string(jisu::tr("zh", "adBadge")).find("讽刺") != std::string::npos);
    CHECK(jisu::tr("en", "no-such-id") == nullptr);
    for (const char* id : jisu::clean_result_ids()) {
        const char* zh = jisu::tr("zh", id);
        CHECK(zh && std::string(zh) != id);
        CHECK(std::string(zh).find_first_of("已扫清") != std::string::npos);
    }
    for (const char* id : jisu::boost_result_ids()) {
        const char* zh = jisu::tr("zh", id);
        CHECK(zh && std::string(zh) != id);
        CHECK(std::string(zh).find_first_of("加速想优") != std::string::npos);
    }
}

TEST(intensity_names_round_trip) {
    jisu::Intensity value = jisu::Intensity::Annoying;
    CHECK(jisu::intensity_from_name("off", value));
    CHECK(value == jisu::Intensity::Off);
    CHECK(jisu::intensity_from_name("mild", value));
    CHECK(value == jisu::Intensity::Mild);
    CHECK(jisu::intensity_from_name("annoying", value));
    CHECK(value == jisu::Intensity::Annoying);
    CHECK(jisu::intensity_from_name("bundleware", value));
    CHECK(value == jisu::Intensity::Bundleware);
    CHECK(!jisu::intensity_from_name("loud", value));
    CHECK_EQ(std::string(jisu::intensity_name(jisu::Intensity::Mild)), "mild");
}

TEST(off_scheduler_never_opens) {
    auto scheduler = make_scheduler(jisu::Intensity::Off);
    scheduler.start(0, catalog());
    for (std::int64_t now = 0; now <= 600000; now += 1000) {
        const auto event = scheduler.poll(now, catalog());
        CHECK(event.action == jisu::Action::None);
        CHECK(!scheduler.splash_visible);
        CHECK_EQ(scheduler.visible_popups, 0);
    }
}

TEST(splash_opens_on_start_and_closes_after_five_seconds) {
    auto scheduler = make_scheduler(jisu::Intensity::Annoying);
    scheduler.start(1000, catalog());
    CHECK(scheduler.splash_visible);
    CHECK_EQ(scheduler.splash_deadline_ms, 6000);
    auto early = scheduler.poll(5999, catalog());
    CHECK(early.action == jisu::Action::None);
    CHECK(scheduler.splash_visible);
    auto done = scheduler.poll(6000, catalog());
    CHECK(done.action == jisu::Action::CloseSplash);
    CHECK(!scheduler.splash_visible);
}

TEST(periodic_interval_stays_in_range_and_waits_out_the_splash) {
    auto scheduler = make_scheduler(jisu::Intensity::Annoying, 42);
    scheduler.start(0, catalog());
    const auto timing = scheduler.timing();
    CHECK_EQ(timing.min_interval_ms, 40000);
    CHECK_EQ(timing.max_interval_ms, 120000);
    CHECK(scheduler.next_periodic_ms >= timing.splash_ms + timing.min_interval_ms);
    CHECK(scheduler.next_periodic_ms <= timing.splash_ms + timing.max_interval_ms);
    // Nothing but the splash close before the scheduled time.
    bool saw_popup = false;
    for (std::int64_t now = 0; now < scheduler.next_periodic_ms; now += 1000) {
        const auto event = scheduler.poll(now, catalog());
        if (event.action == jisu::Action::OpenPopup) saw_popup = true;
    }
    CHECK(!saw_popup);
    const auto event = scheduler.poll(scheduler.next_periodic_ms, catalog());
    CHECK(event.action == jisu::Action::OpenPopup);
    CHECK(event.catalog_index >= 0);
    CHECK(event.catalog_index < catalog());
    CHECK_EQ(scheduler.visible_popups, 1);
}

TEST(popup_cap_is_two_and_cooldown_blocks_an_immediate_reopen) {
    auto scheduler = make_scheduler(jisu::Intensity::Bundleware, 7);
    scheduler.start(0, catalog());
    scheduler.splash_visible = false;
    scheduler.splash_deadline_ms = 0;
    scheduler.next_periodic_ms = 10;
    scheduler.pending_followup_ms = 0;
    auto first = scheduler.poll(10, catalog());
    CHECK(first.action == jisu::Action::OpenPopup);
    scheduler.next_periodic_ms = 11;
    auto second = scheduler.poll(11, catalog());
    CHECK(second.action == jisu::Action::OpenPopup);
    CHECK_EQ(scheduler.visible_popups, 2);
    scheduler.next_periodic_ms = 12;
    auto third = scheduler.poll(12, catalog());
    CHECK(third.action == jisu::Action::None);
    CHECK_EQ(scheduler.visible_popups, 2);

    scheduler.on_popup_closed(20);
    CHECK_EQ(scheduler.visible_popups, 1);
    scheduler.pending_followup_ms = 0;
    scheduler.next_periodic_ms = 21;
    auto during_cool = scheduler.poll(21, catalog());
    CHECK(during_cool.action == jisu::Action::None);
    const auto cool = scheduler.timing().cooldown_ms;
    scheduler.next_periodic_ms = 20 + cool;
    auto after = scheduler.poll(20 + cool, catalog());
    CHECK(after.action == jisu::Action::OpenPopup);
    CHECK_EQ(scheduler.visible_popups, 2);
}

TEST(mild_has_no_followup_and_a_single_popup_cap) {
    auto scheduler = make_scheduler(jisu::Intensity::Mild, 99);
    CHECK_EQ(scheduler.timing().followup_chance_pct, 0);
    CHECK_EQ(scheduler.timing().max_visible, 1);
    scheduler.start(0, catalog());
    scheduler.splash_visible = false;
    scheduler.on_popup_closed(5000);
    CHECK_EQ(scheduler.pending_followup_ms, 0);
}

TEST(bundleware_followup_is_delayed_and_respects_the_cap) {
    auto scheduler = make_scheduler(jisu::Intensity::Bundleware, 1);
    scheduler.start(0, catalog());
    scheduler.splash_visible = false;
    scheduler.splash_deadline_ms = 0;
    scheduler.next_periodic_ms = 1000000;
    for (int i = 0; i < 40; ++i) {
        scheduler.rng.state = static_cast<std::uint32_t>(i + 3);
        scheduler.pending_followup_ms = 0;
        scheduler.visible_popups = 2;
        scheduler.on_popup_closed(1000);
        if (scheduler.pending_followup_ms > 0) break;
    }
    CHECK(scheduler.pending_followup_ms > 1000);
    CHECK_EQ(scheduler.visible_popups, 1);
    const auto delay = scheduler.pending_followup_ms - 1000;
    CHECK(delay >= scheduler.timing().followup_delay_min_ms);
    CHECK(delay <= scheduler.timing().followup_delay_max_ms);
    auto early = scheduler.poll(scheduler.pending_followup_ms - 1, catalog());
    CHECK(early.action == jisu::Action::None);
    CHECK_EQ(scheduler.visible_popups, 1);
    auto follow = scheduler.poll(scheduler.pending_followup_ms, catalog());
    CHECK(follow.action == jisu::Action::OpenPopup);
    CHECK_EQ(scheduler.visible_popups, 2);
    scheduler.next_periodic_ms = 1000000;
    scheduler.pending_followup_ms = 200000;
    auto capped = scheduler.poll(200000, catalog());
    CHECK(capped.action == jisu::Action::None);
    CHECK_EQ(scheduler.visible_popups, 2);
}

TEST(disable_now_stops_future_events) {
    auto scheduler = make_scheduler(jisu::Intensity::Annoying, 5);
    scheduler.start(0, catalog());
    CHECK(scheduler.splash_visible);
    scheduler.disable_now();
    CHECK(!scheduler.settings.active());
    auto event = scheduler.poll(80000, catalog());
    CHECK(event.action == jisu::Action::None);
    CHECK(!scheduler.splash_visible);
    CHECK_EQ(scheduler.pending_followup_ms, 0);
}

TEST(place_ad_popup_stays_in_the_work_area_and_misses_the_ball) {
    burndot::WorkArea work{0, 0, 1920, 1040};
    burndot::PxRect ball{1920 - 64, 400, 64, 64};
    for (int slot = 0; slot < 4; ++slot) {
        const auto placed = jisu::place_ad_popup(work, ball, 280, 160, 12, slot);
        CHECK(placed.outer.x >= work.left);
        CHECK(placed.outer.y >= work.top);
        CHECK(placed.outer.x + placed.outer.w <= work.right);
        CHECK(placed.outer.y + placed.outer.h <= work.bottom);
        CHECK(!jisu::rects_overlap(placed.outer, ball));
    }
    // A tiny work area still clamps; the popup stays inside.
    burndot::WorkArea small{0, 0, 300, 200};
    burndot::PxRect mid{120, 70, 40, 40};
    const auto tight = jisu::place_ad_popup(small, mid, 400, 250, 8, 0);
    CHECK(tight.outer.x >= small.left);
    CHECK(tight.outer.y >= small.top);
    CHECK(tight.outer.x + tight.outer.w <= small.right);
    CHECK(tight.outer.y + tight.outer.h <= small.bottom);
    CHECK(tight.shrunk);
}

TEST(ads_json_is_not_written_without_a_data_folder) {
    jisu::Settings settings;
    std::string error;
    CHECK(!jisu::save_settings({}, settings, error));
    CHECK(!error.empty());
    auto dir = scratch("write");
    CHECK(jisu::save_settings(dir, settings, error));
    CHECK(std::filesystem::exists(dir / "ads.json"));
    settings.intensity = jisu::Intensity::Mild;
    settings.enabled = false;
    CHECK(jisu::save_settings(dir, settings, error));
    auto loaded = jisu::load_settings(dir);
    CHECK(loaded.intensity == jisu::Intensity::Mild);
    CHECK(!loaded.enabled);
    auto missing = jisu::load_settings(dir / "no-such");
    CHECK(missing.enabled);
    CHECK(missing.intensity == jisu::Intensity::Annoying);
    auto empty = jisu::load_settings({});
    CHECK(empty.enabled);
}

TEST(gag_progress_finishes_and_reduced_motion_stays_coarse) {
    jisu::GagShow show;
    jisu::Rng rng;
    rng.state = 3;
    gag_start(show, jisu::GagKind::Clean, rng, 0, 3);
    CHECK(show.running);
    CHECK_EQ(show.progress, 0);
    gag_tick(show, 400, false);
    CHECK(show.progress > 0);
    CHECK(show.progress < 100);
    CHECK(show.running);
    gag_tick(show, 2000, false);
    CHECK(show.done);
    CHECK_EQ(show.progress, 100);

    jisu::GagShow calm;
    gag_start(calm, jisu::GagKind::Boost, rng, 0, 3);
    gag_tick(calm, 100, true);
    CHECK_EQ(calm.progress, 0);
    gag_tick(calm, 1200, true);
    CHECK_EQ(calm.progress, 50);
    gag_tick(calm, 2000, true);
    CHECK(calm.done);
    CHECK_EQ(calm.progress, 100);
}

TEST(ticker_reduced_motion_does_not_scroll) {
    jisu::TickerState state;
    ticker_tick(state, 400, 200, 200, true, 7, 0);
    CHECK_EQ(state.pixel_offset, 0);
    CHECK_EQ(state.headline_index, 0);
    ticker_tick(state, 400, 200, 200, true, 7, 4000);
    CHECK_EQ(state.pixel_offset, 0);
    CHECK_EQ(state.headline_index, 1);
    jisu::TickerState moving;
    ticker_tick(moving, 400, 200, 200, false, 7, 0);
    CHECK(moving.pixel_offset > 0);
}

TEST(product_version_is_the_fork_label) {
    CHECK_EQ(std::string(jisu::kProductName), "BurnDot 极速版");
    CHECK_EQ(std::string(jisu::kProductVersion), "0.5.1-jisu1");
}

TEST(place_ad_popup_staggers_a_second_window_away_from_the_first) {
    burndot::WorkArea work{0, 0, 1920, 1080};
    burndot::PxRect ball{1856, 508, 64, 64};
    const auto first = jisu::place_ad_popup(work, ball, 302, 182, 12, 0);
    CHECK(!jisu::rects_overlap(first.outer, ball));
    const auto second = jisu::place_ad_popup(work, ball, 302, 182, 12, 1, {first.outer});
    CHECK(!jisu::rects_overlap(second.outer, ball));
    CHECK(!jisu::rects_overlap(first.outer, second.outer));
    CHECK(second.outer.x >= work.left);
    CHECK(second.outer.y >= work.top);
    CHECK(second.outer.x + second.outer.w <= work.right);
    CHECK(second.outer.y + second.outer.h <= work.bottom);

    // Same preferred side with no occupied list used to collapse onto one point.
    const auto again = jisu::place_ad_popup(work, ball, 302, 182, 12, 1, {first.outer});
    CHECK(!jisu::rects_overlap(first.outer, again.outer));
}

TEST(place_ad_popup_still_avoids_overlap_when_the_ball_is_in_a_corner) {
    burndot::WorkArea work{0, 0, 800, 600};
    burndot::PxRect ball{800 - 64, 600 - 64, 64, 64};
    const auto first = jisu::place_ad_popup(work, ball, 280, 160, 8, 0);
    const auto second = jisu::place_ad_popup(work, ball, 280, 160, 8, 1, {first.outer});
    CHECK(!jisu::rects_overlap(first.outer, ball));
    CHECK(!jisu::rects_overlap(second.outer, ball));
    CHECK(!jisu::rects_overlap(first.outer, second.outer));
}
