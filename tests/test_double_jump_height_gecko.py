"""Execute the Double Jump Height Gecko code in a PowerPC emulator.

python tests/test_double_jump_height_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported) and
devkitPPC, which builds tests/double_jump_height_probe.c: the events' own
src/jump_lines.h, which the code is held to on the same fighter states. The
native functions the code calls are stubbed and the GX FIFO writes are
recorded, so this checks what the code asks the GPU to draw, not the picture.
"""
import importlib.util
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
from unicorn import (Uc, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE,
                     UC_HOOK_MEM_WRITE)
from unicorn import ppc_const as reg

sys.path.insert(0, str(Path(__file__).resolve().parent))
from peak_dashes import DOTS, JUMP_DOTS, dashes  # noqa: E402

_spec = importlib.util.spec_from_file_location('double_jump_height', ROOT / 'scripts/double_jump_height.py')
numbers = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(numbers)

TEXT = numbers.FOLDER / 'double-jump-height.txt'
PROBE = ROOT / 'build/double-jump-height-probe.elf'
STOP, RETURN, R13, FIFO, SCRATCH = 0x80004000, 0x80004100, 0x804DB6A0, 0xCC008000, 0x80F00000
CODE_AT, GOBJ, TRACKING, CURRENT_COBJ = 0x81700000, 0x80E00000, 0x80E10000, 0x80D00000
TRACKING_SIZE = 6 * 0x1C
# The scene controller (major, pending, previous, minor), and Slippi's online
# data buffer through r13, its first byte the local player's port.
SCENE, ODB_POINTER, ODB = 0x80479D30, R13 - 0x49E4, 0x80E90000
GX_LINES, WIDTH = 0xA8, 12
RED = 0xE63F3FE6  # The OSD palette's red, FF4646, premultiplied at alpha 230: TM_LINE_DOUBLE_JUMP_DEFAULT.
DARK = 0x8A2525E6  # A held line's: the red 3/5 as bright (ShadedColor's SHADE_DARK), premultiplied.
SHADES = {0: DARK, 1: RED}  # laser_lines.h's SHADE_DARK and SHADE_BASE.
REACH = 1200.0  # JUMP_LINES_DOTS_REACH: the dots go no farther out from the middle.
NATIVES = {
    0x803901F0: 'GObj_Create', 0x80390B68: 'GObj_AddUserData', 0x8038FD54: 'GObj_AddProc',
    0x8039069C: 'GObj_AddGXLink', 0x8037F1E4: 'HSD_MemAlloc', 0x80034110: 'Player_GetEntity',
    0x8003241C: 'PlayerBlock_LoadSlotType', 0x80224B50: 'Stage_GetBlastzoneLeft',
    0x80224B38: 'Stage_GetBlastzoneRight', 0x8036C244: 'HSD_ClearVtxDesc', 0x80341510: 'GXSetCurrentMtx',
    0x8036A288: 'COBJ_GetCurrent', 0x803695F0: 'COBJ_GetViewingMtx', 0x80341494: 'GXLoadPosMtxImm',
    0x80361A74: 'HSD_StateSetLineWidth', 0x8036199C: 'HSD_SetupRenderMode',
    0x80361BB8: 'HSD_StateSetZMode', 0x8033C414: 'GXSetVtxAttrFmt', 0x8033BF00: 'GXSetVtxDesc',
    0x80361AD8: 'HSD_StateSetCullMode', 0x8033D0DC: 'GXBegin',
}
HSD_FREE = 0x8037F1B0
# The map's names for the natives no other code here calls, and the hooked function.
MAP_NAMES = {0x80390B68: 'GObj_AddUserData (r3=entity,r4=UserDataKind,r5=destructor,r6=dataspace)',
             0x8038FD54: 'GObj_AddProc (r3=GObj,r4=function,r5=Priority)',
             0x8037F1E4: 'HSD_MemAlloc', 0x8037F1B0: 'HSD_Free', 0x80171AD4: 'zz_0171ad4_'}
HOOKED = (0x80171AD4, 0x80171B00)  # zz_0171ad4, which only StartMelee calls (8016E8E4).

# FighterData, and the states and attack kinds the code reads (MexTK's fighter.h).
KIND, STATE, Y, AIR, MAX_JUMPS, USED, ATK = 0x4, 0x10, 0xB4, 0xE0, 0x168, 0x1968, 0x2068
HOP_V, JUMP_V, AIR_JUMP_MULT, GRAVITY, TERMINAL = 0x15C, 0x150, 0x160, 0x16C, 0x170
FIGHTER_SIZE = 0x3000  # FighterData is 0x2530 bytes.
REBIRTHWAIT, JUMPAERIALF, JUMPAERIALB, FALL, FALLAERIAL = 13, 27, 28, 29, 32
FALLSPECIAL, FALLSPECIALB, ESCAPEAIR, CLIFFCATCH, CLIFFESCAPEQUICK = 35, 37, 236, 252, 259
ATTACKAIRN, MULTI_JUMP_FIRST = 65, 341
ATK_NONE, ATK_SPECIALN, ATK_SPECIALS, ATK_SPECIALHI, ATK_SPECIALLW = 1, 18, 19, 20, 21
MARIO, FOX, FALCON, KIRBY, POPO, NANA, PIKACHU, SAMUS, YOSHI, PUFF = 0, 1, 2, 4, 10, 11, 12, 13, 14, 15
SHEIK, MARTH, ZELDA, FALCO, GANONDORF, ROY = 7, 18, 19, 22, 25, 26
CAST = range(ROY + 1)
SIDE_B_HELPLESS = {FOX, FALCON, POPO, NANA, YOSHI, ZELDA, FALCO, GANONDORF}
# Kirby and Jigglypuff jump five times in the air; everyone else once.
MAX = {KIRBY: 6, PUFF: 6}
# Fox's, Falco's and Samus's jump attributes, which the events measure their line
# from (IsoTests checks them against the ISO): hop, jump, air jump multiplier,
# gravity, terminal speed.
ATTRIBUTES = {FOX: (2.1, 3.68, 1.2, 0.23, 2.8), FALCO: (1.9, 4.1, 0.94, 0.17, 3.1),
              SAMUS: (1.7, 2.1, 0.9, 0.066, 1.4)}
# A laser at the double jump's peak for Fox and Falco, as Target Practice works it
# out by hand (40.204 + 9.5471 and 41.778 + 9.3201), and a super missile for Samus
# (T11): her double jump starts at 2.1 * 0.9 = 1.89 and loses 0.066 a frame, rising
# 28 * 1.89 - 0.066 * 406 = 26.124, and her cannon is 9.9186 over her feet.
BY_HAND = {FOX: 49.751, FALCO: 51.098, SAMUS: 26.124 + 9.9186}
# Kirby's and Jigglypuff's speeds for each jump in the air, which the events read
# through multi_jump_desc (0x2D0) to measure their highest jumps (IsoTests checks
# them against the ISO). The code doesn't use them.
MULTI_DESC, MULTI_DESC_AT, JUMP_VEL_Y = 0x2D0, 0x2600, 0x14
MULTI_SPEEDS = {KIRBY: (2.0, 2.0, 1.73, 1.56, 1.33), PUFF: (1.65, 1.59, 1.47, 1.36, 1.25)}


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


def double_bits(value):
    return struct.unpack(">Q", struct.pack(">d", value))[0]


def code():
    """The C2 code's address and instructions, from the distributed text."""
    words = []
    for line in TEXT.read_text().splitlines():
        if line and line[0] not in '$*':
            words += [int(word, 16) for word in line.split()]
    assert words[0] >> 24 == 0xC2 and words[1] * 2 == len(words) - 2, 'one C2 code'
    return 0x80000000 | (words[0] & 0x1FFFFFF), words[2:]


def replaced(words):
    """The original instruction: the last one before the return slot and any nop padding."""
    at = len(words) - 2
    while words[at] == 0x60000000:
        at -= 1
    return words[at]


def table():
    """height_data: ([each kind's line over its feet], {Kirby: [5], Jigglypuff: [5]}), from the .asm."""
    text = re.search(r'\.macro height_data(.*?)\.endm', numbers.ASM.read_text(), re.S)[1]
    values = [f32(float(v)) for line in text.splitlines() if '.float' in line
              for v in line.split('#')[0].split('.float')[1].split(',')]
    assert len(values) == len(CAST) + 10
    return values[:len(CAST)], {KIRBY: values[len(CAST):len(CAST) + 5], PUFF: values[len(CAST) + 5:]}


LINES, MULTI = table()


def height(kind, used=1):
    """The next jump in the air's line over the feet, with `used` jumps used."""
    if kind in MULTI:
        return MULTI[kind][min(max(used - 1, 0), 4)]
    return LINES[kind]


def put_fighter(cpu, at, kind, y=0.0, air=1, used=1, state=FALL, atk=ATK_NONE, max_jumps=None):
    cpu.mem_write(at + KIND, struct.pack('>I', kind))
    cpu.mem_write(at + STATE, struct.pack('>I', state))
    cpu.mem_write(at + Y, struct.pack('>f', y))
    cpu.mem_write(at + AIR, struct.pack('>I', air))
    cpu.mem_write(at + MAX_JUMPS, struct.pack('>I', MAX.get(kind, 2) if max_jumps is None else max_jumps))
    cpu.mem_write(at + USED, bytes([used]))
    cpu.mem_write(at + ATK, struct.pack('>I', atk))
    hop, jump, mult, gravity, terminal = ATTRIBUTES.get(kind, (2.0, 3.0, 1.0, 0.1, 2.0))
    for offset, value in ((HOP_V, hop), (JUMP_V, jump), (AIR_JUMP_MULT, mult), (GRAVITY, gravity),
                          (TERMINAL, terminal)):
        cpu.mem_write(at + offset, struct.pack('>f', value))
    if kind in MULTI_SPEEDS:  # Where the game points it: their special attributes, here past FighterData.
        cpu.mem_write(at + MULTI_DESC, struct.pack('>I', at + MULTI_DESC_AT))
        cpu.mem_write(at + MULTI_DESC_AT + JUMP_VEL_Y, struct.pack('>5f', *MULTI_SPEEDS[kind]))


class Machine:
    """The code installed the way the Gecko handler installs a C2, with the
    game's functions it calls stubbed."""

    def __init__(self):
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x1800000)
        self.cpu.mem_map(0xCC000000, 0x10000)
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)  # Floating point on.
        self.cpu.reg_write(gpr(1), 0x817F0000)
        self.cpu.reg_write(gpr(13), R13)
        self.hook, words = code()
        self.original = replaced(words)
        end = CODE_AT + 4 * (len(words) - 1)
        words[-1] = 0x48000000 | ((self.hook + 4 - end) & 0x3FFFFFC)
        self.cpu.mem_write(CODE_AT, struct.pack(f">{len(words)}I", *words))
        self.w(self.hook, 0x48000000 | ((CODE_AT - self.hook) & 0x3FFFFFC))
        self.created, self.allocated = GOBJ, TRACKING
        self.players, self.slot_types, self.blast = {}, {}, (-224.0, 224.0)
        self.calls, self.fifo, self.track_proc, self.draw_link = [], [], None, None
        self.scene()
        # Only the natives' addresses: the code itself runs at full speed.
        self.cpu.hook_add(UC_HOOK_CODE, self.native, begin=0x80000000, end=0x80400000)
        self.cpu.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=FIFO, end=FIFO + 3)

    def w(self, address, value, kind="I"):
        self.cpu.mem_write(address, struct.pack(">" + kind, value))

    def scene(self, major=2, minor=2, local=None):
        """The scene (a VS match by default), and with local, Slippi's online data
        buffer with that port as yours; without it, no buffer."""
        self.w(SCENE, major << 24 | minor)
        self.w(ODB_POINTER, 0 if local is None else ODB)
        self.w(ODB, (local or 0) << 24)

    def native(self, cpu, address, size, _):
        name = NATIVES.get(address)
        if not name:
            return
        args = tuple(cpu.reg_read(gpr(n)) for n in range(3, 8))
        self.calls.append((name, args))
        # Clobber the volatile registers, cr0 and the volatile floats the way a real call may.
        for n in (0, 4, 5, 6, 7, 8, 9, 10, 11, 12):
            cpu.reg_write(gpr(n), 0xDEAD0000 | n)
        for n in range(14):
            cpu.reg_write(getattr(reg, f"UC_PPC_REG_FPR{n}"), 0x7FF8DEAD00000000 | n)
        cpu.reg_write(reg.UC_PPC_REG_CR0, 0)
        if name == 'GObj_Create':
            cpu.reg_write(gpr(3), self.created)
        elif name == 'HSD_MemAlloc':
            if self.allocated:
                # Fresh memory isn't cleared; a guard after the block catches an overrun.
                cpu.mem_write(self.allocated, b'\xA5' * (args[0] + 8))
            cpu.reg_write(gpr(3), self.allocated)
        elif name == 'GObj_AddUserData':
            self.w(args[0] + 0x2C, args[3])
        elif name == 'GObj_AddProc':
            self.track_proc = args[1]
        elif name == 'GObj_AddGXLink':
            self.draw_link = args[1]
        elif name == 'Player_GetEntity':
            assert args[0] < 6, 'slot in range'
            cpu.reg_write(gpr(3), self.players.get(args[0], 0))
        elif name == 'PlayerBlock_LoadSlotType':
            cpu.reg_write(gpr(3), self.slot_types.get(args[0], 0))
        elif name.startswith('Stage_GetBlastzone'):
            cpu.reg_write(reg.UC_PPC_REG_FPR1, double_bits(f32(self.blast[name == 'Stage_GetBlastzoneRight'])))
        elif name == 'COBJ_GetCurrent':
            cpu.reg_write(gpr(3), CURRENT_COBJ)
        cpu.reg_write(reg.UC_PPC_REG_PC, cpu.reg_read(reg.UC_PPC_REG_LR))

    def write(self, cpu, access, address, size, value, _):
        self.fifo.append((size, value & 0xFFFFFFFF))

    def named(self, name):
        return [args for called, args in self.calls if called == name]

    def registers(self):
        state = {n: self.cpu.reg_read(gpr(n)) for n in range(32) if n not in (2, 13)}
        state['lr'] = self.cpu.reg_read(reg.UC_PPC_REG_LR)
        state['cr'] = self.cpu.reg_read(reg.UC_PPC_REG_CR)
        return state

    def prime(self):
        """Distinct registers, and the link register a blr goes back to."""
        for n in range(32):
            if n not in (1, 2, 13):
                self.cpu.reg_write(gpr(n), 0x80100000 + n * 0x100)
        self.cpu.reg_write(gpr(1), 0x817F0000)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, RETURN)
        self.cpu.reg_write(reg.UC_PPC_REG_CR, 0x24680000)

    def start_match(self):
        """Run the hooked instruction. Returns the registers its original
        instruction alone leaves."""
        self.prime()
        self.w(SCRATCH, self.original)
        self.w(SCRATCH + 4, 0x48000000 | ((RETURN - SCRATCH - 4) & 0x3FFFFFC))  # b RETURN
        self.cpu.emu_start(SCRATCH, RETURN)
        wanted = self.registers()
        self.prime()
        self.calls = []
        self.w(self.hook + 4, 0x48000000 | ((RETURN - self.hook - 4) & 0x3FFFFFC))
        self.cpu.emu_start(self.hook, RETURN)
        return wanted

    def run(self, callback, *args):
        saved = {n: 0x81000000 + n for n in range(14, 32)}
        for n, value in saved.items():
            self.cpu.reg_write(gpr(n), value)
        sp = self.cpu.reg_read(gpr(1))
        self.calls, self.fifo = [], []
        for n, value in enumerate(args, 3):
            self.cpu.reg_write(gpr(n), value)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(callback, STOP, count=200000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP, 'returned'
        assert self.cpu.reg_read(gpr(1)) == sp, 'stack restored'
        for n, value in saved.items():
            assert self.cpu.reg_read(gpr(n)) == value, f'r{n} preserved'

    def track(self):
        """A frame: the proc, after the fighters move."""
        self.run(self.track_proc, GOBJ)

    def draw(self, pass_number=2):
        """The draw callback. Returns its lines, each (left x, right x, y, color), or None, and
        keeps which jump's dots each is in (PeakDots) in self.patterns. Each line must be one
        jump's dots across the blast zones, no farther out than REACH."""
        self.run(self.draw_link, GOBJ, pass_number)
        begins, widths = self.named('GXBegin'), self.named('HSD_StateSetLineWidth')
        if not begins:
            assert self.fifo == []
            return None
        assert [args[:3] for args in begins] == [(GX_LINES, 0, begins[0][2])]
        assert [args[:2] for args in widths] == [(WIDTH, 5)]
        assert [args[:3] for args in self.named('HSD_StateSetZMode')] == [(0, 7, 0)], 'no depth test'
        assert all(size == 4 for size, _ in self.fifo)
        words = [value for _, value in self.fifo]
        vertices = [(*struct.unpack(">3f", struct.pack(">3I", *words[i:i + 3])), words[i + 3])
                    for i in range(0, len(words), 4)]
        assert len(vertices) == begins[0][2], 'every vertex in the batch'
        left, right = max(f32(self.blast[0]), -REACH), min(f32(self.blast[1]), REACH)
        lines, self.patterns, at = [], [], 0
        while at < len(vertices):
            for jump, pattern in enumerate(JUMP_DOTS):
                dots = dashes(left, right, pattern)
                pieces = []
                for a, b in zip(vertices[at:at + 2 * len(dots):2], vertices[at + 1:at + 2 * len(dots):2]):
                    assert (a[1], a[3]) == (b[1], b[3]) and a[2] == b[2] == 0.0, (a, b)  # Level, one color, z 0.
                    pieces.append((a[0], b[0], a[1], a[3]))
                if dots and [p[:2] for p in pieces] == dots:
                    break
            else:
                raise AssertionError('the dots of a line')
            assert len({p[2:] for p in pieces}) == 1, 'one height and color'
            lines.append((left, right, *pieces[0][2:]))
            self.patterns.append(jump)
            at += 2 * len(dots)
        return lines

    def frame(self):
        self.track()
        return self.draw()

    @staticmethod
    def data(slot):
        return 0x80C80000 + slot * FIGHTER_SIZE

    def fighter(self, slot, kind, **fields):
        """Slot's fighter, its FighterData set from fields (put_fighter's)."""
        gobj = 0x80C00000 + slot * 0x100
        self.w(gobj + 0x2C, self.data(slot))
        put_fighter(self.cpu, self.data(slot), kind, **fields)
        self.players[slot] = gobj

    def set(self, slot, **fields):
        """Change some of a fighter's fields."""
        at = self.data(slot)
        for name, value in fields.items():
            offset, kind = {'kind': (KIND, 'I'), 'state': (STATE, 'I'), 'y': (Y, 'f'), 'air': (AIR, 'I'),
                            'atk': (ATK, 'I'), 'max_jumps': (MAX_JUMPS, 'I')}.get(name, (None, None))
            if name == 'used':
                self.cpu.mem_write(at + USED, bytes([value]))
            else:
                self.w(at + offset, value, kind)


class Probe:
    """tests/double_jump_height_probe.c: src/jump_lines.h's own rules."""

    FIGHTER, OUT = 0x80100000, 0x80104000

    def __init__(self):
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x100000, 0x100000)
        self.cpu.mem_map(0x80000000, 0x200000)
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)
        elf = PROBE.read_bytes()
        at = struct.unpack_from('>I', elf, 0x20)[0]
        stride, count = struct.unpack_from('>HH', elf, 0x2E)
        sections = [struct.unpack_from('>10I', elf, at + i * stride) for i in range(count)]
        self.symbols = {}
        for _, kind, flags, address, offset, size, link, _, _, entry in sections:
            if flags & 2 and size:
                self.cpu.mem_write(address, bytes(size) if kind == 8 else elf[offset:offset + size])
            if kind == 2:
                strings = sections[link]
                names = elf[strings[4]:strings[4] + strings[5]]
                for i in range(0, size, entry):
                    name, value = struct.unpack_from('>II', elf, offset + i)
                    self.symbols[names[name:].split(b'\0', 1)[0].decode()] = value
        self.call('TestReset')

    def call(self, name, *args):
        self.cpu.reg_write(gpr(1), 0x801F0000)
        for n, value in enumerate(args, 3):
            self.cpu.reg_write(gpr(n), value)
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(self.symbols[name], STOP, count=2000000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP, f'{name} returned'
        return self.cpu.reg_read(gpr(3))

    def frame(self):
        """TrackLines, then the lines DrawDoubleJump would draw, in its order: each one's height,
        which jump's dots it's in and its color."""
        self.call('TestStep', self.FIGHTER)
        count = self.call('TestLines', self.FIGHTER, self.OUT, self.OUT + 8, self.OUT + 16)
        ys, jumps, shades = (struct.unpack(f, self.cpu.mem_read(self.OUT + at, 8))
                             for f, at in (('>2f', 0), ('>2i', 8), ('>2i', 16)))
        return [(ys[i], jumps[i], SHADES[shades[i]]) for i in range(count)]


def build_probe():
    subprocess.run([
        'C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe' if os.name == 'nt' else
        os.path.join(os.environ.get('DEVKITPPC', '/opt/devkitpro/devkitPPC'), 'bin/powerpc-eabi-gcc'),
        '-O2', '-w', '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestReset,--unresolved-symbols=ignore-all',
        'tests/double_jump_height_probe.c', '-o', str(PROBE)
    ], cwd=ROOT, check=True)


class HookTests(unittest.TestCase):
    def test_the_hook_is_free_and_runs_once_a_match(self):
        hook, _ = code()
        self.assertEqual(hook, numbers.HOOK)
        self.assertTrue(HOOKED[0] <= hook < HOOKED[1], 'inside zz_0171ad4, which only StartMelee calls')
        # Every other code's addresses, from its text file, so the C codes (built from entry.S) count too.
        others = set()
        for text in (ROOT / 'slippi-gecko-codes').glob('*/*.txt'):
            if text.parent != numbers.FOLDER:
                words = [int(word, 16) for line in text.read_text().splitlines()
                         if line and line[0] not in '$*' for word in line.split()]
                at = 0
                while at < len(words):
                    self.assertEqual(words[at] >> 24, 0xC2, text.name)  # Each is one or more C2 codes.
                    others.add(0x80000000 | (words[at] & 0x1FFFFFF))
                    at += 2 + 2 * words[at + 1]
        self.assertGreater(len(others), 35)
        self.assertIn(0x80021A18, others)  # The Air Dodge Ledge Lines' ScreenFlash_Init, also called from StartMelee.
        self.assertFalse([other for other in others if HOOKED[0] <= other < HOOKED[1]])

    def test_natives_are_the_maps(self):
        names = {}
        for line in (ROOT / 'GTME01.map').read_text(errors='replace').splitlines():
            parts = line.split(maxsplit=4)
            if len(parts) == 5 and len(parts[0]) == 8:
                names[int(parts[0], 16)] = parts[4]
        for address, name in MAP_NAMES.items():
            self.assertEqual(names.get(address), name)

    def test_match_start_makes_the_tracking_proc_and_link_then_acts_like_the_replaced_instruction(self):
        m = Machine()
        wanted = m.start_match()
        self.assertEqual(m.original, 0x3C608047)  # lis r3,0x8047
        self.assertEqual(wanted[3], 0x80470000)
        self.assertEqual(m.registers(), wanted)  # r0 (the function's return address), LR and CR included.
        self.assertEqual([args[:3] for args in m.named('GObj_Create')], [(0, 7, 0)])
        self.assertEqual([args[0] for args in m.named('HSD_MemAlloc')], [TRACKING_SIZE])
        # Cleared tracking, freed with the GObj, and nothing past it touched.
        self.assertEqual(bytes(m.cpu.mem_read(TRACKING, TRACKING_SIZE + 8)), bytes(TRACKING_SIZE) + b'\xA5' * 8)
        self.assertEqual([args[:4] for args in m.named('GObj_AddUserData')], [(GOBJ, 4, HSD_FREE, TRACKING)])
        (gobj, proc, priority, _, _), = m.named('GObj_AddProc')
        self.assertEqual((gobj, priority), (GOBJ, 15))  # After the fighters move, as Grabs-ercise tracks.
        (gobj, link, gx, gx_priority, _), = m.named('GObj_AddGXLink')
        self.assertEqual((gobj, gx, gx_priority), (GOBJ, 5, 0))
        self.assertEqual([name for name, _ in m.calls],
                         ['GObj_Create', 'HSD_MemAlloc', 'GObj_AddUserData', 'GObj_AddProc', 'GObj_AddGXLink'])
        for callback in (proc, link):
            self.assertTrue(CODE_AT <= callback < CODE_AT + 0x1000)
        self.assertNotEqual(proc, link)

    def test_a_failed_gobj_or_allocation_skips_the_rest(self):
        for failed in ('created', 'allocated'):
            with self.subTest(failed=failed):
                m = Machine()
                setattr(m, failed, 0)
                wanted = m.start_match()
                self.assertEqual(m.named('GObj_AddProc') + m.named('GObj_AddGXLink'), [])
                self.assertEqual(m.registers(), wanted)


class LineTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.m.start_match()

    def line(self, kind, y, used=1):
        return f32(f32(y) + height(kind, used))

    def assertLines(self, actual, ys, jumps=None, colors=None):
        """The lines at ys across the blast zones in colors (red), each in jumps' dots (the first's)."""
        self.assertEqual(actual, [(-224.0, 224.0, y, color) for y, color in zip(ys, colors or [RED] * len(ys))])
        self.assertEqual(self.m.patterns, jumps or [0] * len(ys))

    def test_the_table_is_the_events(self):
        # Everyone but Fox, Falco and Samus: src/jump_lines.h's JumpTops double jumps and
        # MultiJumpTops, which it prints to 4 places. Fox and Falco: a laser at the double jump's
        # peak, and Samus a super missile (BY_HAND).
        source = (ROOT / 'src/jump_lines.h').read_text()
        tops = [float(row.split(',')[2]) for row in
                re.findall(r'\{([\d.]+f, [\d.]+f, [\d.]+)f\}, //', re.search(r'JumpTops\[.*?\{(.*?)\n\};', source, re.S)[1])]
        self.assertEqual(len(tops), len(CAST))
        for kind in CAST:
            with self.subTest(kind=kind):
                if kind in BY_HAND:
                    self.assertAlmostEqual(LINES[kind], BY_HAND[kind], delta=.0005)
                else:
                    self.assertAlmostEqual(LINES[kind], tops[kind], delta=.00006)
        self.assertIn('if (JumpLines_Missiles(ft)) return lines->dj_rise + SAMUS_MISSILE_RISE;', source)
        multi = re.search(r'MultiJumpTops\[2\]\[JUMP_LINES_MULTI\] = \{(.*?)\n\};', source, re.S)[1]
        for kind, row in zip((KIRBY, PUFF), re.findall(r'\{(.*?)\}', multi)):
            for got, want in zip(MULTI[kind], (float(v.strip().rstrip('f')) for v in row.split(','))):
                self.assertAlmostEqual(got, want, delta=.00006)
            self.assertEqual(MULTI[kind][0], LINES[kind])  # The first jump in the air is the table's.
        self.assertEqual(LINES[NANA], LINES[POPO])

    def test_the_rules_and_drawing_are_the_events(self):
        source = (ROOT / 'src/jump_lines.h').read_text()
        # Red unless picked otherwise, base shade (ShadedColor): LineColors' red at alpha 230.
        self.assertIn('if (color < 0 || color >= TM_TARGETS_COLOR_COUNT) color = TM_LINE_DOUBLE_JUMP_DEFAULT;', source)
        self.assertIn('#define TM_LINE_DOUBLE_JUMP_DEFAULT (TM_COLOR_RED - TM_COLOR_WHITE)',
                      (ROOT / 'src/settings.h').read_text())
        self.assertIn('{255, 255, 255}, {255, 70, 70},', (ROOT / 'src/laser_lines.h').read_text())
        self.assertIn('GXColor c = ShadedColor(color, shade);', source)
        self.assertIn('float y = JumpLines_DoubleJumpLine(lines, ft);', source)
        self.assertIn('JumpLines_DrawDots(&y, JumpLines_NextJump(ft), 1, color, SHADE_BASE);', source)
        # The last jump used, held first in its dots and darkened: 3/5 of each channel.
        self.assertIn('if (lines->frozen) JumpLines_DrawDots(&lines->held, lines->held_jump, 1, color, SHADE_DARK);',
                      source)
        self.assertLess(source.index('SHADE_DARK);'), source.index('SHADE_BASE);'))
        self.assertIn('v = shade == SHADE_DARK ? v * 3 / 5 :', (ROOT / 'src/laser_lines.h').read_text())
        self.assertIn('enum { SHADE_DARK, SHADE_BASE, SHADE_LIGHT };', (ROOT / 'src/laser_lines.h').read_text())
        self.assertEqual(RED, int.from_bytes(bytes([255 * 230 // 255, 70 * 230 // 255, 70 * 230 // 255, 230]), 'big'))
        self.assertEqual(DARK, int.from_bytes(bytes([v * 3 // 5 * 230 // 255 for v in (255, 70, 70)] + [230]), 'big'))
        # The dots, as far out: each jump in the air's (PeakDots), the first dense and Kirby's and
        # Jigglypuff's later ones in groups, the code's table.
        self.assertIn('PeakDashes(left, right, ys[i], &PeakDots[first + i], ', source)
        self.assertIn('#define JUMP_LINES_DOTS_REACH 1200.f', source)
        dots = (ROOT / 'src/peak_dashes.h').read_text()
        self.assertIn('#define PEAK_DOT .5f', dots)
        self.assertIn('#define PEAK_DOT_EVERY 1.5f', dots)
        self.assertIn('#define PEAK_JUMPS 5', dots)
        self.assertIn('#define JUMP_LINES_MULTI PEAK_JUMPS', source)
        rows = re.findall(r'\{PEAK_DOT, ([\w.]+?)f?, (\d), ([\w.]+?)f?\}', re.search(
            r'PeakDots\[PEAK_JUMPS\] = \{(.*?)\n\};', dots, re.S)[1])
        names = {'PEAK_DOT_EVERY': 1.5, '0': 0.0}
        self.assertEqual([(0.5, float(names.get(e, e)), int(g), names.get(a, a)) for e, g, a in rows],
                         [(*p, 1, 0.0)[:4] if len(p) == 2 else p for p in JUMP_DOTS])
        inc = (numbers.FOLDER / 'double-jump-height.inc').read_text()
        table = re.search(r'^(\s*\.float [\d.]+\s+# D_PATTERNS.*?)^\s*height_data', inc, re.S | re.M)[1]
        words = re.findall(r'\.(?:float|long) ([\d.]+)', table)
        self.assertEqual([(float(words[i]), int(words[i + 1])) for i in range(0, len(words), 2)],
                         [(p[1], (*p, 1)[2]) for p in JUMP_DOTS])
        # The code steps out to the first dots by 60 from -1200: whole numbers of each every.
        self.assertIn('.float 60.0                      # D_SKIP', inc)
        for pattern in JUMP_DOTS:
            self.assertEqual((60 % pattern[1], 1200 % pattern[1]), (0, 0))
        # A jump in the air: JumpAerialF or B, or Kirby's ten states and Jigglypuff's five from 341.
        self.assertIn('#define MULTI_JUMP_FIRST 341', source)
        self.assertIn('int states = ft->kind == FTKIND_KIRBY ? 2 * JUMP_LINES_MULTI : '
                      'ft->kind == FTKIND_JIGGLYPUFF ? JUMP_LINES_MULTI : 0;', source)
        self.assertIn('return state == ASID_JUMPAERIALF || state == ASID_JUMPAERIALB ||', source)
        # No depth test, as the code's. The events draw it behind the fighters (LINES_GX_LINK).
        self.assertIn('.size = PEAK_LINE_WIDTH, .no_depth = true', source)
        self.assertIn('#define PEAK_LINE_WIDTH 12', (ROOT / 'src/laser_lines.h').read_text())
        helpless = re.search(r'static inline bool SideBHelpless\(int kind\) \{\s*return (.*?);', source, re.S)[1]
        names = {'FOX': FOX, 'FALCO': FALCO, 'FALCON': FALCON, 'GANONDORF': GANONDORF, 'POPO': POPO,
                 'NANA': NANA, 'YOSHI': YOSHI, 'ZELDA': ZELDA}
        self.assertEqual({names[k] for k in re.findall(r'FTKIND_(\w+)', helpless)}, SIDE_B_HELPLESS)
        self.assertIn('return ft->kind == FTKIND_YOSHI || ft->kind == FTKIND_JIGGLYPUFF;', source)
        self.assertIn('GObj_AddProc(lines, TrackLines, 15);', (ROOT / 'src/grabercise.c').read_text())

    def test_each_kinds_line_in_the_air_with_its_jump(self):
        for kind in CAST:
            with self.subTest(kind=kind):
                self.m.fighter(0, kind, y=12.5, used=1)
                self.assertLines(self.m.frame(), [self.line(kind, 12.5)])
        # It follows the fighter each frame.
        self.m.set(0, y=-40.25)
        self.assertLines(self.m.frame(), [self.line(ROY, -40.25)])

    def test_fox_falco_and_samus_by_hand(self):
        for kind, by_hand in BY_HAND.items():
            self.m.fighter(0, kind, y=0.0)
            (_, _, y, _), = self.m.frame()
            self.assertAlmostEqual(y, by_hand, delta=.0005)

    def test_none_without_the_jump(self):
        self.m.fighter(0, MARTH, y=10.0, air=0, used=0, state=14)  # Standing.
        self.assertIsNone(self.m.frame())
        self.m.fighter(0, MARTH, y=10.0, used=2)  # Both jumps used.
        self.assertIsNone(self.m.frame())
        cases = [(REBIRTHWAIT, False), (REBIRTHWAIT + 1, True), (FALLSPECIAL - 1, True), (FALLSPECIAL, False),
                 (FALLSPECIALB, False), (FALLSPECIALB + 1, True), (ESCAPEAIR - 1, True), (ESCAPEAIR, False),
                 (ESCAPEAIR + 1, True), (CLIFFCATCH - 1, True), (CLIFFCATCH, False), (CLIFFESCAPEQUICK, False),
                 (CLIFFESCAPEQUICK + 1, True), (0, False), (4, False)]
        for state, shown in cases:
            with self.subTest(state=state):
                self.m.fighter(0, MARTH, y=10.0, state=state)
                self.assertEqual(self.m.draw() is not None, shown)

    def test_up_b_and_helpless_side_bs_take_it_away(self):
        for kind in CAST:
            for atk, shown in ((ATK_SPECIALHI, kind in (YOSHI, PUFF)), (ATK_SPECIALS, kind not in SIDE_B_HELPLESS),
                               (ATK_SPECIALN, True), (ATK_SPECIALLW, True), (ATK_NONE, True)):
                with self.subTest(kind=kind, atk=atk):
                    self.m.fighter(0, kind, y=5.0, state=345 if kind != KIRBY else 360, atk=atk)
                    self.assertEqual(self.m.draw() is not None, shown)

    def test_a_jump_holds_the_line_until_landing_the_ledge_or_a_ko(self):
        for end, fields in (('landing', {'air': 0, 'state': 42}), ('ledge', {'state': CLIFFCATCH}),
                            ('ko', {'state': 4}), ('rebirth', {'state': REBIRTHWAIT})):
            with self.subTest(end=end):
                m = self.m
                m.fighter(0, MARTH, y=20.0, used=1, state=FALL)
                self.assertLines(m.frame(), [self.line(MARTH, 20.0)])
                m.set(0, y=23.5, used=2, state=JUMPAERIALF)  # It jumped, and has moved up its first frame:
                self.assertLines(m.frame(), [self.line(MARTH, 20.0)], colors=[DARK])  # held, darkened.
                for state, y in ((JUMPAERIALF, 60.0), (ATTACKAIRN, 50.0), (FALLSPECIAL, 10.0), (FALLAERIAL, -30.0)):
                    m.set(0, state=state, y=y)
                    self.assertLines(m.frame(), [self.line(MARTH, 20.0)], colors=[DARK])
                m.set(0, **fields)
                self.assertIsNone(m.frame())
                m.set(0, air=1, state=FALL)  # Still nothing, with no jump left.
                self.assertIsNone(m.frame())

    def test_the_jump_coming_back_lets_it_go_and_shows_it_live(self):
        m = self.m
        m.fighter(0, FALCON, y=20.0, used=1)
        m.frame()
        m.set(0, used=2, state=JUMPAERIALB)
        self.assertLines(m.frame(), [self.line(FALCON, 20.0)], colors=[DARK])
        m.set(0, used=1, state=FALL, y=-5.0)  # The ledge gives it back.
        self.assertLines(m.frame(), [self.line(FALCON, -5.0)])

    def test_up_b_spends_it_without_holding(self):
        m = self.m
        m.fighter(0, FOX, y=20.0, used=1)
        m.frame()
        m.set(0, used=2, state=355, atk=ATK_SPECIALHI)
        self.assertIsNone(m.frame())

    def test_kirby_and_jigglypuff_each_jump_in_the_air(self):
        for kind, met in ((KIRBY, 5), (PUFF, 0)):
            with self.subTest(kind=kind):
                self.m = m = Machine()
                m.start_match()
                m.fighter(0, kind, y=0.0, used=1)
                self.assertLines(m.frame(), [self.line(kind, 0.0, 1)])
                held = self.line(kind, 0.0, 1)
                for used in range(2, 6):  # Each jump holds its line, dark, in its dots, and shows the
                    y = used * 10.0      # next one's live, in its sparser dots: only the last one used holds.
                    m.set(0, used=used, y=y, state=MULTI_JUMP_FIRST + used - 2 + met)  # Kirby's Met states too.
                    self.assertLines(m.frame(), [held, self.line(kind, y, used)], [used - 2, used - 1], [DARK, RED])
                    m.set(0, y=y + 4, state=FALLAERIAL)  # Falling from it, the live one follows.
                    self.assertLines(m.frame(), [held, self.line(kind, y + 4, used)], [used - 2, used - 1],
                                     [DARK, RED])
                    held = self.line(kind, y + 4, used)
                # After the last, it holds alone, through aerials and the fall too.
                for state in (MULTI_JUMP_FIRST + 4 + met, ATTACKAIRN, FALLAERIAL):
                    m.set(0, used=6, y=60.0, state=state)
                    self.assertLines(m.frame(), [held], [4], [DARK])
                m.set(0, air=0, used=0, y=0.0, state=42)  # Landing lets it go and gives them back.
                self.assertIsNone(m.frame())
                m.set(0, air=1, used=1, state=FALL)
                self.assertLines(m.frame(), [self.line(kind, 0.0, 1)])
        # Off the ledge, none used: the first jump's.
        self.m.fighter(0, KIRBY, y=0.0, used=0)
        self.assertLines(self.m.frame(), [self.line(KIRBY, 0.0, 1)])

    def test_kirbys_later_jumps_dots_by_hand(self):
        # Two jumps used, his second in the air next: pairs of dots from each multiple of 6, so from
        # -228 (both before -224), -222 and -220.5, then -216 and -214.5, and on to 222 and 223.5.
        m = self.m
        m.fighter(0, KIRBY, y=0.0, used=2, state=MULTI_JUMP_FIRST)
        m.frame()
        words = [value for _, value in m.fifo]
        xs = [struct.unpack('>f', struct.pack('>I', words[i]))[0] for i in range(0, len(words), 4)]
        self.assertEqual(m.named('GXBegin')[0][2], 2 * 2 * 75)
        self.assertEqual((xs[:8], xs[-4:]), ([-222, -221.5, -220.5, -220, -216, -215.5, -214.5, -214],
                                             [222, 222.5, 223.5, 224]))
        # His fifth: fives from each multiple of 20, the one from 220 cut after 223.5's.
        m.set(0, used=5, state=FALLAERIAL)
        m.frame()
        self.assertEqual(m.named('GXBegin')[0][2], 2 * (5 * 22 + 3))
        self.assertEqual(m.patterns, [4])

    def test_lines_in_different_dots_share_the_batch(self):
        m = self.m
        m.fighter(0, MARTH, y=0.0)
        m.fighter(1, PUFF, y=20.0, used=3, state=MULTI_JUMP_FIRST + 1)
        m.fighter(2, KIRBY, y=-10.0, used=1)
        self.assertLines(m.frame(), [self.line(MARTH, 0.0), self.line(PUFF, 20.0, 3), self.line(KIRBY, -10.0, 1)],
                         [0, 2, 0])
        self.assertEqual(m.named('GXBegin')[0][2], sum(2 * len(dashes(-224.0, 224.0, JUMP_DOTS[j])) for j in (0, 2, 0)))
        # Held ones too, in their colors: each port's held line, then its live one.
        m.set(0, used=2, state=JUMPAERIALF)
        m.set(1, used=4, state=MULTI_JUMP_FIRST + 2, y=25.0)
        self.assertLines(m.frame(), [self.line(MARTH, 0.0), self.line(PUFF, 20.0, 3), self.line(PUFF, 25.0, 4),
                                     self.line(KIRBY, -10.0, 1)], [0, 2, 3, 0], [DARK, DARK, RED, RED])
        self.assertEqual(m.named('GXBegin')[0][2],
                         sum(2 * len(dashes(-224.0, 224.0, JUMP_DOTS[j])) for j in (0, 2, 3, 0)))

    def test_zelda_turning_into_sheik(self):
        m = self.m
        m.fighter(0, ZELDA, y=0.0)
        self.assertLines(m.frame(), [self.line(ZELDA, 0.0)])
        m.set(0, kind=SHEIK)
        self.assertLines(m.frame(), [self.line(SHEIK, 0.0)])

    def test_only_yours(self):
        m = self.m
        m.fighter(1, MARTH, y=0.0)
        m.fighter(3, FOX, y=30.0)
        m.fighter(4, PIKACHU, y=-10.0)
        m.slot_types = {4: 1}  # A CPU.
        self.assertLines(m.frame(), [self.line(MARTH, 0.0), self.line(FOX, 30.0)])  # Each human's, in slot order.
        self.assertEqual([args[0] for args in m.named('PlayerBlock_LoadSlotType')], [1, 3, 4])
        m.scene(8, 2, local=3)  # Slippi online, you in port 4: only yours.
        self.assertLines(m.frame(), [self.line(FOX, 30.0)])
        self.assertEqual(m.named('PlayerBlock_LoadSlotType'), [])
        for major, minor, local in (2, 2, 3), (8, 2, None), (8, 0, 3):
            with self.subTest(scene=(major, minor), local=local):  # Otherwise the slot types decide.
                m.scene(major, minor, local)
                self.assertEqual(len(m.frame()), 2)

    def test_every_port_tracks_its_own(self):
        m = self.m
        for slot in range(6):
            m.fighter(slot, MARTH, y=slot * 10.0)
        m.frame()
        for slot in range(6):  # Everyone moves up 3, and the even ports jump.
            m.set(slot, y=slot * 10.0 + 3)
            if slot % 2 == 0:
                m.set(slot, used=2, state=JUMPAERIALF)
        self.assertLines(m.frame(), [self.line(MARTH, slot * 10.0 + 3 * (slot % 2)) for slot in range(6)],
                         colors=[RED if slot % 2 else DARK for slot in range(6)])

    def test_not_the_cast_or_no_fighter_draws_nothing_and_forgets(self):
        m = self.m
        for kind in (27, 28, 29, 32, 0xFFFFFFFF):  # Master Hand, the Wireframes, Sandbag, none.
            with self.subTest(kind=kind):
                m.fighter(0, kind, y=0.0)
                self.assertIsNone(m.frame())
        for gone in ('kind', 'port', 'data'):
            with self.subTest(gone=gone):
                m.fighter(0, MARTH, y=20.0)
                m.frame()
                m.set(0, used=2, state=JUMPAERIALF)
                self.assertLines(m.frame(), [self.line(MARTH, 20.0)], colors=[DARK])
                if gone == 'kind':
                    m.set(0, kind=32)
                elif gone == 'port':
                    del m.players[0]
                else:
                    m.w(m.players[0] + 0x2C, 0)
                m.frame()
                m.fighter(0, MARTH, y=0.0, used=2, state=FALL)
                self.assertIsNone(m.frame())  # Nothing held from before.

    def test_the_line_is_densely_dotted_by_hand(self):
        # Dots half a unit long from every multiple of 1.5, cut to the blast zones: -224 is in the
        # gap after the dot from -225, so the first starts at -223.5, and the last, from 223.5,
        # ends at 224. 299 dots, two vertices each.
        m = self.m
        m.fighter(0, MARTH, y=0.0)
        m.frame()
        words = [value for _, value in m.fifo]
        xs = [struct.unpack('>f', struct.pack('>I', words[i]))[0] for i in range(0, len(words), 4)]
        self.assertEqual(m.named('GXBegin')[0][2], 2 * 299)
        self.assertEqual((xs[:4], xs[-2:]), ([-223.5, -223.0, -222.0, -221.5], [223.5, 224.0]))

    def test_drawing_skips_other_passes_and_reaches_the_live_blast_zones(self):
        m = self.m
        m.fighter(0, MARTH, y=0.0)
        for pass_number in (0, 1, 3):
            m.run(m.draw_link, GOBJ, pass_number)
            self.assertEqual(m.calls, [])
        m.blast = (-175.7, 173.6)
        self.assertEqual(m.frame(), [(f32(-175.7), f32(173.6), self.line(MARTH, 0.0), RED)])
        self.assertEqual((len(m.named('Stage_GetBlastzoneLeft')), len(m.named('Stage_GetBlastzoneRight'))), (1, 1))
        # Far-off blast zones: the dots stop REACH out, so the batch stays small.
        m.blast = (-5000.0, 3000.0)
        self.assertEqual(m.frame(), [(-REACH, REACH, self.line(MARTH, 0.0), RED)])
        self.assertEqual(m.named('GXBegin')[0][2], 2 * len(dashes(-REACH, REACH, DOTS)))
        # Nothing to draw: no GX setup at all.
        m.set(0, air=0)
        self.assertIsNone(m.frame())
        self.assertEqual([name for name, _ in m.calls], ['Player_GetEntity', 'PlayerBlock_LoadSlotType'] +
                         ['Player_GetEntity'] * 5)

    def test_drawing_doesnt_track(self):
        # Paused, the proc doesn't run: drawing again and again holds what it showed.
        m = self.m
        m.fighter(0, MARTH, y=20.0)
        m.frame()
        m.set(0, used=2, state=JUMPAERIALF, y=25.0)
        m.track()
        for _ in range(3):
            self.assertLines(m.draw(), [self.line(MARTH, 20.0)], colors=[DARK])
        m.set(0, y=40.0)
        self.assertLines(m.draw(), [self.line(MARTH, 20.0)], colors=[DARK])
        self.assertEqual(bytes(m.cpu.mem_read(TRACKING, 4)), bytes(4))  # Not ready: only the proc writes it.


class EventTests(unittest.TestCase):
    """The code against src/jump_lines.h on the same fighter states, frame by frame."""

    @classmethod
    def setUpClass(cls):
        build_probe()

    STATES = (list(range(0, 16)) + [25, 26, JUMPAERIALF, JUMPAERIALB, FALL, FALLAERIAL, 34, FALLSPECIAL, 36,
              FALLSPECIALB, 38, 42, ATTACKAIRN, 66, ESCAPEAIR - 1, ESCAPEAIR, ESCAPEAIR + 1]
              + list(range(CLIFFCATCH - 1, CLIFFESCAPEQUICK + 2)) + list(range(MULTI_JUMP_FIRST - 1, 352)))
    AERIAL = (FALL, FALLAERIAL, 34, ATTACKAIRN, 66, JUMPAERIALF, JUMPAERIALB, FALLSPECIAL)
    ATTACKS = (ATK_NONE, ATK_NONE, ATK_NONE, ATK_SPECIALN, ATK_SPECIALS, ATK_SPECIALHI, ATK_SPECIALLW)

    @classmethod
    def frames(cls, kind, count, rng, counts=None):
        """Fighter states frame by frame: jumps in the air, drifting through aerial states, and
        random changes to one or two fields (landing, the ledge, KOs, specials, jumps coming back)."""
        fields = {'state': FALL, 'y': 0.0, 'air': 1, 'used': 1, 'atk': ATK_NONE}
        top = MAX.get(kind, 2)
        for _ in range(count):
            yield dict(fields)
            action = rng.random()
            if action < .2:  # A jump in the air, whether or not one could come.
                jump = MULTI_JUMP_FIRST + min(fields['used'], 5) - 1 if kind in MULTI else rng.choice(
                    (JUMPAERIALF, JUMPAERIALB))
                if kind == KIRBY and rng.random() < .5:
                    jump += 5  # The decomp's JumpAerialF1Met to F5Met.
                fields.update(state=jump, air=1, atk=ATK_NONE, used=min(fields['used'] + 1, top),
                              y=f32(fields['y'] + rng.uniform(0, 6)))
            elif action < .55:  # Drifting along in the air.
                fields.update(state=rng.choice(cls.AERIAL), y=f32(fields['y'] + rng.uniform(-8, 8)))
                if rng.random() < .2:
                    fields['atk'] = rng.choice(cls.ATTACKS)
            else:
                for name in rng.sample(('state', 'y', 'air', 'used', 'atk'), rng.choice((1, 1, 2))):
                    fields[name] = {
                        'state': lambda: rng.choice(cls.STATES),
                        'y': lambda: f32(rng.uniform(-120, 160)),
                        'air': lambda: int(rng.random() < .85),
                        'used': lambda: rng.randrange(top + 1),
                        'atk': lambda: rng.choice(cls.ATTACKS),
                    }[name]()

    def test_the_whole_cast_frame_by_frame(self):
        rng = random.Random(1102)
        shown = {'live': 0, 'held': 0, 'both': 0, 'none': 0}
        for kind in CAST:
            with self.subTest(kind=kind):
                m, probe = Machine(), Probe()
                m.start_match()
                for frame, fields in enumerate(self.frames(kind, 600 if kind in MULTI else 300, rng)):
                    m.fighter(0, kind, **fields)
                    put_fighter(probe.cpu, Probe.FIGHTER, kind, **fields)
                    drawn = m.frame() or []
                    self.assertSame(drawn, probe.frame(), m, (frame, fields))
                    colors = tuple(color for *_, color in drawn)
                    shown[{(): 'none', (RED,): 'live', (DARK,): 'held', (DARK, RED): 'both'}[colors]] += 1
        # Every way the lines show, many times over: both only for Kirby and Jigglypuff.
        self.assertGreater(min(shown.values()), 400, shown)
        self.assertGreater(min(shown['live'], shown['held'], shown['none']), 1000, shown)

    def assertSame(self, drawn, wanted, m, msg):
        """The code drew the lines src/jump_lines.h would, in its order, dots and colors."""
        self.assertEqual([color for *_, color in drawn], [color for *_, color in wanted], msg)
        self.assertEqual(m.patterns if drawn else [], [jump for _, jump, _ in wanted], msg)
        for (_, _, y, _), (want, _, _) in zip(drawn, wanted):
            self.assertAlmostEqual(y, want, delta=.0002, msg=msg)

    def test_zelda_and_sheik_swapping(self):
        rng = random.Random(19)
        m, probe = Machine(), Probe()
        m.start_match()
        for frame in range(300):
            fields = {'state': rng.choice(self.STATES), 'y': f32(rng.uniform(-50, 50)),
                      'air': int(rng.random() < .9), 'used': rng.randrange(3), 'atk': rng.choice(self.ATTACKS)}
            kind = rng.choice((ZELDA, SHEIK))
            m.fighter(0, kind, **fields)
            put_fighter(probe.cpu, Probe.FIGHTER, kind, **fields)
            self.assertSame(m.frame() or [], probe.frame(), m, (frame, kind, fields))


@unittest.skipUnless((ROOT / "melee.iso").exists(), "needs a vanilla melee.iso at the repo root")
class IsoTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.iso = open(ROOT / "melee.iso", "rb")
        cls.iso.seek(0x420)
        cls.dol_at = struct.unpack('>I', cls.iso.read(4))[0]
        cls.iso.seek(cls.dol_at)
        header = cls.iso.read(0x100)
        cls.sections = list(zip(struct.unpack_from('>18I', header, 0), struct.unpack_from('>18I', header, 0x48),
                                struct.unpack_from('>18I', header, 0x90)))

    @classmethod
    def tearDownClass(cls):
        cls.iso.close()

    def test_the_asm_matches_the_iso(self):
        self.assertEqual(numbers.ASM.read_text(), numbers.asm(*numbers.heights(self.iso)))

    def test_fox_falco_and_samuss_attributes_are_the_isos(self):
        sys.path.insert(0, str(ROOT / 'scripts'))
        import laser_heights
        for kind, name in ((FOX, 'Fox'), (FALCO, 'Falco')):
            a = laser_heights.Fighter(self.iso, name).attr
            want = (a['hop_v'], a['jump_v'], a['air_jump_mult'], a['gravity'], a['terminal'])
            self.assertEqual(tuple(map(f32, ATTRIBUTES[kind])), tuple(map(f32, want)))
        import jump_tops
        attrs = {}
        jump_tops.measure(self.iso, attrs)
        a = attrs[SAMUS]
        want = (a['hop_v'], a['jump_v'], a['air_jump_mult'], a['gravity'], a['terminal'])
        self.assertEqual(tuple(map(f32, ATTRIBUTES[SAMUS])), tuple(map(f32, want)))
        # Her cannon, which src/jump_lines.h's SAMUS_MISSILE_RISE holds to 4 places.
        import samus_missile
        cannon = samus_missile.missile(self.iso)['cannon']
        self.assertAlmostEqual(cannon, 9.9186, delta=.00006)
        self.assertIn('#define SAMUS_MISSILE_RISE 9.9186f', (ROOT / 'src/jump_lines.h').read_text())
        for kind in (KIRBY, PUFF):
            self.assertEqual(tuple(map(f32, MULTI_SPEEDS[kind])), tuple(map(f32, attrs[kind]['multi'])))

    def test_the_hook_replaces_the_vanilla_instruction_in_a_function_only_start_melee_calls(self):
        hook, words = code()
        offset, address, size = next(s for s in self.sections if s[1] <= hook < s[1] + s[2])
        self.iso.seek(self.dol_at + offset)
        text = self.iso.read(size)
        self.assertEqual(struct.unpack_from('>I', text, hook - address)[0], replaced(words))
        callers = []
        for at in range(0, size, 4):
            word = struct.unpack_from('>I', text, at)[0]
            if word >> 26 == 18 and word & 3 == 1:  # bl
                target = address + at + ((word & 0x3FFFFFC) ^ 0x2000000) - 0x2000000
                if target == HOOKED[0]:
                    callers.append(address + at)
        self.assertEqual(callers, [0x8016E8E4])  # In StartMelee, after the stage, fighters and HUD are set up.
        self.assertEqual(struct.unpack_from('>I', text, HOOKED[1] - 4 - address)[0], 0x4E800020)  # It ends there.
        # Its first instructions: mflr r0, the hooked lis r3,0x8047, stw r0,4(r1).
        self.assertEqual(struct.unpack_from('>3I', text, HOOKED[0] - address), (0x7C0802A6, 0x3C608047, 0x90010004))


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
        self.assertFalse([w for w in writes if HOOKED[0] <= w < HOOKED[1]])


if __name__ == "__main__":
    unittest.main()
