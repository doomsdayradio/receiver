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


def guide_html(guide_id: str) -> str:
    path = GUIDES.get(guide_id)
    if path is None or not path.is_file():
        raise KeyError(guide_id)
    return markdown_to_html(path.read_text(encoding="utf-8"))
