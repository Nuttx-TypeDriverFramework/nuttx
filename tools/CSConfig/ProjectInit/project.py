#!/usr/bin/env python3
"""Register publisher packages and initialize portable NuttX projects."""
import argparse
import json
from pathlib import Path
import sqlite3
import tempfile

import registry
from module_catalog import Catalog

SELECTION = "csconfig-project.json"


def choose(label, choices):
    if not choices:
        raise ValueError(f"No candidates for {label}")
    print(label)
    for i, (title, _) in enumerate(choices, 1):
        print(f"  {i}. {title}")
    value = input("Number: ").strip()
    if not value.isascii() or not value.isdigit() or not 1 <= int(value) <= len(choices):
        raise ValueError(f"invalid selection: {value}")
    return choices[int(value) - 1][1]


def unique(candidates, label):
    if len(candidates) != 1:
        raise ValueError(f"{'Ambiguous' if candidates else 'Unregistered'} {label}")
    return candidates[0]


def pick_package(packages, kind, spec):
    available = [p for p in packages if p.kind == kind]
    if spec is None:
        return choose("Kernel" if kind == "kernel" else "Applications",
                      [(f"{p.display} ({p.spec})", p) for p in available])
    return unique([p for p in available if spec in (p.id, p.spec)], f"{kind} package {spec!r}")


def get_pin(packages, kind, pin):
    if not isinstance(pin, dict) or set(pin) != {"id", "version"}:
        raise ValueError(f"expected {kind} package id and version, got {pin!r}")
    return unique([p for p in packages if p.kind == kind and p.pin == pin],
                  f"{kind} package {pin['id']}@{pin['version']}")


def published_catalog(kernel, apps, packages):
    registry.load(kernel)
    registry.load(apps)
    modules = [m for p in packages for m in registry.load(p)]
    return Catalog(kernel.path, published=modules)


def pick_member(label, members, spec):
    # A board may have multiple configurations under the same public name.
    members = list(dict.fromkeys(members))
    if spec is None:
        return choose(label, [(f"{name} ({p.display}, {p.spec})", (p, name)) for p, name in members])
    matches = [(p, name) for p, name in members if spec in (name, f"{p.id}/{name}", f"{p.spec}/{name}")]
    return unique(matches, f"{label} {spec!r} (use PACKAGE@VERSION/name to identify the publisher)")


def pin_members(members):
    pins = {}
    for package, _ in members:
        if pins.setdefault(package.id, package) != package:
            raise ValueError(f"multiple versions requested for {package.id}")
    return pins


def resolve_graph(kernel, apps, catalog, board_member, config, features):
    owner, name = board_member
    board_key = name if owner == kernel else f"{owner.id}/{name}"
    extras = [f"{p.id}/{n}" for p, n in features]
    if any(not any(m.key == key and m.kind not in ('BOARD', 'SOC') for m in catalog.modules) for key in extras):
        raise ValueError(f"unknown optional feature in {extras}")
    board, closure = catalog.resolve(f"{board_key}:{config}", extras)
    if (board.module.package if board.module else kernel) != owner:
        raise ValueError(f"board {name} was not published by {owner.spec}")
    pins = {m.package.id: m.package.pin for m in closure}
    project = {"kernel": kernel.pin, "apps": apps.pin, "modules": list(pins.values()),
               "board": {"module": owner.id, "name": name, "config": config}}
    if features:
        project["features"] = [{"module": p.id, "name": n} for p, n in features]
    return {"formatVersion": 1, "project": project, "nuttxRoot": str(kernel.path), "appsRoot": str(apps.path),
            "boardConfig": f"{name}:{config}",
            "board": {"key": board.key, "board": name, "config": config, "defconfig": str(board.defconfig),
                      "module": board.module.key if board.module else None},
            "modules": [{"key": m.key, "id": m.name, "package": m.package.pin, "target": m.target,
                         "kind": m.kind, "version": m.version, "root": str(m.root), "manifest": str(m.manifest)}
                        for m in closure]}


def initialize(args):
    destination = args.directory.expanduser().resolve()
    if destination.exists() and (not destination.is_dir() or any(destination.iterdir())):
        raise ValueError(f"choose an empty project directory: {destination}")
    packages = registry.packages()
    kernel = pick_package(packages, "kernel", args.kernel)
    apps = pick_package(packages, "apps", args.apps)
    sources = [p for p in packages if p.kind == "modules"]
    catalog = published_catalog(kernel, apps, sources)
    boards = catalog.boards()
    board = pick_member("Board", [(b.module.package if b.module else kernel, b.board) for b in boards], args.board)
    configs = [b.config for b in boards if (b.module.package if b.module else kernel, b.board) == board]
    config = args.config or choose("Configuration", [(c, c) for c in configs])
    choices = [(m.package, m.name) for m in catalog.modules if m.kind not in ("BOARD", "SOC")]
    features = [pick_member("Feature", choices, name) for name in args.feature]
    features = list(dict.fromkeys(features))
    selected = pin_members([board, *features])
    catalog = Catalog(kernel.path, published=[m for m in catalog.modules if selected.get(m.package.id, m.package) == m.package])
    project = resolve_graph(kernel, apps, catalog, board, config, features)["project"]
    files = {SELECTION: json.dumps({"formatVersion": 2, **project}, indent=2, ensure_ascii=False) + "\n",
             "CMakeLists.txt": Path(__file__).with_name("Project.cmake.in").read_text(encoding="utf-8")}
    destination.mkdir(parents=True, exist_ok=True)
    created = []
    try:
        for filename, text in files.items():
            path = destination / filename
            with path.open("x", encoding="utf-8") as output:
                created.append(path)
                output.write(text)
    except OSError:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    print(f"Initialized {destination} for {board[1]}:{config}")
    print(f'cmake -S "{destination}" -B "{destination / "build"}" -G Ninja')


def resolve_project(args):
    path = args.directory / SELECTION
    project = json.loads(path.read_text(encoding="utf-8-sig"))
    fields = {"kernel", "apps", "modules", "board"}
    if not isinstance(project, dict) or project.pop("formatVersion", None) != 2 or set(project) not in (fields, fields | {"features"}):
        raise ValueError(f"invalid portable project format in {path}; initialize a version 2 project")
    packages = registry.packages()
    kernel = get_pin(packages, "kernel", project["kernel"])
    apps = get_pin(packages, "apps", project["apps"])
    if args.bootstrap_nuttx and Path(args.bootstrap_nuttx).resolve() != kernel.path:
        raise ValueError("CMake resolved a different NuttX package path")
    sources = [get_pin(packages, "modules", pin) for pin in project["modules"]]
    owners = {p.id: p for p in [kernel, *sources]}
    if len(owners) != len(sources) + 1:
        raise ValueError("duplicate package id in locked project")
    board = project["board"]
    def member(ref):
        if ref["module"] not in owners:
            raise ValueError(f"unlocked package {ref['module']!r}")
        return owners[ref["module"]], ref["name"]
    catalog = published_catalog(kernel, apps, sources)
    data = resolve_graph(kernel, apps, catalog, member(board), board["config"],
                         [member(f) for f in project.get("features", [])])
    if sorted(p["id"] for p in data["project"]["modules"]) != sorted(p.id for p in sources):
        raise ValueError("locked packages differ from the selected dependency graph")
    data["project"] = project
    if args.output.name != "csconfig-inputs.json" or args.output.parent.resolve() == args.directory.resolve():
        raise ValueError("write csconfig-inputs.json in a separate build directory")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as file:
        temporary = Path(file.name)
    try:
        temporary.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        temporary.replace(args.output)
    finally:
        temporary.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    register = commands.add_parser("register", help="register one or more publisher package directories")
    register.add_argument("paths", type=Path, nargs="+")
    relocate = commands.add_parser("relocate", help="replace missing registered locations with their new package directories")
    relocate.add_argument("paths", type=Path, nargs="+")
    listing = commands.add_parser("list")
    listing.add_argument("kind", nargs="?", choices=["kernel", "apps", "modules"])
    init = commands.add_parser("init", help="initialize an empty project, prompting for omitted selections")
    init.add_argument("directory", type=Path, nargs="?", default=Path.cwd())
    for option in ("kernel", "apps", "board", "config"):
        init.add_argument("--" + option)
    init.add_argument("--feature", action="append", default=[], help="include an optional published module")
    resolve = commands.add_parser("resolve", help="resolve a project's locked packages for CMake")
    resolve.add_argument("directory", type=Path)
    resolve.add_argument("--output", required=True, type=Path)
    resolve.add_argument("--bootstrap-nuttx")
    args = parser.parse_args()
    try:
        if args.command in ("register", "relocate"):
            registry.register(args.paths, relocate=args.command == "relocate")
        elif args.command == "list":
            for pkg in registry.packages():
                if args.kind in (None, pkg.kind):
                    print(f"{pkg.kind} {pkg.spec} ({pkg.display}) = {pkg.path}")
        elif args.command == "init":
            initialize(args)
        else:
            resolve_project(args)
    except (OSError, ValueError, KeyError, TypeError, EOFError, sqlite3.Error) as error:
        parser.exit(1, f"CSConfig {args.command}: {error}\n")


if __name__ == "__main__":
    main()
