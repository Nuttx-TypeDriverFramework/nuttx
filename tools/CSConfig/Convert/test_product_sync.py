"""Exercise a product reimport in a disposable upstream checkout."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


CONVERTER = Path(__file__).with_name("convert.py")
SCOPE = {"version": 1, "exclude_paths": ["nuttx/chips/h7/**"],
         "exclude_symbols": {"nuttx/Kconfig": ["CHIP_H7"]}}
ROOT = '''choice
 prompt "Chip"
 default CHIP_KEEP
config CHIP_KEEP
 bool "Other chip"
endchoice
config SHARED
 bool "Original option"
source "old/Kconfig"
'''
UPDATED = '''choice
 prompt "Chip"
 default CHIP_H7 if CHIP_H7
 default CHIP_KEEP
config CHIP_KEEP
 bool "Other chip"
config CHIP_H7
 bool "H7 core"
 select H7_FEATURE
endchoice
if CHIP_H7
source "chips/h7/Kconfig"
endif
config BOARD_REINTRODUCED
 bool "New H7 board"
 depends on H7_FEATURE
config SHARED
 bool "Updated option"
 select H7_FEATURE
config MENTIONS_H7_IN_HELP
 bool "Keep unrelated module"
 help
   STM32H7 in prose is intentionally preserved.
source "new/Kconfig"
'''


class ProductSyncChecks(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.tool = self.root / "nuttx/tools/CSConfig/Convert"
        self.write("nuttx/tools/CSConfig/Convert/product-scope.json", json.dumps(SCOPE))
        self.write("nuttx/Kconfig", ROOT)
        self.write("nuttx/old/Kconfig", 'config OLD\n bool "Old"\n')
        self.write("apps/hello/Kconfig", 'config HELLO\n bool "Hello"\n')
        self.manual = self.write("apps/native/CSConfig.cs",
            'namespace Native;\ninternal static class Settings\n{\n'
            '    internal static void Define(CSConfig.Runtime.IMenu menu) { }\n}\n')

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def run_sync(self, *args, success=True):
        result = subprocess.run([sys.executable, "-B", str(CONVERTER), "--root", str(self.root),
                                 "--sync-upstream", *args], capture_output=True, text=True)
        if success:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0)
        return result.stdout + result.stderr

    def snapshot(self):
        return {p.relative_to(self.root): hashlib.sha256(p.read_bytes()).hexdigest()
                for p in self.root.rglob("*") if p.is_file()}

    def test_upstream_merge_projection_and_idempotence(self):
        manual = self.manual.read_bytes()
        self.run_sync()
        self.run_sync("--check")
        self.write("nuttx/Kconfig", UPDATED)
        (self.root / "nuttx/old/Kconfig").unlink()
        self.write("nuttx/new/Kconfig", 'config NEW\n bool "New"\n')
        self.write("nuttx/chips/h7/Kconfig", 'config H7_FEATURE\n bool "H7 feature"\n')
        originals = {p:p.read_bytes() for p in self.root.rglob("Kconfig")}
        before = self.snapshot()
        plan = self.run_sync("--dry-run")
        for item in ("EXCLUDE nuttx/chips/h7/Kconfig", "PROJECT nuttx/Kconfig",
                     "REMOVE nuttx/old/CSConfig.cs", "CREATE nuttx/new/CSConfig.cs"):
            self.assertIn(item, plan)
        self.run_sync("--check", success=False)
        self.assertEqual(before, self.snapshot())
        self.run_sync()
        self.run_sync("--check")
        self.assertFalse((self.root / "nuttx/old/CSConfig.cs").exists())
        self.assertFalse((self.root / "nuttx/chips/h7/CSConfig.cs").exists())
        physical = (self.root / "nuttx/CSConfig.cs").read_text()
        self.assertIn("Updated option", physical)
        self.assertIn("STM32H7 in prose", physical)
        self.assertIn("Include<global::Nuttx.ConfigDescriptions.Nuttx.New.NewMenu>()", physical)
        self.assertFalse((self.tool / "Symbols.g.cs").exists())
        build_dir = self.root / "build" / "obj"
        generate = [sys.executable, "-B", str(CONVERTER), "--root", str(self.root),
                    "--index-only", "--build-dir", str(build_dir)]
        subprocess.run(generate, capture_output=True, check=True)
        subprocess.run([*generate, "--check"], capture_output=True, check=True)
        self.assertFalse((self.tool / "Symbols.g.cs").exists())
        full = physical + (build_dir / "Symbols.g.cs").read_text() + (build_dir / "SidecarIndex.g.cs").read_text()
        for excluded in ('"CHIP_H7"', "H7Feature", "BoardReintroduced", "Old.OldMenu", "chips/h7/"):
            self.assertNotIn(excluded, full)
        self.assertNotIn("nuttx/old/CSConfig.cs", json.loads((self.tool/"SidecarSourceMap.json").read_text()))
        self.assertEqual(manual, self.manual.read_bytes())
        self.assertEqual(originals, {p:p.read_bytes() for p in self.root.rglob("Kconfig")})
        done = self.snapshot()
        self.run_sync()
        self.assertEqual(done, self.snapshot())

    def test_build_catalog_tracks_local_declarations_without_updating_source_index(self):
        self.run_sync()
        module = self.root / "apps/hello/CSConfig.cs"
        module.write_text(module.read_text().replace('"HELLO"', '"NEW_LOCAL_NAME"'))
        source_snapshot = self.snapshot()
        with tempfile.TemporaryDirectory() as output:
            command = [sys.executable, "-B", str(CONVERTER), "--root", str(self.root),
                       "--index-only", "--build-dir", output]
            subprocess.run(command, capture_output=True, check=True)
            symbols = Path(output) / "Symbols.g.cs"
            self.assertIn('Symbol<bool> NewLocalName', symbols.read_text())
            self.assertNotIn('new("HELLO")', symbols.read_text())
            modified = symbols.stat().st_mtime_ns
            subprocess.run(command, capture_output=True, check=True)
            self.assertEqual(modified, symbols.stat().st_mtime_ns)
            self.assertIn('key is not ("apps/hello/CSConfig.cs")', (Path(output) / "SidecarIndex.g.cs").read_text())
        self.assertEqual(source_snapshot, self.snapshot())

    def test_preserve_changed_module_and_report_conflicts_before_writing(self):
        self.run_sync()
        native = self.root / "nuttx/old/CSConfig.cs"
        native.write_text(native.read_text().replace('"Old"', '"Local edit"'))
        self.run_sync()  # A C#-only edit stays local; its last import baseline is retained.
        self.write("nuttx/old/Kconfig", 'config OLD\n bool "Upstream edit"\n')
        self.write("nuttx/new/Kconfig", 'config ADDED\n bool\n')
        before = self.snapshot()
        self.assertIn("both the upstream source and the C# module", self.run_sync(success=False))
        self.assertEqual(before, self.snapshot())
        (self.root / "nuttx/old/Kconfig").unlink()
        before = self.snapshot()
        self.assertIn("upstream removed or excluded", self.run_sync(success=False))
        self.assertEqual(before, self.snapshot())

    def test_ambiguous_new_condition_requires_a_scoped_decision(self):
        self.run_sync()
        self.write("nuttx/Kconfig", ROOT + 'config UNKNOWN_BOARD\n bool "New"\n depends on CHIP_H7 || CHIP_KEEP\n')
        before = self.snapshot()
        self.assertIn("product scope needs review for compound expression", self.run_sync(success=False))
        self.assertEqual(before, self.snapshot())

    def test_pure_disjunction_of_excluded_symbols_is_disabled(self):
        scope = {"version": 1, "exclude_paths": ["nuttx/chips/h7/**"],
                 "exclude_symbols": {"nuttx/Kconfig": ["CHIP_H7", "CHIP_F7"]}}
        self.write("nuttx/tools/CSConfig/Convert/product-scope.json", json.dumps(scope))
        self.write("nuttx/Kconfig", ROOT +
                   'config CHIP_H7\n bool "H7"\nconfig CHIP_F7\n bool "F7"\n'
                   'if CHIP_H7 || CHIP_F7\nconfig BOTH_CHIPS_ONLY\n bool "Drop me"\nendif\n'
                   'config BOARD_MULTI\n bool "Drop board"\n depends on (CHIP_H7 || CHIP_F7)\n')
        self.run_sync()
        cs = (self.root / "nuttx/CSConfig.cs").read_text()
        self.assertNotIn("BOTH_CHIPS_ONLY", cs)
        self.assertNotIn("BOARD_MULTI", cs)
        self.run_sync("--check")

    def test_reopened_symbols_and_conditional_visibility(self):
        self.write("nuttx/Kconfig", ROOT + 'if CHIP_H7\nconfig SHARED_VALUE\n int "H7 only"\nendif\n'
                   'config SHARED_VALUE\n int "Keep other declaration"\n'
                   'menu "Conditional menu"\n visible if CHIP_H7\nconfig VISIBLE_TEST\n bool "Keep definition"\nendmenu\n')
        self.run_sync()
        cs = (self.root / "nuttx/CSConfig.cs").read_text()
        self.assertNotIn("H7 only", cs)
        self.assertIn("Keep other declaration", cs)
        self.assertIn("Keep definition", cs)
        self.assertIn("VisibleWhen(static () => false)", cs)

    def test_menu_names_are_unique_across_adjacent_fragments(self):
        self.write("nuttx/radio/Kconfig", 'menu "SPI Mode"\nendmenu\n')
        self.write("nuttx/radio/Kconfig.spi", 'menu "Mode"\nendmenu\n')
        self.run_sync()
        base = (self.root / "nuttx/radio/CSConfig.cs").read_text()
        spi = (self.root / "nuttx/radio/CSConfig.spi.cs").read_text()
        self.assertIn("class RadioSpiModeMenu : Menu", base)
        self.assertIn("class RadioSpiModeMenu2 : Menu", spi)
        self.run_sync("--check")

    def test_independent_native_collision_is_preserved(self):
        self.run_sync()
        self.write("apps/native/Kconfig", 'config ADOPT_ME\n bool "Upstream"\n')
        before = self.snapshot()
        self.assertIn("independently authored C# module", self.run_sync(success=False))
        self.assertEqual(before, self.snapshot())


if __name__ == "__main__":
    unittest.main()

