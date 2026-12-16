#!/usr/bin/env python3
"""Automated CI architectural boundary, dependency, and keyword checker for CSConfig.

Enforces v2-requirements.md §5.0 rules across:
  1. Hygiene (obsolete Runtime/ deleted, zero bin/obj/*_wpftmp.csproj in source trees)
  2. MSBuild .csproj XML (<ProjectReference>, <Compile>, <EmbeddedResource>, <AssemblyAttribute>)
  3. .deps.json direct "dependencies" edges and transitive target closure
  4. Pure-Python PE/CLR AssemblyRef (table 0x23) metadata inspection
  5. Source text & compiled PE/CLR (#Strings, #US, #Blob, CLR Resources) keyword/path leak scans
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass, field
import json
from pathlib import Path
import posixpath
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET


REPO_ROOT_DEFAULT = Path(__file__).resolve().parents[4]

FORBIDDEN_CASE_INSENSITIVE = [
    ("nuttx", re.compile(r"nuttx", re.IGNORECASE)),
    ("os_device_desc", re.compile(r"os_device_desc", re.IGNORECASE)),
    ("kconfig", re.compile(r"kconfig", re.IGNORECASE)),
    ("base_defconfig", re.compile(r"base_defconfig", re.IGNORECASE)),
    ("defconfig", re.compile(r"defconfig", re.IGNORECASE)),
    ("product.csconfig", re.compile(r"product\.csconfig", re.IGNORECASE)),
    ("sidecarindex", re.compile(r"sidecarindex", re.IGNORECASE)),
    ("applicationmenus", re.compile(r"applicationmenus", re.IGNORECASE)),
    ("stm32", re.compile(r"stm32", re.IGNORECASE)),
    ("armv7m", re.compile(r"armv7m", re.IGNORECASE)),
    ("uartdevicenode", re.compile(r"uartdevicenode", re.IGNORECASE)),
    ("w25q", re.compile(r"w25q", re.IGNORECASE)),
    ("os_uart", re.compile(r"os_uart", re.IGNORECASE)),
    ("os_spi", re.compile(r"os_spi", re.IGNORECASE)),
    ("os_mtd", re.compile(r"os_mtd", re.IGNORECASE)),
    ("os_block", re.compile(r"os_block", re.IGNORECASE)),
    ("os_sdmmc", re.compile(r"os_sdmmc", re.IGNORECASE)),
    ("os_usb", re.compile(r"os_usb", re.IGNORECASE)),
    ("os_jpeg", re.compile(r"os_jpeg", re.IGNORECASE)),
    ("os_input", re.compile(r"os_input", re.IGNORECASE)),
    ("sdmmc", re.compile(r"sdmmc", re.IGNORECASE)),
    ("apps/", re.compile(r"apps/", re.IGNORECASE)),
]

FORBIDDEN_CASE_SENSITIVE = [
    ("CONFIG_", re.compile(r"(?<![A-Za-z0-9_])CONFIG_")),
    ("AssemblyMetadataAttribute", re.compile(r"AssemblyMetadataAttribute")),
    ("CSConfig.RepoRoot", re.compile(r"CSConfig\.RepoRoot")),
]

RUNTIME_PATH_RE = re.compile(r"(CSConfig\.Runtime\.csproj|[/\\]Runtime[/\\])", re.IGNORECASE)
RUNTIME_SEG_RE = re.compile(r"(^|/)runtime(/|$)", re.IGNORECASE)
HOSTS_NUTTX_SEG_RE = re.compile(r"(^|/)hosts/nuttx(/|$)", re.IGNORECASE)
DEVICETREE_SEG_RE = re.compile(r"(^|/)devicetree(/|$)", re.IGNORECASE)
TOOLS_DEVICETREE_SEG_RE = re.compile(r"(^|/)tools/devicetree(/|$)", re.IGNORECASE)

MSBUILD_PROJECT_NAME_RE = re.compile(r"\$\(MSBuildProjectName\)", re.IGNORECASE)
MSBUILD_THIS_FILE_DIR_RE = re.compile(r"^\$\(MSBuildThisFileDirectory\)[/\\]*", re.IGNORECASE)

CSCONFIG_LAYER_ASSEMBLIES = {
    "authorcompiler": "CSConfig.AuthorCompiler",
    "config": "CSConfig.Config",
    "hardware": "CSConfig.Hardware",
    "codegen": "CSConfig.Codegen",
    "hosting": "CSConfig.Hosting",
    "cli": "CSConfig.Cli",
    "wpf": "CSConfig.Wpf",
    "runtime": "CSConfig.Runtime",
}

CANONICAL_LIBRARY_CSPROJS = {
    "Config/CSConfig.Config.csproj",
    "Hardware/CSConfig.Hardware.csproj",
    "Codegen/CSConfig.Codegen.csproj",
    "Hosting/CSConfig.Hosting.csproj",
}

SCAN_EXTENSIONS = {
    ".cs",
    ".xaml",
    ".csproj",
    ".ps1",
    ".md",
    ".json",
    ".txt",
    ".cmake",
    ".in",
    ".props",
    ".targets",
}

GENERIC_MODULE_DIRS = [
    "Config",
    "AuthorCompiler",
    "Hardware",
    "Codegen",
    "Hosting",
    "Cli",
    "Wpf",
]

# Dependency policy keyed by assembly name
DEPENDENCY_RULES = {
    "CSConfig.AuthorCompiler": {
        "forbidden_direct": {
            "CSConfig.Config",
            "CSConfig.Hardware",
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Config",
            "CSConfig.Hardware",
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Config": {
        "forbidden_direct": {
            "CSConfig.Hardware",
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Hardware",
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Hardware": {
        "forbidden_direct": {
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
            "Microsoft.CodeAnalysis",
            "Microsoft.CodeAnalysis.CSharp",
        },
        "forbidden_transitive": {
            "CSConfig.Codegen",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Codegen": {
        # Codegen must depend on Hardware only — NEVER directly on Config!
        "forbidden_direct": {
            "CSConfig.Config",
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Hosting",
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Hosting": {
        "forbidden_direct": {
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Cli": {
        "forbidden_direct": {
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Wpf",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.Wpf": {
        "forbidden_direct": {
            "CSConfig.Cli",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Cli",
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "HostChecks": {
        "forbidden_direct": {
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.NuttX",
            "CSConfig.Runtime",
        },
        "generic": True,
    },
    "CSConfig.NuttX": {
        "forbidden_direct": {
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.Runtime",
        },
        "forbidden_transitive": {
            "CSConfig.Cli",
            "CSConfig.Wpf",
            "CSConfig.Runtime",
        },
        "generic": False,
    },
}

MODULE_HOST_FORBIDDEN_DIRECT = {
    "CSConfig.Config",
    "CSConfig.Codegen",
    "CSConfig.Hosting",
    "CSConfig.Cli",
    "CSConfig.Wpf",
    "CSConfig.Runtime",
}


def add_violation(violations: list[str], rule: str, target: str, detail: str) -> None:
    violations.append(f"[RULE {rule}] {target}: {detail}")


def check_hygiene(root: Path, violations: list[str]) -> None:
    csconfig_dir = root / "nuttx" / "tools" / "CSConfig"
    runtime_dir = csconfig_dir / "Runtime"
    if runtime_dir.exists():
        add_violation(
            violations,
            "HYGIENE",
            runtime_dir.relative_to(root).as_posix(),
            "obsolete Runtime directory must not exist",
        )
    tools_devicetree_dir = root / "nuttx" / "tools" / "DeviceTree"
    if tools_devicetree_dir.exists():
        add_violation(
            violations,
            "HYGIENE",
            tools_devicetree_dir.relative_to(root).as_posix(),
            "obsolete nuttx/tools/DeviceTree directory must not exist",
        )

    for base in (csconfig_dir, root / "modules"):
        if not base.exists():
            continue
        for p in sorted(base.rglob("*")):
            if p.is_dir() and p.name.lower() in {"bin", "obj"}:
                add_violation(
                    violations,
                    "HYGIENE",
                    p.relative_to(root).as_posix(),
                    f"stray build directory '{p.name}' must not exist in source tree",
                )
            elif p.is_file() and p.name.endswith("_wpftmp.csproj"):
                add_violation(
                    violations,
                    "HYGIENE",
                    p.relative_to(root).as_posix(),
                    "stray WPF temporary project file must not exist",
                )


@dataclass
class CsprojInfo:
    asm_name: str
    project_refs: list[str]
    ref_includes: list[str]
    ref_hint_paths: list[str]
    pkg_includes: list[str]
    pkg_hint_paths: list[str]
    compile_includes: list[str]
    other_includes: list[str]
    asm_attrs: list[str]
    analyzer_includes: list[str] = field(default_factory=list)
    xaml_includes: list[str] = field(default_factory=list)


def _split_msbuild_list(raw: str) -> list[str]:
    return [item.strip() for item in raw.split(";") if item.strip()]


def parse_csproj_info(csproj: Path) -> CsprojInfo:
    tree = ET.parse(csproj)
    xroot = tree.getroot()
    asm_name = csproj.stem
    project_refs: list[str] = []
    ref_includes: list[str] = []
    ref_hint_paths: list[str] = []
    pkg_includes: list[str] = []
    pkg_hint_paths: list[str] = []
    compile_includes: list[str] = []
    other_includes: list[str] = []
    asm_attrs: list[str] = []
    analyzer_includes: list[str] = []
    xaml_includes: list[str] = []

    for elem in xroot.iter():
        tag = elem.tag.split("}", 1)[-1]
        if tag == "AssemblyName" and elem.text and elem.text.strip():
            expanded = MSBUILD_PROJECT_NAME_RE.sub(lambda _: csproj.stem, elem.text.strip()).strip()
            if expanded:
                asm_name = expanded
        elif tag == "ProjectReference":
            inc = elem.attrib.get("Include", "").strip()
            if inc:
                project_refs.extend(_split_msbuild_list(inc))
        elif tag in {"Reference", "PackageReference"}:
            inc = elem.attrib.get("Include", "").strip()
            items = _split_msbuild_list(inc) if inc else []
            hp_list: list[str] = []
            hp_attr = elem.attrib.get("HintPath", "").strip()
            if hp_attr:
                hp_list.extend(_split_msbuild_list(hp_attr))
            for child in elem:
                ctag = child.tag.split("}", 1)[-1]
                if ctag == "HintPath" and child.text and child.text.strip():
                    hp_list.extend(_split_msbuild_list(child.text.strip()))
            if tag == "Reference":
                ref_includes.extend(items)
                ref_hint_paths.extend(hp_list)
            else:
                pkg_includes.extend(items)
                pkg_hint_paths.extend(hp_list)
        elif tag == "Compile":
            for attr_name in ("Include", "Update"):
                val = elem.attrib.get(attr_name, "").strip()
                if val:
                    compile_includes.extend(_split_msbuild_list(val))
        elif tag in {
            "EmbeddedResource",
            "None",
            "Content",
            "AdditionalFiles",
            "Analyzer",
            "Page",
            "Resource",
            "ApplicationDefinition",
        }:
            for attr_name in ("Include", "Update"):
                val = elem.attrib.get(attr_name, "").strip()
                if val:
                    items = _split_msbuild_list(val)
                    other_includes.extend(items)
                    if tag == "Analyzer":
                        analyzer_includes.extend(items)
                    elif tag in {"Page", "ApplicationDefinition"}:
                        xaml_includes.extend(items)
        elif tag == "AssemblyAttribute":
            inc = elem.attrib.get("Include", "").strip()
            if inc:
                asm_attrs.extend(_split_msbuild_list(inc))

    return CsprojInfo(
        asm_name=asm_name,
        project_refs=project_refs,
        ref_includes=ref_includes,
        ref_hint_paths=ref_hint_paths,
        pkg_includes=pkg_includes,
        pkg_hint_paths=pkg_hint_paths,
        compile_includes=compile_includes,
        other_includes=other_includes,
        asm_attrs=asm_attrs,
        analyzer_includes=analyzer_includes,
        xaml_includes=xaml_includes,
    )


def extract_ref_assembly_name(include_expr: str) -> str:
    head = include_expr.split(",", 1)[0].strip()
    norm = head.replace("\\", "/")
    if "CSConfigNuttXProject" in norm:
        return "CSConfig.NuttX"
    if "CSConfigHardwareProject" in norm:
        return "CSConfig.Hardware"
    lower = norm.lower()
    if lower.endswith((".csproj", ".dll", ".exe")) or "/" in norm:
        return Path(norm).stem
    return head


def resolve_ref_name(csproj: Path, include_expr: str) -> str:
    del csproj
    return extract_ref_assembly_name(include_expr)


def build_path_leak_patterns(root: Path) -> list[tuple[str, re.Pattern[str]]]:
    patterns: list[tuple[str, re.Pattern[str]]] = []
    posix_root = root.resolve().as_posix()
    win_root = str(root.resolve())
    for label, raw in (("workspace-posix-path", posix_root), ("workspace-win-path", win_root)):
        if len(raw) >= 4:
            patterns.append((label, re.compile(re.escape(raw), re.IGNORECASE)))
    return patterns


def scan_text_for_keywords(
    text: str,
    target_label: str,
    root_patterns: list[tuple[str, re.Pattern[str]]],
    violations: list[str],
    rule_id: str,
    line_numbered: bool = True,
) -> None:
    def report(kw: str, line_no: int | None, snippet: str) -> None:
        loc = f"{target_label}:{line_no}" if line_no is not None else target_label
        clean = snippet.strip()
        if len(clean) > 100:
            clean = clean[:100] + "..."
        add_violation(violations, rule_id, loc, f"forbidden keyword '{kw}' in '{clean}'")

    if line_numbered:
        for idx, line in enumerate(text.splitlines(), start=1):
            for kw, pat in FORBIDDEN_CASE_INSENSITIVE:
                if pat.search(line):
                    report(kw, idx, line)
            for kw, pat in FORBIDDEN_CASE_SENSITIVE:
                if pat.search(line):
                    report(kw, idx, line)
            for kw, pat in root_patterns:
                if pat.search(line):
                    report(kw, idx, line)
            if RUNTIME_PATH_RE.search(line):
                report("Runtime/", idx, line)
    else:
        for kw, pat in FORBIDDEN_CASE_INSENSITIVE + FORBIDDEN_CASE_SENSITIVE + root_patterns:
            m = pat.search(text)
            if m:
                start = max(0, m.start() - 20)
                end = min(len(text), m.end() + 20)
                report(kw, None, text[start:end])
        m = RUNTIME_PATH_RE.search(text)
        if m:
            start = max(0, m.start() - 20)
            end = min(len(text), m.end() + 20)
            report("Runtime/", None, text[start:end])


def discover_module_csprojs(root: Path) -> list[Path]:
    modules_dir = root / "modules"
    if not modules_dir.exists():
        return []
    result: list[Path] = []
    for csproj in sorted(modules_dir.rglob("*.csproj")):
        rel_parts_lower = {p.lower() for p in csproj.relative_to(modules_dir).parts[:-1]}
        if "bin" in rel_parts_lower or "obj" in rel_parts_lower or csproj.name.endswith("_wpftmp.csproj"):
            continue
        result.append(csproj)
    return result


def discover_core_csprojs(root: Path) -> tuple[list[Path], list[Path]]:
    csconfig_dir = root / "nuttx" / "tools" / "CSConfig"
    expected_core = [
        csconfig_dir / "AuthorCompiler" / "CSConfig.AuthorCompiler.csproj",
        csconfig_dir / "Config" / "CSConfig.Config.csproj",
        csconfig_dir / "Hardware" / "CSConfig.Hardware.csproj",
        csconfig_dir / "Codegen" / "CSConfig.Codegen.csproj",
        csconfig_dir / "Hosting" / "CSConfig.Hosting.csproj",
        csconfig_dir / "Cli" / "CSConfig.Cli.csproj",
        csconfig_dir / "Wpf" / "CSConfig.Wpf.csproj",
        csconfig_dir / "Wpf" / "Tests" / "HostChecks.csproj",
        csconfig_dir / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj",
    ]
    missing = [p for p in expected_core if not p.is_file()]
    discovered: list[Path] = []
    seen: set[Path] = set()

    for p in expected_core:
        if p.is_file():
            resolved = p.resolve()
            if resolved not in seen:
                seen.add(resolved)
                discovered.append(p)

    scan_dirs = [csconfig_dir / mod for mod in GENERIC_MODULE_DIRS] + [csconfig_dir / "Hosts" / "NuttX"]
    for scan_dir in scan_dirs:
        if not scan_dir.is_dir():
            continue
        for csproj in sorted(scan_dir.rglob("*.csproj")):
            rel_parts_lower = {p.lower() for p in csproj.relative_to(scan_dir).parts[:-1]}
            if "bin" in rel_parts_lower or "obj" in rel_parts_lower or csproj.name.endswith("_wpftmp.csproj"):
                continue
            resolved = csproj.resolve()
            if resolved not in seen:
                seen.add(resolved)
                discovered.append(csproj)

    return discovered, missing


def resolve_core_policy(csproj: Path, csconfig_dir: Path, asm_name: str) -> tuple[dict[str, object], bool]:
    try:
        rel = csproj.relative_to(csconfig_dir)
        rel_posix = rel.as_posix()
        if rel_posix == "Wpf/Tests/HostChecks.csproj":
            rule = DEPENDENCY_RULES["HostChecks"]
            return rule, bool(rule["generic"])
        if rel.parts and rel.parts[0] in GENERIC_MODULE_DIRS:
            rule = DEPENDENCY_RULES[f"CSConfig.{rel.parts[0]}"]
            return rule, True
        if rel_posix.startswith("Hosts/NuttX/"):
            return DEPENDENCY_RULES["CSConfig.NuttX"], False
    except ValueError:
        pass
    if asm_name != "HostChecks" and asm_name in DEPENDENCY_RULES:
        rule = DEPENDENCY_RULES[asm_name]
        return rule, bool(rule["generic"])
    return DEPENDENCY_RULES["CSConfig.NuttX"], False


def _resolve_csconfig_layer(rel_csproj: str, raw_expr: str, root: Path | None = None) -> str | None:
    norm = MSBUILD_THIS_FILE_DIR_RE.sub("", raw_expr.strip()).replace("\\", "/")
    if not norm or "$(" in norm or "%(" in norm:
        return None
    if norm.startswith("/") or re.match(r"^[A-Za-z]:/", norm):
        if root is None:
            return None
        try:
            joined = Path(norm).resolve().relative_to(root.resolve()).as_posix()
        except ValueError:
            return None
    else:
        csproj_dir = posixpath.dirname(rel_csproj)
        joined = posixpath.normpath(posixpath.join(csproj_dir, norm))
        if joined in {".", ".."} or joined.startswith("../"):
            return None
    joined_lower = joined.lower()
    prefix = "nuttx/tools/csconfig/"
    if not joined_lower.startswith(prefix):
        return None
    parts = [p for p in joined_lower[len(prefix):].split("/") if p]
    if not parts:
        return None
    if parts[0] == "hosts" and len(parts) >= 2 and parts[1] == "nuttx":
        return "CSConfig.NuttX"
    return CSCONFIG_LAYER_ASSEMBLIES.get(parts[0])


def _check_xml_dependencies(
    rel: str,
    info: CsprojInfo,
    forbidden_direct: set[str],
    is_generic: bool,
    is_module: bool,
    violations: list[str],
    root: Path | None = None,
) -> None:
    prefix = "module " if is_module else ""
    forbidden_direct_lower = {name.lower() for name in forbidden_direct}

    for pref in info.project_refs:
        norm_pref = posixpath.normpath(pref.replace("\\", "/"))
        ref_name = extract_ref_assembly_name(norm_pref)
        layer_asm = _resolve_csconfig_layer(rel, pref, root)
        if (
            ref_name.lower() in forbidden_direct_lower
            or (layer_asm is not None and layer_asm.lower() in forbidden_direct_lower)
            or RUNTIME_SEG_RE.search(norm_pref)
            or "runtime" in norm_pref.lower()
        ):
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden direct ProjectReference '{ref_name}' ({pref})")

    for inc in info.ref_includes:
        ref_name = extract_ref_assembly_name(inc)
        inc_lower = inc.lower()
        if (
            ref_name.lower() in forbidden_direct_lower
            or "runtime" in inc_lower
            or (is_generic and ("nuttx" in inc_lower or "devicetree" in inc_lower))
        ):
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden direct Reference '{ref_name}' ({inc})")

    for hp in info.ref_hint_paths + info.pkg_hint_paths:
        norm = posixpath.normpath(hp.replace("\\", "/"))
        norm_lower = norm.lower()
        stem_lower = Path(norm).stem.lower()
        layer_asm = _resolve_csconfig_layer(rel, hp, root)
        if (
            stem_lower in forbidden_direct_lower
            or (layer_asm is not None and layer_asm.lower() in forbidden_direct_lower)
            or RUNTIME_SEG_RE.search(norm)
            or "csconfig.runtime" in norm_lower
            or (is_generic and (HOSTS_NUTTX_SEG_RE.search(norm) or DEVICETREE_SEG_RE.search(norm) or "nuttx" in norm_lower))
            or (is_module and (HOSTS_NUTTX_SEG_RE.search(norm) or TOOLS_DEVICETREE_SEG_RE.search(norm)))
        ):
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden Reference HintPath '{hp}'")

    for pkg in info.pkg_includes:
        pkg_name = extract_ref_assembly_name(pkg)
        pkg_lower = pkg.lower()
        if (
            pkg_name.lower() in forbidden_direct_lower
            or "runtime" in pkg_lower
            or (is_generic and ("nuttx" in pkg_lower or "devicetree" in pkg_lower))
        ):
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden PackageReference '{pkg}'")

    for is_compile, inc in [(True, x) for x in info.compile_includes] + [(False, x) for x in info.other_includes]:
        norm = posixpath.normpath(inc.replace("\\", "/"))
        kind = "<Compile>" if is_compile else "source/resource include"
        if is_compile:
            layer_asm = _resolve_csconfig_layer(rel, inc, root)
            if layer_asm is not None and layer_asm.lower() in forbidden_direct_lower:
                add_violation(
                    violations,
                    "DEP-DIRECT",
                    rel,
                    f"{prefix}forbidden cross-layer <Compile> reference to {layer_asm} ('{inc}')",
                )
        if is_generic:
            if RUNTIME_SEG_RE.search(norm) or HOSTS_NUTTX_SEG_RE.search(norm) or DEVICETREE_SEG_RE.search(norm):
                add_violation(violations, "DEP-DIRECT", rel, f"forbidden {kind} reference '{inc}'")
        elif not is_module:
            if RUNTIME_SEG_RE.search(norm):
                add_violation(violations, "DEP-DIRECT", rel, f"forbidden Runtime {kind} reference '{inc}'")
            elif DEVICETREE_SEG_RE.search(norm):
                add_violation(violations, "DEP-DIRECT", rel, f"forbidden DeviceTree {kind} reference '{inc}'")
        else:
            if RUNTIME_SEG_RE.search(norm) or HOSTS_NUTTX_SEG_RE.search(norm) or TOOLS_DEVICETREE_SEG_RE.search(norm):
                add_violation(violations, "DEP-DIRECT", rel, f"module forbidden {kind} reference '{inc}'")

    for inc in info.analyzer_includes:
        norm = posixpath.normpath(inc.replace("\\", "/"))
        stem_lower = Path(norm).stem.lower()
        layer_asm = _resolve_csconfig_layer(rel, inc, root)
        if stem_lower in forbidden_direct_lower or (layer_asm is not None and layer_asm.lower() in forbidden_direct_lower):
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden <Analyzer> reference '{inc}'")

    for inc in info.xaml_includes:
        layer_asm = _resolve_csconfig_layer(rel, inc, root)
        if layer_asm is not None and layer_asm.lower() in forbidden_direct_lower:
            add_violation(violations, "DEP-DIRECT", rel, f"{prefix}forbidden XAML <Page>/<ApplicationDefinition> reference to {layer_asm} ('{inc}')")


def check_source_tree(
    root: Path,
    allow_wpf_tests_nuttx: bool,
    violations: list[str],
) -> tuple[list[tuple[Path, str, bool]], list[tuple[Path, str]]]:
    csconfig_dir = root / "nuttx" / "tools" / "CSConfig"
    root_patterns = build_path_leak_patterns(root)

    core_csprojs, missing_core = discover_core_csprojs(root)
    for missing in missing_core:
        add_violation(violations, "DEP-MISSING", missing.relative_to(root).as_posix(), "expected .csproj is missing")

    discovered_core: list[tuple[Path, str, bool]] = []
    for csproj in core_csprojs:
        info = parse_csproj_info(csproj)
        rel = csproj.relative_to(root).as_posix()
        rule, is_generic = resolve_core_policy(csproj, csconfig_dir, info.asm_name)
        discovered_core.append((csproj, info.asm_name, is_generic))

        forbidden_direct: set[str] = rule["forbidden_direct"]  # type: ignore[assignment]
        _check_xml_dependencies(rel, info, forbidden_direct, is_generic=is_generic, is_module=False, violations=violations, root=root)

        if is_generic:
            for attr in info.asm_attrs:
                if "AssemblyMetadataAttribute" in attr:
                    add_violation(violations, "ATTR-LEAK", rel, f"generic module must not declare '{attr}'")

    module_host_csprojs: list[tuple[Path, str]] = []
    for csproj in discover_module_csprojs(root):
        info = parse_csproj_info(csproj)
        rel = csproj.relative_to(root).as_posix()
        module_host_csprojs.append((csproj, info.asm_name))
        _check_xml_dependencies(
            rel,
            info,
            MODULE_HOST_FORBIDDEN_DIRECT,
            is_generic=False,
            is_module=True,
            violations=violations,
            root=root,
        )

    # Source keyword scan across generic modules BEFORE running dotnet build.
    for mod_name in GENERIC_MODULE_DIRS:
        mod_dir = csconfig_dir / mod_name
        if not mod_dir.is_dir():
            continue
        for file_path in sorted(mod_dir.rglob("*")):
            if not file_path.is_file():
                continue
            rel_mod = file_path.relative_to(mod_dir).as_posix()
            parts_lower = {p.lower() for p in file_path.relative_to(mod_dir).parts[:-1]}
            if parts_lower & {"bin", "obj", "__pycache__"}:
                continue
            if mod_name == "Config" and (rel_mod.startswith("Tests/") or rel_mod.startswith("Examples/")):
                continue
            if allow_wpf_tests_nuttx and mod_name == "Wpf" and rel_mod.startswith("Tests/"):
                continue
            if file_path.suffix.lower() not in SCAN_EXTENSIONS:
                continue
            try:
                text = file_path.read_text(encoding="utf-8", errors="ignore")
            except OSError as exc:
                add_violation(violations, "SRC-IO", file_path.relative_to(root).as_posix(), str(exc))
                continue
            scan_text_for_keywords(
                text,
                file_path.relative_to(root).as_posix(),
                root_patterns,
                violations,
                rule_id="SRC-KW",
                line_numbered=True,
            )

    return discovered_core, module_host_csprojs


# ---------------------------------------------------------------------------
# Pure-Python PE / ECMA-335 CLR Metadata Parser
# ---------------------------------------------------------------------------

def _read_compressed_uint(buf: bytes, pos: int) -> tuple[int, int]:
    b0 = buf[pos]
    if (b0 & 0x80) == 0:
        return b0, pos + 1
    if (b0 & 0xC0) == 0x80:
        b1 = buf[pos + 1]
        return ((b0 & 0x3F) << 8) | b1, pos + 2
    b1, b2, b3 = buf[pos + 1], buf[pos + 2], buf[pos + 3]
    return ((b0 & 0x1F) << 24) | (b1 << 16) | (b2 << 8) | b3, pos + 4


def _parse_pe_clr(dll_path: Path) -> dict[str, object]:
    data = dll_path.read_bytes()
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise ValueError(f"Not a valid PE file: {dll_path}")
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if data[e_lfanew : e_lfanew + 4] != b"PE\x00\x00":
        raise ValueError(f"Missing PE signature: {dll_path}")

    coff_off = e_lfanew + 4
    num_sections, = struct.unpack_from("<H", data, coff_off + 2)
    opt_hdr_size, = struct.unpack_from("<H", data, coff_off + 16)
    opt_off = coff_off + 20
    magic, = struct.unpack_from("<H", data, opt_off)
    if magic == 0x010B:  # PE32
        dd_off = opt_off + 96
    elif magic == 0x020B:  # PE32+
        dd_off = opt_off + 112
    else:
        raise ValueError(f"Unsupported PE optional magic 0x{magic:04x}: {dll_path}")

    cli_rva, cli_size = struct.unpack_from("<II", data, dd_off + 14 * 8)
    if cli_rva == 0 or cli_size < 0x48:
        raise ValueError(f"Not a managed CLR assembly: {dll_path}")

    sec_off = opt_off + opt_hdr_size
    sections: list[tuple[int, int, int, int]] = []
    for i in range(num_sections):
        off = sec_off + i * 40
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", data, off + 8)
        sections.append((va, max(vsize, rsize), rptr, rsize))

    def rva_to_off(rva: int) -> int:
        for va, vspan, rptr, rsize in sections:
            if va <= rva < va + vspan:
                delta = rva - va
                if delta < rsize:
                    return rptr + delta
        raise ValueError(f"RVA 0x{rva:08x} outside sections in {dll_path}")

    cli_off = rva_to_off(cli_rva)
    meta_rva, meta_size = struct.unpack_from("<II", data, cli_off + 8)
    res_rva, res_size = struct.unpack_from("<II", data, cli_off + 24)

    meta_off = rva_to_off(meta_rva)
    if data[meta_off : meta_off + 4] != b"BSJB":
        raise ValueError(f"Missing BSJB metadata root in {dll_path}")

    ver_len, = struct.unpack_from("<I", data, meta_off + 12)
    pos = meta_off + 16 + ((ver_len + 3) & ~3)
    num_streams, = struct.unpack_from("<H", data, pos + 2)
    pos += 4

    streams: dict[str, bytes] = {}
    for _ in range(num_streams):
        s_off, s_size = struct.unpack_from("<II", data, pos)
        pos += 8
        nul = data.index(b"\x00", pos)
        s_name = data[pos:nul].decode("ascii", errors="replace")
        pos = (nul + 1 + 3) & ~3
        streams[s_name] = data[meta_off + s_off : meta_off + s_off + s_size]

    resources_bytes = b""
    if res_rva != 0 and res_size > 0:
        res_off = rva_to_off(res_rva)
        resources_bytes = data[res_off : res_off + res_size]

    assembly_refs = _parse_assembly_refs(streams.get("#~") or streams.get("#-"), streams.get("#Strings", b""))
    user_strings = _parse_us_stream(streams.get("#US", b""))
    strings_entries = [s.decode("utf-8", errors="ignore") for s in streams.get("#Strings", b"").split(b"\x00") if s]

    return {
        "assembly_refs": assembly_refs,
        "strings": strings_entries,
        "user_strings": user_strings,
        "blob": streams.get("#Blob", b""),
        "resources": resources_bytes,
    }


def _parse_us_stream(us_blob: bytes) -> list[str]:
    result: list[str] = []
    pos = 1 if len(us_blob) > 0 else 0
    while pos < len(us_blob):
        ln, next_pos = _read_compressed_uint(us_blob, pos)
        pos = next_pos
        if ln == 0:
            continue
        end = min(pos + ln, len(us_blob))
        chunk = us_blob[pos:end]
        pos = end
        # ECMA-335 II.24.2.4: trailing 1 byte is terminal flag (odd byte count).
        payload = chunk[:-1] if (len(chunk) % 2 == 1) else chunk
        if payload:
            result.append(payload.decode("utf-16-le", errors="ignore"))
    return result


def _parse_assembly_refs(tables_blob: bytes | None, strings_blob: bytes) -> list[str]:
    if not tables_blob or len(tables_blob) < 24:
        return []
    heap_sizes = tables_blob[6]
    str_sz = 4 if (heap_sizes & 0x01) else 2
    guid_sz = 4 if (heap_sizes & 0x02) else 2
    blob_sz = 4 if (heap_sizes & 0x04) else 2
    valid_mask, = struct.unpack_from("<Q", tables_blob, 8)

    pos = 24
    rows: dict[int, int] = {}
    for tid in range(64):
        if (valid_mask >> tid) & 1:
            rows[tid], = struct.unpack_from("<I", tables_blob, pos)
            pos += 4

    if 0x23 not in rows or rows[0x23] == 0:
        return []

    def simple(tid: int) -> int:
        return 4 if rows.get(tid, 0) >= 65536 else 2

    def coded(tag_bits: int, tids: tuple[int | None, ...]) -> int:
        mx = max((rows.get(t, 0) for t in tids if t is not None), default=0)
        return 4 if mx >= (1 << (16 - tag_bits)) else 2

    type_def_or_ref = coded(2, (0x02, 0x01, 0x1B))
    has_constant = coded(2, (0x04, 0x08, 0x17))
    has_custom_attr = coded(
        5,
        (0x06, 0x04, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x00, 0x0E, 0x17, 0x14, 0x11, 0x1A, 0x1B, 0x20, 0x23, 0x26, 0x27, 0x28, 0x2A, 0x2C, 0x2B),
    )
    has_field_marshal = coded(1, (0x04, 0x08))
    has_decl_sec = coded(2, (0x02, 0x06, 0x20))
    member_ref_parent = coded(3, (0x02, 0x01, 0x1A, 0x06, 0x1B))
    has_semantics = coded(1, (0x14, 0x17))
    method_def_or_ref = coded(1, (0x06, 0x0A))
    member_forwarded = coded(1, (0x04, 0x06))
    custom_attr_type = coded(3, (None, None, 0x06, 0x0A, None))
    resolution_scope = coded(2, (0x00, 0x1A, 0x23, 0x01))

    row_sizes = {
        0x00: 2 + str_sz + 3 * guid_sz,
        0x01: resolution_scope + 2 * str_sz,
        0x02: 4 + 2 * str_sz + type_def_or_ref + simple(0x04) + simple(0x06),
        0x03: simple(0x04),
        0x04: 2 + str_sz + blob_sz,
        0x05: simple(0x06),
        0x06: 8 + str_sz + blob_sz + simple(0x08),
        0x07: simple(0x08),
        0x08: 4 + str_sz,
        0x09: simple(0x02) + type_def_or_ref,
        0x0A: member_ref_parent + str_sz + blob_sz,
        0x0B: 2 + has_constant + blob_sz,
        0x0C: has_custom_attr + custom_attr_type + blob_sz,
        0x0D: has_field_marshal + blob_sz,
        0x0E: 2 + has_decl_sec + blob_sz,
        0x0F: 6 + simple(0x02),
        0x10: 4 + simple(0x04),
        0x11: blob_sz,
        0x12: simple(0x02) + simple(0x14),
        0x13: simple(0x14),
        0x14: 2 + str_sz + type_def_or_ref,
        0x15: simple(0x02) + simple(0x17),
        0x16: simple(0x17),
        0x17: 2 + str_sz + blob_sz,
        0x18: 2 + simple(0x06) + has_semantics,
        0x19: simple(0x02) + 2 * method_def_or_ref,
        0x1A: str_sz,
        0x1B: blob_sz,
        0x1C: 2 + member_forwarded + str_sz + simple(0x1A),
        0x1D: 4 + simple(0x04),
        0x1E: 8,
        0x1F: 4,
        0x20: 16 + blob_sz + 2 * str_sz,
        0x21: 4,
        0x22: 12,
        0x23: 12 + blob_sz + 2 * str_sz + blob_sz,
    }

    for tid in range(0x23):
        cnt = rows.get(tid, 0)
        if cnt > 0:
            if tid not in row_sizes:
                raise ValueError(f"Unsupported CLR table 0x{tid:02x} before AssemblyRef")
            pos += cnt * row_sizes[tid]

    ref_count = rows[0x23]
    ref_row_sz = row_sizes[0x23]
    name_rel_off = 12 + blob_sz
    names: list[str] = []
    for i in range(ref_count):
        row_off = pos + i * ref_row_sz
        if str_sz == 4:
            str_idx, = struct.unpack_from("<I", tables_blob, row_off + name_rel_off)
        else:
            str_idx, = struct.unpack_from("<H", tables_blob, row_off + name_rel_off)
        nul = strings_blob.index(b"\x00", str_idx)
        names.append(strings_blob[str_idx:nul].decode("utf-8", errors="replace"))
    return names


def scan_binary_stream_bytes(
    raw: bytes,
    label: str,
    root_patterns: list[tuple[str, re.Pattern[str]]],
    violations: list[str],
) -> None:
    if not raw:
        return
    # Scan UTF-8, UTF-16-LE even offset (0), and UTF-16-LE odd offset (1)
    # because #Blob Constant / BAML entries can sit at arbitrary byte alignments.
    utf8_text = raw.decode("utf-8", errors="ignore")
    scan_text_for_keywords(utf8_text, label + " utf8", root_patterns, violations, "BIN-KW", line_numbered=False)
    for align in (0, 1):
        sub = raw[align:]
        if len(sub) >= 2:
            if len(sub) % 2 == 1:
                sub = sub[:-1]
            u16_text = sub.decode("utf-16-le", errors="ignore")
            scan_text_for_keywords(u16_text, f"{label} utf16+{align}", root_patterns, violations, "BIN-KW", line_numbered=False)


def inspect_built_outputs(
    root: Path,
    artifacts_dir: Path,
    core_projects: list[tuple[Path, str, bool]],
    module_hosts: list[tuple[Path, str]],
    violations: list[str],
) -> None:
    root_patterns = build_path_leak_patterns(root)
    csconfig_dir = root / "nuttx" / "tools" / "CSConfig"

    # All core projects + transitive generic projects (Config, Hardware, Codegen, Hosting)
    all_targets: list[tuple[str, str, bool, bool]] = []
    for csproj, asm_name, is_generic in core_projects:
        all_targets.append((csproj.relative_to(root).as_posix(), asm_name, is_generic, False))
    for csproj, asm_name in module_hosts:
        all_targets.append((csproj.relative_to(root).as_posix(), asm_name, False, True))

    for rel_proj, asm_name, is_generic, is_module_host in all_targets:
        proj_stem = (root / rel_proj).stem
        bin_dir = artifacts_dir / "bin" / proj_stem / "release"
        dll_path = bin_dir / f"{asm_name}.dll"
        deps_path = bin_dir / f"{asm_name}.deps.json"
        if not dll_path.is_file():
            fallback_bin_dir = artifacts_dir / "bin" / asm_name / "release"
            fallback_dll = fallback_bin_dir / f"{asm_name}.dll"
            if fallback_dll.is_file():
                bin_dir = fallback_bin_dir
                dll_path = fallback_dll
                deps_path = fallback_bin_dir / f"{asm_name}.deps.json"

        if not dll_path.is_file():
            add_violation(violations, "BIN-MISSING", rel_proj, f"compiled DLL not found at {dll_path}")
            continue
        if not deps_path.is_file():
            add_violation(violations, "BIN-MISSING", rel_proj, f".deps.json not found at {deps_path}")
            continue

        core_rule: dict[str, object] | None = None
        if not is_module_host:
            core_rule, _ = resolve_core_policy(root / rel_proj, csconfig_dir, asm_name)

        # 1. Check .deps.json direct dependencies and transitive target closure
        deps_doc = json.loads(deps_path.read_text(encoding="utf-8"))
        targets = deps_doc.get("targets", {})
        if not targets:
            add_violation(violations, "DEP-JSON", deps_path.name, "missing 'targets' in .deps.json")
        else:
            tfm_key = next(iter(targets))
            tfm_map = targets[tfm_key]
            target_pkgs = {k.split("/", 1)[0] for k in tfm_map.keys()}
            own_entry = next((v for k, v in tfm_map.items() if k.split("/", 1)[0].lower() == asm_name.lower()), None)
            direct_deps = set(own_entry.get("dependencies", {}).keys()) if own_entry else set()

            if is_module_host:
                mod_forbidden_lower = {x.lower() for x in MODULE_HOST_FORBIDDEN_DIRECT}
                for bad in sorted(d for d in direct_deps if d.lower() in mod_forbidden_lower):
                    add_violation(violations, "DEP-DIRECT", deps_path.name, f"module host forbidden direct dependency '{bad}'")
            else:
                assert core_rule is not None
                forbidden_dir: set[str] = core_rule["forbidden_direct"]  # type: ignore[assignment]
                forbidden_trans: set[str] = core_rule["forbidden_transitive"]  # type: ignore[assignment]
                forbidden_dir_lower = {x.lower() for x in forbidden_dir}
                forbidden_trans_lower = {x.lower() for x in forbidden_trans}
                for bad in sorted(d for d in direct_deps if d.lower() in forbidden_dir_lower):
                    add_violation(violations, "DEP-DIRECT", deps_path.name, f"forbidden direct dependency '{bad}'")
                for bad in sorted(p for p in target_pkgs if p.lower() in forbidden_trans_lower):
                    add_violation(violations, "DEP-TRANS", deps_path.name, f"forbidden transitive dependency '{bad}'")

        # 2. Check PE/CLR AssemblyRef + #Strings/#US/#Blob/Resources
        pe_info = _parse_pe_clr(dll_path)
        asm_refs: list[str] = pe_info["assembly_refs"]  # type: ignore[assignment]
        forbidden_direct = (
            MODULE_HOST_FORBIDDEN_DIRECT
            if is_module_host
            else core_rule["forbidden_direct"]  # type: ignore[index]
        )
        forbidden_direct_lower = {x.lower() for x in forbidden_direct}
        for ref in sorted(set(asm_refs)):
            if ref.lower() in forbidden_direct_lower:
                add_violation(violations, "PE-ASMREF", dll_path.name, f"forbidden AssemblyRef '{ref}'")

        if is_generic:
            strings_list: list[str] = pe_info["strings"]  # type: ignore[assignment]
            us_list: list[str] = pe_info["user_strings"]  # type: ignore[assignment]
            blob_bytes: bytes = pe_info["blob"]  # type: ignore[assignment]
            res_bytes: bytes = pe_info["resources"]  # type: ignore[assignment]

            for s in strings_list:
                scan_text_for_keywords(s, f"{dll_path.name} (#Strings)", root_patterns, violations, "BIN-KW", line_numbered=False)
            for s in us_list:
                scan_text_for_keywords(s, f"{dll_path.name} (#US)", root_patterns, violations, "BIN-KW", line_numbered=False)
            scan_binary_stream_bytes(blob_bytes, f"{dll_path.name} (#Blob)", root_patterns, violations)
            scan_binary_stream_bytes(res_bytes, f"{dll_path.name} (CLR Resources)", root_patterns, violations)


def build_projects(root: Path, artifacts_dir: Path, violations: list[str]) -> None:
    csconfig_dir = root / "nuttx" / "tools" / "CSConfig"
    core_csprojs, _ = discover_core_csprojs(root)
    build_targets = [
        p for p in core_csprojs
        if p.relative_to(csconfig_dir).as_posix() not in CANONICAL_LIBRARY_CSPROJS
    ]
    build_targets.extend(discover_module_csprojs(root))

    for csproj in build_targets:
        if not csproj.is_file():
            continue
        cmd = [
            "dotnet",
            "build",
            str(csproj),
            "-c",
            "Release",
            "-m:1",
            "--disable-build-servers",
            "--nologo",
            "-v:q",
            "--artifacts-path",
            str(artifacts_dir),
        ]
        res = subprocess.run(cmd, cwd=str(root), capture_output=True, text=True, encoding="utf-8", errors="replace")
        if res.returncode != 0:
            add_violation(
                violations,
                "BUILD",
                csproj.relative_to(root).as_posix(),
                f"dotnet build failed (rc={res.returncode}): {(res.stdout + res.stderr).strip()}",
            )


def run_self_tests(real_root: Path) -> int:
    print("Running check_architecture_boundaries.py --self-test ...")
    with tempfile.TemporaryDirectory(prefix="csconfig-boundary-selftest-") as tmp:
        tmp_path = Path(tmp)

        # 1. Hygiene negative test: stray Runtime/, nuttx/tools/DeviceTree/, and bin/
        syn1 = tmp_path / "hygiene"
        (syn1 / "nuttx" / "tools" / "CSConfig" / "Runtime").mkdir(parents=True)
        (syn1 / "nuttx" / "tools" / "DeviceTree").mkdir(parents=True)
        (syn1 / "modules" / "demo" / "bin").mkdir(parents=True)
        v1: list[str] = []
        check_hygiene(syn1, v1)
        assert any("[RULE HYGIENE]" in v and "Runtime" in v for v in v1), f"Missed Runtime hygiene: {v1}"
        assert any("[RULE HYGIENE]" in v and "DeviceTree" in v for v in v1), f"Missed DeviceTree hygiene: {v1}"
        assert any("[RULE HYGIENE]" in v and "bin" in v for v in v1), f"Missed bin hygiene: {v1}"

        # 2. Source & .csproj XML negative tests: DEP-DIRECT, ATTR-LEAK, SRC-KW
        syn2 = tmp_path / "src_neg"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn2 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn2 / "nuttx" / "tools" / "CSConfig" / "Codegen" / "CSConfig.Codegen.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../Config/CSConfig.Config.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn2 / "nuttx" / "tools" / "CSConfig" / "Cli" / "CSConfig.Cli.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<AssemblyAttribute Include="System.Reflection.AssemblyMetadataAttribute" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn2 / "nuttx" / "tools" / "CSConfig" / "Wpf" / "Bad.cs").write_text(
            'var x = "CONFIG_FOO";\nvar y = "Nuttx";\n',
            encoding="utf-8",
        )
        # Verify CSCONFIG_HOST_PLUGIN is NOT flagged as CONFIG_
        (syn2 / "nuttx" / "tools" / "CSConfig" / "Cli" / "Safe.cs").write_text(
            'const string Env = "CSCONFIG_HOST_PLUGIN";\n',
            encoding="utf-8",
        )
        v2: list[str] = []
        check_source_tree(syn2, allow_wpf_tests_nuttx=False, violations=v2)
        assert any("[RULE DEP-DIRECT]" in v and "CSConfig.Config" in v for v in v2), f"Missed DEP-DIRECT: {v2}"
        assert any("[RULE ATTR-LEAK]" in v and "CSConfig.Cli.csproj" in v for v in v2), f"Missed ATTR-LEAK: {v2}"
        assert any("[RULE SRC-KW]" in v and "CONFIG_" in v for v in v2), f"Missed SRC-KW CONFIG_: {v2}"
        assert any("[RULE SRC-KW]" in v and "nuttx" in v for v in v2), f"Missed SRC-KW nuttx: {v2}"
        assert not any("Safe.cs" in v for v in v2), f"False positive on CSCONFIG_HOST_PLUGIN: {v2}"

        # 3. Binary stream negative test (#Blob odd UTF-16 offset + #US + CLR Resources)
        v3: list[str] = []
        odd_blob = b"\x00" + "CONFIG_SECRET".encode("utf-16-le")
        scan_binary_stream_bytes(odd_blob, "Fake.dll (#Blob)", [], v3)
        assert any("[RULE BIN-KW]" in v and "utf16+1" in v and "CONFIG_" in v for v in v3), f"Missed odd-aligned BIN-KW: {v3}"

        # 4. Real PE/CLR + .deps.json negative fixture using freshly built real assemblies if available
        # Build Config & NuttX into temp dir, then inject fake forbidden .deps.json edge & verify PE AssemblyRef parser.
        csconfig_dir = real_root / "nuttx" / "tools" / "CSConfig"
        art = tmp_path / "art"
        nuttx_csproj = csconfig_dir / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj"
        if nuttx_csproj.is_file():
            res = subprocess.run(
                [
                    "dotnet",
                    "build",
                    str(nuttx_csproj),
                    "-c",
                    "Release",
                    "-m:1",
                    "--disable-build-servers",
                    "--nologo",
                    "-v:q",
                    "--artifacts-path",
                    str(art),
                ],
                cwd=str(real_root),
                capture_output=True,
                text=True,
            )
            assert res.returncode == 0, f"Self-test build failed: {res.stdout}{res.stderr}"
            nuttx_dll = art / "bin" / "CSConfig.NuttX" / "release" / "CSConfig.NuttX.dll"
            pe_info = _parse_pe_clr(nuttx_dll)
            refs: list[str] = pe_info["assembly_refs"]  # type: ignore[assignment]
            assert "CSConfig.Hosting" in refs and "CSConfig.Config" in refs, f"Unexpected PE AssemblyRefs: {refs}"

            # Check negative PE AssemblyRef detection by treating CSConfig.NuttX.dll as if it were CSConfig.Codegen
            fake_art = tmp_path / "fake_art" / "bin" / "CSConfig.Codegen" / "release"
            fake_art.mkdir(parents=True)
            shutil.copy2(nuttx_dll, fake_art / "CSConfig.Codegen.dll")
            fake_deps = {
                "targets": {
                    ".NETCoreApp,Version=v10.0": {
                        "CSConfig.Codegen/1.0.0": {"dependencies": {"CSConfig.Config": "1.0.0"}},
                        "CSConfig.Config/1.0.0": {},
                        "CSConfig.NuttX/1.0.0": {},
                    }
                }
            }
            (fake_art / "CSConfig.Codegen.deps.json").write_text(json.dumps(fake_deps), encoding="utf-8")
            v4: list[str] = []
            inspect_built_outputs(
                real_root,
                tmp_path / "fake_art",
                [(csconfig_dir / "Codegen" / "CSConfig.Codegen.csproj", "CSConfig.Codegen", True)],
                [],
                v4,
            )
            assert any("[RULE DEP-DIRECT]" in v and "CSConfig.Config" in v for v in v4), f"Missed DEP-DIRECT in deps.json: {v4}"
            assert any("[RULE DEP-TRANS]" in v and "CSConfig.NuttX" in v for v in v4), f"Missed DEP-TRANS in deps.json: {v4}"
            assert any("[RULE PE-ASMREF]" in v and "CSConfig.Config" in v for v in v4), f"Missed PE-ASMREF: {v4}"
            assert any("[RULE BIN-KW]" in v and "nuttx" in v.lower() for v in v4), f"Missed BIN-KW on NuttX strings: {v4}"

            # 8b. Nested .csproj inspect_built_outputs policy inheritance (no KeyError)
            nested_art = tmp_path / "nested_art" / "bin" / "NestedBad" / "release"
            nested_art.mkdir(parents=True)
            shutil.copy2(nuttx_dll, nested_art / "NestedBad.dll")
            nested_deps = {
                "targets": {
                    ".NETCoreApp,Version=v10.0": {
                        "NestedBad/1.0.0": {"dependencies": {"CSConfig.Codegen": "1.0.0"}},
                        "CSConfig.Codegen/1.0.0": {},
                        "CSConfig.NuttX/1.0.0": {},
                    }
                }
            }
            (nested_art / "NestedBad.deps.json").write_text(json.dumps(nested_deps), encoding="utf-8")
            v8b: list[str] = []
            inspect_built_outputs(
                real_root,
                tmp_path / "nested_art",
                [(csconfig_dir / "Hardware" / "Nested" / "Sub" / "NestedBad.csproj", "NestedBad", True)],
                [],
                v8b,
            )
            assert any("[RULE DEP-DIRECT]" in v and "CSConfig.Codegen" in v for v in v8b), f"Missed nested DEP-DIRECT: {v8b}"
            assert any("[RULE DEP-TRANS]" in v and "CSConfig.NuttX" in v for v in v8b), f"Missed nested DEP-TRANS: {v8b}"
            assert any("[RULE PE-ASMREF]" in v and "CSConfig.Hosting" in v for v in v8b), f"Missed nested PE-ASMREF: {v8b}"
            assert any("[RULE BIN-KW]" in v and "nuttx" in v.lower() for v in v8b), f"Missed nested BIN-KW: {v8b}"

        # 5. modules/ non-'host' .csproj discovery (positive + negative)
        syn5 = tmp_path / "mod_non_host"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn5 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn5 / "modules" / "ICS" / "devices" / "w25qxx").mkdir(parents=True)
        (syn5 / "modules" / "ICS" / "devices" / "w25qxx" / "W25qxx.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Codegen/CSConfig.Codegen.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn5 / "modules" / "ICS" / "devices" / "sensor").mkdir(parents=True)
        (syn5 / "modules" / "ICS" / "devices" / "sensor" / "Sensor.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Reference Include="Alias" HintPath="../../../../nuttx/tools/CSConfig/Config/bin/CSConfig.Config.dll" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn5 / "modules" / "ICS" / "boards" / "demo").mkdir(parents=True)
        (syn5 / "modules" / "ICS" / "boards" / "demo" / "Board.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<PackageReference Include="CSConfig.Wpf" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn5 / "modules" / "ICS" / "devices" / "badsrc").mkdir(parents=True)
        (syn5 / "modules" / "ICS" / "devices" / "badsrc" / "BadSrc.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../../../nuttx/tools/DeviceTree/DtbWriter.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn5 / "modules" / "ICS" / "devices" / "clean").mkdir(parents=True)
        (syn5 / "modules" / "ICS" / "devices" / "clean" / "CleanDevice.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Hardware/CSConfig.Hardware.csproj" />'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Hosts/NuttX/CSConfig.NuttX.csproj" />'
            '<Compile Include="../devicetree/PinMap.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v5: list[str] = []
        _, mod5 = check_source_tree(syn5, allow_wpf_tests_nuttx=False, violations=v5)
        mod5_names = {asm for _, asm in mod5}
        assert {"W25qxx", "Sensor", "Board", "BadSrc", "CleanDevice"} <= mod5_names, f"Missed non-host module discovery: {mod5_names}"
        assert any("W25qxx.csproj" in v and "CSConfig.Codegen" in v for v in v5), f"Missed non-host module ProjectReference: {v5}"
        assert any("Sensor.csproj" in v and "HintPath" in v for v in v5), f"Missed non-host module HintPath: {v5}"
        assert any("Board.csproj" in v and "CSConfig.Wpf" in v for v in v5), f"Missed non-host module PackageReference: {v5}"
        assert any("BadSrc.csproj" in v and "DeviceTree/DtbWriter.cs" in v for v in v5), f"Missed module tools/DeviceTree Compile: {v5}"
        assert not any("CleanDevice.csproj" in v for v in v5), f"False positive on CleanDevice.csproj: {v5}"

        # 6. <Reference> and <PackageReference> in generic modules (positive + negative)
        syn6 = tmp_path / "refs_generic"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn6 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn6 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Reference Include="CSConfig.Codegen, Version=1.0.0.0" />'
            '<Reference Include="Alias" HintPath="../Cli/bin/CSConfig.Cli.dll" />'
            '<Reference Include="Alias2"><HintPath>..\\Hosting\\CSConfig.Hosting.dll</HintPath></Reference>'
            '<Reference Include="Microsoft.CodeAnalysis" />'
            '<PackageReference Include="Microsoft.CodeAnalysis.CSharp" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn6 / "nuttx" / "tools" / "CSConfig" / "Codegen" / "CSConfig.Codegen.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<PackageReference Include="CSConfig.Config" />'
            '<PackageReference Include="NuttX.Sdk" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn6 / "nuttx" / "tools" / "CSConfig" / "Config" / "CSConfig.Config.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Reference Include="Microsoft.CodeAnalysis;Microsoft.CodeAnalysis.CSharp" HintPath="$(MSBuildToolsPath)/Roslyn/bincore/%(Identity).dll" />'
            '<PackageReference Include="System.Memory" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v6: list[str] = []
        check_source_tree(syn6, allow_wpf_tests_nuttx=False, violations=v6)
        assert any("CSConfig.Hardware.csproj" in v and "CSConfig.Codegen" in v for v in v6), f"Missed Reference Include: {v6}"
        assert any("CSConfig.Hardware.csproj" in v and "CSConfig.Cli.dll" in v for v in v6), f"Missed Reference HintPath attr: {v6}"
        assert any("CSConfig.Hardware.csproj" in v and "CSConfig.Hosting.dll" in v for v in v6), f"Missed Reference HintPath child: {v6}"
        assert any("CSConfig.Hardware.csproj" in v and "Microsoft.CodeAnalysis" in v and "CSharp" not in v for v in v6), f"Missed Hardware Microsoft.CodeAnalysis direct ref: {v6}"
        assert any("CSConfig.Hardware.csproj" in v and "Microsoft.CodeAnalysis.CSharp" in v for v in v6), f"Missed Hardware Microsoft.CodeAnalysis.CSharp direct ref: {v6}"
        assert any("CSConfig.Codegen.csproj" in v and "CSConfig.Config" in v for v in v6), f"Missed PackageReference forbidden dep: {v6}"
        assert any("CSConfig.Codegen.csproj" in v and "NuttX.Sdk" in v for v in v6), f"Missed PackageReference nuttx: {v6}"
        assert not any("CSConfig.Config.csproj" in v for v in v6), f"False positive on CSConfig.Config.csproj Roslyn/System.Memory refs: {v6}"

        # 7. <Compile Include> Hosts/NuttX & DeviceTree (no M2-B exemption) + positive control
        syn7 = tmp_path / "compile_includes"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn7 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn7 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../Hosts/NuttX/BoardProfiles.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn7 / "nuttx" / "tools" / "CSConfig" / "Codegen" / "CSConfig.Codegen.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../DeviceTree/DtbWriter.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn7 / "nuttx" / "tools" / "CSConfig" / "Cli" / "CSConfig.Cli.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="Safe.cs;../Hosts/NuttX/Helper.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn7 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../../DeviceTree/*.cs" Link="DeviceTree/%(Filename)%(Extension)" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v7: list[str] = []
        check_source_tree(syn7, allow_wpf_tests_nuttx=False, violations=v7)
        assert any("CSConfig.Hardware.csproj" in v and "Hosts/NuttX/BoardProfiles.cs" in v for v in v7), f"Missed <Compile> Hosts/NuttX: {v7}"
        assert any("CSConfig.Codegen.csproj" in v and "DeviceTree/DtbWriter.cs" in v for v in v7), f"Missed <Compile> DeviceTree: {v7}"
        assert any("CSConfig.Cli.csproj" in v and "Hosts/NuttX/Helper.cs" in v for v in v7), f"Missed semicolon-split <Compile>: {v7}"
        assert any("CSConfig.NuttX.csproj" in v and "DeviceTree/*.cs" in v for v in v7), f"Missed DeviceTree Compile rejection in NuttX: {v7}"

        # Positive control: CSConfig.NuttX.csproj compiling Convert/*.cs passes cleanly
        (syn7 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../Convert/SidecarSourceMap.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v7b: list[str] = []
        check_source_tree(syn7, allow_wpf_tests_nuttx=False, violations=v7b)
        assert not any("CSConfig.NuttX.csproj" in v for v in v7b), f"False positive on Convert/SidecarSourceMap.cs in NuttX: {v7b}"

        # 8. Nested .csproj inside generic module dir (XML + source scan, positive + negative)
        syn8 = tmp_path / "nested_generic"
        for d in ("AuthorCompiler", "Config", "Hardware/Nested/Sub", "Hardware/NestedClean", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn8 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn8 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "Nested" / "Sub" / "NestedBad.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../Codegen/CSConfig.Codegen.csproj" />'
            '<Compile Include="../../../DeviceTree/DtbWriter.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn8 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "Nested" / "Sub" / "Leak.cs").write_text(
            'const string K = "CONFIG_FOO";\n',
            encoding="utf-8",
        )
        (syn8 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "NestedClean" / "NestedClean.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../Config/CSConfig.Config.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v8: list[str] = []
        core8, _ = check_source_tree(syn8, allow_wpf_tests_nuttx=False, violations=v8)
        core8_names = {asm for _, asm, _ in core8}
        assert {"NestedBad", "NestedClean"} <= core8_names, f"Missed recursive core .csproj discovery: {core8_names}"
        assert any("NestedBad.csproj" in v and "CSConfig.Codegen" in v for v in v8), f"Missed nested DEP-DIRECT: {v8}"
        assert any("NestedBad.csproj" in v and "DeviceTree/DtbWriter.cs" in v for v in v8), f"Missed nested DeviceTree Compile: {v8}"
        assert any("Leak.cs" in v and "CONFIG_" in v for v in v8), f"Missed nested SRC-KW: {v8}"
        assert not any("NestedClean.csproj" in v for v in v8), f"False positive on NestedClean.csproj: {v8}"

        # 9. <Compile Update> and normalized ./.. path traversal regression tests
        syn9 = tmp_path / "compile_update_norm"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn9 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn9 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Update="..\\..\\DeviceTree\\DtbWriter.cs" />'
            '<Compile Include="../Hosts/./NuttX/Foo.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn9 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Update="../../../DeviceTree/Extra.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn9 / "modules" / "ICS" / "devices" / "w25qxx").mkdir(parents=True)
        (syn9 / "modules" / "ICS" / "devices" / "w25qxx" / "W25qxx.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Update="../../../../nuttx/tools/DeviceTree/DtbWriter.cs" />'
            '<Compile Include="../../../../nuttx/tools/CSConfig/../DeviceTree/Other.cs" />'
            '<Compile Include="../../../../nuttx/tools/CSConfig/Hosts/./NuttX/Families/UartFamily.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn9 / "modules" / "ICS" / "devices" / "clean").mkdir(parents=True)
        (syn9 / "modules" / "ICS" / "devices" / "clean" / "Clean.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../devicetree/./Foo.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v9: list[str] = []
        check_source_tree(syn9, allow_wpf_tests_nuttx=False, violations=v9)
        assert any("CSConfig.Hardware.csproj" in v and "DtbWriter.cs" in v for v in v9), f"Missed <Compile Update> in Hardware: {v9}"
        assert any("CSConfig.Hardware.csproj" in v and "Foo.cs" in v for v in v9), f"Missed normalized ./ in Hardware: {v9}"
        assert any("CSConfig.NuttX.csproj" in v and "Extra.cs" in v for v in v9), f"Missed <Compile Update> in NuttX: {v9}"
        assert any("W25qxx.csproj" in v and "DtbWriter.cs" in v for v in v9), f"Missed <Compile Update> in module: {v9}"
        assert any("W25qxx.csproj" in v and "Other.cs" in v for v in v9), f"Missed ../DeviceTree path traversal in module: {v9}"
        assert any("W25qxx.csproj" in v and "UartFamily.cs" in v for v in v9), f"Missed ./NuttX path traversal in module: {v9}"
        assert not any("Clean.csproj" in v for v in v9), f"False positive on Clean.csproj: {v9}"

        # 10. Case-insensitive forbidden_direct and MODULE_HOST_FORBIDDEN_DIRECT checks
        syn10 = tmp_path / "case_insensitive"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn10 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn10 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Reference Include="MyAlias"><HintPath>../Codegen/bin/Release/net10.0/csconfig.codegen.dll</HintPath></Reference>'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn10 / "modules" / "ICS" / "devices" / "w25qxx").mkdir(parents=True)
        (syn10 / "modules" / "ICS" / "devices" / "w25qxx" / "W25qxx.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Codegen/csconfig.codegen.csproj" />'
            '<Reference Include="csconfig.cli, Version=1.0.0.0" />'
            '<Reference Include="Alias"><HintPath>../../../../nuttx/tools/CSConfig/Hosting/bin/Release/net10.0/csconfig.hosting.dll</HintPath></Reference>'
            '<PackageReference Include="csconfig.wpf" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v10: list[str] = []
        check_source_tree(syn10, allow_wpf_tests_nuttx=False, violations=v10)
        assert any("CSConfig.Hardware.csproj" in v and "csconfig.codegen.dll" in v for v in v10), f"Missed lowercase HintPath in Hardware: {v10}"
        assert any("W25qxx.csproj" in v and "csconfig.codegen.csproj" in v for v in v10), f"Missed lowercase ProjectReference in module: {v10}"
        assert any("W25qxx.csproj" in v and "csconfig.cli" in v for v in v10), f"Missed lowercase Reference Include in module: {v10}"
        assert any("W25qxx.csproj" in v and "csconfig.hosting.dll" in v for v in v10), f"Missed lowercase HintPath in module: {v10}"
        assert any("W25qxx.csproj" in v and "csconfig.wpf" in v for v in v10), f"Missed lowercase PackageReference in module: {v10}"

        # 11. <AssemblyName> policy spoofing & M2-B exemption is_compile/path restriction
        syn11 = tmp_path / "spoof_policy"
        for d in ("AuthorCompiler", "Config/Sub", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX/Sub"):
            (syn11 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn11 / "nuttx" / "tools" / "CSConfig" / "Config" / "Sub" / "SpoofHostChecks.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><AssemblyName>HostChecks</AssemblyName></PropertyGroup><ItemGroup>'
            '<ProjectReference Include="../../Hardware/CSConfig.Hardware.csproj" />'
            '<ProjectReference Include="../../Codegen/CSConfig.Codegen.csproj" />'
            '<ProjectReference Include="../../Wpf/CSConfig.Wpf.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn11 / "nuttx" / "tools" / "CSConfig" / "Config" / "Sub" / "SpoofHosting.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><AssemblyName>CSConfig.Hosting</AssemblyName></PropertyGroup><ItemGroup>'
            '<ProjectReference Include="../../Hardware/CSConfig.Hardware.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn11 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<None Include="../../../DeviceTree/*.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn11 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "Sub" / "Other.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><AssemblyName>CSConfig.NuttX</AssemblyName></PropertyGroup><ItemGroup>'
            '<Compile Include="../../../DeviceTree/*.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v11: list[str] = []
        check_source_tree(syn11, allow_wpf_tests_nuttx=False, violations=v11)
        assert any("SpoofHostChecks.csproj" in v and "CSConfig.Hardware" in v for v in v11), f"Missed spoofed HostChecks Hardware ref: {v11}"
        assert any("SpoofHostChecks.csproj" in v and "CSConfig.Codegen" in v for v in v11), f"Missed spoofed HostChecks Codegen ref: {v11}"
        assert any("SpoofHostChecks.csproj" in v and "CSConfig.Wpf" in v for v in v11), f"Missed spoofed HostChecks Wpf ref: {v11}"
        assert any("SpoofHosting.csproj" in v and "CSConfig.Hardware" in v for v in v11), f"Missed spoofed CSConfig.Hosting Hardware ref: {v11}"
        assert any("CSConfig.NuttX.csproj" in v and "source/resource include" in v for v in v11), f"Missed non-Compile M2-B exemption check: {v11}"
        assert any("Hosts/NuttX/Sub/Other.csproj" in v and "DeviceTree/*.cs" in v for v in v11), f"Missed spoofed CSConfig.NuttX path check: {v11}"

        # 12. Custom <AssemblyName> in inspect_built_outputs (csproj.stem subdir + fallback)
        hw_dll = art / "bin" / "CSConfig.Hardware" / "release" / "CSConfig.Hardware.dll"
        if hw_dll.is_file():
            custom_art_ok = tmp_path / "custom_art_ok" / "bin" / "NestedCustom" / "release"
            custom_art_ok.mkdir(parents=True)
            shutil.copy2(hw_dll, custom_art_ok / "CustomNestedAsm.dll")
            (custom_art_ok / "CustomNestedAsm.deps.json").write_text(
                json.dumps({
                    "targets": {
                        ".NETCoreApp,Version=v10.0": {
                            "CustomNestedAsm/1.0.0": {"dependencies": {"CSConfig.Config": "1.0.0"}},
                            "CSConfig.Config/1.0.0": {},
                        }
                    }
                }),
                encoding="utf-8",
            )
            v12_ok: list[str] = []
            inspect_built_outputs(
                real_root,
                tmp_path / "custom_art_ok",
                [(csconfig_dir / "Hardware" / "Sub" / "NestedCustom.csproj", "CustomNestedAsm", True)],
                [],
                v12_ok,
            )
            assert not v12_ok, f"False violation on custom AssemblyName under proj.stem dir: {v12_ok}"

            custom_art_bad = tmp_path / "custom_art_bad" / "bin" / "NestedCustom" / "release"
            custom_art_bad.mkdir(parents=True)
            shutil.copy2(hw_dll, custom_art_bad / "CustomNestedAsm.dll")
            (custom_art_bad / "CustomNestedAsm.deps.json").write_text(
                json.dumps({
                    "targets": {
                        ".NETCoreApp,Version=v10.0": {
                            "CustomNestedAsm/1.0.0": {"dependencies": {"csconfig.codegen": "1.0.0"}},
                            "csconfig.codegen/1.0.0": {},
                        }
                    }
                }),
                encoding="utf-8",
            )
            v12_bad: list[str] = []
            inspect_built_outputs(
                real_root,
                tmp_path / "custom_art_bad",
                [(csconfig_dir / "Hardware" / "Sub" / "NestedCustom.csproj", "CustomNestedAsm", True)],
                [],
                v12_bad,
            )
            assert any("[RULE DEP-DIRECT]" in v and "csconfig.codegen" in v for v in v12_bad), f"Missed lowercase DEP-DIRECT on custom AssemblyName: {v12_bad}"

        # 13. NEW_A: cross-layer <Compile> checks + positive controls
        syn13 = tmp_path / "new_a"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn13 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn13 / "nuttx" / "tools" / "CSConfig" / "AuthorCompiler" / "CSConfig.AuthorCompiler.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<EmbeddedResource Include="../Config/Menu.cs" LogicalName="api/Menu.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn13 / "nuttx" / "tools" / "CSConfig" / "Config" / "CSConfig.Config.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../AuthorCompiler/BranchBinder.cs" Link="AuthorCompiler/BranchBinder.cs" />'
            '<Compile Include="../Codegen/CWriter.cs" />'
            '<Compile Include="../Hardware/CValues.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn13 / "nuttx" / "tools" / "CSConfig" / "Codegen" / "CSConfig.Codegen.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../Config/Solver.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn13 / "nuttx" / "tools" / "CSConfig" / "Hosts" / "NuttX" / "CSConfig.NuttX.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../Convert/SidecarSourceMap.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn13 / "modules" / "ICS" / "devices" / "w25qxx").mkdir(parents=True)
        (syn13 / "modules" / "ICS" / "devices" / "w25qxx" / "W25qxx.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<Compile Include="../../../../nuttx/tools/CSConfig/Codegen/CWriter.cs" />'
            '<Compile Include="../../../../nuttx/tools/CSConfig/Config/Solver.cs" />'
            '<Compile Include="../../../../nuttx/tools/CSConfig/Wpf/App.xaml.cs" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v13: list[str] = []
        check_source_tree(syn13, allow_wpf_tests_nuttx=False, violations=v13)
        assert not any("CSConfig.AuthorCompiler.csproj" in v for v in v13), f"False positive on AuthorCompiler EmbeddedResource: {v13}"
        assert not any("CSConfig.NuttX.csproj" in v for v in v13), f"False positive on NuttX Convert Compile: {v13}"
        assert not any("BranchBinder.cs" in v for v in v13), f"False positive on Config compiling BranchBinder.cs: {v13}"
        assert any("CSConfig.Config.csproj" in v and "CWriter.cs" in v for v in v13), f"Missed NEW_A Config->Codegen: {v13}"
        assert any("CSConfig.Config.csproj" in v and "CValues.cs" in v for v in v13), f"Missed NEW_A Config->Hardware: {v13}"
        assert any("CSConfig.Codegen.csproj" in v and "Solver.cs" in v for v in v13), f"Missed NEW_A Codegen->Config: {v13}"
        assert any("W25qxx.csproj" in v and "CWriter.cs" in v for v in v13), f"Missed NEW_A module->Codegen: {v13}"
        assert any("W25qxx.csproj" in v and "Solver.cs" in v for v in v13), f"Missed NEW_A module->Config: {v13}"
        assert any("W25qxx.csproj" in v and "App.xaml.cs" in v for v in v13), f"Missed NEW_A module->Wpf: {v13}"

        # 14. NEW_B: sub-csproj cross-layer ProjectReference checks + positive control
        syn14 = tmp_path / "new_b"
        for d in ("AuthorCompiler", "Config/Sub", "Hardware", "Codegen/Sub", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX/Sub"):
            (syn14 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn14 / "nuttx" / "tools" / "CSConfig" / "Codegen" / "CSConfig.Codegen.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../Config/Sub/SolverHelper.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn14 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../Hosts/NuttX/Sub/NuttXHelper.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn14 / "modules" / "ICS" / "devices" / "w25qxx").mkdir(parents=True)
        (syn14 / "modules" / "ICS" / "devices" / "w25qxx" / "W25qxx.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Codegen/Sub/CodegenHelper.csproj" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        (syn14 / "modules" / "ICS" / "devices" / "clean").mkdir(parents=True)
        (syn14 / "modules" / "ICS" / "devices" / "clean" / "CleanDevice.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<ProjectReference Include="../../../../nuttx/tools/CSConfig/Hosts/NuttX/CSConfig.NuttX.csproj" />'
            '<ProjectReference Include="$(CSConfigHardwareProject)" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v14: list[str] = []
        check_source_tree(syn14, allow_wpf_tests_nuttx=False, violations=v14)
        assert any("CSConfig.Codegen.csproj" in v and "SolverHelper.csproj" in v for v in v14), f"Missed NEW_B Codegen->Config subproj: {v14}"
        assert any("CSConfig.Hardware.csproj" in v and "NuttXHelper.csproj" in v for v in v14), f"Missed NEW_B Hardware->NuttX subproj: {v14}"
        assert any("W25qxx.csproj" in v and "CodegenHelper.csproj" in v for v in v14), f"Missed NEW_B module->Codegen subproj: {v14}"
        assert not any("CleanDevice.csproj" in v for v in v14), f"False positive on CleanDevice.csproj: {v14}"

        # 15. NEW_D: $(MSBuildProjectName) expansion in <AssemblyName>
        syn15 = tmp_path / "new_d"
        (syn15 / "Sub").mkdir(parents=True)
        p15a = syn15 / "Sub" / "ProjMacro.csproj"
        p15a.write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><AssemblyName>$(MSBuildProjectName)</AssemblyName></PropertyGroup></Project>', encoding="utf-8")
        p15b = syn15 / "Sub" / "ProjMacroExtra.csproj"
        p15b.write_text('<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><AssemblyName>$(MSBuildProjectName).Extra</AssemblyName></PropertyGroup></Project>', encoding="utf-8")
        assert parse_csproj_info(p15a).asm_name == "ProjMacro", "Failed $(MSBuildProjectName) expansion"
        assert parse_csproj_info(p15b).asm_name == "ProjMacroExtra.Extra", "Failed $(MSBuildProjectName).Extra expansion"
        if hw_dll.is_file():
            macro_art = tmp_path / "macro_art" / "bin" / "ProjMacro" / "release"
            macro_art.mkdir(parents=True)
            shutil.copy2(hw_dll, macro_art / "ProjMacro.dll")
            (macro_art / "ProjMacro.deps.json").write_text(
                json.dumps({
                    "targets": {
                        ".NETCoreApp,Version=v10.0": {
                            "ProjMacro/1.0.0": {"dependencies": {"CSConfig.Config": "1.0.0"}},
                            "CSConfig.Config/1.0.0": {},
                        }
                    }
                }),
                encoding="utf-8",
            )
            v15: list[str] = []
            inspect_built_outputs(
                real_root,
                tmp_path / "macro_art",
                [(csconfig_dir / "Hardware" / "Sub" / "ProjMacro.csproj", parse_csproj_info(p15a).asm_name, True)],
                [],
                v15,
            )
            assert not v15, f"False violation with $(MSBuildProjectName) AssemblyName: {v15}"

        # 16. NEW_E: AdditionalFiles, Analyzer, Page, Resource, ApplicationDefinition
        syn16 = tmp_path / "new_e"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn16 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        (syn16 / "nuttx" / "tools" / "CSConfig" / "Hardware" / "CSConfig.Hardware.csproj").write_text(
            '<Project Sdk="Microsoft.NET.Sdk"><ItemGroup>'
            '<AdditionalFiles Include="../../../DeviceTree/Extra.txt" />'
            '<Analyzer Include="../Codegen/Sub/GenAnalyzer.dll" />'
            '<Page Include="../Wpf/BadView.xaml" />'
            '<Resource Include="../Hosts/NuttX/Res.txt" />'
            '<ApplicationDefinition Include="../Wpf/App.xaml" />'
            '</ItemGroup></Project>',
            encoding="utf-8",
        )
        v16: list[str] = []
        check_source_tree(syn16, allow_wpf_tests_nuttx=False, violations=v16)
        assert any("Extra.txt" in v for v in v16), f"Missed NEW_E AdditionalFiles: {v16}"
        assert any("GenAnalyzer.dll" in v for v in v16), f"Missed NEW_E Analyzer: {v16}"
        assert any("BadView.xaml" in v for v in v16), f"Missed NEW_E Page: {v16}"
        assert any("Res.txt" in v for v in v16), f"Missed NEW_E Resource: {v16}"
        assert any("App.xaml" in v for v in v16), f"Missed NEW_E ApplicationDefinition: {v16}"

        # 17. Storage/block/SDMMC forbidden keyword scan in generic layers
        syn17 = tmp_path / "storage_kw"
        for d in ("AuthorCompiler", "Config", "Hardware", "Codegen", "Hosting", "Cli", "Wpf", "Wpf/Tests", "Hosts/NuttX"):
            (syn17 / "nuttx" / "tools" / "CSConfig" / d).mkdir(parents=True, exist_ok=True)
        for idx_kw, leaked_kw in enumerate(("os_mtd_dev", "os_block_open", "os_sdmmc_slot", "SdmmcBusWidth")):
            (syn17 / "nuttx" / "tools" / "CSConfig" / "Hardware" / f"BadLeak{idx_kw}.cs").write_text(
                f'namespace Bad; public static class C{idx_kw} {{ public const string S = "{leaked_kw}"; }}\n',
                encoding="utf-8",
            )
        v17: list[str] = []
        check_source_tree(syn17, allow_wpf_tests_nuttx=False, violations=v17)
        for expected_kw in ("os_mtd", "os_block", "os_sdmmc", "sdmmc"):
            assert any(f"'{expected_kw}'" in v for v in v17), f"Missed forbidden keyword '{expected_kw}': {v17}"

    print("check_architecture_boundaries.py --self-test PASSED (all negative and positive fixtures verified).")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Check CSConfig open-source architecture boundaries and keywords.")
    parser.add_argument("--root", type=Path, default=REPO_ROOT_DEFAULT, help="Repository root path.")
    parser.add_argument("--artifacts-dir", type=Path, default=None, help="Pre-built or reusable dotnet --artifacts-path directory.")
    parser.add_argument("--skip-build", action="store_true", help="Skip dotnet build (inspect source only, or reuse --artifacts-dir if provided).")
    parser.add_argument("--allow-wpf-tests-nuttx", action="store_true", help="Allow NuttX keywords inside Wpf/Tests/ (not recommended).")
    parser.add_argument("--self-test", action="store_true", help="Run built-in negative fixture self-tests and exit.")
    args = parser.parse_args()

    root = args.root.resolve()
    if not (root / "nuttx" / "tools" / "CSConfig").is_dir():
        print(f"Error: invalid repository root '{root}'", file=sys.stderr)
        return 2

    if args.self_test:
        return run_self_tests(root)

    violations: list[str] = []

    # 1. Hygiene pre-checks
    check_hygiene(root, violations)

    # 2. Source-tree & .csproj XML checks BEFORE building (so WPF *_wpftmp.csproj never interferes)
    core_projects, module_hosts = check_source_tree(root, args.allow_wpf_tests_nuttx, violations)

    # 3. Build + compiled binary / .deps.json checks
    temp_dir_obj: tempfile.TemporaryDirectory[str] | None = None
    try:
        artifacts_dir: Path | None = None
        if not args.skip_build:
            if args.artifacts_dir is not None:
                artifacts_dir = args.artifacts_dir.resolve()
                artifacts_dir.mkdir(parents=True, exist_ok=True)
            else:
                temp_dir_obj = tempfile.TemporaryDirectory(prefix="csconfig-boundary-")
                artifacts_dir = Path(temp_dir_obj.name)
            build_projects(root, artifacts_dir, violations)
            check_hygiene(root, violations)
        elif args.artifacts_dir is not None:
            artifacts_dir = args.artifacts_dir.resolve()

        if artifacts_dir is not None:
            inspect_built_outputs(root, artifacts_dir, core_projects, module_hosts, violations)
    finally:
        if temp_dir_obj is not None:
            temp_dir_obj.cleanup()

    if violations:
        for line in sorted(set(violations)):
            print(line)
        print(f"Architecture boundary check FAILED ({len(set(violations))} violation(s)).", file=sys.stderr)
        return 1

    print("Architecture boundary check PASSED (0 violations across hygiene, XML, .deps.json, PE AssemblyRef, source & binary streams).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
