"""Build the standalone Slippi Hitbox Trails Gecko codes with devkitPPC: Very
Fast, Instant (the current frame only), and a translucent version of each,
all from the same source. Each file name starts with the trail's speed, then
-translucent for the translucent version.

Run: python scripts/build_hitbox_trails_gecko.py
No ISO, external Python packages or Training Mode DAT build is required.
They share the trails' colors and fade with Training Mode through src/trails.c.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_invincibility_gecko import ROOT, build_code  # noqa: E402

SOURCE = ROOT / "slippi-gecko-codes/hitbox-trails"
HOOK = 0x8016E730  # StartMelee, first instruction (mflr r0). Every code uses it: enable one.
SAME_HOOK = "*Port colors, gray CPUs. Visual only. Enable only one Hitbox Trails code."
# Stem, title, description and MODE for each code.
CODES = [
    ("hitbox-trails-very-fast", "Very Fast", "*Draws every hitbox, with a short fading trail behind it.", None),
    ("hitbox-trails-instant", "Instant", "*Draws every hitbox while it's out, with no trail.", "TM_TRAIL_INSTANT"),
    ("hitbox-trails-very-fast-translucent", "Translucent Very Fast",
     "*Very Fast, but see-through, so fighters show through the trail.",
     "(TM_TRAIL_VERY_FAST|TM_TRAIL_TRANSLUCENT)"),
    ("hitbox-trails-instant-translucent", "Translucent Instant",
     "*Instant, but see-through, so fighters show through the hitboxes.",
     "(TM_TRAIL_INSTANT|TM_TRAIL_TRANSLUCENT)"),
]


def build():
    for stem, name, description, mode in CODES:
        build_code(SOURCE, ROOT / "build" / f"{stem}-gecko", HOOK, [
            f"$Hitbox Trails {name} (Slippi NTSC 1.02) [Tyro]", description, SAME_HOOK],
            stem, ROOT / "src/trails.c", [f"MODE={mode}"] if mode else [])


if __name__ == "__main__":
    build()
