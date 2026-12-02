#include "test_runner.hpp"

#include "jisu/ads.hpp"
#include "jisu/arcade.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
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

TEST(popup_campaigns_have_distinct_styles_and_complete_translated_frame_sequences) {
    using jisu::CreativeStyle;
    struct ExpectedCampaign {
        CreativeStyle style;
        std::vector<std::pair<std::string_view, std::string_view>> titles_and_actions;
    };
    const ExpectedCampaign expected[] = {
        {CreativeStyle::Takeout, {{"虾仁蛋炒饭", "领 0 元餐券"}, {"餐券已到账", "拿餐券去凑单"}}},
        {CreativeStyle::Drama, {{"总裁，周报退回了", "免费看第 1 集"}, {"第 1 集 · 手滑", "下一集"},
                                {"第 2 集 · 有一处批注", "下一集"}, {"第 3 集 · 另存为", "看完收工"}}},
        {CreativeStyle::BlindBox, {{"需求盲盒", "免费拆一盒"}, {"隐藏款：重做界面", "去驿站签收"}}},
        {CreativeStyle::Coupon, {{"下班膨胀券", "立即膨胀"}, {"下班券已膨胀", "去凑下班单"}}},
    };

    const auto& campaigns = jisu::popup_catalog();
    CHECK_EQ(campaigns.size(), std::size(expected));
    std::set<std::string_view> seen_bodies;
    for (std::size_t i = 0; i < campaigns.size(); ++i) {
        const auto& campaign = campaigns[i];
        CHECK(campaign.style == expected[i].style);
        CHECK_EQ(campaign.frames.size(), expected[i].titles_and_actions.size());
        for (std::size_t j = 0; j < campaign.frames.size(); ++j) {
            const auto& frame = campaign.frames[j];
            for (const auto* id : {frame.title_id, frame.body_id, frame.action_id}) {
                CHECK(id && jisu::has_string(id));
            }
            const auto& [title, action] = expected[i].titles_and_actions[j];
            CHECK_EQ(std::string_view(jisu::tr("zh", frame.title_id)), title);
            CHECK_EQ(std::string_view(jisu::tr("zh", frame.action_id)), action);
            const std::string_view body = jisu::tr("zh", frame.body_id);
            CHECK(seen_bodies.insert(body).second);
            if (campaign.style == CreativeStyle::Drama && j > 0) {
                CHECK_EQ(std::count(body.begin(), body.end(), '\n'), 1);
            }
        }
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

TEST(first_popup_waits_for_splash_close_then_switches_to_the_periodic_interval) {
    struct Intervals {
        jisu::Intensity intensity;
        int first_min, first_max, repeat_min, repeat_max;
    };
    const Intervals cases[] = {
        {jisu::Intensity::Mild, 90000, 180000, 90000, 180000},
        {jisu::Intensity::Annoying, 6000, 10000, 22000, 45000},
        {jisu::Intensity::Bundleware, 3000, 6000, 12000, 25000},
    };
    for (const auto& interval : cases) {
        for (std::uint32_t seed = 1; seed <= 32; ++seed) {
            auto scheduler = make_scheduler(interval.intensity, seed);
            scheduler.start(1000, catalog());
            CHECK(scheduler.poll(1200, catalog()).action == jisu::Action::None);
            const bool close_early = seed % 2 == 0;
            const std::int64_t closed = close_early ? 1300 : scheduler.splash_deadline_ms;
            if (close_early) scheduler.on_splash_closed(closed);
            else CHECK(scheduler.poll(closed, catalog()).action == jisu::Action::CloseSplash);
            const auto first = scheduler.next_periodic_ms;
            CHECK(first >= closed + interval.first_min);
            CHECK(first <= closed + interval.first_max);
            CHECK(scheduler.poll(first - 1, catalog()).action == jisu::Action::None);
            const auto event = scheduler.poll(first, catalog());
            CHECK(event.action == jisu::Action::OpenPopup);
            CHECK(event.catalog_index >= 0 && event.catalog_index < catalog());
            CHECK_EQ(scheduler.visible_popups, 1);
            CHECK(scheduler.next_periodic_ms >= first + interval.repeat_min);
            CHECK(scheduler.next_periodic_ms <= first + interval.repeat_max);
        }
    }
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
    CHECK(!jisu::rects_overlap(tight.outer, mid));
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

TEST(coupon_rounds_have_a_solution_and_accept_any_exact_basket) {
    jisu::Rng rng{2026};
    jisu::CouponRound fresh;
    for (int round = 0; round < 128; ++round) {
        fresh.reset(rng);
        CHECK_EQ(fresh.total(), 0);
        CHECK(!fresh.won());
        CHECK(fresh.target > *std::max_element(fresh.prices.begin(), fresh.prices.end()));
        bool solvable = false;
        for (int mask = 1; mask < 64; ++mask) {
            int sum = 0;
            for (int i = 0; i < 6; ++i)
                if (mask & (1 << i)) sum += fresh.prices[i];
            if (sum != fresh.target) continue;
            solvable = true;
            auto game = fresh;
            for (int i = 0; i < 6; ++i)
                if (mask & (1 << i)) game.toggle(i);
            CHECK(game.won());
            for (int i = 0; i < 6; ++i) {
                game.toggle(i);
                CHECK_EQ(game.selected(i), (mask & (1 << i)) != 0);
            }
            CHECK_EQ(game.total(), fresh.target);
        }
        CHECK(solvable);
    }
}

TEST(coupon_selection_can_be_undone_or_restarted) {
    jisu::Rng rng{91};
    jisu::CouponRound game;
    game.reset(rng);
    game.toggle(-1);
    game.toggle(6);
    CHECK(!game.selected(-1));
    CHECK(!game.selected(6));
    CHECK_EQ(game.total(), 0);
    game.toggle(3);
    CHECK(game.selected(3));
    CHECK_EQ(game.total(), game.prices[3]);
    game.toggle(3);
    CHECK(!game.selected(3));
    CHECK_EQ(game.total(), 0);
    game.toggle(2);
    game.reset(rng);
    CHECK(!game.selected(2));
    CHECK_EQ(game.total(), 0);
}

TEST(parcel_rounds_have_three_pairs_and_keep_matches_visible) {
    jisu::Rng rng{64};
    jisu::ParcelRound game;
    for (int round = 0; round < 128; ++round) {
        game.reset(rng);
        CHECK(!game.won());
        CHECK_EQ(game.turns(), 0);
        for (int i = 0; i < 6; ++i) CHECK(!game.revealed(i));
        for (int symbol = 0; symbol < 3; ++symbol) {
            CHECK_EQ(std::count(game.symbols.begin(), game.symbols.end(), symbol), 2);
            for (int i = 0; i < 6; ++i)
                if (game.symbols[i] == symbol) game.flip(i);
            CHECK(!game.waiting());
            game.conceal();
            for (int i = 0; i < 6; ++i) {
                if (game.symbols[i] != symbol) continue;
                CHECK(game.matched(i));
                CHECK(game.revealed(i));
                game.flip(i);
            }
            CHECK_EQ(game.turns(), symbol + 1);
            CHECK_EQ(game.won(), symbol == 2);
        }
    }
}

TEST(parcel_mismatches_wait_for_conceal_and_reset_clears_pending_flips) {
    jisu::Rng rng{18};
    jisu::ParcelRound game;
    game.reset(rng);
    int other = 1;
    while (game.symbols[other] == game.symbols[0]) ++other;
    game.flip(-1);
    game.flip(6);
    CHECK(!game.revealed(-1));
    CHECK(!game.matched(6));
    game.flip(0);
    game.flip(0);
    game.conceal();
    CHECK(game.revealed(0));
    CHECK_EQ(game.turns(), 0);
    game.flip(other);
    CHECK(game.waiting());
    CHECK(game.revealed(0));
    CHECK(game.revealed(other));
    CHECK(!game.matched(0));
    const int third = other == 1 ? 2 : 1;
    game.flip(third);
    CHECK(!game.revealed(third));
    CHECK_EQ(game.turns(), 1);
    game.conceal();
    CHECK(!game.waiting());
    CHECK(!game.revealed(0));
    CHECK(!game.revealed(other));
    game.flip(other);
    game.flip(0);
    CHECK(game.waiting());
    CHECK_EQ(game.turns(), 2);
    game.reset(rng);
    CHECK(!game.waiting());
    CHECK_EQ(game.turns(), 0);
    for (int i = 0; i < 6; ++i) CHECK(!game.revealed(i));
}

TEST(notifications_stack_upward_from_the_work_area_bottom_right) {
    // This monitor lies left of the primary screen and has a bottom taskbar.
    const burndot::WorkArea work{-1920, -100, 0, 940};
    const burndot::PxRect ball{-64, 200, 64, 64};
    const auto first = jisu::place_ad_popup(work, ball, 300, 180, 12, 0);
    CHECK_EQ(first.outer.x, -312);
    CHECK_EQ(first.outer.y, 748);
    const auto second = jisu::place_ad_popup(work, ball, 300, 180, 12, 1, {first.outer});
    CHECK_EQ(second.outer.x, first.outer.x);
    CHECK_EQ(second.outer.y, first.outer.y - 12 - second.outer.h);
    CHECK(!jisu::rects_overlap(first.outer, second.outer));
}

TEST(a_ball_in_the_corner_lifts_the_entire_stack_along_the_right_edge) {
    const burndot::WorkArea work{0, 0, 800, 600};
    const burndot::PxRect ball{736, 536, 64, 64};
    const auto first = jisu::place_ad_popup(work, ball, 280, 160, 12, 0);
    CHECK_EQ(first.outer.x, 508);
    CHECK_EQ(first.outer.y, ball.y - 12 - first.outer.h);
    const auto second = jisu::place_ad_popup(work, ball, 280, 160, 12, 1, {first.outer});
    CHECK_EQ(second.outer.x, first.outer.x);
    CHECK_EQ(second.outer.y, first.outer.y - 12 - second.outer.h);
    CHECK(!jisu::rects_overlap(first.outer, ball));
    CHECK(!jisu::rects_overlap(second.outer, ball));
}

TEST(a_short_work_area_uses_the_nearest_free_column_before_shrinking) {
    const burndot::WorkArea work{100, 40, 900, 260};
    const burndot::PxRect ball{120, 50, 48, 48};
    const auto first = jisu::place_ad_popup(work, ball, 280, 160, 12, 0);
    const auto second = jisu::place_ad_popup(work, ball, 280, 160, 12, 1, {first.outer});
    CHECK(!second.shrunk);
    CHECK_EQ(second.outer.x, first.outer.x - 12 - second.outer.w);
    CHECK_EQ(second.outer.y, first.outer.y);

    // Exactly two cards fit above this monitor's taskbar when the gap is relaxed.
    const burndot::WorkArea narrow{0, 0, 280, 320};
    const burndot::PxRect bottom{0, 160, 280, 160};
    const auto snug = jisu::place_ad_popup(narrow, {}, 280, 160, 12, 1, {bottom});
    CHECK(!snug.shrunk);
    CHECK_EQ(snug.outer.x, 0);
    CHECK_EQ(snug.outer.y, 0);
    CHECK(!jisu::rects_overlap(snug.outer, bottom));
}
