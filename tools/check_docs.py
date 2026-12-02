#!/usr/bin/env python3
"""Checks the guideline documents against the repository.

  python3 tools/check_docs.py           check; exit 1 on any problem
  python3 tools/check_docs.py --write   regenerate AGENTS.md and snippets

Checks:
  index     AGENTS.md lists every rule of guidelines/*.md, in order, with
            links that match the headings
  ids       rule IDs are unique, numbered without gaps within each file, and
            every ID mentioned anywhere exists
  links     relative links and #anchors resolve
  snippets  a code block preceded by <!-- snippet: path#tag --> is identical
            to the text between the "// [tag]" markers in path
  format    every C++ code block that isn't a snippet is formatted with
            config/.clang-format (snippets are checked in their source files;
            skipped if clang-format isn't installed)
"""

import argparse
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
GUIDELINES = ROOT / "guidelines"

# Order of the sections in AGENTS.md and the README.
ORDER = [
    "build", "memory", "errors", "types", "compile-time", "templates",
    "classes", "lifetime", "hardware", "c-interop", "concurrency", "patterns",
    "testing", "style",
]

AGENTS_HEADER = """\
# C++ rules for resource-constrained embedded systems

Apply these rules to all C++ code. Each rule links to its rationale and
examples; open the linked section when a rule applies to the change and the
one-line statement isn't enough. Refer to rules by ID in reviews and commit
messages.

Defaults: C++23, GCC 13+ or Clang 19+, CMake, no heap, no exceptions,
no RTTI, ETL for fixed-capacity containers and delegates.
"""

RULE_HEADING = re.compile(r"^### ([A-Z]+-\d\d) (.+)$", re.M)
RULE_ID = re.compile(r"\b(BLD|MEM|ERR|TYP|CT|TPL|CLS|LIF|HW|CI|CON|PAT|TST|STY)-\d\d\b")
FENCE = re.compile(r"^```[^\n]*\n.*?^```$", re.M | re.S)
SNIPPET = re.compile(
    r"^<!-- snippet: (?P<path>[^#\s]+)#(?P<tag>[\w-]+) -->\n"
    r"(?P<fence>```cpp\n(?P<body>.*?)^```$)",
    re.M | re.S)


def slug(heading):
    """GitHub's anchor for a heading."""
    text = heading.strip().lower()
    text = re.sub(r"[^\w\- ]", "", text)
    return text.replace(" ", "-")


def markdown_files():
    return sorted(p for p in ROOT.rglob("*.md")
                  if not {".git", "build"} & set(p.relative_to(ROOT).parts))


def rules():
    """(file stem, id, statement) for every rule, in ORDER."""
    stems = {p.stem for p in GUIDELINES.glob("*.md")}
    if stems != set(ORDER):
        raise SystemExit(f"guidelines/ and ORDER differ: {sorted(stems ^ set(ORDER))}")
    for stem in ORDER:
        text = FENCE.sub("", (GUIDELINES / f"{stem}.md").read_text())
        for m in RULE_HEADING.finditer(text):
            yield stem, m.group(1), m.group(2)


def agents_text():
    out = [AGENTS_HEADER]
    for stem in ORDER:
        text = (GUIDELINES / f"{stem}.md").read_text()
        title = re.search(r"^# (.+)$", text, re.M).group(1)
        out.append(f"## {title}\n")
        for rule_stem, rid, statement in rules():
            if rule_stem == stem:
                anchor = slug(f"{rid} {statement}")
                out.append(f"- [{rid}](guidelines/{stem}.md#{anchor}) {statement}")
        out.append("")
    return "\n".join(out).rstrip() + "\n"


def check_index(write, errors):
    expected = agents_text()
    path = ROOT / "AGENTS.md"
    if path.read_text() != expected:
        if write:
            path.write_text(expected)
        else:
            errors.append("AGENTS.md is out of date; run tools/check_docs.py --write")


def check_ids(errors):
    seen = {}
    by_prefix = {}
    for stem, rid, _ in rules():
        if rid in seen:
            errors.append(f"{rid} defined in {seen[rid]} and {stem}.md")
        seen[rid] = f"{stem}.md"
        prefix, number = rid.split("-")
        by_prefix.setdefault(prefix, []).append(int(number))
    for prefix, numbers in by_prefix.items():
        if numbers != list(range(1, len(numbers) + 1)):
            errors.append(f"{prefix} rules are not numbered 1..{len(numbers)}: {numbers}")
    for md in markdown_files():
        for m in RULE_ID.finditer(md.read_text()):
            if m.group(0) not in seen:
                errors.append(f"{md.relative_to(ROOT)}: unknown rule {m.group(0)}")
    for path in ROOT.glob("**/*"):
        if path.suffix in {".cpp", ".hpp", ".h", ".c", ".cmake", ".txt"} and \
                not {".git", "build"} & set(path.relative_to(ROOT).parts):
            for m in RULE_ID.finditer(path.read_text(errors="replace")):
                if m.group(0) not in seen:
                    errors.append(f"{path.relative_to(ROOT)}: unknown rule {m.group(0)}")


def check_links(errors):
    anchors = {}
    for md in markdown_files():
        text = FENCE.sub("", md.read_text())
        anchors[md] = {slug(m.group(1)) for m in re.finditer(r"^#+ (.+)$", text, re.M)}
    for md in anchors:
        text = FENCE.sub("", md.read_text())
        for m in re.finditer(r"\]\(([^)\s]+)\)", text):
            link = m.group(1)
            if re.match(r"[a-z]+:", link):
                continue
            path, _, fragment = link.partition("#")
            target = (md.parent / path).resolve() if path else md
            where = md.relative_to(ROOT)
            if not target.exists():
                errors.append(f"{where}: missing file {link}")
            elif fragment and target in anchors and fragment not in anchors[target]:
                errors.append(f"{where}: missing anchor {link}")


def source_snippet(path, tag):
    """The lines between the two "// [tag]" markers, dedented."""
    text = (ROOT / path).read_text()
    marker = re.compile(rf"^[ \t]*// \[{re.escape(tag)}\][ \t]*$", re.M)
    found = list(marker.finditer(text))
    if len(found) != 2:
        raise ValueError(f"{path}: expected two '// [{tag}]' markers, found {len(found)}")
    lines = text[found[0].end() + 1:found[1].start()].rstrip("\n").split("\n")
    indent = min((len(l) - len(l.lstrip()) for l in lines if l.strip()), default=0)
    return "\n".join(l[indent:] for l in lines) + "\n"


def check_snippets(write, errors):
    used = set()
    for md in markdown_files():
        text = md.read_text()

        def replace(m):
            key = (m.group("path"), m.group("tag"))
            used.add(key)
            try:
                body = source_snippet(*key)
            except (OSError, ValueError) as e:
                errors.append(f"{md.relative_to(ROOT)}: {e}")
                return m.group(0)
            if body != m.group("body"):
                if not write:
                    errors.append(f"{md.relative_to(ROOT)}: snippet {key[0]}#{key[1]} "
                                  "differs from the source; run --write")
                start = m.start("body") - m.start()
                end = m.end("body") - m.start()
                return m.group(0)[:start] + body + m.group(0)[end:]
            return m.group(0)

        new = SNIPPET.sub(replace, text)
        if write and new != text:
            md.write_text(new)
    return used


def check_format(errors):
    clang_format = shutil.which("clang-format-19") or shutil.which("clang-format")
    if not clang_format:
        print("format: clang-format not found, skipped")
        return
    style = f"--style=file:{ROOT / 'config' / '.clang-format'}"
    for md in markdown_files():
        if md.parent != GUIDELINES:
            continue
        text = md.read_text()
        for m in re.finditer(r"^```cpp\n(.*?)^```$", text, re.M | re.S):
            block = m.group(1)
            if text[:m.start()].endswith(" -->\n"):
                continue  # a snippet: formatted in its source file
            result = subprocess.run([clang_format, style, "--assume-filename=x.cpp"],
                                    input=block, capture_output=True, text=True, check=True)
            if result.stdout != block:
                line = text[:m.start()].count("\n") + 1
                errors.append(f"{md.relative_to(ROOT)}:{line}: code block isn't "
                              "formatted with config/.clang-format")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--write", action="store_true",
                        help="regenerate AGENTS.md and snippets instead of failing")
    args = parser.parse_args()

    errors = []
    check_snippets(args.write, errors)
    check_index(args.write, errors)
    check_ids(errors)
    check_links(errors)
    check_format(errors)
    for e in errors:
        print(e)
    count = sum(1 for _ in rules())
    print(f"{count} rules, {len(errors)} problems")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
