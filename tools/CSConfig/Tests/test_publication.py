"""Host-only publication test. Run after building the CSConfig CLI, with cmake and olddefconfig on PATH."""
import json
import subprocess
import tempfile
import unittest
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1] / "CSConfig.csproj"


class PublicationTest(unittest.TestCase):
    def test_publication(self):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            root = work / "Kconfig"
            # Exercise the actual migrated subtree with an unmigrated selecting consumer.
            dsp = PROJECT.parents[2] / "libs/libdsp/Kconfig"
            root.write_text('mainmenu "Host test"\nsource "' + dsp.as_posix() + '"\n'
                            'config FORCE_DSP\n\tbool "Force DSP"\n\tselect LIBDSP\n'
                            'config BASE_DEFCONFIG\n\tstring "Base"\n', encoding="utf-8")
            choices = work / "choices.json"
            choices.write_text(json.dumps({"CONFIG_LIBDSP": "y", "CONFIG_LIBDSP_PRECISION": "2"}))
            config = work / ".config"
            config.write_text('CONFIG_BASE_DEFCONFIG="fixture"\n# CONFIG_LIBDSP is not set\n')
            def run(*args, ok=True):
                result = subprocess.run(["dotnet", "run", "--no-build", "--project", str(PROJECT), "--", *map(str, args)],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode == 0, ok, result.stderr + result.stdout)
            out = work / "merged"
            run("merge", "libdsp", choices, out, config, work, root)
            header = (out / "include/nuttx/config.h").read_text()
            self.assertIn('#define CONFIG_BASE_DEFCONFIG "fixture-dirty"', header)
            self.assertIn("#define CONFIG_LIBDSP_PRECISION 2", header)
            self.assertIn('CONFIG_BASE_DEFCONFIG="fixture-dirty"', (out / ".config").read_text())
            run("generate", "libdsp", choices, out, ok=False)
            self.assertEqual(header, (out / "include/nuttx/config.h").read_text())
            run("generate", "libdsp", choices, work / "mismatch", config, ok=False)
            self.assertFalse((work / "mismatch").exists())
            config.write_text((out / ".config").read_text().replace("# CONFIG_FORCE_DSP is not set", "CONFIG_FORCE_DSP=y"))
            choices.write_text("{}")
            run("merge", "libdsp", choices, work / "conflict", config, work, root, ok=False)
            self.assertFalse((work / "conflict").exists())

            config.write_text('CONFIG_BASE_DEFCONFIG="fixture"\nCONFIG_MODULE=m\nCONFIG_DISABLED=n\n'
                              'CONFIG_INIT_ENTRYPOINT="start"\nCONFIG_INIT_SYMTAB=""\n'
                              'CONFIG_RAW="CONFIG_RAW=a;[b]"\n')
            run("generate", "libdsp", choices, work / "verified", config)
            verified = (work / "verified/include/nuttx/config.h").read_text()
            for line in ['#define CONFIG_RAW "CONFIG_RAW=a;[b]"', "#define CONFIG_MODULE 2",
                         "#undef CONFIG_DISABLED", "#define CONFIG_INIT_ENTRYPOINT start",
                         "#undef CONFIG_INIT_SYMTAB", "#  define CONFIG_RAM_END (CONFIG_RAM_START+CONFIG_RAM_SIZE)"]:
                self.assertIn(line, verified)


if __name__ == "__main__":
    unittest.main()
