"""Register publisher-declared packages in the per-user CSConfig registry."""
from contextlib import closing
from dataclasses import dataclass
import json
import os
from pathlib import Path
import re
import sqlite3

from module_catalog import Module, read_metadata

OVERRIDE = "CSCONFIG_REGISTRY_ROOT"
MANIFEST = "csconfig-package.json"
DATABASE = "csconfig-packages.sqlite3"
IDENTIFIER = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_.-]*")
VERSION = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?")


def root():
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
    def pin(self):
        return {"id": self.id, "version": self.version}

    @property
    def spec(self):
        return f"{self.id}@{self.version}"


def read_package(path):
    path = Path(path).expanduser().resolve(strict=True)
    data = json.loads((path / MANIFEST).read_text(encoding="utf-8-sig"))
    kind = data["kind"]
    if data["formatVersion"] != 1 or kind not in ("kernel", "apps", "modules"):
        raise ValueError(f"invalid package format or kind at {path}")
    if not IDENTIFIER.fullmatch(data["id"]) or not VERSION.fullmatch(data["version"]):
        raise ValueError(f"invalid package id or version at {path}")
    if not isinstance(data["displayName"], str) or not data["displayName"].strip():
        raise ValueError(f"missing package displayName at {path}")
    pkg = Package(data["id"], data["version"], kind, path, data["displayName"])
    modules = []
    if kind == "modules":
        rows = data.get("modules")
        if not isinstance(rows, list) or not rows:
            raise ValueError(f"{pkg.spec}: expected a nonempty modules array")
        names, targets = set(), set()
        for row in rows:
            name = row["id"]
            manifest = (path / row["manifest"]).resolve(strict=True)
            if not IDENTIFIER.fullmatch(name) or name in names:
                raise ValueError(f"{pkg.spec}: invalid or duplicate module id {name!r}")
            if Path(row["manifest"]).is_absolute() or not manifest.is_relative_to(path) or manifest.name != "module.json":
                raise ValueError(f"{pkg.spec}: expected a package-relative module.json path")
            data = read_metadata(manifest)
            requires = row.get("requires", {})
            if not isinstance(requires, dict) or set(requires) - {d["target"] for d in data["depends"]}:
                raise ValueError(f"{pkg.spec}/{name}: requires must bind a declared dependency target")
            for target, provider in requires.items():
                if (not isinstance(provider, dict) or set(provider) not in ({"package", "id"}, {"package", "id", "version"})
                        or not IDENTIFIER.fullmatch(provider["package"]) or not IDENTIFIER.fullmatch(provider["id"])
                        or "version" in provider and not VERSION.fullmatch(provider["version"])):
                    raise ValueError(f"{pkg.spec}/{name}: invalid publisher reference for {target}")
            module = Module(manifest, data, pkg, name, requires)
            if module.target in targets:
                raise ValueError(f"{pkg.spec}: duplicate module target {module.target}")
            names.add(name)
            targets.add(module.target)
            modules.append(module)
    else:
        required = path / ("CSConfig.cs" if kind == "kernel" else "CMakeLists.txt")
        if not required.is_file():
            raise ValueError(f"{pkg.spec}: missing {required}")
    return pkg, modules


def packages():
    database = root() / DATABASE
    if not database.is_file():
        return []
    with closing(sqlite3.connect(database)) as db:
        return [Package(id_, version, kind, Path(path), display)
                for id_, version, kind, path, display in db.execute(
                    "SELECT id,version,kind,path,display FROM packages ORDER BY id,version")]


def load(pkg):
    current, modules = read_package(pkg.path)
    if (current.pin, current.kind) != (pkg.pin, pkg.kind):
        raise ValueError(f"registered identity {pkg.spec} changed at {pkg.path}")
    return modules


def register(paths, *, relocate=False):
    pending = [read_package(path)[0] for path in paths]
    directory = root()
    directory.mkdir(parents=True, exist_ok=True)
    messages = []
    with closing(sqlite3.connect(directory / DATABASE)) as db, db:
        db.execute("BEGIN IMMEDIATE")
        db.execute("CREATE TABLE IF NOT EXISTS packages (id TEXT, version TEXT, kind TEXT, "
                   "path TEXT UNIQUE, display TEXT, PRIMARY KEY(id,version))")
        for pkg in pending:
            previous = db.execute("SELECT path,kind FROM packages WHERE id=? AND version=?",
                                  (pkg.id, pkg.version)).fetchone()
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
                    db.execute("UPDATE packages SET path=?,display=? WHERE id=? AND version=?",
                               (str(pkg.path), pkg.display, pkg.id, pkg.version))
                    action = "relocated"
            else:
                if relocate:
                    raise ValueError(f"{pkg.spec} has no registered location to relocate")
                prior = db.execute("SELECT id,version FROM packages WHERE path=?", (str(pkg.path),)).fetchone()
                if prior:
                    raise ValueError(f"{pkg.path} already registered as {prior[0]}@{prior[1]}")
                db.execute("INSERT INTO packages VALUES (?,?,?,?,?)",
                           (pkg.id, pkg.version, pkg.kind, str(pkg.path), pkg.display))
            messages.append(f"{action} {pkg.kind} {pkg.spec} ({pkg.display}) = {pkg.path}")
    print("\n".join(messages))
