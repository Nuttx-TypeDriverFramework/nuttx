#!/usr/bin/env python3
"""Register NuttX, apps and kernel-scoped modules, then initialize a user project."""
import argparse
import json
from pathlib import Path
import sqlite3
import tempfile

import registry
from module_catalog import Catalog

SELECTION = "csconfig-project.json"


def catalog_for(kernel, apps_alias):
    locations = registry.package_dirs()
    nuttx = registry.resolve(locations, kernel, "kernel")
    apps = registry.resolve(locations, apps_alias, "apps")
    for required in (nuttx / "CSConfig.cs", apps / "CMakeLists.txt"):
        if not required.is_file():
            raise ValueError(f"selected source tree lacks {required}")
    entries = registry.resources(kernel)
    catalog = Catalog(nuttx, [path for kind, name, path in entries])
    expected = {path: (kind, name) for kind, name, path in entries}
    for module in catalog.modules:
        if expected[module.manifest] != (module.kind, module.target):
            raise ValueError(f"registered {expected[module.manifest]} changed identity at {module.manifest}")
    return catalog, nuttx, apps


def resolved(selection, context):
    catalog, nuttx, apps = context
    board, modules = catalog.resolve(f"{selection['board']}:{selection['config']}")
    return {
        "formatVersion": 1, "kernelAlias": selection["kernel"], "nuttxRoot": str(nuttx), "appsRoot": str(apps),
        "boardConfig": f"{board.board}:{board.config}",
        "board": {"key": board.key, "board": board.board, "config": board.config,
                  "defconfig": str(board.defconfig), "module": board.module.target if board.module else None},
        "modules": [{"key": m.target, "target": m.target, "kind": m.kind, "version": m.version,
                     "root": str(m.root), "manifest": str(m.manifest)} for m in modules]
    }


def choose(prompt, options):
    options = list(dict.fromkeys(options))
    if not options:
        raise ValueError(f"No candidates for {prompt}")
    print(prompt)
    for i, name in enumerate(options, 1):
        print(f"  {i}. {name}")
    value = input("Number: ").strip()
    if not value.isascii() or not value.isdigit() or not 1 <= int(value) <= len(options):
        raise ValueError(f"invalid selection: {value}")
    return options[int(value) - 1]


def aliases():
    return [(kind, alias, path) for alias, dirs in sorted(registry.package_dirs().items())
            for kind, path in registry.records(alias, dirs)]


def initialize(args):
    destination = args.directory.expanduser().resolve()
    if destination.exists() and (not destination.is_dir() or any(destination.iterdir())):
        raise ValueError(f"choose an empty project directory: {destination}")
    available = aliases() if not args.kernel or not args.apps else []
    kernel = args.kernel or choose("Kernel", (n for kind, n, p in available if kind == "kernel"))
    apps = args.apps or choose("Applications", (n for kind, n, p in available if kind == "apps"))
    context = catalog_for(kernel, apps)
    boards = context[0].boards()
    board = args.board or choose("Board", (b.module.target if b.module else b.board for b in boards))
    config = args.config or choose("Configuration", (b.config for b in boards
        if b.board == board or (b.module and b.module.target == board)))
    selection = {"formatVersion": 1, "kernel": kernel, "apps": apps, "board": board, "config": config}
    chosen = resolved(selection, context)["board"]
    selection["board"] = chosen["module"] or chosen["board"]
    files = {SELECTION: json.dumps(selection, indent=2, ensure_ascii=False) + "\n",
             "CMakeLists.txt": Path(__file__).with_name("Project.cmake.in").read_text(encoding="utf-8")}
    destination.mkdir(parents=True, exist_ok=True)
    created = []
    try:
        for name, text in files.items():
            path = destination / name
            with path.open("x", encoding="utf-8") as output:
                created.append(path)
                output.write(text)
    except OSError:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    print(f"Initialized {destination} for {chosen['key']}")
    print(f'cmake -S "{destination}" -B "{destination / "build"}" -G Ninja')


def resolve_project(args):
    path = args.directory / SELECTION
    selection = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(selection, dict) or set(selection) != {"formatVersion", "kernel", "apps", "board", "config"} or selection["formatVersion"] != 1:
        raise ValueError(f"invalid project format in {path}")
    if any(not isinstance(selection[key], str) or not selection[key] for key in ("kernel", "apps", "board", "config")):
        raise ValueError(f"invalid project selection in {path}")
    context = catalog_for(selection["kernel"], selection["apps"])
    if args.bootstrap_nuttx and Path(args.bootstrap_nuttx).resolve() != context[1]:
        raise ValueError("CMake resolved a different NuttX path than the registered project alias")
    data = resolved(selection, context)
    if args.output.name != "csconfig-inputs.json" or args.output.parent.resolve() == args.directory.resolve():
        raise ValueError("write csconfig-inputs.json in a separate build directory")
    text = json.dumps(data, indent=2, ensure_ascii=False) + "\n"
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as file:
        temporary = Path(file.name)
    try:
        temporary.write_text(text, encoding="utf-8")
        temporary.replace(args.output)
    finally:
        temporary.unlink(missing_ok=True)


def list_registered(args):
    items = aliases()
    if args.kernel:
        registry.resolve(registry.package_dirs(), args.kernel, "kernel")
    for kind, name, path in items:
        if args.kind in (None, kind) and (not args.kernel or kind == "kernel" and name == args.kernel):
            print(f"{kind} {name} = {path}")
    if args.kind in (None, "modules"):
        for kernel in ([args.kernel] if args.kernel else sorted({name for kind, name, path in items if kind == "kernel"})):
            for kind, name, path in registry.resources(kernel):
                print(f"{kernel} {kind} {name} = {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    registers = commands.add_parser("register").add_subparsers(dest="kind", required=True)
    for kind in registry.VARIABLES:
        command = registers.add_parser(kind, aliases=["nuttx"] if kind == "kernel" else [])
        command.add_argument("alias")
        command.add_argument("path", type=Path)
    modules = registers.add_parser("modules", help="scan resource directories and register each module for one kernel")
    modules.add_argument("--kernel", required=True)
    modules.add_argument("directories", type=Path, nargs="+")
    listing = commands.add_parser("list")
    listing.add_argument("kind", nargs="?", choices=["kernel", "apps", "modules"])
    listing.add_argument("--kernel")
    init = commands.add_parser("init", help="initialize an empty project, prompting for any omitted selection")
    init.add_argument("directory", type=Path, nargs="?", default=Path.cwd())
    for option in ("kernel", "apps", "board", "config"):
        init.add_argument("--" + option)
    resolve = commands.add_parser("resolve", help="resolve project aliases for CMake")
    resolve.add_argument("directory", type=Path)
    resolve.add_argument("--output", required=True, type=Path)
    resolve.add_argument("--bootstrap-nuttx")
    args = parser.parse_args()
    try:
        if args.command == "register":
            if args.kind == "modules":
                registry.register_modules(args.kernel, args.directories)
            else:
                registry.register("kernel" if args.kind == "nuttx" else args.kind, args.alias, args.path)
        elif args.command == "list":
            list_registered(args)
        elif args.command == "init":
            initialize(args)
        else:
            resolve_project(args)
    except (OSError, ValueError, KeyError, TypeError, EOFError, sqlite3.Error) as error:
        parser.exit(1, f"CSConfig {args.command}: {error}\n")


if __name__ == "__main__":
    main()
