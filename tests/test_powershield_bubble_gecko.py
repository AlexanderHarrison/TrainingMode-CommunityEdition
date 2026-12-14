"""Execute the Powershield Bubble Gecko code in a PowerPC emulator.

python scripts/build_powershield_bubble_gecko.py
python tests/test_powershield_bubble_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported). The
native functions the code calls are stubbed, the fighters, their models and
the game's common data are laid out in memory where the game keeps them, and
the GX FIFO writes are recorded, so this checks what the code asks the GPU to
draw, not the picture. The circle is src/powershield_bubble.h's, which
tests/test_powershield.py's BubbleTests check in Powershield Training; with
melee.iso at the repo root, the hook, natives and PlCo's constants are checked
against the disc.
"""
import math
from pathlib import Path
import random
import re
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
from unicorn import Uc, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from unicorn import ppc_const as reg

FOLDER = ROOT / "slippi-gecko-codes/powershield-bubble"
GCT, TEXT = FOLDER / "powershield-bubble.gct", FOLDER / "powershield-bubble.txt"
ISO = ROOT / "melee.iso"
HOOK, CALLER = 0x80225298, 0x8016E884  # Stage_RunOnLoadFunction_Prefunction; StartMelee's call to it.
MARKER = HOOK + 12                     # Inside the stubbed native.
STOP, R13, FIFO = 0x80004000, 0x804DB6A0, 0xCC008000
SCENE, COMMON_PTR, ONLINE_PTR = 0x80479D30, R13 - 0x514C, R13 - 0x49E4
COMMON, ONLINE = 0x80B00000, 0x80B10000
BUBBLE_GOBJ, CAMERA = 0x80E00000, 0x80D00000
FIGHTER_GOBJ, FIGHTER = 0x80C00000, 0x81000000
GX_LINES, LINE_WIDTH = 0xA8, 12
GRAY = (144, 144, 144, 230)  # Line color Gray (160) in its base shade, alpha 230, premultiplied.
# PlCo's shield constants (ftCommonData 0x260, 0x264, 0x2A8, 0x2D8): full health, the
# smallest shield's scale, the reflector's share of the shield and a hard press's.
SHIELD_CONSTANTS = {0x260: 60.0, 0x264: 0.15, 0x2A8: 0.75, 0x2D8: 0.5}
# FighterData, as MexTK lays it out: kind, state, air state, ftData, the shield size
# attribute, bones, shield health, the reflect bubble (bone, offset, size) and the flags
# word with reflect_enable.
FT_KIND, FT_STATE, FT_AIR, FT_FTDATA, FT_SHIELD_SIZE, FT_BONES = 0x4, 0x10, 0xE0, 0x10C, 0x1A0, 0x5E8
FT_HEALTH, FT_REFLECT_BONE, FT_REFLECT_OFFSET, FT_REFLECT_MULT = 0x1998, 0x19E4, 0x19F8, 0x1A04
FT_FLAGS, REFLECT_ENABLE = 0x2218, 0x10000000
FTDATA_LOOKUP, BONE_SIZE, JOBJ_PARENT, JOBJ_MTX = 0x8, 0x10, 0xC, 0x44
SHIELD_PART, SHIELD_BONE, OTHER_BONE = 0x11, 5, 6
# Each fighter's model, past its FighterData: ftData, the lookup, the bones, then the
# body, shield bone and another bone's joints.
MODEL_FTDATA, MODEL_LOOKUP, MODEL_BONES, MODEL_BODY, MODEL_SHIELD, MODEL_OTHER = (
    0x3000, 0x3100, 0x3200, 0x3400, 0x3500, 0x3600)
ASID_DEADDOWN, ASID_REBIRTHWAIT, ASID_WAIT = 0, 13, 14
ASID_GUARDON, ASID_GUARDREFLECT = 178, 182
FTKIND_FOX, FTKIND_YOSHI, FTKIND_MARTH = 1, 14, 18
NATIVES = {
    0x803901F0: 'GObj_Create', 0x8039069C: 'GObj_AddGXLink', 0x80034110: 'Player_GetEntity',
    0x8003241C: 'PlayerBlock_LoadSlotType', 0x8000B1CC: 'JOBJ_GetWorldPosition', 0x8000D5BC: 'sqrtf',
    0x803263D4: 'sin', 0x80326240: 'cos',
    0x8036C244: 'HSD_ClearVtxDesc', 0x80341510: 'GXSetCurrentMtx', 0x8036A288: 'COBJ_GetCurrent',
    0x803695F0: 'COBJ_GetViewingMtx', 0x80341494: 'GXLoadPosMtxImm',
    0x80361A74: 'HSD_StateSetLineWidth', 0x8036199C: 'HSD_SetupRenderMode',
    0x80361BB8: 'HSD_StateSetZMode', 0x8033C414: 'GXSetVtxAttrFmt', 0x8033BF00: 'GXSetVtxDesc',
    0x80361AD8: 'HSD_StateSetCullMode', 0x8033D0DC: 'GXBegin',
}
# The map's names for the natives no other code here calls.
MAP_NAMES = {0x80225298: 'Stage_RunOnLoadFunction_Prefunction', 0x80361A74: 'HSD_StateSetLineWidth',
             0x8000D5BC: 'sqrt', 0x803263D4: 'sin', 0x80326240: 'cos'}
# A stand-in for the native from its second instruction: a frame and a marker.
NATIVE_REST = bytes.fromhex("90010004 9421FFF0 60000000 80010014 38210010 7C0803A6 4E800020")


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def fpr(n):
    return getattr(reg, f"UC_PPC_REG_FPR{n}")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def double_bits(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def install(cpu, allocation):
    code = GCT.read_bytes()
    first, second = struct.unpack_from(">II", code, 8)
    assert first >> 24 == 0xC2 and 0x80000000 | (first & 0x1FFFFFF) == HOOK
    body = bytearray(code[16:16 + second * 8])
    assert code[16 + second * 8:] == bytes.fromhex("F0000000 00000000"), "one C2 code"
    end = allocation + len(body) - 4
    struct.pack_into(">I", body, len(body) - 4, 0x48000000 | ((HOOK + 4 - end) & 0x3FFFFFC))
    cpu.mem_write(allocation, bytes(body))
    cpu.mem_write(HOOK, struct.pack(">I", 0x48000000 | ((allocation - HOOK) & 0x3FFFFFC)))
    return len(body)


def expected(center, radius):
    """The dots, as the events draw them: 0.5 long, one every 1.5 around (8 to 96), each a
    chord of the circle, (x, y, z) per vertex."""
    dots = max(8, min(96, int(2 * math.pi * radius / 1.5 + .5)))
    step = 2 * math.pi / dots
    arc = min(.5 / radius, step / 2)
    return [(center[0] + radius * math.cos(a), center[1] + radius * math.sin(a), center[2])
            for a in (i * step + d for i in range(dots) for d in (0, arc))]


def hard_shield(health):
    """A hard shield's scale at a health: (1 - 0.15) * health / 60 * 0.5 + 0.15."""
    health = min(max(health / 60, 0), 1)
    return (1 - .15) * health * .5 + .15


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
        self.cpu.mem_write(HOOK + 4, NATIVE_REST)
        self.w(COMMON_PTR, COMMON)
        for offset, value in SHIELD_CONSTANTS.items():
            self.w(COMMON + offset, value, "f")
        self.allocation, self.size = allocation, install(self.cpu, allocation)
        self.created, self.players, self.slot_types = BUBBLE_GOBJ, {}, {}
        self.calls, self.fifo, self.native_ran, self.gx = [], [], None, None
        self.offline()
        self.cpu.hook_add(UC_HOOK_CODE, self.native)
        self.cpu.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=FIFO, end=FIFO + 3)

    def w(self, address, value, kind="I"):
        self.cpu.mem_write(address, struct.pack(">" + kind, value))

    def r(self, address, kind="I"):
        return struct.unpack(">" + kind, self.cpu.mem_read(address, struct.calcsize(kind)))[0]

    def offline(self):
        self.w(SCENE, 0x02000001)  # VS mode (major 2, minor 1).
        self.w(ONLINE_PTR, 0)

    def online(self, local, buffer=True):
        self.w(SCENE, 0x08000002)  # Slippi's online match: major 8, minor 2.
        self.w(ONLINE_PTR, ONLINE if buffer else 0)
        self.cpu.mem_write(ONLINE, bytes([local]))

    def data(self, port):
        return FIGHTER + port * 0x4000

    def joint(self, port, which, scale, x, y, z, turn=0):
        """A joint's world matrix: scale, turned `turn` quarter turns about z, at (x, y, z)."""
        c, s = ((1, 0), (0, 1), (-1, 0), (0, -1))[turn]
        address = self.data(port) + which + JOBJ_MTX
        self.cpu.mem_write(address, struct.pack(">12f", c * scale, -s * scale, 0, x, s * scale, c * scale, 0, y,
                                                0, 0, scale, z))

    def add_player(self, port, kind=FTKIND_MARTH, cpu=False, size=11.75, model=True):
        """A fighter standing in Wait at full shield: its body at (10, 8, 0.5), 1.15 times the
        size and turned a quarter turn (so its scale is its matrix's column, not its corner), and
        its shield bone at its feet."""
        gobj, data = FIGHTER_GOBJ + port * 0x100, self.data(port)
        self.cpu.mem_write(data, bytes(0x4000))
        self.w(gobj + 0x2C, data)
        self.w(data + FT_KIND, kind)
        self.w(data + FT_SHIELD_SIZE, size, "f")
        self.w(data + FT_FTDATA, data + MODEL_FTDATA if model else 0)
        self.w(data + FT_BONES, data + MODEL_BONES)
        self.w(data + MODEL_FTDATA + FTDATA_LOOKUP, data + MODEL_LOOKUP)
        self.cpu.mem_write(data + MODEL_LOOKUP + SHIELD_PART, bytes([SHIELD_BONE]))
        self.w(data + MODEL_BONES + SHIELD_BONE * BONE_SIZE, data + MODEL_SHIELD)
        self.w(data + MODEL_BONES + OTHER_BONE * BONE_SIZE, data + MODEL_OTHER)
        self.w(data + MODEL_SHIELD + JOBJ_PARENT, data + MODEL_BODY)
        self.w(data + MODEL_OTHER + JOBJ_PARENT, data + MODEL_BODY)
        self.joint(port, MODEL_BODY, 1.15, 10, 8, .5, turn=1)
        self.joint(port, MODEL_SHIELD, .6, 10, .2, 0)
        self.players[port], self.slot_types[port] = gobj, int(cpu)
        self.you(port)
        return data

    def you(self, port, state=ASID_WAIT, air=0, health=60, reflector=0, offset=(0, 0, 0), mult=0):
        data = self.data(port)
        self.w(data + FT_STATE, state)
        self.w(data + FT_AIR, air)
        self.w(data + FT_HEALTH, health, "f")
        flags = self.r(data + FT_FLAGS) & ~REFLECT_ENABLE
        self.w(data + FT_FLAGS, flags | (REFLECT_ENABLE if reflector else 0))
        bone = {0: 0, 1: data + MODEL_SHIELD, 2: data + MODEL_OTHER}[reflector]
        self.w(data + FT_REFLECT_BONE, bone)
        self.cpu.mem_write(data + FT_REFLECT_OFFSET, struct.pack(">3f", *offset))
        self.w(data + FT_REFLECT_MULT, mult, "f")

    def native(self, cpu, address, size, _):
        args = tuple(cpu.reg_read(gpr(n)) for n in range(3, 8))
        if address == MARKER:
            self.native_ran = (args[0], len(self.calls))
            return
        name = NATIVES.get(address)
        if not name:
            return
        f1 = struct.unpack(">d", struct.pack(">Q", cpu.reg_read(fpr(1))))[0]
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
        elif name == 'JOBJ_GetWorldPosition':
            # lb_8000B1CC: the joint's world matrix times the offset (none is 0).
            m = struct.unpack(">12f", cpu.mem_read(args[0] + JOBJ_MTX, 48))
            v = struct.unpack(">3f", cpu.mem_read(args[1], 12)) if args[1] else (0, 0, 0)
            out = [f32(m[4 * i] * v[0] + m[4 * i + 1] * v[1] + m[4 * i + 2] * v[2] + m[4 * i + 3]) for i in range(3)]
            cpu.mem_write(args[2], struct.pack(">3f", *out))
        elif name in ('sqrtf', 'sin', 'cos'):
            result = {'sqrtf': math.sqrt, 'sin': math.sin, 'cos': math.cos}[name](f1)
            cpu.reg_write(fpr(1), double_bits(f32(result)))
        elif name == 'COBJ_GetCurrent':
            cpu.reg_write(gpr(3), CAMERA)
        cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))

    def write(self, cpu, access, address, size, value, _):
        self.fifo.append((size, value & (0xFFFFFFFF if size == 4 else 0xFF)))

    def named(self, name):
        return [args for called, args in self.calls if called == name]

    def start(self, argument=255):
        """StartMelee's call to the hooked function, with an argument in r3."""
        self.calls = []
        self.cpu.reg_write(gpr(3), argument)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(HOOK, STOP, count=200000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP

    def draw(self, pass_number=0):
        saved = {n: 0x81000000 + n for n in range(14, 32)}
        saved_fpr = {n: double_bits(n + 0.25) for n in range(14, 32)}
        for n, value in saved.items():
            self.cpu.reg_write(gpr(n), value)
        for n, value in saved_fpr.items():
            self.cpu.reg_write(fpr(n), value)
        sp = self.cpu.reg_read(gpr(1))
        self.calls, self.fifo = [], []
        self.cpu.reg_write(gpr(3), BUBBLE_GOBJ)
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
        """Each GXBegin's vertices, (x, y, z, color), after checking the batch's state."""
        begins = self.named('GXBegin')
        assert len(self.named('HSD_StateSetLineWidth')) == len(begins)
        for args in self.named('HSD_StateSetLineWidth'):
            assert args[:2] == (LINE_WIDTH, 5)
        assert len(self.named('HSD_StateSetZMode')) == len(begins)
        for args in self.named('HSD_StateSetZMode'):
            assert args[:3] == (0, 7, 0), 'depth testing off'
        sizes = [size for size, _ in self.fifo]
        assert sizes == [4, 4, 4, 1, 1, 1, 1] * (len(sizes) // 7) and len(sizes) % 7 == 0
        words = [value for _, value in self.fifo]
        vertices = []
        for i in range(0, len(words), 7):
            x, y, z = struct.unpack(">3f", struct.pack(">3I", *words[i:i + 3]))
            vertices.append((x, y, z, tuple(words[i + 3:i + 7])))
        result = []
        for shape, fmt, count, *_ in begins:
            assert (shape, fmt) == (GX_LINES, 0)
            result.append(vertices[:count])
            vertices = vertices[count:]
        assert vertices == [], 'every vertex in a batch'
        return result


def started(allocation=0x81700000):
    m = Machine(allocation)
    m.start()
    return m


class HookTests(unittest.TestCase):
    def test_runs_the_native_then_creates_the_bubbles_object_behind_the_fighters(self):
        for base in [0x80010000, 0x81700000]:
            with self.subTest(base=hex(base)):
                m = Machine(base)
                rng = random.Random(base)
                for i in range(14, 32):
                    m.cpu.reg_write(gpr(i), rng.getrandbits(32))
                    m.cpu.reg_write(fpr(i), double_bits(i + 0.5))
                kept = [m.cpu.reg_read(gpr(i)) for i in [2, 13] + list(range(14, 32))]
                kept_fpr = [m.cpu.reg_read(fpr(i)) for i in range(14, 32)]
                sp = m.cpu.reg_read(gpr(1))
                m.start(255)
                # The whole native ran first, with its argument.
                self.assertEqual(m.native_ran, (255, 0))
                # GX link 4 at 255: the match camera draws it before the fighters (5).
                self.assertEqual([(n, a[:3]) for n, a in m.calls],
                                 [('GObj_Create', (0, 7, 0)), ('GObj_AddGXLink', (BUBBLE_GOBJ, m.gx, 4))])
                self.assertEqual(m.named('GObj_AddGXLink')[0][3], 255)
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
        m = Machine()
        m.created = 0
        m.start()
        self.assertEqual(m.named('GObj_AddGXLink'), [])
        self.assertEqual(m.native_ran, (255, 0))

    def test_the_hook_is_no_other_codes(self):
        taken = set()
        for text in (ROOT / 'slippi-gecko-codes').rglob('*.txt'):
            if text.parent == FOLDER:
                continue
            for line in text.read_text().splitlines():
                if re.fullmatch(r'C[23][0-9A-F]{6} [0-9A-F]{8}', line):
                    taken.add(0x80000000 | (int(line[:8], 16) & 0x1FFFFFF))
        for asm in (ROOT / 'slippi-gecko-codes').rglob('*.asm'):
            match = re.search(r'inserted at ([0-9a-fA-F]{8})', asm.read_text())
            if match:
                taken.add(int(match[1], 16))
        self.assertGreater(len(taken), 30)
        self.assertNotIn(HOOK, taken)
        self.assertNotIn(HOOK, {0x8016E748, 0x8016E74C, 0x8016E904})  # Slippi's in StartMelee.

    def test_text_and_gct_hold_the_same_code(self):
        words = [line for line in TEXT.read_text().splitlines() if re.fullmatch(r'[0-9A-F]{8} [0-9A-F]{8}', line)]
        code = bytes.fromhex(''.join(words).replace(' ', ''))
        self.assertEqual(GCT.read_bytes(), bytes.fromhex("00D0C0DE 00D0C0DE") + code + bytes.fromhex("F0000000 00000000"))
        self.assertRegex(TEXT.read_text().splitlines()[0], r'^\$Powershield Bubble v\d+ \(Slippi NTSC 1\.02\) \[Tyro\]$')


class DrawTests(unittest.TestCase):
    def assertCircle(self, vertices, center, radius):
        want = expected(center, radius)
        self.assertEqual(len(vertices), len(want))
        for (x, y, z, color), (wx, wy, wz) in zip(vertices, want):
            self.assertAlmostEqual(x, wx, delta=.002)
            self.assertAlmostEqual(y, wy, delta=.002)
            self.assertAlmostEqual(z, wz, delta=.002)
            self.assertEqual(color, GRAY)

    def test_the_prediction_circles_your_body_at_a_hard_shields_size(self):
        m = started()
        m.add_player(0)
        for health in (60, 30, 12, 0):
            with self.subTest(health=health):
                m.you(0, health=health)
                (vertices,) = m.draw()
                self.assertCircle(vertices, (10, 8, .5), .75 * 1.15 * 11.75 * hard_shield(health))
        # Full health is 0.575 of the shield's size, and half health 63% of that.
        self.assertAlmostEqual(hard_shield(60), .575)
        self.assertAlmostEqual(hard_shield(30) / hard_shield(60), .63, delta=.005)

    def test_yoshis_shield_keeps_its_size(self):
        m = started()
        m.add_player(0, kind=FTKIND_YOSHI, size=13.5)
        m.you(0, health=20)
        (vertices,) = m.draw()
        self.assertCircle(vertices, (10, 8, .5), .75 * 1.15 * 13.5)

    def test_on_the_reflect_frames_it_is_the_live_reflector(self):
        # The shield bone turned half a turn, 8 times the size, at (3, 4, -1): the reflector's
        # offset (0.25, 0.5, 0) puts it at (1, 0, -1), its size 0.75 makes it 6 across. The air
        # and the state don't hide it.
        m = started()
        m.add_player(0)
        m.joint(0, MODEL_SHIELD, 8, 3, 4, -1, turn=2)
        m.you(0, state=ASID_GUARDREFLECT, air=1, reflector=1, offset=(.25, .5, 0), mult=.75)
        (vertices,) = m.draw()
        self.assertCircle(vertices, (1, 0, -1), 6)

    def test_only_on_pass_0(self):
        m = started()
        m.add_player(0)
        for pass_number in (1, 2):
            self.assertEqual(m.draw(pass_number), [])
            self.assertEqual(m.calls, [])
        self.assertEqual(len(m.draw()), 1)

    def test_hidden_in_the_air_in_shield_out_of_the_match_for_another_reflector_and_with_no_model(self):
        m = started()
        m.add_player(0)
        for kwargs in [dict(air=1)] + [dict(state=s) for s in range(ASID_GUARDON, ASID_GUARDREFLECT + 1)] + \
                [dict(state=ASID_DEADDOWN), dict(state=ASID_REBIRTHWAIT), dict(state=361, reflector=2, mult=.75)]:
            with self.subTest(**kwargs):
                m.you(0, **kwargs)
                self.assertEqual(m.draw(), [])
        m.you(0)
        self.assertEqual(len(m.draw()), 1)
        m.add_player(0, model=False)
        self.assertEqual(m.draw(), [])

    def test_only_your_fighters(self):
        m = started()
        m.add_player(0, cpu=True)
        self.assertEqual(m.draw(), [])
        # Offline, every human gets one, in port order.
        m.add_player(3, kind=FTKIND_FOX)
        m.add_player(1)
        m.joint(3, MODEL_BODY, 1, -20, 9, 0)
        batches = m.draw()
        self.assertEqual(len(batches), 2)
        self.assertCircle(batches[0], (10, 8, .5), .75 * 1.15 * 11.75 * .575)
        self.assertCircle(batches[1], (-20, 9, 0), .75 * 11.75 * .575)
        # Online, only the local player's, whoever else is human.
        m.online(local=3)
        (vertices,) = m.draw()
        self.assertCircle(vertices, (-20, 9, 0), .75 * 11.75 * .575)
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        m.online(local=0)  # The local port is the CPU slot in this setup: still drawn.
        self.assertEqual(len(m.draw()), 1)
        # Without Slippi's buffer, the slot types decide.
        m.online(local=3, buffer=False)
        self.assertEqual(len(m.draw()), 2)

    def test_no_fighters_draws_nothing(self):
        m = started()
        self.assertEqual(m.draw(), [])
        self.assertEqual(len(m.named('Player_GetEntity')), 6)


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
        self.assertEqual(self.word(HOOK + 4), 0x388D9348)  # the instruction the stub skips to
        callers = []
        for offset, start, size in self.sections[:7]:  # Text sections.
            for i in range(0, size, 4):
                w = struct.unpack_from('>I', self.dol, offset + i)[0]
                if w >> 26 == 18 and w & 3 == 1:
                    target = (start + i + ((w & 0x3FFFFFC) - (0x4000000 if w & 0x2000000 else 0))) & 0xFFFFFFFF
                    if target == HOOK:
                        callers.append(start + i)
        self.assertEqual(callers, [CALLER])
        # StartMelee doesn't use its return value: the next instruction is another call.
        self.assertEqual(self.word(CALLER + 4) >> 26, 18)
        # It's after the players load (PlayerBlock_LoadPlayers, 8016E2BC).
        w = self.word(CALLER - 4)
        self.assertEqual((CALLER - 4 + ((w & 0x3FFFFFC) - (0x4000000 if w & 0x2000000 else 0))) & 0xFFFFFFFF,
                         0x8016E2BC)

    def test_natives_are_the_maps(self):
        names = {}
        for line in (ROOT / 'GTME01.map').read_text(errors='replace').splitlines():
            parts = line.split(maxsplit=4)
            if len(parts) == 5 and len(parts[0]) == 8:
                names[int(parts[0], 16)] = parts[4]
        for address, name in MAP_NAMES.items():
            self.assertEqual(names.get(address), name)
        link = {}
        for line in (ROOT / 'MexTK/melee.link').read_text().splitlines():
            address, _, name = line.partition(':')
            link[name.strip()] = int(address, 16)
        self.assertEqual(link['JOBJ_GetWorldPosition'], 0x8000B1CC)
        self.assertEqual((link['sqrtf'], link['sin'], link['cos']), (0x8000D5BC, 0x803263D4, 0x80326240))
        self.assertEqual(link['Fighter_GetGObj'], 0x80034110)
        self.assertEqual(link['Fighter_GetSlotType'], 0x8003241C)

    def test_plcos_shield_constants_are_the_discs(self):
        sys.path.insert(0, str(ROOT / 'tests'))
        from test_techchase import plco_common
        common = plco_common()
        for offset, value in SHIELD_CONSTANTS.items():
            self.assertAlmostEqual(struct.unpack_from('>f', common, offset)[0], value, places=6)


if __name__ == "__main__":
    unittest.main()
