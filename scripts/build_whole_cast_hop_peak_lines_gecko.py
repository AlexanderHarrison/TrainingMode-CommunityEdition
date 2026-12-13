"""Build the standalone Slippi Whole Cast Hop Peak Lines Gecko code with devkitPPC.

Run: python scripts/build_whole_cast_hop_peak_lines_gecko.py
No ISO, external Python packages or Training Mode DAT build is required: the
heights and stages are slippi-gecko-codes/whole-cast-hop-peak-lines/tables.h,
which scripts/whole_cast_hop_peak_lines.py --write regenerates from the ISO first,
when the numbers change.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_invincibility_gecko import ROOT, build_code  # noqa: E402

SOURCE = ROOT / "slippi-gecko-codes/whole-cast-hop-peak-lines"
BUILD = ROOT / "build/whole-cast-hop-peak-lines-gecko"
# CrowdSFXManager_Create, first instruction (mflr r0); only StartMelee calls it, after the
# players are loaded, and no other code here or Slippi's touches it.
HOOK = 0x80321900


def build():
    build_code(SOURCE, BUILD, HOOK, [
        "$Whole Cast Hop Peak Lines (Slippi NTSC 1.02)",
        "*Sky blue, short dashes: the top of your character at a short hop's peak. Gray, long dashes: a full hop's.",
        "*Fox and Falco: the highest laser each hop shoots, Samus the highest super missile. Over the floor and each "
        "platform.",
        "*Darker over the main floor, lighter over the top platform. Fighters draw over them.",
        "*Light red dots on top: your highest double jump, from a full hop off the highest floor.",
        "*Kirby and Jigglypuff: one for each jump in the air, each from the last one's peak, sparser each time.",
        "*Legal stages, humans only, online just you. Visual only."],
        "whole-cast-hop-peak-lines", None)


if __name__ == "__main__":
    build()
