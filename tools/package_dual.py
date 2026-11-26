"""Build and check a sparse, ROM-BOOTSEL installer from the two linked images."""

import argparse
import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile


FLASH_BASE = 0x10000000
FISHING_BASE = 0x10100000
FISHING_LIMIT = 0x10200000
PRESERVED_START = 0x103DC000  # Macro records, then config and Bluetooth.
PAGE_SIZE = 256
SECTOR_SIZE = 4096
ARM_SECURE_FAMILY = 0xE48BFF59
ABSOLUTE_FAMILY = 0xE48BFF57
SDK_MARKER_ADDRESS = 0x10FFFF00
DUAL_MARKER_ADDRESS = FISHING_LIMIT - PAGE_SIZE
STANDALONE_MARKER_ADDRESS = FISHING_BASE - PAGE_SIZE


def require(condition, message):
    if not condition:
        raise ValueError(message)


def uf2_pages(path, marker_address=None):
    image = path.read_bytes()
    require(len(image) % 512 == 0 and image, f"{path}: invalid UF2 length")
    pages = {}
    numbers = []
    totals = set()
    has_marker = False
    for offset in range(0, len(image), 512):
        block = image[offset:offset + 512]
        start1, start2, flags, address, length, number, total, family = struct.unpack_from("<8I", block)
        require(
            (start1, start2, struct.unpack_from("<I", block, 508)[0])
            == (0x0A324655, 0x9E5D5157, 0x0AB16F30), f"{path}: invalid UF2 magic",
        )
        data = block[32:32 + length]
        if family == ABSOLUTE_FAMILY:
            require(
                offset == 0 and address == (marker_address or SDK_MARKER_ADDRESS)
                and (flags, length, number, total) == (0xA000, PAGE_SIZE, 0, 2)
                and data == bytes([0xEF]) * PAGE_SIZE
                and struct.unpack_from("<I", block, 288)[0] == 0x9957E304,
                f"{path}: invalid RP2350-E10 metadata block",
            )
            has_marker = True
            continue
        require((flags, length, family) == (0x2000, PAGE_SIZE, ARM_SECURE_FAMILY),
                f"{path}: expected an RP2350 Arm Secure flash page")
        require(address % PAGE_SIZE == 0 and address not in pages,
                f"{path}: misaligned or repeated page at {address:#x}")
        pages[address] = data
        numbers.append(number)
        totals.add(total)
    require(totals == {len(pages)} and numbers == list(range(len(pages))),
            f"{path}: invalid page count or numbering")
    require(has_marker or marker_address is None, f"{path}: RP2350-E10 metadata block missing")
    return pages


def retarget_marker(source, output, marker_address, start, end):
    pages = uf2_pages(source, SDK_MARKER_ADDRESS)
    sector = marker_address // SECTOR_SIZE * SECTOR_SIZE
    require(start <= sector and sector + SECTOR_SIZE <= min(end, PRESERVED_START),
            "RP2350-E10 workaround sector is outside its firmware window")
    require(all(address // SECTOR_SIZE * SECTOR_SIZE != sector for address in pages),
            "RP2350-E10 workaround sector overlaps image data")
    # RP2350 A2 writes this absolute block. The default SDK address aliases
    # the last physical sector of the 4 MiB flash, including legacy config.
    image = bytearray(source.read_bytes())
    struct.pack_into("<I", image, 12, marker_address)
    output.write_bytes(image)
    require(uf2_pages(output, marker_address) == pages, "Retargeted UF2 page mismatch")


def package_rollback(source, output):
    check_image(uf2_pages(source), FLASH_BASE, FISHING_BASE)
    retarget_marker(source, output, STANDALONE_MARKER_ADDRESS, FLASH_BASE, FISHING_BASE)


def check_image(pages, start, end):
    require(start in pages, f"No vector page at {start:#x}")
    require(all(start <= address < end for address in pages),
            f"Image exceeds its flash window {start:#x} through {end:#x}")
    sectors = {address // SECTOR_SIZE * SECTOR_SIZE for address in pages}
    require(all(sector + SECTOR_SIZE <= PRESERVED_START for sector in sectors),
            "Image touches a reserved flash sector")
    stack, reset = struct.unpack_from("<II", pages[start])
    require(0x20000000 < stack <= 0x20082000 and stack % 8 == 0,
            f"Invalid Arm initial stack pointer {stack:#x}")
    require(FLASH_BASE <= reset < FLASH_BASE + end - start and reset & 1,
            f"Invalid Arm Thumb reset vector {reset:#x}")
    print(f"Image {start:#010x} through {max(pages) + PAGE_SIZE:#010x} (exclusive),"
          f" reset vector {reset:#010x}, {len(sectors)} sectors")


def picotool(executable, *args):
    return subprocess.check_output([str(executable), *map(str, args)], text=True)


def package(tool, forwarding, receiver_bin, output):
    primary = uf2_pages(forwarding)
    check_image(primary, FLASH_BASE, FISHING_BASE)
    with tempfile.TemporaryDirectory(dir=output.parent) as directory:
        temporary = Path(directory)
        sealed = temporary / "receiver.bin"
        secondary_uf2 = temporary / "receiver.uf2"
        combined = temporary / "combined.uf2"
        checked = temporary / "checked.uf2"
        picotool(tool, "seal", "--hash", receiver_bin, sealed)
        metadata = picotool(tool, "info", "-m", sealed)
        require("hash:                verified" in metadata, "Receiver IMAGE_DEF hash did not verify")
        require("partition table" not in metadata and "load map entry 0:    Load" in metadata
                and "load map entry 1:" not in metadata, "Receiver requires a single XIP load map")
        picotool(tool, "uf2", "convert", sealed, secondary_uf2,
                 "--family", "rp2350-arm-s", "--platform", "rp2350", "--abs-block")
        picotool(tool, "uf2", "combine", forwarding, secondary_uf2, combined,
                 "--offset", hex(FISHING_BASE - FLASH_BASE))

        secondary = {
            address + FISHING_BASE - FLASH_BASE: data
            for address, data in uf2_pages(secondary_uf2).items()
        }
        check_image(secondary, FISHING_BASE, FISHING_LIMIT)
        retarget_marker(combined, checked, DUAL_MARKER_ADDRESS, FISHING_BASE, FISHING_LIMIT)
        require(uf2_pages(checked, DUAL_MARKER_ADDRESS) == (primary | secondary), "Combined UF2 page mismatch")
        primary_metadata = picotool(tool, "info", "-m", checked)
        require("block type:          image def" in primary_metadata
                and "partition table" not in primary_metadata, "Invalid primary boot metadata")
        checked.replace(output)
    print(f"Installer SHA-256 {hashlib.sha256(output.read_bytes()).hexdigest()}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--picotool", type=Path)
    parser.add_argument("--forwarding", type=Path, help="ds5-bridge.uf2")
    parser.add_argument("--receiver", type=Path, help="fishing_pico_rx.bin")
    parser.add_argument("--rollback", type=Path, help="Standalone UF2 with the SDK workaround block")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    inputs = (args.picotool, args.forwarding, args.receiver)
    if args.rollback and any(inputs):
        parser.error("--rollback cannot be combined with --picotool, --forwarding or --receiver")
    if not args.rollback and not all(inputs):
        parser.error("Dual-mode packaging requires --picotool, --forwarding and --receiver")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if args.rollback:
        package_rollback(args.rollback, args.output)
    else:
        package(args.picotool, args.forwarding, args.receiver, args.output)


if __name__ == "__main__":
    main()
