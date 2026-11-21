"""PC-only smoke test for the customer CMake configuration workspace."""
import json
from pathlib import Path
import subprocess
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
            self.assertTrue((build / "board-tree/hardware-facts.json").is_file())

            selections = build / "csconfig-user.json"
            header = build / "include/csconfig/uart-config.h"
            self.assertFalse(selections.exists())
            self.assertFalse(header.exists())
            choices = b'{"formatVersion":1,"selections":{"OS_UART":{"value":"n","type":"bool"}}}'
            selections.write_bytes(choices)
            result = subprocess.run([*configure, "-DCSCONFIG_BOARD=sim:nsh"])
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(descriptor.read_bytes(), original)
            subprocess.run(["cmake", "--build", str(build), "--target", "config-header"], check=True)
            uart = header.read_text()
            self.assertNotIn("#define CONFIG_OS_UART 1", uart)
            self.assertNotIn("__INCLUDE_NUTTX_CONFIG_H", uart)
            self.assertNotIn("CONFIG_BASE_DEFCONFIG", uart)
            self.assertNotIn("CONFIG_RAM_END", uart)
            self.assertFalse((build / "include/nuttx/config.h").exists())
            self.assertEqual(selections.read_bytes(), choices)


if __name__ == "__main__":
    unittest.main()
