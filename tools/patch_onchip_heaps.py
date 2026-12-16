#!/usr/bin/env python3
"""Post-link ELF SHF_ALLOC free on-chip RAM deriver and in-place patcher.

Scans all SHF_ALLOC sections in a linked ELF32/ELF64 little-endian image plus
the kernel heap range declared in onchip_heap_spec.json, subtracts them from
every eligible RW DMA-reachable on-chip window (completely chip-agnostic),
verifies post-link OSCFG_MEMORY_BUDGET across main + derived boards, and
patches the adaptive-capacity CRC32-protected v3 `g_os_onchip_heaps` table
(24 + capacity * 40 bytes) in-place.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, Iterable, List, Sequence, Tuple

ONCHIP_HEAP_SPEC_VERSION = 1

OS_ONCHIP_HEAP_TABLE_MAGIC = 0x48454150  # "HEAP"
OS_ONCHIP_HEAP_TABLE_VERSION = 3
OS_ONCHIP_HEAP_HEADER_SIZE = 24
OS_ONCHIP_HEAP_ENTRY_SIZE = 40
OS_ONCHIP_HEAP_MIN_BYTES = 512
OS_ONCHIP_HEAP_CHUNK_OVERHEAD = 32
OS_ONCHIP_HEAP_DEFAULT_PREFERENCE = 2
OS_ONCHIP_HEAP_SYMBOL = "g_os_onchip_heaps"


def table_size_for_capacity(capacity: int) -> int:
    return OS_ONCHIP_HEAP_HEADER_SIZE + capacity * OS_ONCHIP_HEAP_ENTRY_SIZE

ELF_MAGIC = b"\x7fELF"
ELFCLASS32 = 1
ELFCLASS64 = 2
ELFDATA2LSB = 1

SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHF_ALLOC = 0x2
SHN_UNDEF = 0
SHN_LORESERVE = 0xFF00


class PatchError(RuntimeError):
    """Raised when ELF parsing, heap derivation, budget check, or patching fails."""


@dataclass(frozen=True)
class ElfSection:
    index: int
    sh_name: int
    sh_type: int
    sh_flags: int
    sh_addr: int
    sh_offset: int
    sh_size: int
    sh_link: int
    sh_info: int
    sh_addralign: int
    sh_entsize: int


@dataclass(frozen=True)
class ElfSymbol:
    name: str
    st_value: int
    st_size: int
    st_shndx: int


@dataclass(frozen=True)
class DerivedOnChipHeap:
    name: str
    cpu_base: int
    dma_base: int
    size: int
    master_mask: int
    preference: int = OS_ONCHIP_HEAP_DEFAULT_PREFERENCE
    cache_line_bytes: int = 0
    source_window: str = ""


@dataclass(frozen=True)
class OnChipWindowSpec:
    name: str
    name_lower: str
    cpu_base: int
    dma_base: int
    size: int
    master_mask: int
    access: int
    cache_line_bytes: int


def _align_up(value: int, align: int) -> int:
    if align <= 1:
        return value
    return ((value + align - 1) // align) * align


def _align_down(value: int, align: int) -> int:
    if align <= 1:
        return value
    return (value // align) * align


def _next_pow2(value: int) -> int:
    if value <= 1:
        return 1
    if (value & (value - 1)) == 0:
        return value
    return 1 << value.bit_length()


def _effective_align(ptr_align: int, cache_line_bytes: int, req_align: int = 0) -> int:
    floor_align = max(4, ptr_align)
    return _next_pow2(max(floor_align, cache_line_bytes, req_align))


def _compute_budget_cost(
    req_bytes: int,
    req_align: int,
    cache_line_bytes: int,
    ptr_align: int,
) -> Tuple[int, int]:
    eff_align = _effective_align(ptr_align, cache_line_bytes, req_align)
    cost = _align_up(req_bytes, eff_align) + OS_ONCHIP_HEAP_CHUNK_OVERHEAD
    return eff_align, cost


def _require_dict(value: object, context: str) -> Dict[str, object]:
    if not isinstance(value, dict):
        raise PatchError(f"{context} must be a JSON object (got {type(value).__name__})")
    return value


def _require_list(value: object, context: str) -> List[object]:
    if not isinstance(value, list):
        raise PatchError(f"{context} must be a JSON array (got {type(value).__name__})")
    return value


def _require_str(value: object, context: str, *, allow_empty: bool = False) -> str:
    if not isinstance(value, str):
        raise PatchError(f"{context} must be a string (got {type(value).__name__})")
    for ch in value:
        code = ord(ch)
        if code < 0x20 or code == 0x7F:
            raise PatchError(
                f"{context} contains disallowed control character (0x{code:02X})"
            )
    stripped = value.strip()
    if not allow_empty and not stripped:
        raise PatchError(f"{context} must be a non-empty string")
    return stripped


def _require_int(
    value: object,
    context: str,
    *,
    min_value: int | None = None,
    max_value: int | None = None,
) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise PatchError(f"{context} must be an integer (got {type(value).__name__})")
    if min_value is not None and value < min_value:
        raise PatchError(f"{context} must be >= {min_value} (got {value})")
    if max_value is not None and value > max_value:
        raise PatchError(f"{context} must be <= {max_value} (got {value})")
    return value


U64_MAX = (1 << 64) - 1


def _addr_limit(ptr_align: int) -> int:
    return (1 << 64) if ptr_align == 8 else (1 << 32)


def _require_spec_version(spec_obj: Dict[str, object]) -> int:
    if "version" not in spec_obj:
        raise PatchError("spec.version is required")
    version = _require_int(spec_obj["version"], "spec.version")
    if version != ONCHIP_HEAP_SPEC_VERSION:
        raise PatchError(
            f"Unsupported onchip_heap_spec.json version {version} "
            f"(expected {ONCHIP_HEAP_SPEC_VERSION})"
        )
    return version


def _parse_krn_heap_range(
    spec: Dict[str, object],
    ptr_align: int = 4,
) -> Tuple[int, int]:
    spec_obj = _require_dict(spec, "onchip_heap_spec.json root")
    if "krn_heap_range" not in spec_obj:
        return 0, 0
    max_addr_end = _addr_limit(ptr_align)
    krn = _require_dict(spec_obj["krn_heap_range"], "spec.krn_heap_range")
    krn_base = _require_int(
        krn.get("cpu_base"), "spec.krn_heap_range.cpu_base", min_value=0, max_value=max_addr_end - 1
    )
    krn_size = _require_int(
        krn.get("size"), "spec.krn_heap_range.size", min_value=0, max_value=max_addr_end
    )
    if krn_base + krn_size > max_addr_end:
        raise PatchError(
            f"spec.krn_heap_range [0x{krn_base:x}..0x{krn_base + krn_size:x}) "
            f"exceeds {ptr_align * 8}-bit address space"
        )
    return krn_base, krn_size


def _parse_onchip_windows(
    spec: Dict[str, object],
    ptr_align: int = 4,
) -> List[OnChipWindowSpec]:
    spec_obj = _require_dict(spec, "onchip_heap_spec.json root")
    if "onchip_windows" not in spec_obj:
        raise PatchError("spec.onchip_windows is required")
    max_addr_end = _addr_limit(ptr_align)
    raw_windows = _require_list(spec_obj["onchip_windows"], "spec.onchip_windows")
    parsed: List[OnChipWindowSpec] = []
    seen_lower: set[str] = set()
    for idx, raw_win in enumerate(raw_windows):
        ctx = f"spec.onchip_windows[{idx}]"
        win = _require_dict(raw_win, ctx)
        name = _require_str(win.get("name"), f"{ctx}.name")
        name_lower = name.lower()
        if name_lower in seen_lower:
            raise PatchError(f"{ctx}.name duplicates on-chip window '{name}'")
        seen_lower.add(name_lower)
        cpu_base = _require_int(
            win.get("cpu_base"), f"{ctx}.cpu_base", min_value=0, max_value=max_addr_end - 1
        )
        dma_base = _require_int(
            win.get("dma_base"), f"{ctx}.dma_base", min_value=0, max_value=max_addr_end - 1
        )
        size = _require_int(win.get("size"), f"{ctx}.size", min_value=0, max_value=max_addr_end)
        if cpu_base + size > max_addr_end:
            raise PatchError(
                f"{ctx} CPU range [0x{cpu_base:x}..0x{cpu_base + size:x}) "
                f"exceeds {ptr_align * 8}-bit address space"
            )
        if dma_base + size > max_addr_end:
            raise PatchError(
                f"{ctx} DMA range [0x{dma_base:x}..0x{dma_base + size:x}) "
                f"exceeds {ptr_align * 8}-bit address space"
            )
        master_mask = _require_int(
            win.get("master_mask"), f"{ctx}.master_mask", min_value=0, max_value=U64_MAX
        )
        access = _require_int(win.get("access"), f"{ctx}.access", min_value=0, max_value=7)
        if "cache_line_bytes" in win:
            cache_line = _require_int(
                win["cache_line_bytes"],
                f"{ctx}.cache_line_bytes",
                min_value=0,
                max_value=65535,
            )
            if cache_line != 0 and (cache_line & (cache_line - 1)) != 0:
                raise PatchError(
                    f"{ctx}.cache_line_bytes must be 0 or a power of two (got {cache_line})"
                )
        else:
            cache_line = 0
        parsed.append(
            OnChipWindowSpec(
                name=name,
                name_lower=name_lower,
                cpu_base=cpu_base,
                dma_base=dma_base,
                size=size,
                master_mask=master_mask,
                access=access,
                cache_line_bytes=cache_line,
            )
        )

    non_empty_spans = sorted(
        (w.cpu_base, w.cpu_base + w.size, w.name)
        for w in parsed
        if w.size > 0
    )
    for idx in range(1, len(non_empty_spans)):
        prev_start, prev_end, prev_name = non_empty_spans[idx - 1]
        cur_start, cur_end, cur_name = non_empty_spans[idx]
        if prev_end > cur_start:
            raise PatchError(
                f"spec.onchip_windows '{cur_name}' [0x{cur_start:x}..0x{cur_end:x}) "
                f"overlaps '{prev_name}' [0x{prev_start:x}..0x{prev_end:x})"
            )

    return parsed


def _parse_manual_heap_windows(
    spec: Dict[str, object],
    known_window_names: set[str],
) -> set[str]:
    spec_obj = _require_dict(spec, "onchip_heap_spec.json root")
    if "manual_heap_windows" not in spec_obj:
        return set()
    raw_manual = _require_list(spec_obj["manual_heap_windows"], "spec.manual_heap_windows")
    manual_set: set[str] = set()
    for idx, item in enumerate(raw_manual):
        entry = _require_str(item, f"spec.manual_heap_windows[{idx}]")
        key = entry.lower()
        if key not in known_window_names:
            raise PatchError(
                f"spec.manual_heap_windows[{idx}] '{entry}' does not match any declared window in onchip_windows"
            )
        manual_set.add(key)
    return manual_set


def _popcount(mask: int) -> int:
    return bin(mask).count("1")


def _make_entry_name(base_name: str, segment_index: int) -> str:
    if not base_name:
        raise PatchError("On-chip window name must not be empty")
    return base_name if segment_index == 0 else f"{base_name}_{segment_index}"


def parse_elf_sections_and_symbol(
    elf_bytes: bytes | bytearray,
    symbol_name: str = OS_ONCHIP_HEAP_SYMBOL,
) -> Tuple[int, List[ElfSection], ElfSymbol]:
    """Parse little-endian ELF32/ELF64 section headers and locate target symbol."""
    if len(elf_bytes) < 52 or elf_bytes[:4] != ELF_MAGIC:
        raise PatchError("Input file is not a valid ELF binary")

    ei_class = elf_bytes[4]
    ei_data = elf_bytes[5]
    if ei_class not in (ELFCLASS32, ELFCLASS64):
        raise PatchError(f"Unsupported ELF class: {ei_class}")
    if ei_data != ELFDATA2LSB:
        raise PatchError(f"Unsupported ELF endianness (expected little-endian): {ei_data}")

    if ei_class == ELFCLASS32:
        if len(elf_bytes) < 52:
            raise PatchError("Truncated ELF32 header")
        e_shoff, = struct.unpack_from("<I", elf_bytes, 32)
        e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", elf_bytes, 46)
        min_shentsize = 40
    else:
        if len(elf_bytes) < 64:
            raise PatchError("Truncated ELF64 header")
        e_shoff, = struct.unpack_from("<Q", elf_bytes, 40)
        e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", elf_bytes, 58)
        min_shentsize = 64

    if e_shoff == 0 or e_shentsize < min_shentsize:
        raise PatchError("ELF has no valid section header table")

    def read_shdr(idx: int) -> ElfSection:
        off = e_shoff + idx * e_shentsize
        if off + min_shentsize > len(elf_bytes):
            raise PatchError(f"Section header {idx} out of ELF bounds")
        if ei_class == ELFCLASS32:
            vals = struct.unpack_from("<10I", elf_bytes, off)
        else:
            vals = struct.unpack_from("<2I4Q2I2Q", elf_bytes, off)
        return ElfSection(
            index=idx,
            sh_name=vals[0],
            sh_type=vals[1],
            sh_flags=vals[2],
            sh_addr=vals[3],
            sh_offset=vals[4],
            sh_size=vals[5],
            sh_link=vals[6],
            sh_info=vals[7],
            sh_addralign=vals[8],
            sh_entsize=vals[9],
        )

    if e_shnum == 0:
        sec0 = read_shdr(0)
        e_shnum = sec0.sh_size
    if e_shnum == 0:
        raise PatchError("ELF contains zero sections")
    _ = e_shstrndx  # unused directly; symbol lookup uses symtab.sh_link

    sections = [read_shdr(i) for i in range(e_shnum)]

    symtab_sections = [s for s in sections if s.sh_type == SHT_SYMTAB]
    if not symtab_sections:
        raise PatchError("ELF has no SHT_SYMTAB section; cannot locate g_os_onchip_heaps")

    found: List[ElfSymbol] = []
    sym_size = 16 if ei_class == ELFCLASS32 else 24

    for symtab in symtab_sections:
        if symtab.sh_link >= len(sections):
            raise PatchError("SHT_SYMTAB sh_link out of range")
        strtab = sections[symtab.sh_link]
        if strtab.sh_offset + strtab.sh_size > len(elf_bytes):
            raise PatchError("Symbol string table out of ELF bounds")
        if symtab.sh_offset + symtab.sh_size > len(elf_bytes):
            raise PatchError("Symbol table out of ELF bounds")

        entsize = symtab.sh_entsize if symtab.sh_entsize >= sym_size else sym_size
        count = symtab.sh_size // entsize
        str_bytes = bytes(elf_bytes[strtab.sh_offset : strtab.sh_offset + strtab.sh_size])

        for idx in range(count):
            off = symtab.sh_offset + idx * entsize
            if ei_class == ELFCLASS32:
                st_name, st_value, st_size, _st_info, _st_other, st_shndx = (
                    struct.unpack_from("<3IBBH", elf_bytes, off)
                )
            else:
                st_name, _st_info, _st_other, st_shndx, st_value, st_size = (
                    struct.unpack_from("<IBBH2Q", elf_bytes, off)
                )

            if st_name == 0 or st_name >= len(str_bytes):
                continue
            nul = str_bytes.find(b"\x00", st_name)
            if nul < 0:
                continue
            name = str_bytes[st_name:nul].decode("utf-8", errors="replace")
            if name == symbol_name and st_shndx != SHN_UNDEF:
                found.append(
                    ElfSymbol(
                        name=name,
                        st_value=st_value,
                        st_size=st_size,
                        st_shndx=st_shndx,
                    )
                )

    if not found:
        raise PatchError(
            f"Defined symbol '{symbol_name}' not found in ELF .symtab "
            "(ensure -Wl,-u,g_os_onchip_heaps is passed to the linker)"
        )
    if len(found) > 1:
        raise PatchError(f"Multiple definitions of symbol '{symbol_name}' found in ELF")

    return ei_class, sections, found[0]


def merge_intervals(intervals: Iterable[Tuple[int, int]]) -> List[Tuple[int, int]]:
    """Merge overlapping or adjacent [start, end) half-open intervals."""
    clean = sorted((s, e) for s, e in intervals if e > s)
    if not clean:
        return []
    merged: List[Tuple[int, int]] = [clean[0]]
    for start, end in clean[1:]:
        prev_s, prev_e = merged[-1]
        if start <= prev_e:
            if end > prev_e:
                merged[-1] = (prev_s, end)
        else:
            merged.append((start, end))
    return merged


def subtract_intervals(
    win_start: int,
    win_end: int,
    occupied: Sequence[Tuple[int, int]],
) -> List[Tuple[int, int]]:
    """Compute exact half-open interval difference [win_start, win_end) - occupied."""
    if win_end <= win_start:
        return []
    free_segs: List[Tuple[int, int]] = []
    cur = win_start
    for occ_s, occ_e in occupied:
        if occ_e <= cur:
            continue
        if occ_s >= win_end:
            break
        if occ_s > cur:
            free_segs.append((cur, occ_s))
        if occ_e > cur:
            cur = occ_e
        if cur >= win_end:
            break
    if cur < win_end:
        free_segs.append((cur, win_end))
    return free_segs


def collect_elf_alloc_ranges(
    sections: Sequence[ElfSection],
) -> List[Tuple[int, int]]:
    """Collect all SHF_ALLOC ELF sections only (excluding spec.krn_heap_range)."""
    raw: List[Tuple[int, int]] = []
    for sec in sections:
        if (sec.sh_flags & SHF_ALLOC) != 0 and sec.sh_size > 0:
            raw.append((sec.sh_addr, sec.sh_addr + sec.sh_size))
    return merge_intervals(raw)


def collect_occupied_ranges(
    sections: Sequence[ElfSection],
    spec: Dict[str, object],
    ptr_align: int = 4,
) -> List[Tuple[int, int]]:
    """Collect all SHF_ALLOC ELF sections plus spec.krn_heap_range."""
    raw: List[Tuple[int, int]] = list(collect_elf_alloc_ranges(sections))

    krn_base, krn_size = _parse_krn_heap_range(spec, ptr_align=ptr_align)
    if krn_size > 0:
        raw.append((krn_base, krn_base + krn_size))

    return merge_intervals(raw)


def derive_onchip_heaps(
    sections: Sequence[ElfSection],
    spec: Dict[str, object],
    capacity: int | None = None,
    ptr_align: int = 4,
) -> List[DerivedOnChipHeap]:
    """Derive net free on-chip RAM heaps from ELF SHF_ALLOC sections and spec."""
    spec_obj = _require_dict(spec, "onchip_heap_spec.json root")
    _require_spec_version(spec_obj)

    windows = _parse_onchip_windows(spec_obj, ptr_align=ptr_align)
    known_window_names = {w.name_lower for w in windows}
    manual_set = _parse_manual_heap_windows(spec_obj, known_window_names)
    occupied = collect_occupied_ranges(sections, spec_obj, ptr_align=ptr_align)

    derived: List[DerivedOnChipHeap] = []
    seen_names: set[str] = set()

    for win in windows:
        # Purely property-driven filtering (zero chip/memory name hardcoding):
        # - must be RW (bits 0 and 1 set)
        # - must be reachable by at least one DMA master (excludes ITCM/DTCM)
        # - must not be opted out via manual_heap_windows
        if (win.access & 3) != 3 or win.master_mask == 0 or win.size <= 0:
            continue
        if win.name_lower in manual_set:
            continue

        eff_align = _effective_align(ptr_align, win.cache_line_bytes, 0)
        free_segs = subtract_intervals(win.cpu_base, win.cpu_base + win.size, occupied)
        usable_segs: List[Tuple[int, int]] = []
        for seg_s, seg_e in free_segs:
            if seg_s == 0:
                seg_s = max(seg_s, eff_align)
            aligned_s = _align_up(seg_s, eff_align)
            aligned_e = _align_down(seg_e, eff_align)
            if aligned_e - aligned_s >= OS_ONCHIP_HEAP_MIN_BYTES:
                usable_segs.append((aligned_s, aligned_e))

        for seg_idx, (s, e) in enumerate(usable_segs):
            entry_name = _make_entry_name(win.name, seg_idx)
            if entry_name.lower() in seen_names:
                raise PatchError(f"Duplicate derived on-chip heap name '{entry_name}'")
            seen_names.add(entry_name.lower())
            derived.append(
                DerivedOnChipHeap(
                    name=entry_name,
                    cpu_base=s,
                    dma_base=win.dma_base + (s - win.cpu_base),
                    size=e - s,
                    master_mask=win.master_mask,
                    preference=OS_ONCHIP_HEAP_DEFAULT_PREFERENCE,
                    cache_line_bytes=win.cache_line_bytes,
                    source_window=win.name,
                )
            )

    if capacity is not None and len(derived) > capacity:
        raise PatchError(
            f"Derived {len(derived)} on-chip free RAM segments, exceeding "
            f"ELF table capacity ({capacity})"
        )

    return derived


def _parse_budget_size_and_align(
    budget: Dict[str, object],
    board_name: str,
    owner: str,
    target_desc: str,
) -> Tuple[int, int]:
    if "align_bytes" in budget:
        raw_align = _require_int(
            budget["align_bytes"],
            f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: align_bytes",
        )
        if raw_align < 0 or (raw_align != 0 and (raw_align & (raw_align - 1)) != 0):
            raise PatchError(
                f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                f"invalid align_bytes {raw_align} for {target_desc}"
            )
    else:
        raw_align = 0

    if "bytes" not in budget:
        raise PatchError(
            f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
            f"missing 'bytes' for {target_desc}"
        )
    req_bytes = _require_int(
        budget["bytes"],
        f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: bytes",
    )
    if req_bytes < 0:
        raise PatchError(
            f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
            f"negative bytes {req_bytes} for {target_desc}"
        )
    if req_bytes == 0:
        raise PatchError(
            f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
            f"zero bytes (must be > 0) for {target_desc}"
        )
    return req_bytes, raw_align


def _try_alloc_krn_interval(
    krn_free_intervals: List[Tuple[int, int]],
    cost: int,
    bounds: Tuple[int, int] | None = None,
) -> bool:
    for k_idx, (iv_s, iv_e) in enumerate(krn_free_intervals):
        inter_s = max(iv_s, bounds[0]) if bounds is not None else iv_s
        inter_e = min(iv_e, bounds[1]) if bounds is not None else iv_e
        if inter_e - inter_s >= cost:
            alloc_s = inter_s
            alloc_e = alloc_s + cost
            new_pieces: List[Tuple[int, int]] = []
            if alloc_s > iv_s:
                new_pieces.append((iv_s, alloc_s))
            if alloc_e < iv_e:
                new_pieces.append((alloc_e, iv_e))
            krn_free_intervals[k_idx : k_idx + 1] = new_pieces
            return True
    return False


def verify_post_link_budgets(
    derived_heaps: Sequence[DerivedOnChipHeap],
    spec: Dict[str, object],
    sections: Sequence[ElfSection] = (),
    ptr_align: int = 4,
) -> None:
    """Verify board_budgets (main + derived boards) against net post-link heaps.

    Supports window-pinned CRefStorage budgets ("window"), tier-routed CRefStorage
    budgets ("tier": "onchip_fast"), and master-routed DmaRegionBudgets ("master_id").
    Phase 1 ("window" then "tier") is packed BEFORE Phase 2 ("master_id") to match
    runtime causality (DTB decode precedes Stage 10..60 probe).
    """
    spec_obj = _require_dict(spec, "onchip_heap_spec.json root")
    _require_spec_version(spec_obj)
    krn_base, krn_size = _parse_krn_heap_range(spec_obj, ptr_align=ptr_align)
    krn_end = krn_base + krn_size

    windows = _parse_onchip_windows(spec_obj, ptr_align=ptr_align)
    known_window_names = {w.name_lower for w in windows}
    manual_set = _parse_manual_heap_windows(spec_obj, known_window_names)

    krn_overlap_by_name: Dict[str, Tuple[int, int, int]] = {}
    manual_master_mask = 0
    for win in windows:
        win_end = win.cpu_base + win.size
        is_rw = (win.access & 3) == 3
        ov_s = max(win.cpu_base, krn_base)
        ov_e = min(win_end, krn_end)
        overlaps_krn = krn_size > 0 and win.size > 0 and ov_s < ov_e
        if is_rw and not overlaps_krn and win.name_lower in manual_set:
            manual_master_mask |= win.master_mask
        if is_rw and overlaps_krn:
            krn_overlap_by_name[win.name_lower] = (ov_s, ov_e, win.cache_line_bytes)

    # Match C runtime dma_heap.c max_rw_cache_line_locked across ALL RW on-chip windows.
    max_rw_cache_line = max(
        (w.cache_line_bytes for w in windows if (w.access & 3) == 3),
        default=0,
    )

    # Compute net free intervals of krn_heap_range against ELF SHF_ALLOC sections ONLY
    # (never collect_occupied_ranges(), which subtracts krn_heap_range from itself).
    elf_alloc_ranges = collect_elf_alloc_ranges(sections)
    krn_seg_align = _effective_align(ptr_align, max_rw_cache_line, 0)
    krn_initial_free_intervals: List[Tuple[int, int]] = []
    if krn_size > 0:
        for seg_s, seg_e in subtract_intervals(krn_base, krn_end, elf_alloc_ranges):
            aligned_s = _align_up(seg_s, krn_seg_align)
            aligned_e = _align_down(seg_e, krn_seg_align)
            if aligned_e > aligned_s:
                krn_initial_free_intervals.append((aligned_s, aligned_e))

    raw_board_budgets = (
        _require_list(spec_obj["board_budgets"], "spec.board_budgets")
        if "board_budgets" in spec_obj
        else []
    )

    for b_idx, raw_board_entry in enumerate(raw_board_budgets):
        board_entry = _require_dict(raw_board_entry, f"spec.board_budgets[{b_idx}]")
        board_name = _require_str(
            board_entry.get("board"), f"spec.board_budgets[{b_idx}].board"
        )
        raw_budgets = (
            _require_list(board_entry["budgets"], f"{board_name}.budgets")
            if "budgets" in board_entry
            else []
        )

        remaining = [h.size for h in derived_heaps]
        krn_free_intervals = list(krn_initial_free_intervals)

        window_budgets: List[Tuple[str, str, Dict[str, object]]] = []
        tier_budgets: List[Tuple[str, str, Dict[str, object]]] = []
        master_budgets: List[Tuple[str, str, Dict[str, object]]] = []
        for idx, raw_budget in enumerate(raw_budgets):
            budget = _require_dict(raw_budget, f"{board_name}.budgets[{idx}]")
            owner = (
                _require_str(budget["owner"], f"{board_name}.budgets[{idx}].owner")
                if "owner" in budget
                else "<unknown>"
            )
            purpose = (
                _require_str(
                    budget["purpose"],
                    f"{board_name}:{owner}.purpose",
                    allow_empty=True,
                )
                if "purpose" in budget
                else ""
            )
            has_window = "window" in budget
            has_tier = "tier" in budget
            has_master = "master_id" in budget
            routing_count = int(has_window) + int(has_tier) + int(has_master)
            if routing_count != 1:
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    "budget entry must specify exactly one of 'window', 'tier', or 'master_id'"
                )
            if has_window:
                window_budgets.append((owner, purpose, budget))
            elif has_tier:
                tier_budgets.append((owner, purpose, budget))
            else:
                master_budgets.append((owner, purpose, budget))

        # Phase 1a: Pack all window-pinned CRefStorage entries FIRST (most constrained).
        for owner, purpose, budget in window_budgets:
            win_name = _require_str(
                budget["window"],
                f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: window",
            )
            req_bytes, raw_align = _parse_budget_size_and_align(
                budget, board_name, owner, f"window '{win_name}'"
            )

            win_key = win_name.lower()

            # Step 1: Try matching derived_heaps whose source_window matches win_key FIRST
            # (matches dma_heap.c Stage 1 fixed-range heaps inside the named window;
            # never spill D2_SRAM3 into D2_SRAM12; never skip via manual_master_mask).
            candidates = [
                idx
                for idx, h in enumerate(derived_heaps)
                if (h.source_window or h.name).strip().lower() == win_key
            ]
            candidates.sort(key=lambda idx: (-derived_heaps[idx].size, idx))

            placed = False
            for idx in candidates:
                _eff_align, cost = _compute_budget_cost(
                    req_bytes, raw_align, derived_heaps[idx].cache_line_bytes, ptr_align
                )
                if remaining[idx] >= cost:
                    remaining[idx] -= cost
                    placed = True
                    break

            # Step 2: Only when ZERO derived fixed-range heaps cover win_key, probe the
            # intersection of mutable krn_free_intervals with [max(win_base, krn_base), min(win_end, krn_end))
            # (1:1 parity with dma_heap.c os_dma_priv_alloc_in_named_window Stage 1 -> Stage 2).
            if not candidates and win_key in krn_overlap_by_name:
                ov_s, ov_e, win_cache_line = krn_overlap_by_name[win_key]
                krn_eff_align, krn_cost = _compute_budget_cost(
                    req_bytes,
                    raw_align,
                    max(win_cache_line, max_rw_cache_line),
                    ptr_align,
                )
                placed = _try_alloc_krn_interval(
                    krn_free_intervals, krn_cost, bounds=(ov_s, ov_e)
                )

                if not placed:
                    overlap_rems = [
                        min(iv_e, ov_e) - max(iv_s, ov_s)
                        for iv_s, iv_e in krn_free_intervals
                        if min(iv_e, ov_e) > max(iv_s, ov_s)
                    ]
                    avail_desc = ", ".join(f"{rem}B" for rem in overlap_rems) or "none"
                    raise PatchError(
                        f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                        f"post-link kernel heap window '{win_name}' exhausted "
                        f"({purpose or 'storage slice'}): need {krn_cost} B "
                        f"(req={req_bytes} B, eff_align={krn_eff_align} B + {OS_ONCHIP_HEAP_CHUNK_OVERHEAD} B header), "
                        f"free spans remaining: [{avail_desc}]"
                    )
                continue

            if not placed:
                if candidates:
                    avail_desc = ", ".join(
                        f"{derived_heaps[idx].name}(rem={remaining[idx]}B/"
                        f"total={derived_heaps[idx].size}B,"
                        f"need={_compute_budget_cost(req_bytes, raw_align, derived_heaps[idx].cache_line_bytes, ptr_align)[1]}B)"
                        for idx in candidates
                    )
                    worst_align = max(
                        _effective_align(ptr_align, derived_heaps[idx].cache_line_bytes, raw_align)
                        for idx in candidates
                    )
                else:
                    avail_desc = "none"
                    worst_align = _effective_align(ptr_align, 0, raw_align)
                min_cost = _align_up(req_bytes, worst_align) + OS_ONCHIP_HEAP_CHUNK_OVERHEAD
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"post-link on-chip window '{win_name}' exhausted or unavailable "
                    f"({purpose or 'storage slice'}): need {min_cost} B "
                    f"(req={req_bytes} B, eff_align={worst_align} B + {OS_ONCHIP_HEAP_CHUNK_OVERHEAD} B header), "
                    f"matching derived heaps: [{avail_desc}]"
                )

        # Phase 1b: Pack all tier-routed CRefStorage entries ("tier": "onchip_fast")
        # strictly against krn_free_intervals (never touching derived fixed-range tails).
        for owner, purpose, budget in tier_budgets:
            tier_name = _require_str(
                budget["tier"],
                f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: tier",
            )
            if tier_name != "onchip_fast":
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"unsupported tier '{tier_name}' (expected 'onchip_fast')"
                )
            req_bytes, raw_align = _parse_budget_size_and_align(
                budget, board_name, owner, f"tier '{tier_name}'"
            )
            krn_eff_align, krn_cost = _compute_budget_cost(
                req_bytes, raw_align, max_rw_cache_line, ptr_align
            )
            if not _try_alloc_krn_interval(krn_free_intervals, krn_cost):
                avail_desc = ", ".join(
                    f"{iv_e - iv_s}B"
                    for iv_s, iv_e in krn_free_intervals
                    if iv_e > iv_s
                ) or "none"
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"post-link kernel heap tier '{tier_name}' exhausted "
                    f"({purpose or 'storage slice'}): need {krn_cost} B "
                    f"(req={req_bytes} B, eff_align={krn_eff_align} B + {OS_ONCHIP_HEAP_CHUNK_OVERHEAD} B header), "
                    f"free spans remaining: [{avail_desc}]"
                )

        # Phase 2: Pack all master-routed DmaRegionBudget entries SECOND.
        for owner, purpose, budget in master_budgets:
            master_id = _require_int(
                budget["master_id"],
                f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: master_id",
            )
            if master_id < 0 or master_id >= 64:
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"invalid master_id {master_id}"
                )
            req_bytes, raw_align = _parse_budget_size_and_align(
                budget, board_name, owner, f"master_id={master_id}"
            )

            bit = 1 << master_id
            candidates = [
                idx
                for idx, h in enumerate(derived_heaps)
                if (h.master_mask & bit) != 0
            ]
            # Firmware routing order among equal preference=2 on-chip heaps:
            # popcount(master_mask) ASC -> total size DESC -> index ASC
            candidates.sort(
                key=lambda idx: (
                    _popcount(derived_heaps[idx].master_mask),
                    -derived_heaps[idx].size,
                    idx,
                )
            )

            placed = False
            for idx in candidates:
                _eff_align, cost = _compute_budget_cost(
                    req_bytes, raw_align, derived_heaps[idx].cache_line_bytes, ptr_align
                )
                if remaining[idx] >= cost:
                    remaining[idx] -= cost
                    placed = True
                    break

            if not placed:
                if (manual_master_mask & bit) != 0:
                    continue
                if candidates:
                    avail_desc = ", ".join(
                        f"{derived_heaps[idx].name}(rem={remaining[idx]}B/"
                        f"total={derived_heaps[idx].size}B,"
                        f"need={_compute_budget_cost(req_bytes, raw_align, derived_heaps[idx].cache_line_bytes, ptr_align)[1]}B)"
                        for idx in candidates
                    )
                    worst_align = max(
                        _effective_align(ptr_align, derived_heaps[idx].cache_line_bytes, raw_align)
                        for idx in candidates
                    )
                else:
                    avail_desc = "none"
                    worst_align = _effective_align(ptr_align, 0, raw_align)
                min_cost = _align_up(req_bytes, worst_align) + OS_ONCHIP_HEAP_CHUNK_OVERHEAD
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"post-link on-chip free RAM exhausted for master_id={master_id} "
                    f"({purpose or 'DMA buffer'}): need {min_cost} B "
                    f"(req={req_bytes} B, eff_align={worst_align} B + {OS_ONCHIP_HEAP_CHUNK_OVERHEAD} B header), "
                    f"reachable derived heaps: [{avail_desc}]"
                )


def pack_onchip_heap_table(
    derived_heaps: Sequence[DerivedOnChipHeap],
    capacity: int,
) -> Tuple[bytes, int]:
    """Serialize derived heaps into the exact v3 adaptive-capacity ABI (24 + capacity*40 B)."""
    if capacity < 1:
        raise PatchError(
            f"Invalid on-chip heap table capacity {capacity} (must be >= 1)"
        )
    if len(derived_heaps) > capacity:
        raise PatchError(
            f"Too many derived heaps ({len(derived_heaps)} > capacity {capacity})"
        )

    packed_spans: List[Tuple[int, int, str]] = []
    entry_chunks: List[bytes] = []
    for idx, h in enumerate(derived_heaps):
        label = h.name or f"entry[{idx}]"
        if h.cpu_base <= 0 or h.cpu_base > U64_MAX:
            raise PatchError(
                f"Derived heap '{label}' has invalid cpu_base=0x{h.cpu_base:x} "
                "(NULL address 0 and out-of-range u64 are forbidden)"
            )
        if h.size < OS_ONCHIP_HEAP_MIN_BYTES or h.size > U64_MAX:
            raise PatchError(
                f"Derived heap '{label}' has invalid size={h.size} "
                f"(must be in [{OS_ONCHIP_HEAP_MIN_BYTES}, {U64_MAX}])"
            )
        if h.cpu_base + h.size > (1 << 64):
            raise PatchError(
                f"Derived heap '{label}' CPU range [0x{h.cpu_base:x}..0x{h.cpu_base + h.size:x}) "
                "overflows 64-bit address space"
            )
        if h.dma_base < 0 or h.dma_base > U64_MAX or (
            h.dma_base != 0 and h.dma_base + h.size > (1 << 64)
        ):
            raise PatchError(
                f"Derived heap '{label}' DMA range [0x{h.dma_base:x}..0x{h.dma_base + h.size:x}) "
                "is out of 64-bit address space"
            )
        if h.master_mask <= 0 or h.master_mask > U64_MAX:
            raise PatchError(
                f"Derived heap '{label}' has invalid master_mask=0x{h.master_mask:x} "
                "(must be non-zero u64)"
            )
        if h.preference < 0 or h.preference > 0xFF:
            raise PatchError(
                f"Derived heap '{label}' has invalid preference={h.preference} (must be 0..255)"
            )
        packed_spans.append((h.cpu_base, h.cpu_base + h.size, label))
        entry_chunks.append(
            struct.pack(
                "<QQQQB7x",
                h.cpu_base,
                h.dma_base,
                h.size,
                h.master_mask,
                h.preference,
            )
        )

    packed_spans.sort()
    for idx in range(1, len(packed_spans)):
        prev_start, prev_end, prev_label = packed_spans[idx - 1]
        cur_start, cur_end, cur_label = packed_spans[idx]
        if prev_end > cur_start:
            raise PatchError(
                f"Derived heap '{cur_label}' [0x{cur_start:x}..0x{cur_end:x}) "
                f"overlaps '{prev_label}' [0x{prev_start:x}..0x{prev_end:x})"
            )

    empty_entry = b"\x00" * OS_ONCHIP_HEAP_ENTRY_SIZE
    while len(entry_chunks) < capacity:
        entry_chunks.append(empty_entry)

    expected_size = table_size_for_capacity(capacity)
    tail = struct.pack("<3I", capacity, len(derived_heaps), 0) + b"".join(entry_chunks)
    if len(tail) != expected_size - 12:
        raise PatchError(
            f"Internal ABI error: tail size {len(tail)} != {expected_size - 12}"
        )

    crc32 = zlib.crc32(tail) & 0xFFFFFFFF
    payload = (
        struct.pack(
            "<3I",
            OS_ONCHIP_HEAP_TABLE_MAGIC,
            OS_ONCHIP_HEAP_TABLE_VERSION,
            crc32,
        )
        + tail
    )
    if len(payload) != expected_size:
        raise PatchError(
            f"Internal ABI error: payload size {len(payload)} != {expected_size}"
        )
    return payload, crc32


def patch_elf_bytes(
    elf_bytes: bytearray,
    spec: Dict[str, object],
) -> Tuple[List[DerivedOnChipHeap], int, int]:
    """Derive heaps, verify budgets, and patch g_os_onchip_heaps in elf_bytes in-place."""
    ei_class, sections, sym = parse_elf_sections_and_symbol(elf_bytes, OS_ONCHIP_HEAP_SYMBOL)
    ptr_align = 8 if ei_class == ELFCLASS64 else 4

    if sym.st_shndx >= SHN_LORESERVE or sym.st_shndx >= len(sections):
        raise PatchError(f"Symbol '{sym.name}' has invalid section index {sym.st_shndx}")

    sec = sections[sym.st_shndx]
    if sec.sh_type != SHT_PROGBITS:
        raise PatchError(
            f"Symbol '{sym.name}' resides in non-PROGBITS section (sh_type={sec.sh_type})"
        )

    if sym.st_value < sec.sh_addr:
        raise PatchError(
            f"Symbol '{sym.name}' VMA 0x{sym.st_value:x} precedes section addr 0x{sec.sh_addr:x}"
        )

    if sym.st_size < OS_ONCHIP_HEAP_HEADER_SIZE:
        raise PatchError(
            f"Symbol '{sym.name}' size mismatch: {sym.st_size} < header size "
            f"{OS_ONCHIP_HEAP_HEADER_SIZE}"
        )

    rel_off = sym.st_value - sec.sh_addr
    if rel_off + OS_ONCHIP_HEAP_HEADER_SIZE > sec.sh_size:
        raise PatchError(
            f"Symbol '{sym.name}' header extends past section boundary "
            f"(offset {rel_off} + {OS_ONCHIP_HEAP_HEADER_SIZE} > {sec.sh_size})"
        )

    file_off = sec.sh_offset + rel_off
    if file_off + OS_ONCHIP_HEAP_HEADER_SIZE > len(elf_bytes):
        raise PatchError(f"Symbol '{sym.name}' file offset 0x{file_off:x} out of ELF bounds")

    cur_magic, cur_version, _cur_crc, capacity, _cur_count, cur_reserved = (
        struct.unpack_from("<6I", elf_bytes, file_off)
    )
    if cur_magic != OS_ONCHIP_HEAP_TABLE_MAGIC or cur_version != OS_ONCHIP_HEAP_TABLE_VERSION:
        raise PatchError(
            f"Refusing to patch '{sym.name}' at file offset 0x{file_off:x}: "
            f"existing header (magic=0x{cur_magic:08x}, version={cur_version}) != "
            f"(0x{OS_ONCHIP_HEAP_TABLE_MAGIC:08x}, {OS_ONCHIP_HEAP_TABLE_VERSION})"
        )

    if capacity < 1:
        raise PatchError(
            f"Refusing to patch '{sym.name}' at file offset 0x{file_off:x}: "
            f"invalid header capacity={capacity} (expected >= 1)"
        )

    if cur_reserved != 0:
        raise PatchError(
            f"Refusing to patch '{sym.name}' at file offset 0x{file_off:x}: "
            f"non-zero header reserved=0x{cur_reserved:08x}"
        )

    expected_size = table_size_for_capacity(capacity)
    if sym.st_size != expected_size:
        raise PatchError(
            f"Symbol '{sym.name}' size mismatch for capacity={capacity}: "
            f"expected {expected_size}, found {sym.st_size}"
        )

    if rel_off + expected_size > sec.sh_size:
        raise PatchError(
            f"Symbol '{sym.name}' extends past section boundary "
            f"(offset {rel_off} + {expected_size} > {sec.sh_size})"
        )

    if file_off + expected_size > len(elf_bytes):
        raise PatchError(f"Symbol '{sym.name}' file offset 0x{file_off:x} out of ELF bounds")

    derived_heaps = derive_onchip_heaps(sections, spec, capacity=capacity, ptr_align=ptr_align)
    verify_post_link_budgets(derived_heaps, spec, sections=sections, ptr_align=ptr_align)
    payload, crc32 = pack_onchip_heap_table(derived_heaps, capacity)
    elf_bytes[file_off : file_off + expected_size] = payload
    return derived_heaps, crc32, file_off


def format_summary(derived_heaps: Sequence[DerivedOnChipHeap], crc32: int) -> str:
    if not derived_heaps:
        return f"[patch_onchip_heaps] patched 0 on-chip heaps (crc32=0x{crc32:08x})"
    parts = [
        f"{h.name}=[0x{h.cpu_base:08x}..0x{h.cpu_base + h.size:08x}) "
        f"({h.size} B / {h.size / 1024.0:.1f} KB)"
        for h in derived_heaps
    ]
    return (
        f"[patch_onchip_heaps] patched {len(derived_heaps)} on-chip heap(s): "
        + ", ".join(parts)
        + f" (crc32=0x{crc32:08x})"
    )


def patch_elf_file(elf_path: Path, spec_path: Path) -> Tuple[List[DerivedOnChipHeap], int]:
    spec_data = json.loads(spec_path.read_text(encoding="utf-8"))
    raw = bytearray(elf_path.read_bytes())
    derived_heaps, crc32, _file_off = patch_elf_bytes(raw, spec_data)
    elf_path.write_bytes(raw)
    return derived_heaps, crc32


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Derive post-link on-chip free RAM heaps from ELF SHF_ALLOC sections "
        "and patch g_os_onchip_heaps in-place."
    )
    parser.add_argument("--elf", required=True, type=Path, help="Path to linked ELF binary")
    parser.add_argument(
        "--spec", required=True, type=Path, help="Path to generated onchip_heap_spec.json"
    )
    parser.add_argument(
        "--unlink-on-error",
        action="store_true",
        default=False,
        help="Delete the target --elf file if validation or patching fails "
        "(prevents stale unpatched ELF reuse on incremental rebuilds)",
    )
    args = parser.parse_args(argv)

    try:
        derived_heaps, crc32 = patch_elf_file(args.elf, args.spec)
    except (PatchError, OSError, ValueError, KeyError, TypeError, AttributeError, struct.error) as exc:
        if args.unlink_on_error:
            try:
                args.elf.unlink(missing_ok=True)
            except OSError:
                pass
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1

    print(format_summary(derived_heaps, crc32))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
