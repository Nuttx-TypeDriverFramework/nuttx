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


def simplify_condition(parts, blocked, *, allow_partial_or=False):
    """Evaluate blocked symbols as false; return ('keep', parts), ('true', None), ('false', None), or ('ambiguous', None)."""
    if not parts or not blocked.intersection(parts):
        return "keep", parts
    pos = 0
    rels = ("=", "!=", "<", "<=", ">", ">=")

    def wrap(toks, prec, needed):
        return toks if prec >= needed else ["(", *toks, ")"]

    def parse_or():
        nonlocal pos
        left = parse_and()
        while pos < len(parts) and parts[pos] == "||":
            pos += 1
            right = parse_and()
            if left == ("const", True, 5) or right == ("const", True, 5):
                left = ("const", True, 5)
            elif left[0] == "ambiguous" or right[0] == "ambiguous":
                left = ("ambiguous", None, 0)
            elif left[0] == "const" and right[0] == "const":
                left = ("const", left[1] or right[1], 5)
            elif left == ("const", False, 5):
                left = right if allow_partial_or else ("ambiguous", None, 0)
            elif right == ("const", False, 5):
                left = left if allow_partial_or else ("ambiguous", None, 0)
            else:
                left = ("expr", [*wrap(left[1], left[2], 1), "||", *wrap(right[1], right[2], 1)], 1)
        return left

    def parse_and():
        nonlocal pos
        left = parse_not()
        while pos < len(parts) and parts[pos] == "&&":
            pos += 1
            right = parse_not()
            if left == ("const", False, 5) or right == ("const", False, 5):
                left = ("const", False, 5)
            elif left[0] == "ambiguous" or right[0] == "ambiguous":
                left = ("ambiguous", None, 0)
            elif left == ("const", True, 5):
                left = right
            elif right == ("const", True, 5):
                pass
            else:
                left = ("expr", [*wrap(left[1], left[2], 2), "&&", *wrap(right[1], right[2], 2)], 2)
        return left

    def parse_not():
        nonlocal pos
        if pos < len(parts) and parts[pos] == "!":
            pos += 1
            child = parse_not()
            if child[0] == "ambiguous":
                return child
            if child[0] == "const":
                return ("const", not child[1], 5)
            return ("expr", ["!", *wrap(child[1], child[2], 3)], 3)
        return parse_rel()

    def parse_rel():
        nonlocal pos
        left = parse_atom()
        if pos < len(parts) and parts[pos] in rels:
            op = parts[pos]
            pos += 1
            right = parse_atom()
            if left[0] != "expr" or right[0] != "expr":
                return ("ambiguous", None, 0)
            return ("expr", [*left[1], op, *right[1]], 4)
        return left

    def parse_atom():
        nonlocal pos
        if pos >= len(parts):
            return ("ambiguous", None, 0)
        tok = parts[pos]
        if tok == "(":
            pos += 1
            inner = parse_or()
            if pos >= len(parts) or parts[pos] != ")":
                return ("ambiguous", None, 0)
            pos += 1
            return inner
        if tok in ("!", "&&", "||", *rels, ")"):
            return ("ambiguous", None, 0)
        pos += 1
        return ("const", False, 5) if tok in blocked else ("expr", [tok], 5)

    res = parse_or()
    if pos != len(parts) or res[0] == "ambiguous":
        return "ambiguous", None
    if res[0] == "const":
        return ("true" if res[1] else "false"), None
    return "keep", res[1]


def project(parsed, scope, declarations, make_expression):
    """Remove entire declarations, edges and owned properties; never edit input files."""
    false_condition = make_expression(["n"])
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
                    if node.kind == "if" and simplify_condition(node.args["condition"].parts, blocked)[0] == "false":
                        off = True
                    if any(key == "depends" and simplify_condition(a["condition"].parts, blocked)[0] == "false"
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

        def eval_cond(expr, line, *, allow_partial_or=False):
            if not shared or expr is None:
                return "keep", expr
            state, new_parts = simplify_condition(expr.parts, blocked, allow_partial_or=allow_partial_or)
            if state == "ambiguous":
                found = blocked.intersection(expr.parts)
                raise ValueError(f"{path}:{line}: product scope needs review for compound expression containing "
                                 f"{', '.join(sorted(found))}: {' '.join(expr.parts)}")
            if state == "keep" and tuple(new_parts) != tuple(expr.parts):
                return "keep", make_expression(new_parts)
            return state, expr

        def flatten(items):
            result = []
            for node in items:
                args = dict(node.args)
                if (path, node.line) in dropped:
                    continue
                if node.kind == "if":
                    state, cond = eval_cond(args["condition"], node.line)
                    if state == "false":
                        continue
                    if state == "true":
                        result.extend(flatten(node.children))
                        continue
                    if cond is not args["condition"]:
                        args["condition"] = cond
                        args["text"] = json.dumps(" ".join(cond.parts))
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
                props = []
                drop_node = False
                is_flag = any(pk in ("bool", "boolean", "tristate", "def_bool", "def_tristate")
                              for _, pk, _ in node.properties)
                for line, k, a in node.properties:
                    if k == "depends":
                        state, cond = eval_cond(a["condition"], line)
                        if state == "false":
                            drop_node = True
                            break
                        if state == "true":
                            continue
                        if cond is not a["condition"]:
                            a = {**a, "condition": cond, "text": json.dumps(" ".join(cond.parts))}
                        props.append((line, k, a))
                        continue
                    if k in ("select", "imply") and json.loads(a["text"]) in blocked:
                        continue
                    if k == "default" and node.kind == "choice" and json.loads(a["text"]) in blocked:
                        continue
                    state, cond = eval_cond(a.get("condition"), line,
                                            allow_partial_or=k in ("default", "def_bool", "def_tristate", "select", "imply"))
                    if state == "false":
                        if k in ("visible", "prompt", "bool", "boolean", "int", "hex", "string", "tristate",
                                 "def_bool", "def_tristate"):
                            # Visibility alone must never turn a surviving item into an unconditional option.
                            props.append((line, k, {**a, "condition": false_condition}))
                        continue
                    if state == "true":
                        a = {key: val for key, val in a.items() if key != "condition"}
                    elif cond is not a.get("condition"):
                        a = {**a, "condition": cond}
                    if shared and is_flag and k in ("default", "def_bool", "def_tristate") and "value" in a and blocked.intersection(a["value"].parts):
                        vstate, vparts = simplify_condition(a["value"].parts, blocked, allow_partial_or=True)
                        if vstate in ("true", "false"):
                            lit = "y" if vstate == "true" else "n"
                            a = {**a, "value": make_expression([lit]), "text": json.dumps(lit)}
                        elif vstate == "keep":
                            a = {**a, "value": make_expression(vparts), "text": json.dumps(" ".join(vparts))}
                    if shared:
                        for key in ("value", "upper"):
                            if key in a and blocked.intersection(a[key].parts):
                                raise ValueError(f"{path}:{line}: retained {k} uses excluded value: {' '.join(a[key].parts)}")
                    props.append((line, k, a))
                if drop_node:
                    continue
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

