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
            subprocess.run([*configure, "-DCSCONFIG_BOARD=ics-stm32h723zg:nsh"], check=True)
            descriptor = build / "csconfig-workspace.json"
            original = descriptor.read_bytes()
            desc_json = json.loads(original)
            self.assertEqual(desc_json["formatVersion"], 2)
            self.assertEqual(desc_json["boardConfig"], "ics-stm32h723zg:nsh")

            runtime = Path((build / "csconfig-host.txt").read_text(encoding="utf-8").strip())
            self.assertTrue(runtime.is_file())
            self.assertTrue(runtime.resolve().is_relative_to((build / "tools/csconfig").resolve()))
            self.assertTrue((runtime.parent / "hosts/nuttx/CSConfig.NuttX.dll").is_file())
            self.assertFalse((runtime.parent / "Stm32H7Host.dll").exists())

            selections = build / "product.csconfig"
            header = build / "include/nuttx/config.h"
            self.assertFalse((build / "hardware.cmake").exists())
            self.assertFalse((build / "generated/typed").exists())
            self.assertFalse((build / "board-tree").exists())
            self.assertFalse(selections.exists())
            self.assertFalse(header.exists())

            subprocess.run(["cmake", "--build", str(build), "--target", "dtb"], check=True)
            self.assertTrue((build / "hardware.cmake").is_file())
            self.assertTrue((build / "dtb/ics-stm32h723zg.dtb").is_file())
            self.assertTrue((build / "dtb/ics-stm32h723zg-dtb.hex").is_file())
            self.assertTrue((build / "dtb/ics-stm32h723zg-b.dtb").is_file())
            self.assertTrue((build / "dtb/ics-stm32h723zg-b-dtb.hex").is_file())
            self.assertFalse((build / "dtb/board.dtb").exists())
            self.assertFalse((build / "dtb/board-dtb.hex").exists())
            self.assertEqual(
                sorted(p.name for p in (build / "dtb/board-sdk").iterdir()),
                ["ICS.stm32h723zg.board.dll", "Memory.w25qxx.device.dll", "Network.yt8512h.device.dll", "ST.stm32h7.soc.dll"],
            )
            self.assertEqual(
                sorted(p.name for p in (build / "generated/typed").iterdir()),
                ["board-dtb.hex", "board-sdk", "board.dtb", "default_dtb.c", "derived_constants_check.c", "devices.h", "firmware_fingerprint.h", "firmware_layout.ld", "firmware_memory.ld",
                 "ics-stm32h723zg-b-dtb.hex", "ics-stm32h723zg-b.dtb", "onchip_heap_spec.json", "typed_firmware.c"],
            )
            self.assertEqual(
                sorted(p.name for p in (build / "generated/typed/board-sdk").iterdir()),
                ["ICS.stm32h723zg.board.dll", "Memory.w25qxx.device.dll", "Network.yt8512h.device.dll", "ST.stm32h7.soc.dll"],
            )
            self.assertEqual(list(build.rglob("*.dts")), [])
            self.assertFalse(header.exists())
            self.assertFalse((build / ".config").exists())

            content = {"kind": "product", "values": {"CONFIG_SYSTEM_DD": True}}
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
            self.assertIn("#define CONFIG_OS_UART 1", uart)
            self.assertIn("#define CONFIG_OS_DMA 1", uart)
            self.assertIn("#define CONFIG_SYSTEM_DD 1", uart)
            self.assertIn("__INCLUDE_NUTTX_CONFIG_H", uart)
            self.assertIn("CONFIG_BASE_DEFCONFIG", uart)
            self.assertIn("CONFIG_RAM_END", uart)
            self.assertIn("CONFIG_OS_DMA=y", (build / ".config").read_text())
            self.assertIn("CONFIG_SYSTEM_DD=y", (build / ".config").read_text())
            self.assertEqual(selections.read_bytes(), choices)

            first_mtime = header.stat().st_mtime_ns
            time.sleep(0.03)
            subprocess.run(["cmake", "--build", str(build), "--target", "config-header"], check=True)
            self.assertEqual(header.stat().st_mtime_ns, first_mtime)

            result = subprocess.run([*configure, "-DCSCONFIG_BOARD=sim:nsh"])
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(descriptor.read_bytes(), original)

            export = [str(runtime), "export-header", "--workspace", str(build), "--user-config"]
            default_export = [str(runtime), "export-header", "--workspace", str(build)]
            alternate = build.parent / "alternate.csconfig"
            content["values"]["CONFIG_SYSTEM_DD"] = False
            alternate.write_text(json.dumps(content))
            unregistered = subprocess.run([*export, str(alternate)], capture_output=True, text=True)
            self.assertNotEqual(unregistered.returncode, 0)
            self.assertIn("no registered kernel/apps identity", unregistered.stderr)
            self.assertFalse(header.exists())
            self.assertFalse((build / ".config").exists())
            self.assertFalse((build / "config-snapshot.json").exists())
            self.assertEqual(selections.read_bytes(), choices)
            self.assertEqual(json.loads(alternate.read_bytes()), content)

            subprocess.run(default_export, check=True)
            self.assertEqual(header.read_text(), uart)
            self.assertTrue((build / ".config").is_file())
            self.assertTrue((build / "config-snapshot.json").is_file())

            mismatched = dict(content, project={
                "kernel": {"id": "NuttX-ICS", "version": "1.0.0"},
                "apps": {"id": "NuttX-Apps", "version": "1.0.0"},
                "packages": {},
                "board": {"id": "NuttX-ICS.sim", "profile": "nsh"},
            })
            selections.write_text(json.dumps(mismatched))
            mismatch = subprocess.run(default_export, capture_output=True, text=True)
            self.assertNotEqual(mismatch.returncode, 0)
            self.assertIn("NuttX-ICS.sim:nsh", mismatch.stderr)
            self.assertFalse(header.exists())
            self.assertFalse((build / ".config").exists())
            self.assertFalse((build / "config-snapshot.json").exists())
            selections.write_bytes(alternate.read_bytes())
            subprocess.run(default_export, check=True)
            updated_header = header.read_text()
            self.assertNotIn("#define CONFIG_SYSTEM_DD 1", updated_header)
            self.assertIn("#define CONFIG_OS_DMA 1", updated_header)
            self.assertTrue((build / ".config").is_file())
            self.assertTrue((build / "config-snapshot.json").is_file())


if __name__ == "__main__":
    unittest.main()
