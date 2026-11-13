"""Welche Markdown-Datei zu welchem Reiter der Webseite gehört."""

from __future__ import annotations

from pathlib import Path

from flasher.markdown import markdown_to_html

ROOT = Path(__file__).resolve().parents[1]

GUIDES: dict[str, Path] = {
    "windows": ROOT / "docs" / "BUILD-WINDOWS.md",
    "linux": ROOT / "docs" / "BUILD-LINUX.md",
    "macos": ROOT / "docs" / "BUILD-MACOS.md",
    "script": ROOT / "docs" / "BUILD-SCRIPT.md",
    "web": ROOT / "docs" / "BUILD-WEB.md",
}


STATIC_GUIDES = ROOT / "flasher" / "static" / "guides"


def guide_html(guide_id: str) -> str:
    path = GUIDES.get(guide_id)
    if path is None or not path.is_file():
        raise KeyError(guide_id)
    return markdown_to_html(path.read_text(encoding="utf-8"))


def write_static_guides(directory: Path | None = None) -> None:
    """Schreibt die gerenderten Anleitungen neben die Webseite.

    Ein statischer Server hat keine /api/guide-Route. Die Dateien stammen
    weiter aus docs/BUILD-*.md und werden hier nur abgelegt.
    """
    target = directory or STATIC_GUIDES
    target.mkdir(parents=True, exist_ok=True)
    for guide_id in GUIDES:
        html = guide_html(guide_id)
        (target / f"{guide_id}.html").write_text(html, encoding="utf-8", newline="\n")
