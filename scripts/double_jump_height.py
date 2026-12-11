"""Print, and with --write regenerate, the Double Jump Height Gecko code's numbers.

From a vanilla ISO, for the whole cast, how high the next jump in the air peaks
above where the fighter is now, the same heights Grabs-ercise's and Target
Practice's Double Jump Height use (src/jump_lines.h):

- Everyone but Fox and Falco: the top of the character at its double jump's
  peak (scripts/jump_tops.py, JumpTops' third column). Kirby and Jigglypuff get
  one for each of their five jumps in the air (MultiJumpTops).
- Fox and Falco: a laser shot at the double jump's peak, the jump's rise
  (laser_heights.rise of the full hop's speed times air_jump_v_multiplier) plus
  the aerial laser's height over TopN (laser_heights.Fighter.constants()).

Usage: python -I scripts/double_jump_height.py [path/to/melee.iso] [--write]
       --write rewrites slippi-gecko-codes/double-jump-height/Double Jump Height.asm.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import jump_tops  # noqa: E402
import laser_heights  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / 'slippi-gecko-codes/double-jump-height'
ASM = FOLDER / 'Double Jump Height.asm'
# StartMelee's free instructions are all taken (see the hop peak lines README), so the
# hook is in zz_0171ad4, a small function StartMelee calls near its end (8016E8E4) and
# nothing else calls: its second instruction, lis r3,0x8047, unconditional and not a
# branch, with no float register live across it. Slippi's codes don't touch the function.
HOOK, ORIGINAL = 0x80171AD8, 'lis r3, 0x8047'
LASERS = {1: 'Fox', 22: 'Falco'}


def heights(iso):
    """([the line over the feet for each kind, Mario to Roy], {kind: [each jump in the air]},
    {kind: (rise, laser)} for Fox and Falco)."""
    tops, multi = jump_tops.measure(iso)
    lines = [tops[kind][2] for kind in range(len(jump_tops.CAST))]
    lasers = {}
    for kind, name in LASERS.items():
        fighter = laser_heights.Fighter(iso, name)
        a = fighter.attr
        rise = laser_heights.rise(a['jump_v'] * a['air_jump_mult'], a['gravity'])
        lasers[kind] = (rise, fighter.constants()['air'])
        lines[kind] = rise + lasers[kind][1]
    return lines, multi, lasers


def asm(lines, multi, lasers):
    out = [
        f'    # To be inserted at {HOOK:08x}',
        '    # Double Jump Height for vanilla NTSC 1.02 Melee / Slippi, for the whole cast.',
        '    # While your fighter can jump in the air, a dotted red line from blast',
        '    # zone to blast zone where its next jump in the air peaks from where it',
        '    # is now; once it jumps, the line holds there until it lands, grabs the',
        "    # ledge or dies. Kirby's and Jigglypuff's is for each of their five jumps",
        '    # in turn, sparser each time, and goes once they have used the last.',
        '    # Written by scripts/double_jump_height.py from the ISO; the code is',
        '    # double-jump-height.inc.',
        '',
        '    # The line over the feet, by internal kind: the top of the character at its',
        "    # double jump's peak, or for Fox and Falco a laser shot there; then Kirby's",
        "    # and Jigglypuff's for each of their five jumps in the air.",
        '    .macro height_data',
    ]
    for kind, value in enumerate(lines):
        note = jump_tops.NAMES[kind]
        if kind in lasers:
            rise, laser = lasers[kind]
            note += f': rise {rise:.4f}, laser {laser:.4f} over TopN'
        elif kind in multi:
            note += ': its first jump in the air'
        elif kind == jump_tops.NANA:
            note += ": Popo's"
        out.append(f'    .float {value:.6f}'.ljust(36) + f'# {note}')
    for kind in (jump_tops.KIRBY, jump_tops.JIGGLYPUFF):
        out.append('    .float ' + ', '.join(f'{v:.6f}' for v in multi[kind]) + f'  # {jump_tops.NAMES[kind]}')
    out += [
        '    .endm',
        '',
        '    .macro original_instruction',
        f'    {ORIGINAL}',
        '    .endm',
        '',
        '    .include "double-jump-height.inc"',
    ]
    return '\n'.join(out) + '\n'


def main():
    args = [arg for arg in sys.argv[1:] if arg != '--write']
    path = args[0] if args else str(ROOT / 'melee.iso')
    with open(path, 'rb') as iso:
        lines, multi, lasers = heights(iso)
    for kind, value in enumerate(lines):
        extra = ''
        if kind in lasers:
            extra = f' (rise {lasers[kind][0]:.4f} + laser {lasers[kind][1]:.4f})'
        elif kind in multi:
            extra = ' (' + ', '.join(f'{v:.4f}' for v in multi[kind]) + ')'
        print(f'{jump_tops.NAMES[kind]}: {value:.4f}{extra}')
    if '--write' in sys.argv:
        ASM.parent.mkdir(exist_ok=True)
        ASM.write_text(asm(lines, multi, lasers), newline='\n')
        print(f'wrote {ASM.name}')


if __name__ == '__main__':
    main()
