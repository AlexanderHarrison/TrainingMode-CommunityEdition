"""Build the standalone Slippi Hitbox Trails Gecko codes with devkitPPC: Very
Fast, Instant (the current frame only), a translucent version of each, and
Very Fast drawn behind the fighters, all from the same source. Each file name
starts with the trail's speed, then -translucent for the translucent version
or -behind for the one behind the fighters.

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
# Stem, title, description and -D defines for each code.
CODES = [
    ("hitbox-trails-very-fast", "Very Fast", "*Draws every hitbox, with a short fading trail behind it.", []),
    ("hitbox-trails-instant", "Instant", "*Draws every hitbox while it's out, with no trail.",
     ["MODE=TM_TRAIL_INSTANT"]),
    ("hitbox-trails-very-fast-translucent", "Translucent Very Fast",
     "*Very Fast, but see-through, so fighters show through the trail.",
     ["MODE=(TM_TRAIL_VERY_FAST|TM_TRAIL_TRANSLUCENT)"]),
    ("hitbox-trails-instant-translucent", "Translucent Instant",
     "*Instant, but see-through, so fighters show through the hitboxes.",
     ["MODE=(TM_TRAIL_INSTANT|TM_TRAIL_TRANSLUCENT)"]),
    ("hitbox-trails-very-fast-behind", "Very Fast Behind",
     "*Very Fast, drawn behind fighters and items, so you can see the move itself.",
     ["BEHIND=1"]),
]


def build():
    for stem, name, description, defines in CODES:
        build_code(SOURCE, ROOT / "build" / f"{stem}-gecko", HOOK, [
            f"$Hitbox Trails {name} (Slippi NTSC 1.02) [Tyro]", description, SAME_HOOK],
            stem, ROOT / "src/trails.c", defines)


if __name__ == "__main__":
    build()
