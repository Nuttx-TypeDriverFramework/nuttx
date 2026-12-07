"""Run with python -B test_module_catalog.py; configure and compiler are not required."""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1]
NUTTX = TOOLS.parents[1]
sys.path.insert(0, str(TOOLS / "ProjectInit"))
from module_catalog import Catalog, read_metadata, scan_modules


class ModuleCatalogChecks(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.extra = Path(scratch.name)
        modules = NUTTX.parent / "modules"
        self.board = modules / "ICS/boards/ics-stm32h723zg"
        self.board_h743 = modules / "ICS/boards/ics-stm32h743xi"
        self.soc = modules / "ST/soc/stm32/h7"
        self.driver = modules / "Winbond/devices/w25qxx"
        self.phy = modules / "Motorcomm/devices/yt8512h"
        self.touch = modules / "FocalTech/devices/ft5446u"
        self.touch_gt = modules / "Goodix/devices/gt9xx"
        self.feature_pkg = self.extra / "software/FeaturePkg"
        self.feature = self.feature_pkg / "crypto"
        self.roots = [
            self.board,
            self.board_h743,
            self.soc,
            self.driver,
            self.phy,
            self.touch,
            self.touch_gt,
            self.extra / "software",
        ]
        self.feature.mkdir(parents=True)
        (self.feature / "CMakeLists.txt").write_text("# test service\n", encoding="utf-8")
        (self.feature_pkg / "csconfig-package.json").write_text(
            json.dumps({"id": "Feature", "kind": "modules", "version": "1.2.0", "modules": ["crypto"]}) + "\n",
            encoding="utf-8",
        )
        self.feature_data = {"id": "Feature.crypto", "kind": "service"}
        self.write(self.feature, self.feature_data)

    @staticmethod
    def write(root, data):
        (root / "module.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

    def catalog(self, roots=None):
        manifests = [m.manifest for m in scan_modules(self.roots if roots is None else roots)]
        return Catalog(NUTTX, manifests)

    def test_independent_directories_and_only_selected_dependencies(self):
        catalog = self.catalog()
        board, modules = catalog.resolve("ics-stm32h723zg:nsh")
        self.assertEqual(board.key, "ICS.stm32h723zg:nsh")
        self.assertEqual([m.id for m in modules], ["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h", "ICS.stm32h723zg"])
        self.assertEqual([m.kind for m in modules], ["soc", "driver", "driver", "board"])
        self.assertEqual([m.cmake_target for m in modules], ["arch", "Winbond::w25qxx", "Motorcomm::yt8512h", "board"])
        # Driver host directories are resolved by convention with zero .csproj files
        self.assertFalse((self.driver / "host/WinbondW25qxxHost.csproj").exists())
        self.assertFalse((self.phy / "host/MotorcommYt8512hHost.csproj").exists())
        self.assertEqual(modules[1].paths.host_dir, (self.driver / "host").resolve())
        self.assertEqual(modules[2].paths.host_dir, (self.phy / "host").resolve())
        self.assertEqual(modules[1].paths.native_dir, self.driver.resolve())
        self.assertEqual(modules[2].paths.native_dir, self.phy.resolve())
        self.assertIsNone(modules[3].paths.native_dir)
        # SoC owns the shared flash.ld by default; boards omit flash.ld unless overriding.
        self.assertEqual(modules[0].paths.linker_script, (self.soc / "native/scripts/flash.ld").resolve())
        self.assertIsNone(modules[3].paths.linker_script)

        self.assertEqual(catalog.resolve("stm32h723zg:nsh")[0].key, "ICS.stm32h723zg:nsh")
        self.assertEqual(catalog.resolve("sim:nsh")[1], [])
        self.assertEqual(
            [m.kind for m in catalog.resolve(board.key, ["Feature.crypto"])[1]],
            ["soc", "driver", "driver", "board", "service"],
        )

        relocated = self.extra / "relocated-board"
        shutil.copytree(self.board, relocated)
        override_ld = relocated / "native/scripts/flash.ld"
        override_ld.parent.mkdir(parents=True, exist_ok=True)
        override_ld.write_text("/* board override */\n", encoding="utf-8")
        other = self.catalog([relocated, self.soc, self.driver, self.phy])
        relocated_board, _ = other.resolve(board.key)
        self.assertEqual(relocated_board.module.root, relocated.resolve())
        self.assertEqual(relocated_board.module.paths.linker_script, override_ld.resolve())

    def test_registration_conflict_and_isolation(self):
        # Overlapping paths identify one physical manifest.
        self.assertEqual(len(scan_modules([self.feature, self.extra / "software"])), 1)
        copied = self.extra / "copy"
        shutil.copytree(self.board, copied)
        a = self.catalog([self.board])
        b = self.catalog([copied, self.soc, self.driver, self.phy])
        with self.assertRaisesRegex(ValueError, "already exists"):
            self.catalog([self.board, copied])
        with self.assertRaisesRegex(ValueError, "No matching dependency.*ST\\.stm32h7"):
            a.resolve("ICS.stm32h723zg:nsh")
        self.assertEqual(b.resolve("ICS.stm32h723zg:nsh")[0].module.root, copied.resolve())
        self.assertEqual(a.modules[0].root, self.board.resolve())

    def test_equal_board_directory_names_are_only_display_aliases(self):
        other = self.extra / "other-vendor" / self.board.name
        shutil.copytree(self.board, other)
        data = json.loads((other / "module.json").read_text(encoding="utf-8"))
        self.write(other, dict(data, id="Other.stm32h723zg"))
        catalog = self.catalog([self.board, self.soc, self.driver, self.phy, other])
        with self.assertRaisesRegex(ValueError, "Ambiguous board"):
            catalog.resolve("ics-stm32h723zg:nsh")
        with self.assertRaisesRegex(ValueError, "Ambiguous board"):
            catalog.resolve("stm32h723zg:nsh")
        self.assertEqual(catalog.resolve("Other.stm32h723zg:nsh")[0].module.root, other.resolve())
        self.assertEqual(catalog.resolve("ICS.stm32h723zg:nsh")[0].module.root, self.board.resolve())

    def test_cycle_missing_and_minimum_version(self):
        other = self.feature_pkg / "helper"
        other.mkdir(parents=True)
        (other / "CMakeLists.txt").write_text("# helper\n", encoding="utf-8")
        self.write(other, {"id": "Feature.helper", "kind": "service", "depends": ["Feature.crypto"]})
        for dep, error in [
            ("Feature.helper", "dependency cycle"),
            ("Feature.absent", "No matching dependency"),
            ("ST.stm32h7 >=3.0.0", "No compatible"),
        ]:
            with self.subTest(dep=dep):
                self.write(self.feature, dict(self.feature_data, depends=[dep]))
                with self.assertRaisesRegex(ValueError, error):
                    self.catalog().resolve("sim:nsh", ["Feature.crypto"])
        # Satisfied minimum version succeeds
        self.write(self.feature, dict(self.feature_data, depends=["ST.stm32h7 >=1.0.0"]))
        _, mods = self.catalog().resolve("sim:nsh", ["Feature.crypto"])
        self.assertEqual([m.id for m in mods], ["ST.stm32h7", "Feature.crypto"])

        # SemVer prerelease 1.0.0-alpha.1 must NOT satisfy >=1.0.0, but satisfies >=1.0.0-alpha.1
        pre_pkg = self.extra / "software/PrePkg"
        pre_mod = pre_pkg / "pre"
        pre_mod.mkdir(parents=True)
        (pre_mod / "CMakeLists.txt").write_text("# pre\n", encoding="utf-8")
        (pre_pkg / "csconfig-package.json").write_text(
            json.dumps({"id": "Pre", "kind": "modules", "version": "1.0.0-alpha.1", "modules": ["pre"]}) + "\n",
            encoding="utf-8",
        )
        self.write(pre_mod, {"id": "Pre.pre", "kind": "service"})
        self.write(self.feature, dict(self.feature_data, depends=["Pre.pre >=1.0.0"]))
        with self.assertRaisesRegex(ValueError, "No compatible"):
            self.catalog().resolve("sim:nsh", ["Feature.crypto"])
        self.write(self.feature, dict(self.feature_data, depends=["Pre.pre >=1.0.0-alpha.1"]))
        _, pre_mods = self.catalog().resolve("sim:nsh", ["Feature.crypto"])
        self.assertEqual([m.id for m in pre_mods], ["Pre.pre", "Feature.crypto"])

    def test_focaltech_ft5446u_driver_module_discovery(self):
        pkg_root = self.touch.parents[1]
        discovered = scan_modules([pkg_root])
        self.assertEqual([m.id for m in discovered], ["FocalTech.ft5446u"])
        ft = discovered[0]
        self.assertEqual(ft.kind, "driver")
        self.assertEqual(ft.version, "1.0.0")
        self.assertEqual(ft.cmake_target, "FocalTech::ft5446u")
        self.assertEqual(ft.paths.host_dir, (self.touch / "host").resolve())
        self.assertEqual(ft.paths.native_dir, self.touch.resolve())
        self.assertEqual(ft.paths.include_dir, (self.touch / "native/include").resolve())
        self.assertEqual(ft.paths.csconfig, (self.touch / "CSConfig.cs").resolve())
        self.assertFalse(any(self.touch.rglob("*.csproj")))

        catalog = self.catalog()
        _, mods = catalog.resolve("sim:nsh", ["FocalTech.ft5446u"])
        self.assertEqual([m.id for m in mods], ["FocalTech.ft5446u"])
        self.assertEqual([m.cmake_target for m in mods], ["FocalTech::ft5446u"])

    def test_goodix_gt9xx_driver_module_discovery(self):
        pkg_root = self.touch_gt.parents[1]
        discovered = scan_modules([pkg_root])
        self.assertEqual([m.id for m in discovered], ["Goodix.gt9xx"])
        gt = discovered[0]
        self.assertEqual(gt.kind, "driver")
        self.assertEqual(gt.version, "1.0.0")
        self.assertEqual(gt.cmake_target, "Goodix::gt9xx")
        self.assertEqual(gt.paths.host_dir, (self.touch_gt / "host").resolve())
        self.assertEqual(gt.paths.native_dir, self.touch_gt.resolve())
        self.assertEqual(gt.paths.include_dir, (self.touch_gt / "native/include").resolve())
        self.assertEqual(gt.paths.csconfig, (self.touch_gt / "CSConfig.cs").resolve())
        self.assertFalse(any(self.touch_gt.rglob("*.csproj")))

        catalog = self.catalog()
        _, mods = catalog.resolve("sim:nsh", ["Goodix.gt9xx"])
        self.assertEqual([m.id for m in mods], ["Goodix.gt9xx"])
        self.assertEqual([m.cmake_target for m in mods], ["Goodix::gt9xx"])

        h743_board, h743_mods = catalog.resolve("ics-stm32h743xi:nsh")
        self.assertEqual(h743_board.key, "ICS.stm32h743xi:nsh")
        self.assertEqual([m.id for m in h743_mods], ["ST.stm32h7", "Goodix.gt9xx", "ICS.stm32h743xi"])
        self.assertEqual([m.cmake_target for m in h743_mods], ["arch", "Goodix::gt9xx", "board"])

    def test_rejects_legacy_fields_in_module_json(self):
        for bad_name, bad_payload in [
            ("formatVersion", {"formatVersion": 2, "id": "Feature.crypto", "kind": "service"}),
            ("version", {"id": "Feature.crypto", "kind": "service", "version": "1.0.0"}),
            ("legacy-v1", {"formatVersion": 1, "target": "Feature::Crypto", "kind": "SERVICE", "version": "1.0.0", "sdkAbi": 1}),
            ("uppercase-kind", {"id": "Feature.crypto", "kind": "SERVICE"}),
            ("requires", {"id": "Feature.crypto", "kind": "service", "requires": {}}),
            ("hostProject", {"id": "Feature.crypto", "kind": "service", "hostProject": "host/Foo.csproj"}),
        ]:
            with self.subTest(case=bad_name):
                self.write(self.feature, bad_payload)
                with self.assertRaises(ValueError):
                    read_metadata(self.feature / "module.json")


if __name__ == "__main__":
    unittest.main()
