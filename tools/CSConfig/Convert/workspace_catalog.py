"""Compile the configuration declarations selected for one build directory."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree as ET

from convert import EXCLUDED, authored_symbols, declared_type, factory, has_menu_constructor, quote, symbol_catalog, validate_names
from author_shape import choice_enums


def sources(root, *, module):
    for path, dirs, names in os.walk(root):
        folder = Path(path)
        dirs[:] = sorted(name for name in dirs if name.lower() not in EXCLUDED
                         and not name.lower().startswith((".", "build-", "cmake-build-"))
                         and folder / name != root / "tools" / "CSConfig"
                         and not (module and (folder / name / "module.json").is_file()))
        for name in sorted(names):
            if re.fullmatch(r"CSConfig(?:[.-][A-Za-z0-9_]+)?\.cs", name):
                yield folder / name


def write(path, text):
    if not path.exists() or path.read_text(encoding="utf-8-sig") != text:
        path.write_text(text, encoding="utf-8")


def build(inputs, workspace, runtime, compiler):
    selected = json.loads(inputs.read_text(encoding="utf-8-sig"))
    roots = {"apps": Path(selected["appsRoot"])}
    uart_profile = selected["boardConfig"].endswith(":typed-base") and any(
        m["key"] == selected["board"]["module"] and m["target"] == "NuttxModule::IcsH723Board"
        for m in selected["modules"])
    if not uart_profile:
        roots["nuttx"] = Path(selected["nuttxRoot"])
    for module in selected["modules"]:
        roots["modules/" + module["key"]] = Path(module["root"])
    output = workspace / "catalog"
    output.mkdir(exist_ok=True)
    entries, paths, enums, constructors = [], [], [], set()
    # References to symbols outside a selected profile retain the SDK symbol types.
    tool = Path(__file__).resolve().parent
    externals = tool / "ExternalSymbols.txt"
    kinds = dict.fromkeys(externals.read_text(encoding="utf-8-sig").splitlines(), "string")
    sdk = tool.parents[3]
    for tree in ("apps", "nuttx"):
        if sdk / tree != roots.get(tree):
            for path in sources(sdk / tree, module=False):
                kinds.update(authored_symbols(path.read_text(encoding="utf-8-sig")))
    for prefix, root in roots.items():
        for path in sources(root, module=prefix.startswith("modules/")):
            text = path.read_text(encoding="utf-8-sig")
            author = declared_type(path, text)
            if has_menu_constructor(author, text):
                constructors.add(author)
            entries.append((prefix + "/" + path.relative_to(root).as_posix(), author))
            enums.extend(choice_enums(author, text))
            paths.append(str(path))
            kinds.update(authored_symbols(text))
    validate_names(entries)
    catalog = ["using CSConfig.Runtime;", "public static class WorkspaceDescriptions", "{",
               "    public static ConfigModule[] Modules() =>", "    ["]
    catalog += [f"        new({quote(name)}, {factory(symbol, symbol in constructors)})," for name, symbol in entries]
    write(output / "Catalog.cs", "\n".join(catalog + ["    ];", "}", ""]))
    symbols = output / "obj" / "Symbols.g.cs"
    symbols.parent.mkdir(exist_ok=True)
    write(symbols, symbol_catalog(kinds, enums))
    paths.append(str(symbols))
    write(output / "author-paths.txt", "\n".join(paths) + "\n")
    subprocess.run(["dotnet", str(compiler), str(output / "author-paths.txt"), str(output / "lowered")], check=True)
    project = ET.fromstring("""<Project Sdk="Microsoft.NET.Sdk">
      <PropertyGroup><TargetFramework>net10.0</TargetFramework><ImplicitUsings>enable</ImplicitUsings>
      <Nullable>enable</Nullable><EnableDefaultCompileItems>false</EnableDefaultCompileItems></PropertyGroup>
      <ItemGroup><Compile Include="Catalog.cs;obj/Symbols.g.cs;lowered/*.g.cs"/></ItemGroup>
      <ItemGroup><Reference Include="CSConfig.ConvertedRuntime"><HintPath/></Reference></ItemGroup>
    </Project>""")
    project.find(".//HintPath").text = str(runtime)
    shared = ET.SubElement(project.find("ItemGroup"), "Reference", Include="CSConfig.Runtime")
    ET.SubElement(shared, "HintPath").text = str(runtime.with_name("CSConfig.Runtime.dll"))
    project_file = output / "WorkspaceDescriptions.csproj"
    write(project_file, ET.tostring(project, encoding="unicode"))
    subprocess.run(["dotnet", "build", str(project_file), "--nologo", "-v:q"], check=True)


if __name__ == "__main__":
    build(*(Path(arg).resolve() for arg in sys.argv[1:]))
