#include "dual_mode/gesture.hpp"
#include "dual_mode/pairing.hpp"

#include <cstdio>
#include <cstdlib>

using dual_mode::Action;
using dual_mode::Bootsel;

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "Check failed on line %d: %s\n", __LINE__, #condition); \
    std::exit(1); \
} } while (false)

void prime(Bootsel& gesture, uint32_t start = 0) {
    CHECK(gesture.sample(start, false, true) == Action::None);
    CHECK(gesture.sample(start + 20, false, true) == Action::None);
}

Action gesture_at(Bootsel& gesture, uint32_t start, uint32_t duration, bool forwarding = true) {
    CHECK(gesture.sample(start, true, forwarding) == Action::None);
    CHECK(gesture.sample(start + 20, true, forwarding) == Action::None);
    CHECK(gesture.sample(start + duration, true, forwarding) == Action::None);
    CHECK(gesture.sample(start + duration, false, forwarding) == Action::None);
    return gesture.sample(start + duration + 20, false, forwarding);
}

void check_pairing() {
    using dual_mode::Dial;
    using dual_mode::PairingAccess;
    PairingAccess access{false, false, false, false, Dial::None};
    CHECK(!access.accepts_incoming(false));
    CHECK(!access.accepts_acl(false, false, true));
    access.ready = true;
    CHECK(access.accepts_incoming(false));
    CHECK(!access.accepts_incoming(true));
    CHECK(!access.accepts_acl(false, false, false));
    CHECK(access.accepts_acl(false, false, true));
    CHECK(!access.accepts_confirmation(true));

    access.dial = Dial::Saved;
    CHECK(!access.accepts_incoming(false));
    CHECK(!access.accepts_acl(false, false, true));
    CHECK(!access.accepts_acl(true, false, false));
    CHECK(access.accepts_acl(true, false, true));
    CHECK(!access.fresh_pending());
    CHECK(!access.accepts_confirmation(true));

    access.requested = true;
    CHECK(access.fresh_pending());
    CHECK(!access.accepts_acl(true, false, true));
    access.requested = false;
    access.dial = Dial::None;
    access.scanning = true;
    CHECK(access.fresh_pending());
    CHECK(!access.accepts_acl(false, false, true));
    access.scanning = false;
    access.found = true;
    CHECK(!access.accepts_incoming(false));
    access.dial = Dial::Fresh;
    CHECK(access.accepts_acl(true, false, false));
    CHECK(!access.accepts_acl(false, false, true));
    CHECK(!access.accepts_acl(true, true, false));
    CHECK(access.accepts_confirmation(true));
    CHECK(!access.accepts_confirmation(false));
}

int main() {
    check_pairing();
    Bootsel button;
    CHECK(gesture_at(button, 0, 16000) == Action::None); // Already held at boot.
    CHECK(gesture_at(button, 17000, 90) == Action::Switch);
    CHECK(gesture_at(button, 18000, 90, false) == Action::Switch);
    CHECK(gesture_at(button, 19000, 1000) == Action::None);
    CHECK(gesture_at(button, 21000, 5999) == Action::None);
    CHECK(gesture_at(button, 28000, 6000) == Action::Pair);
    CHECK(gesture_at(button, 35000, 6000, false) == Action::None);
    CHECK(gesture_at(button, 42000, 15000, false) == Action::None);
    CHECK(!button.forget_pending(57050));

    CHECK(gesture_at(button, 58000, 15000) == Action::None);
    CHECK(button.forget_pending(73050));
    CHECK(gesture_at(button, 74000, 100) == Action::None); // Cancel without switching.
    CHECK(!button.forget_pending(74200));
    CHECK(gesture_at(button, 75000, 15000) == Action::None);
    CHECK(gesture_at(button, 91000, 6000) == Action::None); // No pairing fallthrough.
    CHECK(gesture_at(button, 98000, 16000) == Action::None);
    CHECK(gesture_at(button, 115000, 2100) == Action::Forget);
    CHECK(!button.forget_pending(118000));
    CHECK(gesture_at(button, 120000, 15000) == Action::None);
    CHECK(!button.forget_pending(145020));
    CHECK(gesture_at(button, 146000, 100) == Action::Switch);

    Bootsel near_deadline;
    prime(near_deadline);
    CHECK(gesture_at(near_deadline, 1000, 15000) == Action::None);
    // The tap starts during confirmation even when it debounces after expiry.
    CHECK(gesture_at(near_deadline, 26010, 100) == Action::None);
    CHECK(gesture_at(near_deadline, 26500, 100) == Action::Switch);

    Bootsel confirm_before_deadline;
    prime(confirm_before_deadline);
    CHECK(gesture_at(confirm_before_deadline, 1000, 15000) == Action::None);
    CHECK(gesture_at(confirm_before_deadline, 24010, 2000) == Action::Forget);

    Bootsel confirm_at_deadline;
    prime(confirm_at_deadline);
    CHECK(gesture_at(confirm_at_deadline, 1000, 15000) == Action::None);
    CHECK(gesture_at(confirm_at_deadline, 24020, 2000) == Action::None);

    Bootsel wrap;
    prime(wrap, 0xFFFFFF80);
    CHECK(gesture_at(wrap, 0xFFFFFFC0, 100) == Action::Switch);
    Bootsel bounce;
    prime(bounce);
    CHECK(bounce.sample(100, true, true) == Action::None);
    CHECK(bounce.sample(110, false, true) == Action::None);
    CHECK(bounce.sample(150, false, true) == Action::None);
    CHECK(gesture_at(bounce, 200, 80) == Action::Switch);

    for (uint32_t time = 0; time < 4800; ++time) {
        const uint32_t phase = time % 2400;
        const bool double_blink = phase < 140 || (phase >= 280 && phase < 420);
        CHECK(dual_mode::fishing_led(time) == double_blink);
        CHECK(dual_mode::forwarding_led(time, false, false, false, 0));
        CHECK(dual_mode::forwarding_led(time, true, false, false, 0) == (time / 150 % 2 == 0));
    }
    CHECK(dual_mode::forwarding_led(75, false, true, false, 0) == false);
    CHECK(dual_mode::forwarding_led(150, false, true, false, 0));
    CHECK(dual_mode::forwarding_led(600, false, true, false, 0) == false);
    CHECK(dual_mode::forwarding_led(0, false, false, true, 1100) == false);
    CHECK(dual_mode::forwarding_led(0, false, false, true, 1200));
}
