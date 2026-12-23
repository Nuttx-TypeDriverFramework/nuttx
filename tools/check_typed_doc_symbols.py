#!/usr/bin/env python3
"""Verify that code symbols and header paths referenced in v2 docs exist in the workspace."""

from __future__ import annotations

import json
import pathlib
import re
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
DOC_ROOT = REPO_ROOT / "nuttx" / "Documentation" / "design" / "typed-driver-framework"

CODE_DIRS = [
    REPO_ROOT / "nuttx" / "include" / "nuttx" / "typed",
    REPO_ROOT / "nuttx" / "drivers" / "typed",
    REPO_ROOT / "nuttx" / "fs" / "inode",
    REPO_ROOT / "nuttx" / "tools" / "CSConfig" / "Convert",
    REPO_ROOT.parent / "CSConfig",
    REPO_ROOT.parent / "CSConfig.NuttX",
    REPO_ROOT / "modules",
    REPO_ROOT / "apps" / "testing",
]

FORBIDDEN_ACTIVE_V1_SYMBOLS = {
    "os_unknown",
    "os_interface_id",
    "os_request",
    "os_subscription",
    "os_uart_rx_lease",
    "os_uart_start_receive",
    "os_uart_stop_receive",
    "typed_engine",
    "typed_dispatch",
    "os_abi_header",
    "os_dtb_early_header",
    "os_dtb_early_flags",
    "OS_DTB_EARLY_MAGIC",
    "OS_DTB_EARLY_HEADER_SIZE",
    "OS_DTB_EARLY_CLOCK_WORDS",
    "OS_DTB_EARLY_CONSOLE_WORDS",
    "os_dtb_early_header_valid",
    "os_dtb_early_header_check",
    "TwoStageDtbWriter",
    "NuttXTwoStageDtbEmitter",
    "stm32h7_stage0_dtb_blob",
}

IDENT_RE = re.compile(r"\b([A-Za-z_][A-Za-z0-9_]*)\b")


def build_code_index() -> set[str]:
    symbols: set[str] = set()
    exts = {".h", ".c", ".cs", ".ld", ".cmake", ".py", ".json", ".icsmod", ".icspkg"}
    for root in CODE_DIRS:
        if not root.exists():
            continue
        for p in root.rglob("*"):
            if not p.is_file() or p.suffix not in exts:
                continue
            if any(part in ("bin", "obj", "__pycache__") for part in p.parts):
                continue
            text = p.read_text(encoding="utf-8", errors="ignore")
            symbols.update(IDENT_RE.findall(text))
    # Generated symbols emitted by DevicesHeaderEmitter / FirmwareFingerprintEmitter / FirmwareLayoutEmitter
    symbols.update(
        {
            "OS_ALIAS_DEBUG",
            "OS_ALIAS_MODBUS",
            "OS_ALIAS_SDCARD",
            "OS_ALIAS_STORAGE",
            "g_os_alias_debug",
            "g_os_alias_modbus",
            "g_os_alias_sdcard",
            "g_os_alias_storage",
            "OS_FIRMWARE_FINGERPRINT_HEX",
            "OS_FIRMWARE_FINGERPRINT_BYTES",
            "g_os_platform_boot_desc",
            "__os_dtb_start",
            "__os_dtb_size",
            "__os_dtb_end",
        }
    )
    return symbols


def harvest_config_os_symbols() -> set[str]:
    defined: set[str] = set()
    csconfig_re = re.compile(r'Config(?:<[^>]+>)?\s*\(\s*"(OS_[A-Z0-9_]+)"')
    kconfig_re = re.compile(r"^\s*config\s+(OS_[A-Z0-9_]+)", re.MULTILINE)

    for base in (REPO_ROOT / "nuttx" / "drivers" / "typed", REPO_ROOT / "modules"):
        if not base.exists():
            continue
        for p in base.rglob("*"):
            if not p.is_file():
                continue
            if any(part in ("bin", "obj", "__pycache__") for part in p.parts):
                continue
            if p.name == "CSConfig.cs":
                text = p.read_text(encoding="utf-8", errors="ignore")
                for m in csconfig_re.finditer(text):
                    defined.add("CONFIG_" + m.group(1))
            elif p.name == "Kconfig":
                text = p.read_text(encoding="utf-8", errors="ignore")
                for m in kconfig_re.finditer(text):
                    defined.add("CONFIG_" + m.group(1))

    hw_profile = REPO_ROOT.parent / "CSConfig.NuttX" / "src" / "CSConfig.NuttX" / "HardwareProfile.cs"
    if hw_profile.is_file():
        hp_text = hw_profile.read_text(encoding="utf-8", errors="ignore")
        for m in re.finditer(r'new\s*(?:NuttXConfigSymbol)?\s*\(\s*"(OS_[A-Z0-9_]+)"', hp_text):
            defined.add("CONFIG_" + m.group(1))

    return defined


def should_check_symbol(token: str) -> str | None:
    s = token.strip()
    if not s or " " in s and not s.startswith("struct "):
        # Function signature in API-INDEX.md like `os_uart_read(os_uart uart, ...)`
        m_fn = re.match(r"^([A-Za-z_][A-Za-z0-9_]*)\s*\(.*\)$", s)
        if m_fn:
            return m_fn.group(1)
        m_struct = re.match(r"^struct\s+([A-Za-z_][A-Za-z0-9_]*)$", s)
        if m_struct:
            return m_struct.group(1)
        return None

    # Header angle-include `<nuttx/typed/uart.h>`
    if s.startswith("<") and s.endswith(".h>"):
        return s

    # Macro invocation `OS_DRIVER(...)`
    m_mac = re.match(r"^([A-Za-z_][A-Za-z0-9_]*)\s*\(.*\)$", s)
    if m_mac:
        return m_mac.group(1)

    # Qualified C# member `BoardDefinition.Firmware`, `W25qxx.Support`
    if "." in s and "/" not in s and not s.endswith((".c", ".h", ".cs", ".md", ".py", ".ld", ".json", ".icsmod", ".icspkg", ".hex", ".dtb", ".cmake")):
        parts = [p.split("<")[0] for p in s.split(".") if p]
        if parts and all(re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", p) for p in parts):
            return parts[-1]

    # C / C# identifier prefixes we own
    if re.fullmatch(r"(?:CONFIG_OS_[A-Z0-9_]+|os_[a-z0-9_]+|OS_[A-Z0-9_]+|stm32h7_[a-z0-9_]+|STM32H7_[A-Z0-9_]+|w25qxx_[a-z0-9_]+|W25QXX(?:_[A-Z0-9_]+)?|(?:Ics|Stm32H7|W25qxx|Uart|Spi|Mtd|Block|Sdmmc|NuttXFamily|Board|DerivedBoard|Firmware|PlatformDtb|Fdt|CValue)[A-Za-z0-9_]*)", s):
        return s

    return None


def discover_module_include_roots() -> list[pathlib.Path]:
    roots: list[pathlib.Path] = []
    modules_dir = REPO_ROOT / "modules"
    if not modules_dir.is_dir():
        return roots
    for manifest in sorted(modules_dir.rglob("module.icsmod")):
        if any(part.lower() in ("bin", "obj", "__pycache__") for part in manifest.parts):
            continue
        mod_root = manifest.parent
        inc_dir = mod_root / "native" / "include"
        try:
            data = json.loads(manifest.read_text(encoding="utf-8-sig"))
            if isinstance(data, dict) and isinstance(data.get("includeDir"), str) and data["includeDir"]:
                inc_dir = mod_root / data["includeDir"]
        except (OSError, ValueError):
            pass
        if inc_dir.is_dir():
            roots.append(inc_dir)
    return roots


def verify_header_include(inc: str, module_include_roots: list[pathlib.Path]) -> bool:
    rel = inc[1:-1]
    if rel.startswith("generated/typed/"):
        return pathlib.PurePosixPath(rel).name in {"devices.h", "firmware_fingerprint.h"}
    if (REPO_ROOT / "nuttx" / "include" / rel).exists():
        return True
    basename = pathlib.PurePosixPath(rel).name
    is_arch_header = rel.startswith(("arch/chip/", "arch/board/"))
    for inc_root in module_include_roots:
        if (inc_root / rel).exists():
            return True
        if is_arch_header and (inc_root / basename).exists():
            return True
    return False


def main() -> int:
    code_symbols = build_code_index()
    config_os_symbols = harvest_config_os_symbols()
    code_symbols.update(config_os_symbols)
    module_include_roots = discover_module_include_roots()
    docs = [
        DOC_ROOT / "ARCHITECTURE-OVERVIEW.md",
        DOC_ROOT / "API-INDEX.md",
        DOC_ROOT / "README.md",
        DOC_ROOT / "ROADMAP.md",
        *sorted((DOC_ROOT / "adr").glob("*.md")),
    ]

    missing: list[str] = []
    checked_count = 0

    for doc in docs:
        if not doc.exists():
            missing.append(f"{doc.relative_to(REPO_ROOT).as_posix()}: missing document file")
            continue
        text = doc.read_text(encoding="utf-8")
        for m in re.finditer(r"`([^`\n]+)`", text):
            raw = m.group(1).strip()
            base_ident = raw.split("(")[0].strip()
            if base_ident in FORBIDDEN_ACTIVE_V1_SYMBOLS:
                missing.append(f"{doc.relative_to(REPO_ROOT).as_posix()}: references deleted v1 symbol `{raw}`")
                continue

            target = should_check_symbol(raw)
            if target is None:
                continue
            checked_count += 1
            if target.startswith("<") and target.endswith(">"):
                if not verify_header_include(target, module_include_roots):
                    missing.append(f"{doc.relative_to(REPO_ROOT).as_posix()}: missing header `{target}`")
            elif target.startswith("CONFIG_OS_"):
                if target not in config_os_symbols:
                    missing.append(f"{doc.relative_to(REPO_ROOT).as_posix()}: undefined CSConfig/Kconfig macro `{raw}`")
            elif target not in code_symbols:
                missing.append(f"{doc.relative_to(REPO_ROOT).as_posix()}: unknown code symbol `{raw}` (resolved `{target}`)")

    if missing:
        for err in missing:
            print("ERROR:", err, file=sys.stderr)
        return 1

    print(f"OK: Verified {checked_count} code symbol & header references across {len(docs)} v2 documentation files.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
