"""Path-only aliases compatible with tools/register-nuttx.py."""
import os
from pathlib import Path
import re
import runpy
import sqlite3
from contextlib import closing


LEGACY = runpy.run_path(str(Path(__file__).resolve().parents[2] / "register-nuttx.py"))
VARIABLES = {"kernel": "NUTTX_BASE", "apps": "NUTTX_APPS_BASE"}
ALIAS = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_.-]*")
OVERRIDE = "CSCONFIG_REGISTRY_ROOT"


def root():
    override = os.environ.get(OVERRIDE)
    return Path(override).expanduser().resolve() if override else LEGACY["_default_package_root"]()


def package_dirs():
    locations = {}

    def add(name, path):
        if ALIAS.fullmatch(name):
            locations.setdefault(name, set()).add(Path(path).resolve())

    base = root()
    if base.is_dir():
        for directory in base.iterdir():
            if directory.is_dir():
                add(directory.name, directory)
    if os.environ.get(OVERRIDE):
        return locations
    if os.name == "nt":
        import winreg
        try:
            packages = winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Kitware\CMake\Packages")
        except FileNotFoundError:
            return locations
        with packages:
            for i in range(winreg.QueryInfoKey(packages)[0]):
                name = winreg.EnumKey(packages, i)
                with winreg.OpenKey(packages, name) as key:
                    for j in range(winreg.QueryInfoKey(key)[1]):
                        _, value, kind = winreg.EnumValue(key, j)
                        if kind == winreg.REG_SZ:
                            add(name, value)
    else:
        for entry in (Path.home() / ".cmake/packages").glob("*/*"):
            if entry.is_file():
                add(entry.parent.name, entry.read_text(encoding="utf-8").strip())
    return locations


def records(name, directories):
    result = set()
    for directory in directories:
        config = directory / f"{name}Config.cmake"
        if not config.is_file():
            continue
        text = config.read_text(encoding="utf-8-sig")
        for kind, variable in VARIABLES.items():
            for value in re.findall(r'^\s*set\(\s*' + variable + r'\s+"((?:\\.|[^"\\])*)"\s*\)', text, re.M):
                result.add((kind, Path(re.sub(r'\\(["$\\])', r'\1', value)).resolve()))
    return sorted(result)


def resolve(locations, name, kind):
    if not isinstance(name, str) or not ALIAS.fullmatch(name):
        raise ValueError(f"invalid {kind} alias: {name!r}")
    candidates = records(name, locations.get(name, []))
    if len(candidates) > 1:
        raise ValueError(f"conflicting registrations for {name}: {candidates}")
    if not candidates or candidates[0][0] != kind:
        raise ValueError(f"unregistered {kind} alias '{name}'; use 'list' or 'register {kind}'")
    path = candidates[0][1]
    if not path.is_dir():
        raise ValueError(f"registered {kind} '{name}' directory is missing: {path}")
    return path


def register(kind, name, path):
    if not ALIAS.fullmatch(name):
        raise ValueError(f"invalid package alias: {name!r}")
    path = Path(path).expanduser().resolve(strict=True)
    if not path.is_dir():
        raise ValueError(f"not a directory: {path}")
    expected = path / ("CSConfig.cs" if kind == "kernel" else "CMakeLists.txt")
    if not expected.is_file():
        raise ValueError(f"not a {kind} source: missing {expected}")
    locations = package_dirs()
    if name in locations:
        existing = records(name, locations[name])
        if existing != [(kind, path)]:
            raise ValueError(f"alias '{name}' already registered: {existing or locations[name]}; choose another alias")
    directory = root() / name
    directory.mkdir(parents=True, exist_ok=True)
    config = directory / f"{name}Config.cmake"
    if not config.exists():
        value = path.as_posix().replace('"', '\\"').replace('$', '\\$')
        with config.open("x", encoding="utf-8") as output:
            output.write(f'set({VARIABLES[kind]} "{value}")\n')
    if not os.environ.get(OVERRIDE):
        LEGACY["_register_cmake_user_registry"](name, directory)
    print(f"{kind} {name} = {path}")


def resources(kernel):
    resolve(package_dirs(), kernel, "kernel")
    database = root() / kernel / "csconfig-resources.sqlite3"
    if not database.is_file():
        return []
    with closing(sqlite3.connect(database)) as db:
        return [(kind, name, Path(path)) for kind, name, path in
                db.execute("SELECT kind, name, manifest FROM resource ORDER BY kind, name")]


def register_modules(kernel, directories):
    from module_catalog import scan_modules
    resolve(package_dirs(), kernel, "kernel")
    modules = scan_modules(directories)
    if not modules:
        raise ValueError("no module.json found in the selected directories")
    folder = root() / kernel
    folder.mkdir(parents=True, exist_ok=True)
    messages = []
    with closing(sqlite3.connect(folder / "csconfig-resources.sqlite3")) as db, db:
        db.execute("CREATE TABLE IF NOT EXISTS resource (kind TEXT, name TEXT, manifest TEXT UNIQUE, PRIMARY KEY(kind, name))")
        db.execute("BEGIN IMMEDIATE")
        for module in modules:
            path = module.manifest.resolve()
            key = module.kind, module.target
            existing = db.execute("SELECT manifest FROM resource WHERE kind=? AND name=?", key).fetchone()
            if existing:
                if Path(existing[0]) != path:
                    raise ValueError(f"{kernel} {module.kind} {module.target} already registered at {existing[0]}; conflicting path: {path}")
                action = "skip"
            else:
                previous = db.execute("SELECT kind, name FROM resource WHERE manifest=?", (str(path),)).fetchone()
                if previous:
                    raise ValueError(f"registered identity {previous} changed to {key} at {path}")
                db.execute("INSERT INTO resource VALUES (?, ?, ?)", (*key, str(path)))
                action = "registered"
            messages.append(f"{action} {kernel} {module.kind} {module.target} = {path}")
    print("\n".join(messages))
