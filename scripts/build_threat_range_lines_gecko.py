"""Build the standalone Slippi Threat Range Lines Gecko codes with devkitPPC:
yours (online, only the local player's), your opponents' (every other
fighter's) and every fighter's, from the same source.

Run: python scripts/build_threat_range_lines_gecko.py
No ISO, external Python packages or Training Mode DAT build is required.
The distances and the lines' placement come from src/threat_lines.h, which
Training Mode's Threat Lines (You) and (Opponents) draw with.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_invincibility_gecko import ROOT, build_code  # noqa: E402

SOURCE = ROOT / "slippi-gecko-codes/threat-range-lines"
HOOK = 0x802F390C  # InitHUD, first instruction (mflr r0); only StartMelee calls it. Every code uses it: enable one.
COLORS = "*Yellow: dash. Cyan: short hop. Magenta: full hop. Green: platform drop."
TICKS = "*Each hop's line: shortest landing (tick down) to farthest (tick up)."
DASH = "*In a dash, ahead: cyan short hop, magenta full hop, orange wavedash."
RUN = "*In a run, ahead: cyan short hop, magenta double jump, orange wavedash."
SAME_HOOK = "*Enable only one Threat Range Lines code."
# Stem, name, who it's for and the define for each code.
CODES = [
    ("threat-range-lines-you", "You",
     "*How far your character can dash, hop and drop, on every floor it reaches.", None),
    ("threat-range-lines-opponents", "Opponents",
     "*How far your opponents' characters can dash, hop and drop, on every floor.", "OPPONENTS"),
    ("threat-range-lines-all", "All",
     "*How far every character can dash, hop and drop, on every floor it reaches.", "ALL"),
]


def build():
    for stem, name, description, define in CODES:
        build_code(SOURCE, ROOT / "build" / f"{stem}-gecko", HOOK, [
            f"$Threat Range Lines ({name}) (Slippi NTSC 1.02) [Tyro]", description, COLORS, TICKS, DASH, RUN, SAME_HOOK],
            stem, None, [define] if define else [])


if __name__ == "__main__":
    build()
