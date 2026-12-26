#!/usr/bin/env python3
"""Check that the documentation points at things that exist.

Three ways a page goes stale without anybody noticing: a link to a file that has
moved, a link to a heading that was reworded, and a file named in the text that is
no longer there. This looks at every Markdown file in the repository for all three.

    python3 scripts/checks/check_links.py
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[2]

# Published copies of pages that are checked where they are written.
COPIES = "webapp/public/docs/"
# A changelog and dated plans describe the repository as it was.
HISTORY = ("CHANGELOG.md", "docs/strategy/", "video/")
# Written by a build, so absent from a clean checkout.
GENERATED = re.compile(r"/\.pio/|/dist/|map_tiles_baked\.cpp|/out/|/DerivedData|/node_modules/|\.env")

# Not here on purpose: a screenshot each person supplies, and a file that is in the
# project it was borrowed from.
ELSEWHERE = {"design/ios6-lab/reference/chat.png", "docs/MOTION_SPEC.md"}

TOP = ("firmware", "webapp", "ios", "scripts", "docs", "samples", "research", "contracts", "design", "video")


def without_code(text: str) -> str:
    text = re.sub(r"^(```|~~~).*?^\1\s*$", "", text, flags=re.S | re.M)
    return re.sub(r"`[^`\n]*`", "", text)


def slug(heading: str) -> str:
    """The anchor GitHub gives a heading."""
    heading = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", heading).replace("`", "")
    heading = re.sub(r"[*]|(?<!\w)_|_(?!\w)", "", heading).strip().lower()
    return re.sub(r"[^\w\- ]", "", heading).replace(" ", "-")


def anchors(path: Path) -> set[str]:
    text = path.read_text(encoding="utf-8")
    text = re.sub(r"^(```|~~~).*?^\1\s*$", "", text, flags=re.S | re.M)
    found: dict[str, int] = {}
    out = set(re.findall(r"<a[^>]+(?:id|name)=\"([^\"]+)\"", text))
    for heading in re.findall(r"^#{1,6}\s+(.+?)\s*#*\s*$", text, flags=re.M):
        name = slug(heading)
        count = found.get(name, 0)
        found[name] = count + 1
        out.add(f"{name}-{count}" if count else name)
    return out


def problems(relative: str) -> list[str]:
    page = ROOT / relative
    text = page.read_text(encoding="utf-8")
    prose = without_code(text)
    out = []

    targets = re.findall(r"\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)", prose)
    targets += re.findall(r"^\[[^\]]+\]:\s+(\S+)", prose, flags=re.M)
    targets += re.findall(r"<(?:img|a|source)[^>]+(?:src|href)=\"([^\"]+)\"", prose)
    for target in targets:
        if re.match(r"[a-z][a-z\d+.-]*:|//|/", target, re.I):
            continue
        name, _, anchor = target.partition("#")
        path = (page.parent / unquote(name)).resolve() if name else page
        if not path.is_relative_to(ROOT):
            continue  # GitHub's own pages, such as ../../security/advisories
        if not path.exists():
            out.append(f"{relative}: link to {target}, which does not exist")
        elif anchor and path.suffix == ".md" and unquote(anchor) not in anchors(path):
            out.append(f"{relative}: link to {target}, but that page has no such heading")

    if not relative.startswith(HISTORY):
        for quoted in re.findall(r"`([^`\n]+)`", text):
            name = re.sub(r":\d[\d,:\u2013-]*$", "", quoted.strip()).split("#")[0].removeprefix("./")
            if not name.startswith(tuple(f"{top}/" for top in TOP)) or re.search(r"[\s*<>{}$…()|]", name):
                continue
            # ios/ and webapp/ are projects of their own and name files from there.
            places = (ROOT, page.parent, ROOT / relative.split("/")[0])
            if name in ELSEWHERE or GENERATED.search(f"/{name}") or any((place / name).exists() for place in places):
                continue
            out.append(f"{relative}: names {name}, which does not exist")
    return out


def main() -> int:
    listed = subprocess.run(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "*.md"],
        cwd=ROOT, check=True, capture_output=True, text=True,
    ).stdout.split("\n")
    pages = [p for p in listed if p and not p.startswith(COPIES) and (ROOT / p).exists()]
    found = [problem for page in sorted(set(pages)) for problem in problems(page)]
    for problem in found:
        print(problem, file=sys.stderr)
    print(f"Checked {len(set(pages))} pages: {len(found) or 'no'} dead reference{'' if len(found) == 1 else 's'}")
    return 1 if found else 0


if __name__ == "__main__":
    raise SystemExit(main())
