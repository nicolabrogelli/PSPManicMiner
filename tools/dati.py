"""Estrae dal gioco originale (manicminer.sna) i dati che la versione PSP include cosi' come sono.

Uso: python tools/dati.py ROM_48K [CARTELLA_ORIGINALE]
L'originale di solito e' in ../../asm/ZXSPECTRUM-MANIC.
La ROM serve solo per i caratteri, che il gioco originale copia da li' all'avvio.
"""
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
original = Path(sys.argv[2]) if len(sys.argv) > 2 else root.parent.parent / "asm" / "ZXSPECTRUM-MANIC"
sna = (original / "manicminer.sna").read_bytes()
memory = bytes(0x4000) + sna[27:]
listing = (original / "manicminer.list").read_text(encoding="latin-1")
out = root / "src" / "assets"
out.mkdir(exist_ok=True)


def address(label):
    """Indirizzo di un'etichetta, preso dal listato di sjasmplus."""
    found = re.search(rf"^ *\d+\+* *([0-9A-F]{{4}})\s+{label}:", listing, re.M)
    if not found:
        sys.exit(f"Etichetta {label} non trovata")
    return int(found[1], 16)


def save(name, start, size):
    data = memory[start:start + size]
    assert len(data) == size
    (out / name).write_bytes(data)
    print(f"{name}: {size} byte da {start:04X}")


save("rooms.bin", address("CentralCavernLayout"), 20 * 1024)
save("landscape.bin", address("LandscapeGraphicData"), 2048)
save("willy.bin", address("Willy"), 64)
save("boot.bin", address("PiedeSprite"), 32)
save("plinth.bin", address("PlinthSprite"), 32)
save("crushed.bin", address("WillyGameOverSprite"), 32)
save("maria.bin", address("VecchiaSprite"), 128)
rom = Path(sys.argv[1]).read_bytes()
(out / "font.bin").write_bytes(rom[0x3D00:0x4000])
