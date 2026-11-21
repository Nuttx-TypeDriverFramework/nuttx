"""Exercise CLI registration, prompting and kernel-scoped resolution without building firmware."""
from pathlib import Path
import json
import os
import subprocess
import sys
import tempfile
import unittest


NUTTX = Path(__file__).resolve().parents[3]
CLI = NUTTX / "tools/CSConfig/ProjectInit/project.py"


class ProjectInitTest(unittest.TestCase):
    def test_kernel_scope(self):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            env = dict(os.environ, CSCONFIG_REGISTRY_ROOT=str(work / "packages"))
            def run(*args, ok=True, answers=None):
                result = subprocess.run([sys.executable, "-B", str(CLI), *map(str, args)], env=env,
                                        capture_output=True, text=True, input=answers)
                self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
                return result.stdout + result.stderr
            for kernel in ("kernel_a", "kernel_b"):
                run("register", "kernel", kernel, NUTTX)
            run("register", "apps", "apps_a", NUTTX.parent / "apps")
            sources = NUTTX.parent / "modules"
            run("register", "modules", "--kernel", "kernel_a", sources / "boards", sources / "soc")
            self.assertIn("skip", run("register", "modules", "--kernel", "kernel_a", sources / "soc"))
            run("register", "modules", "--kernel", "kernel_b", sources / "boards")

            product = work / "my project"
            options = ["--apps", "apps_a", "--board", "ics-stm32h723zg", "--config", "typed-base"]
            self.assertIn("Stm32H7Soc", run("init", product, "--kernel", "kernel_b", *options, ok=False))
            self.assertFalse(product.exists())
            run("init", product, "--kernel", "kernel_a", *options)
            manifest = product / "csconfig-project.json"
            self.assertEqual(json.loads(manifest.read_bytes()), {"formatVersion": 1, "kernel": "kernel_a",
                             "apps": "apps_a", "board": "NuttxModule::IcsH723Board", "config": "typed-base"})
            output = product / "build/csconfig-inputs.json"
            run("resolve", product, "--output", output)
            inputs = json.loads(output.read_bytes())
            self.assertEqual([m["kind"] for m in inputs["modules"]], ["SOC", "BOARD"])
            run("init", product, "--kernel", "kernel_b", *options, ok=False)
            prompt = run("init", work / "interactive", answers="1\n1\n1\n1\n")
            for choice in ("Kernel", "Applications", "Board", "Configuration"):
                self.assertIn(choice, prompt)


if __name__ == "__main__":
    unittest.main()
