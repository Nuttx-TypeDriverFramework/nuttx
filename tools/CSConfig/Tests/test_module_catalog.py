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
from module_catalog import Catalog, scan_modules


def dependency(target, package, version="1.0.0"):
    return {"target": target, "package": package, "version": version}


class ModuleCatalogChecks(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.extra = Path(scratch.name)
        modules = NUTTX.parent / "modules"
        self.board = modules / "ICS/boards/ics-stm32h723zg"
        self.soc = modules / "ST/soc/stm32/h7"
        self.driver = modules / "Winbond/devices/w25qxx"
        self.phy = modules / "Motorcomm/devices/yt8512h"
        self.feature = self.extra / "software/any/vendor/crypto"
        self.roots = [self.board, self.soc, self.driver, self.phy, self.extra / "software"]
        self.feature.mkdir(parents=True)
        self.feature_data = {"formatVersion": 1, "target": "Feature::Crypto", "kind": "SERVICE",
                             "version": "1.2.0", "sdkAbi": 1, "sourceDir": ".",
                             "nativeTarget": "Feature::NativeCrypto", "depends": []}
        self.write(self.feature, self.feature_data)

    @staticmethod
    def write(root, data):
        (root / "module.json").write_text(json.dumps(data), encoding="utf-8")

    def catalog(self, roots=None):
        manifests = [m.manifest for m in scan_modules(self.roots if roots is None else roots)]
        return Catalog(NUTTX, manifests)

    def test_independent_directories_and_only_selected_dependencies(self):
        catalog = self.catalog()
        board, modules = catalog.resolve("ics-stm32h723zg:nsh")
        self.assertEqual(board.key, "NuttxModule::IcsH723Board:nsh")
        self.assertEqual([m.kind for m in modules], ["SOC", "DRIVER", "DRIVER", "BOARD"])
        self.assertEqual(catalog.resolve("sim:nsh")[1], [])
        self.assertEqual([m.kind for m in catalog.resolve(board.key, ["Feature::Crypto"])[1]],
                         ["SOC", "DRIVER", "DRIVER", "BOARD", "SERVICE"])
        relocated = self.extra / "relocated-board"
        shutil.copytree(self.board, relocated)
        other = self.catalog([relocated, self.soc, self.driver, self.phy])
        self.assertEqual(other.resolve(board.key)[0].module.root, relocated.resolve())

    def test_registration_conflict_and_isolation(self):
        # Overlapping paths identify one physical manifest.
        self.assertEqual(len(scan_modules([self.feature, self.extra / "software"])), 1)
        copied = self.extra / "copy"
        shutil.copytree(self.board, copied)
        a = self.catalog([self.board])
        b = self.catalog([copied, self.soc, self.driver, self.phy])
        with self.assertRaisesRegex(ValueError, "already exists"):
            self.catalog([self.board, copied])
        with self.assertRaisesRegex(ValueError, "No matching dependency.*Stm32H7Soc"):
            a.resolve("NuttxModule::IcsH723Board:nsh")
        self.assertEqual(b.resolve("NuttxModule::IcsH723Board:nsh")[0].module.root, copied.resolve())
        self.assertEqual(a.modules[0].root, self.board.resolve())

    def test_equal_board_directory_names_are_only_display_aliases(self):
        other = self.extra / "other-vendor" / self.board.name
        shutil.copytree(self.board, other)
        data = json.loads((other / "module.json").read_text())
        self.write(other, dict(data, target="Other::Board", nativeTarget="Other::NativeBoard"))
        catalog = self.catalog([self.board, self.soc, self.driver, self.phy, other])
        with self.assertRaisesRegex(ValueError, "Ambiguous board"):
            catalog.resolve("ics-stm32h723zg:nsh")
        self.assertEqual(catalog.resolve("Other::Board:nsh")[0].module.root, other.resolve())
        self.assertEqual(catalog.resolve("NuttxModule::IcsH723Board:nsh")[0].module.root, self.board.resolve())
    def test_cycle_missing_version_and_package(self):
        other = self.extra / "software/helper"
        other.mkdir()
        data = dict(self.feature_data, target="Feature::Helper", nativeTarget="Feature::NativeHelper",
                    depends=[dependency("Feature::Crypto", "Crypto")])
        self.write(other, data)
        for dep, error in [(dependency("Feature::Helper", "Helper"), "dependency cycle"),
                           (dependency("Feature::Absent", "Missing"), "No matching dependency"),
                           (dependency("NuttxModule::Stm32H7Soc", "Stm32H7Soc", "3.0.0"), "No compatible"),
                           (dependency("NuttxModule::Stm32H7Soc", "OtherPackage"), "exports")]:
            with self.subTest(dep=dep):
                self.write(self.feature, dict(self.feature_data, depends=[dep]))
                with self.assertRaisesRegex(ValueError, error):
                    self.catalog().resolve("sim:nsh", ["Feature::Crypto"])


if __name__ == "__main__":
    unittest.main()
