"""List included defconfig files from the NuttX defconfig expander."""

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


def main():
    if len(sys.argv) != 4 or sys.argv[1] != "defconfig":
        raise SystemExit("usage: selected_input_dependencies.py defconfig CORE ENTRY")
    core, entry = Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve()
    for path in dict.fromkeys(defconfig_files(core, entry)):
        print(path.as_posix())


if __name__ == "__main__":
    main()
