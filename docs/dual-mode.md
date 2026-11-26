# Pico 2 W dual-mode candidate

Use the official Raspberry Pi Pico 2 W with 4 MiB of flash. The forwarding build uses DS5Dongle without the recorder. Fishing uses PicoFishing 0.2.10-control and the 0.3.26-dual-mode companion.

## BOOTSEL and the LED

| Action | Result | Onboard LED |
| --- | --- | --- |
| Plug in with BOOTSEL released | Start DualSense forwarding. Try saved controllers and accept their normal reconnect. If the controller is asleep, wake it with PS. | Steady on with or without a controller |
| Tap BOOTSEL for less than 1 second, then release | Switch modes. USB briefly detaches and enumerates again. | Fishing gives two 140 ms flashes every 2.4 seconds, including before the companion starts. Forwarding returns to steady on. |
| In forwarding, hold for 6 to under 15 seconds and release | Scan for a DualSense for about 30 seconds. Enter pairing on the DualSense with **PS + Create**. Existing bonds are retained. | Fast blink during inquiry and the pairing attempt |
| In forwarding, hold for at least 15 seconds and release | Open the forget confirmation window. Within 10 seconds, hold again for 2 to under 5 seconds and release to remove the Pico's stored controller bonds. A quick tap cancels the prompt. | Repeating short triple flash for the prompt, then six flashes if confirmed and steady on |
| Hold BOOTSEL while connecting USB | Enter the Pico's ROM recovery drive, `RP2350`. | ROM recovery |

Pair and forget gestures act on release and are inactive in fishing mode. Forgetting bonds uses the bridge's existing Bluetooth key and blacklist storage. A failed or expired confirmation never starts a pairing scan. After forgetting, use the six-second gesture to pair again.

## Use Fishing

1. Use the companion ZIP named `ForeverFishingPico-0.3.26-dual-mode.zip`. In the WoW client's AddOns folder, its top-level `ForeverFishingPico` folder replaces the standard companion at the same path. Keep the native Forever Fishing addon and reload the UI after changing the companion.
2. With the Pico in forwarding and its LED steady, tap and release BOOTSEL. Wait for USB to re-enumerate and the LED to slow double-blink.
3. Open the Forever Fishing bar out of combat and enter `/ffpico on`. The companion sends a fresh two-packet START on the eligible audio route before the Pico can issue a fishing action.
4. To return to forwarding, enter `/ffpico off` while still in Fishing. Wait for the companion to stop and restore the prior audio output, then tap and release BOOTSEL. The LED returns to steady and the Pico can reconnect to a saved DualSense.

Fishing sends neutral HID on entry, USB mount and resume, and while waiting for a valid START. It sends no Triangle/PAD4 or Circle/PAD2 mode command. It runs with the Bluetooth stack absent. If you tap back without running `/ffpico off`, the Pico cancels pending actions and releases its input. It gives a responsive host up to 250 ms to acknowledge a neutral report before detaching. The companion may still appear enabled or retain its audio route if the game misses the brief disconnect. Run `/ffpico off` before using gamepad bindings or re-entering Fishing in that case. After a USB resume or remount, use `/ffpico off` followed by `/ffpico on` in Fishing to start a new session if the companion still shows the old one.

## Build on Windows

Use Pico SDK 2.3.1 at `079c6f39023649b154152db30f1d781e884879bc`, TinyUSB `98741b55959564746998d0453c32d87064629d7c`, Arm GNU 15.2.Rel1, picotool and pioasm 2.3.1, CMake, Ninja, Python, and a configured host C++ compiler. Build from the dual-mode local branches of DS5Dongle and PicoFishing. Set `PICO_SDK_PATH` and configure the compiler environment before running the script.

```powershell
. W:\DualSensePi\analysis-sources\macro-tools\environment.ps1
$ds5Checkout = 'C:\path\to\reviewed\DS5Dongle'
$fishingCheckout = 'C:\path\to\reviewed\PicoFishing'
$buildRoot = 'C:\path\to\writable\build'
& "$ds5Checkout\tools\build-dual-windows.ps1" `
  -FishingRepo "$fishingCheckout" `
  -BuildRoot "$buildRoot" `
  -PioasmDir 'W:\WoW\work\pico-led-feasibility-2026-11-10\pioasm-install\lib\cmake\pioasm' `
  -PicotoolDir 'W:\DualSensePi\analysis-sources\macro-deps\picotool\picotool'
& "$fishingCheckout\release-tools\New-AddonPackage.ps1" -DualMode `
  -OutputPath "$buildRoot\ForeverFishingPico-0.3.26-dual-mode.zip"
```

The firmware build outputs `pico2w-dual-mode.uf2` under the selected build root. The reviewed distribution names it `pico2w-dual-mode-manual-rc1.uf2`. The firmware build uses picotool only on files. It places the RP2350-E10 workaround block in an unused sector at flash offset `0x1ff000`, checks both image vectors and all flash pages, and verifies the fishing image's hash. RP2350 A2 can erase the workaround sector. Later revisions ignore the tagged block. The rollback images place their workaround block in the unused sector at offset `0x0ff000`. The firmware uses a one-shot watchdog scratch request and the RP2350 Boot ROM's `chain_image` to map fishing into its normal XIP run address. Normal boot always starts forwarding. The installer contains no partition table, and the image windows are physical flash offsets 0-1 MiB and 1-2 MiB. Flash at offsets `0x3dc000` through `0x3fffff`, including existing macro records and the final four sectors holding Bluetooth/config storage and its fallback, lies outside every installer erase sector.

## Install or roll back

To package a standalone build for rollback, run `python tools/package_dual.py --rollback <standalone-input.uf2> --output <rollback.uf2>`.

The bundled UF2s target a factory or unpartitioned Pico 2 W. An existing flash partition table can redirect BOOTSEL writes. Verify the flash layout first if the board previously ran partitioned firmware.

With the Pico unplugged, hold BOOTSEL, plug it into the PC and release BOOTSEL when the `RP2350` drive appears. Copy the reviewed `pico2w-dual-mode-manual-rc1.uf2` to that drive for dual mode. To roll back, repeat ROM BOOTSEL with one of the bundled standalone rollback images. An older standalone UF2 with the default RP2350-E10 workaround block can erase the final sector on RP2350 A2. Do not use a flash-nuke or whole-chip erase for install or rollback. If you roll back to standalone Fishing, also restore the standard 0.3.26 companion before using the standalone BOOTSEL processing controls. A standalone image replaces the primary boot path. The alternate image can remain in its unused flash window.

## Bench checklist

1. Start from a cold power cycle. Confirm steady LED and the saved awake DualSense reconnecting. Check axes, buttons, gyro, microphone/speaker audio, triggers and haptics.
2. Hold for six seconds while forwarding. Confirm action on release, fast LED, and pairing with PS + Create. Power-cycle and check the saved controller. Try the 15-second forget prompt and cancel with a tap. When ready to intentionally remove the Pico's bonds, confirm the second hold and check the six flashes, then pair again.
3. Tap into fishing while holding a gamepad button. Confirm USB re-enumeration, the slow double blink, and no physical-controller reports. Capture neutral-only HID before manual `/ffpico on` and through USB remount or resume with a stale or partial START. Check live actions with the dual-mode companion after a new START.
4. Toggle back while a fishing action is pending or held and the companion is still armed. Confirm neutral release and re-enumeration, then steady LED and saved-controller reconnect without pairing. Repeat with the USB host suspended or the game closed. Also test the normal `/ffpico off` and BOOTSEL sequence and confirm audio restoration.
5. Unplug in fishing and replug normally. Confirm forwarding. Unplug again and hold BOOTSEL at insertion to confirm the ROM drive. Validate rollback on the bench before treating the candidate as ready to gift.

The ARM builds, local host tests and UF2 verification are offline. The checklist requires the physical Pico, DualSense and companion.
