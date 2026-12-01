#!/usr/bin/env python3
"""Check every relative markdown link (and #anchor) in the repo. External URLs are not fetched.

    python3 tools/check_links.py
"""
import pathlib, re, sys, unicodedata

ROOT = pathlib.Path(__file__).resolve().parent.parent
LINK = re.compile(r"(?<!!)\[[^\]]*\]\(([^)\s]+)\)")
FENCE = re.compile(r"^\s*(```|~~~)")


def slug(heading: str) -> str:
    """GitHub-style heading anchor."""
    s = heading.strip().lower()
    s = re.sub(r"<[^>]+>", "", s)
    s = "".join(c for c in s if c in " -_" or unicodedata.category(c)[0] in "LN")
    return s.replace(" ", "-")


def anchors(md: pathlib.Path) -> set:
    out, counts, fence = set(), {}, False
    for line in md.read_text().splitlines():
        if FENCE.match(line):
            fence = not fence
            continue
        if fence:
            continue
        m = re.match(r"^(#{1,6})\s+(.*)$", line)
        if m:
            base = slug(m.group(2))
            n = counts.get(base, 0)
            out.add(base if n == 0 else f"{base}-{n}")
            counts[base] = n + 1
    return out


def main() -> int:
    bad, cache = 0, {}
    for md in sorted(ROOT.rglob("*.md")):
        if ".git" in md.parts or "build" in md.parts:
            continue
        fence = False
        for no, line in enumerate(md.read_text().splitlines(), 1):
            if FENCE.match(line):
                fence = not fence
                continue
            if fence:
                continue
            line = re.sub(r"`[^`]*`", "", line)       # ignore inline code
            for target in LINK.findall(line):
                if re.match(r"^[a-z]+:", target):     # http:, https:, mailto:, computer:
                    continue
                path, _, frag = target.partition("#")
                dest = (md.parent / path).resolve() if path else md
                if not dest.exists():
                    print(f"{md.relative_to(ROOT)}:{no}: missing file -> {target}")
                    bad += 1
                    continue
                if frag and dest.suffix == ".md":
                    a = cache.setdefault(dest, anchors(dest))
                    if frag not in a:
                        print(f"{md.relative_to(ROOT)}:{no}: missing anchor -> {target}")
                        bad += 1
    print(f"{bad} broken link(s)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
