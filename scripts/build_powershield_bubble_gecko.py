"""Build the standalone Slippi Powershield Bubble Gecko code with devkitPPC.

Run: python scripts/build_powershield_bubble_gecko.py
No ISO, external Python packages or Training Mode DAT build is required.
The circle comes from src/powershield_bubble.h, which Powershield Training and
Powershield Powershielded Laser share.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_invincibility_gecko import ROOT, build_code  # noqa: E402

SOURCE = ROOT / "slippi-gecko-codes/powershield-bubble"
BUILD = ROOT / "build/powershield-bubble-gecko"
HOOK = 0x80225298  # Stage_RunOnLoadFunction_Prefunction, first instruction (mflr r0); only StartMelee calls it.


def build():
    build_code(SOURCE, BUILD, HOOK, [
        "$Powershield Bubble (Slippi NTSC 1.02) [Tyro]",
        "*A gray dotted circle behind your character where a powershield",
        "*would reflect if you pressed now, shrinking as your shield does,",
        "*then around the real reflector on its two frames. Any stage."],
        "powershield-bubble", None)


if __name__ == "__main__":
    build()
