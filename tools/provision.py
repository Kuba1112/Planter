#!/usr/bin/env python3
"""
Factory provisioning tool for PlantCareFinal (STM32F103C8T6 + nRF52805).

Generates a 1 KB FACTORY Flash partition image (0x0800F400) containing a 64-byte
CRC-32 protected FactoryRecord (unique CSPRNG 128-bit BTHome bindkey, unit serial,
HW revision, optional static-random MAC), verifies binary images, optionally flashes
STM32 via pyOCD or STM32_Programmer_CLI, logs to a CSV ledger, prints Home Assistant
pairing info (plus QR PNG when the optional `qrcode` package is installed), and
supports opt-in production readout lock (STM32 RDP / nRF52805 APPROTECT).
"""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import os
import secrets
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

FACTORY_FLASH_ADDR = 0x0800F400
FACTORY_PAGE_SIZE = 1024
FACTORY_MAGIC = 0x504C4643  # "PLFC"
FACTORY_VERSION = 1

# Exact binary layout matching bsp::FactoryRecord (64 bytes, little-endian):
#   uint32_t magic
#   uint16_t version
#   uint16_t hw_revision
#   char     serial_number[16]
#   uint8_t  bthome_bindkey[16]
#   uint8_t  device_mac[6]
#   uint8_t  reserved[14]
#   uint32_t crc32
RECORD_BODY_FMT = "<IHH16s16s6s14s"
RECORD_FULL_FMT = "<IHH16s16s6s14sI"
RECORD_SIZE = struct.calcsize(RECORD_FULL_FMT)
assert RECORD_SIZE == 64


def parse_mac(mac_str: str | None) -> bytes:
    if not mac_str:
        return b"\x00" * 6
    cleaned = mac_str.replace(":", "").replace("-", "").strip()
    if len(cleaned) != 12:
        raise ValueError(f"Invalid MAC address '{mac_str}': expected 6 bytes (12 hex chars)")
    mac = bytes.fromhex(cleaned)
    if mac != b"\x00" * 6 and (mac[0] & 0xC0) != 0xC0:
        raise ValueError(
            f"MAC '{mac_str}' is not a valid BLE Static Random Address (top 2 MSBs must be 11b, e.g. C0..FF)"
        )
    return mac


def parse_bindkey(key_str: str | None) -> bytes:
    if not key_str:
        return secrets.token_bytes(16)
    cleaned = key_str.replace(" ", "").strip()
    if len(cleaned) != 32:
        raise ValueError("Bindkey must be exactly 32 hex characters (16 bytes)")
    key = bytes.fromhex(cleaned)
    if key in (b"\x00" * 16, b"\xFF" * 16):
        raise ValueError("Bindkey cannot be all-zeros or all-0xFF")
    return key


def build_factory_image(serial: str, hw_rev: int, bindkey: bytes, mac: bytes) -> tuple[bytes, int]:
    serial_bytes = serial.encode("ascii")
    if len(serial_bytes) == 0 or len(serial_bytes) >= 16:
        raise ValueError("Serial number must be 1..15 ASCII characters")
    serial_padded = serial_bytes.ljust(16, b"\x00")
    reserved = b"\xFF" * 14

    body = struct.pack(
        RECORD_BODY_FMT,
        FACTORY_MAGIC,
        FACTORY_VERSION,
        hw_rev,
        serial_padded,
        bindkey,
        mac,
        reserved,
    )
    crc32 = zlib.crc32(body) & 0xFFFFFFFF
    record = body + struct.pack("<I", crc32)
    page = record + (b"\xFF" * (FACTORY_PAGE_SIZE - len(record)))
    return page, crc32


def verify_factory_image(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    if len(data) < RECORD_SIZE:
        raise ValueError(f"Image too small ({len(data)} bytes < {RECORD_SIZE})")

    magic, version, hw_rev, serial_raw, bindkey, mac, _reserved, stored_crc = struct.unpack(
        RECORD_FULL_FMT, data[:RECORD_SIZE]
    )
    calc_crc = zlib.crc32(data[: RECORD_SIZE - 4]) & 0xFFFFFFFF
    if magic != FACTORY_MAGIC:
        raise ValueError(f"Invalid magic: 0x{magic:08X} (expected 0x{FACTORY_MAGIC:08X})")
    if version != FACTORY_VERSION:
        raise ValueError(f"Unsupported version: {version} (expected {FACTORY_VERSION})")
    if stored_crc != calc_crc:
        raise ValueError(f"CRC-32 mismatch: stored=0x{stored_crc:08X}, computed=0x{calc_crc:08X}")
    if bindkey in (b"\x00" * 16, b"\xFF" * 16):
        raise ValueError("Trivial bindkey (all 0x00 or all 0xFF)")

    serial = serial_raw.split(b"\x00", 1)[0].decode("ascii", errors="replace")
    return {
        "serial": serial,
        "hw_rev": hw_rev,
        "bindkey_hex": bindkey.hex().upper(),
        "mac_str": ":".join(f"{b:02X}" for b in mac),
        "crc32": stored_crc,
    }


def flash_factory_image(bin_path: Path, programmer: str) -> None:
    if programmer == "auto":
        if shutil.which("STM32_Programmer_CLI"):
            programmer = "stlink"
        elif shutil.which("pyocd"):
            programmer = "pyocd"
        else:
            raise RuntimeError("Neither STM32_Programmer_CLI nor pyocd found in PATH")

    if programmer == "stlink":
        cmd = [
            "STM32_Programmer_CLI",
            "-c",
            "port=SWD",
            "-w",
            str(bin_path),
            f"0x{FACTORY_FLASH_ADDR:08X}",
            "-v",
            "-rst",
        ]
    else:
        cmd = [
            "pyocd",
            "flash",
            "-t",
            "stm32f103c8",
            "--base-address",
            f"0x{FACTORY_FLASH_ADDR:08X}",
            str(bin_path),
        ]

    print(f"[FLASH] Running: {' '.join(cmd)}")
    subprocess.run(cmd, check=True)


def lock_production_rdp() -> None:
    """Enable STM32F103 Readout Protection (RDP != 0xA5 in Option Bytes, reversible via Mass Erase)."""
    if not shutil.which("STM32_Programmer_CLI"):
        raise RuntimeError("STM32_Programmer_CLI is required to program STM32F103 Option Bytes (RDP)")

    cmd = ["STM32_Programmer_CLI", "-c", "port=SWD", "-ob", "RDP=0x00"]
    print(f"[LOCK] Enabling STM32F103 RDP: {' '.join(cmd)}")
    subprocess.run(cmd, check=True)
    print(
        "[LOCK] STM32F103 RDP enabled (reversible via Mass Erase).\n"
        "[LOCK] Reminder for nRF52805 (J8 SWD_rf): build with CONFIG_NRF_APPROTECT_LOCK=y "
        "and run `nrfjprog --rbp ALL` (reversible via `nrfjprog --recover`)."
    )


def append_csv_ledger(csv_path: Path, serial: str, hw_rev: int, bindkey_hex: str, mac_str: str, crc32: int) -> None:
    write_header = not csv_path.exists()
    with csv_path.open("a", newline="", encoding="utf-8") as fh:
        writer = csv.writer(fh)
        if write_header:
            writer.writerow(["timestamp_utc", "serial", "hw_rev", "bthome_bindkey", "device_mac", "crc32"])
        writer.writerow([
            dt.datetime.now(dt.timezone.utc).isoformat(timespec="seconds"),
            serial,
            hw_rev,
            bindkey_hex,
            mac_str,
            f"0x{crc32:08X}",
        ])


def maybe_generate_qr(qr_path: Path, serial: str, bindkey_hex: str) -> None:
    try:
        import qrcode  # type: ignore
    except ImportError:
        print(f"[INFO] Optional `qrcode` package not installed; skipping PNG label ({qr_path}).")
        return
    img = qrcode.make(f"PLANTCARE|{serial}|{bindkey_hex}")
    img.save(qr_path)
    print(f"[QR] Saved pairing QR label to {qr_path}")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="PlantCare FACTORY partition provisioning tool")
    parser.add_argument("--verify", type=Path, help="Verify an existing factory_data.bin image and exit")
    parser.add_argument("--serial", help="Unit serial number (1..15 ASCII chars, e.g. PLT-2026-000001)")
    parser.add_argument("--hw-rev", type=int, default=2, help="PCB hardware revision (default: 2)")
    parser.add_argument("--bindkey", help="Optional 32-hex-char BTHome bindkey (random CSPRNG if omitted)")
    parser.add_argument("--mac", help="Optional BLE Static Random MAC (default: 00:00:00:00:00:00 = nRF FICR)")
    parser.add_argument("--out", type=Path, default=Path("factory_data.bin"), help="Output 1 KB binary path")
    parser.add_argument("--csv", type=Path, help="Append provisioned unit details to a CSV ledger")
    parser.add_argument("--qr", type=Path, help="Optional output PNG path for Home Assistant QR label")
    parser.add_argument("--flash", action="store_true", help="Flash generated image to 0x0800F400 via SWD")
    parser.add_argument("--programmer", choices=["auto", "stlink", "pyocd"], default="auto")
    parser.add_argument(
        "--lock-production",
        action="store_true",
        help="Enable STM32F103 RDP Option Bytes after flashing (ONLY for final production units!)",
    )
    args = parser.parse_args(argv)

    if args.verify:
        info = verify_factory_image(args.verify)
        print(
            f"[OK] Valid FACTORY image: serial={info['serial']} hw_rev={info['hw_rev']} "
            f"mac={info['mac_str']} bindkey={info['bindkey_hex']} crc32=0x{info['crc32']:08X}"
        )
        return 0

    if not args.serial:
        parser.error("--serial is required unless --verify is used")

    bindkey = parse_bindkey(args.bindkey)
    mac = parse_mac(args.mac)
    image, crc32 = build_factory_image(args.serial, args.hw_rev, bindkey, mac)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(image)

    bindkey_hex = bindkey.hex().upper()
    mac_str = ":".join(f"{b:02X}" for b in mac)
    print(f"[GEN] Wrote {len(image)} B FACTORY image to {args.out}")
    print(f"      Serial  : {args.serial}")
    print(f"      HW Rev  : {args.hw_rev}")
    print(f"      MAC     : {mac_str} ({'nRF FICR auto' if mac == b'\\x00' * 6 else 'explicit'})")
    print(f"      Bindkey : {bindkey_hex}  <-- paste into Home Assistant BTHome")
    print(f"      CRC-32  : 0x{crc32:08X}")

    if args.csv:
        append_csv_ledger(args.csv, args.serial, args.hw_rev, bindkey_hex, mac_str, crc32)
        print(f"[CSV] Appended record to {args.csv}")

    if args.qr:
        maybe_generate_qr(args.qr, args.serial, bindkey_hex)

    if args.flash:
        flash_factory_image(args.out, args.programmer)

    if args.lock_production:
        lock_production_rdp()

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
