#pragma once

#include <cstdint>

namespace dual_mode {

enum class Action { None, Switch, Pair, Forget };

class Bootsel {
public:
    // Only successful button reads enter here. A stable release at startup
    // is required before any action, and every action requires release.
    Action sample(uint32_t now, bool pressed, bool forwarding) {
        if (!candidate_valid_ || pressed != candidate_) {
            candidate_valid_ = true;
            candidate_ = pressed;
            changed_at_ = now;
            return Action::None;
        }
        if (now - changed_at_ < 20 || (stable_valid_ && stable_ == pressed)) {
            return Action::None;
        }
        stable_valid_ = true;
        stable_ = pressed;
        if (pressed) {
            started_at_ = changed_at_;
            confirming_press_ = forget_pending(changed_at_);
            return Action::None;
        }
        if (!armed_) {
            armed_ = true;
            return Action::None;
        }

        const uint32_t duration = changed_at_ - started_at_;
        if (confirming_press_) {
            forget_pending_ = false;
            confirming_press_ = false;
            return duration >= 2000 && duration < 5000
                       && changed_at_ - forget_at_ < 10000 ? Action::Forget : Action::None;
        }
        forget_pending_ = false;
        if (duration < 1000) return Action::Switch;
        if (!forwarding) return Action::None;
        if (duration >= 15000) {
            forget_pending_ = true;
            forget_at_ = now;
            return Action::None;
        }
        if (duration >= 6000) return Action::Pair;
        return Action::None;
    }

    bool forget_pending(uint32_t now) const {
        return forget_pending_ && now - forget_at_ < 10000;
    }

    bool forget_hold(uint32_t now) const {
        return armed_ && stable_ && !confirming_press_ && now - started_at_ >= 15000;
    }

private:
    uint32_t changed_at_{}, started_at_{}, forget_at_{};
    bool candidate_valid_{}, candidate_{}, stable_valid_{}, stable_{}, armed_{};
    bool forget_pending_{}, confirming_press_{};
};

constexpr bool fishing_led(uint32_t elapsed_ms) {
    const uint32_t phase = elapsed_ms % 2400;
    return phase < 140 || (phase >= 280 && phase < 420);
}

constexpr bool forwarding_led(uint32_t now, bool pairing, bool forget_pending,
                              bool forget_confirmed, uint32_t since_forget_ms) {
    if (forget_confirmed && since_forget_ms < 1200) return since_forget_ms / 100 % 2 == 0;
    if (forget_pending) {
        const uint32_t phase = now % 1000;
        return phase < 450 && phase / 75 % 2 == 0;
    }
    return !pairing || now / 150 % 2 == 0;
}

} // namespace dual_mode
