"""Doomsday Radio flashen, wenn das Board per USB hängt.

    python scripts/flash.py
    python scripts/flash.py --list
    python scripts/flash.py --port COM5
"""

from __future__ import annotations

import sys
from pathlib import Path

_ROOT = Path(__file__).resolve().parents[1]
if str(_ROOT) not in sys.path:
    sys.path.insert(0, str(_ROOT))

from flasher.cli import main

if __name__ == "__main__":
    raise SystemExit(main())
