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

    def test_window_pinned_strict_source_window_no_spill_d2_sram3_into_d2_sram12(self) -> None:
        """Window-pinned D2_SRAM3 slices must NEVER spill into D2_SRAM12 even with identical master_mask."""
        def make_h743_like_spec(sram3_slices: list[int]) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x24000000, "size": 512 * 1024},
                "onchip_windows": [
                    {
                        "name": "AXI_SRAM",
                        "cpu_base": 0x24000000,
                        "dma_base": 0x24000000,
                        "size": 512 * 1024,
                        "master_mask": 0x000003EC,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                    {
                        "name": "D2_SRAM12",
                        "cpu_base": 0x30000000,
                        "dma_base": 0x30000000,
                        "size": 256 * 1024,
                        "master_mask": 0x000003AC,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                    {
                        "name": "D2_SRAM3",
                        "cpu_base": 0x30040000,
                        "dma_base": 0x30040000,
                        "size": 32 * 1024,
                        "master_mask": 0x000003AC,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                ],
                "manual_heap_windows": [],
                "board_budgets": [
                    {
                        "board": "h743-window-pin-test",
                        "budgets": [
                            {
                                "owner": f"dev{i}",
                                "window": "D2_SRAM3",
                                "bytes": sz,
                                "align_bytes": 32,
                                "purpose": f"slice_{i}",
                            }
                            for i, sz in enumerate(sram3_slices)
                        ],
                    }
                ],
            }

        elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        derived, _crc, _ = patcher.patch_elf_bytes(elf_ok, make_h743_like_spec([20 * 1024]))
        self.assertEqual([(h.name, h.source_window) for h in derived], [("D2_SRAM12", "D2_SRAM12"), ("D2_SRAM3", "D2_SRAM3")])

        # Two 20 KB slices = 40 KB > 32 KB D2_SRAM3 -> must FAIL even though D2_SRAM12 has 256 KB free
        elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_fail, make_h743_like_spec([20 * 1024, 20 * 1024]))
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("D2_SRAM3", str(ctx.exception))
        self.assertNotIn("D2_SRAM12", str(ctx.exception))

    def test_window_pinned_split_segments_share_source_window(self) -> None:
        """Split fragments D2_SRAM (8KB) and D2_SRAM_1 (16KB) both satisfy window='D2_SRAM'."""
        def make_split_window_spec(slices: list[int]) -> dict:
            spec = make_h723_spec()
            spec["board_budgets"] = [
                {
                    "board": "ics-stm32h723zg",
                    "budgets": [
                        {
                            "owner": f"dma_dev{i}",
                            "window": "D2_SRAM",
                            "bytes": sz,
                            "align_bytes": 32,
                            "purpose": f"ring_{i}",
                        }
                        for i, sz in enumerate(slices)
                    ],
                }
            ]
            return spec

        # Middle 8 KB occupied in 32 KB D2_SRAM -> D2_SRAM (8KB) + D2_SRAM_1 (16KB)
        mid_hole = [(".mid_d2_hole", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30002000, 8192)]

        elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=mid_hole)
        derived, _crc, _ = patcher.patch_elf_bytes(elf_ok, make_split_window_spec([12288, 6144]))
        self.assertEqual([(h.name, h.source_window) for h in derived[:2]], [("D2_SRAM", "D2_SRAM"), ("D2_SRAM_1", "D2_SRAM")])

        # Adding a third 4096 B slice cannot fit in either fragment (16384-12320=4064 < 4128; 8192-6176=2016 < 4128)
        elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=mid_hole)
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_fail, make_split_window_spec([12288, 6144, 4096]))
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("D2_SRAM_1", str(ctx.exception))

    def test_window_pinned_krn_heap_range_uses_net_shf_alloc_free_span(self) -> None:
        """Window='AXI_SRAM' checks net post-link krn_heap_range free span against SHF_ALLOC only."""
        def make_axi_spec(slices: list[int]) -> dict:
            spec = make_h723_spec()
            spec["board_budgets"] = [
                {
                    "board": "ics-stm32h723zg",
                    "budgets": [
                        {
                            "owner": f"uart{i}",
                            "window": "AXI_SRAM",
                            "bytes": sz,
                            "align_bytes": 32,
                            "purpose": "rx_ring",
                        }
                        for i, sz in enumerate(slices)
                    ],
                }
            ]
            return spec

        # Occupy 304 KB of 320 KB AXI_SRAM -> exactly 16 KB (16384 B) free in krn_heap_range
        axi_sections = [
            (".data", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 16 * 1024),
            (".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24004000, 288 * 1024),
        ]

        # 8 KB + 4 KB = 12288 + 64 = 12352 B <= 16384 B -> PASS
        elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=axi_sections)
        patcher.patch_elf_bytes(elf_ok, make_axi_spec([8192, 4096]))

        # 8 KB + 4 KB + 6 KB = 18432 + 96 > 16384 B -> FAIL
        elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=axi_sections)
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_fail, make_axi_spec([8192, 4096, 6144]))
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("kernel heap window 'AXI_SRAM'", str(ctx.exception))
        self.assertIn("uart2", str(ctx.exception))

    def test_window_pinned_packed_before_master_id_regardless_of_json_order(self) -> None:
        """Window-pinned slices must always be packed BEFORE master_id entries."""
        spec_ok = make_h723_spec()
        # D3_SRAM4 is 16 KB: put master_id entries FIRST in JSON, window entry LAST.
        # 4 KB (window) + 2 KB (platform) + 8 KB (adc3) = 14 KB + 96 B <= 16 KB -> PASS
        spec_ok["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "platform", "master_id": 4, "bytes": 2048, "align_bytes": 32, "purpose": "bounce"},
                    {"owner": "adc3_stream", "master_id": 4, "bytes": 8192, "align_bytes": 32, "purpose": "ring"},
                    {"owner": "lpuart1", "window": "D3_SRAM4", "bytes": 4096, "align_bytes": 32, "purpose": "rx_ring"},
                ],
            }
        ]
        elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        patcher.patch_elf_bytes(elf_ok, spec_ok)

        # Oversubscribe D3_SRAM4: master_id=4 (10 KB) is listed BEFORE window='D3_SRAM4' (10 KB).
        # Because window packs FIRST, window succeeds and master_id ('adc3_stream') must be the failing entry!
        spec_fail = make_h723_spec()
        spec_fail["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "adc3_stream", "master_id": 4, "bytes": 10240, "align_bytes": 32, "purpose": "ring"},
                    {"owner": "lpuart1", "window": "D3_SRAM4", "bytes": 10240, "align_bytes": 32, "purpose": "rx_ring"},
                ],
            }
        ]
        elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_fail, spec_fail)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("adc3_stream", str(ctx.exception))
        self.assertIn("master_id=4", str(ctx.exception))

    def test_window_pinned_manual_heap_fails_closed_and_malformed_entries_rejected(self) -> None:
        """Window-pinned entry targeting manual_heap_windows fails closed; malformed entries rejected."""
        spec_manual = make_h723_spec(manual_heap_windows=["D3_SRAM4"])
        spec_manual["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "lpuart1", "window": "D3_SRAM4", "bytes": 1024, "align_bytes": 32, "purpose": "rx_ring"},
                ],
            }
        ]
        elf_manual, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf_manual, spec_manual)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("D3_SRAM4", str(ctx.exception))

        # Dual key (both window and master_id) rejected
        spec_both = make_h723_spec()
        spec_both["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad", "window": "D2_SRAM", "master_id": 8, "bytes": 1024, "align_bytes": 32},
                ],
            }
        ]
        elf_both, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx2:
            patcher.patch_elf_bytes(elf_both, spec_both)
        self.assertIn("exactly one of 'window', 'tier', or 'master_id'", str(ctx2.exception))

        # Missing both keys rejected
        spec_neither = make_h723_spec()
        spec_neither["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad", "bytes": 1024, "align_bytes": 32},
                ],
            }
        ]
        elf_neither, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx3:
            patcher.patch_elf_bytes(elf_neither, spec_neither)
        self.assertIn("exactly one of 'window', 'tier', or 'master_id'", str(ctx3.exception))

        # Non-power-of-two align_bytes rejected
        spec_align = make_h723_spec()
        spec_align["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad", "window": "D2_SRAM", "bytes": 1024, "align_bytes": 48},
                ],
            }
        ]
        elf_align, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx4:
            patcher.patch_elf_bytes(elf_align, spec_align)
        self.assertIn("invalid align_bytes 48", str(ctx4.exception))

        # Negative bytes rejected for both window-pinned and master-routed entries
        spec_neg_win = make_h723_spec()
        spec_neg_win["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad_win", "window": "D2_SRAM", "bytes": -64, "align_bytes": 32},
                ],
            }
        ]
        elf_neg_win, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx5:
            patcher.patch_elf_bytes(elf_neg_win, spec_neg_win)
        self.assertIn("negative bytes -64", str(ctx5.exception))

        spec_neg_master = make_h723_spec()
        spec_neg_master["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad_master", "master_id": 8, "bytes": -1024, "align_bytes": 32},
                ],
            }
        ]
        elf_neg_master, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx6:
            patcher.patch_elf_bytes(elf_neg_master, spec_neg_master)
        self.assertIn("negative bytes -1024", str(ctx6.exception))

    def test_manual_heap_windows_on_krn_heap_range_cannot_bypass_d2_budget(self) -> None:
        """Listing AXI_SRAM (krn_heap_range) in manual_heap_windows must NOT mask D2_SRAM budget failures."""
        spec = make_h723_spec(manual_heap_windows=["AXI_SRAM"])
        # Occupy 16 KB of 32 KB D2_SRAM -> only 16 KB left, eth0 (master_id=8) needs 18816 + 32 B
        elf, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[
                (".d2_static", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x30000000, 16384),
            ],
        )
        with self.assertRaises(patcher.PatchError) as ctx:
            patcher.patch_elf_bytes(elf, spec)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
        self.assertIn("eth0", str(ctx.exception))

    def test_zero_bytes_rejected_and_fields_validated_unconditionally(self) -> None:
        """bytes == 0 must fail closed in both Phase 1 (window) and Phase 2 (master_id),
        and window/master_id/align_bytes must be validated unconditionally."""
        # Phase 1: bytes == 0 rejected
        spec_zero_win = make_h723_spec()
        spec_zero_win["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "z_win", "window": "D2_SRAM", "bytes": 0, "align_bytes": 32},
                ],
            }
        ]
        elf, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx1:
            patcher.patch_elf_bytes(elf, spec_zero_win)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx1.exception))
        self.assertIn("zero bytes", str(ctx1.exception))

        # Phase 2: bytes == 0 rejected
        spec_zero_master = make_h723_spec()
        spec_zero_master["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "z_master", "master_id": 8, "bytes": 0, "align_bytes": 32},
                ],
            }
        ]
        elf2, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx2:
            patcher.patch_elf_bytes(elf2, spec_zero_master)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx2.exception))
        self.assertIn("zero bytes", str(ctx2.exception))

        # Invalid master_id (64 / -1) rejected even when bytes == 0
        for bad_mid in (-1, 64):
            spec_bad_mid = make_h723_spec()
            spec_bad_mid["board_budgets"] = [
                {
                    "board": "ics-stm32h723zg",
                    "budgets": [
                        {"owner": "bad_mid", "master_id": bad_mid, "bytes": 0, "align_bytes": 32},
                    ],
                }
            ]
            elf_mid, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
            with self.assertRaises(patcher.PatchError) as ctx_mid:
                patcher.patch_elf_bytes(elf_mid, spec_bad_mid)
            self.assertIn(f"invalid master_id {bad_mid}", str(ctx_mid.exception))

        # Empty window name rejected even when bytes == 0
        spec_empty_win = make_h723_spec()
        spec_empty_win["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad_w", "window": "   ", "bytes": 0, "align_bytes": 32},
                ],
            }
        ]
        elf_w, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx_w:
            patcher.patch_elf_bytes(elf_w, spec_empty_win)
        self.assertIn("non-empty string", str(ctx_w.exception))

        # Invalid align_bytes rejected even when bytes == 0
        spec_bad_align = make_h723_spec()
        spec_bad_align["board_budgets"] = [
            {
                "board": "ics-stm32h723zg",
                "budgets": [
                    {"owner": "bad_a", "master_id": 8, "bytes": 0, "align_bytes": 24},
                ],
            }
        ]
        elf_a, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx_a:
            patcher.patch_elf_bytes(elf_a, spec_bad_align)
        self.assertIn("invalid align_bytes 24", str(ctx_a.exception))

    def test_strict_json_type_validation_and_cli_unlink_on_malformed_json(self) -> None:
        """Strict typed parsing rejects null/bool/float/non-string scalars and CLI --unlink-on-error deletes ELF."""
        bad_specs: list[tuple[str, object]] = [
            ("root_null", None),
            ("root_list", [123]),
            ("root_empty_list", []),
            ("version_bool", {**make_h723_spec(), "version": True}),
            ("version_float", {**make_h723_spec(), "version": 1.0}),
            ("krn_null", {**make_h723_spec(), "krn_heap_range": None}),
            ("krn_size_bool", {**make_h723_spec(), "krn_heap_range": {"cpu_base": 0x24000000, "size": True}}),
            ("windows_null", {**make_h723_spec(), "onchip_windows": None}),
            ("budgets_bytes_bool", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": "D2_SRAM", "bytes": True, "align_bytes": 32}]}],
            }),
            ("budgets_bytes_float", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": "D2_SRAM", "bytes": 128.5, "align_bytes": 32}]}],
            }),
            ("budgets_bytes_null", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "master_id": 8, "bytes": None, "align_bytes": 32}]}],
            }),
            ("budgets_master_bool", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "master_id": True, "bytes": 64, "align_bytes": 32}]}],
            }),
            ("budgets_window_int", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": 123, "bytes": 64, "align_bytes": 32}]}],
            }),
            ("budgets_window_null_with_master", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": None, "master_id": 8, "bytes": 64, "align_bytes": 32}]}],
            }),
            ("budgets_align_bool", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": "D2_SRAM", "bytes": 64, "align_bytes": False}]}],
            }),
            ("budgets_purpose_int", {
                **make_h723_spec(),
                "board_budgets": [{"board": "b", "budgets": [{"owner": "o", "window": "D2_SRAM", "bytes": 64, "align_bytes": 32, "purpose": 99}]}],
            }),
        ]
        for label, bad_spec in bad_specs:
            with self.subTest(case=label):
                elf, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                with self.assertRaises(patcher.PatchError):
                    patcher.patch_elf_bytes(elf, bad_spec)  # type: ignore[arg-type]

        # CLI --unlink-on-error must ALWAYS delete the unpatched ELF even on null / [123] / [] / syntax error JSON
        for label, raw_json in [
            ("json_null", "null"),
            ("json_int_array", "[123]"),
            ("json_empty_array", "[]"),
            ("json_bool", "true"),
            ("json_syntax_err", "{bad json"),
        ]:
            with self.subTest(cli_case=label), tempfile.TemporaryDirectory() as td:
                elf_path = Path(td) / "nuttx"
                spec_path = Path(td) / "onchip_heap_spec.json"
                elf, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                elf_path.write_bytes(elf)
                spec_path.write_text(raw_json, encoding="utf-8")

                stdout = io.StringIO()
                stderr = io.StringIO()
                with redirect_stdout(stdout), redirect_stderr(stderr):
                    rc = patcher.main(
                        ["--elf", str(elf_path), "--spec", str(spec_path), "--unlink-on-error"]
                    )
                self.assertNotEqual(rc, 0)
                self.assertFalse(
                    elf_path.exists(),
                    f"--unlink-on-error failed to delete unpatched ELF for {label}: {stderr.getvalue()}",
                )

    def test_manual_heap_windows_whitespace_normalization_and_fail_closed(self) -> None:
        """Whitespace-padded manual_heap_windows matches cleanly; unknown/malformed entries fail closed."""
        # Whitespace-padded " D3_SRAM4 " skips D3_SRAM4 in derive_onchip_heaps and satisfies BDMA manual mask
        spec_ws = make_h723_spec(manual_heap_windows=[" D3_SRAM4 "])
        elf, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        derived, _crc, _ = patcher.patch_elf_bytes(elf, spec_ws)
        self.assertEqual([h.name for h in derived], ["D2_SRAM"])

        # Unknown window name fails closed
        for label, bad_manual in [
            ("unknown_window", ["NO_SUCH_WINDOW"]),
            ("null_list", None),
            ("string_not_list", "D3_SRAM4"),
            ("null_element", [None]),
            ("int_element", [123]),
            ("bool_element", [True]),
            ("whitespace_element", ["   "]),
        ]:
            with self.subTest(case=label):
                spec_bad = make_h723_spec()
                spec_bad["manual_heap_windows"] = bad_manual  # type: ignore[assignment]
                elf_bad, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                with self.assertRaises(patcher.PatchError):
                    patcher.patch_elf_bytes(elf_bad, spec_bad)

    def test_partial_krn_heap_overlap_adjacent_windows_and_derived_tail_fallback(self) -> None:
        """Adjacent windows in shared krn_heap_range cannot over-credit or double-spend,
        and partially overlapping windows try derived tail first before falling back to krn_heap_range."""
        # Case A: Adjacent SRAM_A (128 KB) + SRAM_B (128 KB) inside single 256 KB krn_heap_range
        def make_adjacent_spec(budgets: list[dict]) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x24000000, "size": 256 * 1024},
                "onchip_windows": [
                    {
                        "name": "SRAM_A",
                        "cpu_base": 0x24000000,
                        "dma_base": 0x24000000,
                        "size": 128 * 1024,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                    {
                        "name": "SRAM_B",
                        "cpu_base": 0x24020000,
                        "dma_base": 0x24020000,
                        "size": 128 * 1024,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                ],
                "manual_heap_windows": [],
                "board_budgets": [{"board": "adjacent-krn-board", "budgets": budgets}],
            }

        # 100 KB in SRAM_A + 120 KB in SRAM_B fits their respective 128 KB windows cleanly
        elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        patcher.patch_elf_bytes(
            elf_ok,
            make_adjacent_spec([
                {"owner": "dev_a", "window": "SRAM_A", "bytes": 100 * 1024, "align_bytes": 32},
                {"owner": "dev_b", "window": "SRAM_B", "bytes": 120 * 1024, "align_bytes": 32},
            ]),
        )

        # 100 KB + 32 KB in SRAM_A exceeds 128 KB SRAM_A -> MUST FAIL (cannot spill into SRAM_B!)
        elf_spill, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx_spill:
            patcher.patch_elf_bytes(
                elf_spill,
                make_adjacent_spec([
                    {"owner": "dev_a1", "window": "SRAM_A", "bytes": 100 * 1024, "align_bytes": 32},
                    {"owner": "dev_a2", "window": "SRAM_A", "bytes": 32 * 1024, "align_bytes": 32},
                ]),
            )
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_spill.exception))
        self.assertIn("SRAM_A", str(ctx_spill.exception))
        self.assertIn("dev_a2", str(ctx_spill.exception))

        # Case B: Single MIXED_SRAM (256 KB @ 0x24000000) partially covered by 128 KB krn_heap_range [0x24000000..0x24020000).
        # .bss occupies first 64 KB of krn_heap_range -> 64 KB free in krn_heap_range + 128 KB derived tail [0x24020000..0x24040000).
        # Runtime parity (dma_heap.c:1644-1657): Stage 1 probes derived fixed-range heaps in MIXED_SRAM and is
        # terminal when count > 0 (never falls through to KRN_HEAP when a derived tail covers the window).
        def make_partial_spec(budgets: list[dict]) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x24000000, "size": 128 * 1024},
                "onchip_windows": [
                    {
                        "name": "MIXED_SRAM",
                        "cpu_base": 0x24000000,
                        "dma_base": 0x24000000,
                        "size": 256 * 1024,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                ],
                "manual_heap_windows": [],
                "board_budgets": [{"board": "partial-krn-board", "budgets": budgets}],
            }

        bss_64k = [(".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 64 * 1024)]

        # 100 KB + 24 KB fits inside the 128 KB derived tail [0x24020000..0x24040000) -> PASS
        elf_p_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=bss_64k)
        derived_p, _crc, _ = patcher.patch_elf_bytes(
            elf_p_ok,
            make_partial_spec([
                {"owner": "w1", "window": "MIXED_SRAM", "bytes": 100 * 1024, "align_bytes": 32},
                {"owner": "w3", "window": "MIXED_SRAM", "bytes": 24 * 1024, "align_bytes": 32},
            ]),
        )
        self.assertEqual(len(derived_p), 1)
        self.assertEqual((derived_p[0].cpu_base, derived_p[0].size), (0x24020000, 128 * 1024))

        # 100 KB + 48 KB exhausts the 128 KB derived tail -> MUST FAIL CLOSED (cannot spill into krn_heap_range,
        # matching dma_heap.c Stage 1 terminal OS_NO_MEMORY when fixed-range derived heap exists).
        elf_p_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=bss_64k)
        with self.assertRaises(patcher.PatchError) as ctx_pf:
            patcher.patch_elf_bytes(
                elf_p_fail,
                make_partial_spec([
                    {"owner": "w1", "window": "MIXED_SRAM", "bytes": 100 * 1024, "align_bytes": 32},
                    {"owner": "w2", "window": "MIXED_SRAM", "bytes": 48 * 1024, "align_bytes": 32},
                ]),
            )
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_pf.exception))
        self.assertIn("w2", str(ctx_pf.exception))

        # Verify derived tail consumption in Phase 1 reduces remaining space for Phase 2 master_id!
        # w1 takes 100 KB from 128 KB derived tail (~28 KB left); m1 (master_id=0) needs 40 KB -> MUST FAIL!
        elf_p_mfail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=bss_64k)
        with self.assertRaises(patcher.PatchError) as ctx_pm:
            patcher.patch_elf_bytes(
                elf_p_mfail,
                make_partial_spec([
                    {"owner": "w1", "window": "MIXED_SRAM", "bytes": 100 * 1024, "align_bytes": 32},
                    {"owner": "m1", "master_id": 0, "bytes": 40 * 1024, "align_bytes": 32},
                ]),
            )
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_pm.exception))
        self.assertIn("m1", str(ctx_pm.exception))

        # Case C: Unbounded u64 (>= 2**64), ELF32 address overflow (2**32), and access > 7 fail closed
        # AND delete --elf under --unlink-on-error (no uncaught struct.error bypass).
        with tempfile.TemporaryDirectory() as td:
            for label, bad_spec in [
                ("u64_cpu_base", {
                    "version": 1,
                    "onchip_windows": [{
                        "name": "OVER_U64", "cpu_base": 1 << 64, "dma_base": 0x30000000,
                        "size": 4096, "master_mask": 0x01, "access": 3, "cache_line_bytes": 32,
                    }],
                    "board_budgets": [],
                }),
                ("u64_master_mask", {
                    "version": 1,
                    "onchip_windows": [{
                        "name": "OVER_MASK", "cpu_base": 0x30000000, "dma_base": 0x30000000,
                        "size": 4096, "master_mask": 1 << 64, "access": 3, "cache_line_bytes": 32,
                    }],
                    "board_budgets": [],
                }),
                ("elf32_addr_overflow", {
                    "version": 1,
                    "onchip_windows": [{
                        "name": "OVER_ELF32", "cpu_base": 0xFFFFF000, "dma_base": 0xFFFFF000,
                        "size": 0x2000, "master_mask": 0x01, "access": 3, "cache_line_bytes": 32,
                    }],
                    "board_budgets": [],
                }),
                ("access_gt_7", {
                    "version": 1,
                    "onchip_windows": [{
                        "name": "BAD_ACC", "cpu_base": 0x30000000, "dma_base": 0x30000000,
                        "size": 4096, "master_mask": 0x01, "access": 8, "cache_line_bytes": 32,
                    }],
                    "board_budgets": [],
                }),
            ]:
                elf_p = Path(td) / f"{label}.elf"
                spec_p = Path(td) / f"{label}.json"
                elf_raw, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                elf_p.write_bytes(elf_raw)
                spec_p.write_text(json.dumps(bad_spec), encoding="utf-8")
                rc = patcher.main(["--elf", str(elf_p), "--spec", str(spec_p), "--unlink-on-error"])
                self.assertEqual(rc, 1, f"{label} must fail with rc=1")
                self.assertFalse(elf_p.exists(), f"{label} must unlink --elf under --unlink-on-error")

    def test_cacheless_pointer_width_alignment_floor_elf32_vs_elf64(self) -> None:
        """Cacheless chips use ptr_align (4 B on ELF32, 8 B on ELF64) matching NuttXPlatform.cs and dma_heap.c."""
        # Segment inward trimming on cacheless window (cache_line_bytes=0) with 1 B static section at start:
        # ELF32 aligns base to 0x30000004 (4 B); ELF64 aligns base to 0x30000008 (8 B).
        spec_trim = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x20000000, "size": 4096},
            "onchip_windows": [
                {
                    "name": "NOCACHE_RAM",
                    "cpu_base": 0x30000000,
                    "dma_base": 0x30000000,
                    "size": 1024,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 0,
                }
            ],
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        one_byte_sec = [(".tiny", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x30000000, 1)]
        elf32_t, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=one_byte_sec)
        d32, _c32, _ = patcher.patch_elf_bytes(elf32_t, spec_trim)
        self.assertEqual((d32[0].cpu_base, d32[0].size), (0x30000004, 1020))

        elf64_t, _ = build_synthetic_elf(patcher.ELFCLASS64, extra_sections=one_byte_sec)
        d64, _c64, _ = patcher.patch_elf_bytes(elf64_t, spec_trim)
        self.assertEqual((d64[0].cpu_base, d64[0].size), (0x30000008, 1016))

        # Budget packing on 528 B cacheless window with 12 x (bytes=12, align_bytes=4):
        # - ELF32 (ptr_align=4): cost = 12 + 32 = 44 B -> 12 * 44 = 528 B <= 528 B -> PASS
        # - ELF64 (ptr_align=8): cost = 16 + 32 = 48 B -> 12 * 48 = 576 B >  528 B -> FAIL with eff_align=8 B
        spec_pack = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x20000000, "size": 4096},
            "onchip_windows": [
                {
                    "name": "NOCACHE_PACK",
                    "cpu_base": 0x30000000,
                    "dma_base": 0x30000000,
                    "size": 528,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 0,
                }
            ],
            "manual_heap_windows": [],
            "board_budgets": [
                {
                    "board": "cacheless-board",
                    "budgets": [
                        {
                            "owner": f"dev{i}",
                            "window": "NOCACHE_PACK",
                            "bytes": 12,
                            "align_bytes": 4,
                            "purpose": "small_buf",
                        }
                        for i in range(12)
                    ],
                }
            ],
        }
        elf32_p, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        patcher.patch_elf_bytes(elf32_p, spec_pack)

        elf64_p, _ = build_synthetic_elf(patcher.ELFCLASS64, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx64:
            patcher.patch_elf_bytes(elf64_p, spec_pack)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx64.exception))
        self.assertIn("eff_align=8 B", str(ctx64.exception))

    def test_tier_onchip_fast_routing_exclusivity_and_shared_krn_accounting(self) -> None:
        """D5: 'tier': 'onchip_fast' allocates strictly from krn_free_intervals, never touches derived tails,
        shares krn_free_intervals with Stage 2 'window', and enforces strict 3-way routing exclusivity."""
        # Case A: Partial krn_heap_range (128 KB) on 256 KB MIXED_SRAM -> 128 KB derived tail.
        # .bss occupies 112 KB of krn_heap_range -> 16 KB free in krn_heap_range, 128 KB in derived tail.
        def make_mixed_spec(total_win: int, krn_size: int, budgets: list[dict]) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x24000000, "size": krn_size},
                "onchip_windows": [
                    {
                        "name": "MIXED_SRAM",
                        "cpu_base": 0x24000000,
                        "dma_base": 0x24000000,
                        "size": total_win,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 32,
                    },
                ],
                "manual_heap_windows": [],
                "board_budgets": [{"board": "tier-board", "budgets": budgets}],
            }

        # False-green prevention: 64 KB tier='onchip_fast' MUST FAIL (only 16 KB free in krn_heap_range)
        elf_fg, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[(".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 112 * 1024)],
        )
        with self.assertRaises(patcher.PatchError) as ctx_fg:
            patcher.patch_elf_bytes(
                elf_fg,
                make_mixed_spec(
                    256 * 1024,
                    128 * 1024,
                    [{"owner": "u0", "tier": "onchip_fast", "bytes": 64 * 1024, "align_bytes": 32}],
                ),
            )
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_fg.exception))
        self.assertIn("onchip_fast", str(ctx_fg.exception))

        # False-red prevention: 100 KB free in krn_heap_range + 4 KB derived tail -> 32 KB tier='onchip_fast' PASSES
        elf_fr, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[(".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 28 * 1024)],
        )
        derived_fr, _crc, _ = patcher.patch_elf_bytes(
            elf_fr,
            make_mixed_spec(
                132 * 1024,
                128 * 1024,
                [{"owner": "u0", "tier": "onchip_fast", "bytes": 32 * 1024, "align_bytes": 32}],
            ),
        )
        self.assertEqual(len(derived_fr), 1)
        self.assertEqual(derived_fr[0].size, 4 * 1024)

        # Shared krn_free_intervals: Stage 2 'window' + 'tier': 'onchip_fast' cannot double-spend AXI_SRAM!
        # Occupy 288 KB of 320 KB AXI_SRAM -> 32 KB free. 20 KB window='AXI_SRAM' + 20 KB tier='onchip_fast' -> FAIL.
        spec_shared = make_h723_spec()
        spec_shared["board_budgets"] = [
            {
                "board": "shared-krn",
                "budgets": [
                    {"owner": "t0", "tier": "onchip_fast", "bytes": 20 * 1024, "align_bytes": 32},
                    {"owner": "w0", "window": "AXI_SRAM", "bytes": 20 * 1024, "align_bytes": 32},
                ],
            }
        ]
        elf_sh, _ = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[(".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 288 * 1024)],
        )
        with self.assertRaises(patcher.PatchError) as ctx_sh:
            patcher.patch_elf_bytes(elf_sh, spec_shared)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_sh.exception))
        self.assertIn("t0", str(ctx_sh.exception))

        # Most-constrained-first: 2 adjacent 128 KB windows in 256 KB krn_heap_range.
        # Even if 'tier' (120 KB) appears BEFORE 'window': 'SRAM_A' (100 KB) in JSON,
        # packing 'window' first avoids false-red fragmentation and succeeds!
        spec_order = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x24000000, "size": 256 * 1024},
            "onchip_windows": [
                {
                    "name": "SRAM_A", "cpu_base": 0x24000000, "dma_base": 0x24000000,
                    "size": 128 * 1024, "master_mask": 0x01, "access": 3, "cache_line_bytes": 32,
                },
                {
                    "name": "SRAM_B", "cpu_base": 0x24020000, "dma_base": 0x24020000,
                    "size": 128 * 1024, "master_mask": 0x01, "access": 3, "cache_line_bytes": 32,
                },
            ],
            "manual_heap_windows": [],
            "board_budgets": [
                {
                    "board": "order-board",
                    "budgets": [
                        {"owner": "t_first", "tier": "onchip_fast", "bytes": 120 * 1024, "align_bytes": 32},
                        {"owner": "w_second", "window": "SRAM_A", "bytes": 100 * 1024, "align_bytes": 32},
                    ],
                }
            ],
        }
        elf_ord, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        patcher.patch_elf_bytes(elf_ord, spec_order)

        # Empty krn_heap_range (size=0) with tier='onchip_fast' fails closed with OSCFG_MEMORY_BUDGET
        spec_no_krn = make_mixed_spec(
            64 * 1024,
            0,
            [{"owner": "u0", "tier": "onchip_fast", "bytes": 512, "align_bytes": 32}],
        )
        elf_nkrn, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
        with self.assertRaises(patcher.PatchError) as ctx_nkrn:
            patcher.patch_elf_bytes(elf_nkrn, spec_no_krn)
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_nkrn.exception))
        self.assertIn("onchip_fast", str(ctx_nkrn.exception))

        # 3-way mutual exclusivity, unknown tier, and invalid tier bytes/align
        for label, bad_budget, expected_substr in [
            ("window_and_tier", {"owner": "b", "window": "AXI_SRAM", "tier": "onchip_fast", "bytes": 64, "align_bytes": 32}, "exactly one"),
            ("tier_and_master", {"owner": "b", "tier": "onchip_fast", "master_id": 8, "bytes": 64, "align_bytes": 32}, "exactly one"),
            ("all_three", {"owner": "b", "window": "AXI_SRAM", "tier": "onchip_fast", "master_id": 8, "bytes": 64, "align_bytes": 32}, "exactly one"),
            ("unknown_tier", {"owner": "b", "tier": "onchip_slow", "bytes": 64, "align_bytes": 32}, "unsupported tier"),
            ("uppercase_tier", {"owner": "b", "tier": "ONCHIP_FAST", "bytes": 64, "align_bytes": 32}, "unsupported tier"),
            ("tier_non_str", {"owner": "b", "tier": 123, "bytes": 64, "align_bytes": 32}, "must be a string"),
            ("tier_zero_bytes", {"owner": "b", "tier": "onchip_fast", "bytes": 0, "align_bytes": 32}, "zero bytes"),
            ("tier_bad_align", {"owner": "b", "tier": "onchip_fast", "bytes": 64, "align_bytes": 48}, "invalid align_bytes 48"),
        ]:
            with self.subTest(case=label):
                spec_b = make_h723_spec()
                spec_b["board_budgets"] = [{"board": "b", "budgets": [bad_budget]}]
                elf_b, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                with self.assertRaises(patcher.PatchError) as ctx_b:
                    patcher.patch_elf_bytes(elf_b, spec_b)
                self.assertIn(expected_substr, str(ctx_b.exception))

    def test_c0_del_control_chars_and_u16_cache_line_fail_closed_with_unlink(self) -> None:
        """D6: _require_str rejects C0 (<0x20 incl. \\v/\\f/\\t/\\n/\\0) and DEL (0x7F) before .strip(),
        and cache_line_bytes > 65535 fails closed (deleting --elf under --unlink-on-error)."""
        bad_cases: list[tuple[str, dict]] = []

        # manual_heap_windows C0/DEL
        for tag, bad_val in [("vtab_ff", "\vD3_SRAM4\f"), ("vtab_lead", "\vD2_SRAM"), ("del", "D2_SRAM\x7f")]:
            s = make_h723_spec(manual_heap_windows=[bad_val])
            bad_cases.append((f"manual_{tag}", s))

        # window name in onchip_windows
        for tag, bad_val in [("vtab_ff", "\vD2_SRAM\f"), ("del", "D2\x7fSRAM"), ("nul", "D2\x00SRAM")]:
            s = make_h723_spec()
            s["onchip_windows"][4]["name"] = bad_val
            bad_cases.append((f"onchip_name_{tag}", s))

        # budget window, owner, tier, purpose, board
        for field, val in [
            ("window", "\vD2_SRAM\f"),
            ("window", "D2_SRAM\x7f"),
            ("owner", "\veth0"),
            ("owner", "eth0\x7f"),
            ("tier", "\vonchip_fast\f"),
            ("tier", "onchip_fast\x7f"),
            ("purpose", "ring\x7f"),
            ("purpose", "\v"),
        ]:
            s = make_h723_spec()
            entry: dict[str, object] = {"owner": "dev0", "bytes": 64, "align_bytes": 32}
            if field == "tier":
                entry["tier"] = val
            elif field == "window":
                entry["window"] = val
            else:
                entry["window"] = "D2_SRAM"
                entry[field] = val
            s["board_budgets"] = [{"board": "test-board", "budgets": [entry]}]
            bad_cases.append((f"budget_{field}_{repr(val)}", s))

        # cache_line_bytes > 65535 (uint16_t max)
        s_cl = make_h723_spec()
        s_cl["onchip_windows"][4]["cache_line_bytes"] = 131072
        bad_cases.append(("cache_line_131072", s_cl))

        with tempfile.TemporaryDirectory() as td:
            for idx, (label, bad_spec) in enumerate(bad_cases):
                with self.subTest(case=label):
                    elf_p = Path(td) / f"bad_{idx}.elf"
                    spec_p = Path(td) / f"bad_{idx}.json"
                    elf_raw, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                    elf_p.write_bytes(elf_raw)
                    spec_p.write_text(json.dumps(bad_spec), encoding="utf-8")

                    stdout = io.StringIO()
                    stderr = io.StringIO()
                    with redirect_stdout(stdout), redirect_stderr(stderr):
                        rc = patcher.main(
                            ["--elf", str(elf_p), "--spec", str(spec_p), "--unlink-on-error"]
                        )
                    self.assertEqual(rc, 1, f"{label} must fail with rc=1")
                    self.assertFalse(
                        elf_p.exists(),
                        f"{label} must delete --elf under --unlink-on-error (stderr={stderr.getvalue()})",
                    )

    def test_heterogeneous_mixed_cache_line_windows_krn_uses_max_rw_cache_line(self) -> None:
        """D7: Cacheless KRN_RAM (cache_line_bytes=0) + cached RW D2_SRAM (cache_line_bytes=32)
        must charge krn_free_intervals using max_rw_cache_line=32 (64 B per 12 B slice, NOT 44 B)."""
        def make_hetero_spec(routing_key: str, routing_val: str, count: int) -> dict:
            return {
                "version": 1,
                "krn_heap_range": {"cpu_base": 0x24000000, "size": 512},
                "onchip_windows": [
                    {
                        "name": "KRN_RAM",
                        "cpu_base": 0x24000000,
                        "dma_base": 0x24000000,
                        "size": 512,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 0,  # cacheless KRN_RAM
                    },
                    {
                        "name": "D2_SRAM",
                        "cpu_base": 0x30000000,
                        "dma_base": 0x30000000,
                        "size": 4096,
                        "master_mask": 0x01,
                        "access": 3,
                        "cache_line_bytes": 32,  # cached RW window -> max_rw_cache_line = 32
                    },
                ],
                "manual_heap_windows": [],
                "board_budgets": [
                    {
                        "board": "hetero-cache-board",
                        "budgets": [
                            {
                                "owner": f"dev{i}",
                                routing_key: routing_val,
                                "bytes": 12,
                                "align_bytes": 4,
                                "purpose": "tiny_slice",
                            }
                            for i in range(count)
                        ],
                    }
                ],
            }

        # With max_rw_cache_line=32: each 12 B slice costs align_up(12, 32) + 32 = 64 B.
        # 512 B KRN_RAM fits 8 slices (8 * 64 = 512 B -> PASS), NOT 9 slices (9 * 64 = 576 B -> FAIL;
        # whereas broken cache_line=0 would charge 44 B -> 9 * 44 = 396 B <= 512 B false-green!).
        for routing_key, routing_val in [("tier", "onchip_fast"), ("window", "KRN_RAM")]:
            with self.subTest(routing=(routing_key, routing_val)):
                elf_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                patcher.patch_elf_bytes(elf_ok, make_hetero_spec(routing_key, routing_val, 8))

                elf_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                with self.assertRaises(patcher.PatchError) as ctx:
                    patcher.patch_elf_bytes(elf_fail, make_hetero_spec(routing_key, routing_val, 9))
                self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx.exception))
                self.assertIn("eff_align=32 B", str(ctx.exception))
                self.assertIn("need 64 B", str(ctx.exception))

        # Also verify krn_initial_free_intervals inward alignment uses max_rw_cache_line=32:
        # 1 B static section at 0x24000000 aligns start up to 0x24000020 -> 480 B left -> 7*64=448 PASS, 8*64=512 FAIL.
        one_byte_krn = [(".tiny_krn", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 1)]
        elf_inw_ok, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=one_byte_krn)
        patcher.patch_elf_bytes(elf_inw_ok, make_hetero_spec("tier", "onchip_fast", 7))
        elf_inw_fail, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=one_byte_krn)
        with self.assertRaises(patcher.PatchError) as ctx_inw:
            patcher.patch_elf_bytes(elf_inw_fail, make_hetero_spec("tier", "onchip_fast", 8))
        self.assertIn("OSCFG_MEMORY_BUDGET", str(ctx_inw.exception))

    def test_real_emitted_onchip_heap_spec_integration(self) -> None:
        """If build/csconfig/generated/typed/onchip_heap_spec.json exists, verify patch_onchip_heaps.py end-to-end."""
        repo_root = Path(__file__).resolve().parents[4]
        spec_path = repo_root / "build" / "csconfig" / "generated" / "typed" / "onchip_heap_spec.json"
        if not spec_path.is_file():
            self.skipTest(f"Real emitted spec not present at {spec_path}")
        spec = json.loads(spec_path.read_text(encoding="utf-8"))
        elf_ok, tbl_off = build_synthetic_elf(
            patcher.ELFCLASS32,
            extra_sections=[
                (".text", SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, 0x08000000, 0x30000),
                (".data", SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, 0x24000000, 0x2000),
                (".bss", SHT_NOBITS, SHF_ALLOC | SHF_WRITE, 0x24002000, 0x10000),
            ],
        )
        derived, crc32, _ = patcher.patch_elf_bytes(elf_ok, spec)
        self.assertGreaterEqual(len(derived), 1)
        tbl = unpack_table(elf_ok, tbl_off)
        self.assertEqual(tbl["crc32"], crc32)
        self.assertEqual(tbl["crc32"], tbl["calc_crc"])

    def test_overlapping_onchip_windows_rejected_direct_and_cli_unlink(self) -> None:
        """Defect 4: _parse_onchip_windows rejects overlapping CPU spans (matching BoardPlatform & dma_topology.c)."""
        overlapping_specs = [
            (
                "partial_overlap",
                {
                    "version": 1,
                    "krn_heap_range": {"cpu_base": 0x24000000, "size": 65536},
                    "onchip_windows": [
                        {
                            "name": "SRAM_A",
                            "cpu_base": 0x30000000,
                            "dma_base": 0x30000000,
                            "size": 32768,
                            "master_mask": 0x01,
                            "access": 3,
                            "cache_line_bytes": 32,
                        },
                        {
                            "name": "SRAM_B",
                            "cpu_base": 0x30004000,
                            "dma_base": 0x30004000,
                            "size": 32768,
                            "master_mask": 0x02,
                            "access": 3,
                            "cache_line_bytes": 32,
                        },
                    ],
                    "manual_heap_windows": [],
                    "board_budgets": [],
                },
            ),
            (
                "identical_base_overlap",
                {
                    "version": 1,
                    "krn_heap_range": {"cpu_base": 0x24000000, "size": 65536},
                    "onchip_windows": [
                        {
                            "name": "WIN_1",
                            "cpu_base": 0x38000000,
                            "dma_base": 0x38000000,
                            "size": 8192,
                            "master_mask": 0x01,
                            "access": 3,
                            "cache_line_bytes": 32,
                        },
                        {
                            "name": "WIN_2",
                            "cpu_base": 0x38000000,
                            "dma_base": 0x38000000,
                            "size": 4096,
                            "master_mask": 0x02,
                            "access": 3,
                            "cache_line_bytes": 32,
                        },
                    ],
                    "manual_heap_windows": [],
                    "board_budgets": [],
                },
            ),
        ]

        with tempfile.TemporaryDirectory() as td:
            for label, bad_spec in overlapping_specs:
                with self.subTest(case=label):
                    with self.assertRaises(patcher.PatchError) as ctx_d:
                        patcher.derive_onchip_heaps([], bad_spec)
                    self.assertIn("overlaps", str(ctx_d.exception))

                    with self.assertRaises(patcher.PatchError) as ctx_v:
                        patcher.verify_post_link_budgets([], bad_spec)
                    self.assertIn("overlaps", str(ctx_v.exception))

                    elf_p = Path(td) / f"{label}.elf"
                    spec_p = Path(td) / f"{label}.json"
                    elf_raw, _ = build_synthetic_elf(patcher.ELFCLASS32, extra_sections=[])
                    elf_p.write_bytes(elf_raw)
                    spec_p.write_text(json.dumps(bad_spec), encoding="utf-8")

                    stdout = io.StringIO()
                    stderr = io.StringIO()
                    with redirect_stdout(stdout), redirect_stderr(stderr):
                        rc = patcher.main(
                            ["--elf", str(elf_p), "--spec", str(spec_p), "--unlink-on-error"]
                        )
                    self.assertEqual(rc, 1, f"{label} must fail with rc=1")
                    self.assertIn("overlaps", stderr.getvalue())
                    self.assertFalse(elf_p.exists(), f"{label} must unlink --elf on error")

        # Adjacent non-overlapping windows must remain valid
        adj_spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x24000000, "size": 65536},
            "onchip_windows": [
                {
                    "name": "ADJ_0",
                    "cpu_base": 0x30000000,
                    "dma_base": 0x30000000,
                    "size": 16384,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 32,
                },
                {
                    "name": "ADJ_1",
                    "cpu_base": 0x30004000,
                    "dma_base": 0x30004000,
                    "size": 16384,
                    "master_mask": 0x02,
                    "access": 3,
                    "cache_line_bytes": 32,
                },
            ],
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        derived_adj = patcher.derive_onchip_heaps([], adj_spec)
        self.assertEqual([h.name for h in derived_adj], ["ADJ_0", "ADJ_1"])

    def test_cpu_base_zero_window_advances_past_null_and_pack_defensive_parity(self) -> None:
        """Defect 4: derive_onchip_heaps never emits cpu_base == 0, and pack_onchip_heap_table
        enforces dma_topology.c:1371-1390 parity (cpu_base != 0, size >= 512, master_mask != 0, no overlap)."""
        zero_base_spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x24000000, "size": 65536},
            "onchip_windows": [
                {
                    "name": "ZERO_RAM",
                    "cpu_base": 0,
                    "dma_base": 0x10000000,
                    "size": 4096,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 32,
                }
            ],
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        derived = patcher.derive_onchip_heaps([], zero_base_spec, ptr_align=4)
        self.assertEqual(len(derived), 1)
        self.assertEqual(derived[0].cpu_base, 32)
        self.assertEqual(derived[0].dma_base, 0x10000020)
        self.assertEqual(derived[0].size, 4096 - 32)
        payload, _crc = patcher.pack_onchip_heap_table(derived, capacity=4)
        self.assertEqual(len(payload), patcher.table_size_for_capacity(4))

        # Tiny window [0..512) with 32B align -> [32..512) = 480 B < 512 B -> skipped cleanly
        tiny_zero_spec = {
            "version": 1,
            "krn_heap_range": {"cpu_base": 0x24000000, "size": 65536},
            "onchip_windows": [
                {
                    "name": "TINY_ZERO",
                    "cpu_base": 0,
                    "dma_base": 0,
                    "size": 512,
                    "master_mask": 0x01,
                    "access": 3,
                    "cache_line_bytes": 32,
                }
            ],
            "manual_heap_windows": [],
            "board_budgets": [],
        }
        self.assertEqual(patcher.derive_onchip_heaps([], tiny_zero_spec, ptr_align=4), [])

        # pack_onchip_heap_table defensive rejection of cpu_base == 0, size < MIN, master_mask == 0, overlap
        for label, bad_heaps, expected_substr in [
            (
                "cpu_base_zero",
                [patcher.DerivedOnChipHeap("Z", 0, 0x10000000, 4096, 0x01)],
                "cpu_base",
            ),
            (
                "size_below_min",
                [patcher.DerivedOnChipHeap("TINY", 0x30000000, 0x30000000, 256, 0x01)],
                "invalid size",
            ),
            (
                "zero_master_mask",
                [patcher.DerivedOnChipHeap("NOMASK", 0x30000000, 0x30000000, 4096, 0)],
                "master_mask",
            ),
            (
                "overlapping_heaps",
                [
                    patcher.DerivedOnChipHeap("H0", 0x30000000, 0x30000000, 8192, 0x01),
                    patcher.DerivedOnChipHeap("H1", 0x30001000, 0x30001000, 8192, 0x02),
                ],
                "overlaps",
            ),
        ]:
            with self.subTest(case=label):
                with self.assertRaises(patcher.PatchError) as ctx_p:
                    patcher.pack_onchip_heap_table(bad_heaps, capacity=4)
                self.assertIn(expected_substr, str(ctx_p.exception))

    def test_standalone_verify_post_link_budgets_rejects_missing_or_invalid_spec_version(self) -> None:
        """Defect 4: standalone verify_post_link_budgets must enforce _require_spec_version."""
        base_windows = make_h723_spec()["onchip_windows"]
        for label, bad_spec, expected_substr in [
            ("missing_version", {"onchip_windows": base_windows, "board_budgets": []}, "spec.version is required"),
            ("wrong_version_2", {"version": 2, "onchip_windows": base_windows, "board_budgets": []}, "Unsupported onchip_heap_spec.json version 2"),
            ("wrong_version_0", {"version": 0, "onchip_windows": base_windows, "board_budgets": []}, "Unsupported onchip_heap_spec.json version 0"),
            ("non_int_version", {"version": "1", "onchip_windows": base_windows, "board_budgets": []}, "spec.version must be an integer"),
        ]:
            with self.subTest(case=label):
                with self.assertRaises(patcher.PatchError) as ctx_v:
                    patcher.verify_post_link_budgets([], bad_spec)
                self.assertIn(expected_substr, str(ctx_v.exception))


if __name__ == "__main__":
    unittest.main()
