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


def _align_up(value: int, align: int) -> int:
    if align <= 1:
        return value
    return ((value + align - 1) // align) * align


def _align_down(value: int, align: int) -> int:
    if align <= 1:
        return value
    return (value // align) * align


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


def collect_occupied_ranges(
    sections: Sequence[ElfSection],
    spec: Dict[str, object],
) -> List[Tuple[int, int]]:
    """Collect all SHF_ALLOC ELF sections plus spec.krn_heap_range."""
    raw: List[Tuple[int, int]] = []
    for sec in sections:
        if (sec.sh_flags & SHF_ALLOC) != 0 and sec.sh_size > 0:
            raw.append((sec.sh_addr, sec.sh_addr + sec.sh_size))

    krn = spec.get("krn_heap_range")
    if isinstance(krn, dict):
        krn_base = int(krn.get("cpu_base", 0))
        krn_size = int(krn.get("size", 0))
        if krn_size > 0:
            raw.append((krn_base, krn_base + krn_size))

    return merge_intervals(raw)


def derive_onchip_heaps(
    sections: Sequence[ElfSection],
    spec: Dict[str, object],
    capacity: int | None = None,
) -> List[DerivedOnChipHeap]:
    """Derive net free on-chip RAM heaps from ELF SHF_ALLOC sections and spec."""
    version = int(spec.get("version", 0))
    if version != ONCHIP_HEAP_SPEC_VERSION:
        raise PatchError(
            f"Unsupported onchip_heap_spec.json version {version} "
            f"(expected {ONCHIP_HEAP_SPEC_VERSION})"
        )

    occupied = collect_occupied_ranges(sections, spec)
    manual_raw = spec.get("manual_heap_windows") or []
    manual_set = {str(w).lower() for w in manual_raw}

    derived: List[DerivedOnChipHeap] = []
    seen_names: set[str] = set()

    for win in spec.get("onchip_windows") or []:
        name = str(win["name"])
        cpu_base = int(win["cpu_base"])
        dma_base = int(win["dma_base"])
        size = int(win["size"])
        master_mask = int(win["master_mask"])
        access = int(win["access"])
        cache_line = int(win.get("cache_line_bytes", 0))

        # Purely property-driven filtering (zero chip/memory name hardcoding):
        # - must be RW (bits 0 and 1 set)
        # - must be reachable by at least one DMA master (excludes ITCM/DTCM)
        # - must not be opted out via manual_heap_windows
        if (access & 3) != 3 or master_mask == 0 or size <= 0:
            continue
        if name.lower() in manual_set:
            continue

        eff_align = max(32, cache_line)
        free_segs = subtract_intervals(cpu_base, cpu_base + size, occupied)
        usable_segs: List[Tuple[int, int]] = []
        for seg_s, seg_e in free_segs:
            aligned_s = _align_up(seg_s, eff_align)
            aligned_e = _align_down(seg_e, eff_align)
            if aligned_e - aligned_s >= OS_ONCHIP_HEAP_MIN_BYTES:
                usable_segs.append((aligned_s, aligned_e))

        for seg_idx, (s, e) in enumerate(usable_segs):
            entry_name = _make_entry_name(name, seg_idx)
            if entry_name.lower() in seen_names:
                raise PatchError(f"Duplicate derived on-chip heap name '{entry_name}'")
            seen_names.add(entry_name.lower())
            derived.append(
                DerivedOnChipHeap(
                    name=entry_name,
                    cpu_base=s,
                    dma_base=dma_base + (s - cpu_base),
                    size=e - s,
                    master_mask=master_mask,
                    preference=OS_ONCHIP_HEAP_DEFAULT_PREFERENCE,
                    cache_line_bytes=cache_line,
                )
            )

    if capacity is not None and len(derived) > capacity:
        raise PatchError(
            f"Derived {len(derived)} on-chip free RAM segments, exceeding "
            f"ELF table capacity ({capacity})"
        )

    return derived


def verify_post_link_budgets(
    derived_heaps: Sequence[DerivedOnChipHeap],
    spec: Dict[str, object],
) -> None:
    """Verify board_budgets (main + derived boards) against net post-link heaps."""
    manual_raw = spec.get("manual_heap_windows") or []
    manual_set = {str(w).lower() for w in manual_raw}

    manual_master_mask = 0
    for win in spec.get("onchip_windows") or []:
        if (int(win["access"]) & 3) == 3 and str(win["name"]).lower() in manual_set:
            manual_master_mask |= int(win["master_mask"])

    for board_entry in spec.get("board_budgets") or []:
        board_name = str(board_entry.get("board", "<unknown>"))
        remaining = [h.size for h in derived_heaps]

        for budget in board_entry.get("budgets") or []:
            owner = str(budget.get("owner", "<unknown>"))
            purpose = str(budget.get("purpose", ""))
            master_id = int(budget["master_id"])
            req_bytes = int(budget["bytes"])
            req_align = max(32, int(budget.get("align_bytes", 32)))

            if req_bytes <= 0:
                continue
            if master_id < 0 or master_id >= 64:
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"invalid master_id {master_id}"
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
                eff_align = max(32, derived_heaps[idx].cache_line_bytes, req_align)
                cost = _align_up(req_bytes, eff_align) + 32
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
                        f"need={_align_up(req_bytes, max(32, derived_heaps[idx].cache_line_bytes, req_align)) + 32}B)"
                        for idx in candidates
                    )
                    worst_align = max(
                        max(32, derived_heaps[idx].cache_line_bytes, req_align)
                        for idx in candidates
                    )
                else:
                    avail_desc = "none"
                    worst_align = req_align
                min_cost = _align_up(req_bytes, worst_align) + 32
                raise PatchError(
                    f"{board_name}:{owner} OSCFG_MEMORY_BUDGET: "
                    f"post-link on-chip free RAM exhausted for master_id={master_id} "
                    f"({purpose or 'DMA buffer'}): need {min_cost} B "
                    f"(req={req_bytes} B, eff_align={worst_align} B + 32 B header), "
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

    entry_chunks: List[bytes] = []
    for h in derived_heaps:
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
    _ei_class, sections, sym = parse_elf_sections_and_symbol(elf_bytes, OS_ONCHIP_HEAP_SYMBOL)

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

    derived_heaps = derive_onchip_heaps(sections, spec, capacity=capacity)
    verify_post_link_budgets(derived_heaps, spec)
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
    except (PatchError, OSError, ValueError, KeyError) as exc:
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
