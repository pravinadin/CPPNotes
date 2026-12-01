#!/usr/bin/env python3
"""Inline tested source files into markdown notes.

A note marks a snippet like this:

    <!-- snippet: ../../exercises/10-concurrency/locks.cpp -->
    <!-- /snippet -->

This script replaces everything between the two markers with a fenced code block
holding the file's current contents, so the notes always show code that CI compiles and runs.

    python3 tools/sync_snippets.py          # rewrite notes in place
    python3 tools/sync_snippets.py --check  # exit 1 if any note is stale (used in CI)
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAT = re.compile(r"(<!-- snippet: (?P<src>[^ ]+) -->\n)(?P<body>.*?)(<!-- /snippet -->)", re.S)


def render(md: pathlib.Path, text: str) -> str:
    def sub(m):
        src = (md.parent / m.group("src")).resolve()
        code = src.read_text().rstrip("\n")
        lang = "cpp" if src.suffix in {".cpp", ".hpp", ".h", ".cc"} else ""
        rel = src.relative_to(ROOT)
        return f"{m.group(1)}*Source: [`{rel}`]({m.group('src')}). Built and run by CI.*\n\n```{lang}\n{code}\n```\n{m.group(4)}"
    return PAT.sub(sub, text)


def main() -> int:
    check = "--check" in sys.argv
    stale = []
    for md in sorted(ROOT.glob("modules/**/*.md")):
        old = md.read_text()
        new = render(md, old)
        if new != old:
            stale.append(md.relative_to(ROOT))
            if not check:
                md.write_text(new)
    for s in stale:
        print(("STALE " if check else "synced ") + str(s))
    return 1 if (check and stale) else 0


if __name__ == "__main__":
    sys.exit(main())
