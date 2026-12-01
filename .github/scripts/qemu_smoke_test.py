#!/usr/bin/env python3
"""Boot an ESPHome firmware in the Espressif QEMU emulator (ESP32) and check it stays healthy.

The firmware must be built with the OpenCores Ethernet MAC (`ethernet: type: OPENETH`), as QEMU emulates no Wi-Fi.
The API port is forwarded from the guest to the host, so the test connects to the firmware like Home Assistant does.

Checks, in order:
    1. The firmware boots (ESPHome starts its setup).
    2. The API accepts a connection and reports the device info and its actions.
    3. The firmware keeps running until the end of the run time, with no crash and no restart.

The serial console (UART0, the ESPHome logger) is scanned during the whole run for fatal patterns (panics, aborts,
failed asserts, heap corruption, stack overflows) and is written to a log file, kept as a workflow artifact.

Usage:
    qemu_smoke_test.py --qemu <qemu-system-xtensa> --firmware <firmware.factory.bin> [options]

Exit code 0 when every check passes, 1 otherwise. A Markdown summary is appended to ``$GITHUB_STEP_SUMMARY``
when set.
"""

import argparse
import asyncio
import binascii
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from aioesphomeapi import APIClient

# Flash size of the NSPanel (QEMU requires an image of 2, 4, 8 or 16 MB)
FLASH_SIZE = 4 * 1024 * 1024

# eFuses of an ESP32 revision 3 (as the ESP32-D0WD-V3 of the NSPanel): ESP-IDF requires it by default, and the
# eFuses of QEMU read as revision 0 when no image is given. Same default as `idf.py qemu`
# (https://github.com/espressif/esp-idf/blob/master/tools/idf_py_actions/qemu_ext.py), plus a factory MAC address
EFUSE_REV3 = binascii.unhexlify(
    "00000000000000000000000000800000000000000000100000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000"
)

# Factory MAC address burned in the eFuse image (Espressif OUI): without it, ESP-IDF reports an invalid MAC address
# and the network interfaces get none
FACTORY_MAC = bytes([0x24, 0x0A, 0xC4, 0x12, 0x34, 0x56])

# Printed by the ROM bootloader on every reset: more than one means a restart
RESET_MARKER = re.compile(r"rst:0x")

# Printed by ESPHome when the application starts its setup
APP_MARKER = re.compile(r"Running through setup\(\)")

# Fatal events on the serial console
FATAL_PATTERNS = [
    re.compile(r"Guru Meditation Error"),
    re.compile(r"abort\(\) was called"),
    re.compile(r"assert failed"),
    re.compile(r"Stack canary watchpoint triggered"),
    re.compile(r"\*\*\*ERROR\*\*\* A stack overflow"),
    re.compile(r"CORRUPT HEAP"),
    re.compile(r"Task watchdog got triggered"),
    re.compile(r"Interrupt wdt timeout"),
    re.compile(r"Backtrace:"),
    re.compile(r"Rebooting\.\.\."),
]

# Program counters of a backtrace ("Backtrace: 0x40088ee1:0x3ffcbca0 ..."), decoded with addr2line when the ELF is given
BACKTRACE_PC = re.compile(r"(0x4[0-9a-fA-F]{7}):0x[0-9a-fA-F]{8}")

# Lines before a restart shown in the report (the reason is usually just above the reset)
RESET_CONTEXT_LINES = 15

# Last lines of the serial console shown in the report
TAIL_LINES = 60

# ANSI color codes of the ESPHome logger
ANSI_ESCAPE = re.compile(r"\x1b\[[0-9;]*m")


class SerialMonitor:
    """Read the serial console of QEMU, write it to a log file and track boots and fatal events."""

    def __init__(self, log_path: Path) -> None:
        self.log_path = log_path
        self.resets = 0
        self.app_started = False
        self.fatal_lines: list[str] = []
        self.backtraces: list[str] = []  # First backtraces, decoded in the report
        self.reset_contexts: list[list[str]] = []  # Lines before the first restarts, shown in the report
        self.lines = 0
        self.tail: list[str] = []  # Last lines, shown in the report

    async def run(self, stream: asyncio.StreamReader) -> None:
        """Consume ``stream`` until QEMU closes it."""
        with open(self.log_path, "w", encoding="utf-8") as log:
            while True:
                raw = await stream.readline()
                if not raw:
                    return  # QEMU exited
                line = ANSI_ESCAPE.sub("", raw.decode("utf-8", errors="replace")).rstrip()
                log.write(line + "\n")
                log.flush()
                self.lines += 1
                self.tail = (self.tail + [line])[-TAIL_LINES:]
                if RESET_MARKER.search(line):
                    self.resets += 1
                    if self.resets > 1 and len(self.reset_contexts) < 3:
                        self.reset_contexts.append(self.tail[-RESET_CONTEXT_LINES:])
                if APP_MARKER.search(line):
                    self.app_started = True
                if any(pattern.search(line) for pattern in FATAL_PATTERNS):
                    self.fatal_lines.append(line)
                if line.lstrip().startswith("Backtrace:") and len(self.backtraces) < 3:
                    self.backtraces.append(line)


def build_flash_image(firmware: Path, work_dir: Path) -> Path:
    """Return a copy of ``firmware`` padded to the flash size, as QEMU requires."""
    size = firmware.stat().st_size
    if size > FLASH_SIZE:
        raise SystemExit(f"Firmware {firmware} ({size} bytes) is larger than the flash ({FLASH_SIZE} bytes)")
    image = work_dir / "flash.bin"
    shutil.copyfile(firmware, image)
    with open(image, "r+b") as handle:
        handle.truncate(FLASH_SIZE)  # Pads with zeros
    return image


def mac_crc8(mac: bytes) -> int:
    """Return the CRC-8 of a factory MAC address, as the ESP32 ROM computes it (polynomial 0x8C, initial 0)."""
    crc = 0
    for byte in mac:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8C if crc & 1 else crc >> 1
    return crc


def build_efuse_image(work_dir: Path) -> Path:
    """Return an eFuse image of an ESP32 revision 3 with a factory MAC address."""
    data = bytearray(EFUSE_REV3)
    # BLOCK0 word 1 (bytes 4-7) holds MAC bytes 5 to 2 and word 2 (bytes 8-10) MAC bytes 1 and 0, then the CRC
    # (ESP-IDF eFuse table: MAC_FACTORY from bit 72 down to bit 32, MAC_FACTORY_CRC at bit 80)
    data[4:10] = FACTORY_MAC[::-1]
    data[10] = mac_crc8(FACTORY_MAC)
    efuse = work_dir / "efuse.bin"
    efuse.write_bytes(bytes(data))
    return efuse


def qemu_command(qemu: str, image: Path, efuse: Path, api_port: int) -> list[str]:
    """Return the QEMU command line for an NSPanel-like ESP32 with 4 MB of PSRAM and Ethernet."""
    return [
        qemu,
        "-machine", "esp32",
        "-m", "4M",  # PSRAM
        # UART0 (the ESPHome logger) on stdio. With "-display none -monitor none -serial stdio" instead, the
        # Espressif fork prints nothing from the guest
        "-nographic",
        "-drive", f"file={image},if=mtd,format=raw",
        "-drive", f"file={efuse},if=none,format=raw,id=efuse",
        "-global", "driver=nvram.esp32.efuse,property=drive,value=efuse",
        "-nic", f"user,model=open_eth,hostfwd=tcp:127.0.0.1:{api_port}-:6053",
    ]


async def check_api(port: int, deadline: float) -> tuple[bool, str]:
    """Connect to the API until ``deadline`` and return whether it worked, with a description."""
    last_error = "no attempt"
    while time.monotonic() < deadline:
        client = APIClient("127.0.0.1", port, None, client_info="NSPanel Easy QEMU smoke test")
        try:
            await asyncio.wait_for(client.connect(login=True), timeout=20)
            info = await client.device_info()
            entities, services = await client.list_entities_services()
            names = sorted(service.name for service in services)
            return True, (
                f"Connected to `{info.name}` (ESPHome {info.esphome_version}, compiled {info.compilation_time}): "
                f"{len(entities)} entities, {len(services)} actions ({', '.join(names)})"
            )
        except Exception as error:  # noqa: BLE001 - any failure means "not ready yet", retried until the deadline
            last_error = f"{type(error).__name__}: {error}"
            await asyncio.sleep(5)
        finally:
            await client.disconnect(force=True)
    return False, f"No API connection before the timeout (last error: {last_error})"


async def run_test(args: argparse.Namespace) -> bool:
    """Run the smoke test and return whether every check passed."""
    results: list[tuple[str, bool, str]] = []
    log_path = Path(args.log)
    with tempfile.TemporaryDirectory() as tmp:
        image = build_flash_image(Path(args.firmware), Path(tmp))
        efuse = build_efuse_image(Path(tmp))
        process = await asyncio.create_subprocess_exec(
            *qemu_command(args.qemu, image, efuse, args.api_port),
            stdin=asyncio.subprocess.DEVNULL,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT,
        )
        monitor = SerialMonitor(log_path)
        reader = asyncio.create_task(monitor.run(process.stdout))
        start = time.monotonic()
        try:
            # 1. Boot
            while not monitor.app_started and time.monotonic() - start < args.boot_timeout and not reader.done():
                await asyncio.sleep(1)
            booted = monitor.app_started
            results.append(("Boot", booted, f"after {time.monotonic() - start:.0f} s" if booted else "timeout"))

            # 2. API
            if booted:
                ok, detail = await check_api(args.api_port, start + args.api_timeout)
                results.append(("API connection", ok, detail))

            # 3. Stability until the end of the run time
            while time.monotonic() - start < args.run_time and not reader.done():
                await asyncio.sleep(1)
        finally:
            # Sampled at the last moment before QEMU is stopped; a crash just before would also show in the serial log
            await asyncio.sleep(0)  # Let a pending end of output or exit notification be processed first
            stopping = process.returncode is None and not reader.done()
            if process.returncode is None:
                process.terminate()
                try:
                    await asyncio.wait_for(process.wait(), timeout=10)
                except asyncio.TimeoutError:
                    process.kill()
                    await process.wait()
            await reader
            # QEMU was still running at the end only if it was still running, with its output open, when stopped here.
            # Its exit code cannot tell: QEMU handles SIGTERM and exits with 0, as when it stops by itself.
            alive = stopping

        # After the serial reader is drained, so a reset or a fatal line printed just before the end is counted
        stable = alive and monitor.resets <= 1 and not monitor.fatal_lines
        results.append((
            "Stability",
            stable,
            f"{args.run_time} s run, {monitor.resets} reset(s), {len(monitor.fatal_lines)} fatal line(s)"
            + ("" if alive else ", QEMU exited"),
        ))

    passed = all(ok for _, ok, _ in results)
    report(results, monitor, passed, decode_backtraces(monitor.backtraces, args.elf, args.addr2line))
    return passed


def decode_backtraces(lines: list[str], elf: str | None, addr2line: str | None) -> list[str]:
    """Return the backtraces in ``lines`` decoded to functions and source lines (empty without the tools)."""
    if not elf or not addr2line:
        return []
    decoded: list[str] = []
    for line in lines:
        pcs = BACKTRACE_PC.findall(line)
        if not pcs or not line.lstrip().startswith("Backtrace:"):
            continue
        result = subprocess.run([addr2line, "-pfiaC", "-e", elf, *pcs], capture_output=True, text=True, check=False)
        decoded += [line, *("  " + entry for entry in result.stdout.splitlines()), ""]
    return decoded


def report(results: list[tuple[str, bool, str]], monitor: SerialMonitor, passed: bool,
           decoded: list[str]) -> None:
    """Print the results and append them to the job summary."""
    lines = ["## QEMU smoke test", "", "| Check | Result | Details |", "| --- | --- | --- |"]
    for name, ok, detail in results:
        lines.append(f"| {name} | {'Pass' if ok else 'Fail'} | {detail} |")
    lines += ["", f"Serial console: {monitor.lines} lines (full log in the workflow artifacts)."]
    if monitor.fatal_lines:
        lines += ["", "Fatal lines:", "", "```text", *monitor.fatal_lines[:20], "```"]
    for index, context in enumerate(monitor.reset_contexts, start=1):
        lines += ["", f"Before restart {index}:", "", "```text", *context, "```"]
    if decoded:
        lines += ["", "Decoded backtraces (first ones):", "", "```text", *decoded[:80], "```"]
    if not passed:
        lines += ["", f"Last {len(monitor.tail)} lines of the serial console:", "", "```text", *monitor.tail, "```"]
    lines += ["", "**Result: " + ("passed" if passed else "failed") + "**", ""]
    summary = "\n".join(lines)
    print(summary)
    summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary_file:
        with open(summary_file, "a", encoding="utf-8") as handle:
            handle.write(summary + "\n")


def main() -> None:
    """Parse the arguments and run the smoke test."""
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--qemu", required=True, help="Path to qemu-system-xtensa (Espressif fork)")
    parser.add_argument("--firmware", required=True, help="Path to firmware.factory.bin")
    parser.add_argument("--elf", help="Firmware ELF file, to decode backtraces")
    parser.add_argument("--addr2line", help="Path to xtensa-esp32-elf-addr2line, to decode backtraces")
    parser.add_argument("--log", default="qemu_serial.log", help="Serial console log file (default: %(default)s)")
    parser.add_argument("--api-port", type=int, default=16053, help="Host port for the API (default: %(default)s)")
    parser.add_argument("--boot-timeout", type=int, default=120, help="Seconds to boot (default: %(default)s)")
    parser.add_argument("--api-timeout", type=int, default=180,
                        help="Seconds from the start to connect to the API (default: %(default)s)")
    parser.add_argument("--run-time", type=int, default=240,
                        help="Seconds the firmware must keep running (default: %(default)s)")
    args = parser.parse_args()
    sys.exit(0 if asyncio.run(run_test(args)) else 1)


if __name__ == "__main__":
    main()
