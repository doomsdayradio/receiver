"""Renderer bildet die bestehenden Anleitungen ab, ohne sie zu kopieren."""

import unittest

from flasher.guides import GUIDES, STATIC_GUIDES, guide_html
from flasher.markdown import markdown_to_html, rewrite_href

SAMPLE = """
# Titel

Siehe [Windows](BUILD-WINDOWS.md) und die [README](../README.md).

## Schritt

- Punkt mit `code` und **fett**

```bash
pio run -t upload
```

| A | B |
|---|---|
| eins | zwei |
"""


class MarkdownTests(unittest.TestCase):
    def test_renders_blocks_and_rewrites_local_links(self):
        html = markdown_to_html(SAMPLE)
        self.assertIn('href="#/windows"', html)
        self.assertIn("https://github.com/doomsdayradio/receiver/blob/main/README.md", html)
        self.assertIn("<code>pio run -t upload</code>", html)
        self.assertIn("<strong>fett</strong>", html)
        self.assertIn("<td>eins</td>", html)
        self.assertIn('id="schritt"', html)

    def test_external_link_stays(self):
        self.assertEqual(rewrite_href("https://platformio.org"), "https://platformio.org")

    def test_anchor_on_guide(self):
        self.assertEqual(
            rewrite_href("BUILD-LINUX.md#nach-dem-flashen"),
            "#/linux/nach-dem-flashen",
        )

    def test_existing_guides_render(self):
        for guide_id, path in GUIDES.items():
            self.assertTrue(path.is_file(), path)
            html = guide_html(guide_id)
            self.assertIn("<h1", html)
            self.assertNotIn("<script", html.lower())
            static_file = STATIC_GUIDES / f"{guide_id}.html"
            self.assertTrue(static_file.is_file(), static_file)
            self.assertEqual(static_file.read_text(encoding="utf-8"), html)


if __name__ == "__main__":
    unittest.main()
