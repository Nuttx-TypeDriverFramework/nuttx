"""Exercise formal registration, unregister, namespace enforcement, portable project pins, and resolution."""
from contextlib import closing
import json
import os
from pathlib import Path
import shutil
import sqlite3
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
        self.options = ["--apps", "NuttX-Apps", "--board", "ICS.stm32h723zg", "--config", "nsh"]
        self.board = SDK / "modules/ICS"
        self.soc = SDK / "modules/ST"
        self.driver = SDK / "modules/Winbond"
        self.phy = SDK / "modules/Motorcomm"

    def cli(self, *args, ok=True, answers=None):
        result = subprocess.run(
            [sys.executable, "-B", str(CLI), *map(str, args)],
            env=self.env,
            capture_output=True,
            text=True,
            input=answers,
        )
        self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
        return result.stdout + result.stderr

    def package(self, folder, source, **fields):
        folder.mkdir(parents=True, exist_ok=True)
        data = json.loads((source / MANIFEST).read_bytes())
        (folder / MANIFEST).write_text(json.dumps(dict(data, **fields), indent=2) + "\n", encoding="utf-8")
        return folder

    @staticmethod
    def create_mock_soc(mod_dir: Path, mod_id: str):
        (mod_dir / "native/chip").mkdir(parents=True, exist_ok=True)
        (mod_dir / "native/chip/CMakeLists.txt").write_text("# mock soc\n", encoding="utf-8")
        (mod_dir / "native/include").mkdir(parents=True, exist_ok=True)
        (mod_dir / "devicetree").mkdir(parents=True, exist_ok=True)
        (mod_dir / "host").mkdir(parents=True, exist_ok=True)
        (mod_dir / "module.json").write_text(json.dumps({"id": mod_id, "kind": "soc"}, indent=2) + "\n", encoding="utf-8")

    def test_registration_and_cross_kernel_resolution(self):
        self.cli("register", NUTTX, SDK / "apps", self.board)
        # Verify single-table SQLite schema (only 'packages', zero package_modules cache table)
        db_path = self.work / "registry/csconfig-packages.sqlite3"
        with closing(sqlite3.connect(db_path)) as db:
            tables = [r[0] for r in db.execute("SELECT name FROM sqlite_master WHERE type='table'").fetchall()]
        self.assertEqual(tables, ["packages"])

        product = self.work / "my project"
        self.assertIn("ST.stm32h7", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.assertFalse(product.exists())
        self.cli("register", self.soc)
        self.assertIn("skip", self.cli("register", self.soc))
        self.assertIn("Winbond.w25qxx", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.cli("register", self.driver)
        self.assertIn("Motorcomm.yt8512h", self.cli("init", product, "--kernel", "NuttX-ICS", *self.options, ok=False))
        self.cli("register", self.phy)

        # list --modules reads directly from disk
        listed = self.cli("list", "modules", "--modules")
        self.assertIn("ICS.stm32h723zg (board 1.0.0)", listed)
        self.assertIn("ST.stm32h7 (soc 1.0.0)", listed)
        self.assertIn("Winbond.w25qxx (driver 1.0.0)", listed)
        self.assertIn("Motorcomm.yt8512h (driver 1.0.0)", listed)

        second = self.package(self.work / "other-kernel", NUTTX, id="Other-Kernel")
        (second / "CSConfig.cs").touch()
        self.cli("register", second)
        for kernel in ("NuttX-ICS", "Other-Kernel"):
            project = product / kernel
            self.cli("init", project, "--kernel", kernel, *self.options)
            raw_bytes = (project / "csconfig-project.json").read_bytes()
            self.assertNotIn(b"\r\n", raw_bytes)
            cmake_text = (project / "CMakeLists.txt").read_text(encoding="utf-8")
            self.assertNotIn("sqlite3", cmake_text.lower())
            self.assertNotIn("select ", cmake_text.lower())
            self.assertNotIn("csconfig-packages.sqlite3", cmake_text)
            self.assertIn("csconfig-bootstrap.cmake", cmake_text)
            self.assertIn("csconfig_project()", cmake_text)
            self.assertTrue((self.work / "registry/csconfig-bootstrap.cmake").is_file())
            selection = json.loads(raw_bytes)
            self.assertNotIn("formatVersion", selection)
            self.assertEqual(selection["board"], {"id": "ICS.stm32h723zg", "profile": "nsh"})
            self.assertEqual(selection["kernel"], {"id": kernel, "version": "1.0.0"})
            self.assertEqual(selection["apps"], {"id": "NuttX-Apps", "version": "1.0.0"})
            self.assertEqual(
                selection["packages"],
                {"ICS": "1.0.0", "Motorcomm": "1.0.0", "ST": "1.0.0", "Winbond": "1.0.0"},
            )
            output = project / "build/csconfig-inputs.json"
            self.cli("resolve", project, "--output", output)
            inputs = json.loads(output.read_bytes())
            self.assertEqual(
                [m["id"] for m in inputs["modules"]],
                ["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h", "ICS.stm32h723zg"],
            )
            self.assertEqual(inputs["board"]["id"], "ICS.stm32h723zg")
            self.assertEqual(inputs["board"]["profile"], "nsh")
            self.assertEqual(inputs["board"]["module"], "ICS.stm32h723zg")
            self.assertEqual(inputs["project"], selection)
        self.assertIn("Board", self.cli("init", self.work / "interactive", answers="1\n1\n1\n1\n"))

    def test_atomic_batch_versions_and_unregister(self):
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
        sel = json.loads((product / "csconfig-project.json").read_bytes())
        self.assertEqual(sel["board"], {"id": "NuttX-ICS.sim", "profile": "nsh"})
        self.assertEqual(sel["packages"], {})
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        self.assertEqual(Path(json.loads(output.read_bytes())["appsRoot"]), other)

        # Unregister atomic batch: failing spec does not remove valid spec
        self.assertIn("unregistered", self.cli("unregister", "NuttX-Apps@2.0.0", "Missing@9.9.9", ok=False))
        self.assertIn("NuttX-Apps@2.0.0", self.cli("list"))
        self.assertIn("unregistered apps NuttX-Apps@2.0.0", self.cli("unregister", "NuttX-Apps@2.0.0"))
        self.assertNotIn("NuttX-Apps@2.0.0", self.cli("list"))
        self.assertIn("Unregistered", self.cli("resolve", product, "--output", output, ok=False))

        # Re-register and verify identity tamper detection
        self.cli("register", other)
        (other / MANIFEST).write_text((SDK / "apps" / MANIFEST).read_text(encoding="utf-8"), encoding="utf-8")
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

    def test_namespace_ownership_and_legacy_requires_rejected(self):
        # 1. csconfig-package.json with legacy 'requires' object in modules[] must be rejected
        legacy_pkg = self.work / "legacy-requires"
        shutil.copytree(self.board, legacy_pkg, ignore=shutil.ignore_patterns("bin", "obj"))
        (legacy_pkg / MANIFEST).write_text(
            json.dumps({
                "id": "ICS",
                "kind": "modules",
                "version": "1.0.0",
                "modules": [
                    {
                        "id": "ics-stm32h723zg",
                        "manifest": "boards/ics-stm32h723zg/module.json",
                        "requires": {"NuttxModule::Stm32H7Soc": {"package": "ST", "id": "stm32h7"}},
                    }
                ],
            }),
            encoding="utf-8",
        )
        self.assertIn("requires", self.cli("register", legacy_pkg, ok=False))

        # 2. csconfig-package.json with top-level 'requires' or 'formatVersion' or '/module.json' suffix must be rejected
        for name, bad_data in [
            ("top-requires", {"id": "ST", "kind": "modules", "version": "1.0.0", "modules": ["soc/stm32/h7"], "requires": {}}),
            ("formatVersion", {"formatVersion": 2, "id": "ST", "kind": "modules", "version": "1.0.0", "modules": ["soc/stm32/h7"]}),
            ("manifest-suffix", {"id": "ST", "kind": "modules", "version": "1.0.0", "modules": ["soc/stm32/h7/module.json"]}),
        ]:
            with self.subTest(case=name):
                pkg_dir = self.work / f"bad-{name}"
                shutil.copytree(self.soc, pkg_dir, ignore=shutil.ignore_patterns("bin", "obj", "__pycache__"))
                (pkg_dir / MANIFEST).write_text(json.dumps(bad_data), encoding="utf-8")
                self.cli("register", pkg_dir, ok=False)

        # 3. module.id namespace prefix mismatch against package.id must be rejected (anti-hijacking!)
        hijack = self.work / "hijack"
        self.create_mock_soc(hijack / "soc", "ST.stm32h7")
        (hijack / MANIFEST).write_text(
            json.dumps({"id": "RogueVendor", "kind": "modules", "version": "1.0.0", "modules": ["soc"]}),
            encoding="utf-8",
        )
        err = self.cli("register", hijack, ok=False)
        self.assertIn("does not match owning package id", err)

    def test_board_dependency_uses_canonical_namespace_and_pins_version(self):
        # Vendor cannot hijack ST.stm32h7; ST 2.0.0 legitimately publishes ST.stm32h7.
        vendor_pkg = self.work / "Vendor"
        self.create_mock_soc(vendor_pkg / "soc", "Vendor.stm32h7")
        (vendor_pkg / MANIFEST).write_text(
            json.dumps({"id": "Vendor", "kind": "modules", "version": "1.0.0", "modules": ["soc"]}) + "\n",
            encoding="utf-8",
        )
        st2_pkg = self.work / "ST2"
        self.create_mock_soc(st2_pkg / "soc", "ST.stm32h7")
        (st2_pkg / MANIFEST).write_text(
            json.dumps({"id": "ST", "kind": "modules", "version": "2.0.0", "modules": ["soc"]}) + "\n",
            encoding="utf-8",
        )

        self.cli("register", NUTTX, SDK / "apps", self.board, self.soc, self.driver, self.phy, vendor_pkg)
        product = self.work / "pinned-board"
        self.cli("init", product, "--kernel", "NuttX-ICS", *self.options)
        self.cli("register", st2_pkg)
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        self.assertEqual(json.loads(output.read_bytes())["modules"][0]["package"], {"id": "ST", "version": "1.0.0"})
        self.cli("init", self.work / "new", "--kernel", "NuttX-ICS", *self.options)
        pins = json.loads((self.work / "new/csconfig-project.json").read_bytes())["packages"]
        self.assertEqual(pins["ST"], "2.0.0")

    def test_published_board_name_and_optional_feature(self):
        board_pkg = self.work / "commercial"
        shutil.copytree(self.board / "boards/ics-stm32h723zg", board_pkg / "source", ignore=shutil.ignore_patterns("bin", "obj"))
        (board_pkg / "source/module.json").write_text(
            json.dumps({
                "id": "Commercial.demo-h723",
                "kind": "board",
                "depends": ["ST.stm32h7", "Winbond.w25qxx", "Motorcomm.yt8512h"],
            }, indent=2) + "\n",
            encoding="utf-8",
        )
        (board_pkg / MANIFEST).write_text(
            json.dumps({"id": "Commercial", "kind": "modules", "version": "1.0.0", "modules": ["source"]}) + "\n",
            encoding="utf-8",
        )

        extra = self.work / "optional"
        (extra / "trace").mkdir(parents=True)
        (extra / "trace/CMakeLists.txt").write_text("# trace\n", encoding="utf-8")
        (extra / "trace/module.json").write_text(json.dumps({"id": "Utilities.trace", "kind": "service"}) + "\n", encoding="utf-8")
        (extra / MANIFEST).write_text(
            json.dumps({"id": "Utilities", "kind": "modules", "version": "1.2.0", "modules": ["trace"]}) + "\n",
            encoding="utf-8",
        )

        self.cli("register", NUTTX, SDK / "apps", board_pkg, self.soc, self.driver, self.phy, extra)
        product = self.work / "renamed"
        self.cli(
            "init", product, "--kernel", "NuttX-ICS", "--apps", "NuttX-Apps",
            "--board", "demo-h723", "--config", "nsh", "--feature", "trace",
        )
        selection = json.loads((product / "csconfig-project.json").read_bytes())
        self.assertEqual(selection["features"], ["Utilities.trace"])
        self.assertEqual(selection["board"], {"id": "Commercial.demo-h723", "profile": "nsh"})
        self.assertEqual(selection["packages"]["Utilities"], "1.2.0")
        output = product / "build/csconfig-inputs.json"
        self.cli("resolve", product, "--output", output)
        inputs = json.loads(output.read_bytes())
        self.assertEqual(inputs["board"]["id"], "Commercial.demo-h723")
        self.assertEqual(inputs["board"]["profile"], "nsh")


if __name__ == "__main__":
    unittest.main()
