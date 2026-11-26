#pragma once

#include "boot/picoboot_constants.h"
#include "hardware/structs/watchdog.h"
#include "pico/bootrom.h"
#include "tusb.h"

namespace dual_mode {

// Physical flash. The Boot ROM maps this window to the receiver's normal
// link origin (XIP_BASE) when it validates and chains the image.
constexpr uint32_t fishing_offset = 0x100000;
constexpr uint32_t fishing_window = 0x100000;
constexpr uint32_t fishing_request = 0x46495348; // FISH

static_assert(PICO_RP2350 && PICO_FLASH_SIZE_BYTES == 0x400000);

inline bool take_fishing_request() {
    const bool requested = watchdog_hw->scratch[0] == fishing_request
                        && watchdog_hw->scratch[1] == ~fishing_request;
    watchdog_hw->scratch[0] = 0;
    watchdog_hw->scratch[1] = 0;
    return requested;
}

// ROM enters the regular flash path. Only the next boot sees this request.
inline void switch_mode(bool to_fishing) {
    tud_disconnect();
    watchdog_hw->scratch[0] = to_fishing ? fishing_request : 0;
    watchdog_hw->scratch[1] = to_fishing ? ~fishing_request : 0;
    rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_NORMAL | REBOOT2_FLAG_NO_RETURN_ON_SUCCESS,
               150, 0, 0);
    // The ROM returns only on error. Restore the current USB mode and discard
    // any request before an unrelated watchdog reset.
    watchdog_hw->scratch[0] = 0;
    watchdog_hw->scratch[1] = 0;
    tud_connect();
}

} // namespace dual_mode
