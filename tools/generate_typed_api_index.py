#!/usr/bin/env python3
"""Generate API-INDEX.md directly from nuttx/include/nuttx/typed/**/*.h."""

from __future__ import annotations

import argparse
import pathlib
import re
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
INCLUDE_ROOT = REPO_ROOT / "nuttx" / "include" / "nuttx" / "typed"
DEFAULT_OUT = (
    REPO_ROOT
    / "nuttx"
    / "Documentation"
    / "design"
    / "typed-driver-framework"
    / "API-INDEX.md"
)

HEADER_DESCRIPTIONS: dict[str, str] = {
    "types.h": "Status codes, error domains, init levels, deadlines, and intrusive container recovery.",
    "driver.h": "Typed driver descriptor and `OS_DRIVER` / `OS_DRIVER_DECLARE` registration macros.",
    "provider.h": "Shared infrastructure resource providers (`CLOCK`, `PIN`, `IRQ`, `DMA`) and declaration macros.",
    "platform.h": "Standard FDT (`0xd00dfeed`) validation, `os_device_desc`, `os_platform_boot` / `os_platform_boot_partition` / `os_platform_boot_late`, SoC lifecycle hooks, `os_board_late_hook`, alias/path resolution, and resource helpers.",
    "dma.h": "Multi-master memory topology, D-Cache maintenance hooks (`clean`/`invalidate`/`clean_invalidate`), `os_transport_mode` (`Poll`/`Irq`/`Dma`), `os_family_dma_caps`, Cache-Line-aligned bounce pools, circular RX helpers, and segmented `os_dma_stream` API.",
    "uart.h": "Point-to-point exclusive UART session API (`open -> send / read -> close`), single kernel RX ring, `os_uart_listener`, and diagnostics.",
    "spi.h": "Multi-slave SPI bus session API with per-transaction bus arbitration and `keep_cs_active` sequences.",
    "mtd.h": "NOR/NAND flash MTD storage session API (`os_mtd_get_info`, `os_mtd_read`, `os_mtd_write`, `os_mtd_erase`).",
    "block.h": "Managed block storage session API (`os_block`, `os_block_get_info`, `os_block_read`, `os_block_write`, `os_block_sync`, `os_block_trim`, `os_block_abort`, `os_block_watch_media`, `os_block_unwatch_media`, `os_block_automount_suspend`, `os_block_automount_resume`).",
    "console.h": "Early-to-late `/dev/console` handoff lifecycle hooks.",
    "usb_spec.h": "Shared USB 2.0 / CDC-ACM / CDC-NCM / MSC BOT / SCSI / MS OS 2.0 protocol constants, setup packet layout, and alignment-safe endianness helpers.",
    "usb_dev.h": "Typed USB Device controller API (`os_usb_dev_open`, `connect`, `disconnect`, `set_serial_string`, `get_state`, multi-observer `watch`/`unwatch`, cursor-based `wait_event`).",
    "usb_serial.h": "Typed USB CDC-ACM virtual serial API (`os_usb_serial_open`, `read`, `write`, `drain`, `abort`, `get_state`, `set_listener`).",
    "usb_bulk.h": "Typed USB Vendor Bulk (WinUSB) packet API (`os_usb_bulk_open`, `send_packet`, `recv_packet`, `abort`, `is_connected`, `set_listener`).",
    "usb_msc.h": "Typed USB Mass Storage (BOT + SCSI) card reader mechanism API (`os_usb_msc_open`, `attach_media`, `detach_media`, `poll_step`, `service_start`/`stop`, `wait_event`, `get_state`).",
    "usb_net.h": "Typed USB CDC-NCM virtual Ethernet observation API (`os_usb_net_open`, `close`, `get_info`, `get_stats`, `set_listener`).",
    "backend/uart.h": "Intrusive `os_uart_backend` contract with split `tx_poll`/`tx_irq`/`tx_dma` and `rx_poll`/`rx_start_irq`/`rx_start_dma` primitive slots plus ISR callbacks.",
    "backend/uart_storage.h": "Static storage definition `os_uart_dev` (restricted to generated `typed_firmware.c` and UART family runtime).",
    "backend/spi.h": "Intrusive `os_spi_backend` contract with split `xfer_poll`/`xfer_irq`/`xfer_dma` primitive slots, `OS_SPI_POLL_FASTPATH_BYTES`, and ISR completion callback.",
    "backend/spi_storage.h": "Static storage definition `os_spi_dev` (restricted to generated `typed_firmware.c` and SPI family runtime).",
    "backend/mtd.h": "Intrusive `os_mtd_backend` contract for flash/storage device drivers.",
    "backend/mtd_storage.h": "Static storage definition `os_mtd_dev` (restricted to generated `typed_firmware.c` and MTD family runtime).",
    "backend/block.h": "Intrusive `os_block_backend` contract, `os_block_family_config_t` (`vfs_path`, sector bounce slice, `os_family_dma_caps`), and media event notification helpers.",
    "backend/block_storage.h": "Static storage definition `os_block_dev` (restricted to generated `typed_firmware.c` and block family runtime).",
    "backend/sdmmc.h": "Chip-independent SD v2.0 / eMMC v4.51/v5.1 protocol core (`os_sdmmc_slot`, `os_sdmmc_cmd`, `os_sdmmc_bus_config`, `os_sdmmc_slot_caps`, `os_sdmmc_hc_backend_ops`, ISR callbacks).",
    "backend/sync.h": "Kernel/backend semaphore deadline helpers (`os_typed_sem_wait_deadline`, `os_typed_sem_drain`, restricted to kernel families/protocols and SoC drivers).",
    "backend/usb_dev.h": "Intrusive `os_usb_udc_backend` (split IRQ/DMA slots) and `os_usb_function` composite contracts, plus kernel-managed endpoint transport and family reset declarations.",
    "backend/usb_dev_storage.h": "Static storage definition `os_usb_dev_instance` (restricted to generated `typed_firmware.c` and USB_DEV family runtime).",
    "backend/usb_serial_storage.h": "Static storage definition `os_usb_serial_instance` (restricted to generated `typed_firmware.c` and USB_SERIAL family runtime).",
    "backend/usb_bulk_storage.h": "Static storage definition `os_usb_bulk_instance` (restricted to generated `typed_firmware.c` and USB_BULK family runtime).",
    "backend/usb_msc_storage.h": "Static storage definition `os_usb_msc_instance` (restricted to generated `typed_firmware.c` and USB_MSC family runtime).",
    "backend/usb_net_storage.h": "Static storage definition `os_usb_net_instance` (restricted to generated `typed_firmware.c` and USB_NET family runtime).",
}


def strip_comments_and_continuations(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def parse_header(path: pathlib.Path) -> tuple[list[str], list[str], list[str]]:
    raw = path.read_text(encoding="utf-8")
    macros: list[str] = []
    types: list[str] = []
    functions: list[str] = []

    # 1. Public #define macros (excluding include guards and internal underscore helpers)
    for m in re.finditer(r"^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)(\([^)]*\))?", raw, flags=re.M):
        name = m.group(1)
        if name.startswith("__INCLUDE_") or name.startswith("_"):
            continue
        sig = f"{name}{m.group(2) or ''}"
        if sig not in macros:
            macros.append(sig)

    clean = strip_comments_and_continuations(raw)
    lines = []
    it = iter(clean.splitlines())
    for line in it:
        stripped = line.lstrip()
        if stripped.startswith("#"):
            while line.rstrip().endswith("\\"):
                line = next(it, "")
            continue
        lines.append(line)
    body = "\n".join(lines)
    if re.search(r'extern\s+"C"\s*\{', body):
        body = re.sub(r'extern\s+"C"\s*\{', "", body, count=1)
        body = re.sub(r"\}\s*$", "", body, count=1)

    # Collapse top-level brace blocks while extracting typedef names
    out_top: list[str] = []
    depth = 0
    block_start = 0
    i = 0
    while i < len(body):
        ch = body[i]
        if ch == "{":
            if depth == 0:
                out_top.append(body[block_start:i] + "{ ... }")
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                block_start = i + 1
        i += 1
    if depth == 0:
        out_top.append(body[block_start:])
    collapsed = "".join(out_top)

    for stmt in collapsed.split(";"):
        s = " ".join(stmt.strip().split())
        if not s or s == "}":
            continue
        if s.startswith("typedef "):
            m_end = re.search(r"([A-Za-z_][A-Za-z0-9_]*)$", s)
            if m_end:
                tname = m_end.group(1)
                if not tname.startswith("_") and tname not in types:
                    types.append(tname)
            continue
        m_struct = re.match(r"^struct\s+([A-Za-z_][A-Za-z0-9_]*)\s*(\{\s*\.\.\.\s*\})?$", s)
        if m_struct:
            if m_struct.group(2):
                sname = f"struct {m_struct.group(1)}"
                if m_struct.group(1) not in types and sname not in types:
                    types.append(sname)
            continue
        if s.startswith("static inline "):
            continue
        m_fn = re.match(r"^[A-Za-z0-9_*\s]+\b([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;]*)\)$", s)
        if m_fn:
            fname = m_fn.group(1)
            if not fname.startswith("_") and fname not in functions:
                functions.append(f"{fname}({m_fn.group(2).strip()})")

    return types, macros, functions


def render_markdown() -> str:
    headers = sorted(
        INCLUDE_ROOT.rglob("*.h"),
        key=lambda p: (
            1 if "backend" in p.parts else 0,
            1 if p.name.endswith("_storage.h") else 0,
            p.relative_to(INCLUDE_ROOT).as_posix(),
        ),
    )

    lines: list[str] = [
        "# Typed Driver Framework Public C API Index",
        "",
        "> Auto-generated from `nuttx/include/nuttx/typed/**/*.h` by `nuttx/tools/generate_typed_api_index.py`.",
        "> Do not hand-edit; regenerate via `python nuttx/tools/generate_typed_api_index.py`.",
        "",
        "## Header Summary",
        "",
        "| Include Path | Role |",
        "|---|---|",
    ]

    for hdr in headers:
        rel = hdr.relative_to(INCLUDE_ROOT).as_posix()
        desc = HEADER_DESCRIPTIONS.get(rel, "Public typed driver framework header.")
        lines.append(f"| `<nuttx/typed/{rel}>` | {desc} |")

    lines.append("")

    for hdr in headers:
        rel = hdr.relative_to(INCLUDE_ROOT).as_posix()
        types, macros, functions = parse_header(hdr)
        lines.append(f"## `<nuttx/typed/{rel}>`")
        lines.append("")
        if rel in HEADER_DESCRIPTIONS:
            lines.append(HEADER_DESCRIPTIONS[rel])
            lines.append("")
        if types:
            lines.append("- **Types**: " + ", ".join(f"`{t}`" for t in types))
        if macros:
            lines.append("- **Macros**: " + ", ".join(f"`{m}`" for m in macros))
        if functions:
            lines.append("- **Functions**:")
            for fn in functions:
                lines.append(f"  - `{fn}`")
        if not (types or macros or functions):
            lines.append("- *(Declaration-only wrapper header)*")
        lines.append("")

    return "\n".join(lines).rstrip() + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUT)
    parser.add_argument("--check", action="store_true", help="Verify output matches on-disk API-INDEX.md")
    args = parser.parse_args()

    rendered = render_markdown()
    if args.check:
        if not args.output.exists():
            print(f"MISSING: {args.output}", file=sys.stderr)
            return 1
        actual = args.output.read_text(encoding="utf-8").replace("\r\n", "\n")
        if actual != rendered:
            print(f"OUT OF DATE: {args.output} differs from headers in {INCLUDE_ROOT}", file=sys.stderr)
            return 1
        print(f"OK: {args.output.relative_to(REPO_ROOT).as_posix()} is 100% synchronized with headers.")
        return 0

    args.output.write_text(rendered, encoding="utf-8", newline="\n")
    print(f"Generated {args.output.relative_to(REPO_ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
