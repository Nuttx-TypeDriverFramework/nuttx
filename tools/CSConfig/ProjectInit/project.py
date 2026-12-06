#!/usr/bin/env python3
"""Register publisher packages, initialize portable projects, and resolve build inputs."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sqlite3
import tempfile

import registry
from module_catalog import Catalog, MODULE_ID_RE, PACKAGE_ID_RE, VERSION_RE, scan_modules

SELECTION = "csconfig-project.json"
ALLOWED_PROJECT_KEYS = {"kernel", "apps", "packages", "board", "features"}


def choose(label: str, choices: list[tuple[str, object]]):
    if not choices:
        raise ValueError(f"No candidates for {label}")
    print(label)
    for i, (title, _) in enumerate(choices, 1):
        print(f"  {i}. {title}")
    value = input("Number: ").strip()
    if not value.isascii() or not value.isdigit() or not 1 <= int(value) <= len(choices):
        raise ValueError(f"invalid selection: {value}")
    return choices[int(value) - 1][1]


def unique(candidates, label: str):
    if len(candidates) != 1:
        raise ValueError(f"{'Ambiguous' if candidates else 'Unregistered'} {label}")
    return candidates[0]


def pick_package(packages: list[registry.Package], kind: str, spec: str | None) -> registry.Package:
    available = [p for p in packages if p.kind == kind]
    if spec is None:
        return choose(
            "Kernel" if kind == "kernel" else "Applications",
            [(f"{p.display} ({p.spec})", p) for p in available],
        )
    return unique([p for p in available if spec in (p.id, p.spec)], f"{kind} package {spec!r}")


def parse_package_pin(pin: object, label: str) -> tuple[str, str]:
    if not isinstance(pin, dict) or set(pin) != {"id", "version"}:
        raise ValueError(f"expected {label} as {{\"id\", \"version\"}}, got {pin!r}")
    pkg_id, pkg_ver = pin["id"], pin["version"]
    if not isinstance(pkg_id, str) or not PACKAGE_ID_RE.fullmatch(pkg_id) or not isinstance(pkg_ver, str) or not VERSION_RE.fullmatch(pkg_ver):
        raise ValueError(f"invalid {label} pin {pin!r}")
    return pkg_id, pkg_ver


def get_pin(packages: list[registry.Package], kind: str, pkg_id: str, pkg_ver: str) -> registry.Package:
    return unique(
        [p for p in packages if p.kind == kind and p.id == pkg_id and p.version == pkg_ver],
        f"{kind} package {pkg_id}@{pkg_ver}",
    )


def published_catalog(kernel: registry.Package, apps: registry.Package, packages: list[registry.Package]) -> Catalog:
    registry.load(kernel)
    registry.load(apps)
    modules = [m for p in packages for m in registry.load(p)]
    return Catalog(kernel.path, published=modules, kernel_id=kernel.id)


def _match_canonical_or_shorthand(items, spec: str, label: str):
    """Match items of (owner_pkg, canonical_id, slug, dir_name) by exact or unambiguous shorthand."""
    exact_ver = [
        item for item in items
        if spec in (f"{item[1]}@{item[0].version}", f"{item[0].spec}/{item[2]}")
    ]
    if exact_ver:
        return unique(exact_ver, f"{label} {spec!r}")

    exact_id = [item for item in items if spec == item[1]]
    if exact_id:
        return unique(exact_id, f"{label} {spec!r} (use <id>@<version> to disambiguate package version)")

    shorthand = [item for item in items if spec in (item[2], item[3])]
    return unique(shorthand, f"{label} {spec!r} (specify canonical <PackageId>.<ModuleName>)")


def pick_board(boards, kernel: registry.Package, spec: str | None):
    seen: dict[tuple[registry.Package, str], tuple[registry.Package, str, str, str]] = {}
    for b in boards:
        owner = b.module.package if b.module is not None else kernel
        assert owner is not None
        seen.setdefault((owner, b.id), (owner, b.id, b.slug, b.dir_name))
    items = list(seen.values())
    if spec is None:
        return choose("Board", [(f"{bid} ({owner.display}, {owner.spec})", (owner, bid)) for owner, bid, _, _ in items])
    owner, bid, _, _ = _match_canonical_or_shorthand(items, spec, "board")
    return owner, bid


def pick_feature(catalog: Catalog, spec: str):
    items = [
        (m.package, m.id, m.slug, m.root.name)
        for m in catalog.modules
        if m.kind not in ("board", "soc") and m.package is not None
    ]
    owner, mid, _, _ = _match_canonical_or_shorthand(items, spec, "feature")
    return owner, mid


def pin_packages(owners: list[registry.Package], kernel: registry.Package) -> dict[str, registry.Package]:
    pins: dict[str, registry.Package] = {}
    for pkg in owners:
        if pkg == kernel:
            continue
        if pins.setdefault(pkg.id, pkg) != pkg:
            raise ValueError(f"multiple versions requested for {pkg.id}")
    return pins


def _board_input_dict(board, closure=()) -> dict:
    entry: dict = {
        "id": board.id,
        "profile": board.profile,
        "baseline": str(board.baseline),
        "module": board.module.id if board.module is not None else None,
    }
    if board.module is not None:
        p = board.module.paths
        if p.device_tree_author is not None:
            entry["deviceTreeAuthor"] = str(p.device_tree_author)
        if p.configs_dir is not None:
            entry["configsDir"] = str(p.configs_dir)
        soc_ld = next((m.paths.linker_script for m in closure if m.kind == "soc" and m.paths.linker_script is not None), None)
        effective_ld = p.linker_script or soc_ld
        if effective_ld is not None:
            entry["linkerScript"] = str(effective_ld)
        entry["toolchainFile"] = str(p.toolchain_file) if p.toolchain_file is not None else None
    return entry


def resolve_graph(
    kernel: registry.Package,
    apps: registry.Package,
    catalog: Catalog,
    board_owner: registry.Package,
    board_id: str,
    profile: str,
    features: list[tuple[registry.Package, str]],
) -> dict:
    feature_ids = [mid for _, mid in features]
    for fid in feature_ids:
        if not any(m.id == fid and m.kind not in ("board", "soc") for m in catalog.modules):
            raise ValueError(f"unknown optional feature {fid!r}")

    board, closure = catalog.resolve(f"{board_id}:{profile}", feature_ids)
    actual_owner = board.module.package if board.module is not None else kernel
    if actual_owner != board_owner:
        raise ValueError(f"board {board_id} was not published by {board_owner.spec}")

    pkg_map = dict(sorted({m.package.id: m.package.version for m in closure if m.package is not None}.items()))
    project: dict = {
        "kernel": kernel.pin,
        "apps": apps.pin,
        "packages": pkg_map,
        "board": {"id": board.id, "profile": profile},
    }
    if feature_ids:
        project["features"] = feature_ids

    return {
        "project": project,
        "nuttxRoot": str(kernel.path),
        "appsRoot": str(apps.path),
        "board": _board_input_dict(board, closure),
        "modules": [m.to_input_dict() for m in closure],
    }


def _write_json_if_changed(output_path: Path, payload: dict) -> None:
    content = json.dumps(payload, ensure_ascii=False, indent=2) + "\n"
    encoded = content.encode("utf-8")
    if output_path.is_file() and output_path.read_bytes() == encoded:
        return
    output_path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output_path.parent, delete=False) as tmp:
        temporary = Path(tmp.name)
    try:
        temporary.write_bytes(encoded)
        temporary.replace(output_path)
    finally:
        temporary.unlink(missing_ok=True)


def initialize(args) -> None:
    destination = args.directory.expanduser().resolve()
    if destination.exists() and (not destination.is_dir() or any(destination.iterdir())):
        raise ValueError(f"choose an empty project directory: {destination}")
    packages = registry.packages()
    kernel = pick_package(packages, "kernel", args.kernel)
    apps = pick_package(packages, "apps", args.apps)
    sources = [p for p in packages if p.kind == "modules"]
    catalog = published_catalog(kernel, apps, sources)
    boards = catalog.boards()
    board_owner, board_id = pick_board(boards, kernel, args.board)
    profiles = [
        b.profile
        for b in boards
        if (b.module.package if b.module is not None else kernel) == board_owner and b.id == board_id
    ]
    profile = args.config or choose("Configuration", [(c, c) for c in profiles])
    features = [pick_feature(catalog, spec) for spec in args.feature]
    features = list(dict.fromkeys(features))

    selected_pkgs = pin_packages([board_owner, *(pkg for pkg, _ in features)], kernel)
    filtered_modules = [
        m for m in catalog.modules
        if m.package is None or selected_pkgs.get(m.package.id, m.package) == m.package
    ]
    filtered_catalog = Catalog(kernel.path, published=filtered_modules, kernel_id=kernel.id)
    project = resolve_graph(kernel, apps, filtered_catalog, board_owner, board_id, profile, features)["project"]

    cmake_template = Path(__file__).with_name("Project.cmake.in").read_text(encoding="utf-8").replace("\r\n", "\n")
    files = {
        SELECTION: (json.dumps(project, indent=2, ensure_ascii=False) + "\n").encode("utf-8"),
        "CMakeLists.txt": cmake_template.encode("utf-8"),
    }
    destination.mkdir(parents=True, exist_ok=True)
    created: list[Path] = []
    try:
        for filename, raw_bytes in files.items():
            path = destination / filename
            with path.open("xb") as output:
                created.append(path)
                output.write(raw_bytes)
    except OSError:
        for path in created:
            path.unlink(missing_ok=True)
        raise
    print(f"Initialized {destination} for {board_id}:{profile}")
    print(f'cmake -S "{destination}" -B "{destination / "build"}" -G Ninja')


def _resolve_in_tree(repo_root: Path, board_spec: str, output_path: Path) -> None:
    repo = repo_root.expanduser().resolve(strict=True)
    nuttx_root = (repo / "nuttx").resolve(strict=True)
    apps_root = (repo / "apps").resolve(strict=True)
    if not (nuttx_root / "CSConfig.cs").is_file() or not apps_root.is_dir():
        raise ValueError(f"invalid repository root: {repo}")

    kernel_id: str | None = None
    kernel_manifest = nuttx_root / registry.MANIFEST
    if kernel_manifest.is_file():
        kernel_pkg, _ = registry.read_package(nuttx_root)
        kernel_id = kernel_pkg.id

    modules_root = repo / "modules"
    modules = []
    if modules_root.is_dir():
        has_manifests = any(
            p for p in modules_root.rglob("module.json")
            if not any(part.lower() in ("bin", "obj") for part in p.relative_to(modules_root).parts[:-1])
        )
        if has_manifests:
            modules = scan_modules([modules_root])

    if ":" in board_spec:
        board_part, profile = board_spec.split(":", 1)
    else:
        board_part, profile = board_spec, "nsh"
    if not board_part or not profile:
        raise ValueError(f"invalid board specification {board_spec!r}")

    catalog = Catalog(nuttx_root, published=modules, kernel_id=kernel_id)
    board, closure = catalog.resolve(f"{board_part}:{profile}")

    data = {
        "project": None,
        "nuttxRoot": str(nuttx_root),
        "appsRoot": str(apps_root),
        "board": _board_input_dict(board, closure),
        "modules": [m.to_input_dict() for m in closure],
    }
    if output_path.name != "csconfig-inputs.json":
        raise ValueError("output file must be named csconfig-inputs.json")
    _write_json_if_changed(output_path, data)


def resolve_project(args) -> None:
    if args.repo_root is not None:
        if not args.board:
            raise ValueError("--board is required with --repo-root")
        _resolve_in_tree(args.repo_root, args.board, args.output)
        return

    if args.directory is None:
        raise ValueError("specify a project directory or --repo-root")

    path = args.directory / SELECTION
    project = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(project, dict):
        raise ValueError(f"invalid portable project object in {path}")
    if "formatVersion" in project:
        raise ValueError(f"legacy 'formatVersion' is forbidden in {path}; re-initialize the project")
    unknown = sorted(project.keys() - ALLOWED_PROJECT_KEYS)
    missing = sorted({"kernel", "apps", "board"} - project.keys())
    if unknown or missing:
        raise ValueError(f"invalid portable project keys in {path}: missing {missing}, unknown {unknown}")

    packages = registry.packages()
    k_id, k_ver = parse_package_pin(project["kernel"], "kernel")
    a_id, a_ver = parse_package_pin(project["apps"], "apps")
    kernel = get_pin(packages, "kernel", k_id, k_ver)
    apps = get_pin(packages, "apps", a_id, a_ver)
    if args.bootstrap_nuttx and Path(args.bootstrap_nuttx).resolve() != kernel.path:
        raise ValueError("CMake resolved a different NuttX package path")

    raw_pkgs = project.get("packages", {})
    if not isinstance(raw_pkgs, dict):
        raise ValueError("packages must be an object mapping '<PackageId>': '<version>'")
    sources: list[registry.Package] = []
    for pkg_id, pkg_ver in raw_pkgs.items():
        if not isinstance(pkg_id, str) or not PACKAGE_ID_RE.fullmatch(pkg_id):
            raise ValueError(f"invalid package id {pkg_id!r} in packages map")
        if not isinstance(pkg_ver, str) or not VERSION_RE.fullmatch(pkg_ver):
            raise ValueError(f"invalid version {pkg_ver!r} for package {pkg_id!r}")
        sources.append(get_pin(packages, "modules", pkg_id, pkg_ver))

    owners = {p.id: p for p in [kernel, apps, *sources]}
    if len(owners) != len(sources) + 2:
        raise ValueError("duplicate package id across kernel, apps, and packages")
    module_owners = {p.id: p for p in sources}

    raw_board = project["board"]
    if not isinstance(raw_board, dict) or set(raw_board) != {"id", "profile"}:
        raise ValueError(f"invalid board selection {raw_board!r}; expected {{\"id\", \"profile\"}}")
    board_id, profile = raw_board["id"], raw_board["profile"]
    if not isinstance(board_id, str) or not isinstance(profile, str) or not profile.strip() or ":" in profile:
        raise ValueError(f"invalid board id or profile in {raw_board!r}")
    board_match = MODULE_ID_RE.fullmatch(board_id)
    if not board_match:
        raise ValueError(f"invalid canonical board id {board_id!r}; expected <PackageId>.<ModuleName>")
    board_pkg_id, board_slug = board_match.group(1), board_match.group(2)
    if board_pkg_id == kernel.id:
        if board_slug != "sim":
            raise ValueError(f"kernel namespace {kernel.id!r} only provides built-in board '{kernel.id}.sim'")
        board_owner = kernel
    elif board_pkg_id in module_owners:
        board_owner = module_owners[board_pkg_id]
    else:
        raise ValueError(f"unlocked package {board_pkg_id!r} for board {board_id!r}")

    feature_pairs: list[tuple[registry.Package, str]] = []
    if "features" in project:
        raw_features = project["features"]
        if not isinstance(raw_features, list) or not raw_features:
            raise ValueError("features must be a non-empty string array when present")
        seen_features: set[str] = set()
        for feat in raw_features:
            if not isinstance(feat, str) or not MODULE_ID_RE.fullmatch(feat) or feat in seen_features:
                raise ValueError(f"invalid or duplicate feature id {feat!r}")
            seen_features.add(feat)
            feat_pkg = feat.split(".", 1)[0]
            if feat_pkg not in module_owners:
                raise ValueError(f"unlocked package {feat_pkg!r} for feature {feat!r}")
            feature_pairs.append((module_owners[feat_pkg], feat))

    catalog = published_catalog(kernel, apps, sources)
    data = resolve_graph(kernel, apps, catalog, board_owner, board_id, profile, feature_pairs)
    if set(data["project"]["packages"].keys()) != set(raw_pkgs.keys()):
        raise ValueError("locked packages differ from the selected dependency graph")
    normalized_project: dict = {
        "kernel": kernel.pin,
        "apps": apps.pin,
        "packages": dict(sorted(raw_pkgs.items())),
        "board": {"id": board_id, "profile": profile},
    }
    if feature_pairs:
        normalized_project["features"] = [fid for _, fid in feature_pairs]
    data["project"] = normalized_project

    if args.output.name != "csconfig-inputs.json" or args.output.parent.resolve() == args.directory.resolve():
        raise ValueError("write csconfig-inputs.json in a separate build directory")
    _write_json_if_changed(args.output, data)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)

    reg_cmd = commands.add_parser("register", help="register one or more publisher package directories")
    reg_cmd.add_argument("paths", type=Path, nargs="+")

    reloc_cmd = commands.add_parser("relocate", help="replace missing registered locations with their new package directories")
    reloc_cmd.add_argument("paths", type=Path, nargs="+")

    unreg_cmd = commands.add_parser("unregister", help="remove one or more <id>@<version> packages from the registry")
    unreg_cmd.add_argument("specs", nargs="+")

    listing = commands.add_parser("list", help="list registered packages (and optionally their modules from disk)")
    listing.add_argument("kind", nargs="?", choices=["kernel", "apps", "modules"])
    listing.add_argument("--modules", action="store_true", help="also list modules declared by each package")

    init = commands.add_parser("init", help="initialize an empty project, prompting for omitted selections")
    init.add_argument("directory", type=Path, nargs="?", default=Path.cwd())
    for option in ("kernel", "apps", "board", "config"):
        init.add_argument("--" + option)
    init.add_argument("--feature", action="append", default=[], help="include an optional published module")

    resolve = commands.add_parser("resolve", help="resolve a project's locked packages or an in-tree board for CMake/CSConfig")
    resolve.add_argument("directory", type=Path, nargs="?")
    resolve.add_argument("--output", required=True, type=Path)
    resolve.add_argument("--bootstrap-nuttx")
    resolve.add_argument("--repo-root", type=Path, help="resolve an in-tree monorepo board without SQLite registry")
    resolve.add_argument("--board", help="board[:profile] selector for --repo-root mode")

    args = parser.parse_args()
    try:
        if args.command in ("register", "relocate"):
            registry.register(args.paths, relocate=args.command == "relocate")
        elif args.command == "unregister":
            registry.unregister(args.specs)
        elif args.command == "list":
            for pkg in registry.packages():
                if args.kind in (None, pkg.kind):
                    print(f"{pkg.kind} {pkg.spec} ({pkg.display}) = {pkg.path}")
                    if args.modules and pkg.kind == "modules":
                        for mod in registry.load(pkg):
                            print(f"  {mod.id} ({mod.kind} {mod.version}) = {mod.root}")
        elif args.command == "init":
            initialize(args)
        else:
            resolve_project(args)
    except (OSError, ValueError, KeyError, TypeError, EOFError, sqlite3.Error) as error:
        parser.exit(1, f"CSConfig {args.command}: {error}\n")


if __name__ == "__main__":
    main()
