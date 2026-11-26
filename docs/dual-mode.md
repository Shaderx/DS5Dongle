# Pico 2 W dual-mode candidate

Use the official Raspberry Pi Pico 2 W with 4 MiB of flash. The forwarding build uses DS5Dongle without the recorder. Fishing uses PicoFishing 0.2.10-control and companion 0.3.26.

## BOOTSEL and the LED

| Action | Result | Onboard LED |
| --- | --- | --- |
| Plug in with BOOTSEL released | Start DualSense forwarding. Try saved controllers and accept their normal reconnect. If the controller is asleep, wake it with PS. | Steady on with or without a controller |
| Tap BOOTSEL for less than 1 second, then release | Switch modes. USB briefly detaches and enumerates again. | Fishing gives two 140 ms flashes every 2.4 seconds, including before the companion starts. Forwarding returns to steady on. |
| In forwarding, hold for 6 to under 15 seconds and release | Scan for a DualSense for about 30 seconds. Enter pairing on the DualSense with **PS + Create**. Existing bonds are retained. | Fast blink during inquiry and the pairing attempt |
| In forwarding, hold for at least 15 seconds and release | Open the forget confirmation window. Within 10 seconds, hold again for 2 to under 5 seconds and release to remove the Pico's stored controller bonds. A quick tap cancels the prompt. | Repeating short triple flash for the prompt, then six flashes if confirmed and steady on |
| Hold BOOTSEL while connecting USB | Enter the Pico's ROM recovery drive, `RP2350`. | ROM recovery |

Pair and forget gestures act on release and are inactive in fishing mode. Forgetting bonds uses the bridge's existing Bluetooth key and blacklist storage. A failed or expired confirmation never starts a pairing scan. After forgetting, use the six-second gesture to pair again.

Fishing uses the existing Triangle/PAD4 mode command on USB mount to enable the companion and Circle/PAD2 on departure when the host is available. These are companion controls. Fishing actions require a fresh two-packet START for the current USB session. The switch out of fishing invalidates the active stream and queued actions immediately, then allows up to 250 ms for the existing report release and companion command before detaching USB. Fishing runs with the Bluetooth stack absent.

## Build on Windows

Use Pico SDK 2.3.1 at `079c6f39023649b154152db30f1d781e884879bc`, TinyUSB `98741b55959564746998d0453c32d87064629d7c`, Arm GNU 15.2.Rel1, picotool and pioasm 2.3.1, CMake, Ninja, Python, and a configured host C++ compiler. Build from the dual-mode local branches of DS5Dongle and PicoFishing. Set `PICO_SDK_PATH` and configure the compiler environment before running the script.

```powershell
. W:\DualSensePi\analysis-sources\macro-tools\environment.ps1
$taskRoot = 'W:\Codex\2026-11-27\task'
& "$taskRoot\DualSensePi\firmware\ds5dongle\tools\build-dual-windows.ps1" `
  -FishingRepo "$taskRoot\PicoFishing" `
  -BuildRoot "$taskRoot\rebuild" `
  -PioasmDir 'W:\WoW\work\pico-led-feasibility-2026-11-10\pioasm-install\lib\cmake\pioasm' `
  -PicotoolDir 'W:\DualSensePi\analysis-sources\macro-deps\picotool\picotool'
```

The final file is `pico2w-dual-mode.uf2` under the selected build root. The script uses picotool only on files. It places the RP2350-E10 workaround block in an unused sector at flash offset `0x1ff000`, checks both image vectors and all flash pages, and verifies the fishing image's hash. RP2350 A2 can erase the workaround sector. Later revisions ignore the tagged block. The rollback images place their workaround block in the unused sector at offset `0x0ff000`. The firmware uses a one-shot watchdog scratch request and the RP2350 Boot ROM's `chain_image` to map fishing into its normal XIP run address. Normal boot always starts forwarding. The installer contains no partition table, and the image windows are physical flash offsets 0-1 MiB and 1-2 MiB. Flash at offsets `0x3dc000` through `0x3fffff`, including existing macro records and the final four sectors holding Bluetooth/config storage and its fallback, lies outside every installer erase sector.

## Install or roll back

To package a standalone build for rollback, run `python tools/package_dual.py --rollback <standalone-input.uf2> --output <rollback.uf2>`.

The bundled UF2s target a factory or unpartitioned Pico 2 W. An existing flash partition table can redirect BOOTSEL writes. Verify the flash layout first if the board previously ran partitioned firmware.

With the Pico unplugged, hold BOOTSEL, plug it into the PC and release BOOTSEL when the `RP2350` drive appears. Copy **only** `pico2w-dual-mode.uf2` to that drive for dual mode. To roll back, repeat ROM BOOTSEL with one of the bundled standalone rollback images. An older standalone UF2 with the default RP2350-E10 workaround block can erase the final sector on RP2350 A2. Do not use a flash-nuke or whole-chip erase for install or rollback. A standalone image replaces the primary boot path. The alternate image can remain in its unused flash window.

## Bench checklist

1. Start from a cold power cycle. Confirm steady LED and the saved awake DualSense reconnecting. Check axes, buttons, gyro, microphone/speaker audio, triggers and haptics.
2. Hold for six seconds while forwarding. Confirm action on release, fast LED, and pairing with PS + Create. Power-cycle and check the saved controller. Try the 15-second forget prompt and cancel with a tap. When ready to intentionally remove the Pico's bonds, confirm the second hold and check the six flashes, then pair again.
3. Tap into fishing while holding a gamepad button. Confirm USB re-enumeration, the slow double blink, and no physical-controller reports. Confirm no fishing gameplay input until a fresh START and check live actions with companion 0.3.26.
4. Toggle back while a fishing action is pending or held. Confirm release and re-enumeration, then steady LED and saved-controller reconnect without pairing. Repeat with the USB host suspended or the game closed.
5. Unplug in fishing and replug normally. Confirm forwarding. Unplug again and hold BOOTSEL at insertion to confirm the ROM drive. Validate rollback on the bench before treating the candidate as ready to gift.

The ARM builds, local host tests and UF2 verification are offline. The checklist requires the physical Pico, DualSense and companion.
