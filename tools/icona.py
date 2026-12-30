"""Disegna grafica/ICON0.PNG (144x80), l'icona nel menu della PSP, con gli sprite del gioco. Serve Pillow."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parent.parent
assets = root / "src" / "assets"
room = (assets / "rooms.bin").read_bytes()[:1024]
font = (assets / "font.bin").read_bytes()
willy = (assets / "willy.bin").read_bytes()
small = Image.new("RGB", (72, 40))


def bitmap(data, x, y, ink, paper=None, wide=1):
    for i, byte in enumerate(data):
        for bit in range(8):
            color = ink if byte & 128 >> bit else paper
            if color:
                small.putpixel((x + i % wide * 8 + bit, y + i // wide), color)


for i, char in enumerate("MANIC"):
    bitmap(font[(ord(char) - 32) * 8:][:8], 2 + i * 8, 2, (255, 255, 0))
for i, char in enumerate("MINER"):
    bitmap(font[(ord(char) - 32) * 8:][:8], 30 + i * 8, 10, (255, 255, 0))
bitmap(willy[:16], 16, 17, (255, 255, 255))
bitmap(room[692:700], 34, 22, (255, 0, 255))
bitmap(room[656:688], 50, 17 + 1, (255, 255, 0), (0, 0, 215), wide=2)
for col in range(9):
    bitmap(room[554:562], col * 8, 33, (255, 0, 0))
(root / "grafica").mkdir(exist_ok=True)
small.resize((144, 80), Image.NEAREST).save(root / "grafica" / "ICON0.PNG")
