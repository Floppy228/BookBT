"""Package an installable release without logs, pairing state or local paths."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
files = ["main.lua", "_meta.lua", "transfer.lua", "run.sh", "bookbt",
         "miniz-LICENSE.txt", "BTstack-LICENSE.txt"]
plugin = root / "bookbt.koplugin"
binary = (plugin / "bookbt").read_bytes()
assert binary[:6] == b"\x7fELF\x01\x01" and binary[18:20] == b"\x28\x00"
assert b"\r" not in (plugin / "run.sh").read_bytes()
with ZipFile(root / "BookBT.zip", "w", ZIP_DEFLATED) as z:
    for name in files:
        z.write(plugin / name, "bookbt.koplugin/" + name)
    z.write(root / "README.md", "README.txt")

    z.write(root / "LICENSE", "LICENSE")
    z.write(root / "README.en.md", "README.en.md")
