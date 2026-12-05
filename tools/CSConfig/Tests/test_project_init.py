"""Exercise formal registration, portable project pins, prompting and feature resolution."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

NUTTX = Path(__file__).resolve().parents[3]
SDK = NUTTX.parent
CLI = NUTTX / "tools/CSConfig/ProjectInit/project.py"
MANIFEST = "csconfig-package.json"


class ProjectInitTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name).resolve()
        self.env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(self.work / "registry"))
        self.options = ["--apps", "NuttX-Apps", "--board", "ics-stm32h723zg", "--config", "nsh"]
        self.board = SDK / "modules/ICS"
        self.soc = SDK / "modules/ST"
        self.driver = SDK / "modules/Winbond"
        self.phy = SDK / "modules/Motorcomm"

    def cli(self, *args, ok=True, answers=None):
        result = subprocess.run([sys.executable, "-B", str(CLI), *map(str, args)], env=self.env,
                                capture_output=True, text=True, input=answers)
        self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def package(self, folder, source, **fields):
        folder.mkdir()
        data = json.loads((source / MANIFEST).read_bytes())
        (folder / MANIFEST).write_text(json.dumps(dict(data, **fields)))
        return folder

    def test_registration_and_cross_kernel_resolution(self):
        self.cli("register", NUTTX, SDK / "apps", self.board)
        product = self.work / "my project"
        self.assertIn("Stm32H7Soc", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.assertFalse(product.exists())
        self.cli("register", self.soc)
        self.assertIn("skip", self.cli("register", self.soc))
        self.assertIn("WinbondW25qxx", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.cli("register", self.driver)
        self.assertIn("MotorcommYt8512h", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.cli("register", self.phy)
        second = self.package(self.work / "other-kernel", NUTTX, id="Other-Kernel")
        (second / "CSConfig.cs").touch()
        self.cli("register", second)
        for kernel in ("NuttX-ICS", "Other-Kernel"):
            project = product / kernel
            self.cli("init", project, "--kernel", kernel, *self.options)
            selection = json.loads((project / "csconfig-project.json").read_bytes())
            self.assertEqual(selection["board"], {"module": "ICS", "name": "ics-stm32h723zg", "config": "nsh"})
            self.assertEqual(selection["kernel"], {"id": kernel, "version": "1.0.0"})
            self.assertEqual([m["id"] for m in selection["modules"]], ["ST", "Winbond", "Motorcomm", "ICS"])
            output = project / "build/csconfig-inputs.json"
            self.cli("resolve", project, "--output", output)
            inputs = json.loads(output.read_bytes())
            self.assertEqual([m["key"] for m in inputs["modules"]], ["ST/stm32h7", "Winbond/w25qxx", "Motorcomm/yt8512h", "ICS/ics-stm32h723zg"])
            self.assertEqual(inputs["board"]["module"], "ICS/ics-stm32h723zg")
            self.assertEqual(inputs["project"], {k:v for k,v in selection.items() if k != "formatVersion"})
        self.assertIn("Board", self.cli("init", self.work / "interactive", answers="1\n1\n1\n1\n"))

    def test_atomic_batch_and_versions(self):
        self.cli("register", SDK / "apps")
        other = self.package(self.work / "another", SDK / "apps", version="2.0.0")
        (other / "CMakeLists.txt").touch()
        conflict = self.package(self.work / "conflict", SDK / "apps")
        (conflict / "CMakeLists.txt").touch()
        self.assertIn("already registered", self.cli("register", other, conflict, ok=False))
        self.assertNotIn("2.0.0", self.cli("list"))
        self.cli("register", other, NUTTX)
        args = ["--kernel", "NuttX-ICS", "--board", "sim", "--config", "nsh"]
        product = self.work / "sim"
        self.assertIn("Ambiguous", self.cli("init", product, *args, "--apps", "NuttX-Apps", ok=False))
        self.cli("init", product, *args, "--apps", "NuttX-Apps@2.0.0")
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        self.assertEqual(Path(json.loads(output.read_bytes())["appsRoot"]), other)
        (other / MANIFEST).write_text((SDK / "apps" / MANIFEST).read_text())
        self.assertIn("changed", self.cli("resolve", product, "--output", output, ok=False))

    def test_relocate_preserves_pins_and_rejects_conflicts(self):
        old = self.package(self.work / "old", SDK / "apps")
        (old / "CMakeLists.txt").touch()
        self.cli("register", NUTTX, old)
        project = self.work / "product"
        self.cli("init", project, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps", "--board", "sim", "--config", "nsh")
        pins = (project / "csconfig-project.json").read_bytes()
        moved = self.work / "new"
        shutil.copytree(old, moved)
        self.assertIn("still exists", self.cli("relocate", moved, ok=False))
        old.rename(self.work / "backup")
        self.assertIn("already registered", self.cli("register", moved, ok=False))
        wrong = self.package(self.work / "other", moved, version="2.0.0")
        (wrong / "CMakeLists.txt").touch()
        self.assertIn("no registered location", self.cli("relocate", moved, wrong, ok=False))
        self.assertIn(str(old), self.cli("list"))
        wrong = self.package(self.work / "wrong-kind", NUTTX, id="NuttX-Apps")
        (wrong / "CSConfig.cs").touch()
        self.assertIn("conflicting package", self.cli("relocate", wrong, ok=False))
        self.assertIn("relocated", self.cli("relocate", moved))
        self.assertIn("skip", self.cli("relocate", moved))
        output = project / "build/csconfig-inputs.json"
        self.cli("resolve", project, "--output", output)
        self.assertEqual(Path(json.loads(output.read_bytes())["appsRoot"]), moved)
        self.assertEqual((project / "csconfig-project.json").read_bytes(), pins)

    def test_board_dependency_uses_declared_publisher_and_pins_version(self):
        # Another publisher may reuse the same CMake target for a different port.
        for name, version in (("Vendor", "1.0.0"), ("ST", "2.0.0")):
            folder = self.package(self.work / name, self.soc, id=name, version=version,
                                  modules=[{"id": "stm32h7", "manifest": "module.json"}])
            (folder / "devicetree").mkdir()
            data = dict(formatVersion=1, target="NuttxModule::Stm32H7Soc", kind="SOC",
                        version="1.0.0", sdkAbi=1, sourceDir=".", nativeTarget="Stm32H7::Native",
                        depends=[], socSourceRoot=".", socIncludeRoot=".",
                        deviceTreeRoot="devicetree", archId="arm", chipId="h7")
            (folder / "module.json").write_text(json.dumps(data))
        self.cli("register", NUTTX, SDK / "apps", self.board, self.soc, self.driver, self.phy, self.work / "Vendor")
        product = self.work / "pinned-board"
        self.cli("init", product, "--kernel", "NuttX-ICS", *self.options)
        self.cli("register", self.work / "ST")
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        self.assertEqual(json.loads(output.read_bytes())["modules"][0]["package"], {"id": "ST", "version": "1.0.0"})
        self.cli("init", self.work / "new", "--kernel", "NuttX-ICS", *self.options)
        pins = json.loads((self.work / "new/csconfig-project.json").read_bytes())["modules"]
        self.assertIn({"id": "ST", "version": "2.0.0"}, pins)

    def test_published_board_name_and_optional_feature(self):
        board = self.package(self.work / "commercial", self.board, modules=[{"id":"Demo-H723","manifest":"source/module.json"}])
        shutil.copytree(self.board / "boards/ics-stm32h723zg", board / "source")
        extra = self.package(self.work / "optional", self.soc, id="Utilities",
                             modules=[{"id":"trace","manifest":"module.json"}])
        (extra / "module.json").write_text(json.dumps(dict(formatVersion=1, target="Feature::Trace",kind="SERVICE",
            version="1.2.0",sdkAbi=1,sourceDir=".",nativeTarget="Feature::Native",
            depends=[])))
        self.cli("register", NUTTX, SDK / "apps", board, self.soc, self.driver, self.phy, extra)
        product = self.work / "renamed"
        self.cli("init", product, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
                 "--board", "Demo-H723", "--config", "nsh", "--feature", "trace")
        selection = json.loads((product / "csconfig-project.json").read_bytes())
        self.assertEqual(selection["features"], [{"module":"Utilities", "name":"trace"}])
        self.assertEqual(selection["board"]["name"], "Demo-H723")
        self.assertNotIn("NuttxModule::", str(selection))
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        self.assertEqual(json.loads(output.read_bytes())["boardConfig"], "Demo-H723:nsh")


if __name__ == "__main__":
    unittest.main()
