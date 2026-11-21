"""Build the real H723 board author against a separately located SoC checkout."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


CSCONFIG = Path(__file__).resolve().parents[1]
MODULES = CSCONFIG.parents[2] / "modules"


class SelectedBoardTest(unittest.TestCase):
    def test_separate_board_and_soc_hosts(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            modules = []
            for source, path in (("board checkout", "boards/ics/ics-stm32h723zg"),
                                 ("soc checkout", "soc/st/stm32/h7")):
                root = work / source
                shutil.copytree(MODULES / path / "host", root / "host",
                                ignore=shutil.ignore_patterns("bin", "obj"))
                manifest = root / "module.json"
                shutil.copyfile(MODULES / path / "module.json", manifest)
                target = json.loads(manifest.read_text())["target"]
                modules.append(dict(key=source + "@" + target, target=target,
                                    manifest=manifest.as_posix()))
            (work / "inputs.json").write_text(json.dumps(
                dict(board=dict(module=modules[0]["key"]), modules=modules)))
            (work / "CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.20)\nproject(check LANGUAGES NONE)\n'
                f'include("{CSCONFIG.as_posix()}/selected-board.cmake")\n'
                'csconfig_generate_selected_board("${CMAKE_SOURCE_DIR}/inputs.json" '
                '"${CMAKE_BINARY_DIR}/board-tree")\n')
            build = work / "product build"
            subprocess.run(["cmake", "-G", "Ninja", "-S", str(work), "-B", str(build)], check=True)
            tree = build / "board-tree"
            self.assertTrue(json.loads((tree / "hardware-facts.json").read_text()))
            self.assertTrue((tree / "generated/typed/ics_h723_uart_selected.h").is_file())
            for source in ("board checkout", "soc checkout"):
                for folder in ("bin", "obj"):
                    self.assertFalse(any((work / source).rglob(folder)))


if __name__ == "__main__":
    unittest.main()
