"""Unit tests for nuttx/tools/patch_onchip_heaps.py (ELF32 & ELF64)."""

from __future__ import annotations

import io
import json
import struct
import sys
import tempfile
import unittest
import zlib
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parents[2]
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

import patch_onchip_heaps as patcher  # noqa: E402

SHT_NULL = 0
SHT_PROGBITS = 1
SHT_SYMTAB = 2
SHT_STRTAB = 3
SHT_NOBITS = 8

SHF_WRITE = 0x1
SHF_ALLOC = 0x2
SHF_EXECINSTR = 0x4


def _align(val: int, align: int) -> int:
    return ((val + align - 1) // align) * align


def build_synthetic_elf(
    elf_class: int,
    extra_sections: list[tuple[str, int, int, int, int]],
    *,
    rodata_addr: int = 0x08040000,
    capacity: int = 8,
    initial_magic: int = patcher.OS_ONCHIP_HEAP_TABLE_MAGIC,
    initial_version: int = patcher.OS_ONCHIP_HEAP_TABLE_VERSION,
    initial_reserved: int = 0,
    symbol_size: int | None = None,
    symbol_in_nobits: bool = False,
    include_symbol: bool = True,
) -> tuple[bytearray, int]:
    """Build a minimal valid little-endian ELF32 or ELF64 binary in memory.

    Returns (elf_bytes, rodata_table_file_offset).
    """
    is_64 = elf_class == patcher.ELFCLASS64
    ehdr_size = 64 if is_64 else 52
    shdr_size = 64 if is_64 else 40
    alloc_cap = max(capacity, 0)
    table_bytes = patcher.table_size_for_capacity(alloc_cap)
    actual_sym_size = table_bytes if symbol_size is None else symbol_size

    shstr = bytearray(b"\x00")
    strtab = bytearray(b"\x00")

    def add_shstr(name: str) -> int:
        off = len(shstr)
        shstr.extend(name.encode("utf-8") + b"\x00")
        return off

    def add_str(name: str) -> int:
        off = len(strtab)
        strtab.extend(name.encode("utf-8") + b"\x00")
        return off

    # Build payload for .rodata containing g_os_onchip_heaps at offset 16 inside .rodata
    rodata_prefix = b"\x00" * 16
    table_init = (
        struct.pack(
            "<6I",
            initial_magic,
            initial_version,
            0,
            capacity,
            0,
            initial_reserved,
        )
        + b"\x00" * (alloc_cap * patcher.OS_ONCHIP_HEAP_ENTRY_SIZE)
    )
    rodata_bytes = rodata_prefix + table_init

    buf = bytearray(b"\x00" * ehdr_size)

    # Section records: (name_off, sh_type, sh_flags, sh_addr, sh_offset, sh_size,
    #                   sh_link, sh_info, sh_addralign, sh_entsize)
    shdrs: list[tuple[int, ...]] = [(0, SHT_NULL, 0, 0, 0, 0, 0, 0, 0, 0)]

    # Section 1: .rodata holding g_os_onchip_heaps
    rodata_name = add_shstr(".rodata")
    rodata_file_off = _align(len(buf), 16)
    buf.extend(b"\x00" * (rodata_file_off - len(buf)))
    buf.extend(rodata_bytes)
    table_file_off = rodata_file_off + len(rodata_prefix)
    rodata_sh_type = SHT_NOBITS if symbol_in_nobits else SHT_PROGBITS
    shdrs.append(
        (
            rodata_name,
            rodata_sh_type,
            SHF_ALLOC,
            rodata_addr,
            rodata_file_off,
            len(rodata_bytes),
            0,
            0,
            16,
            0,
        )
    )

    # Extra caller-supplied sections (e.g. .text, .bss, .my_weird_d2_noload)
    for sec_name, sh_type, sh_flags, sh_addr, sh_size in extra_sections:
        name_off = add_shstr(sec_name)
        if sh_type == SHT_NOBITS:
            sec_off = _align(len(buf), 16)
        else:
            sec_off = _align(len(buf), 16)
            buf.extend(b"\x00" * (sec_off - len(buf)))
            buf.extend(b"\x00" * sh_size)
        shdrs.append(
            (name_off, sh_type, sh_flags, sh_addr, sec_off, sh_size, 0, 0, 16, 0)
        )

    # .strtab (index will be len(shdrs))
    strtab_idx = len(shdrs)
    strtab_name = add_shstr(".strtab")
    sym_name_off = add_str(patcher.OS_ONCHIP_HEAP_SYMBOL) if include_symbol else 0
    strtab_off = _align(len(buf), 8)
    buf.extend(b"\x00" * (strtab_off - len(buf)))
    buf.extend(strtab)
    shdrs.append(
        (strtab_name, SHT_STRTAB, 0, 0, strtab_off, len(strtab), 0, 0, 1, 0)
    )

    # .symtab
    symtab_name = add_shstr(".symtab")
    sym_entries = bytearray()
    sym_entsize = 24 if is_64 else 16
    sym_entries.extend(b"\x00" * sym_entsize)  # STN_UNDEF
    if include_symbol:
        st_value = rodata_addr + len(rodata_prefix)
        st_info = (1 << 4) | 1  # STB_GLOBAL | STT_OBJECT
        if is_64:
            sym_entries.extend(
                struct.pack("<IBBH2Q", sym_name_off, st_info, 0, 1, st_value, actual_sym_size)
            )
        else:
            sym_entries.extend(
                struct.pack("<3IBBH", sym_name_off, st_value, actual_sym_size, st_info, 0, 1)
            )

    symtab_off = _align(len(buf), 8)
    buf.extend(b"\x00" * (symtab_off - len(buf)))
    buf.extend(sym_entries)
    shdrs.append(
        (
            symtab_name,
            SHT_SYMTAB,
            0,
            0,
            symtab_off,
            len(sym_entries),
            strtab_idx,
            1,
            8,
            sym_entsize,
        )
    )

    # .shstrtab
    shstr_idx = len(shdrs)
    shstr_name = add_shstr(".shstrtab")
    shstr_off = _align(len(buf), 8)
    buf.extend(b"\x00" * (shstr_off - len(buf)))
    buf.extend(shstr)
    shdrs.append(
        (shstr_name, SHT_STRTAB, 0, 0, shstr_off, len(shstr), 0, 0, 1, 0)
    )

    # Section header table
    shoff = _align(len(buf), 8)
    buf.extend(b"\x00" * (shoff - len(buf)))
    for rec in shdrs:
        if is_64:
            buf.extend(struct.pack("<2I4Q2I2Q", *rec))
        else:
            buf.extend(struct.pack("<10I", *rec))

    # Write ELF header
    e_ident = bytes([0x7F, ord("E"), ord("L"), ord("F"), elf_class, 1, 1, 0]) + b"\x00" * 8
    if is_64:
        ehdr = struct.pack(
            "<16sHHIQQQIHHHHHH",
            e_ident,
            2,  # ET_EXEC
            62,  # EM_X86_64
            1,  # EV_CURRENT
            0,
            0,
            shoff,
            0,
            ehdr_size,
            0,
            0,
            shdr_size,
            len(shdrs),
            shstr_idx,
        )
    else:
        ehdr = struct.pack(
            "<16sHHIIIIIHHHHHH",
            e_ident,
            2,  # ET_EXEC
            40,  # EM_ARM
            1,  # EV_CURRENT
            0,
            0,
            shoff,
            0,
            ehdr_size,
            0,
            0,
            shdr_size,
            len(shdrs),
            shstr_idx,
        )

    buf[0:ehdr_size] = ehdr
    return buf, table_file_off


def unpack_table(elf_bytes: bytes | bytearray, offset: int) -> dict:
    magic, version, crc32, capacity, count, reserved = struct.unpack_from(
        "<6I", elf_bytes, offset
    )
    total_size = patcher.table_size_for_capacity(capacity)
    raw = bytes(elf_bytes[offset : offset + total_size])
    calc_crc = zlib.crc32(raw[12:]) & 0xFFFFFFFF
    entries = []
    for i in range(capacity):
        e_off = patcher.OS_ONCHIP_HEAP_HEADER_SIZE + i * patcher.OS_ONCHIP_HEAP_ENTRY_SIZE
        raw_entry = raw[e_off : e_off + patcher.OS_ONCHIP_HEAP_ENTRY_SIZE]
        cpu_base, dma_base, size, master_mask, pref, entry_reserved = (
            struct.unpack_from("<QQQQB7s", raw_entry, 0)
        )
        entries.append(
            {
                "raw": raw_entry,
                "cpu_base": cpu_base,
                "dma_base": dma_base,
                "size": size,
                "master_mask": master_mask,
                "preference": pref,
                "reserved": entry_reserved,
            }
        )
    return {
        "magic": magic,
        "version": version,
        "crc32": crc32,
        "calc_crc": calc_crc,
        "capacity": capacity,
        "count": count,
        "reserved": reserved,
        "entries": entries,
    }


def make_h723_spec(manual_heap_windows: list[str] | None = None) -> dict:
    return {
        "version": 1,
        "krn_heap_range": {"cpu_base": 0x24000000, "size": 320 * 1024},
        "onchip_windows": [
            {
                "name": "FLASH",
                "cpu_base": 0x08000000,
                "dma_base": 0x08000000,
                "size": 1024 * 1024,
                "master_mask": 0x000002CC,
                "access": 5,  # ReadExecute (not RW -> skipped)
                "cache_line_bytes": 32,
            },
            {
                "name": "ITCM",
                "cpu_base": 0x00000000,
                "dma_base": 0x00000000,
                "size": 64 * 1024,
                "master_mask": 0,  # CPU-only -> skipped
                "access": 7,
                "cache_line_bytes": 0,
            },
            {
                "name": "DTCM",
                "cpu_base": 0x20000000,
                "dma_base": 0x20000000,
                "size": 128 * 1024,
                "master_mask": 0,  # CPU-only -> skipped
                "access": 3,
                "cache_line_bytes": 0,
            },
            {
                "name": "AXI_SRAM",
                "cpu_base": 0x24000000,
                "dma_base": 0x24000000,
                "size": 320 * 1024,
                "master_mask": 0x000003EC,
                "access": 3,
                "cache_line_bytes": 32,
            },
            {
                "name": "D2_SRAM",
                "cpu_base": 0x30000000,
                "dma_base": 0x30000000,
                "size": 32 * 1024,
                "master_mask": 0x000003AC,  # includes ETH_DMA (bit 8)
                "access": 3,
                "cache_line_bytes": 32,
            },
            {
                "name": "D3_SRAM4",
                "cpu_base": 0x38000000,
                "dma_base": 0x38000000,
                "size": 16 * 1024,
                "master_mask": 0x00000030,  # BDMA (bit 4) | MDMA (bit 5)
                "access": 3,
                "cache_line_bytes": 32,
            },
        ],
        "manual_heap_windows": manual_heap_windows or [],
        "board_budgets": [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {
                        "owner": "eth0",
                        "master_id": 8,
                        "bytes": 18816,
                        "align_bytes": 32,
                        "purpose": "ETH DMA descriptors & rings",
                    },
                    {
                        "owner": "platform",
                        "master_id": 4,
                        "bytes": 2048,
                        "align_bytes": 32,
                        "purpose": "BDMA bounce reserve",
                    },
                    {
                        "owner": "adc3_stream",
                        "master_id": 4,
                        "bytes": 1024,
                        "align_bytes": 32,
                        "purpose": "ADC3 circular ring",
                    },
                ],
            }
        ],
    }


class TestPatchOnChipHeaps(unittest.TestCase):
    def test_stm32h723_full_free_elf32_and_elf64(self) -> None:
        spec = make_h723_spec()
        for elf_class in (patcher.ELFCLASS32, patcher.ELFCLASS64):
            with self.subTest(elf_class=elf_class):
                elf, tbl_off = build_synthetic_elf(
                    elf_class,
                    extra_sections=[
                        (".text", SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 0x08000000, 0x10000),
                        (".data", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 0x1000),
                        (".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24001000, 0x8000),
                    ],
                )
                with tempfile.TemporaryDirectory() as td:
                    elf_path = Path(td) / "nuttx"
                    spec_path = Path(td) / "onchip_heap_spec.json"
                    elf_path.write_bytes(elf)
                    spec_path.write_text(json.dumps(spec), encoding="utf-8")

                    stdout = io.StringIO()
                    stderr = io.StringIO()
                    with redirect_stdout(stdout), redirect_stderr(stderr):
                        rc = patcher.main(["--elf", str(elf_path), "--spec", str(spec_path)])
                    self.assertEqual(rc, 0, stderr.getvalue())
                    self.assertIn("D2_SRAM", stdout.getvalue())
                    self.assertIn("D3_SRAM4", stdout.getvalue())

                    patched = elf_path.read_bytes()
                    tbl = unpack_table(patched, tbl_off)
                    self.assertEqual(tbl["magic"], patcher.OS_ONCHIP_HEAP_TABLE_MAGIC)
                    self.assertEqual(tbl["version"], 3)
                    self.assertEqual(patcher.OS_ONCHIP_HEAP_ENTRY_SIZE, 40)
                    self.assertEqual(tbl["crc32"], tbl["calc_crc"])
                    self.assertEqual(tbl["count"], 2)

                    e0, e1 = tbl["entries"][0], tbl["entries"][1]
                    self.assertEqual(e0["cpu_base"], 0x30000000)
                    self.assertEqual(e0["dma_base"], 0x30000000)
                    self.assertEqual(e0["size"], 32768)
                    self.assertEqual(e0["master_mask"], 0x000003AC)
                    self.assertEqual(e0["preference"], 2)
                    self.assertEqual(e0["reserved"], b"\x00" * 7)

                    self.assertEqual(e1["cpu_base"], 0x38000000)
                    self.assertEqual(e1["dma_base"], 0x38000000)
                    self.assertEqual(e1["size"], 16384)
                    self.assertEqual(e1["master_mask"], 0x00000030)
                    self.assertEqual(e1["preference"], 2)
                    self.assertEqual(e1["reserved"], b"\x00" * 7)

                    # Unused slots 2..capacity-1 must be strictly zeroed (40 B each)
                    self.assertEqual(tbl["capacity"], 8)
                    self.assertEqual(tbl["reserved"], 0)
                    for idx in range(2, tbl["capacity"]):
                        self.assertEqual(tbl["entries"][idx]["raw"], b"\x00" * 40)

    def test_weird_unsigned_section_prefix_and_middle_split(self) -> None:
        spec = make_h723_spec()
        for elf_class in (patcher.ELFCLASS32, patcher.ELFCLASS64):
            # Case A: front 8 KB of D2_SRAM occupied by weird symbol-less NOLOAD section
            with self.subTest(case="prefix", elf_class=elf_class):
                elf, tbl_off = build_synthetic_elf(
                    elf_class,
                    extra_sections=[
                        (".my_weird_d2_noload", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30000000, 8192),
                    ],
                )
                derived, crc32, _ = patcher.patch_elf_bytes(elf, spec)
                self.assertEqual(len(derived), 2)
                self.assertEqual(derived[0].name, "D2_SRAM")
                self.assertEqual(derived[0].cpu_base, 0x30002000)
                self.assertEqual(derived[0].dma_base, 0x30002000)
                self.assertEqual(derived[0].size, 24576)
                tbl = unpack_table(elf, tbl_off)
                self.assertEqual(tbl["crc32"], crc32)
                self.assertEqual(tbl["crc32"], tbl["calc_crc"])

            # Case B: middle 8 KB occupied -> splits D2_SRAM into D2_SRAM (8KB) + D2_SRAM_1 (16KB)
            with self.subTest(case="middle_split", elf_class=elf_class):
                split_spec = make_h723_spec()
                # Adjust eth0 budget to 12 KB so it fits cleanly into D2_SRAM_1 (16 KB)
                split_spec["board_budgets"][0]["budgets"][0]["bytes"] = 12288
                elf, tbl_off = build_synthetic_elf(
                    elf_class,
                    extra_sections=[
                        (".my_weird_d2_noload", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30002000, 8192),
                        # Unaligned tiny gap on D3_SRAM4 front (300B -> <512B dropped) + 1B unaligned end
                        (".d3_odd", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x3800012C, 5),
                    ],
                )
                derived, _crc, _ = patcher.patch_elf_bytes(elf, split_spec)
                self.assertEqual([h.name for h in derived], ["D2_SRAM", "D2_SRAM_1", "D3_SRAM4"])
                self.assertEqual((derived[0].cpu_base, derived[0].size), (0x30000000, 8192))
                self.assertEqual((derived[1].cpu_base, derived[1].size), (0x30004000, 16384))
                # D3_SRAM4: [0x38000000..0x3800012C) is 300B -> aligned down to 288B (<512B dropped)
                # [0x38000131..0x38004000) -> aligned up to 0x38000140, size = 0x3EC0 (16064B)
                self.assertEqual(derived[2].cpu_base, 0x38000140)
                self.assertEqual(derived[2].size, 0x38004000 - 0x38000140)
                tbl = unpack_table(elf, tbl_off)
                self.assertEqual(tbl["count"], 3)
                self.assertEqual(tbl["entries"][1]["cpu_base"], 0x30004000)
                self.assertEqual(tbl["entries"][1]["size"], 16384)

    def test_chip_agnostic_foreign_windows_with_dma_offset(self) -> None:
        spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x10000000, "size": 65536},
            "onchip_windows": [
                {
                    "name": "A2_RAM",
                    "cpu_base": 0x40000000,
                    "dma_base": 0x50000000,
                    "size": 65536,
                    "master_mask": 0x03,
                    "access": 3,
                    "cache_line_bytes": 32,
                },
                {
                    "name": "A3_RAM",
                    "cpu_base": 0x60000000,
                    "dma_base": 0x60000000,
                    "size": 16384,
                    "master_mask": 0x04,
                    "access": 3,
                    "cache_line_bytes": 64,
                },
            ],
            "manual_heap_windows": [],
            "board_budgets": [
                {
                    "board": "domestic-demo-board",
                    "budgets": [
                        {"owner": "mac0", "master_id": 0, "bytes": 32768, "align_bytes": 32, "purpose": "MAC"},
                        {"owner": "dsp0", "master_id": 2, "bytes": 4096, "align_bytes": 64, "purpose": "DSP"},
                    ],
                }
            ],
        }
        for elf_class in (patcher.ELFCLASS32, patcher.ELFCLASS64):
            with self.subTest(elf_class=elf_class):
                elf, _ = build_synthetic_elf(
                    elf_class,
                    extra_sections=[
                        (".vendor_ipc", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x40000000, 4096),
                        (".vendor_a3_hdr", SHT_PROGBITS, SHF_ALLOC, 0x60000000, 12),
                    ],
                )
                derived, _crc, _ = patcher.patch_elf_bytes(elf, spec)
                self.assertEqual([h.name for h in derived], ["A2_RAM", "A3_RAM"])
                self.assertEqual(derived[0].cpu_base, 0x40001000)
                self.assertEqual(derived[0].dma_base, 0x50001000)
                self.assertEqual(derived[0].size, 61440)
                # 64-byte cache line inward alignment
                self.assertEqual(derived[1].cpu_base, 0x60000040)
                self.assertEqual(derived[1].size, 16384 - 64)

    def test_manual_heap_windows_skips_window_without_false_budget_error(self) -> None:
        spec = make_h723_spec(manual_heap_windows=["d3_sram4"])  # case-insensitive
        elf, tbl_off = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        derived, _crc, _ = patcher.patch_elf_bytes(elf, spec)
        self.assertEqual([h.name for h in derived], ["D2_SRAM"])
        tbl = unpack_table(elf, tbl_off)
        self.assertEqual(tbl["count"], 1)
        self.assertEqual(tbl["entries"][0]["cpu_base"], 0x30000000)
        self.assertEqual(tbl["entries"][0]["size"], 32768)

    def test_budget_exhaustion_fails_with_oscfg_memory_budget(self) -> None:
        spec = make_h723_spec()
        # Occupy 16 KB of 32 KB D2_SRAM -> only 16 KB left, eth0 needs 18816 + 32 B
        elf, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[
                (".my_weird_d2_noload", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30000000, 16384),
            ],
        )
        orig_snapshot = bytes(elf)
        with tempfile.TemporaryDirectory() as td:
            elf_path = Path(td) / "nuttx"
            spec_path = Path(td) / "onchip_heap_spec.json"
            elf_path.write_bytes(elf)
            spec_path.write_text(json.dumps(spec), encoding="utf-8")

            stdout = io.StringIO()
            stderr = io.StringIO()
            with redirect_stdout(stdout), redirect_stderr(stderr):
                rc = patcher.main(["--elf", str(elf_path), "--spec", str(spec_path)])
            self.assertNotEqual(rc, 0)
            self.assertIn("OSCFG_MEMORY_BUDGET", stderr.getvalue())
            self.assertIn("eth0", stderr.getvalue())
            # ELF file must remain untouched on failure
            self.assertEqual(elf_path.read_bytes(), orig_snapshot)

    def test_safety_guards_reject_bad_magic_size_or_section_type(self) -> None:
        spec = make_h723_spec()

        # Wrong magic
        elf_bad_magic, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[],
            initial_magic=0xDEADBEEF,
        )
        orig = bytes(elf_bad_magic)
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_bad_magic, spec)
        self.assertIn("Refusing to patch", str(ctx.exception))
        self.assertEqual(bytes(elf_bad_magic), orig)

        # Wrong symbol size
        elf_bad_size, _ = build_synthetic_elf(
            patcher.ELFCLASS64,
            extra_sections=[],
            symbol_size=512,
        )
        with self.assertRaises(patcher.PatchError) as ctx2:
            patcher.patch_elf_bytes(elf_bad_size, spec)
        self.assertIn("size mismatch", str(ctx2.exception))

        # Non-PROGBITS target section
        elf_nobits, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[],
            symbol_in_nobits=True,
        )
        with self.assertRaises(patcher.PatchError) as ctx3:
            patcher.patch_elf_bytes(elf_nobits, spec)
        self.assertIn("non-PROGBITS", str(ctx3.exception))

    def test_unlink_on_error_deletes_unpatched_elf_only_when_enabled(self) -> None:
        spec = make_h723_spec()
        elf, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[
                (".my_weird_d2_noload", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30000000, 16384),
            ],
        )
        with tempfile.TemporaryDirectory() as td:
            elf_path = Path(td) / "nuttx"
            spec_path = Path(td) / "onchip_heap_spec.json"
            elf_path.write_bytes(elf)
            spec_path.write_text(json.dumps(spec), encoding="utf-8")

            # With --unlink-on-error, failed budget check MUST delete unpatched ELF
            stdout = io.StringIO()
            stderr = io.StringIO()
            with redirect_stdout(stdout), redirect_stderr(stderr):
                rc = patcher.main(
                    ["--elf", str(elf_path), "--spec", str(spec_path), "--unlink-on-error"]
                )
            self.assertNotEqual(rc, 0)
            self.assertIn("OSCFG_MEMORY_BUDGET", stderr.getvalue())
            self.assertFalse(elf_path.exists())

            # On success, --unlink-on-error MUST preserve and patch the ELF
            elf_ok, tbl_off = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
            elf_path.write_bytes(elf_ok)
            stdout = io.StringIO()
            stderr = io.StringIO()
            with redirect_stdout(stdout), redirect_stderr(stderr):
                rc = patcher.main(
                    ["--elf", str(elf_path), "--spec", str(spec_path), "--unlink-on-error"]
                )
            self.assertEqual(rc, 0, stderr.getvalue())
            self.assertTrue(elf_path.exists())
            tbl = unpack_table(elf_path.read_bytes(), tbl_off)
            self.assertEqual(tbl["crc32"], tbl["calc_crc"])

    def test_budget_respects_64b_window_cache_line_alignment(self) -> None:
        # 512 B window with 64 B cache line:
        # Each 65 B request with req_align=32 MUST round up to 64 B -> 128 B + 32 B = 160 B.
        # - 3 items = 480 B <= 512 B -> PASS
        # - 4 items = 640 B >  512 B -> FAIL (whereas 32 B align would falsely compute 4*128=512!)
        def make_64b_spec(num_items: int) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x10000000, "size": 4096},
                "onchip_windows": [
                    {
                        "name": "CACHE64_RAM",
                        "cpu_base": 0x50000000,
                        "dma_base": 0x50000000,
                        "size": 512,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 64,
                    }
                ],
                "manual_heap_windows": [],
                "board_budgets": [
                    {
                        "board": "cache64-board",
                        "budgets": [
                            {
                                "owner": f"dev{i}",
                                "master_id": 0,
                                "bytes": 65,
                                "align_bytes": 32,
                                "purpose": "64B cache-line isolated buffer",
                            }
                            for i in range(num_items)
                        ],
                    }
                ],
            }

        elf_pass, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        derived, _crc, _ = patcher.patch_elf_bytes(elf_pass, make_64b_spec(3))
        self.assertEqual(len(derived), 1)
        self.assertEqual(derived[0].cache_line_bytes, 64)

        elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_fail, make_64b_spec(4))
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("eff_align=64 B", str(ctx.exception))

    def test_large_chip_adaptive_capacity_16_onchip_heaps(self) -> None:
        """Large multi-domain chip with capacity=20 and 16 on-chip RAM banks (A0_RAM..A15_RAM)."""
        num_banks = 16
        capacity = 20
        windows = [
            {
                "name": f"A{i}_RAM",
                "cpu_base": 0x40000000 + i * 0x10000,
                "dma_base": 0x50000000 + i * 0x10000,
                "size": 16384,
                "master_mask": 1 << (i % 16),
                "access": 3,
                "cache_line_bytes": 32,
            }
            for i in range(num_banks)
        ]
        budgets = [
            {
                "owner": f"dma_dev{i}",
                "master_id": i % 16,
                "bytes": 4096,
                "align_bytes": 32,
                "purpose": f"bank {i} DMA ring",
            }
            for i in range(num_banks)
        ]
        spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x20000000, "size": 65536},
            "onchip_windows": windows,
            "manual_heap_windows": [],
            "board_budgets": [{"board": "mega-soc-board", "budgets": budgets}],
        }

        for elf_class in (patcher.ELFCLASS32, patcher.ELFCLASS64):
            with self.subTest(elf_class=elf_class):
                elf, tbl_off = build_synthetic_elf(
                    elf_class,
                    extra_sections=[
                        # Occupy first 2 KB of A7_RAM to verify per-bank deduction
                        (".a7_static", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x40070000, 2048),
                    ],
                    capacity=capacity,
                )
                derived, crc32, _ = patcher.patch_elf_bytes(elf, spec)
                self.assertEqual(len(derived), num_banks)
                self.assertEqual(
                    [h.name for h in derived],
                    [f"A{i}_RAM" for i in range(num_banks)],
                )
                self.assertEqual(derived[7].cpu_base, 0x40070800)
                self.assertEqual(derived[7].dma_base, 0x50070800)
                self.assertEqual(derived[7].size, 16384 - 2048)

                tbl = unpack_table(elf, tbl_off)
                self.assertEqual(tbl["magic"], patcher.OS_ONCHIP_HEAP_TABLE_MAGIC)
                self.assertEqual(tbl["version"], 3)
                self.assertEqual(tbl["capacity"], capacity)
                self.assertEqual(tbl["count"], num_banks)
                self.assertEqual(tbl["reserved"], 0)
                self.assertEqual(tbl["crc32"], crc32)
                self.assertEqual(tbl["crc32"], tbl["calc_crc"])
                for idx in range(num_banks):
                    expected_base = (0x40070800 if idx == 7 else 0x40000000 + idx * 0x10000)
                    self.assertEqual(tbl["entries"][idx]["cpu_base"], expected_base)
                for idx in range(num_banks, capacity):
                    self.assertEqual(tbl["entries"][idx]["raw"], b"\x00" * 40)

    def test_v3_capacity_overflow_and_header_validation(self) -> None:
        spec = make_h723_spec()

        # capacity=1 cannot fit 2 derived heaps (D2_SRAM + D3_SRAM4)
        elf_small, _ = build_synthetic_elf(
            patcher.ELFCLASS32, extra_sections=[], capacity=1
        )
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_small, spec)
        self.assertIn("exceeding ELF table capacity (1)", str(ctx.exception))

        # capacity=0 header rejected
        elf_zero_cap, _ = build_synthetic_elf(
            patcher.ELFCLASS32, extra_sections=[], capacity=0
        )
        with self.assertRaises(patcher.PatchError) as ctx2:
            patcher.patch_elf_bytes(elf_zero_cap, spec)
        self.assertIn("invalid header capacity=0", str(ctx2.exception))

        # non-zero reserved field rejected
        elf_bad_rsv, _ = build_synthetic_elf(
            patcher.ELFCLASS32, extra_sections=[], capacity=4, initial_reserved=1
        )
        with self.assertRaises(patcher.PatchError) as ctx3:
            patcher.patch_elf_bytes(elf_bad_rsv, spec)
        self.assertIn("non-zero header reserved", str(ctx3.exception))

        # old v1 and v2 versions rejected
        for old_ver in (1, 2):
            elf_old, _ = build_synthetic_elf(
                patcher.ELFCLASS32, extra_sections=[], capacity=4, initial_version=old_ver
            )
            with self.assertRaises(patcher.PatchError) as ctx4:
                patcher.patch_elf_bytes(elf_old, spec)
            self.assertIn("Refusing to patch", str(ctx4.exception))

    def test_long_window_names_over_64_chars_never_truncated(self) -> None:
        long_name = "SUPER_LONG_VENDOR_ONCHIP_DOMAIN_SRAM_BANK_WITHOUT_ANY_32B_NAME_CAP_0123456789"
        self.assertGreater(len(long_name), 64)
        spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x10000000, "size": 65536},
            "onchip_windows": [
                {
                    "name": long_name,
                    "cpu_base": 0x30000000,
                    "dma_base": 0x30000000,
                    "size": 32768,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 32,
                }
            ],
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        # Split the long-named window in the middle to verify both base and _1 fragment names
        elf, tbl_off = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[
                (".mid_hole", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30002000, 8192),
            ],
            capacity=4,
        )
        derived, crc32, _ = patcher.patch_elf_bytes(elf, spec)
        self.assertEqual([h.name for h in derived], [long_name, f"{long_name}_1"])
        summary = patcher.format_summary(derived, crc32)
        self.assertIn(long_name, summary)
        self.assertIn(f"{long_name}_1", summary)

        tbl = unpack_table(elf, tbl_off)
        self.assertEqual(tbl["version"], 3)
        self.assertEqual(tbl["count"], 2)
        self.assertEqual(tbl["crc32"], tbl["calc_crc"])
        self.assertEqual((tbl["entries"][0]["cpu_base"], tbl["entries"][0]["size"]), (0x30000000, 8192))
        self.assertEqual((tbl["entries"][1]["cpu_base"], tbl["entries"][1]["size"]), (0x30004000, 16384))

    def test_capacity_exceeding_256_succeeds_cleanly(self) -> None:
        capacity = 300
        num_banks = 260
        windows = [
            {
                "name": f"MANY_DOMAIN_BANK_{i:03d}",
                "cpu_base": 0x40000000 + i * 0x1000,
                "dma_base": 0x40000000 + i * 0x1000,
                "size": 4096,
                "master_mask": 0x01,
                "access": 3,
                "cache_line_bytes": 32,
            }
            for i in range(num_banks)
        ]
        spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x20000000, "size": 65536},
            "onchip_windows": windows,
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        for elf_class in (patcher.ELFCLASS32, patcher.ELFCLASS64):
            with self.subTest(elf_class=elf_class):
                elf, tbl_off = build_synthetic_elf(
                    elf_class,
                    extra_sections=[],
                    capacity=capacity,
                )
                derived, crc32, _ = patcher.patch_elf_bytes(elf, spec)
                self.assertEqual(len(derived), num_banks)
                self.assertEqual(derived[-1].name, "MANY_DOMAIN_BANK_259")
                tbl = unpack_table(elf, tbl_off)
                self.assertEqual(tbl["version"], 3)
                self.assertEqual(tbl["capacity"], capacity)
                self.assertEqual(tbl["count"], num_banks)
                self.assertEqual(tbl["crc32"], crc32)
                self.assertEqual(tbl["crc32"], tbl["calc_crc"])
                self.assertEqual(tbl["entries"][259]["cpu_base"], 0x40000000 + 259 * 0x1000)
                self.assertEqual(tbl["entries"][299]["raw"], b"\x00" * 40)


if __name__ == "__main__":
    unittest.main()
