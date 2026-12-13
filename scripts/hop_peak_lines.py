"""Print, and with --write regenerate, the Hop Peak Lines Gecko codes' numbers.

One code for each character. From a vanilla ISO, a short hop's and a full hop's
line above the floor jumped from, and the highest double jump's, the same
heights as the Whole Cast Hop Peak Lines code and the events
(scripts/whole_cast_hop_peak_lines.py's numbers):

- Everyone but Fox, Falco and Samus: the top of the character at the hop's peak
  (scripts/jump_tops.py), and at the peak of a double jump from a full hop's
  apex. Kirby and Jigglypuff get one for each of their five jumps in the air,
  each from the last one's apex.
- Fox and Falco: the highest laser each hop can shoot (peaks, below).
- Samus (T11): a super missile from each hop's apex, and from the highest
  double jump's (scripts/samus_missile.py).

For Fox and Falco: the highest laser a short hop and a full hop can shoot,
above the floor jumped from (laser_heights.peak_laser): the height the fighter
is at the frame before the shot, for the B press that shoots highest, plus the
aerial laser's height over TopN (laser_heights.Fighter.constants()). A jump off
the ground skips gravity on its first frame unless B comes on it
(laser_heights.hop), so that's the shot from the apex, but for Falco's short
hop, which peaks too soon for any press but the first. src/targets.c works out
the same from the live fighter. And the highest double jump's laser above the
floor jumped from: a full hop's apex (its first frame rises the whole speed,
then laser_heights.rise), a double jump's rise from there, which sets its own
speed (laser_heights.rise), and the aerial laser over TopN. The codes draw it
over the highest floor, as src/jump_lines.h's Hop Peak Lines do.

For each legal stage: the main floor's height at the middle (x = 0), and its
platform lines: one-way floor lines at least 10 wide, from Stadium's base
layout and Yoshi's without Randall's line. The codes read those lines' live
vertices each frame, so their DAT coordinates (Fountain's are joint-local)
don't matter, only their IDs.

Usage: python -I scripts/hop_peak_lines.py [path/to/melee.iso] [--write]
       --write rewrites slippi-gecko-codes/hop-peak-lines/*.asm.
"""
from pathlib import Path
import sys
import textwrap

sys.path.insert(0, str(Path(__file__).resolve().parent))
import laser_heights  # noqa: E402
import legal_stage_positions as stages  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / 'slippi-gecko-codes/hop-peak-lines'
NO_LINE = 0xFF
PLATFORMS = 3
LASERS = {1: 'Fox', 22: 'Falco'}
MISSILES = {13: 'Samus'}
MULTI = (4, 15)  # Kirby and Jigglypuff: five jumps in the air.
INITIALIZE_PAUSE = 0x801A1134
# name, FIGHTER_KIND, the text file's name before -hop-peak-lines.txt, hook, the
# instruction it replaces. Each hook is an instruction that runs once a match, so
# every code can be on at once. Fox's and Falco's are StartMelee's last two
# unconditional, non-branch instructions no other code in this repository or
# Slippi's uses: mr r31,r3 after the prologue, and the final blr. Everyone else's is
# one in InitializePause, which only StartMelee calls, unconditionally, after the
# players load (8016E890): every instruction before its first call but its mflr r0
# (left for a code that runs the native from the next one), then every one after its
# last call. No float register is live in them. A code keeps its hook: never
# reorder these.
CODES = [
    ('Fox', 1, 'fox', 0x8016E740, 'mr r31, r3'),
    ('Falco', 22, 'falco', 0x8016E930, 'blr'),
    ('Mario', 0, 'mario', 0x801A1138, 'lis r3, -32706'),
    ('Captain Falcon', 2, 'falcon', 0x801A113C, 'stw r0, 4(r1)'),
    ('Donkey Kong', 3, 'donkey-kong', 0x801A1140, 'addi r5, r3, -23336'),
    ('Kirby', 4, 'kirby', 0x801A1144, 'lis r3, -32696'),
    ('Bowser', 5, 'bowser', 0x801A1148, 'crclr 4*cr1+eq'),
    ('Link', 6, 'link', 0x801A114C, 'stwu r1, -32(r1)'),
    ('Sheik', 7, 'sheik', 0x801A1150, 'li r6, 0'),
    ('Ness', 8, 'ness', 0x801A1154, 'stw r31, 28(r1)'),
    ('Peach', 9, 'peach', 0x801A1158, 'addi r31, r3, -25840'),
    ('Ice Climbers', 10, 'ice-climbers', 0x801A115C, 'addi r4, r1, 8'),
    ('Pikachu', 12, 'pikachu', 0x801A1160, 'stw r30, 24(r1)'),
    ('Samus', 13, 'samus', 0x801A1164, 'addi r3, r13, -29816'),
    ('Yoshi', 14, 'yoshi', 0x801A1168, 'stw r29, 20(r1)'),
    ('Jigglypuff', 15, 'jigglypuff', 0x801A116C, 'stw r28, 16(r1)'),
    ('Mewtwo', 16, 'mewtwo', 0x801A129C, 'li r0, 99'),
    ('Luigi', 17, 'luigi', 0x801A12A0, 'stw r0, 20(r31)'),
    ('Marth', 18, 'marth', 0x801A12A4, 'lwz r0, 36(r1)'),
    ('Zelda', 19, 'zelda', 0x801A12A8, 'lwz r31, 28(r1)'),
    ('Young Link', 20, 'young-link', 0x801A12AC, 'lwz r30, 24(r1)'),
    ('Dr. Mario', 21, 'drmario', 0x801A12B0, 'lwz r29, 20(r1)'),
    ('Pichu', 23, 'pichu', 0x801A12B4, 'lwz r28, 16(r1)'),
    ('Mr. Game & Watch', 24, 'game-and-watch', 0x801A12B8, 'addi r1, r1, 32'),
    ('Ganondorf', 25, 'ganondorf', 0x801A12BC, 'mtlr r0'),
    ('Roy', 26, 'roy', 0x801A12C0, 'blr'),
]
# The legal stages by external ID, with the floor lines that count (None: all).
STAGES = sorted(stages.STAGES + [('GrIz.dat', 'Fountain of Dreams', 2, None)], key=lambda s: s[2])


def peaks(iso, name):
    """(short hop, full hop) peak laser above the floor, the highest double jump's laser, and
    the pieces."""
    fighter = laser_heights.Fighter(iso, name)
    a, c = fighter.attr, fighter.constants()
    (short, hop_press, hop), (full, jump_press, jump) = (laser_heights.peak_laser(a, c, a[v])
                                                         for v in ('hop_v', 'jump_v'))
    apex = a['jump_v'] + laser_heights.rise(a['jump_v'], a['gravity'])
    dj_rise = laser_heights.rise(a['jump_v'] * a['air_jump_mult'], a['gravity'])
    return {'short': short, 'full': full, 'hop': hop, 'jump': jump, 'air': c['air'],
            'hop_press': hop_press, 'jump_press': jump_press,
            'apex': apex, 'dj_rise': dj_rise, 'highest': apex + dj_rise + c['air']}


def stage_numbers(iso):
    """[(external ID, name, [platform line IDs], main floor y at x = 0)]."""
    result = []
    for filename, name, stage_id, normal in STAGES:
        lines = [l for l in stages.floors(stages.read_file(iso, filename)) if normal is None or l[0] in normal]
        solid = [l for l in lines if not l[5] & 0x100]
        platforms = [l[0] for l in lines if l[5] & 0x100 and l[3] - l[1] >= 10]
        assert len(platforms) <= PLATFORMS, name
        result.append((stage_id, name, platforms, stages.ground_y(solid, 0)))
    return result


def numbers(iso):
    """{name: its code's numbers}, and stage_numbers. Each code's are its 'short' hop's and
    'full' hop's line and its jumps in the air's ('highests'), above the floor: the Whole
    Cast Hop Peak Lines code's, which are peaks' for Fox and Falco (whose keep peaks' other
    numbers, for the .asm's notes) and samus_missile.missile's for Samus (whose keeps its
    others the same way)."""
    import whole_cast_hop_peak_lines as whole  # It reads peaks and stage_numbers from here.
    heights, lasers, stage_table, multis, missiles = whole.numbers(iso)
    result = {}
    for name, kind, *_ in CODES:
        short, full, highest = heights[kind]
        n = dict(lasers.get(kind, missiles.get(kind, {})), short=short, full=full, highests=[highest])
        if kind in MULTI:
            n['highests'] = multis[whole.MULTI.index(kind)]
        result[name] = n
    return result, stage_table


def asm_path(name):
    return FOLDER / f'{name} Hop Peak Lines.asm'


def text_path(code):
    return FOLDER / f'{code[2]}-hop-peak-lines.txt'


def who(name):
    """The character, as the .asm's notes name it."""
    return 'the Ice Climbers' if name == 'Ice Climbers' else name


def notes(name, kind):
    """The .asm's description, after its hook."""
    w = who(name)
    if kind in LASERS:
        text = (f"{name} Hop Peak Lines for vanilla NTSC 1.02 Melee / Slippi. While {w} is in the match on a "
                f"legal stage, draws a sky blue line in short dashes where the highest laser of {w}'s short hop "
                f"flies, and a gray one in long dashes for a full hop, over the main floor and each platform, then "
                f"a light red dotted one where the highest double jump's laser flies, from a full hop's apex off "
                f"the highest floor.")
    elif kind in MISSILES:
        text = (f"{name} Hop Peak Lines for vanilla NTSC 1.02 Melee / Slippi. While {w} is in the match on a "
                f"legal stage, draws a sky blue line in short dashes where the highest super missile of {w}'s "
                f"short hop flies, from its apex, and a gray one in long dashes for a full hop, over the main floor "
                f"and each platform, then a light red dotted one where the highest double jump's super missile "
                f"flies, from a full hop's apex off the highest floor.")
    else:
        top = 'Popo' if kind == 10 else w
        text = (f"{name} Hop Peak Lines for vanilla NTSC 1.02 Melee / Slippi. While {w} "
                f"{'are' if w.startswith('the ') else 'is'} in the match on a legal stage, draws a sky blue line "
                f"in short dashes at the top of {top} at a short hop's peak, and a gray one in long dashes at a "
                f"full hop's, over the main floor and each platform, then ")
        if kind in MULTI:
            text += (f"five light red dotted ones at the top of {top} at the peak of each jump in the air, the first "
                     f"from a full hop's apex off the highest floor and each next from the last one's, sparser each "
                     f"time.")
        else:
            text += (f"a light red dotted one at the top of {top} at the highest double jump's peak, from a full "
                     f"hop's apex off the highest floor.")
    text += ' Written by scripts/hop_peak_lines.py from the ISO; the drawing is shared in hop-peak-lines.inc.'
    return ['    # ' + line for line in textwrap.wrap(text, 66)]


def asm(code, n, stage_table):
    name, kind, _, hook, original = code
    highests = n['highests']
    lines = [f'    # To be inserted at {hook:08x}'] + notes(name, kind) + [
        '',
        f'    .set FIGHTER_KIND, {kind}',
        f'    .set HIGHESTS, {len(highests)}',
        '',
        '    .macro character_data',
    ]
    if kind in LASERS:
        lines += [
            f'    .float {n["short"]:.6f}'.ljust(36) + f'# short hop: B on frame {n["hop_press"]} shoots from '
            f'{n["hop"]:.4f} up, laser {n["air"]:.4f} over TopN',
            f'    .float {n["full"]:.6f}'.ljust(36) + f'# full hop: B on frame {n["jump_press"]} shoots from '
            f'{n["jump"]:.4f} up',
            f'    .float {highests[0]:.6f}'.ljust(36) + f'# highest double jump: from the full hop\'s {n["apex"]:.4f} '
            f'apex, rises {n["dj_rise"]:.4f}',
        ]
    elif kind in MISSILES:
        lines += [
            f'    .float {n["short"]:.6f}'.ljust(36) + f'# short hop: a super missile from its {n["short_apex"]:.4f} '
            f'apex, {n["cannon"]:.4f} over TopN',
            f'    .float {n["full"]:.6f}'.ljust(36) + f'# full hop: from its {n["full_apex"]:.4f} apex',
            f'    .float {highests[0]:.6f}'.ljust(36) + f'# highest double jump: from the full hop\'s apex, rises '
            f'{n["dj_rise"]:.4f}',
        ]
    else:
        lines += [
            f'    .float {n["short"]:.6f}'.ljust(36) + '# short hop: the top of the character at its peak',
            f'    .float {n["full"]:.6f}'.ljust(36) + '# full hop',
        ]
        if len(highests) == 1:
            lines.append(f'    .float {highests[0]:.6f}'.ljust(36) + '# highest double jump: from the full hop\'s apex')
        else:
            lines.append(f'    .float {highests[0]:.6f}'.ljust(36) + '# jump 1 in the air: from the full hop\'s apex')
            lines += [f'    .float {h:.6f}'.ljust(36) + f'# jump {i + 2}: from jump {i + 1}\'s apex'
                      for i, h in enumerate(highests[1:])]
    lines += [
        '    .endm',
        '',
        '    # External stage ID, platform lines (NO_LINE: none), main floor y at x = 0.',
        '    .macro stage_data',
    ]
    for stage_id, stage_name, platforms, main in stage_table:
        ids = ', '.join(f'0x{i:02X}' for i in platforms + [NO_LINE] * (PLATFORMS - len(platforms)))
        lines.append(f'    stage {stage_id}, {ids}, {main:.6f}'.ljust(52) + f'# {stage_name}')
    lines += [
        '    .endm',
        '',
        '    .macro original_instruction',
        f'    {original}',
        '    .endm',
        '',
        '    .include "hop-peak-lines.inc"',
    ]
    return '\n'.join(lines) + '\n'


def main():
    args = [arg for arg in sys.argv[1:] if arg != '--write']
    path = args[0] if args else str(ROOT / 'melee.iso')
    with open(path, 'rb') as iso:
        table, stage_table = numbers(iso)
    for code in CODES:
        name, kind = code[:2]
        n = table[name]
        if kind in LASERS:
            print(f'{name}: short hop shoots from {n["hop"]:.4f} (B on frame {n["hop_press"]}), full hop from '
                  f'{n["jump"]:.4f} (B on frame {n["jump_press"]}), aerial laser {n["air"]:.4f} over TopN: '
                  f'lines {n["short"]:.4f} (sky blue) and {n["full"]:.4f} (gray) up; the highest double jump, from the '
                  f'full hop\'s {n["apex"]:.4f} apex, rises {n["dj_rise"]:.4f}: {n["highests"][0]:.4f} (light red)')
        elif kind in MISSILES:
            print(f'{name}: super missiles {n["cannon"]:.4f} over TopN, from the short hop\'s {n["short_apex"]:.4f} '
                  f'apex and the full hop\'s {n["full_apex"]:.4f}: lines {n["short"]:.4f} (sky blue) and '
                  f'{n["full"]:.4f} (gray) up; the highest double jump, rising {n["dj_rise"]:.4f} from the full '
                  f'hop\'s apex: {n["highests"][0]:.4f} (light red)')
        else:
            print(f'{name}: short hop {n["short"]:.4f} (sky blue), full hop {n["full"]:.4f} (gray), jumps in the air '
                  + ', '.join(f'{h:.4f}' for h in n['highests']) + ' (light red)')
        if '--write' in sys.argv:
            asm_path(name).write_text(asm(code, n, stage_table), newline='\n')
            print(f'  wrote {asm_path(name).name}')
    for stage_id, name, platforms, main_y in stage_table:
        print(f'{name} ({stage_id}): main floor {main_y:.4f} at x = 0, platform lines {platforms}')


if __name__ == '__main__':
    main()
