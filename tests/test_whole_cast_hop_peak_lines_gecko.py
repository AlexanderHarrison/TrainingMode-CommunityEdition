"""Execute the Whole Cast Hop Peak Lines Gecko code in a PowerPC emulator.

python scripts/build_whole_cast_hop_peak_lines_gecko.py
python tests/test_whole_cast_hop_peak_lines_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported). The
native functions the code calls are stubbed, the fighters and the stage's
collision lines are laid out in memory where the game keeps them, and the GX
FIFO writes are recorded, so this checks what the code asks the GPU to draw,
not the picture. Its heights are held to src/jump_lines.h's (Grabs-ercise's
Hop Peak Lines) and its floors to the Fox and Falco Hop Peak Lines codes'.
With melee.iso at the repo root, the tables and the hook are checked against
the disc.
"""
import importlib.util
import os
from pathlib import Path
import random
import re
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
sys.path.insert(0, str(ROOT / "tests"))
from unicorn import (Uc, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE,
                     UC_HOOK_MEM_WRITE)
from unicorn import ppc_const as reg

import test_hop_peak_lines_gecko as fox_falco  # noqa: E402  The Hop Peak Lines codes' tests and fixtures.
from peak_dashes import DOTS, HOPS, JUMP_DOTS, SHORT_HOP, dashed, dashes  # noqa: E402
groups = fox_falco.groups

_spec = importlib.util.spec_from_file_location('whole_cast_hop_peak_lines', ROOT / 'scripts/whole_cast_hop_peak_lines.py')
numbers = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(numbers)

FOLDER = numbers.FOLDER
STEM = 'whole-cast-hop-peak-lines'
ISO = ROOT / "melee.iso"
HOOK, CALLER = 0x80321900, 0x8016E894  # CrowdSFXManager_Create's first instruction; StartMelee's call to it.
HOOKED_SIZE = 0x50
START_MELEE = (0x8016E730, 0x8016E934)
MARKER = HOOK + 12                     # Inside the stubbed native CrowdSFXManager_Create.
STOP, R13, FIFO = 0x80004000, 0x804DB6A0, 0xCC008000
SCENE, ONLINE_PTR, ONLINE = 0x80479D30, R13 - 0x49E4, 0x80B30000
LINES_AT, DESCS_AT, VERTS_AT = fox_falco.LINES_AT, fox_falco.DESCS_AT, fox_falco.VERTS_AT
LINES_GOBJ, CAMERA = 0x80E00000, 0x80D00000
FIGHTER_GOBJ, FIGHTER = 0x80C00000, 0x80A00000
GX_LINES, WIDTH = 0xA8, 12
MARIO, FOX, FALCON, DK, KIRBY, POPO, NANA, PIKACHU, SAMUS, PUFF = 0, 1, 2, 3, 4, 10, 11, 12, 13, 15
SHEIK, MARTH, ZELDA, FALCO, GANONDORF, ROY = 7, 18, 19, 22, 25, 26
CAST = range(ROY + 1)
DARK, BASE, LIGHT = 0, 1, 2
SUNK = 1.0
STAGES, BLAST = fox_falco.STAGES, fox_falco.BLAST
NATIVES = {
    0x803901F0: 'GObj_Create', 0x8039069C: 'GObj_AddGXLink', 0x80034110: 'Player_GetEntity',
    0x8003241C: 'PlayerBlock_LoadSlotType', 0x80225194: 'Stage_GetExternalID',
    0x80224B50: 'Stage_GetBlastzoneLeft', 0x80224B38: 'Stage_GetBlastzoneRight',
    0x80054ED8: 'GrColl_CheckIfLineEnabled',
    0x8036C244: 'HSD_ClearVtxDesc', 0x80341510: 'GXSetCurrentMtx', 0x8036A288: 'COBJ_GetCurrent',
    0x803695F0: 'COBJ_GetViewingMtx', 0x80341494: 'GXLoadPosMtxImm',
    0x80361A74: 'HSD_StateSetLineWidth', 0x8036199C: 'HSD_SetupRenderMode',
    0x80361BB8: 'HSD_StateSetZMode', 0x8033C414: 'GXSetVtxAttrFmt', 0x8033BF00: 'GXSetVtxDesc',
    0x80361AD8: 'HSD_StateSetCullMode', 0x8033D0DC: 'GXBegin',
}
# A stand-in for CrowdSFXManager_Create from its second instruction: a frame and a marker.
CROWD_REST = bytes.fromhex("90010004 9421FFF0 60000000 80010014 38210010 7C0803A6 4E800020")


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def fpr(n):
    return getattr(reg, f"UC_PPC_REG_FPR{n}")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def word_float(word):
    return struct.unpack(">f", struct.pack(">I", word & 0xFFFFFFFF))[0]


def float_double(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def tables():
    """tables.h's [(short hop, full hop)] and [highest double jump] by kind, {Kirby: [each
    jump in the air's highest], Jigglypuff: [...]}, and {external ID: ([platform lines],
    main floor y)}."""
    text = numbers.TABLES.read_text()
    rows = re.findall(r'^\s*\{([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f\},', text, re.M)
    heights = [(f32(float(a)), f32(float(b))) for a, b, _ in rows]
    highest = [f32(float(c)) for _, _, c in rows]
    multi = re.search(r'multi_heights\[2\]\[MULTI_JUMPS\] = \{(.*?)\n\};', text, re.S)[1]
    multi = dict(zip((KIRBY, PUFF), ([f32(float(v.strip().rstrip('f'))) for v in row.split(',')]
                                     for row in re.findall(r'\{(.*?)\}', multi))))
    stages = {}
    for match in re.finditer(r'^\s*\{(\d+), \{(0x\w+), (0x\w+), (0x\w+)\}, ([-\d.]+)f\},', text, re.M):
        lines = [int(v, 16) for v in match.groups()[1:4] if int(v, 16) != 0xFF]
        stages[int(match[1])] = (lines, f32(float(match[5])))
    assert len(heights) == len(CAST) and len(stages) == 6 and all(len(v) == 5 for v in multi.values())
    return heights, highest, multi, stages


HEIGHTS, HIGHEST, MULTI_HIGHEST, STAGE_TABLE = tables()


def highests(kind):
    """The kind's highest jumps' lines above the floor: its double jump's, or Kirby's and
    Jigglypuff's five jumps in the air's."""
    return MULTI_HIGHEST.get(kind, [HIGHEST[kind]])


def premultiply(rgb):
    return int.from_bytes(bytes([v * 230 // 255 for v in rgb] + [230]), 'big')


def shade(rgb, which):
    """laser_lines.h's ShadedColor, premultiplied."""
    return premultiply([v * 3 // 5 if which == DARK else v + (255 - v) // 2 if which == LIGHT else v for v in rgb])


SKY_BLUE, GRAY, RED = (120, 200, 255), (160, 160, 160), (255, 70, 70)
COLORS = {which: (shade(SKY_BLUE, which), shade(GRAY, which)) for which in (DARK, BASE, LIGHT)}


def code():
    """The code's C2 body, after the 8-byte header, and the hook it's at."""
    gct = (FOLDER / f"{STEM}.gct").read_bytes()
    first, second = struct.unpack_from(">II", gct, 8)
    assert gct[16 + second * 8:] == bytes.fromhex("F0000000 00000000"), "one C2 code"
    return 0x80000000 | (first & 0x1FFFFFF), first >> 24, bytearray(gct[16:16 + second * 8])


def floors(stage, lines, enabled, blast):
    """The main floor across, then each enabled platform in the table's order, on its side
    of the middle or across it, unless it's sunk: (left, right, y, shade)."""
    platforms, main = STAGE_TABLE[stage]
    result = [(blast[0], blast[1], main, DARK)]
    for line in platforms:
        if line not in enabled or line not in lines:
            continue
        (ax, ay), (bx, by) = lines[line]
        ax, ay, bx, by = map(f32, (ax, ay, bx, by))
        y = f32(f32(ay + by) * 0.5)
        if y < f32(main + SUNK):
            continue
        if ax < 0 and bx < 0:
            result.append((blast[0], 0.0, y, BASE))
        elif ax > 0 and bx > 0:
            result.append((0.0, blast[1], y, BASE))
        else:
            result.append((blast[0], blast[1], y, LIGHT))
    return [(f32(left), f32(right), y, which) for left, right, y, which in result]


def expected(kinds, stage, lines, enabled, blast):
    """expected_lines' dashes (src/peak_dashes.h), then expected_tops' dots, each line in its
    jump's (PeakDots)."""
    tops = expected_tops(kinds, stage, lines, enabled, blast)
    return (dashed(expected_lines(kinds, stage, lines, enabled, blast)) +
            dashed([line for line, _ in tops], [pattern for _, pattern in tops]))


def expected_tops(kinds, stage, lines, enabled, blast):
    """Each kind's highest double jump's line (Kirby's and Jigglypuff's five, one for each jump
    in the air), across, over the highest floor, in light red: [((left, right, y, color),
    its dots)]."""
    found = floors(stage, lines, enabled, blast)
    left, right, top = found[0][0], found[0][1], max(y for _, _, y, _ in found)
    return [((left, right, f32(top + line), shade(RED, LIGHT)), JUMP_DOTS[jump])
            for kind in kinds for jump, line in enumerate(highests(kind))]


def expected_lines(kinds, stage, lines, enabled, blast):
    """Each floor's lines: each kind's short hop, then full hop, shaded for the floor."""
    return [(left, right, f32(y + HEIGHTS[kind][hop]), COLORS[which][hop])
            for left, right, y, which in floors(stage, lines, enabled, blast)
            for kind in kinds for hop in (0, 1)]


class Machine:
    def __init__(self, allocation=0x81700000):
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x1800000)
        self.cpu.mem_map(0xCC000000, 0x10000)
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)  # Floating point on.
        self.cpu.reg_write(gpr(1), 0x817F0000)
        self.cpu.reg_write(gpr(2), 0x804DF9E0)
        self.cpu.reg_write(gpr(13), R13)
        self.cpu.mem_write(HOOK, bytes.fromhex("7C0802A6"))
        self.cpu.mem_write(HOOK + 4, CROWD_REST)
        hook, kind, body = code()
        assert (hook, kind) == (HOOK, 0xC2)
        end = allocation + len(body) - 4
        struct.pack_into(">I", body, len(body) - 4, 0x48000000 | ((HOOK + 4 - end) & 0x3FFFFFC))
        self.cpu.mem_write(allocation, bytes(body))
        self.cpu.mem_write(HOOK, struct.pack(">I", 0x48000000 | ((allocation - HOOK) & 0x3FFFFFC)))
        self.allocation, self.size = allocation, len(body)
        self.w(R13 - 0x51E4, LINES_AT)
        self.w(R13 - 0x51E8, VERTS_AT)
        self.created, self.players, self.slot_types = LINES_GOBJ, {}, {}
        self.calls, self.fifo, self.native_ran, self.gx = [], [], None, None
        self.offline()
        self.set_stage(31)
        self.cpu.hook_add(UC_HOOK_CODE, self.native)
        self.cpu.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=FIFO, end=FIFO + 3)

    def w(self, address, value, kind="I"):
        self.cpu.mem_write(address, struct.pack(">" + kind, value))

    def offline(self):
        self.w(SCENE, 0x02000001)  # VS mode (major 2, minor 1).
        self.w(ONLINE_PTR, 0)

    def online(self, local, buffer=True):
        self.w(SCENE, 0x08000002)  # Slippi's online match: major 8, minor 2.
        self.w(ONLINE_PTR, ONLINE if buffer else 0)
        self.cpu.mem_write(ONLINE, bytes([local]))

    def set_stage(self, stage, platforms=None):
        """A stage's live lines: STAGES' platforms, or `platforms`, all enabled."""
        self.stage = stage
        count, lines, _ = STAGES.get(stage, (8, {}, 0))
        self.line_count, self.blast = count, BLAST.get(stage, (-200.0, 200.0))
        for line in range(count):
            self.w(LINES_AT + line * 8, 0)
        self.lines = {}
        for line, ends in (lines if platforms is None else platforms).items():
            self.move(line, *ends)
        self.enabled = set(self.lines)

    def move(self, line, a, b):
        """Put a line's ends where they are now (CollVert.pos_curr), as a moving platform does."""
        desc = DESCS_AT + line * 0x10
        self.w(LINES_AT + line * 8, desc)
        self.cpu.mem_write(desc, struct.pack(">hh", 2 * line, 2 * line + 1))
        for vertex, (x, y) in ((2 * line, a), (2 * line + 1, b)):
            self.cpu.mem_write(VERTS_AT + vertex * 0x18 + 8, struct.pack(">2f", x, y))
        self.lines[line] = (a, b)

    def fighter(self, port, kind, cpu=False, userdata=True):
        gobj, data = FIGHTER_GOBJ + port * 0x100, FIGHTER + port * 0x1000
        self.w(gobj + 0x2C, data if userdata else 0)
        self.w(data + 0x4, kind & 0xFFFFFFFF)
        self.players[port], self.slot_types[port] = gobj, int(cpu)

    def native(self, cpu, address, size, _):
        if address == MARKER:
            self.native_ran = len(self.calls)
            return
        name = NATIVES.get(address)
        if not name:
            return
        args = tuple(cpu.reg_read(gpr(n)) for n in range(3, 8))
        self.calls.append((name, args))
        # Clobber the volatile registers, cr0 and the volatile floats the way a real call may.
        for n in (0, 4, 5, 6, 7, 8, 9, 10, 11, 12):
            cpu.reg_write(gpr(n), 0xDEAD0000 | n)
        for n in range(14):
            cpu.reg_write(fpr(n), 0x7FF8DEAD00000000 | n)
        cpu.reg_write(reg.UC_PPC_REG_CR0, 0)
        if name == 'GObj_Create':
            cpu.reg_write(gpr(3), self.created)
        elif name == 'GObj_AddGXLink':
            self.gx = args[1]
        elif name == 'Player_GetEntity':
            assert args[0] < 6, 'port in range'
            cpu.reg_write(gpr(3), self.players.get(args[0], 0))
        elif name == 'PlayerBlock_LoadSlotType':
            assert args[0] in self.players, 'only asked about a port with a fighter'
            cpu.reg_write(gpr(3), self.slot_types[args[0]])
        elif name == 'Stage_GetExternalID':
            cpu.reg_write(gpr(3), self.stage)
        elif name.startswith('Stage_GetBlastzone'):
            # A single, as the game's getters compute it.
            cpu.reg_write(fpr(1), float_double(f32(self.blast[name == 'Stage_GetBlastzoneRight'])))
        elif name == 'GrColl_CheckIfLineEnabled':
            # The game's own hangs on a line the stage doesn't have.
            assert 0 <= args[0] < self.line_count, f'line {args[0]} on stage {self.stage}'
            cpu.reg_write(gpr(3), int(args[0] in self.enabled))
        elif name == 'COBJ_GetCurrent':
            cpu.reg_write(gpr(3), CAMERA)
        cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))

    def write(self, cpu, access, address, size, value, _):
        self.fifo.append((size, value & (0xFFFFFFFF if size == 4 else 0xFF)))

    def named(self, name):
        return [args for called, args in self.calls if called == name]

    def start(self):
        """StartMelee's call to CrowdSFXManager_Create."""
        self.calls = []
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(HOOK, STOP, count=200000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP

    def draw(self, pass_number=2):
        """The draw callback. Returns its lines' dashes, each (left x, right x, y, color), or None."""
        saved = {n: 0x81000000 + n for n in range(14, 32)}
        saved_fpr = {n: float_double(n + 0.25) for n in range(14, 32)}
        for n, value in saved.items():
            self.cpu.reg_write(gpr(n), value)
        for n, value in saved_fpr.items():
            self.cpu.reg_write(fpr(n), value)
        sp = self.cpu.reg_read(gpr(1))
        self.calls, self.fifo = [], []
        self.cpu.reg_write(gpr(3), LINES_GOBJ)
        self.cpu.reg_write(gpr(4), pass_number)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(self.gx, STOP, count=2000000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP
        assert self.cpu.reg_read(gpr(1)) == sp, 'stack restored'
        for n, value in saved.items():
            assert self.cpu.reg_read(gpr(n)) == value, f'r{n} preserved'
        for n, value in saved_fpr.items():
            assert self.cpu.reg_read(fpr(n)) == value, f'f{n} preserved'
        return self.lines_drawn()

    def lines_drawn(self):
        begins = self.named('GXBegin')
        if not begins:
            assert self.fifo == []
            return None
        assert [a[:3] for a in begins] == [(GX_LINES, 0, begins[0][2])], 'one GX_LINES batch'
        assert [a[:2] for a in self.named('HSD_StateSetLineWidth')] == [(WIDTH, 5)]
        assert [a[:3] for a in self.named('HSD_StateSetZMode')] == [(1, 3, 0)], 'GX_LEQUAL, no depth update'
        sizes = [size for size, _ in self.fifo]
        assert sizes == [4, 4, 4, 1, 1, 1, 1] * (len(sizes) // 7) and len(sizes) % 7 == 0
        words = [value for _, value in self.fifo]
        vertices = []
        for i in range(0, len(words), 7):
            x, y, z = (word_float(w) for w in words[i:i + 3])
            assert z == 0.0
            vertices.append((x, y, (words[i + 3] << 24) | (words[i + 4] << 16) | (words[i + 5] << 8) | words[i + 6]))
        assert len(vertices) == begins[0][2], 'every vertex in the batch'
        lines = []
        for a, b in zip(vertices[::2], vertices[1::2]):
            assert (a[1], a[2]) == (b[1], b[2]), (a, b)  # Level, one color.
            lines.append((a[0], b[0], a[1], a[2]))
        return lines


def started(allocation=0x81700000):
    m = Machine(allocation)
    m.start()
    return m


class HookTests(unittest.TestCase):
    def test_runs_the_crowd_sfx_setup_then_creates_the_lines_object(self):
        for base in [0x80010000, 0x81700000]:
            with self.subTest(base=hex(base)):
                m = Machine(base)
                rng = random.Random(base)
                for i in range(14, 32):
                    m.cpu.reg_write(gpr(i), rng.getrandbits(32))
                    m.cpu.reg_write(fpr(i), float_double(i + 0.5))
                kept = [m.cpu.reg_read(gpr(i)) for i in [2, 13] + list(range(14, 32))]
                kept_fpr = [m.cpu.reg_read(fpr(i)) for i in range(14, 32)]
                sp = m.cpu.reg_read(gpr(1))
                m.start()
                self.assertEqual(m.native_ran, 0)  # The whole native function ran first.
                self.assertEqual([(n, a[:3]) for n, a in m.calls],
                                 [('GObj_Create', (0, 7, 0)), ('GObj_AddGXLink', (LINES_GOBJ, m.gx, 5))])
                self.assertEqual(m.named('GObj_AddGXLink')[0][3], 0)
                self.assertTrue(base <= m.gx < base + m.size)
                self.assertEqual(m.cpu.reg_read(gpr(1)), sp)
                self.assertEqual([m.cpu.reg_read(gpr(i)) for i in [2, 13] + list(range(14, 32))], kept)
                self.assertEqual([m.cpu.reg_read(fpr(i)) for i in range(14, 32)], kept_fpr)
                # The next match gets its own object, with the relocation done once.
                first = m.gx
                m.start()
                self.assertEqual(m.gx, first)
                self.assertEqual(len(m.named('GObj_Create')), 1)
                m.fighter(0, MARTH)
                self.assertEqual(m.draw(), expected([MARTH], 31, m.lines, m.enabled, m.blast))

    def test_failed_gobj_creation_skips_the_draw_link(self):
        m = Machine()
        m.created = 0
        m.start()
        self.assertEqual(m.named('GObj_AddGXLink'), [])
        self.assertEqual(m.native_ran, 0)

    def test_the_hook_is_one_no_other_code_uses(self):
        taken = set()
        for text in (ROOT / 'slippi-gecko-codes').glob('*/*.txt'):
            if text.parent == FOLDER:
                continue
            words = [int(word, 16) for line in text.read_text().splitlines()
                     if line and line[0] not in '$*' for word in line.split()]
            at = 0
            while at < len(words):
                self.assertEqual(words[at] >> 24, 0xC2, text.name)  # Each is one or more C2 codes.
                taken.add(0x80000000 | (words[at] & 0x1FFFFFF))
                at += 2 + 2 * words[at + 1]
        for asm in (ROOT / 'slippi-gecko-codes').rglob('*.asm'):
            match = re.search(r'inserted at ([0-9a-fA-F]{8})', asm.read_text())
            if match:
                taken.add(int(match[1], 16))
        self.assertGreater(len(taken), 35)
        self.assertIn(0x8016E930, taken)  # The Fox and Falco Hop Peak Lines' hooks count.
        self.assertFalse([t for t in taken if HOOK <= t < HOOK + HOOKED_SIZE], 'nothing else in CrowdSFXManager_Create')
        self.assertEqual(code()[0], HOOK)

    def test_text_and_gct_hold_the_same_code(self):
        text = (FOLDER / f"{STEM}.txt").read_text()
        words = [line for line in text.splitlines() if re.fullmatch(r'[0-9A-F]{8} [0-9A-F]{8}', line)]
        body = bytes.fromhex(''.join(words).replace(' ', ''))
        self.assertEqual((FOLDER / f"{STEM}.gct").read_bytes(),
                         bytes.fromhex("00D0C0DE 00D0C0DE") + body + bytes.fromhex("F0000000 00000000"))
        self.assertRegex(text.splitlines()[0], r'^\$Whole Cast Hop Peak Lines v\d+ \(Slippi NTSC 1\.02\)$')


class TableTests(unittest.TestCase):
    def test_the_heights_are_the_events(self):
        # Everyone but Fox, Falco and Samus: src/jump_lines.h's JumpTops short and full hops, which
        # it prints to 4 places. Fox and Falco: their lasers, and Samus her super missile (T11),
        # each one's own Hop Peak Lines code's heights.
        source = (ROOT / 'src/jump_lines.h').read_text()
        rows = re.findall(r'\{([\d.]+)f, ([\d.]+)f, [\d.]+f\}, //', re.search(r'JumpTops\[.*?\{(.*?)\n\};', source, re.S)[1])
        self.assertEqual(len(rows), len(CAST))
        for kind in CAST:
            with self.subTest(kind=kind):
                if kind in (FOX, FALCO, SAMUS):
                    self.assertEqual(HEIGHTS[kind],
                                     fox_falco.heights({FOX: 'Fox', FALCO: 'Falco', SAMUS: 'Samus'}[kind]))
                else:
                    for got, want in zip(HEIGHTS[kind], rows[kind]):
                        self.assertAlmostEqual(got, float(want), delta=.00006)
        # By hand: Fox's B on airborne frames 2 and 8, Falco's 2 and 14, as in Target Practice.
        self.assertEqual(tuple(round(h, 3) for h in HEIGHTS[FOX]), (20.197, 40.827))
        self.assertEqual(tuple(round(h, 3) for h in HEIGHTS[FALCO]), (20.76, 60.82))
        # Samus's short hop rises 1.7 and then 25 * 1.7 - 0.066 * 325 = 21.05, her full hop 2.1 and
        # then 31 * 2.1 - 0.066 * 496 = 32.364, and her cannon is 9.9186 over her feet.
        self.assertAlmostEqual(HEIGHTS[SAMUS][0], 1.7 + 21.05 + 9.9186, delta=.0002)
        self.assertAlmostEqual(HEIGHTS[SAMUS][1], 2.1 + 32.364 + 9.9186, delta=.0002)
        self.assertEqual(HEIGHTS[NANA], HEIGHTS[POPO])
        # The events' line is the laser for Fox and Falco only, and the missile for Samus.
        self.assertIn('return ft->kind == FTKIND_FOX || ft->kind == FTKIND_FALCO;', source)
        self.assertIn('static inline bool JumpLines_Missiles(const FighterData *ft) { return ft->kind == FTKIND_SAMUS; }',
                      source)

    def test_the_stages_are_the_fox_and_falco_codes(self):
        self.assertEqual(STAGE_TABLE, fox_falco.stage_table('Fox'))
        self.assertEqual(set(STAGE_TABLE), set(STAGES))

    def test_the_drawing_is_the_events(self):
        source = (ROOT / 'src/laser_lines.h').read_text()
        self.assertIn('#define PEAK_LINE_WIDTH 12', source)
        self.assertIn('#define SUNK_PLATFORM 1.f', source)
        self.assertIn('#define PEAK_ALPHA 230', source)
        # ShadedColor: 3/5 of each channel over the main floor, halfway to white over the top platform.
        self.assertIn('v = shade == SHADE_DARK ? v * 3 / 5 : shade == SHADE_LIGHT ? v + (255 - v) / 2 : v;', source)
        self.assertIn('rgb[i] = v * PEAK_ALPHA / 255;', source)
        self.assertIn('floors[count++] = (PeakFloor){left, right, ground.Y, SHADE_DARK};', source)
        self.assertIn('side ? SHADE_BASE : SHADE_LIGHT', source)
        # The defaults, Sky Blue and Gray, from LineColors, named in jump_lines.h's LineColorText.
        names = re.findall(r'"([^"]+)"', re.search(r'LineColorText\[TM_TARGETS_LOW_LINE_COUNT\] = \{(.*?)\};',
                                                   (ROOT / 'src/jump_lines.h').read_text(), re.S)[1])[1:]
        rgbs = [tuple(map(int, rgb)) for rgb in re.findall(r'\{(\d+), (\d+), (\d+)\}', re.search(
            r'LineColors\[TM_TARGETS_COLOR_COUNT\]\[3\] = \{(.*?)\n\};', source, re.S)[1])]
        self.assertEqual((rgbs[names.index('Sky Blue')], rgbs[names.index('Gray')]), (SKY_BLUE, GRAY))
        settings = (ROOT / 'src/settings.h').read_text()
        self.assertIn('#define TM_TARGETS_SH_COLOR_DEFAULT (TM_COLOR_SKY_BLUE - TM_COLOR_WHITE)', settings)
        self.assertIn('#define TM_TARGETS_FH_COLOR_DEFAULT (TM_COLOR_GRAY - TM_COLOR_WHITE)', settings)
        # Over the side platforms, Sky Blue and Gray; darker and lighter elsewhere. The Fox and Falco
        # codes' shades.
        self.assertEqual(COLORS[BASE], (fox_falco.SKY_BLUE, fox_falco.GRAY))
        self.assertEqual(COLORS[DARK], (0x406C8AE6, 0x565656E6))
        self.assertEqual(COLORS[LIGHT], (0xA8CCE6E6, 0xBABABAE6))
        # The highest double jump's: the Double Jump Lines default, red, lightened as over the top
        # platform, the Fox and Falco codes' too.
        self.assertEqual(rgbs[names.index('Red')], RED)
        self.assertIn('#define TM_LINE_DOUBLE_JUMP_DEFAULT (TM_COLOR_RED - TM_COLOR_WHITE)', settings)
        self.assertEqual(shade(RED, LIGHT), fox_falco.DJ_LIGHT)
        self.assertIn('JumpLines_DrawDots(ys, 0, lines->highests, dj_color, SHADE_LIGHT);',
                      (ROOT / 'src/jump_lines.h').read_text())

    def test_the_highest_double_jump_is_from_a_full_hops_apex(self):
        # The events' JumpLines.highest: a full hop's apex, then the top of the character in its
        # double jump (JumpTops' third column, Kirby's and Jigglypuff's first jump in the air), or
        # Fox's and Falco's laser or Samus's missile, their own codes' heights.
        source = (ROOT / 'src/jump_lines.h').read_text()
        self.assertIn('lines->highest[0] = FullHopApex(ft) + JumpTops[ft->kind][2];', source)
        self.assertIn('lines->highest[0] = FullHopApex(ft) + lines->dj_rise + blaster->air;', source)
        self.assertIn('lines->highest[0] = FullHopApex(ft) + lines->dj_rise + SAMUS_MISSILE_RISE;', source)
        self.assertEqual(HIGHEST[FOX], fox_falco.highest('Fox'))
        self.assertEqual(HIGHEST[FALCO], fox_falco.highest('Falco'))
        self.assertEqual(HIGHEST[SAMUS], fox_falco.highest('Samus'))
        self.assertEqual((round(HIGHEST[FOX], 3), round(HIGHEST[FALCO], 3)), (81.031, 102.598))
        # Samus: her full hop's 34.464 apex, her double jump's 26.124 rise and her cannon's 9.9186.
        self.assertAlmostEqual(HIGHEST[SAMUS], 34.464 + 26.124 + 9.9186, delta=.0002)
        # By hand: Marth's full hop rises 2.4, then 0.085 less each frame down to 0.02, so its apex is
        # 2.4 + 32.69 = 35.09, and his top reaches 41.67 above where his double jump starts.
        tops = [float(row[2]) for row in re.findall(r'\{([\d.]+)f, ([\d.]+)f, ([\d.]+)f\}, //',
                                                     re.search(r'JumpTops\[.*?\{(.*?)\n\};', source, re.S)[1])]
        self.assertAlmostEqual(HIGHEST[MARTH], 35.09 + tops[MARTH], delta=.0002)
        for kind in CAST:
            with self.subTest(kind=kind):
                self.assertGreater(HIGHEST[kind], HEIGHTS[kind][1])  # Over the full hop's line.
                if kind not in (FOX, FALCO, SAMUS):
                    self.assertGreater(HIGHEST[kind] - tops[kind], 20)  # A full hop's apex.
                    self.assertLess(HIGHEST[kind] - tops[kind], 60)
        self.assertEqual((COLORS[DARK], COLORS[BASE], COLORS[LIGHT]), (fox_falco.DARK, fox_falco.BASE, fox_falco.LIGHT))

    def test_kirby_and_jigglypuff_get_each_jump_in_the_airs(self):
        # The events' JumpLines.highest for them: from a full hop's apex, each jump in the air from
        # the last one's apex, its speed's Rise above where it started, to the top of the
        # character in the next (MultiJumpTops). The first is their highest double jump.
        source = (ROOT / 'src/jump_lines.h').read_text()
        self.assertIn('lines->highest[jump] = apex + tops[jump];', source)
        self.assertIn('apex += Rise(ft->multi_jump_desc->jump_vel_y[jump], ft->attr.gravity);', source)
        multi = re.search(r'MultiJumpTops\[2\]\[JUMP_LINES_MULTI\] = \{(.*?)\n\};', source, re.S)[1]
        for kind, row in zip((KIRBY, PUFF), re.findall(r'\{(.*?)\}', multi)):
            with self.subTest(kind=kind):
                lines, tops = MULTI_HIGHEST[kind], [float(v.strip().rstrip('f')) for v in row.split(',')]
                self.assertEqual(lines[0], HIGHEST[kind])
                self.assertEqual(lines, sorted(lines))
                apex = lines[0] - tops[0]  # The full hop's, under each line by that jump's top.
                rises = [lines[j] - tops[j] - (lines[j - 1] - tops[j - 1]) for j in range(1, 5)]
                self.assertAlmostEqual(apex, {KIRBY: 26.0, PUFF: 20.8}[kind], delta=.0002)
                for rise in rises:
                    self.assertGreater(rise, 10)
                    self.assertLess(rise, 25)
        # By hand: Kirby's first two jumps in the air start at 2 and lose 0.08 a frame, 1.92 + 1.84 +
        # ... + 0.08 = 24 each, from his full hop's apex 26 up.
        self.assertAlmostEqual(MULTI_HIGHEST[KIRBY][1], 26 + 24 + 35.9975, delta=.0002)
        self.assertAlmostEqual(MULTI_HIGHEST[KIRBY][2], 26 + 48 + 29.3190, delta=.0002)


class DrawTests(unittest.TestCase):
    def setUp(self):
        self.m = started()

    def assertLines(self, actual, kinds, stage=None):
        m = self.m
        self.assertEqual(actual, expected(kinds, m.stage if stage is None else stage, m.lines, m.enabled, m.blast))

    def test_every_characters_lines_on_battlefield(self):
        m = self.m
        for kind in CAST:
            with self.subTest(kind=kind):
                m.fighter(0, kind)
                lines = m.draw()
                # Four floors' two, and the highest double jump's (Kirby's and Jigglypuff's five).
                self.assertEqual(len(groups(lines)), 8 + (5 if kind in (KIRBY, PUFF) else 1))
                self.assertLines(lines, [kind])

    def test_marth_on_battlefield_by_hand(self):
        # Marth's top reaches 31.11 over his feet at a short hop's peak and 52.15 at a full hop's.
        m = self.m
        m.fighter(2, MARTH)
        got = [(round(l, 3), round(r, 3), round(y, 3), color) for l, r, y, color in m.draw()]
        dark, base, light = COLORS[DARK], COLORS[BASE], COLORS[LIGHT]
        self.assertEqual(got, dashed([
            (-224, 224, 31.110, dark[0]), (-224, 224, 52.151, dark[1]),     # the main floor, darker
            (-224, 0, 58.310, base[0]), (-224, 0, 79.351, base[1]),         # the left platform, to the middle
            (-224, 224, 85.510, light[0]), (-224, 224, 106.551, light[1]),  # the top one, across, lighter
            (0, 224, 58.310, base[0]), (0, 224, 79.351, base[1]),           # the right one, from the middle
        ]) + dashed([(-224, 224, 131.16, shade(RED, LIGHT))], (DOTS,)))
        # Then the highest double jump, dotted in light red: from his full hop's 35.09 apex, his top
        # reaches 41.67 more, 76.76 over the top platform's 54.4.

    def test_kirbys_jumps_on_battlefield_by_hand(self):
        # Over the top platform's 54.4, Kirby's five jumps in the air from a full hop's peak, each
        # sparser: dots every 1.5, then pairs every 6, threes every 10, fours every 15, fives every 20.
        m = self.m
        m.fighter(0, KIRBY)
        tops = groups(m.draw())[8:]
        self.assertEqual([round(y, 2) for _, y, _ in tops], [116.93, 140.4, 157.72, 171.63, 181.5])
        # Cut to the blast zones at +-224: the fours' group from -225 loses its first dot, and the
        # fives' from 220 its last two.
        self.assertEqual([len(dots) for dots, _, _ in tops], [299, 2 * 75, 3 * 45, 3 + 4 * 29, 5 * 22 + 3])
        self.assertEqual(tops[1][0][:3], [(-222, -221.5), (-220.5, -220), (-216, -215.5)])
        self.assertEqual(tops[4][0][:6], [(-220, -219.5), (-218.5, -218), (-217, -216.5), (-215.5, -215),
                                         (-214, -213.5), (-200, -199.5)])

    def test_fox_and_falco_are_where_their_own_codes_draw(self):
        # The same floors, heights and shades as the Fox and Falco Hop Peak Lines codes.
        m = self.m
        for name, kind in (('Fox', FOX), ('Falco', FALCO)):
            m.players = {}
            m.fighter(0, kind)
            for stage in STAGES:
                with self.subTest(code=name, stage=stage):
                    m.set_stage(stage)
                    lines = m.draw()
                    theirs = fox_falco.expected(name, stage, m.lines, m.enabled, m.blast)
                    self.assertEqual(lines, theirs)
                    self.assertLines(lines, [kind])

    def test_every_legal_stage_draws_each_floors_two_lines(self):
        m = self.m
        counts = {2: 4, 3: 3, 8: 4, 28: 4, 31: 4, 32: 1}
        m.fighter(1, DK)
        for stage in STAGES:
            with self.subTest(stage=stage):
                m.set_stage(stage)
                lines = m.draw()
                self.assertEqual(sorted(args[0] for args in m.named('GrColl_CheckIfLineEnabled')),
                                 sorted(STAGES[stage][1]))
                self.assertEqual(len(groups(lines)), 2 * counts[stage] + 1)
                self.assertLines(lines, [DK])
                # Over the highest floor: the top platform, Stadium's side ones or FD's main floor.
                top = {2: 42.75, 3: 25.0, 8: 42.0, 28: 51.4253, 31: 54.4, 32: 0.0}[stage]
                self.assertAlmostEqual(groups(lines)[-1][1], top + HIGHEST[DK], places=3)

    def test_dream_lands_side_lines_read_apart(self):
        m = self.m
        m.fighter(0, PIKACHU)
        m.set_stage(28)
        lines = groups(m.draw())
        left, right = lines[2], lines[4]  # Lines 0 (left) and 1 (right), in the table's order.
        self.assertEqual((left[0], right[0]), (dashes(-255, 0, SHORT_HOP), dashes(0, 255, SHORT_HOP)))
        self.assertAlmostEqual(right[1] - left[1], 30.2425 - 30.1421, places=4)

    def test_fountains_lines_follow_its_side_platforms_and_go_while_one_is_sunk(self):
        m = self.m
        m.fighter(0, ROY)
        m.set_stage(2)
        for left, right in ((12.375, 27.375), (27.375, 12.375), (19.875, 16.125), (1.5, 22.125)):
            with self.subTest(left=left, right=right):
                m.move(0, (-49.5, left), (-21.0, left))
                m.move(1, (49.5, right), (21.0, right))
                lines = m.draw()
                self.assertEqual([line[1] for line in groups(lines)[2:4]], [f32(left + h) for h in HEIGHTS[ROY]])
                self.assertLines(lines, [ROY])
        # Hidden, the game leaves a side platform 0.375 up, inside the stage: no lines.
        m.move(1, (49.5, 0.375), (21.0, 0.375))
        lines = m.draw()
        self.assertLines(lines, [ROY])
        self.assertEqual(len(groups(lines)), 7)

    def test_a_platform_the_game_turns_off_has_no_lines(self):
        m = self.m
        m.fighter(0, PUFF)
        m.set_stage(3)  # Stadium's transformations turn its base platforms off.
        m.enabled = set()
        lines = m.draw()
        self.assertLines(lines, [PUFF])
        self.assertEqual(len(groups(lines)), 2 + 5)
        # With its platforms gone, the highest jumps come off the main floor.
        self.assertEqual([group[1] for group in groups(lines)[2:]], MULTI_HIGHEST[PUFF])
        m.set_stage(31)
        m.enabled = {2, 4}
        lines = m.draw()
        self.assertLines(lines, [PUFF])
        self.assertEqual(len(groups(lines)), 6 + 5)

    def test_the_lines_reach_the_live_blast_zones(self):
        m = self.m
        m.fighter(0, KIRBY)
        m.set_stage(8)
        m.blast = (-160.25, 190.5)
        lines = m.draw()
        light_red = shade(RED, LIGHT)
        self.assertEqual({(l, r) for l, r, _, c in lines if c != light_red},
                         {d for p in HOPS for l, r in ((-160.25, 190.5), (-160.25, 0), (0, 190.5))
                          for d in dashes(l, r, p)})
        # Kirby's five jumps in the air, each in its own dots, the first dense and the rest in groups.
        self.assertEqual([(l, r) for l, r, _, c in lines if c == light_red],
                         [d for p in JUMP_DOTS for d in dashes(-160.25, 190.5, p)])
        self.assertEqual((len(m.named('Stage_GetBlastzoneLeft')), len(m.named('Stage_GetBlastzoneRight'))), (1, 1))

    def test_only_yours(self):
        m = self.m
        m.fighter(0, FOX, cpu=True)
        self.assertIsNone(m.draw())
        self.assertEqual(m.named('Stage_GetExternalID'), [])  # Nothing of yours: nothing more asked.
        # Offline, every human's, in port order.
        m.fighter(3, FALCON)
        m.fighter(1, MARTH)
        self.assertLines(m.draw(), [MARTH, FALCON])
        self.assertEqual([args[0] for args in m.named('PlayerBlock_LoadSlotType')], [0, 1, 3])
        # Online, only the local player's, whoever else is human.
        m.online(local=3)
        self.assertLines(m.draw(), [FALCON])
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        m.online(local=0)  # The local port is the CPU slot in this setup: still drawn.
        self.assertLines(m.draw(), [FOX])
        m.online(local=5)  # An empty port: nothing.
        self.assertIsNone(m.draw())
        # Without Slippi's buffer, the slot types decide.
        m.online(local=3, buffer=False)
        self.assertLines(m.draw(), [MARTH, FALCON])

    def test_each_character_once(self):
        m = self.m
        m.fighter(0, MARTH)
        m.fighter(2, MARTH)  # Two humans on Marth share his lines.
        self.assertLines(m.draw(), [MARTH])
        m.fighter(4, FOX)
        m.fighter(5, MARTH)
        self.assertLines(m.draw(), [MARTH, FOX])
        for port, kind in enumerate((MARIO, FOX, FALCON, DK, KIRBY, ROY)):  # Six humans, six characters.
            m.fighter(port, kind)
        lines = m.draw()
        self.assertEqual(len(groups(lines)), 4 * 6 * 2 + 6 + 4)  # And each one's highest double jump, Kirby's five.
        self.assertLines(lines, [MARIO, FOX, FALCON, DK, KIRBY, ROY])

    def test_zelda_turning_into_sheik(self):
        m = self.m
        m.fighter(0, ZELDA)
        self.assertLines(m.draw(), [ZELDA])
        m.fighter(0, SHEIK)
        self.assertLines(m.draw(), [SHEIK])

    def test_not_the_cast_or_still_being_set_up_draws_nothing(self):
        m = self.m
        for kind in (27, 28, 29, 32, -1):  # Master Hand, the Wireframes, Sandbag, none.
            with self.subTest(kind=kind):
                m.fighter(0, kind)
                self.assertIsNone(m.draw())
                self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        m.fighter(0, MARTH, userdata=False)
        self.assertIsNone(m.draw())
        self.assertEqual([args[0] for args in m.named('Player_GetEntity')], list(range(6)))
        m.fighter(4, GANONDORF)
        self.assertLines(m.draw(), [GANONDORF])

    def test_other_stages_and_render_passes_draw_nothing(self):
        m = self.m
        m.fighter(0, MARTH)
        for stage in (0, 1, 4, 22, 24, 33, 255):
            with self.subTest(stage=stage):
                m.set_stage(stage)
                self.assertIsNone(m.draw())
                self.assertEqual(m.named('GrColl_CheckIfLineEnabled'), [])  # It hangs on a bad line.
        m.set_stage(31)
        for pass_number in (0, 1, 3):
            with self.subTest(pass_number=pass_number):
                self.assertIsNone(m.draw(pass_number))
                self.assertEqual(m.calls, [])
        self.assertLines(m.draw(), [MARTH])


@unittest.skipUnless(ISO.exists(), "needs a vanilla melee.iso at the repo root")
class IsoTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(ISO, 'rb') as iso:
            cls.numbers = numbers.numbers(iso)
            iso.seek(0x420)
            at = struct.unpack('>I', iso.read(4))[0]
            iso.seek(at)
            header = iso.read(0x100)
            offsets, addresses, sizes = (struct.unpack_from('>18I', header, o) for o in (0, 0x48, 0x90))
            iso.seek(at)
            cls.dol = iso.read(max(o + s for o, s in zip(offsets, sizes)))
        cls.sections = [(o, a, s) for o, a, s in zip(offsets, addresses, sizes) if s]

    def word(self, address):
        for offset, start, size in self.sections:
            if start <= address < start + size:
                return struct.unpack_from('>I', self.dol, offset + address - start)[0]
        raise KeyError(hex(address))

    def test_the_tables_match_the_iso(self):
        self.assertEqual(numbers.TABLES.read_text(), numbers.header(*self.numbers))

    def test_the_hook_replaces_mflr_and_only_start_melee_calls_it(self):
        self.assertEqual(self.word(HOOK), 0x7C0802A6)  # mflr r0
        self.assertEqual(self.word(HOOK + 4), 0x38600016)  # li r3,22: the instruction the stub skips to
        self.assertEqual(self.word(HOOK + HOOKED_SIZE - 4), 0x4E800020)  # It ends there.
        callers = []
        for offset, start, size in self.sections[:7]:  # Text sections.
            for i in range(0, size, 4):
                w = struct.unpack_from('>I', self.dol, offset + i)[0]
                if w >> 26 == 18 and w & 3 == 1:
                    target = (start + i + ((w & 0x3FFFFFC) - (0x4000000 if w & 0x2000000 else 0))) & 0xFFFFFFFF
                    if target == HOOK:
                        callers.append(start + i)
        self.assertEqual(callers, [CALLER])
        # StartMelee doesn't use its return value: the next instruction loads r3.
        self.assertEqual(self.word(CALLER + 4), 0x3C608047)  # lis r3,0x8047
        # And always calls it: no branch in StartMelee jumps over the call.
        for at in range(*START_MELEE, 4):
            w = self.word(at)
            if w >> 26 == 18 and not w & 1:
                target = at + ((w & 0x3FFFFFC) - (0x4000000 if w & 0x2000000 else 0))
            elif w >> 26 == 16 and not w & 1:
                target = at + ((w & 0xFFFC) - (0x10000 if w & 0x8000 else 0))
            else:
                continue
            self.assertFalse(at < CALLER < target, hex(at))

    def test_natives_are_the_maps(self):
        names = {}
        for line in (ROOT / 'GTME01.map').read_text(errors='replace').splitlines():
            parts = line.split(maxsplit=4)
            if len(parts) == 5 and len(parts[0]) == 8:
                names[int(parts[0], 16)] = parts[4]
        self.assertEqual(names.get(HOOK), 'CrowdSFXManager_Create')
        self.assertEqual(names.get(0x80054ED8), 'Line_CheckIfEnabled(r3=LineID)')
        self.assertEqual(names.get(0x80224B50), 'StageInfo_BlastzoneLeftLoad_AddtoXAxisOffset')


SLIPPI_INI = Path(os.environ.get('APPDATA', '')) / 'Slippi Launcher/netplay/Sys/GameSettings/GALE01r2.ini'


@unittest.skipUnless(SLIPPI_INI.is_file(), "needs Slippi Launcher's netplay Dolphin")
class SlippiTests(unittest.TestCase):
    def test_slippis_codes_leave_the_hooked_function_alone(self):
        writes, words, section = [], [], None
        for line in SLIPPI_INI.read_text(encoding='utf-8', errors='replace').splitlines():
            line = line.strip()
            if line.startswith('['):
                section = line
            elif section == '[Gecko]' and not line.startswith('$'):
                match = re.match(r'([0-9A-Fa-f]{8}) ([0-9A-Fa-f]{8})(\s|$)', line)
                if match:
                    words += [int(match[1], 16), int(match[2], 16)]
        at = 0
        while at < len(words):
            kind, value = words[at] >> 24 & 0xFE, words[at + 1]
            writes.append(0x80000000 | (words[at] & 0x1FFFFFF))
            at += 2 + {0xC2: 2 * value, 0xC0: 2 * value, 0x06: 2 * ((value + 7) // 8)}.get(kind, 0)
        self.assertGreater(len(writes), 200)
        self.assertFalse([w for w in writes if HOOK <= w < HOOK + HOOKED_SIZE])


if __name__ == "__main__":
    unittest.main()
