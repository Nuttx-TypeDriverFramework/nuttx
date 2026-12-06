"""Discover module manifests and select the module graph before configuring a product."""
from __future__ import annotations

from dataclasses import dataclass
import json
from pathlib import Path, PurePath
import re
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from registry import Package

PACKAGE_ID_RE = re.compile(r"^[A-Za-z][A-Za-z0-9_-]*$")
MODULE_ID_RE = re.compile(r"^([A-Za-z][A-Za-z0-9_-]*)\.([A-Za-z][A-Za-z0-9_-]*)$")
VERSION_RE = re.compile(r"^[0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$")
DEPENDENCY_RE = re.compile(
    r"^([A-Za-z][A-Za-z0-9_-]*\.[A-Za-z][A-Za-z0-9_-]*)"
    r"(?:\s+>=\s*([0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?))?$"
)

VALID_KINDS = ("soc", "board", "driver", "service")
COMMON_REQUIRED = {"id", "kind"}
COMMON_OPTIONAL = {"depends", "nativeDir", "includeDir", "hostDir"}
SOC_OPTIONAL = {"deviceTreeRoot", "linkerScript"}
BOARD_OPTIONAL = {"deviceTreeAuthor", "configsDir", "linkerScript", "toolchainFile"}


def _fail(message: str) -> None:
    raise ValueError("module.json: " + message)


def _checked_rel_path(root: Path, value: object, path_kind: str, context: str) -> Path:
    if not isinstance(value, str) or not value or PurePath(value).is_absolute() or ".." in PurePath(value).parts:
        _fail(f"{context} must be a module-relative path")
    resolved = (root / value).resolve(strict=True)
    if not resolved.is_relative_to(root):
        _fail(f"{context} escapes module root: {value}")
    if path_kind == "file" and not resolved.is_file():
        _fail(f"{context} must be an existing file: {value}")
    if path_kind == "dir" and not resolved.is_dir():
        _fail(f"{context} must be an existing directory: {value}")
    return resolved


def _optional_convention_dir(root: Path, data: dict, key: str, default_rel: str) -> Path | None:
    if key in data:
        return _checked_rel_path(root, data[key], "dir", key)
    candidate = root / default_rel
    if candidate.is_dir():
        resolved = candidate.resolve(strict=True)
        if not resolved.is_relative_to(root):
            _fail(f"{key} escapes module root: {default_rel}")
        return resolved
    return None


def _optional_convention_file(root: Path, data: dict, key: str, default_rel: str) -> Path | None:
    if key in data:
        return _checked_rel_path(root, data[key], "file", key)
    candidate = root / default_rel
    if candidate.is_file():
        resolved = candidate.resolve(strict=True)
        if not resolved.is_relative_to(root):
            _fail(f"{key} escapes module root: {default_rel}")
        return resolved
    return None


def _discover_owning_package_version(module_root: Path) -> str:
    """Walk upward to inherit version from the owning csconfig-package.json when scanning standalone."""
    for directory in (module_root, *module_root.parents):
        pkg_manifest = directory / "csconfig-package.json"
        if pkg_manifest.is_file():
            try:
                raw = json.loads(pkg_manifest.read_text(encoding="utf-8-sig"))
                ver = raw.get("version") if isinstance(raw, dict) else None
                if isinstance(ver, str) and VERSION_RE.fullmatch(ver):
                    return ver
            except (OSError, ValueError):
                pass
            break
    return "0.0.0"


@dataclass(frozen=True)
class Dependency:
    id: str
    minimum_version: str | None = None

    def format(self) -> str:
        return f"{self.id} >={self.minimum_version}" if self.minimum_version else self.id


@dataclass(frozen=True)
class ResolvedPaths:
    native_dir: Path | None = None
    include_dir: Path | None = None
    host_dir: Path | None = None
    device_tree_root: Path | None = None
    device_tree_author: Path | None = None
    configs_dir: Path | None = None
    linker_script: Path | None = None
    toolchain_file: Path | None = None
    csconfig: Path | None = None


def read_metadata(path: Path) -> tuple[dict, tuple[Dependency, ...], ResolvedPaths]:
    """Validate a module.json manifest and resolve convention/overridden paths."""
    manifest = Path(path).resolve(strict=True)
    root = manifest.parent
    data = json.loads(manifest.read_text(encoding="utf-8-sig"))
    if not isinstance(data, dict):
        _fail("top-level JSON value must be an object")

    kind = data.get("kind")
    if kind not in VALID_KINDS:
        _fail(f"unsupported kind {kind!r}; expected one of {', '.join(VALID_KINDS)}")

    extra = SOC_OPTIONAL if kind == "soc" else BOARD_OPTIONAL if kind == "board" else set()
    required = COMMON_REQUIRED | ({"depends"} if kind == "board" else set())
    allowed = COMMON_REQUIRED | COMMON_OPTIONAL | extra
    missing = sorted(required - data.keys())
    unknown = sorted(data.keys() - allowed)
    if missing or unknown:
        _fail(f"invalid keys: missing {missing}, unknown {unknown}")

    mod_id = data["id"]
    if not isinstance(mod_id, str) or not MODULE_ID_RE.fullmatch(mod_id):
        _fail(f"invalid canonical module id {mod_id!r}; expected <PackageId>.<ModuleName>")

    raw_depends = data.get("depends", [])
    if not isinstance(raw_depends, list):
        _fail("depends must be a string array")
    deps: list[Dependency] = []
    seen_deps: set[str] = set()
    for idx, entry in enumerate(raw_depends):
        if not isinstance(entry, str):
            _fail(f"depends[{idx}] must be a string '<PackageId>.<ModuleName>' with optional ' >=<version>'")
        match = DEPENDENCY_RE.fullmatch(entry.strip())
        if not match:
            _fail(f"depends[{idx}] has invalid syntax: {entry!r}")
        dep_id, min_ver = match.group(1), match.group(2)
        if dep_id == mod_id:
            _fail(f"depends[{idx}] cannot reference self ({mod_id})")
        if dep_id in seen_deps:
            _fail(f"depends[{idx}] duplicates dependency {dep_id}")
        seen_deps.add(dep_id)
        deps.append(Dependency(dep_id, min_ver))

    if kind == "board" and not deps:
        _fail("board module must depend on at least one module (including its soc)")

    csconfig_path = (root / "CSConfig.cs").resolve() if (root / "CSConfig.cs").is_file() else None

    if kind == "soc":
        native_dir = _checked_rel_path(root, data.get("nativeDir", "native/chip"), "dir", "nativeDir")
        if not (native_dir / "CMakeLists.txt").is_file():
            _fail(f"soc nativeDir must contain CMakeLists.txt: {native_dir}")
        include_dir = _checked_rel_path(root, data.get("includeDir", "native/include"), "dir", "includeDir")
        host_dir = _checked_rel_path(root, data.get("hostDir", "host"), "dir", "hostDir")
        dt_root = _checked_rel_path(root, data.get("deviceTreeRoot", "devicetree"), "dir", "deviceTreeRoot")
        linker_script = _optional_convention_file(root, data, "linkerScript", "native/scripts/flash.ld")
        paths = ResolvedPaths(
            native_dir=native_dir,
            include_dir=include_dir,
            host_dir=host_dir,
            device_tree_root=dt_root,
            linker_script=linker_script,
            csconfig=csconfig_path,
        )
    elif kind == "driver":
        native_dir = _checked_rel_path(root, data.get("nativeDir", "."), "dir", "nativeDir")
        if not (native_dir / "CMakeLists.txt").is_file():
            _fail(f"driver nativeDir must contain CMakeLists.txt: {native_dir}")
        include_dir = _optional_convention_dir(root, data, "includeDir", "native/include")
        host_dir = _optional_convention_dir(root, data, "hostDir", "host")
        paths = ResolvedPaths(
            native_dir=native_dir,
            include_dir=include_dir,
            host_dir=host_dir,
            csconfig=csconfig_path,
        )
    elif kind == "service":
        native_dir: Path | None
        if "nativeDir" in data:
            native_dir = _checked_rel_path(root, data["nativeDir"], "dir", "nativeDir")
            if not (native_dir / "CMakeLists.txt").is_file():
                _fail(f"service nativeDir must contain CMakeLists.txt: {native_dir}")
        elif (root / "CMakeLists.txt").is_file():
            native_dir = root
        else:
            native_dir = None
        include_dir = _optional_convention_dir(root, data, "includeDir", "native/include")
        host_dir = _optional_convention_dir(root, data, "hostDir", "host")
        paths = ResolvedPaths(
            native_dir=native_dir,
            include_dir=include_dir,
            host_dir=host_dir,
            csconfig=csconfig_path,
        )
    else:  # board
        dt_author = _checked_rel_path(root, data.get("deviceTreeAuthor", "devicetree/board.cs"), "file", "deviceTreeAuthor")
        configs_dir = _checked_rel_path(root, data.get("configsDir", "configs"), "dir", "configsDir")
        if not any(configs_dir.glob("*.csconfig")):
            _fail(f"board configsDir must contain at least one *.csconfig baseline: {configs_dir}")
        linker_script = _optional_convention_file(root, data, "linkerScript", "native/scripts/flash.ld")
        toolchain_file = (
            _checked_rel_path(root, data["toolchainFile"], "file", "toolchainFile")
            if "toolchainFile" in data
            else None
        )
        include_dir = _optional_convention_dir(root, data, "includeDir", "native/include")
        host_dir = _optional_convention_dir(root, data, "hostDir", "host")
        if "nativeDir" in data:
            native_dir = _checked_rel_path(root, data["nativeDir"], "dir", "nativeDir")
            if not (native_dir / "CMakeLists.txt").is_file():
                _fail(f"board nativeDir must contain CMakeLists.txt: {native_dir}")
        elif (root / "CMakeLists.txt").is_file():
            native_dir = root
        else:
            native_dir = None
        paths = ResolvedPaths(
            native_dir=native_dir,
            include_dir=include_dir,
            host_dir=host_dir,
            device_tree_author=dt_author,
            configs_dir=configs_dir,
            linker_script=linker_script,
            toolchain_file=toolchain_file,
            csconfig=csconfig_path,
        )

    return data, tuple(deps), paths


@dataclass(frozen=True)
class Module:
    manifest: Path
    data: dict
    depends: tuple[Dependency, ...]
    paths: ResolvedPaths
    package: Package | None = None
    inherited_version: str = "0.0.0"

    @property
    def root(self) -> Path:
        return self.manifest.parent

    @property
    def id(self) -> str:
        return self.data["id"]

    @property
    def package_id(self) -> str:
        return self.id.split(".", 1)[0]

    @property
    def slug(self) -> str:
        return self.id.split(".", 1)[1]

    @property
    def version(self) -> str:
        return self.package.version if self.package is not None else self.inherited_version

    @property
    def kind(self) -> str:
        return self.data["kind"]

    @property
    def cmake_target(self) -> str:
        if self.kind == "soc":
            return "arch"
        if self.kind == "board":
            return "board"
        return self.id.replace(".", "::", 1)

    def to_input_dict(self) -> dict:
        entry: dict = {
            "id": self.id,
            "kind": self.kind,
            "version": self.version,
            "root": str(self.root),
            "manifest": str(self.manifest),
            "cmakeTarget": self.cmake_target,
        }
        if self.package is not None:
            entry["package"] = self.package.pin
        if self.paths.native_dir is not None:
            entry["nativeDir"] = str(self.paths.native_dir)
        if self.paths.include_dir is not None:
            entry["includeDir"] = str(self.paths.include_dir)
        if self.paths.host_dir is not None:
            entry["hostDir"] = str(self.paths.host_dir)
        if self.paths.device_tree_root is not None:
            entry["deviceTreeRoot"] = str(self.paths.device_tree_root)
        if self.paths.device_tree_author is not None:
            entry["deviceTreeAuthor"] = str(self.paths.device_tree_author)
        if self.paths.configs_dir is not None:
            entry["configsDir"] = str(self.paths.configs_dir)
        if self.paths.linker_script is not None:
            entry["linkerScript"] = str(self.paths.linker_script)
        if self.paths.toolchain_file is not None:
            entry["toolchainFile"] = str(self.paths.toolchain_file)
        if self.paths.csconfig is not None:
            entry["csconfig"] = str(self.paths.csconfig)
        return entry


@dataclass(frozen=True)
class Board:
    id: str
    profile: str
    baseline: Path
    module: Module | None

    @property
    def key(self) -> str:
        return f"{self.id}:{self.profile}"

    @property
    def slug(self) -> str:
        return self.id.split(".", 1)[1] if "." in self.id else self.id

    @property
    def dir_name(self) -> str:
        return self.module.root.name if self.module else "sim"


def _version(text: str) -> tuple[int, ...]:
    return tuple(map(int, re.match(r"\d+\.\d+\.\d+", text).group().split(".")))


def _release_order(text: str):
    release, sep, prerelease = text.split("+", 1)[0].partition("-")
    parts = tuple((0, int(s)) if s.isdigit() else (1, s) for s in prerelease.split("."))
    return _version(release), not sep, parts, text


def _unique(items, selection: str):
    if len(items) == 1:
        return items[0]
    if not items:
        raise ValueError(f"No matching {selection}")
    labels = [item.key if isinstance(item, Board) else item.id for item in items]
    raise ValueError(f"Ambiguous {selection}; specify canonical ID explicitly: " + ", ".join(labels))


def _read_modules(manifests: list[Path]) -> list[Module]:
    modules: dict[str, Module] = {}
    seen_paths: set[Path] = set()
    for manifest in manifests:
        path = Path(manifest).resolve()
        if path in seen_paths:
            continue
        seen_paths.add(path)
        if path.name != "module.json":
            raise ValueError(f"Expected a module.json manifest: {path}")
        try:
            data, deps, paths = read_metadata(path)
            inherited_ver = _discover_owning_package_version(path.parent)
            module = Module(path, data, deps, paths, inherited_version=inherited_ver)
        except (OSError, ValueError, TypeError, KeyError) as exc:
            raise ValueError(f"{path}: {exc}") from exc
        if module.id in modules:
            raise ValueError(
                f"Module {module.id} already exists at {modules[module.id].manifest}; conflicting path: {path}"
            )
        modules[module.id] = module
    return list(modules.values())


def scan_modules(roots: list[Path]) -> list[Module]:
    """Scan explicitly given directories for module.json manifests."""
    manifests: list[Path] = []
    for root in roots:
        root = Path(root).resolve()
        if not root.is_dir():
            raise ValueError(f"Module directory does not exist: {root}")
        paths = sorted(
            p for p in root.rglob("module.json")
            if not any(part.lower() in ("bin", "obj") for part in p.relative_to(root).parts[:-1])
        )
        if not paths:
            raise ValueError(f"No module.json in module directory: {root}")
        manifests.extend(paths)
    return _read_modules(manifests)


class Catalog:
    def __init__(
        self,
        nuttx_root: Path,
        manifests: list[Path] = (),
        *,
        published: list[Module] | None = None,
        kernel_id: str | None = None,
    ):
        self.nuttx_root = Path(nuttx_root).resolve(strict=True)
        self.kernel_id = kernel_id
        self.modules = tuple(_read_modules(list(manifests)) if published is None else published)

    def boards(self) -> list[Board]:
        found: list[Board] = []
        sim = self.nuttx_root / "boards/sim/sim/sim/configs"
        sim_id = f"{self.kernel_id}.sim" if self.kernel_id else "sim"
        if sim.is_dir():
            for path in sorted(sim.glob("*/defconfig")):
                if not any(line.lstrip().startswith("#include") for line in path.read_text(encoding="utf-8").splitlines()):
                    profile = path.parent.name
                    found.append(Board(sim_id, profile, path, None))
        for module in (m for m in self.modules if m.kind == "board"):
            assert module.paths.configs_dir is not None
            for path in sorted(module.paths.configs_dir.glob("*.csconfig")):
                profile = path.stem
                found.append(Board(module.id, profile, path, module))
        return found

    def resolve(self, board_key: str, extra_modules=()) -> tuple[Board, list[Module]]:
        boards = self.boards()
        exact = [b for b in boards if b.key == board_key]
        if exact:
            board = _unique(exact, f"board {board_key!r}")
        else:
            shorthand = [
                b for b in boards
                if f"{b.slug}:{b.profile}" == board_key or f"{b.dir_name}:{b.profile}" == board_key
            ]
            board = _unique(shorthand, f"board {board_key!r}")

        order: list[Module] = []
        visiting: list[str] = []
        done: set[str] = set()
        resolved_by_id: dict[str, Module] = {}
        cmake_targets: dict[str, str] = {}
        selected_packages: dict[str, Package] = {}

        roots: list[Module] = [board.module] if board.module else []
        for mod_id in extra_modules:
            roots.append(_unique([m for m in self.modules if m.id == mod_id], f"module {mod_id!r}"))

        for module in roots:
            if module.package is not None:
                prior_pkg = selected_packages.setdefault(module.package.id, module.package)
                if prior_pkg != module.package:
                    raise ValueError(f"Multiple versions selected for package {module.package.id}")

        def visit(module: Module) -> None:
            if module.package is not None:
                prior_pkg = selected_packages.setdefault(module.package.id, module.package)
                if prior_pkg != module.package:
                    raise ValueError(f"Multiple versions selected for package {module.package.id}")
            prior = resolved_by_id.setdefault(module.id, module)
            if prior.manifest != module.manifest:
                raise ValueError(f"Module {module.id} resolved to both {prior.manifest} and {module.manifest}")
            if module.id in visiting:
                raise ValueError("Module dependency cycle: " + " -> ".join(visiting + [module.id]))
            if module.id in done:
                return
            if module.kind == "board" and module != board.module:
                raise ValueError(f"Dependency graph includes another board: {module.id}")
            if module.kind in ("driver", "service"):
                owner = cmake_targets.setdefault(module.cmake_target, module.id)
                if owner != module.id:
                    raise ValueError(f"CMake target {module.cmake_target} exported by both {owner} and {module.id}")

            visiting.append(module.id)
            soc_deps = 0
            for dep in module.depends:
                candidates = [
                    m for m in self.modules
                    if m.id == dep.id and (module.kind != "board" or m.kind != "board")
                ]
                candidates = [
                    m for m in candidates
                    if m.package is None or selected_packages.get(m.package.id, m.package) == m.package
                ]
                compatible = [
                    m for m in candidates
                    if dep.minimum_version is None or _release_order(m.version)[:3] >= _release_order(dep.minimum_version)[:3]
                ]
                if compatible and all(m.package is not None for m in compatible):
                    providers = {m.package.id for m in compatible}
                    if len(providers) == 1:
                        compatible = [max(compatible, key=lambda m: _release_order(m.package.version))]

                label = f"dependency of {module.id}: {dep.format()}"
                if candidates and not compatible:
                    raise ValueError(
                        f"No compatible {label}; available: "
                        + ", ".join(f"{m.id} {m.version}" for m in candidates)
                    )
                child = _unique(compatible, label)
                if child.kind == "soc":
                    soc_deps += 1
                visit(child)

            if module.kind == "board" and soc_deps != 1:
                raise ValueError(f"board {module.id} must depend on exactly one soc, found {soc_deps}")
            visiting.pop()
            done.add(module.id)
            order.append(module)

        for module in roots:
            visit(module)
        return board, order
