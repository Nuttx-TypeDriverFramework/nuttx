"""PC-only smoke test for the customer CMake configuration workspace."""
import json
from pathlib import Path
import subprocess
import time
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[4]


class WorkspaceTest(unittest.TestCase):
    def test_h723_build_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            build = Path(directory) / "board A"
            configure = ["cmake", "-S", str(ROOT), "-B", str(build), "-G", "Ninja"]
            subprocess.run([*configure, "-DCSCONFIG_BOARD=ics-stm32h723zg:typed-base"], check=True)
            descriptor = build / "csconfig-workspace.json"
            original = descriptor.read_bytes()
            self.assertEqual(json.loads(original)["boardConfig"], "ics-stm32h723zg:typed-base")

            runtime = Path((build / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            self.assertTrue(runtime.is_file())
            self.assertTrue(runtime.resolve().is_relative_to((build / "tools/csconfig").resolve()))

            selections = build / "product.csconfig"
            header = build / "include/nuttx/config.h"
            self.assertFalse((build / "hardware.cmake").exists())
            self.assertFalse((build / "generated/typed").exists())
            self.assertFalse((build / "board-tree").exists())
            self.assertFalse(selections.exists())
            self.assertFalse(header.exists())

            subprocess.run(["cmake", "--build", str(build), "--target", "devicetree"], check=True)
            self.assertTrue((build / "hardware.cmake").is_file())
            self.assertEqual(sorted(p.name for p in (build / "generated/typed").iterdir()),
                             ["platform_description.c", "product_profile.h", "stm32h7_config.h"])
            self.assertEqual(list(build.rglob("*.dts")), [])
            self.assertFalse(header.exists())
            self.assertFalse((build / ".config").exists())

            content = {"formatVersion": 4, "profile": "ics-stm32h723zg:typed-base", "symbols": {
                "CONFIG_OS_UART": {"type": "bool", "effectiveValue": "y", "origin": "rule"},
                "CONFIG_OS_DMA": {"type": "bool", "effectiveValue": "y", "userValue": "y", "origin": "user"},
                "CONFIG_BASE_DEFCONFIG": {"type": "string", "effectiveValue": "ics-stm32h723zg:typed-base-dirty",
                                          "origin": "identity"}}}
            choices = json.dumps(content).encode()
            legacy = build / "csconfig-user.json"
            legacy.write_bytes(b'invalid legacy data')
            subprocess.run(configure, check=True)
            self.assertEqual(legacy.read_bytes(), b'invalid legacy data')
            self.assertFalse(selections.exists())
            selections.write_bytes(choices)
            cfg_build = subprocess.run(["cmake", "--build", str(build), "--target", "config-header"],
                                       capture_output=True, text=True, check=True)
            self.assertNotIn("Re-running CMake", cfg_build.stdout + cfg_build.stderr)
            uart = header.read_text()
            self.assertIn("#define CONFIG_OS_DMA 1", uart)
            self.assertIn("__INCLUDE_NUTTX_CONFIG_H", uart)
            self.assertIn("CONFIG_BASE_DEFCONFIG", uart)
            self.assertIn("CONFIG_RAM_END", uart)
            self.assertIn("CONFIG_OS_DMA=y", (build / ".config").read_text())
            self.assertEqual(selections.read_bytes(), choices)

            first_mtime = header.stat().st_mtime_ns
            time.sleep(0.03)
            subprocess.run(["cmake", "--build", str(build), "--target", "config-header"], check=True)
            self.assertEqual(header.stat().st_mtime_ns, first_mtime)

            result = subprocess.run([*configure, "-DCSCONFIG_BOARD=sim:nsh"])
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(descriptor.read_bytes(), original)

            export = [str(runtime), "export-header", "--workspace", str(build), "--user-config"]
            alternate = build.parent / "alternate.csconfig"
            content["symbols"]["CONFIG_OS_DMA"].update(userValue="n", effectiveValue="n")
            content["symbols"]["CONFIG_BASE_DEFCONFIG"]["effectiveValue"] = content["profile"]
            alternate.write_text(json.dumps(content))
            unregistered = subprocess.run([*export, str(alternate)], capture_output=True, text=True)
            self.assertNotEqual(unregistered.returncode, 0)
            self.assertIn("no registered kernel/apps identity", unregistered.stderr)
            self.assertEqual(header.read_text(), uart)
            self.assertEqual(selections.read_bytes(), choices)
            self.assertEqual(json.loads(alternate.read_bytes()), content)

            content["profile"] = "sim:nsh"
            selections.write_text(json.dumps(content))
            default_export = [str(runtime), "export-header", "--workspace", str(build)]
            mismatch = subprocess.run(default_export, capture_output=True, text=True)
            self.assertNotEqual(mismatch.returncode, 0)
            self.assertIn("sim:nsh", mismatch.stderr)
            self.assertEqual(header.read_text(), uart)
            selections.write_bytes(alternate.read_bytes())
            subprocess.run(default_export, check=True)
            self.assertNotIn("#define CONFIG_OS_DMA 1", header.read_text())


if __name__ == "__main__":
    unittest.main()
