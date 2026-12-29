"""Build the static Kindle ARMv7 receiver with Zig 0.13.0."""
import os
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "source"
BT = Path(os.environ.get("BTSTACK", ROOT / "btstack")).resolve()
ZIG = os.environ.get("ZIG", "zig")
REVISION = (SRC / "BTstack-version.txt").read_text().strip()
if not (BT / "src" / "hci.h").exists():
    raise SystemExit("Set BTSTACK to a checkout of bluekitchen/btstack at " + REVISION)
if (BT / ".git").exists():
    actual = subprocess.check_output(["git", "-C", BT, "rev-parse", "HEAD"], text=True).strip()
    if actual != REVISION:
        raise SystemExit("BTstack revision mismatch. Expected " + REVISION)

units = """
ad_parser btstack_memory btstack_memory_pool btstack_linked_list
btstack_run_loop btstack_run_loop_base btstack_util hci hci_cmd hci_dump
hci_event hci_event_builder l2cap l2cap_signaling classic/rfcomm
classic/sdp_server classic/sdp_util classic/btstack_link_key_db_memory
""".split()
args = [
    ZIG, "cc", "-target", "arm-linux-musleabihf", "-mcpu=cortex_a7",
    "-static", "-Os", "-s", "-ffunction-sections", "-Wl,--gc-sections",
    "-I", SRC, "-I", BT / "src", "-I", BT / "platform/posix",
    "-I", SRC / "miniz", "-DMINIZ_NO_DEFLATE_APIS", "-DMINIZ_NO_ZLIB_COMPATIBLE_NAMES",
    BT / "platform/posix/btstack_run_loop_posix.c",
    *(BT / "src" / (unit + ".c") for unit in units),
    *(SRC / "miniz" / f for f in ("miniz.c", "miniz_zip.c", "miniz_tinfl.c")),
    SRC / "main.c", "-o", ROOT / "bookbt.koplugin/bookbt",
]
subprocess.run(args, check=True, cwd=ROOT)
