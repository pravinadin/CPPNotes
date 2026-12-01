#!/usr/bin/env python3
"""Regenerate the prev/next navigation lines in every module note.

The reading order and short titles come from the module's README.md: every link of the form
[Title](NN-something.md) in the README, in order of first appearance. Navigation lines are
blockquotes starting with "> 📍" placed under the H1 and at the end of the note.

    python3 tools/update_nav.py [--check]
"""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
LINK = re.compile(r"\[([^\]]+)\]\((\d\d-[^)#/]+\.md)\)")
NAV = "> 📍"


def module_title(readme: str) -> str:
    h1 = next(l for l in readme.splitlines() if l.startswith("# "))
    return h1[2:].strip()


def main() -> int:
    check = "--check" in sys.argv
    stale = []
    for readme_path in sorted(ROOT.glob("modules/*/README.md")):
        mod = readme_path.parent
        readme = readme_path.read_text()
        order, seen = [], set()
        for title, f in LINK.findall(readme):
            if f not in seen and (mod / f).exists():
                seen.add(f)
                order.append((f, title.replace("`", "")))
        for i, (f, _) in enumerate(order):
            parts = [f"{NAV} [{module_title(readme)}](README.md)"]
            if i > 0:
                parts.append(f"← [{order[i-1][1]}]({order[i-1][0]})")
            if i + 1 < len(order):
                parts.append(f"[{order[i+1][1]}]({order[i+1][0]}) →")
            nav = " · ".join(parts)
            p = mod / f
            lines = [l for l in p.read_text().split("\n")]
            # strip old nav lines (and the separator before the footer nav)
            body = [l for l in lines if not l.startswith(NAV)]
            text = "\n".join(body).rstrip()
            if text.endswith("\n---"):
                text = text[: -len("\n---")].rstrip()
            h1_end = text.index("\n") if "\n" in text else len(text)
            head, rest = text[:h1_end], text[h1_end:].lstrip("\n")
            new = f"{head}\n\n{nav}\n\n{rest}\n\n---\n\n{nav}\n"
            if new != p.read_text():
                stale.append(p.relative_to(ROOT))
                if not check:
                    p.write_text(new)
        listed = {f for f, _ in order}
        for p in sorted(mod.glob("[0-9][0-9]-*.md")):
            if p.name not in listed:
                print(f"WARNING: {p.relative_to(ROOT)} is not linked from its README")
    for s in stale:
        print(("STALE " if check else "updated ") + str(s))
    return 1 if (check and stale) else 0


if __name__ == "__main__":
    sys.exit(main())
