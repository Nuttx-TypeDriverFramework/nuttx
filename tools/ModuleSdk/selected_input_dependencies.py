"""List inputs from the existing defconfig expander or Kconfiglib parser."""

import os
import sys
from pathlib import Path


def defconfig_files(core: Path, entry: Path):
    sys.path.insert(0, str(core / "tools"))
    from process_config import expand_file

    directory = entry.parent
    include_paths = [
        directory / "../../common/configs",
        directory / "../common",
        directory,
        core / "../apps",
        core / "../nuttx-apps",
    ]
    _, tree = expand_file(str(entry), include_paths)

    def walk(node):
        yield Path(node["file"]).resolve()
        for child in node["includes"]:
            yield from walk(child)

    return walk(tree)


def kconfig_files(core: Path, entry: Path):
    import kconfiglib

    os.chdir(core)
    parsed = kconfiglib.Kconfig(str(entry), warn=False, warn_to_stderr=False)
    for name in parsed.kconfig_filenames:
        path = Path(name)
        yield (path if path.is_absolute() else core / path).resolve()


def main():
    if len(sys.argv) != 4 or sys.argv[1] not in {"defconfig", "kconfig"}:
        raise SystemExit("usage: selected_input_dependencies.py defconfig|kconfig CORE ENTRY")
    mode, core, entry = sys.argv[1], Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve()
    files = defconfig_files(core, entry) if mode == "defconfig" else kconfig_files(core, entry)
    for path in dict.fromkeys(files):
        print(path.as_posix())


if __name__ == "__main__":
    main()
