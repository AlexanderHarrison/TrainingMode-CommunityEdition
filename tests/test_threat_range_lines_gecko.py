"""Execute the Threat Range Lines Gecko codes, You and All, in a PowerPC emulator.

python scripts/build_threat_range_lines_gecko.py
python tests/test_threat_range_lines_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported). The
native functions the codes call are stubbed, the fighters are laid out in
memory as the game keeps them, the floors the ground raycast finds are
fixtures, and the GX FIFO writes are recorded, so this checks what the codes
ask the GPU to draw, not the picture. The lines are src/threat_lines.h's, which
Training Mode draws its Threat Lines (All) and (You) with: with devkitPPC, each
code is also run side by side with tests/threat_lines_probe.c (the production
stage overlay) and has to draw the same vertices. With melee.iso at the repo
root, the hook is checked against the disc.
"""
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

FOLDER = ROOT / "slippi-gecko-codes/threat-range-lines"
CODES = {'you': 'threat-range-lines-you', 'all': 'threat-range-lines-all'}
HEADER = ROOT / "src/threat_lines.h"
ISO = ROOT / "melee.iso"
HOOK, CALLER = 0x802F390C, 0x8016E8BC  # InitHUD's first instruction; StartMelee's call to it.
MARKER = HOOK + 12                     # Inside the stubbed native InitHUD.
STOP, R13, FIFO = 0x80004000, 0x804DB6A0, 0xCC008000
SCENE, ONLINE_PTR, ONLINE = 0x80479D30, R13 - 0x49E4, 0x80B10000
LINES_GOBJ, CAMERA = 0x80E00000, 0x80D00000
FIGHTER_GOBJ, FIGHTER = 0x80C00000, 0x80A00000
GX_LINES, WIDTH, TICK, LIFT, VERTICES = 0xA8, 18, 3.0, 1.0, 40  # VERTICES: the most in a batch.
# FighterData (MexTK's fighter.h): kind, state, position, air state, and the dead flag's word and bit.
FT_KIND, FT_STATE, FT_X, FT_Y, FT_AIR, FT_DEAD, DEAD_BIT, FT_SIZE = 0x4, 0x10, 0xB0, 0xB4, 0xE0, 0x221C, 0x40, 0x2530
# Facing, the state's frame, state_var1 (a landing's allow_interrupt) and the normal landing lag.
FT_FACING, FT_FRAME, FT_VAR1, FT_LANDING_LAG = 0x2C, 0x894, 0x2340, 0x1F4
FOX, FALCON, PEACH, POPO, NANA, GANONDORF, ROY = 1, 2, 9, 10, 11, 25, 26
WAIT, JUMPF, FALL, REBIRTHWAIT = 14, 25, 29, 13
DASH, RUN, RUNBRAKE, KNEEBEND, LANDING, LANDINGFALLSPECIAL = 20, 21, 23, 24, 42, 43
# The OSD palette's Yellow, Blue, Cyan, Red and Magenta, premultiplied at 230.
PALETTE = [0xFFF000, 0x4691FF, 0x00FFFF, 0xFF4646, 0xFF50FF]
COLORS = [(((rgb >> 16) * 230 // 255) << 24 | ((rgb >> 8 & 255) * 230 // 255) << 16 |
           ((rgb & 255) * 230 // 255) << 8 | 230) for rgb in PALETTE]
# Battlefield-like floors: the main floor, the side platforms and the top one.
FLOORS = [(-68.4, 68.4, 0.0), (-57.6, -20.0, 27.2), (20.0, 57.6, 27.2), (-18.8, 18.8, 54.4)]
BOTTOM = -140.0
NATIVES = {
    0x803901F0: 'GObj_Create', 0x8039069C: 'GObj_AddGXLink', 0x8003418C: 'Fighter_GetSubcharGObj',
    0x8003241C: 'PlayerBlock_LoadSlotType', 0x80224B80: 'Stage_GetBlastzoneBottom',
    0x8004F008: 'GrColl_RaycastGround',
    0x8036C244: 'HSD_ClearVtxDesc', 0x80341510: 'GXSetCurrentMtx', 0x8036A288: 'COBJ_GetCurrent',
    0x803695F0: 'COBJ_GetViewingMtx', 0x80341494: 'GXLoadPosMtxImm',
    0x80361A74: 'HSD_StateSetLineWidth', 0x8036199C: 'HSD_SetupRenderMode',
    0x80361BB8: 'HSD_StateSetZMode', 0x8033C414: 'GXSetVtxAttrFmt', 0x8033BF00: 'GXSetVtxDesc',
    0x80361AD8: 'HSD_StateSetCullMode', 0x8033D0DC: 'GXBegin',
}
# A stand-in for InitHUD from its second instruction: a frame and a marker.
INIT_HUD_REST = bytes.fromhex("90010004 9421FFF0 60000000 80010014 38210010 7C0803A6 4E800020")


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def fpr(n):
    return getattr(reg, f"UC_PPC_REG_FPR{n}")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def word_float(word):
    return struct.unpack(">f", struct.pack(">I", word & 0xFFFFFFFF))[0]


def double_float(bits):
    return struct.unpack(">d", struct.pack(">Q", bits))[0]


def float_double(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def header_table():
    """src/threat_lines.h's rows, by internal kind: five distances each."""
    rows = re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}, // (.+)',
                      HEADER.read_text())
    return [[f32(float(v)) for v in values] for *values, _ in rows]


TABLE = header_table()


def expected(kind, x, y):
    """ThreatLines_Emit's vertices for a fighter placed at (x, y): the lines
    longest first (a tie in the table's order), then each one's end ticks."""
    sizes = [abs(v) for v in TABLE[kind]]
    order = sorted(range(5), key=lambda line: -sizes[line])
    lines, ticks = [], []
    for line in order:
        lines += [(f32(x - sizes[line]), f32(y), COLORS[line]), (f32(x + sizes[line]), f32(y), COLORS[line])]
        for side in (-1, 1):
            end = f32(x + side * sizes[line])
            ticks += [(end, f32(y), COLORS[line]), (end, f32(y + TICK), COLORS[line])]
    return lines + ticks


def code(which):
    """The code's C2 body, after the 8-byte header, and the hook it's at."""
    gct = (FOLDER / f"{CODES[which]}.gct").read_bytes()
    first, second = struct.unpack_from(">II", gct, 8)
    assert gct[16 + second * 8:] == bytes.fromhex("F0000000 00000000"), "one C2 code"
    return 0x80000000 | (first & 0x1FFFFFF), first >> 24, bytearray(gct[16:16 + second * 8])


class Machine:
    def __init__(self, which, allocation=0x81700000):
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x1800000)
        self.cpu.mem_map(0xCC000000, 0x10000)
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)  # Floating point on.
        self.cpu.reg_write(gpr(1), 0x817F0000)
        self.cpu.reg_write(gpr(2), 0x804DF9E0)
        self.cpu.reg_write(gpr(13), R13)
        self.cpu.mem_write(HOOK, bytes.fromhex("7C0802A6"))
        self.cpu.mem_write(HOOK + 4, INIT_HUD_REST)
        hook, kind, body = code(which)
        assert (hook, kind) == (HOOK, 0xC2)
        end = allocation + len(body) - 4
        struct.pack_into(">I", body, len(body) - 4, 0x48000000 | ((HOOK + 4 - end) & 0x3FFFFFC))
        self.cpu.mem_write(allocation, bytes(body))
        self.cpu.mem_write(HOOK, struct.pack(">I", 0x48000000 | ((allocation - HOOK) & 0x3FFFFFC)))
        self.allocation, self.size = allocation, len(body)
        self.created, self.players, self.slot_types = LINES_GOBJ, {}, {}
        self.floors, self.bottom = list(FLOORS), BOTTOM
        self.calls, self.fifo, self.native_ran, self.gx, self.rays = [], [], None, None, []
        self.offline()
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

    def fighter(self, port, kind, x, y, air=False, state=WAIT, dead=False, cpu=False, which=0,
                facing=1.0, frame=0.0, interruptible=False, landing_lag=4.0):
        """A port's main fighter; which=1 lays out a second fighter for the slot."""
        gobj, data = FIGHTER_GOBJ + (port * 2 + which) * 0x100, FIGHTER + (port * 2 + which) * 0x3000
        self.cpu.mem_write(data, bytes(FT_SIZE))
        self.w(gobj + 0x2C, data)
        self.w(data + FT_KIND, kind, "i")
        self.w(data + FT_STATE, state, "i")
        self.cpu.mem_write(data + FT_X, struct.pack(">2f", x, y))
        self.w(data + FT_AIR, int(air))
        self.w(data + FT_DEAD, DEAD_BIT if dead else 0)
        self.cpu.mem_write(data + FT_FACING, struct.pack(">f", facing))
        self.cpu.mem_write(data + FT_FRAME, struct.pack(">f", frame))
        self.w(data + FT_VAR1, int(interruptible))
        self.cpu.mem_write(data + FT_LANDING_LAG, struct.pack(">f", landing_lag))
        self.players[port], self.slot_types[port] = gobj, int(cpu)

    def remove(self, port):
        self.players.pop(port, None)

    def native(self, cpu, address, size, _):
        args = tuple(cpu.reg_read(gpr(n)) for n in range(3, 11))
        floats = tuple(double_float(cpu.reg_read(fpr(n))) for n in range(1, 6))
        if address == MARKER:
            self.native_ran = len(self.calls)
            return
        name = NATIVES.get(address)
        if not name:
            return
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
        elif name == 'Fighter_GetSubcharGObj':
            assert args[0] < 6, 'port in range'
            cpu.reg_write(gpr(3), self.players.get(args[0], 0) if args[1] == 0 else 0)
        elif name == 'PlayerBlock_LoadSlotType':
            assert args[0] in self.players, 'only asked about a port with a fighter'
            cpu.reg_write(gpr(3), self.slot_types[args[0]])
        elif name == 'Stage_GetBlastzoneBottom':
            cpu.reg_write(fpr(1), float_double(self.bottom))
        elif name == 'GrColl_RaycastGround':
            self.rays.append((args, floats))
            from_x, from_y, to_x, to_y = floats[:4]
            found = None
            for x0, x1, y in self.floors:  # The fixtures are flat: the highest floor crossed going down.
                if x0 <= from_x <= x1 and to_y <= y <= from_y and (found is None or y > found):
                    found = y
            if found is None:
                cpu.reg_write(gpr(3), 0)
            else:
                cpu.mem_write(args[0], struct.pack(">3f", from_x, found, 0.0))
                cpu.reg_write(gpr(3), 1)
        elif name == 'COBJ_GetCurrent':
            cpu.reg_write(gpr(3), CAMERA)
        cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))

    def write(self, cpu, access, address, size, value, _):
        self.fifo.append((size, value & (0xFFFFFFFF if size == 4 else 0xFF)))

    def named(self, name):
        return [args for called, args in self.calls if called == name]

    def start(self, argument=0x804D6000):
        """StartMelee's call to InitHUD."""
        self.calls = []
        self.cpu.reg_write(gpr(3), argument)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(HOOK, STOP, count=200000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP

    def draw(self, pass_number=2):
        saved = {n: 0x81000000 + n for n in range(14, 32)}
        saved_fpr = {n: float_double(n + 0.25) for n in range(14, 32)}
        for n, value in saved.items():
            self.cpu.reg_write(gpr(n), value)
        for n, value in saved_fpr.items():
            self.cpu.reg_write(fpr(n), value)
        sp = self.cpu.reg_read(gpr(1))
        self.calls, self.fifo, self.rays = [], [], []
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
        return self.batches()

    def batches(self):
        """Each GXBegin's vertices, (x, y, color), after checking the batch's state."""
        begins = self.named('GXBegin')
        assert [a[:2] for a in self.named('HSD_StateSetLineWidth')] == [(WIDTH, 5)] * len(begins)
        assert [a[:3] for a in self.named('HSD_StateSetZMode')] == [(0, 7, 0)] * len(begins), 'depth testing off'
        sizes = [size for size, _ in self.fifo]
        assert sizes == [4, 4, 4, 1, 1, 1, 1] * (len(sizes) // 7) and len(sizes) % 7 == 0
        words = [value for _, value in self.fifo]
        vertices = []
        for i in range(0, len(words), 7):
            x, y, z = (word_float(w) for w in words[i:i + 3])
            assert z == 0.0
            vertices.append((x, y, (words[i + 3] << 24) | (words[i + 4] << 16) | (words[i + 5] << 8) | words[i + 6]))
        result = []
        for shape, fmt, count, *_ in begins:
            assert (shape, fmt) == (GX_LINES, 0) and 0 < count <= VERTICES and count % 2 == 0
            result.append(vertices[:count])
            vertices = vertices[count:]
        assert vertices == [], 'every vertex in a batch'
        return result


def started(which, allocation=0x81700000):
    m = Machine(which, allocation)
    m.start()
    return m


class HookTests(unittest.TestCase):
    def test_runs_init_hud_then_creates_the_lines_object(self):
        for which in CODES:
            for base in [0x80010000, 0x81700000]:
                with self.subTest(code=which, base=hex(base)):
                    m = Machine(which, base)
                    rng = random.Random(base)
                    for i in range(14, 32):
                        m.cpu.reg_write(gpr(i), rng.getrandbits(32))
                        m.cpu.reg_write(fpr(i), float_double(i + 0.5))
                    kept = [m.cpu.reg_read(gpr(i)) for i in [2, 13] + list(range(14, 32))]
                    kept_fpr = [m.cpu.reg_read(fpr(i)) for i in range(14, 32)]
                    sp = m.cpu.reg_read(gpr(1))
                    m.start()
                    self.assertEqual(m.native_ran, 0)  # The whole native InitHUD ran first.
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

    def test_failed_gobj_creation_skips_the_draw_link(self):
        for which in CODES:
            with self.subTest(code=which):
                m = Machine(which)
                m.created = 0
                m.start()
                self.assertEqual(m.named('GObj_AddGXLink'), [])
                self.assertEqual(m.native_ran, 0)

    def test_both_codes_share_a_hook_no_other_code_uses(self):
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
        self.assertIn(0x80021A18, taken)  # The C codes' hooks count: Air Dodge Ledge Lines'.
        self.assertFalse([t for t in taken if HOOK <= t < HOOK + 0x158], 'nothing else in InitHUD')
        self.assertEqual({code(which)[0] for which in CODES}, {HOOK})

    def test_text_and_gct_hold_the_same_code(self):
        for which, stem in CODES.items():
            with self.subTest(code=which):
                text = (FOLDER / f"{stem}.txt").read_text()
                words = [line for line in text.splitlines() if re.fullmatch(r'[0-9A-F]{8} [0-9A-F]{8}', line)]
                body = bytes.fromhex(''.join(words).replace(' ', ''))
                self.assertEqual((FOLDER / f"{stem}.gct").read_bytes(),
                                 bytes.fromhex("00D0C0DE 00D0C0DE") + body + bytes.fromhex("F0000000 00000000"))
                name = 'You' if which == 'you' else 'All'
                self.assertRegex(text.splitlines()[0],
                                 rf'^\$Threat Range Lines \({name}\) v\d+ \(Slippi NTSC 1\.02\) \[Tyro\]$')
                self.assertIn('*Enable only one Threat Range Lines code.', text.splitlines())


class DrawTests(unittest.TestCase):
    def assertLines(self, batch, kind, x, y):
        want = expected(kind, x, y)
        self.assertEqual(len(batch), len(want))
        for got, wanted in zip(batch, want):
            self.assertEqual(got[2], wanted[2])
            self.assertAlmostEqual(got[0], wanted[0], places=4)
            self.assertAlmostEqual(got[1], wanted[1], places=4)

    def test_a_grounded_fighter_s_lines_are_at_its_feet_longest_first_with_end_ticks(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 12.5, 3.25)
                (batch,) = m.draw()
                self.assertLines(batch, FOX, 12.5, 3.25)
                # Fox: full hop forward, short hop forward, short hop back, dash, full hop back.
                self.assertEqual([v[2] for v in batch[:10:2]], [COLORS[i] for i in (4, 2, 1, 0, 3)])
                self.assertEqual(m.rays, [])  # The ground needs no ray.

    def test_every_character(self):
        for which in CODES:
            m = started(which)
            for kind in range(ROY + 1):
                with self.subTest(code=which, kind=kind):
                    m.fighter(2, kind, -5.0, 0.0)
                    (batch,) = m.draw()
                    self.assertLines(batch, kind, -5.0, 0.0)

    def test_in_the_air_they_keep_the_takeoff_x_and_sit_on_the_floor_under_the_fighter(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, -30.0, 0.0)
                m.draw()
                for x, y, floor in ((-35, 10, 0), (-40, 30, 27.2), (-10, 40, 0), (-5, 60, 54.4), (30, 5, 0),
                                    (-100, 10, 0), (-50, 40, 27.2), (-90, 20, 27.2)):
                    m.fighter(0, FOX, x, y, air=True, state=JUMPF)
                    (batch,) = m.draw()
                    self.assertLines(batch, FOX, -30.0, floor)
                    (args, floats), = m.rays
                    # Straight down from just above its feet to the bottom blast zone, as Training Mode's.
                    self.assertEqual(floats[:4], (f32(x), f32(y + LIFT), f32(x), BOTTOM))
                    self.assertEqual((args[4], args[5], args[6], args[7]), (0xFFFFFFFF,) * 3 + (0,))
                m.fighter(0, FOX, 40.0, f32(27.2))  # Landing on a platform puts them there.
                (batch,) = m.draw()
                self.assertLines(batch, FOX, 40.0, f32(27.2))

    def test_starting_in_the_air_waits_for_a_floor_under_the_fighter(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, -100.0, 30.0, air=True, state=JUMPF)
                self.assertEqual(m.draw(), [])
                m.fighter(0, FOX, -60.0, 30.0, air=True, state=JUMPF)
                (batch,) = m.draw()
                self.assertLines(batch, FOX, -60.0, 0.0)

    def test_dead_or_reviving_fighters_and_kinds_outside_the_table_have_none(self):
        for which in CODES:
            m = started(which)
            for kind, state, dead in ((FOX, WAIT, True), (FOX, REBIRTHWAIT, False), (FOX, 0, False),
                                      (27, WAIT, False), (32, WAIT, False), (-1, WAIT, False)):
                with self.subTest(code=which, kind=kind, state=state, dead=dead):
                    m.fighter(0, kind, 0.0, 80.0, air=True, state=state, dead=dead)
                    self.assertEqual(m.draw(), [])
            m.fighter(0, FOX, 5.0, 60.0, air=True, state=FALL)  # Off the revival platform: where it is now.
            (batch,) = m.draw()
            self.assertLines(batch, FOX, 5.0, f32(54.4))

    def test_another_fighter_in_the_slot_starts_over(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 10.0, 0.0)
                m.draw()
                m.fighter(0, PEACH, 30.0, 30.0, air=True, state=JUMPF, which=1)
                (batch,) = m.draw()
                self.assertLines(batch, PEACH, 30.0, f32(27.2))

    def test_each_port_s_main_fighter_never_nana(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, -20.0, 0.0)
                m.fighter(2, POPO, 10.0, 0.0)
                m.fighter(5, GANONDORF, 30.0, f32(27.2))
                batches = m.draw()
                self.assertEqual(len(batches), 3)
                self.assertLines(batches[1], POPO, 10.0, 0.0)
                self.assertEqual([a[:2] for a in m.named('Fighter_GetSubcharGObj')], [(p, 0) for p in range(6)])

    def test_you_draws_only_yours(self):
        m = started('you')
        m.fighter(0, FOX, -20.0, 0.0, cpu=True)
        self.assertEqual(m.draw(), [])
        # Offline, every human's, in port order.
        m.fighter(3, FALCON, 20.0, 0.0)
        m.fighter(1, PEACH, 0.0, 0.0)
        batches = m.draw()
        self.assertEqual(len(batches), 2)
        self.assertLines(batches[0], PEACH, 0.0, 0.0)
        self.assertLines(batches[1], FALCON, 20.0, 0.0)
        # Online, only the local player's, whoever else is human.
        m.online(local=3)
        (batch,) = m.draw()
        self.assertLines(batch, FALCON, 20.0, 0.0)
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        m.online(local=0)  # The local port is the CPU slot in this setup: still drawn.
        (batch,) = m.draw()
        self.assertLines(batch, FOX, -20.0, 0.0)
        # Without Slippi's buffer, the slot types decide.
        m.online(local=3, buffer=False)
        self.assertEqual(len(m.draw()), 2)

    def test_all_draws_every_fighter_online_too(self):
        m = started('all')
        m.fighter(0, FOX, -20.0, 0.0, cpu=True)
        m.fighter(3, FALCON, 20.0, 0.0)
        for online in (False, True):
            with self.subTest(online=online):
                if online:
                    m.online(local=3)
                batches = m.draw()
                self.assertEqual(len(batches), 2)
                self.assertLines(batches[0], FOX, -20.0, 0.0)
                self.assertLines(batches[1], FALCON, 20.0, 0.0)
                self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])

    def test_a_port_that_stops_showing_forgets_its_lines(self):
        m = started('you')
        m.fighter(0, FOX, 10.0, 0.0)
        m.draw()
        m.fighter(0, FOX, 30.0, 40.0, air=True, state=JUMPF)
        m.online(local=1)  # Not yours now: forgotten.
        self.assertEqual(m.draw(), [])
        m.offline()
        (batch,) = m.draw()
        self.assertLines(batch, FOX, 30.0, f32(27.2))  # Placed again where Fox is.

    def test_a_new_match_forgets_where_they_were(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 10.0, 0.0)
                m.draw()
                m.fighter(0, FOX, 30.0, 40.0, air=True, state=JUMPF)
                m.start()
                (batch,) = m.draw()
                self.assertLines(batch, FOX, 30.0, f32(27.2))

    def test_other_render_passes_and_no_fighters_draw_nothing(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 0.0, 0.0)
                for pass_number in (0, 1):
                    self.assertEqual(m.draw(pass_number), [])
                    self.assertEqual(m.calls, [])
                self.assertEqual(len(m.draw()), 1)
                m.remove(0)
                self.assertEqual(m.draw(), [])
                self.assertEqual(len(m.named('Fighter_GetSubcharGObj')), 6)

    def test_drawing_twice_in_a_frame_changes_nothing(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 10.0, 0.0)
                m.draw()
                m.fighter(0, FOX, 30.0, 40.0, air=True, state=JUMPF)
                first = m.draw()
                self.assertEqual(m.draw(), first)

    def test_a_wavedash_slides_across_the_lines_until_it_s_actionable(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 0.0, 0.0, state=KNEEBEND)
                m.draw()
                m.fighter(0, FOX, 12.0, 0.0, state=LANDINGFALLSPECIAL, frame=8.0)
                self.assertLines(m.draw()[0], FOX, 0.0, 0.0)
                m.fighter(0, FOX, 13.0, 0.0)
                self.assertLines(m.draw()[0], FOX, 13.0, 0.0)

    def test_a_dash_eats_the_front_half_and_a_run_drops_the_back(self):
        dash = abs(TABLE[FOX][0])
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 0.0, 0.0, state=DASH)
                m.draw()
                m.fighter(0, FOX, 8.0, 0.0, state=DASH)
                yellow = [v[0] for v in m.draw()[0] if v[2] == COLORS[0]]
                self.assertEqual(yellow, [f32(-dash), 0.0, 8.0, f32(dash)] + [f32(-dash)] * 2 + [f32(dash)] * 2)
                m.fighter(0, FOX, 30.0, 0.0, state=RUN)
                batch = m.draw()[0]
                self.assertNotIn(COLORS[0], [v[2] for v in batch])  # The dash line: no back, and eaten.
                self.assertTrue(all(v[0] >= 30.0 for v in batch))
                m.fighter(0, FOX, 60.0, 0.0, state=RUN)
                self.assertEqual(m.draw(), [])  # Past every line's front: no batch at all.


def probe():
    """Training Mode's stage overlay in its probe, or None without devkitPPC."""
    try:
        import test_threat_lines
        test_threat_lines.build()
        return test_threat_lines
    except (OSError, ImportError, Exception):
        return None


class SameAsTrainingModeTests(unittest.TestCase):
    """Each code and the production overlay through the same match: the same
    vertices, batch for batch."""

    @classmethod
    def setUpClass(cls):
        cls.tl = probe()
        if cls.tl is None:
            raise unittest.SkipTest("needs devkitPPC for tests/threat_lines_probe.c")

    def run_both(self, which, flags):
        tl = self.tl
        iso = tl.Machine()
        iso.fn("TestSet", 0, flags)
        gecko = started(which)
        # Fox (human) and a CPU Peach: a jump over a platform, a landing on it and its lag, walking off,
        # then a dash, a run past every line's front, a wavedash out of a dash and its slide.
        left = {'facing': -1.0}
        steps = [
            ((0, FOX, -30.0, 0.0, False, WAIT), (1, PEACH, 30.0, 0.0, False, WAIT)),
            ((0, FOX, -35.0, 12.0, True, JUMPF), (1, PEACH, 35.0, 12.0, True, JUMPF)),
            ((0, FOX, -40.0, 30.0, True, JUMPF), (1, PEACH, 40.0, 30.0, True, JUMPF)),
            ((0, FOX, -45.0, f32(27.2), False, LANDING, {'frame': 2.0, 'interruptible': True}),
             (1, PEACH, 45.0, f32(27.2), False, LANDING, {'frame': 2.0, 'interruptible': True})),
            ((0, FOX, -46.0, f32(27.2), False, WAIT), (1, PEACH, 46.0, f32(27.2), False, WAIT)),
            ((0, FOX, -60.0, 20.0, True, FALL), (1, PEACH, 60.0, 20.0, True, FALL)),
            ((0, FOX, -80.0, 5.0, True, FALL), (1, PEACH, 80.0, 5.0, True, FALL)),
            ((0, FOX, -10.0, 70.0, True, FALL), (1, PEACH, 10.0, 70.0, True, FALL)),
            ((0, FOX, -30.0, 0.0, False, WAIT), (1, PEACH, 30.0, 0.0, False, WAIT)),
            ((0, FOX, -30.0, 0.0, False, DASH), (1, PEACH, 30.0, 0.0, False, DASH, left)),
            ((0, FOX, -20.0, 0.0, False, DASH), (1, PEACH, 20.0, 0.0, False, DASH, left)),
            ((0, FOX, 0.0, 0.0, False, RUN), (1, PEACH, 0.0, 0.0, False, RUN, left)),
            ((0, FOX, 30.0, 0.0, False, RUNBRAKE), (1, PEACH, -50.0, 0.0, False, RUNBRAKE, left)),
            ((0, FOX, 31.0, 0.0, False, WAIT), (1, PEACH, -51.0, 0.0, False, WAIT, left)),
            ((0, FOX, 31.0, 0.0, False, DASH), (1, PEACH, -51.0, 0.0, False, DASH)),
            ((0, FOX, 33.0, 0.0, False, KNEEBEND), (1, PEACH, -48.0, 0.0, False, KNEEBEND)),
            ((0, FOX, 40.0, 0.0, False, LANDINGFALLSPECIAL), (1, PEACH, -40.0, 0.0, False, LANDINGFALLSPECIAL)),
            ((0, FOX, 44.0, 0.0, False, WAIT), (1, PEACH, -36.0, 0.0, False, WAIT)),
        ]
        for step in steps:
            for port, kind, x, y, air, state, *more in step:
                cpu = port == 1
                iso.fighter(port, kind, x, y, air=air, state=state, cpu=cpu, **(more[0] if more else {}))
                gecko.fighter(port, kind, x, y, air=air, state=state, cpu=cpu, **(more[0] if more else {}))
            want = [[(vx, vy, int.from_bytes(bytes(rgba), 'big')) for vx, vy, _, rgba in vertices]
                    for *_, vertices in iso.draws()]
            self.assertEqual(gecko.draw(), want, step)
        return len(want)

    def test_all_is_threat_lines_all(self):
        self.assertEqual(self.run_both('all', 1 << 18), 2)

    def test_you_is_threat_lines_you(self):
        self.assertEqual(self.run_both('you', 1 << 19), 1)


SLIPPI_INI = Path(os.environ.get('APPDATA', '')) / 'Slippi Launcher/netplay/Sys/GameSettings/GALE01r2.ini'


@unittest.skipUnless(SLIPPI_INI.is_file(), "needs Slippi Launcher's netplay Dolphin")
class SlippiTests(unittest.TestCase):
    def test_slippis_codes_leave_init_hud_alone(self):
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
        self.assertFalse([w for w in writes if HOOK <= w < HOOK + 0x158])


@unittest.skipUnless(ISO.exists(), "melee.iso is not at the repo root")
class DiscTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(ISO, 'rb') as iso:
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

    def test_the_hook_replaces_mflr_and_only_start_melee_calls_it(self):
        self.assertEqual(self.word(HOOK), 0x7C0802A6)  # mflr r0
        self.assertEqual(self.word(HOOK + 4), 0x388DA0E0)  # the instruction the stub skips to
        callers = []
        for offset, start, size in self.sections[:7]:  # Text sections.
            for i in range(0, size, 4):
                w = struct.unpack_from('>I', self.dol, offset + i)[0]
                if w >> 26 == 18 and w & 3 == 1:
                    target = (start + i + ((w & 0x3FFFFFC) - (0x4000000 if w & 0x2000000 else 0))) & 0xFFFFFFFF
                    if target == HOOK:
                        callers.append(start + i)
        self.assertEqual(callers, [CALLER])
        # Unconditionally, and StartMelee doesn't use its return value: the next instruction loads r3.
        self.assertEqual(self.word(CALLER + 4), 0x386000FF)
        self.assertEqual(self.word(CALLER - 4) >> 26, 18)  # A bl (Camera_CorrectPosition), not a branch around it.

    def test_natives_are_the_maps(self):
        names = {}
        for line in (ROOT / 'GTME01.map').read_text(errors='replace').splitlines():
            parts = line.split(maxsplit=4)
            if len(parts) == 5 and len(parts[0]) == 8:
                names[int(parts[0], 16)] = parts[4]
        self.assertEqual(names.get(HOOK), 'InitHUD')
        link = {}
        for line in (ROOT / 'MexTK/melee.link').read_text().splitlines():
            address, _, name = line.partition(':')
            link[name.strip()] = int(address, 16)
        for name, address in (('Fighter_GetSubcharGObj', 0x8003418C), ('Fighter_GetSlotType', 0x8003241C),
                              ('GrColl_RaycastGround', 0x8004F008), ('Stage_GetBlastzoneBottom', 0x80224B80),
                              ('HSD_StateSetLineWidth', 0x80361A74)):
            self.assertEqual(link[name], address, name)


if __name__ == "__main__":
    unittest.main()
