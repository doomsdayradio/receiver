"""Markdown der Installationsanleitungen nach HTML, ohne zweite Textquelle."""

from __future__ import annotations

import html
import re

LINK_RE = re.compile(r"\[([^\]]+)\]\(([^)]+)\)")
BOLD_RE = re.compile(r"\*\*([^*]+)\*\*")
CODE_RE = re.compile(r"`([^`]+)`")

# Dateiname -> Route auf der lokalen Seite. Die README bleibt die GitHub-Seite.
ROUTE_FOR = {
    "BUILD-WINDOWS.md": "windows",
    "BUILD-LINUX.md": "linux",
    "BUILD-MACOS.md": "macos",
    "BUILD-SCRIPT.md": "script",
    "BUILD-WEB.md": "web",
}
README_URL = "https://github.com/doomsdayradio/receiver/blob/main/README.md"


def slug(text: str) -> str:
    out = []
    for ch in text.lower():
        if ch.isalnum() or ch in "-_":
            out.append(ch)
        elif ch.isspace():
            out.append("-")
    slug_text = "".join(out).strip("-")
    while "--" in slug_text:
        slug_text = slug_text.replace("--", "-")
    return slug_text or "abschnitt"


def rewrite_href(url: str) -> str:
    path, _, anchor = url.partition("#")
    name = path.replace("\\", "/").split("/")[-1]
    if name in {"README.md", "README"}:
        href = README_URL
        return href + (("#" + anchor) if anchor else "")
    route = ROUTE_FOR.get(name)
    if route is None:
        return url
    href = "#/" + route
    if anchor:
        href += "/" + anchor
    return href


def render_inline(text: str) -> str:
    parts: list[str] = []
    cursor = 0
    for match in CODE_RE.finditer(text):
        parts.append(_format_text(text[cursor:match.start()]))
        parts.append("<code>" + html.escape(match.group(1)) + "</code>")
        cursor = match.end()
    parts.append(_format_text(text[cursor:]))
    return "".join(parts)


def _format_text(text: str) -> str:
    escaped = html.escape(text)

    def link(match: re.Match[str]) -> str:
        label = render_inline(match.group(1)) if "`" in match.group(1) else html.escape(match.group(1))
        # label already escaped when no code; bold may remain as ** 
        label = BOLD_RE.sub(lambda m: "<strong>" + m.group(1) + "</strong>", label)
        href = html.escape(rewrite_href(match.group(2)), quote=True)
        return f'<a href="{href}">{label}</a>'

    # Links are matched on the escaped string, so brackets are unchanged.
    linked = LINK_RE.sub(link, escaped)
    return BOLD_RE.sub(lambda m: "<strong>" + m.group(1) + "</strong>", linked)


def markdown_to_html(text: str) -> str:
    lines = text.replace("\r\n", "\n").split("\n")
    blocks: list[str] = []
    i = 0
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
            continue
        if line.startswith("```"):
            lang = line[3:].strip()
            body: list[str] = []
            i += 1
            while i < len(lines) and not lines[i].startswith("```"):
                body.append(html.escape(lines[i]))
                i += 1
            i += 1
            klass = f' class="language-{html.escape(lang, quote=True)}"' if lang else ""
            blocks.append(f"<pre{klass}><code>{chr(10).join(body)}</code></pre>")
            continue
        if line.startswith("#"):
            level = len(line) - len(line.lstrip("#"))
            level = min(max(level, 1), 3)
            title = line[level:].strip()
            blocks.append(
                f'<h{level} id="{html.escape(slug(title), quote=True)}">{render_inline(title)}</h{level}>'
            )
            i += 1
            continue
        if line.startswith("|"):
            rows: list[str] = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append(lines[i])
                i += 1
            blocks.append(_table(rows))
            continue
        if line.startswith("- "):
            items: list[str] = []
            while i < len(lines) and lines[i].startswith("- "):
                items.append("<li>" + render_inline(lines[i][2:].strip()) + "</li>")
                i += 1
            blocks.append("<ul>" + "".join(items) + "</ul>")
            continue
        if re.match(r"\d+\. ", line):
            items = []
            while i < len(lines) and re.match(r"\d+\. ", lines[i]):
                item = re.sub(r"^\d+\. ", "", lines[i]).strip()
                items.append("<li>" + render_inline(item) + "</li>")
                i += 1
            blocks.append("<ol>" + "".join(items) + "</ol>")
            continue
        para: list[str] = [line.strip()]
        i += 1
        while i < len(lines) and lines[i].strip() and not _starts_block(lines[i]):
            para.append(lines[i].strip())
            i += 1
        blocks.append("<p>" + render_inline(" ".join(para)) + "</p>")
    return "".join(blocks)


def _starts_block(line: str) -> bool:
    return (
        line.startswith("#")
        or line.startswith("```")
        or line.startswith("|")
        or line.startswith("- ")
        or bool(re.match(r"\d+\. ", line))
    )


def _table(rows: list[str]) -> str:
    parsed = [_split_row(row) for row in rows]
    parsed = [row for row in parsed if not _is_separator(row)]
    if not parsed:
        return ""
    head = parsed[0]
    body = parsed[1:]
    html_head = "<tr>" + "".join(f"<th>{render_inline(cell)}</th>" for cell in head) + "</tr>"
    html_body = "".join(
        "<tr>" + "".join(f"<td>{render_inline(cell)}</td>" for cell in row) + "</tr>" for row in body
    )
    return f"<table><thead>{html_head}</thead><tbody>{html_body}</tbody></table>"


def _split_row(row: str) -> list[str]:
    cells = [cell.strip() for cell in row.strip().strip("|").split("|")]
    return cells


def _is_separator(cells: list[str]) -> bool:
    return bool(cells) and all(re.fullmatch(r":?-{3,}:?", cell) for cell in cells)
