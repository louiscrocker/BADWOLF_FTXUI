#!/usr/bin/env python3
"""
amalgamate.py — Generate dist/ftxui.hpp, a STB-style single-header for FTXUI BadWolf.

Usage:
  python3 tools/amalgamate.py           # regenerate dist/ftxui.hpp
  python3 tools/amalgamate.py --verify  # check all sources are included
  python3 tools/amalgamate.py --check   # fail if dist/ftxui.hpp is stale

Output structure:
  [Banner + license]
  [Usage instructions]
  #ifndef BADWOLF_FTXUI_HPP
  #define BADWOLF_FTXUI_HPP

  // DECLARATIONS SECTION
  // All headers from include/ftxui/ (screen, dom, component, and the
  // portable part of ui: see EXCLUDED_UI_MODULES)
  // All template implementations (already in headers)

  #ifdef BADWOLF_IMPLEMENTATION
  // IMPLEMENTATION SECTION
  // The matching .cpp files from src/ftxui/
  // Each wrapped with a comment // ── source: src/ftxui/xxx.cpp ──
  #endif // BADWOLF_IMPLEMENTATION

  #endif // BADWOLF_FTXUI_HPP

Mode A — Declarations only (default, include anywhere):
    #include "ftxui.hpp"   // Just class/function declarations + templates

Mode B — Full implementation (in exactly ONE .cpp file):
    #define BADWOLF_IMPLEMENTATION
    #include "ftxui.hpp"   // Declarations PLUS all .cpp implementations

What is in it: screen, dom, component, and every ui module that builds on
Linux, macOS and Windows with no dependency beyond the standard library.
What is not: the ui modules in EXCLUDED_UI_MODULES (POSIX sockets, dlopen,
popen, SQLite). Those are used through CMake.

Pasting ~130 .cpp files into one translation unit makes names collide that
are file-local in a normal build (helpers in anonymous namespaces, statics,
constants, classes private to a .cpp). The generator finds the names each
source defines at namespace scope and, where a file-local name is also
defined by another source, renames it in that source to <name>_<file>.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent
INCLUDE_DIR = REPO_ROOT / "include"
SRC_DIR = REPO_ROOT / "src"

# Headers in dependency order: screen → dom → component → ui (and util)
HEADER_ORDER = [
    "ftxui/util/autoreset.hpp",
    "ftxui/util/ref.hpp",
    "ftxui/util/warn_windows_macro.hpp",
    "ftxui/screen/box.hpp",
    "ftxui/screen/cell.hpp",
    "ftxui/screen/pixel.hpp",
    "ftxui/screen/color_info.hpp",
    "ftxui/screen/color.hpp",
    "ftxui/screen/image.hpp",
    "ftxui/screen/screen.hpp",
    "ftxui/screen/string.hpp",
    "ftxui/screen/surface.hpp",
    "ftxui/screen/terminal.hpp",
    "ftxui/screen/deprecated.hpp",
    "ftxui/dom/direction.hpp",
    "ftxui/dom/requirement.hpp",
    "ftxui/dom/selection.hpp",
    "ftxui/dom/node.hpp",
    "ftxui/dom/flexbox_config.hpp",
    "ftxui/dom/linear_gradient.hpp",
    "ftxui/dom/canvas.hpp",
    "ftxui/dom/table.hpp",
    "ftxui/dom/elements.hpp",
    "ftxui/dom/deprecated.hpp",
    "ftxui/component/animation.hpp",
    "ftxui/component/captured_mouse.hpp",
    "ftxui/component/event.hpp",
    "ftxui/component/mouse.hpp",
    "ftxui/component/task.hpp",
    "ftxui/component/receiver.hpp",
    "ftxui/component/component_base.hpp",
    "ftxui/component/component_options.hpp",
    "ftxui/component/component.hpp",
    "ftxui/component/loop.hpp",
    "ftxui/component/screen_interactive.hpp",
    "ftxui/component/app.hpp",
]

# ui modules left out of the single header. The first group is the list
# CMakeLists.txt builds on Linux and macOS only (POSIX sockets, dlopen, popen,
# process APIs); sql is out because it wants SQLite. Keep the first group in
# step with CMakeLists.txt. No module that stays in may include one of these:
# check_exclusions() fails the run if one does.
EXCLUDED_UI_MODULES = {
    "codegen", "collab", "distributed", "live_source", "llm_bridge",
    "multiplayer", "network_reactive", "nl_theme", "plugin", "process_panel",
    "video", "voice", "voice_theme", "wasm_bridge", "web_bridge",
    "sql",
}

UI_INCLUDE = re.compile(r'^[ \t]*#include\s+[<"]ftxui/ui/(\w+)\.hpp[">]', re.MULTILINE)


def is_excluded(rel_path: str) -> bool:
    m = re.fullmatch(r"ftxui/ui/(\w+)\.hpp", rel_path)
    return bool(m) and m.group(1) in EXCLUDED_UI_MODULES


# Collect remaining ui headers automatically (alphabetical, after the above)
def collect_ui_headers() -> List[str]:
    ui_dir = INCLUDE_DIR / "ftxui" / "ui"
    return sorted(f"ftxui/ui/{p.name}" for p in ui_dir.glob("*.hpp")
                  if p.stem not in EXCLUDED_UI_MODULES)


def check_exclusions() -> None:
    """Fail if a module that stays in includes one that is left out."""
    bad = []
    files = list((INCLUDE_DIR / "ftxui" / "ui").glob("*.hpp"))
    files += [p for p in (SRC_DIR / "ftxui" / "ui").glob("*.cpp")
              if "_test" not in p.name]
    for p in files:
        if p.stem in EXCLUDED_UI_MODULES:
            continue
        for dep in UI_INCLUDE.findall(p.read_text(encoding="utf-8")):
            if dep in EXCLUDED_UI_MODULES:
                bad.append(f"{p.relative_to(REPO_ROOT)} includes ui/{dep}.hpp")
    if bad:
        raise SystemExit("amalgamate: excluded module still needed:\n  "
                         + "\n  ".join(bad))


# Source files in link-order (screen → dom → component → ui)
def collect_sources() -> List[Path]:
    src_subdirs = ["screen", "dom", "component", "ui"]
    sources: List[Path] = []
    for subdir in src_subdirs:
        d = SRC_DIR / "ftxui" / subdir
        if not d.exists():
            continue
        # Sort for determinism; skip tests and fuzzers
        for p in sorted(d.glob("*.cpp")):
            name = p.name
            if "_test" in name or "_fuzzer" in name:
                continue
            if subdir == "ui" and p.stem in EXCLUDED_UI_MODULES:
                continue
            sources.append(p)
    return sources


def strip_pragma_once(content: str) -> str:
    """Remove #pragma once directives."""
    return re.sub(r"^\s*#pragma\s+once\s*\n", "", content, flags=re.MULTILINE)


def strip_include_guards(content: str) -> str:
    """
    Remove traditional include guards of the form:
        #ifndef FTXUI_...
        #define FTXUI_...
        ...
        #endif  // FTXUI_...
    We only strip the outer guard, not nested #ifdef usage.
    """
    # Match opening guard: #ifndef FOO / #define FOO at the top of the file
    guard_open = re.compile(
        r"^\s*#ifndef\s+(FTXUI_\w+)\s*\n\s*#define\s+\1\s*\n", re.MULTILINE
    )
    m = guard_open.search(content)
    if not m:
        return content
    guard_name = m.group(1)
    content = content[: m.start()] + content[m.end() :]
    # Remove the matching closing #endif: the last non-blank line of the file,
    # whatever its comment style. This used to match only an #endif followed
    # by a // comment; FTXUI's headers close with /* ... */, so the real guard
    # stayed and the last *inner* #endif was removed instead, leaving the
    # amalgamated header with unbalanced conditionals.
    body = content.rstrip()
    last_line_start = body.rfind("\n") + 1
    if re.match(r"\s*#endif\b", body[last_line_start:]):
        content = body[:last_line_start].rstrip() + "\n"
    else:
        raise SystemExit(
            f"amalgamate: {guard_name} has no closing #endif as its last line"
        )
    return content


def expand_includes(content: str, included: Set[str]) -> str:
    """
    Replace each #include of an ftxui header the way the preprocessor would:
    - the first time, with the header's own text, in place (so a header that
      includes another at its end, as dom/elements.hpp does with
      take_any_args.hpp, still gets it at its end);
    - after that, with a comment;
    - for a module left out of the single header, with a comment saying so.
    System includes (anything not ftxui/...) are left alone.
    """
    def replacer(m: re.Match) -> str:
        path = m.group(1)
        if is_excluded(path):
            return f"// [not in the single header] #include \"{path}\""
        if path in included:
            return f"// [amalgamated] #include \"{path}\""
        text = header_text(path, included)
        if text is None:
            return m.group(0)
        return f"// [amalgamated] #include \"{path}\"\n{text}"

    return LOCAL_INCLUDE.sub(replacer, content)


# Quoted or angle-bracketed: some FTXUI headers include their siblings as
# <ftxui/...>, and a pattern that only knew quotes left those behind.
# Only at the start of a line: an #include inside a comment is an example.
LOCAL_INCLUDE = re.compile(r'^[ \t]*#include\s+[<"](ftxui/[^">]+)[">]', re.MULTILINE)


def find_header(rel_path: str) -> Optional[Path]:
    """A public header under include/, or a private one under src/."""
    for base in (INCLUDE_DIR, SRC_DIR):
        candidate = base / rel_path
        if candidate.exists():
            return candidate
    return None


def header_text(rel_path: str, included: Set[str]) -> Optional[str]:
    """rel_path with its guard removed and its ftxui includes expanded."""
    abs_path = find_header(rel_path)
    if abs_path is None:
        print(f"  [warn] header not found: {rel_path}", file=sys.stderr)
        return None
    included.add(rel_path)  # before expanding: this is the include guard
    content = abs_path.read_text(encoding="utf-8")
    content = strip_pragma_once(content)
    content = strip_include_guards(content)
    content = expand_includes(content, included)
    return (f"\n// ---- {rel_path} ----\n{content}"
            f"// ---- end of {rel_path} ----\n")


def emit_header(rel_path: str, included: Set[str], sections: List[str]) -> None:
    if rel_path in included or is_excluded(rel_path):
        return
    text = header_text(rel_path, included)
    if text is not None:
        sections.append(text)


# ── File-local name collisions ───────────────────────────────────────────────

# A string, character literal or comment (left alone), or an identifier.
TOKEN = re.compile(
    r'R"(\w*)\((?:.|\n)*?\)\1"'
    r'|"(?:\\.|[^"\\\n])*"'
    r"|'(?:\\.|[^'\\\n])*'"
    r"|//[^\n]*"
    r"|/\*(?:.|\n)*?\*/"
    r"|[A-Za-z_]\w*"
)
PREPROCESSOR = re.compile(r"^[ \t]*#(?:[^\n\\]|\\.|\\\n)*", re.MULTILINE)
NAMESPACE_HEAD = re.compile(r"(?:inline\s+)?namespace(?:\s+([\w:]+))?\s*$")
TYPE_HEAD = re.compile(
    r"(?:\w+\s+)*?(?:class|struct|union|enum(?:\s+(?:class|struct))?)\s+"
    r"([\w:]*\w)\s*(?:final\s*)?(?::.*)?$", re.DOTALL)


FORWARD_DECL = re.compile(r"^\s*(?:class|struct)\s+(\w+)\s*;", re.MULTILINE)


def blank(text: str) -> str:
    return re.sub(r"[^\n]", " ", text)


def is_identifier(token: str) -> bool:
    return (token[0].isalpha() or token[0] == "_") and not token.startswith('R"')


def mask(content: str) -> str:
    """content with literals, comments and directives blanked, same length."""
    content = TOKEN.sub(
        lambda m: m.group(0) if is_identifier(m.group(0)) else blank(m.group(0)),
        content)
    return PREPROCESSOR.sub(lambda m: blank(m.group(0)), content)


def strip_template(head: str) -> str:
    while head.startswith("template"):
        i = head.find("<")
        if i < 0:
            break
        depth = 0
        for j in range(i, len(head)):
            if head[j] == "<":
                depth += 1
            elif head[j] == ">":
                depth -= 1
                if depth == 0:
                    head = head[j + 1:].lstrip()
                    break
        else:
            break
    return head


def declared_name(head: str, opens_brace: bool,
                  in_anon: bool) -> Optional[Tuple[str, bool]]:
    """(name, is_file_local) for one namespace-scope declaration, or None."""
    head = strip_template(head.strip())
    if not head or "operator" in head or head.startswith(
            ("using namespace", "extern", "friend")):
        return None
    m = re.match(r"using\s+(\w+)\s*=", head)
    if m:
        return m.group(1), True
    if head.startswith("using"):
        return None
    if head.startswith("typedef"):
        m = re.search(r"(\w+)\s*$", head)
        return (m.group(1), True) if m else None
    m = TYPE_HEAD.fullmatch(head)
    if m:
        # A definition is private to its .cpp. A forward declaration is not
        # a definition at all, and Outer::Inner is declared in a header.
        if not opens_brace or ":" in m.group(1):
            return None
        return m.group(1), True
    cut = len(head)
    for ch in "(=":
        i = head.find(ch)
        if 0 <= i < cut:
            cut = i
    is_function = cut < len(head) and head[cut] == "("
    prefix = re.sub(r"(\s*\[[^\]]*\])+\s*$", "", head[:cut].rstrip())
    m = re.search(r"([\w:~]+)\s*$", prefix)
    if not m or ":" in m.group(1) or "~" in m.group(1):
        return None  # a member or a qualified name, declared elsewhere
    name = m.group(1)
    words = set(re.findall(r"\w+", prefix[:m.start()]))
    if not words:
        return None  # a macro invocation or an expression, not a declaration
    local = in_anon or "static" in words or (
        not is_function and bool(words & {"const", "constexpr"}))
    return name, local


def namespace_scope_names(content: str) -> Dict[str, bool]:
    """Names a source defines at namespace scope: {name: is_file_local}."""
    text = mask(content)
    names: Dict[str, bool] = {}
    stack: List[bool] = []  # one entry per open namespace: is it anonymous?
    start = 0
    i = 0
    n = len(text)

    def record(head: str, opens_brace: bool) -> None:
        found = declared_name(head, opens_brace, any(stack))
        if found:
            names[found[0]] = names.get(found[0], False) or found[1]

    def skip_group(i: int, opener: str, closer: str) -> int:
        depth = 0
        while i < n:
            depth += text[i] == opener
            depth -= text[i] == closer
            i += 1
            if depth == 0:
                break
        return i

    while i < n:
        c = text[i]
        if c == "(":
            i = skip_group(i, "(", ")")
            continue
        if c == ";":
            record(text[start:i], False)
            start = i + 1
        elif c == "{":
            head = text[start:i].strip()
            m = NAMESPACE_HEAD.fullmatch(head)
            if m:
                stack.append(m.group(1) is None)
                start = i + 1
            else:
                record(head, True)
                i = skip_group(i, "{", "}")  # the body or the initializer
                while i < n and text[i].isspace():
                    i += 1
                if i < n and text[i] == ";":
                    i += 1
                start = i
                continue
        elif c == "}":
            if stack:
                stack.pop()
            start = i + 1
        i += 1
    return names


# Names the scanner would rename but must not be.
NEVER_RENAME: Set[str] = set()


def plan_renames(sources: List[Path],
                 headers: List[Path]) -> Dict[Path, Dict[str, str]]:
    """{source: {name: new_name}} for the file-local names of each source
    that another source, or any header in the amalgamation, also declares.

    The headers count because a source that never included, say,
    ui/rich_text.hpp is free to have its own Span; here it follows it.
    """
    per_file = {src: namespace_scope_names(src.read_text(encoding="utf-8"))
                for src in sources}
    count: Dict[str, int] = {}
    for names in per_file.values():
        for name in names:
            count[name] = count.get(name, 0) + 1
    for header in headers:
        text = header.read_text(encoding="utf-8")
        # Forward declarations too: `class Focus;` in a header and a private
        # `class Focus {...}` in a source are two different classes here.
        names = set(namespace_scope_names(text)) | set(FORWARD_DECL.findall(text))
        for name in names:
            count[name] = count.get(name, 0) + 1
    plan = {}
    for src, names in per_file.items():
        suffix = re.sub(r"\W", "_", src.stem)
        renames = {name: f"{name}_{suffix}" for name, local in names.items()
                   if local and count[name] > 1 and name not in NEVER_RENAME}
        if renames:
            plan[src] = renames
    return plan


def apply_renames(content: str, renames: Dict[str, str]) -> str:
    def replace(m: re.Match) -> str:
        token = m.group(0)
        if token not in renames:
            return token
        if content[:m.start()].rstrip().endswith((".", "->")):
            return token  # a member of something else with the same name
        return renames[token]
    return TOKEN.sub(replace, content)


BANNER = """\
// =============================================================================
// FTXUI BadWolf — Single-Header Distribution
// Generated by tools/amalgamate.py
//
// ┌─────────────────────────────────────────────────────────────────────────┐
// │  Mode A — Declarations only (include in as many files as you like):    │
// │      #include "ftxui.hpp"                                               │
// │                                                                         │
// │  Mode B — Full implementation (in EXACTLY ONE .cpp file):              │
// │      #define BADWOLF_IMPLEMENTATION                                     │
// │      #include "ftxui.hpp"                                               │
// └─────────────────────────────────────────────────────────────────────────┘
//
// Compile (zero cmake, zero linking):
//   g++ -std=c++20 -pthread myapp.cpp -o myapp
//   cl /std:c++20 /EHsc /utf-8 /bigobj myapp.cpp
//
// Contains: screen, dom, component, and the portable ftxui::ui modules.
// Not in here (use CMake): sql, collab, distributed, live_source, llm_bridge,
// multiplayer, network_reactive, plugin, process_panel, video, voice,
// voice_theme, nl_theme, codegen, wasm_bridge, web_bridge.
//
// FTXUI BadWolf — Functional Terminal (X) User Interface
// https://github.com/louiscrocker/BADWOLF_FTXUI
// Built on FTXUI by Arthur Sonzogni: https://github.com/ArthurSonzogni/FTXUI
//
// Copyright 2019 Arthur Sonzogni. All rights reserved.
// Copyright 2026 Lou Crocker / BADWOLF Software LLC. All rights reserved.
// License: MIT
// =============================================================================
"""

IMPL_BANNER = """\

// =============================================================================
// ██╗███╗   ███╗██████╗ ██╗     ███████╗███╗   ███╗███████╗███╗   ██╗████████╗
// ██║████╗ ████║██╔══██╗██║     ██╔════╝████╗ ████║██╔════╝████╗  ██║╚══██╔══╝
// ██║██╔████╔██║██████╔╝██║     █████╗  ██╔████╔██║█████╗  ██╔██╗ ██║   ██║
// ██║██║╚██╔╝██║██╔═══╝ ██║     ██╔══╝  ██║╚██╔╝██║██╔══╝  ██║╚██╗██║   ██║
// ██║██║ ╚═╝ ██║██║     ███████╗███████╗██║ ╚═╝ ██║███████╗██║ ╚████║   ██║
// ╚═╝╚═╝     ╚═╝╚═╝     ╚══════╝╚══════╝╚═╝     ╚═╝╚══════╝╚═╝  ╚═══╝   ╚═╝
//
// Implementation Section — only compiled when BADWOLF_IMPLEMENTATION is defined.
// Place `#define BADWOLF_IMPLEMENTATION` before this include in exactly one
// translation unit of your project.
// =============================================================================
#ifdef BADWOLF_IMPLEMENTATION

#if defined(_WIN32)
// What CMake passes on the command line for a normal build: the Windows
// sources need the wide-character API, and no min/max macros. If your file
// includes <windows.h> itself, do it after this header or define these first.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
"""

# <windows.h> defines these as macros (DrawText -> DrawTextW and so on).
# In a normal build only the few sources that include it see them; here
# every source after the first one would, and ftxui::Canvas::DrawText would
# be declared under one name and defined under another. Undefined again
# after each source that includes <windows.h>.
WINDOWS_MACROS = ["DrawText", "RGB"]

WINDOWS_UNDEF = "\n#if defined(_WIN32)\n" + "".join(
    f"#undef {name}\n" for name in WINDOWS_MACROS) + "#endif\n"

IMPL_FOOTER = """\
#endif  // BADWOLF_IMPLEMENTATION
"""


def amalgamate(output_path: Path, check: bool = False) -> None:
    check_exclusions()
    included: Set[str] = set()
    sections: List[str] = []

    all_headers: List[str] = HEADER_ORDER + collect_ui_headers()
    # De-duplicate while preserving order
    seen_headers: Set[str] = set()
    deduped: List[str] = []
    for h in all_headers:
        if h not in seen_headers:
            seen_headers.add(h)
            deduped.append(h)
    all_headers = deduped

    # ── Public headers ────────────────────────────────────────────────────────
    # Each header goes in once, where it is first included, the way the
    # preprocessor would do it. The list above only fixes where to start.
    for rel_path in all_headers:
        emit_header(rel_path, included, sections)

    # Also include the top-level ui.hpp if it exists
    top_ui = INCLUDE_DIR / "ftxui" / "ui.hpp"
    if top_ui.exists():
        content = top_ui.read_text(encoding="utf-8")
        content = strip_pragma_once(content)
        content = expand_includes(content, included)
        sections.append("\n// ---- ftxui/ui.hpp ----\n")
        sections.append(content)

    # ── Implementation section ─────────────────────────────────────────────
    sections.append(IMPL_BANNER)

    sources = collect_sources()
    # The private headers under src/ (string_internal.hpp, node_decorator.hpp
    # and the like) go in first, so the rename plan sees every header in the
    # output.
    for src in sources:
        for dep in LOCAL_INCLUDE.findall(src.read_text(encoding="utf-8")):
            emit_header(dep, included, sections)
    renames = plan_renames(sources, [find_header(h) for h in sorted(included)])
    for src in sources:
        rel = src.relative_to(REPO_ROOT).as_posix()
        content = src.read_text(encoding="utf-8")
        if src in renames:
            content = apply_renames(content, renames[src])
        content = expand_includes(content, included)
        sections.append(f"\n// ── source: {rel} ──\n")
        sections.append(content)
        if "<windows.h>" in content:
            sections.append(WINDOWS_UNDEF)

    sections.append(IMPL_FOOTER)

    text = (BANNER + "#ifndef BADWOLF_FTXUI_HPP\n#define BADWOLF_FTXUI_HPP\n\n"
            + "".join(sections) + "\n#endif  // BADWOLF_FTXUI_HPP\n")

    if check:
        # Universal newlines on both sides: a Windows checkout has CRLF.
        current = (output_path.read_text(encoding="utf-8")
                   if output_path.exists() else "")
        if current != text:
            raise SystemExit(f"[check] {output_path} is out of date: "
                             "run python3 tools/amalgamate.py")
        print(f"[check] {output_path} is up to date.")
        return

    # ── Write output ──────────────────────────────────────────────────────────
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(text, encoding="utf-8", newline="\n")

    size_kb = output_path.stat().st_size // 1024
    lines = sum(1 for _ in output_path.open(encoding="utf-8"))
    renamed = sum(len(r) for r in renames.values())
    print(f"Wrote {output_path}  ({lines} lines, {size_kb} KB; "
          f"{len(sources)} sources, {renamed} file-local names renamed)")


def verify(output_path: Path) -> None:
    """Check that every source file is referenced in the amalgamated header."""
    if not output_path.exists():
        print(f"[verify] Output not found: {output_path} — run without --verify first.")
        sys.exit(1)

    content = output_path.read_text(encoding="utf-8")
    sources = collect_sources()
    missing = []
    for src in sources:
        rel = src.relative_to(REPO_ROOT).as_posix()
        if f"// ── source: {rel} ──" not in content:
            missing.append(rel)

    if missing:
        print(f"[verify] {len(missing)} source(s) missing from {output_path}:")
        for m in missing:
            print(f"  - {m}")
        sys.exit(1)
    else:
        print(f"[verify] All {len(sources)} sources present in {output_path}.")


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate FTXUI BadWolf single-header amalgamation.")
    parser.add_argument(
        "--output", default="dist/ftxui.hpp",
        help="Output path for the amalgamated header (default: dist/ftxui.hpp)"
    )
    parser.add_argument(
        "--repo-root", default=None,
        help="Repository root (default: parent of this script's directory)"
    )
    parser.add_argument(
        "--verify", action="store_true",
        help="Verify that all sources are included in the existing output file"
    )
    parser.add_argument(
        "--check", action="store_true",
        help="Fail if the existing output file is not what would be generated"
    )
    args = parser.parse_args()

    global REPO_ROOT, INCLUDE_DIR, SRC_DIR
    if args.repo_root:
        REPO_ROOT = Path(args.repo_root).resolve()
        INCLUDE_DIR = REPO_ROOT / "include"
        SRC_DIR = REPO_ROOT / "src"

    output = Path(args.output)
    if not output.is_absolute():
        output = REPO_ROOT / output

    if args.verify:
        verify(output)
    else:
        amalgamate(output, check=args.check)


if __name__ == "__main__":
    main()
