#pragma once

#include "jisu/ads.hpp"

#include <algorithm>
#include <array>

namespace jisu {

namespace detail {

inline void shuffle_tiles(std::array<int, 6>& tiles, Rng& rng) {
    for (int i = static_cast<int>(tiles.size()) - 1; i > 0; --i)
        std::swap(tiles[i], tiles[rng.between(0, i)]);
}

}  // namespace detail

class CouponRound {
public:
    std::array<int, 6> prices{};
    int target = 0;

    void reset(Rng& rng) {
        chosen_.fill(false);
        // All prices are distinct, and even the cheapest pair exceeds the highest single price.
        for (int i = 0; i < static_cast<int>(prices.size()); ++i)
            prices[i] = 15 + 2 * i + rng.between(0, 1);
        detail::shuffle_tiles(prices, rng);
        target = 0;
        const int count = rng.between(2, 4);
        for (int i = 0; i < count; ++i) target += prices[i];
        detail::shuffle_tiles(prices, rng);
    }

    void toggle(int index) {
        if (index >= 0 && index < static_cast<int>(chosen_.size()) && !won())
            chosen_[index] = !chosen_[index];
    }

    bool selected(int index) const {
        return index >= 0 && index < static_cast<int>(chosen_.size()) && chosen_[index];
    }

    int total() const {
        int sum = 0;
        for (int i = 0; i < static_cast<int>(prices.size()); ++i)
            if (chosen_[i]) sum += prices[i];
        return sum;
    }

    bool won() const { return target > 0 && total() == target; }

private:
    std::array<bool, 6> chosen_{};
};

class ParcelRound {
public:
    std::array<int, 6> symbols{0, 0, 1, 1, 2, 2};

    void reset(Rng& rng) {
        symbols = {0, 0, 1, 1, 2, 2};
        detail::shuffle_tiles(symbols, rng);
        matched_.fill(false);
        first_ = -1;
        second_ = -1;
        turns_ = 0;
    }

    void flip(int index) {
        if (index < 0 || index >= static_cast<int>(symbols.size()) || waiting() || revealed(index)) return;
        if (first_ < 0) {
            first_ = index;
            return;
        }
        ++turns_;
        if (symbols[first_] == symbols[index]) {
            matched_[first_] = matched_[index] = true;
            first_ = -1;
        } else {
            second_ = index;
        }
    }

    bool revealed(int index) const {
        return index >= 0 && index < static_cast<int>(symbols.size()) &&
               (matched_[index] || index == first_ || index == second_);
    }
    bool matched(int index) const {
        return index >= 0 && index < static_cast<int>(symbols.size()) && matched_[index];
    }
    bool waiting() const { return second_ >= 0; }

    void conceal() {
        if (!waiting()) return;
        first_ = -1;
        second_ = -1;
    }

    int turns() const { return turns_; }
    bool won() const { return std::find(matched_.begin(), matched_.end(), false) == matched_.end(); }

private:
    std::array<bool, 6> matched_{};
    int first_ = -1;
    int second_ = -1;
    int turns_ = 0;
};

}  // namespace jisu
