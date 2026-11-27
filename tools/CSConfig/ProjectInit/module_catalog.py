"""Discover package manifests and select the module graph before configuring a product."""
from __future__ import annotations
from dataclasses import dataclass, field
from typing import TYPE_CHECKING
from pathlib import Path
import re
import runpy

if TYPE_CHECKING:
    from registry import Package

read_metadata = runpy.run_path(str(Path(__file__).resolve().parents[2] /
                                   "ModuleSdk/module_metadata.py"))["read_metadata"]


@dataclass(frozen=True)
class Module:
    manifest: Path
    data: dict
    package: Package | None = None
    name: str | None = None
    requires: dict = field(default_factory=dict)

    @property
    def root(self):
        return self.manifest.parent

    @property
    def target(self):
        return self.data["target"]

    @property
    def version(self):
        return self.data["version"]

    @property
    def kind(self):
        return self.data["kind"]

    @property
    def key(self):
        return f"{self.package.id}/{self.name}" if self.package else self.target


@dataclass(frozen=True)
class Board:
    key: str
    board: str
    config: str
    defconfig: Path
    module: Module | None


def _version(text):
    # CMake VERSION_LESS compares the numeric components of the package version.
    return tuple(map(int, re.match(r"\d+\.\d+\.\d+", text).group().split(".")))


def _release_order(text):
    # SemVer orders a final release after prereleases with the same numeric core.
    release, sep, prerelease = text.split("+", 1)[0].partition("-")
    parts = tuple((0, int(s)) if s.isdigit() else (1, s) for s in prerelease.split("."))
    return _version(release), not sep, parts, text


def _unique(items, selection):
    if len(items) == 1:
        return items[0]
    if not items:
        raise ValueError(f"No matching {selection}")
    raise ValueError(f"Ambiguous {selection}; select a manifest target explicitly: " +
                     ", ".join(item.key for item in items))


def _read_modules(manifests):
    modules = {}
    seen_paths = set()
    for manifest in manifests:
        path = Path(manifest).resolve()
        if path in seen_paths:
            continue
        seen_paths.add(path)
        if path.name != "module.json":
            raise ValueError(f"Expected a module.json manifest: {path}")
        try:
            module = Module(path, read_metadata(path))
        except (OSError, ValueError, TypeError, KeyError) as exc:
            raise ValueError(f"{path}: {exc}") from exc
        identity = (module.kind, module.target)
        if identity in modules:
            raise ValueError(f"{module.kind} {module.target} already exists at "
                             f"{modules[identity].manifest}; conflicting path: {path}")
        modules[identity] = module
    return list(modules.values())


def scan_modules(roots: list[Path]):
    """Scan explicitly registered directories, including single-package roots."""
    manifests = []
    for root in roots:
        root = Path(root).resolve()
        if not root.is_dir():
            raise ValueError(f"Module directory does not exist: {root}")
        paths = sorted(root.rglob("module.json"))
        if not paths:
            raise ValueError(f"No module.json in module directory: {root}")
        manifests.extend(paths)
    return _read_modules(manifests)


class Catalog:
    def __init__(self, nuttx_root: Path, manifests: list[Path] = (), *, published=None):
        self.nuttx_root = Path(nuttx_root).resolve(strict=True)
        self.modules = tuple(_read_modules(manifests) if published is None else published)

    def boards(self):
        found = []
        sim = self.nuttx_root / "boards/sim/sim/sim/configs"
        for path in sorted(sim.glob("*/defconfig")):
            if not any(line.lstrip().startswith("#include") for line in path.read_text(encoding="utf-8").splitlines()):
                config = path.parent.name
                found.append(Board(f"sim:{config}", "sim", config, path, None))
        for module in (m for m in self.modules if m.kind == "BOARD"):
            name = module.name or module.root.name
            for path in sorted((module.root / module.data["boardConfigRoot"]).glob("*/defconfig")):
                config = path.parent.name
                found.append(Board(f"{module.key}:{config}", name, config, path, module))
        return found

    def resolve(self, board_key, extra_modules=()):
        boards = self.boards()
        stable = [b for b in boards if b.key == board_key]
        board = _unique(stable or [b for b in boards if f"{b.board}:{b.config}" == board_key],
                        f"board {board_key!r}")
        order = []
        visiting = []
        done = set()
        packages = {}
        native_targets = {}
        targets = {}
        selected_packages = {}
        roots = [board.module] if board.module else []
        for key in extra_modules:
            roots.append(_unique([m for m in self.modules if m.key == key], f"module {key!r}"))

        for module in roots:
            if module.package:
                selected_packages[module.package.id] = module.package

        def visit(module):
            if module.package:
                selected_packages[module.package.id] = module.package
            prior = targets.setdefault(module.target, module)
            if prior.manifest != module.manifest:
                raise ValueError(f"CMake target {module.target} would refer to both {prior.manifest} and {module.manifest}")
            if module.key in visiting:
                raise ValueError("Module dependency cycle: " + " -> ".join(visiting + [module.key]))
            if module.key in done:
                return
            native = module.data["nativeTarget"]
            owner = native_targets.setdefault(native, module.key)
            if owner != module.key:
                raise ValueError(f"Native CMake target {native} is exported by both {owner} and {module.key}")
            if module.kind == "BOARD" and module != board.module:
                raise ValueError(f"Dependency graph includes another board: {module.key}")
            visiting.append(module.key)
            soc_deps = 0
            for dep in module.data["depends"]:
                target, package, minimum = dep["target"], dep["package"], dep["version"]
                previous = packages.setdefault(target, package)
                if previous != package:
                    raise ValueError(f"{target} requested via conflicting CMake packages: {previous}, {package}")
                candidates = [m for m in self.modules if m.target == target and
                              (module.kind != "BOARD" or m.kind != "BOARD")]
                provider = module.requires.get(target)
                if provider:
                    candidates = [m for m in candidates if m.package and m.package.id == provider["package"]
                                  and m.name == provider["id"] and
                                  ("version" not in provider or provider["version"] == m.package.version)]
                candidates = [m for m in candidates if not m.package or
                              selected_packages.get(m.package.id, m.package) == m.package]
                compatible = [m for m in candidates if _version(m.version) >= _version(minimum)]
                if compatible and all(m.package for m in compatible):
                    providers = {m.package.id for m in compatible}
                    if len(providers) == 1:
                        compatible = [max(compatible, key=lambda m: _release_order(m.package.version))]
                label = f"dependency of {module.key}: {package} {minimum} ({target})"
                if provider:
                    label += f" from {provider['package']}/{provider['id']}"
                    if "version" in provider:
                        label += f"@{provider['version']}"
                if candidates and not compatible:
                    raise ValueError(f"No compatible {label}; available: " +
                                     ", ".join(f"{m.key} {m.version}" for m in candidates))
                child = _unique(compatible, label)
                if child.kind == "SOC":
                    soc_deps += 1
                # module.json exports target, while the package name comes from CMake.
                # Source collections can also contain manifests without a built package Config.
                exports = {m.group(1) for p in child.root.rglob("*.cmake*")
                           if (m := re.fullmatch(r"([A-Za-z]\w*?)(?:-config|Config)\.cmake(?:\.in)?", p.name))
                           and not m.group(1).endswith("Build")
                           and any(tag in p.read_text(encoding="utf-8") for tag in
                                   ("_module_package_config", "nuttx_sdk_register_module("))}
                if exports and package.casefold() not in {p.casefold() for p in exports}:
                    raise ValueError(f"{label}: {child.key} exports {sorted(exports)}")
                visit(child)
            if module.kind == "BOARD" and soc_deps != 1:
                raise ValueError(f"BOARD {module.key} must depend on exactly one SOC, found {soc_deps}")
            visiting.pop()
            done.add(module.key)
            order.append(module)

        for module in roots:
            visit(module)
        return board, order
