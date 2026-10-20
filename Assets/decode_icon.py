import base64
from pathlib import Path
root = Path(__file__).resolve().parent
(root / "GSuiteRack.png").write_bytes(base64.b64decode((root / "GSuiteRack.png.base64").read_text()))
