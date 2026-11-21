"""Project parsed configuration declarations onto the checked-in product scope."""
from fnmatch import fnmatchcase
import json
from pathlib import PurePosixPath


def valid_path(path):
    return (isinstance(path, str) and "\\" not in path and ":" not in path
            and path.split("/")[0] in ("apps", "nuttx")
            and all(p not in ("", ".", "..") for p in path.split("/")))


class ProductScope:
    def __init__(self, data):
        if set(data) != {"version", "exclude_paths", "exclude_symbols"} or type(data["version"]) is not int or data["version"] != 1:
            raise ValueError("Expected version 1 policy with exclude_paths and exclude_symbols")
        self.paths = data["exclude_paths"]
        self.symbols = data["exclude_symbols"]
        if not isinstance(self.paths, list) or not all(valid_path(p) for p in self.paths):
            raise ValueError("exclude_paths must contain relative nuttx/ or apps/ globs")
        if not isinstance(self.symbols, dict):
            raise ValueError("exclude_symbols must map a shared source path to exact symbol names")
        for path, symbols in self.symbols.items():
            if (not valid_path(path) or any(c in path for c in "*?[]") or not isinstance(symbols, list)
                    or not all(isinstance(s, str) and s.isascii() and s.replace("_", "").isalnum() for s in symbols)):
                raise ValueError(f"Invalid shared file or exact symbol list for {path!r}")

    def excludes(self, path):
        parts = PurePosixPath(path).parts

        def match(parts, pattern):
            if not pattern:
                return not parts
            if pattern[0] == "**":
                return match(parts, pattern[1:]) or bool(parts and match(parts[1:], pattern))
            return bool(parts and fnmatchcase(parts[0], pattern[0]) and match(parts[1:], pattern[1:]))

        return any(match(parts, PurePosixPath(p).parts) for p in self.paths)


def project(parsed, scope, declarations, false_condition):
    """Remove entire declarations, edges and owned properties; never edit input files."""
    excluded = {p for p in parsed if scope.excludes(p)}
    if "nuttx/Kconfig" in excluded:
        raise ValueError("The product scope excludes nuttx/Kconfig, the required root module")
    owners = {}
    absent = set().union(*scope.symbols.values())
    for path, rows in parsed.items():
        for line, key, args in rows:
            if key in ("config", "menuconfig"):
                name = json.loads(args["text"])
                if path in excluded:
                    absent.add(name)
                else:
                    owners.setdefault(name, set()).add((path, line))
    for path in excluded:
        del parsed[path]
    shared_trees = {p: declarations(parsed[p])[0] for p in scope.symbols.keys() & parsed.keys()}
    dropped = set()
    while True:
        # A surviving definition, including a second definition in the same file, keeps its symbol alive.
        blocked = (absent - owners.keys()) | {name for name, sites in owners.items() if sites <= dropped}
        previous = len(dropped)
        for path, nodes in shared_trees.items():
            def visit(items, parent_off=False):
                for node in items:
                    name = json.loads(node.args["text"]) if node.kind in ("config", "menuconfig") else None
                    off = parent_off or name in scope.symbols[path]
                    if node.kind == "if" and len(node.args["condition"].parts) == 1 and node.args["condition"].parts[0] in blocked:
                        off = True
                    if any(key == "depends" and len(a["condition"].parts) == 1 and a["condition"].parts[0] in blocked
                           for _, key, a in node.properties):
                        off = True
                    if off and name:
                        dropped.add((path, node.line))
                    visit(node.children, off)
            visit(nodes)
        if len(dropped) == previous:
            break

    for path, rows in list(parsed.items()):
        shared = path in scope.symbols
        nodes, _ = declarations(rows)

        def disabled(expr, line):
            if not shared or expr is None:
                return False
            found = blocked.intersection(expr.parts)
            if not found:
                return False
            if len(expr.parts) == 1:
                return True
            raise ValueError(f"{path}:{line}: product scope needs review for compound expression containing "
                             f"{', '.join(sorted(found))}: {' '.join(expr.parts)}")

        def flatten(items):
            result = []
            for node in items:
                args = node.args
                if (path, node.line) in dropped:
                    continue
                if node.kind == "if" and disabled(args["condition"], node.line):
                    continue
                if node.kind in ("source", "rsource", "osource", "orsource"):
                    target = json.loads(args["text"])
                    if target.startswith("$APPSDIR/"):
                        target = "apps/" + target[9:]
                    elif node.kind in ("rsource", "orsource"):
                        target = str(PurePosixPath(path).parent / target)
                    else:
                        target = "nuttx/" + target
                    if scope.excludes(target):
                        continue
                if any(k == "depends" and disabled(a["condition"], line) for line, k, a in node.properties):
                    continue
                props = []
                for line, k, a in node.properties:
                    if shared and k in ("select", "imply") and json.loads(a["text"]) in blocked:
                        continue
                    if shared and k == "default" and node.kind == "choice" and json.loads(a["text"]) in blocked:
                        continue
                    if disabled(a.get("condition"), line):
                        if k in ("visible", "prompt", "bool", "boolean", "int", "hex", "string", "tristate",
                                 "def_bool", "def_tristate"):
                            # Visibility alone must never turn a surviving item into an unconditional option.
                            props.append((line, k, {**a, "condition": false_condition}))
                        continue
                    if shared:
                        for key in ("value", "upper"):
                            if key in a and blocked.intersection(a[key].parts):
                                raise ValueError(f"{path}:{line}: retained {k} uses excluded value: {' '.join(a[key].parts)}")
                    props.append((line, k, a))
                children = flatten(node.children)
                if node.children and not children:
                    continue
                result.append((node.line, node.kind, args))
                result.extend(props)
                result.extend(children)
                if node.end_line:
                    result.append((node.end_line, "end" + node.kind, {}))
            return result
        parsed[path] = flatten(nodes)
    return excluded

