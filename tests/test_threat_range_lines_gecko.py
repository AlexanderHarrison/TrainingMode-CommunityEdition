"""Execute the Threat Range Lines Gecko codes, You, Opponents and All, in a PowerPC emulator.

python scripts/build_threat_range_lines_gecko.py
python tests/test_threat_range_lines_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported). The
native functions the codes call are stubbed, the fighters (with their
attributes from melee.iso), the stage's collision and PlCo's common data are
laid out in memory as the game keeps them, and the GX FIFO writes are recorded,
so this checks what the codes ask the GPU to draw, not the picture. The lines
are src/threat_lines.h's, which Training Mode draws its Threat Lines (You) and
(Opps) with: each draw is checked against tests/test_threat_lines.py's
Mirror, and with devkitPPC each code is also run side by side with
tests/threat_lines_probe.c (the production stage overlay) and has to draw the
same vertices. The drawing tests need melee.iso at the repo root, and with it
the hook is checked against the disc.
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
import test_threat_lines as tl

FOLDER = ROOT / "slippi-gecko-codes/threat-range-lines"
CODES = {'you': 'threat-range-lines-you', 'opponents': 'threat-range-lines-opponents',
         'all': 'threat-range-lines-all'}
NAMES = {'you': 'You', 'opponents': 'Opponents', 'all': 'All'}
ISO = ROOT / "melee.iso"
HOOK, CALLER = 0x802F390C, 0x8016E8BC  # InitHUD's first instruction; StartMelee's call to it.
MARKER = HOOK + 12                     # Inside the stubbed native InitHUD.
STOP, R13, FIFO = 0x80004000, 0x804DB6A0, 0xCC008000
SCENE, ONLINE_PTR, ONLINE = 0x80479D30, R13 - 0x49E4, 0x80B10000
LINES_GOBJ, CAMERA = 0x80E00000, 0x80D00000
FIGHTER_GOBJ, FIGHTER = 0x80C00000, 0x80A00000
GX_LINES, WIDTH, OUTLINE_WIDTH = 0xA8, 18, 36
# FighterData (MexTK's fighter.h): kind, state, position, air state, and the dead flag's word and bit.
FT_KIND, FT_STATE, FT_X, FT_Y, FT_AIR, FT_DEAD, DEAD_BIT, FT_SIZE = 0x4, 0x10, 0xB0, 0xB4, 0xE0, 0x221C, 0x40, 0x2530
# Facing, the state's frame, state_var1 (a landing's allow_interrupt), the normal landing lag, the
# common attributes (walk_initial_velocity first) and coll_data.ground_index.
FT_FACING, FT_FRAME, FT_VAR1, FT_LANDING_LAG, FT_ATTR, FT_GROUND = 0x2C, 0x894, 0x2340, 0x1F4, 0x110, 0x83C
FT_SPEED = 0xEC  # phys.self_vel_ground.X: a run's lines go from its ground speed.
FOX, FALCON, PEACH, POPO, NANA, GANONDORF, ROY = 1, 2, 9, 10, 11, 25, 26
WAIT, JUMPF, FALL, REBIRTHWAIT, DAMAGEHI1, PASSIVE = 14, 25, 29, 13, 75, 199
DASH, RUN, RUNBRAKE, KNEEBEND, LANDING, LANDINGFALLSPECIAL = 20, 21, 23, 24, 42, 43
# The stage's collision, through the game's pointers (MexTK's collision.h): stc_colldata
# (CollDataStage: vert_num 0x4, lines 0x8, line_num 0xC), stc_collline (CollLine, 8 bytes, its
# desc first), stc_collvert (CollVert, 0x18 bytes, pos_curr at 0x8); and stc_ftcommon, PlCo's
# common data (the drop's speed at 0x46C, and the friction multiplier above walking speed and the
# air dodge's speed, decay and landing lag at 0x6C, 0x338, 0x33C and 0x344, which a run's lines use).
COLLDATA_PTR, COLLLINE_PTR, COLLVERT_PTR, FTCOMMON_PTR = R13 - 0x51EC, R13 - 0x51E4, R13 - 0x51E8, R13 - 0x514C
COLLDATA, DESCS, LINES, VERTS, FTCOMMON = 0x80B20000, 0x80B21000, 0x80B22000, 0x80B23000, 0x80B24000
LINE_ENABLED = 0x80054ED8  # GrColl_CheckIfLineEnabled.
NATIVES = {
    0x803901F0: 'GObj_Create', 0x8039069C: 'GObj_AddGXLink', 0x8003418C: 'Fighter_GetSubcharGObj',
    0x8003241C: 'PlayerBlock_LoadSlotType', LINE_ENABLED: 'GrColl_CheckIfLineEnabled',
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


def rgba(line):
    return rgba_of(tl.color(line))


def rgba_of(color):
    """An (r, g, b, a) or a word's color as a word."""
    if isinstance(color, int):
        color = (color >> 24, color >> 16 & 255, color >> 8 & 255, color & 255)
    r, g, b, a = color
    return r << 24 | g << 16 | b << 8 | a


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
        self.calls, self.fifo, self.native_ran, self.gx = [], [], None, None
        self.offline()
        self.w(COLLDATA_PTR, COLLDATA)
        self.w(COLLLINE_PTR, LINES)
        self.w(COLLVERT_PTR, VERTS)
        self.w(FTCOMMON_PTR, FTCOMMON)
        self.pass_speed(-0.5)
        common = tl.iso_data()[1]
        for offset, name in ((0x6C, "above_walk"), (0x338, "dodge_speed"), (0x33C, "dodge_decay"),
                             (0x344, "dodge_landing")):
            self.cpu.mem_write(FTCOMMON + offset, struct.pack(">f", common[name]))
        self.lines(tl.STAGE)
        for address in (MARKER, *NATIVES):  # Only where the stubs are: a hook on every instruction is slow.
            self.cpu.hook_add(UC_HOOK_CODE, self.native, begin=address, end=address)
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

    def lines(self, stage):
        """The stage's lines, as tests/test_threat_lines.py's STAGE has them: each its own two
        vertices, its flags in its desc (a floor 0xD 0x01, disabled 0xD 0x10, a platform 0xE
        0x01), and switched off where GrColl_CheckIfLineEnabled says so."""
        self.stage, self.enabled = stage, []
        self.cpu.mem_write(COLLDATA, struct.pack(">4I", 0, 2 * len(stage), DESCS, len(stage)))
        for i, (x0, y0, x1, y1, how, prev, nxt) in enumerate(stage):
            flags = (0x01 if how & tl.FLOOR else 0x08) | (0x10 if how & tl.DISABLED else 0)
            self.cpu.mem_write(DESCS + 0x10 * i, struct.pack(">6h4B", 2 * i, 2 * i + 1, prev, nxt, -1, -1,
                                                             0, flags, 1 if how & tl.PLATFORM else 0, 0))
            self.w(LINES + 8 * i, DESCS + 0x10 * i)
            self.cpu.mem_write(VERTS + 0x18 * 2 * i + 8, struct.pack(">2f", x0, y0))
            self.cpu.mem_write(VERTS + 0x18 * (2 * i + 1) + 8, struct.pack(">2f", x1, y1))
            self.enabled.append(not how & tl.OFF)

    def pass_speed(self, vy):
        self.cpu.mem_write(FTCOMMON + 0x46C, struct.pack(">f", vy))

    def fighter(self, port, kind, x, y, air=False, state=WAIT, dead=False, cpu=False, which=0,
                facing=1.0, frame=0.0, interruptible=False, landing_lag=4.0, ground=None, speed=0.0):
        """A port's main fighter; which=1 lays out a second fighter for the slot. ground: the
        floor line it stands on, or the one under it; speed: its ground speed."""
        gobj, data = FIGHTER_GOBJ + (port * 2 + which) * 0x100, FIGHTER + (port * 2 + which) * 0x3000
        self.cpu.mem_write(data, bytes(FT_SIZE))
        self.w(gobj + 0x2C, data)
        self.w(data + FT_KIND, kind, "i")
        self.w(data + FT_STATE, state, "i")
        self.cpu.mem_write(data + FT_X, struct.pack(">2f", x, y))
        self.w(data + FT_AIR, int(air))
        self.w(data + FT_DEAD, DEAD_BIT if dead else 0)
        self.cpu.mem_write(data + FT_FACING, struct.pack(">f", facing))
        self.cpu.mem_write(data + FT_SPEED, struct.pack(">f", speed))
        self.cpu.mem_write(data + FT_FRAME, struct.pack(">f", frame))
        self.w(data + FT_VAR1, int(interruptible))
        self.cpu.mem_write(data + FT_LANDING_LAG, struct.pack(">f", landing_lag))
        self.w(data + FT_GROUND, (-1 if air else tl.ground_line(self.stage, x, y)) if ground is None else ground, "i")
        rows, _ = tl.iso_data()
        if kind in rows:
            import threat_ranges as tr
            for index, name in enumerate(tr.ATTRS):
                value = rows[kind]["attrs"][name]
                self.w(data + FT_ATTR + 4 * index, value, "I" if name == "max_jumps" else "f")
        self.players[port], self.slot_types[port] = gobj, int(cpu)

    def remove(self, port):
        self.players.pop(port, None)

    def native(self, cpu, address, size, _):
        args = tuple(cpu.reg_read(gpr(n)) for n in range(3, 11))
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
        elif name == 'GrColl_CheckIfLineEnabled':
            line = args[0]
            assert line < len(self.stage), 'only lines the stage has'
            cpu.reg_write(gpr(3), int(self.enabled[line]))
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

    def draw(self, pass_number=2, outlines=False):
        """Each fighter's lines as batches(), after checking the outline drawn just before
        them; with outlines, both, outline first."""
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
        self.cpu.emu_start(self.gx, STOP, count=100000000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP
        assert self.cpu.reg_read(gpr(1)) == sp, 'stack restored'
        for n, value in saved.items():
            assert self.cpu.reg_read(gpr(n)) == value, f'r{n} preserved'
        for n, value in saved_fpr.items():
            assert self.cpu.reg_read(fpr(n)) == value, f'f{n} preserved'
        batches = self.batches()
        for outline, lines in zip(batches[::2], batches[1::2]):
            assert tl.outline_matches(outline, lines, rgba_of(tl.OUTLINE))
        return batches if outlines else batches[1::2]

    def batches(self):
        """Each GXBegin's vertices, (x, y, color), after checking the batch's state."""
        begins = self.named('GXBegin')
        assert [a[:2] for a in self.named('HSD_StateSetLineWidth')] == [(OUTLINE_WIDTH, 5), (WIDTH, 5)] * (len(begins) // 2)
        assert len(begins) % 2 == 0, "each fighter's outline, then its lines"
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
            assert (shape, fmt) == (GX_LINES, 0) and 0 < count and count % 2 == 0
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

    def test_the_codes_share_a_hook_no_other_code_uses(self):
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
                self.assertRegex(text.splitlines()[0],
                                 rf'^\$Threat Range Lines \({NAMES[which]}\) v\d+ \(Slippi NTSC 1\.02\) \[Tyro\]$')
                self.assertIn('*Enable only one Threat Range Lines code.', text.splitlines())


@unittest.skipUnless(ISO.exists(), "needs melee.iso at the repo root for the fighters' attributes")
class DrawTests(unittest.TestCase):
    def assertDrawn(self, batch, m, kind, x, y, line=None, held=0, eaten=0.0, speed=None, dash=None):
        """batch is a fighter's lines as tests/test_threat_lines.py's expected() has them."""
        want = tl.expected(m.stage, kind, x, y, line, held, eaten, speed, dash)
        self.assertEqual(len(batch), len(want))
        for got, (wx, wy, line_kind) in zip(batch, want):
            self.assertEqual(got[2], rgba(line_kind))
            self.assertAlmostEqual(got[0], wx, places=3)
            self.assertAlmostEqual(got[1], wy, places=3)

    def test_a_grounded_fighter_s_lines_on_every_floor(self):
        for which in ('you', 'all'):
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, -10.0, 0.0)
                (batch,) = m.draw()
                self.assertDrawn(batch, m, FOX, -10.0, 0.0)
                self.assertEqual({v[1] for v in batch if v[2] == rgba(tl.FH)} >= {0.0, f32(27.2)}, True)
                # Each floor line asked whether it's enabled; the walls aren't floors.
                asked = {a[0] for a in m.named('GrColl_CheckIfLineEnabled')}
                self.assertEqual(asked, {0, 1, 4, 5, 6})

    def test_every_character_on_the_floor_and_on_a_platform(self):
        m = started('all')
        for kind in range(ROY + 1):
            for x, y in ((-5.0, 0.0), (-40.0, f32(27.2))):
                with self.subTest(kind=kind, x=x):
                    m.fighter(2, kind, x, y)
                    (batch,) = m.draw()
                    self.assertDrawn(batch, m, kind, x, y)

    def test_the_drop_from_a_platform_falls_at_plco_s_speed(self):
        m = started('all')
        m.fighter(0, FOX, -40.0, f32(27.2))
        green = [v[0] for v in m.draw()[0] if v[2] == rgba(tl.DROP) and v[1] == 0]
        self.assertTrue(green)
        m.pass_speed(-3.0)
        faster = [v[0] for v in m.draw()[0] if v[2] == rgba(tl.DROP) and v[1] == 0]
        self.assertLess(max(faster), max(green))

    def test_switched_off_and_disabled_lines_aren_t_floors(self):
        m = started('all')
        stage = list(tl.STAGE)
        stage[tl.LEFT_PLATFORM] = stage[tl.LEFT_PLATFORM][:4] + (tl.FLOOR | tl.PLATFORM | tl.OFF, -1, -1)
        stage[tl.RIGHT_PLATFORM] = stage[tl.RIGHT_PLATFORM][:4] + (tl.FLOOR | tl.PLATFORM | tl.DISABLED, -1, -1)
        m.lines(stage)
        m.fighter(0, FOX, -10.0, 0.0)
        (batch,) = m.draw()
        self.assertDrawn(batch, m, FOX, -10.0, 0.0)
        self.assertNotIn(f32(27.2), {v[1] for v in batch})

    def test_in_the_air_nothing_moves(self):
        for which in ('you', 'all'):
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, -30.0, 0.0)
                first = m.draw()
                for x, y in ((-35, 10), (-40, 30), (-5, 60), (-100, -20)):
                    m.fighter(0, FOX, x, y, air=True, state=JUMPF)
                    self.assertEqual(m.draw(), first)
                m.fighter(0, FOX, 40.0, f32(27.2))  # Landing on a platform puts them there.
                (batch,) = m.draw()
                self.assertDrawn(batch, m, FOX, 40.0, f32(27.2))

    def test_starting_in_the_air_waits_for_the_ground(self):
        m = started('all')
        m.fighter(0, FOX, -60.0, 30.0, air=True, state=JUMPF)
        self.assertEqual(m.draw(), [])
        m.fighter(0, FOX, -60.0, 0.0)
        self.assertDrawn(m.draw()[0], m, FOX, -60.0, 0.0)

    def test_knockback_and_teching_hide_them_until_the_ground(self):
        for which in ('you', 'all'):
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 10.0, 0.0)
                m.draw()
                m.fighter(0, FOX, 15.0, 20.0, air=True, state=DAMAGEHI1)
                self.assertEqual(m.draw(), [])
                m.fighter(0, FOX, 20.0, 25.0, air=True, state=FALL)
                self.assertEqual(m.draw(), [])
                m.fighter(0, FOX, 22.0, 0.0, state=PASSIVE)
                self.assertEqual(m.draw(), [])
                m.fighter(0, FOX, 22.0, 0.0)
                self.assertDrawn(m.draw()[0], m, FOX, 22.0, 0.0)

    def test_dead_or_reviving_fighters_and_kinds_outside_the_table_have_none(self):
        m = started('all')
        for kind, state, dead in ((FOX, WAIT, True), (FOX, REBIRTHWAIT, False), (FOX, 0, False),
                                  (27, WAIT, False), (32, WAIT, False), (-1, WAIT, False)):
            with self.subTest(kind=kind, state=state, dead=dead):
                m.fighter(0, kind, 0.0, 80.0, air=True, state=state, dead=dead)
                self.assertEqual(m.draw(), [])
        m.fighter(0, FOX, 5.0, f32(54.4))
        self.assertDrawn(m.draw()[0], m, FOX, 5.0, f32(54.4))

    def test_another_fighter_in_the_slot_starts_over(self):
        m = started('all')
        m.fighter(0, FOX, 10.0, 0.0)
        m.draw()
        m.fighter(0, PEACH, 30.0, f32(27.2), which=1)
        self.assertDrawn(m.draw()[0], m, PEACH, 30.0, f32(27.2))

    def test_each_port_s_main_fighter_never_nana(self):
        m = started('all')
        m.fighter(0, FOX, -20.0, 0.0)
        m.fighter(2, POPO, 10.0, 0.0)
        m.fighter(5, GANONDORF, 30.0, f32(27.2))
        batches = m.draw()
        self.assertEqual(len(batches), 3)
        self.assertDrawn(batches[1], m, POPO, 10.0, 0.0)
        self.assertDrawn(batches[2], m, GANONDORF, 30.0, f32(27.2))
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
        self.assertDrawn(batches[0], m, PEACH, 0.0, 0.0)
        self.assertDrawn(batches[1], m, FALCON, 20.0, 0.0)
        # Online, only the local player's, whoever else is human.
        m.online(local=3)
        (batch,) = m.draw()
        self.assertDrawn(batch, m, FALCON, 20.0, 0.0)
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        m.online(local=0)  # The local port is the CPU slot in this setup: still drawn.
        (batch,) = m.draw()
        self.assertDrawn(batch, m, FOX, -20.0, 0.0)
        # Without Slippi's buffer, the slot types decide.
        m.online(local=3, buffer=False)
        self.assertEqual(len(m.draw()), 2)

    def test_opponents_draws_every_fighter_but_yours(self):
        m = started('opponents')
        m.fighter(0, FOX, -20.0, 0.0, cpu=True)
        m.fighter(3, FALCON, 20.0, 0.0)
        m.fighter(1, PEACH, 0.0, 0.0)
        # Offline, every CPU's.
        (batch,) = m.draw()
        self.assertDrawn(batch, m, FOX, -20.0, 0.0)
        # Online, everyone's but the local player's, human or not.
        m.online(local=3)
        batches = m.draw()
        self.assertEqual(len(batches), 2)
        self.assertDrawn(batches[0], m, FOX, -20.0, 0.0)
        self.assertDrawn(batches[1], m, PEACH, 0.0, 0.0)
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])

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
                self.assertDrawn(batches[0], m, FOX, -20.0, 0.0)
                self.assertDrawn(batches[1], m, FALCON, 20.0, 0.0)
                self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])

    def test_a_port_that_stops_showing_forgets_its_lines(self):
        m = started('you')
        m.fighter(0, FOX, 10.0, 0.0)
        m.draw()
        m.fighter(0, FOX, 30.0, 40.0, air=True, state=JUMPF)
        m.online(local=1)  # Not yours now: forgotten.
        self.assertEqual(m.draw(), [])
        m.offline()
        self.assertEqual(m.draw(), [])  # Yours again, in the air: they wait for the ground.
        m.fighter(0, FOX, 30.0, f32(27.2))
        self.assertDrawn(m.draw()[0], m, FOX, 30.0, f32(27.2))

    def test_a_new_match_forgets_where_they_were(self):
        m = started('all')
        m.fighter(0, FOX, 10.0, 0.0)
        m.draw()
        m.fighter(0, FOX, 30.0, 40.0, air=True, state=JUMPF)
        m.start()
        self.assertEqual(m.draw(), [])

    def test_other_render_passes_and_no_fighters_draw_nothing(self):
        for which in CODES:
            with self.subTest(code=which):
                m = started(which)
                m.fighter(0, FOX, 0.0, 0.0, cpu=which == 'opponents')
                for pass_number in (0, 1):
                    self.assertEqual(m.draw(pass_number), [])
                    self.assertEqual(m.calls, [])
                self.assertEqual(len(m.draw()), 1)
                m.remove(0)
                self.assertEqual(m.draw(), [])
                self.assertEqual(len(m.named('Fighter_GetSubcharGObj')), 6)

    def test_drawing_twice_in_a_frame_changes_nothing(self):
        m = started('all')
        m.fighter(0, FOX, 10.0, 0.0, state=DASH)
        m.draw()
        m.fighter(0, FOX, 16.0, 0.0, state=DASH)
        first = m.draw()
        self.assertEqual(m.draw(), first)

    def test_a_wavedash_slides_across_the_lines_until_it_s_actionable(self):
        m = started('all')
        m.fighter(0, FOX, -20.0, 0.0, state=KNEEBEND)
        m.draw()
        m.fighter(0, FOX, -8.0, 0.0, state=LANDINGFALLSPECIAL, frame=8.0)
        self.assertDrawn(m.draw()[0], m, FOX, -20.0, 0.0)
        m.fighter(0, FOX, -7.0, 0.0)
        self.assertDrawn(m.draw()[0], m, FOX, -7.0, 0.0)

    def test_a_dash_holds_its_line_and_its_hops_follow_and_a_run_follows_with_its_lines(self):
        m = started('all')
        m.fighter(0, FOX, -60.0, 0.0, state=DASH, speed=2.0)
        m.draw()
        m.fighter(0, FOX, -52.0, 0.0, state=DASH, speed=2.1)
        batch = m.draw()[0]
        self.assertDrawn(batch, m, FOX, -52.0, 0.0, held=1, eaten=8.0, speed=2.1, dash=-60.0)
        self.assertEqual({v[2] for v in batch}, {rgba(tl.DASH), rgba(tl.SH), rgba(tl.FH), rgba(tl.WD)})
        m.fighter(0, FOX, -40.0, 0.0, state=DASH, facing=-1.0, speed=-1.8)  # Back: a new dash.
        self.assertDrawn(m.draw()[0], m, FOX, -40.0, 0.0, held=-1, speed=1.8, dash=-40.0)
        for x, speed in ((-30.0, 2.2), (-8.0, 2.2), (10.0, 1.5)):
            with self.subTest(x=x):
                m.fighter(0, FOX, x, 0.0, state=RUN, speed=speed)
                batch = m.draw()[0]
                self.assertDrawn(batch, m, FOX, x, 0.0, held=1, speed=speed)
                colors = {v[2] for v in batch}
                self.assertEqual(colors, {rgba(tl.SH), rgba(tl.WD)})  # (No double jump in a run.)
        m.fighter(0, FOX, 20.0, 0.0, state=RUN, facing=-1.0, speed=-2.2)  # Left.
        self.assertDrawn(m.draw()[0], m, FOX, 20.0, 0.0, held=-1, speed=2.2)


def probe():
    """Training Mode's stage overlay in its probe, or None without devkitPPC."""
    try:
        tl.build()
        return tl
    except (OSError, ImportError, Exception):
        return None


@unittest.skipUnless(ISO.exists(), "needs melee.iso at the repo root for the fighters' attributes")
class SameAsTrainingModeTests(unittest.TestCase):
    """Each code and the production overlay through the same match: the same
    vertices, batch for batch."""

    @classmethod
    def setUpClass(cls):
        cls.tl = probe()
        if cls.tl is None:
            raise unittest.SkipTest("needs devkitPPC for tests/threat_lines_probe.c")

    def run_both(self, which, flags):
        iso = self.tl.Machine()
        iso.fn("TestSet", 0, flags)
        gecko = started(which)
        # Fox (human) and a CPU Peach: a jump over a platform, a landing on it and its lag, a drop
        # and a fall to the floor, knockback, then a dash, a run and its brake, a wavedash out of a
        # dash and its slide, and a run, a wavedash out of it and its slide.
        left = {'facing': -1.0}
        steps = [
            ((0, FOX, -30.0, 0.0, False, WAIT), (1, PEACH, 30.0, 0.0, False, WAIT)),
            ((0, FOX, -35.0, 12.0, True, JUMPF), (1, PEACH, 35.0, 12.0, True, JUMPF)),
            ((0, FOX, -40.0, 30.0, True, JUMPF), (1, PEACH, 40.0, 30.0, True, JUMPF)),
            ((0, FOX, -45.0, f32(27.2), False, LANDING, {'frame': 2.0, 'interruptible': True}),
             (1, PEACH, 45.0, f32(27.2), False, LANDING, {'frame': 2.0, 'interruptible': True})),
            ((0, FOX, -46.0, f32(27.2), False, WAIT), (1, PEACH, 46.0, f32(27.2), False, WAIT)),
            ((0, FOX, -47.0, 20.0, True, FALL), (1, PEACH, 47.0, 20.0, True, FALL)),
            ((0, FOX, -48.0, 0.0, False, WAIT), (1, PEACH, 48.0, 0.0, False, WAIT)),
            ((0, FOX, -10.0, 30.0, True, DAMAGEHI1), (1, PEACH, 10.0, 30.0, True, DAMAGEHI1)),
            ((0, FOX, -10.0, 10.0, True, FALL), (1, PEACH, 10.0, 10.0, True, FALL)),
            ((0, FOX, -30.0, 0.0, False, WAIT), (1, PEACH, 30.0, 0.0, False, WAIT)),
            ((0, FOX, -30.0, 0.0, False, DASH, {'speed': 2.0}),
             (1, PEACH, 30.0, 0.0, False, DASH, {'facing': -1.0, 'speed': -1.3})),
            ((0, FOX, -20.0, 0.0, False, DASH, {'speed': 2.2}),
             (1, PEACH, 20.0, 0.0, False, DASH, {'facing': -1.0, 'speed': -1.5})),
            ((0, FOX, 0.0, 0.0, False, RUN, {'speed': 2.2}),
             (1, PEACH, 0.0, 0.0, False, RUN, {'facing': -1.0, 'speed': -1.3})),
            ((0, FOX, 30.0, 0.0, False, RUNBRAKE, {'speed': 1.1}),
             (1, PEACH, -50.0, 0.0, False, RUNBRAKE, {'facing': -1.0, 'speed': -0.6})),
            ((0, FOX, 31.0, 0.0, False, WAIT), (1, PEACH, -51.0, 0.0, False, WAIT, left)),
            ((0, FOX, 31.0, 0.0, False, DASH, {'speed': -0.4}), (1, PEACH, -51.0, 0.0, False, DASH, {'speed': 1.2})),
            ((0, FOX, 33.0, 0.0, False, KNEEBEND), (1, PEACH, -48.0, 0.0, False, KNEEBEND)),
            ((0, FOX, 40.0, 0.0, False, LANDINGFALLSPECIAL), (1, PEACH, -40.0, 0.0, False, LANDINGFALLSPECIAL)),
            ((0, FOX, 44.0, 0.0, False, WAIT), (1, PEACH, -36.0, 0.0, False, WAIT)),
            ((0, FOX, 20.0, 0.0, False, RUN, {'facing': -1.0, 'speed': -2.2}),
             (1, PEACH, -20.0, 0.0, False, RUN, {'speed': 1.3})),
            ((0, FOX, 18.0, 0.0, False, KNEEBEND, {'facing': -1.0, 'speed': -1.9}),
             (1, PEACH, -19.0, 0.0, False, KNEEBEND, {'speed': 1.1})),
            ((0, FOX, 10.0, 0.0, False, LANDINGFALLSPECIAL, {'facing': -1.0, 'speed': -2.6}),
             (1, PEACH, -12.0, 0.0, False, LANDINGFALLSPECIAL, {'speed': 2.6})),
            ((0, FOX, -6.0, 0.0, False, WAIT, left), (1, PEACH, 4.0, 0.0, False, WAIT)),
        ]
        for step in steps:
            for port, kind, x, y, air, state, *more in step:
                cpu = port == 1
                iso.fighter(port, kind, x, y, air=air, state=state, cpu=cpu, **(more[0] if more else {}))
                gecko.fighter(port, kind, x, y, air=air, state=state, cpu=cpu, **(more[0] if more else {}))
            iso.draws()  # Checks the overlay's outlines.
            want = [[(vx, vy, int.from_bytes(bytes(c), 'big')) for vx, vy, _, c in vertices]
                    for *_, vertices in iso.batches()]
            self.assertEqual(gecko.draw(outlines=True), want, step)
        want = want[1::2]
        return len(want)

    def test_you_is_threat_lines_you(self):
        self.assertEqual(self.run_both('you', 1 << 19), 1)

    def test_opponents_is_threat_lines_opponents(self):
        self.assertEqual(self.run_both('opponents', 1 << 18), 1)

    def test_all_is_both_threat_lines_on(self):
        self.assertEqual(self.run_both('all', 1 << 18 | 1 << 19), 2)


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
                              ('GrColl_CheckIfLineEnabled', LINE_ENABLED), ('HSD_StateSetLineWidth', 0x80361A74)):
            self.assertEqual(link[name], address, name)


if __name__ == "__main__":
    unittest.main()
