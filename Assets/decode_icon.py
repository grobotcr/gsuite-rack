import base64
from pathlib import Path
root = Path(__file__).resolve().parent
# Binary assets are stored as base64 text; decode each one next to its .base64 file.
for encoded in root.glob("*.base64"):
    (root / encoded.stem).write_bytes(base64.b64decode(encoded.read_text()))
