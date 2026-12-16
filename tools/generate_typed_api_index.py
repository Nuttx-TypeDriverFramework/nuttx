#!/usr/bin/env python3
"""Generate API-INDEX.md directly from nuttx/include/nuttx/typed/**/*.h."""

from __future__ import annotations

import argparse
import pathlib
import re
import sys


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
INCLUDE_ROOT = REPO_ROOT / "nuttx" / "include" / "nuttx" / "typed"
DEFAULT_OUT = (
    REPO_ROOT
    / "nuttx"
    / "Documentation"
    / "design"
    / "typed-driver-framework"
    / "API-INDEX.md"
)

def extract_header_description(
    path: pathlib.Path,
    rel: str,
    types: list[str],
    macros: list[str],
    functions: list[str],
) -> str:
    raw = path.read_text(encoding="utf-8")
    lines = raw.splitlines()

    def parse_comment_at(start_idx: int) -> str | None:
        idx = start_idx
        while idx < len(lines) and not lines[idx].strip():
            idx += 1
        if idx >= len(lines):
            return None
        line = lines[idx].strip()
        if line.startswith("/*"):
            block: list[str] = []
            while idx < len(lines):
                part = lines[idx].strip()
                block.append(part)
                if "*/" in part:
                    break
                idx += 1
            joined = "\n".join(block)
            joined = re.sub(r"^/\*+\s*", "", joined)
            joined = re.sub(r"\s*\*+/$", "", joined)
            for bl in joined.splitlines():
                cleaned = re.sub(r"^\*+\s*", "", bl).strip()
                cleaned = re.sub(r"^@(?:brief|file)\s+", "", cleaned).strip()
                if cleaned and not cleaned.startswith(("-", "=", "*")):
                    return cleaned
        elif line.startswith("//"):
            cleaned = re.sub(r"^//+\s*", "", line).strip()
            cleaned = re.sub(r"^@(?:brief|file)\s+", "", cleaned).strip()
            if cleaned:
                return cleaned
        return None

    # 1. Leading file comment before include guard
    desc = parse_comment_at(0)
    if desc:
        return desc

    # 2. Comment immediately after the include guard (#ifndef ... / #define __INCLUDE_...)
    for i, ln in enumerate(lines[:6]):
        if re.match(r"^\s*#\s*define\s+__INCLUDE_[A-Z0-9_]+", ln):
            desc = parse_comment_at(i + 1)
            if desc:
                return desc
            break

    # 3. Deterministic fallback derived from header path and live exported symbols
    stem = path.stem
    highlights = [f"`{t}`" for t in types[:3]]
    if not highlights:
        highlights = [f"`{fn.split('(', 1)[0]}`" for fn in functions[:3]]
    if not highlights:
        highlights = [f"`{m}`" for m in macros[:3]]
    summary_suffix = f" ({', '.join(highlights)})" if highlights else ""

    if rel.startswith("backend/") and stem.endswith("_storage"):
        fam = stem.removesuffix("_storage").upper()
        if types:
            return (
                f"Runtime device layout definition `{types[0]}` "
                f"(restricted to generated `typed_firmware.c` and {fam} family runtime)."
            )
        return f"Runtime device layout definition for {fam} family runtime."
    if rel.startswith("backend/"):
        return f"Backend contract for {stem.replace('_', ' ')}{summary_suffix}."
    return f"Public typed {stem.replace('_', ' ')} API{summary_suffix}."


def strip_comments_and_continuations(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def parse_header(path: pathlib.Path) -> tuple[list[str], list[str], list[str]]:
    raw = path.read_text(encoding="utf-8")
    macros: list[str] = []
    types: list[str] = []
    functions: list[str] = []

    # 1. Public #define macros (excluding include guards and internal underscore helpers)
    macro_src = re.sub(r"\\\r?\n[ \t]*", " ", raw)
    for m in re.finditer(r"^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)(\([^)]*\))?", macro_src, flags=re.M):
        name = m.group(1)
        if name.startswith("__INCLUDE_") or name.startswith("_"):
            continue
        params = re.sub(r"\s+", " ", m.group(2)) if m.group(2) else ""
        sig = f"{name}{params}"
        if sig not in macros:
            macros.append(sig)

    clean = strip_comments_and_continuations(raw)
    lines = []
    it = iter(clean.splitlines())
    for line in it:
        stripped = line.lstrip()
        if stripped.startswith("#"):
            while line.rstrip().endswith("\\"):
                line = next(it, "")
            continue
        lines.append(line)
    body = "\n".join(lines)
    if re.search(r'extern\s+"C"\s*\{', body):
        body = re.sub(r'extern\s+"C"\s*\{', "", body, count=1)
        body = re.sub(r"\}\s*$", "", body, count=1)

    # Collapse top-level brace blocks while extracting typedef names and
    # terminating top-level function bodies (e.g. static inline) cleanly.
    out_top: list[str] = []
    depth = 0
    block_start = 0
    i = 0
    while i < len(body):
        ch = body[i]
        if ch in ('"', "'"):
            quote = ch
            i += 1
            while i < len(body):
                if body[i] == "\\":
                    i += 2
                    continue
                if body[i] == quote:
                    break
                i += 1
            i += 1
            continue
        if ch == "{":
            if depth == 0:
                prefix = body[block_start:i]
                tail_stmt = prefix.rsplit(";", 1)[-1].lstrip()
                is_func_body = prefix.rstrip().endswith(")") and not re.match(
                    r"^(?:typedef\b|(?:struct|union|enum)\b[^()]*\b(?:__attribute__|_Alignas)\b)",
                    tail_stmt,
                )
                out_top.append(prefix + ("{ ... };" if is_func_body else "{ ... }"))
            depth += 1
        elif ch == "}" and depth > 0:
            depth -= 1
            if depth == 0:
                block_start = i + 1
        i += 1
    if depth == 0:
        out_top.append(body[block_start:])
    collapsed = "".join(out_top)

    for stmt in collapsed.split(";"):
        s = " ".join(stmt.strip().split())
        if not s or s == "}":
            continue
        if s.startswith("typedef "):
            m_end = re.search(r"([A-Za-z_][A-Za-z0-9_]*)$", s)
            if m_end:
                tname = m_end.group(1)
                if not tname.startswith("_") and tname not in types:
                    types.append(tname)
            continue
        m_struct = re.match(r"^struct\s+([A-Za-z_][A-Za-z0-9_]*)\s*(\{\s*\.\.\.\s*\})?$", s)
        if m_struct:
            if m_struct.group(2):
                sname = f"struct {m_struct.group(1)}"
                if m_struct.group(1) not in types and sname not in types:
                    types.append(sname)
            continue
        if s.startswith("static inline "):
            m_inline = re.match(
                r"^static\s+inline\s+[A-Za-z0-9_*\s]+\b([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;]*)\)\s*\{\s*\.\.\.\s*\}$",
                s,
            )
            if m_inline:
                fname = m_inline.group(1)
                sig = f"{fname}({m_inline.group(2).strip()})"
                if not fname.startswith("_") and sig not in functions:
                    functions.append(sig)
            continue
        m_fn = re.match(r"^[A-Za-z0-9_*\s]+\b([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;]*)\)$", s)
        if m_fn:
            fname = m_fn.group(1)
            sig = f"{fname}({m_fn.group(2).strip()})"
            if not fname.startswith("_") and sig not in functions:
                functions.append(sig)

    return types, macros, functions


def render_markdown() -> str:
    headers = sorted(
        INCLUDE_ROOT.rglob("*.h"),
        key=lambda p: (
            1 if "backend" in p.parts else 0,
            1 if p.name.endswith("_storage.h") else 0,
            p.relative_to(INCLUDE_ROOT).as_posix(),
        ),
    )

    lines: list[str] = [
        "# Typed Driver Framework Public C API Index",
        "",
        "> Auto-generated from `nuttx/include/nuttx/typed/**/*.h` by `nuttx/tools/generate_typed_api_index.py`.",
        "> Do not hand-edit; regenerate via `python nuttx/tools/generate_typed_api_index.py`.",
        "",
        "## Header Summary",
        "",
        "| Include Path | Role |",
        "|---|---|",
    ]

    parsed: list[tuple[str, str, list[str], list[str], list[str]]] = []
    for hdr in headers:
        rel = hdr.relative_to(INCLUDE_ROOT).as_posix()
        types, macros, functions = parse_header(hdr)
        desc = extract_header_description(hdr, rel, types, macros, functions)
        parsed.append((rel, desc, types, macros, functions))

    for rel, desc, _types, _macros, _functions in parsed:
        lines.append(f"| `<nuttx/typed/{rel}>` | {desc} |")

    lines.append("")

    for rel, desc, types, macros, functions in parsed:
        lines.append(f"## `<nuttx/typed/{rel}>`")
        lines.append("")
        if desc:
            lines.append(desc)
            lines.append("")
        if types:
            lines.append("- **Types**: " + ", ".join(f"`{t}`" for t in types))
        if macros:
            lines.append("- **Macros**: " + ", ".join(f"`{m}`" for m in macros))
        if functions:
            lines.append("- **Functions**:")
            for fn in functions:
                lines.append(f"  - `{fn}`")
        if not (types or macros or functions):
            lines.append("- *(Declaration-only wrapper header)*")
        lines.append("")

    return "\n".join(lines).rstrip() + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUT)
    parser.add_argument("--check", action="store_true", help="Verify output matches on-disk API-INDEX.md")
    args = parser.parse_args()

    rendered = render_markdown()
    if args.check:
        if not args.output.exists():
            print(f"MISSING: {args.output}", file=sys.stderr)
            return 1
        actual = args.output.read_text(encoding="utf-8").replace("\r\n", "\n")
        if actual != rendered:
            print(f"OUT OF DATE: {args.output} differs from headers in {INCLUDE_ROOT}", file=sys.stderr)
            return 1
        print(f"OK: {args.output.relative_to(REPO_ROOT).as_posix()} is 100% synchronized with headers.")
        return 0

    args.output.write_text(rendered, encoding="utf-8", newline="\n")
    print(f"Generated {args.output.relative_to(REPO_ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
