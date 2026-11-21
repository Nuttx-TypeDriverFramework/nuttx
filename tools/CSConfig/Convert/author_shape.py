"""Choose local C# names for module instances and typed choice candidates."""
import json
import re


def identifier(text):
    words = re.findall(r"[A-Za-z0-9]+", text)
    result = "".join(word[:1].upper() + (word[1:].lower() if word.isupper() else word[1:]) for word in words)
    if not result or result[0].isdigit():
        result = "Value" + result
    return result


def unique(name, used):
    candidate = name
    index = 2
    while candidate in used:
        candidate = name + str(index)
        index += 1
    used.add(candidate)
    return candidate


def descendants(nodes, *, stop_at_menu=False):
    for node in nodes:
        yield node
        if not (stop_at_menu and node.kind == "menu"):
            yield from descendants(node.children, stop_at_menu=stop_at_menu)


def instance_fields(nodes, kinds, setting_type, cls, class_names, module_cls, symbol_counts):
    used = {cls, "Define", "Symbols", "Hex", "Tristate", "RuleValue", "ConfigMount", "Config", "Choice",
            "Add", "Title", "Mount", "Include", "VisibleWhen", "Require", "Comment", "Computed", "Live",
            "Definition", "Menu", "IsVisible", "IsActive", "Changed", "Caption", "GetType", "Equals",
            "GetHashCode", "ToString", "Finalize", "MemberwiseClone"}
    fields = []
    choice_reads = {}
    for node in descendants(nodes, stop_at_menu=True):
        if node.kind == "menu":
            title = identifier(json.loads(node.args["text"]))
            prefix = module_cls.removesuffix("Menu")
            label = title.removeprefix(prefix) or title
            node.field = unique(label, used)
            node.menu_type = unique(prefix + label + "Menu", class_names)
            fields.append((node.menu_type, node.field))
        elif node.kind == "choice":
            kind = setting_type(node, kinds)[0]
            configs = [m for m in descendants(node.children) if m.kind in ("config", "menuconfig")]
            if kind == "Tristate" or any(setting_type(m, kinds)[0] == "Tristate" for m in configs):
                raise ValueError(f"line {node.line}: a tristate choice can select multiple module values; a single enum cannot represent it")
            members = [m for m in configs if setting_type(m, kinds)[0] == "bool"]
            closed = all(m.kind in ("config", "menuconfig", "if", "comment") for m in descendants(node.children))
            if not closed:
                raise ValueError(f"line {node.line}: resolve included or nested choice candidates before creating an enum")
            prompts = [json.loads(a["text"]) for _, k, a in node.properties if k in ("prompt", "bool", "tristate") and a.get("text")]
            label = identifier(json.loads(node.args["text"]) if node.args.get("text") else " ".join((prompts or ["Selection"])[0].split()[:8]))
            if kind == "bool" and members and closed:
                label = label.removeprefix("Build") or label
                kind = unique(label, used)
                parts = [json.loads(m.args["text"]).split("_") for m in members]
                prefix = 0
                while all(len(words) > prefix + 1 and words[prefix] == parts[0][prefix] for words in parts):
                    prefix += 1
                labels = {}
                values = {kind}
                for member, words in zip(members, parts):
                    symbol = json.loads(member.args["text"])
                    if symbol not in labels:
                        member_label = {"NET_STARPOINT": "Point", "NET_STARHUB": "Hub"}.get(
                            symbol, identifier("_".join(words[prefix:])))
                        labels[symbol] = unique(member_label, values)
                    member.option = kind + "." + labels[symbol]
                node.option_names = {name: kind + "." + value for name, value in labels.items()}
            field_label = label[3:] if label.startswith("Cpu") and len(label) > 3 else "Selected" + label
            if label == "NodeRole" and cls == "NetworkTopologiesMenu":
                field_label = "Role"
            field = unique(field_label, used)
            node.field = field
            node.choice_type = kind
            fields.append(("Choice<" + kind + ">", field))
            for name, enum in getattr(node, "option_names", {}).items():
                if symbol_counts[json.dumps(name)] == 1:
                    choice_reads[name] = (f"{field}.Is({enum})", node.end_line)
        elif node.kind in ("config", "menuconfig") and not getattr(node, "option", None):
            name = json.loads(node.args["text"])
            label = {"NET_STAR": "EnableStar", "NET_STATISTICS": "Statistics"}.get(name, identifier(name))
            node.field = unique(label, used)
            kind = setting_type(node, kinds)[0]
            fields.append(("Config<" + kind + ">", node.field))
            if kind == "bool" and symbol_counts[node.args["text"]] == 1:
                choice_reads[name] = (node.field + ".Value", node.line)
    return fields, choice_reads


OPTION = re.compile(r'\b\w+\.Option\(\s*(\w+)\.(\w+)\s*,\s*"([A-Za-z0-9_]+)"')


def choice_enums(class_name, text):
    if "sealed partial class " not in text:
        return []
    groups = {}
    explicit = set(re.findall(r"(?m)^\s*(?:(?:internal|public|private)\s+)?enum\s+(\w+)", text))
    for enum, member, _ in OPTION.findall(text):
        if enum not in explicit:
            groups.setdefault(enum, {})[member] = None
    if not groups:
        return []
    namespace, cls = class_name.rsplit(".", 1)
    return [f"namespace {namespace}", "{", f"    internal sealed partial class {cls}", "    {",
            *(f"        public enum {enum} {{ {', '.join(members)} }}" for enum, members in groups.items()),
            "    }", "}"]
