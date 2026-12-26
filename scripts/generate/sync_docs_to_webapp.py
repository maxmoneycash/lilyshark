#!/usr/bin/env python3
"""Publish the repository's documentation into the web app.

Copies the docs set into webapp/public/docs/, laid out as in the repository so
links between pages and images keep working, and writes a manifest.json
the DOCS screen renders its index from. Display titles come from each file's
first Markdown heading; the order below is the curated reading order.

Deterministic: same sources, same bytes out. scripts/tests/docs_sync checks the
published copies are byte-identical to the sources, so the website can never
quietly drift from the repo docs.

Usage: python3 scripts/generate/sync_docs_to_webapp.py
"""

from __future__ import annotations

import json
import shutil
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DEST = REPO_ROOT / "webapp" / "public" / "docs"



def published(source: str) -> str:
    """Where a repository file sits under webapp/public/docs/.

    The layout mirrors the repository, minus the leading docs/, so a relative
    link or image that works on GitHub resolves to the published copy too.
    """
    return source.removeprefix("docs/")


# What the DOCS screen lists, in reading order: (source, id, published path).
# Ids are public: they are in links such as /#docs?doc=quickstart.
DOCS = [
    (source, doc_id, published(source))
    for source, doc_id in [
        ("docs/guide/what-you-can-see.md", "what-you-can-see"),
        ("docs/guide/quickstart.md", "quickstart"),
        ("docs/guide/hardware.md", "hardware"),
        ("docs/reference/architecture.md", "architecture"),
        ("docs/shelby/why-shelby.md", "why-shelby"),
        ("docs/shelby/shelby-off-grid.md", "shelby-off-grid"),
        ("docs/reference/shelby-pointer-format.md", "shelby-pointer-format"),
        ("docs/reference/lilyshark-capture-format.md", "lilyshark-capture-format"),
        ("docs/guide/flashing.md", "flashing"),
        ("docs/development/recording-ui.md", "recording-ui"),
        ("research/results_evidence.md", "results-evidence"),
        ("research/results.md", "results-scaling"),
        ("research/results_counterfactuals.md", "results-counterfactuals"),
        ("research/README.md", "analysis-readme"),
        ("samples/README.md", "samples"),
    ]
]

# Images those pages embed.
ASSETS = [
    (source, published(source))
    for source in [
        "docs/media/tdeck-onboarding-night.png",
        "docs/media/tdeck-about-night.png",
        "docs/media/tdeck-traffic-live-night.png",
        "research/chart_pointer_capacity.svg",
        "research/chart_shelby_storage.svg",
        "research/chart_airtime_cost.svg",
        "research/chart_blob_sizes.svg",
    ]
]


def title_of(markdown: str, fallback: str) -> str:
    for line in markdown.splitlines():
        if line.startswith("# "):
            return line[2:].strip()
    return fallback


def main() -> int:
    manifest = []
    for src_rel, doc_id, dest_rel in DOCS:
        src = REPO_ROOT / src_rel
        text = src.read_text()
        dest = DEST / dest_rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(text)
        manifest.append(
            {
                "id": doc_id,
                "title": title_of(text, doc_id),
                "path": f"/docs/{dest_rel}",
                "source": src_rel,
            }
        )

    for src_rel, dest_rel in ASSETS:
        src = REPO_ROOT / src_rel
        if not src.exists():
            continue
        dest = DEST / dest_rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dest)

    # Drop copies of pages that were renamed or are no longer published.
    # diagrams/ is rendered separately by build_diagrams.sh.
    current = {dest for _src, _id, dest in DOCS} | {dest for _src, dest in ASSETS} | {"manifest.json"}
    for path in sorted(DEST.rglob("*"), reverse=True):
        relative = path.relative_to(DEST)
        if relative.parts[0] == "diagrams":
            continue
        if path.is_file() and relative.as_posix() not in current:
            path.unlink()
        elif path.is_dir() and not any(path.iterdir()):
            path.rmdir()

    (DEST / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"published {len(manifest)} docs + {len(ASSETS)} assets to {DEST}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
