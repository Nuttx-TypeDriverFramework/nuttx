"""Register publisher-declared packages in the per-user CSConfig SQLite registry."""
from __future__ import annotations

from contextlib import closing
from dataclasses import dataclass
import json
import os
from pathlib import Path, PurePath
import sqlite3
import tempfile

from module_catalog import Module, PACKAGE_ID_RE, VERSION_RE, read_metadata

OVERRIDE = "CSCONFIG_REGISTRY_ROOT"
MANIFEST = "csconfig-package.json"
DATABASE = "csconfig-packages.sqlite3"
ALLOWED_PACKAGE_KEYS = {"id", "kind", "version", "displayName", "modules"}

SCHEMA_SQL = """
CREATE TABLE IF NOT EXISTS packages (
    id      TEXT NOT NULL,
    version TEXT NOT NULL,
    kind    TEXT NOT NULL CHECK (kind IN ('kernel', 'apps', 'modules')),
    path    TEXT NOT NULL UNIQUE,
    display TEXT NOT NULL,
    PRIMARY KEY (id, version)
)
"""


def root() -> Path:
    if os.environ.get(OVERRIDE):
        return Path(os.environ[OVERRIDE]).expanduser().resolve()
    if os.name == "nt" and os.environ.get("LOCALAPPDATA"):
        return Path(os.environ["LOCALAPPDATA"]) / "NuttX/cmake-packages"
    return Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "nuttx/cmake-packages"


@dataclass(frozen=True)
class Package:
    id: str
    version: str
    kind: str
    path: Path
    display: str

    @property
    def pin(self) -> dict[str, str]:
        return {"id": self.id, "version": self.version}

    @property
    def spec(self) -> str:
        return f"{self.id}@{self.version}"


def read_package(path: Path) -> tuple[Package, list[Module]]:
    pkg_root = Path(path).expanduser().resolve(strict=True)
    data = json.loads((pkg_root / MANIFEST).read_text(encoding="utf-8-sig"))
    if not isinstance(data, dict):
        raise ValueError(f"invalid package manifest object at {pkg_root}")

    if "requires" in data:
        raise ValueError(f"legacy 'requires' is forbidden in csconfig-package.json at {pkg_root}")
    if "formatVersion" in data:
        raise ValueError(f"legacy 'formatVersion' is forbidden in csconfig-package.json at {pkg_root}")
    unknown = sorted(data.keys() - ALLOWED_PACKAGE_KEYS)
    if unknown:
        raise ValueError(f"unknown keys {unknown} in csconfig-package.json at {pkg_root}")

    kind = data.get("kind")
    if kind is None:
        if "modules" in data:
            kind = "modules"
        else:
            raise ValueError(f"missing package kind at {pkg_root}")
    if kind not in ("kernel", "apps", "modules"):
        raise ValueError(f"invalid package kind {kind!r} at {pkg_root}")

    pkg_id = data.get("id")
    pkg_ver = data.get("version")
    if not isinstance(pkg_id, str) or not PACKAGE_ID_RE.fullmatch(pkg_id):
        raise ValueError(f"invalid package id {pkg_id!r} at {pkg_root} (dots are forbidden in package id)")
    if not isinstance(pkg_ver, str) or not VERSION_RE.fullmatch(pkg_ver):
        raise ValueError(f"invalid package version {pkg_ver!r} at {pkg_root}")

    if "displayName" in data:
        display = data["displayName"]
        if not isinstance(display, str) or not display.strip():
            raise ValueError(f"invalid package displayName at {pkg_root}")
    else:
        display = pkg_id

    pkg = Package(pkg_id, pkg_ver, kind, pkg_root, display)
    modules: list[Module] = []

    if kind == "modules":
        rows = data.get("modules")
        if not isinstance(rows, list) or not rows:
            raise ValueError(f"{pkg.spec}: expected a nonempty modules directory array")
        seen_ids: set[str] = set()
        seen_dirs: set[Path] = set()
        for idx, rel in enumerate(rows):
            if isinstance(rel, dict):
                if "requires" in rel:
                    raise ValueError(f"{pkg.spec}: legacy 'requires' object in modules[{idx}] is forbidden")
                raise ValueError(f"{pkg.spec}: modules[{idx}] must be a relative module directory string, not an object")
            if not isinstance(rel, str) or not rel or PurePath(rel).is_absolute() or ".." in PurePath(rel).parts:
                raise ValueError(f"{pkg.spec}: modules[{idx}] must be a package-relative module directory path")
            if PurePath(rel).name == "module.json":
                raise ValueError(f"{pkg.spec}: modules[{idx}] must be a directory path without '/module.json': {rel!r}")
            mod_dir = (pkg_root / rel).resolve(strict=True)
            if not mod_dir.is_relative_to(pkg_root) or not mod_dir.is_dir():
                raise ValueError(f"{pkg.spec}: modules[{idx}] must point to an existing directory inside {pkg_root}")
            if mod_dir in seen_dirs:
                raise ValueError(f"{pkg.spec}: duplicate module directory {rel!r}")
            seen_dirs.add(mod_dir)

            manifest = (mod_dir / "module.json").resolve(strict=True)
            if not manifest.is_relative_to(mod_dir) or not manifest.is_file():
                raise ValueError(f"{pkg.spec}: missing module.json in {mod_dir}")

            mod_data, deps, paths = read_metadata(manifest)
            module = Module(manifest, mod_data, deps, paths, package=pkg, inherited_version=pkg.version)
            if module.package_id != pkg.id:
                raise ValueError(
                    f"{pkg.spec}: module id {module.id!r} namespace prefix {module.package_id!r} "
                    f"does not match owning package id {pkg.id!r}"
                )
            if module.id in seen_ids:
                raise ValueError(f"{pkg.spec}: duplicate module id {module.id!r}")
            seen_ids.add(module.id)
            modules.append(module)
    else:
        if "modules" in data:
            raise ValueError(f"{pkg.spec}: {kind} package must omit 'modules'")
        required = pkg_root / ("CSConfig.cs" if kind == "kernel" else "CMakeLists.txt")
        if not required.is_file():
            raise ValueError(f"{pkg.spec}: missing {required}")

    return pkg, modules


def packages() -> list[Package]:
    database = root() / DATABASE
    if not database.is_file():
        return []
    with closing(sqlite3.connect(database)) as db:
        return [
            Package(id_, version, kind, Path(path), display)
            for id_, version, kind, path, display in db.execute(
                "SELECT id,version,kind,path,display FROM packages ORDER BY id,version"
            )
        ]


def load(pkg: Package) -> list[Module]:
    current, modules = read_package(pkg.path)
    if (current.id, current.version, current.kind) != (pkg.id, pkg.version, pkg.kind):
        raise ValueError(f"registered identity {pkg.spec} changed at {pkg.path}")
    return modules


BOOTSTRAP = "csconfig-bootstrap.cmake"
CMAKE_PACKAGE_CONFIG = "CSConfigConfig.cmake"


def _cmake_bracket(value: str) -> str:
    eq = "="
    while f"]{eq}]" in value:
        eq += "="
    return f"[{eq}[{value}]{eq}]"


def _write_text_if_changed(path: Path, text: str) -> None:
    encoded = text.encode("utf-8")
    if path.is_file() and path.read_bytes() == encoded:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        temporary = Path(tmp.name)
    try:
        temporary.write_bytes(encoded)
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def _sync_bootstrap(directory: Path, db: sqlite3.Connection) -> None:
    kernels = db.execute(
        "SELECT id,version,path FROM packages WHERE kind='kernel' ORDER BY id,version"
    ).fetchall()
    lines = [
        "# Auto-generated by CSConfig ProjectInit registry. Do not edit.",
        "include_guard(GLOBAL)",
        "",
        "function(_csconfig_lookup_kernel kid kver out_var)",
    ]
    for idx, (kid, kver, kpath) in enumerate(kernels):
        kw = "if" if idx == 0 else "elseif"
        posix_path = Path(kpath).as_posix()
        lines.append(f'  {kw}(kid STREQUAL "{kid}" AND kver STREQUAL "{kver}")')
        lines.append(f"    set(${{out_var}} {_cmake_bracket(posix_path)} PARENT_SCOPE)")
    if kernels:
        lines.append("  else()")
        lines.append('    message(FATAL_ERROR "Unregistered kernel package ${kid}@${kver}")')
        lines.append("  endif()")
    else:
        lines.append('  message(FATAL_ERROR "Unregistered kernel package ${kid}@${kver}")')
    lines.extend([
        "endfunction()",
        "",
        "function(csconfig_project)",
        '  set(_selection "${CMAKE_CURRENT_SOURCE_DIR}/csconfig-project.json")',
        '  if(NOT EXISTS "${_selection}")',
        '    message(FATAL_ERROR "Missing csconfig-project.json in ${CMAKE_CURRENT_SOURCE_DIR}")',
        "  endif()",
        '  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_selection}")',
        '  file(READ "${_selection}" _project_json)',
        '  string(JSON _kid GET "${_project_json}" kernel id)',
        '  string(JSON _kver GET "${_project_json}" kernel version)',
        '  _csconfig_lookup_kernel("${_kid}" "${_kver}" _nuttx_root)',
        '  include("${_nuttx_root}/cmake/nuttx_module_sdk.cmake")',
        '  _nuttx_csconfig_project("${_nuttx_root}" ${ARGN})',
        "endfunction()",
        "",
    ])
    _write_text_if_changed(directory / BOOTSTRAP, "\n".join(lines))
    _write_text_if_changed(
        directory / CMAKE_PACKAGE_CONFIG,
        'include("${CMAKE_CURRENT_LIST_DIR}/csconfig-bootstrap.cmake")\n',
    )


def register(paths: list[Path], *, relocate: bool = False) -> None:
    pending = [read_package(path)[0] for path in paths]
    directory = root()
    directory.mkdir(parents=True, exist_ok=True)
    messages: list[str] = []
    with closing(sqlite3.connect(directory / DATABASE)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        db.execute(SCHEMA_SQL)
        for pkg in pending:
            previous = db.execute(
                "SELECT path,kind FROM packages WHERE id=? AND version=?",
                (pkg.id, pkg.version),
            ).fetchone()
            action = "registered"
            if previous:
                old_path, kind = Path(previous[0]), previous[1]
                action = "skip"
                if kind != pkg.kind or (old_path != pkg.path and not relocate):
                    raise ValueError(f"{pkg.spec} already registered at {old_path}; conflicting package: {pkg.path}")
                if old_path != pkg.path:
                    try:
                        old_path.lstat()
                    except FileNotFoundError:
                        pass
                    else:
                        raise ValueError(f"{pkg.spec} still exists at {old_path}")
                    db.execute(
                        "UPDATE packages SET path=?,display=? WHERE id=? AND version=?",
                        (str(pkg.path), pkg.display, pkg.id, pkg.version),
                    )
                    action = "relocated"
            else:
                if relocate:
                    raise ValueError(f"{pkg.spec} has no registered location to relocate")
                prior = db.execute("SELECT id,version FROM packages WHERE path=?", (str(pkg.path),)).fetchone()
                if prior:
                    raise ValueError(f"{pkg.path} already registered as {prior[0]}@{prior[1]}")
                db.execute(
                    "INSERT INTO packages VALUES (?,?,?,?,?)",
                    (pkg.id, pkg.version, pkg.kind, str(pkg.path), pkg.display),
                )
            messages.append(f"{action} {pkg.kind} {pkg.spec} ({pkg.display}) = {pkg.path}")
        _sync_bootstrap(directory, db)
    print("\n".join(messages))


def unregister(specs: list[str]) -> None:
    parsed: list[tuple[str, str]] = []
    seen: set[tuple[str, str]] = set()
    for spec in specs:
        pkg_id, sep, pkg_ver = spec.partition("@")
        if not sep or not PACKAGE_ID_RE.fullmatch(pkg_id) or not VERSION_RE.fullmatch(pkg_ver):
            raise ValueError(f"invalid package spec {spec!r}; expected <id>@<version>")
        if (pkg_id, pkg_ver) not in seen:
            seen.add((pkg_id, pkg_ver))
            parsed.append((pkg_id, pkg_ver))

    database = root() / DATABASE
    if not database.is_file():
        raise ValueError(f"unregistered package {specs[0]!r}")

    messages: list[str] = []
    with closing(sqlite3.connect(database)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        for pkg_id, pkg_ver in parsed:
            row = db.execute(
                "SELECT kind,path,display FROM packages WHERE id=? AND version=?",
                (pkg_id, pkg_ver),
            ).fetchone()
            if not row:
                raise ValueError(f"unregistered package {pkg_id}@{pkg_ver}")
            kind, path, display = row
            db.execute("DELETE FROM packages WHERE id=? AND version=?", (pkg_id, pkg_ver))
            messages.append(f"unregistered {kind} {pkg_id}@{pkg_ver} ({display}) = {path}")
        _sync_bootstrap(database.parent, db)
    print("\n".join(messages))
