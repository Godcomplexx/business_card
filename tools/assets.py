"""Convert Figma exports (assets/*.png, 1x) into raw RGB565 files for LittleFS (data/*.565).

    python tools/assets.py          # then: pio run -t uploadfs

Frame name in Figma = file name. The firmware knows these names:
  card_0..N   ID card backgrounds (B2 cycles), card_N_top = layer drawn over the video      work_0..N  portfolio postcards
  qr_0..2     QR labels (LinkedIn/Behance/GitHub)  face_bg, eye_*, mouth_*
  game_bg, spr_player, spr_player_dead, spr_obstacle, spr_obstacle_tall
Missing files are fine: the firmware falls back to its code-drawn screens.

File format: b"R565", uint16 width, uint16 height (little endian), then pixels (RGB565, LE).
spr_* sprites: transparent pixels become the key colour 0xF81F (magenta),
semi-transparent edges are blended over MATTE so they do not get a pink fringe.
"""
import struct
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "assets"
DST = ROOT / "data"
KEY = 0xF81F
MATTE = {"spr_": (236, 235, 230)}  # game sprites sit on the paper colour of game_bg
TOP_MATTE = (17, 17, 20)  # *_top layers (text over the video) sit on the dark video window
FS_BYTES = 0x4E0000  # LittleFS partition size from partitions.csv


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def convert(png: Path) -> bytes:
    img = Image.open(png).convert("RGBA")
    w, h = img.size
    keyed = png.stem.startswith("spr_") or png.stem.endswith("_top")
    matte = TOP_MATTE if png.stem.endswith("_top") else next((m for p, m in MATTE.items() if png.stem.startswith(p)), (0, 0, 0))
    out = bytearray(b"R565" + struct.pack("<HH", w, h))
    for r, g, b, a in img.getdata():
        if keyed and a < 128:
            px = KEY
        else:
            if a < 255:  # blend over matte
                r = (r * a + matte[0] * (255 - a)) // 255
                g = (g * a + matte[1] * (255 - a)) // 255
                b = (b * a + matte[2] * (255 - a)) // 255
            px = rgb565(r, g, b)
            if keyed and px == KEY:
                px = KEY - 1  # never collide with the transparent key
        out += struct.pack("<H", px)
    return bytes(out)


def main():
    DST.mkdir(exist_ok=True)
    for old in DST.glob("*.565"):
        old.unlink()
    total = 0
    for png in sorted(SRC.glob("*.png")):
        data = convert(png)
        (DST / f"{png.stem}.565").write_bytes(data)
        total += len(data)
        print(f"  {png.stem:20s} {Image.open(png).size[0]:4d}x{Image.open(png).size[1]:<4d} {len(data) / 1024:6.1f} KB")
    print(f"total {total / 1024:.0f} KB of {FS_BYTES / 1024:.0f} KB filesystem")
    if total > FS_BYTES * 0.9:
        print("WARNING: close to the filesystem size")


if __name__ == "__main__":
    main()
