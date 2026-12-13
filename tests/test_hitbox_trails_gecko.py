"""Execute the distributed Hitbox Trails Gecko payloads (Very Fast and Instant,
each also translucent, behind the fighters, or both) in a PowerPC emulator.

python scripts/build_hitbox_trails_gecko.py
python tests/test_hitbox_trails_gecko.py -v
Requires Unicorn (the existing build/test-deps install is supported). The
native functions the code calls are stubbed and its capsule draws are
recorded, so this checks what it asks the game to draw, not the picture.
"""
from pathlib import Path
import random
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
sys.path.insert(0, str(ROOT / "build/actionable-gecko/deps"))
from unicorn import Uc, UC_ARCH_PPC, UC_MODE_32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE
from unicorn import ppc_const as reg

GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-very-fast.gct"
INSTANT_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-instant.gct"
TRANSLUCENT_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-very-fast-translucent.gct"
TRANSLUCENT_INSTANT_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-instant-translucent.gct"
BEHIND_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-very-fast-behind.gct"
INSTANT_BEHIND_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-instant-behind.gct"
TRANSLUCENT_BEHIND_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-very-fast-behind-translucent.gct"
TRANSLUCENT_INSTANT_BEHIND_GCT = ROOT / "slippi-gecko-codes/hitbox-trails/hitbox-trails-instant-behind-translucent.gct"
# Each code drawn over the fighters, with its Behind version.
BEHIND_PAIRS = ((GCT, BEHIND_GCT), (INSTANT_GCT, INSTANT_BEHIND_GCT), (TRANSLUCENT_GCT, TRANSLUCENT_BEHIND_GCT),
                (TRANSLUCENT_INSTANT_GCT, TRANSLUCENT_INSTANT_BEHIND_GCT))
STOP, HOOK, R13 = 0x80004000, 0x8016E730, 0x804DB6A0
MARKER = HOOK + 12  # Inside the stubbed native StartMelee.
TRAILS_GOBJ, HEAP, LOOKUP = 0x80E00000, 0x80E10000, 0x80E20000
FIGHTER_GOBJ, FIGHTER = 0x80D00000, 0x80D10000
ITEM_GOBJ, ITEM = 0x80D80000, 0x80D90000
PLAYERS, FRAME = 0x80453080, 0x8046B6C4  # Player blocks; MatchInfo (0x8046B6A0) + 0x24.
BANK_SIZE, CAPACITY = 0x140C, 128
GOBJ_CREATE, GOBJ_ADD_PROC, GOBJ_ADD_GX = 0x803901F0, 0x8038FD54, 0x8039069C
GOBJ_ADD_USER, MEM_ALLOC, MEM_FREE = 0x80390B68, 0x8037F1E4, 0x8037F1B0
SUBCHAR_GOBJ, DRAW_CAPSULE = 0x8003418C, 0x80008FC8
# Fighter and item layouts (MexTK): hitboxes, ftHit/itHit fields, dead flag, owner.
FT_HIT, FT_HIT_SIZE, IT_HIT, IT_HIT_SIZE = 0x914, 0x138, 0x5D4, 0x13C
HIT_DMG, HIT_SIZE, HIT_POS, HIT_PREV = 0x8, 0x1C, 0x4C, 0x58
FT_DEAD, IT_OWNER = 0x221F, 0x518
PORT_COLORS = [0xFF4646C8, 0x4691FFC8, 0xFFE141C8, 0x4BE164C8]
CPU_COLOR = 0xB4B4B4C8
# A stand-in for StartMelee from its second instruction: a frame and a marker.
START_MELEE_REST = bytes.fromhex("90010004 9421FFF0 60000000 80010014 38210010 7C0803A6 4E800020")


def gpr(n):
    return getattr(reg, f"UC_PPC_REG_{n}")


def fpr(n):
    return getattr(reg, f"UC_PPC_REG_FPR{n}")


def f32(value):
    return struct.unpack(">f", struct.pack(">f", value))[0]


# Current and history alphas: TM_TRAIL_*_ALPHA and TM_TRAIL_TRANSLUCENT_*_ALPHA.
OPAQUE, TRANSLUCENT = (216, 84), (96, 32)


def alpha(age, current=OPAQUE[0], history=OPAQUE[1]):
    """TMTrail_Alpha in Very Fast mode: hold 5 frames, then lose 13/200 a frame."""
    if age == 0:
        return current
    lost = 0
    if age > 5:
        elapsed = age - 5
        if elapsed >= (200 + 12) // 13:
            return 0
        lost = elapsed * 13
    return (history * (200 - lost) + 100) // 200


def damage_color(player, damage):
    """TMTrail_DamageColor's RGB (alpha comes from the age)."""
    rgb = player & 0xFFFFFF00
    accent = {0xFF464600: 0xFF00FF00, 0xFFE14100: 0xFF880000,
              0x4691FF00: 0x00FFFF00, 0x4BE16400: 0x39FF1400}.get(rgb, 0xFFFFFF00)
    weight = 0 if damage <= 3 else 12 if damage >= 15 else damage - 3
    color = 0
    for shift in (8, 16, 24):
        base, target = (rgb >> shift) & 255, (accent >> shift) & 255
        color |= ((base * (12 - weight) + target * weight + 6) // 12) << shift
    return color >> 8


def install(cpu, allocation, gct=GCT):
    code = gct.read_bytes()
    first, second = struct.unpack_from(">II", code, 8)
    assert first >> 24 == 0xC2 and 0x80000000 | (first & 0x1FFFFFF) == HOOK
    body = bytearray(code[16:16 + second * 8])
    assert code[16 + second * 8:] == bytes.fromhex("F0000000 00000000"), "one C2 code"
    end = allocation + len(body) - 4
    struct.pack_into(">I", body, len(body) - 4, 0x48000000 | ((HOOK + 4 - end) & 0x3FFFFFC))
    cpu.mem_write(allocation, bytes(body))
    cpu.mem_write(HOOK, struct.pack(">I", 0x48000000 | ((allocation - HOOK) & 0x3FFFFFC)))
    return len(body)


class Machine:
    def __init__(self, allocation=0x81700000, gct=GCT, draw_pass=2):
        self.draw_pass = draw_pass  # The render pass the code draws on.
        self.cpu = Uc(UC_ARCH_PPC, UC_MODE_32 | UC_MODE_BIG_ENDIAN)
        self.cpu.mem_map(0x80000000, 0x1800000)
        self.cpu.reg_write(reg.UC_PPC_REG_MSR, 1 << 13)  # Floating point on.
        self.cpu.reg_write(gpr(1), 0x817F0000)
        self.cpu.reg_write(gpr(2), 0x804DF9E0)
        self.cpu.reg_write(gpr(13), R13)
        self.cpu.mem_write(HOOK, bytes.fromhex("7C0802A6"))
        self.cpu.mem_write(HOOK + 4, START_MELEE_REST)
        self.cpu.mem_write(HEAP, b"\xAA" * BANK_SIZE)  # The heap isn't cleared for us.
        self.w(R13 - 0x3E74, LOOKUP)
        self.allocation, self.size = allocation, install(self.cpu, allocation, gct)
        self.calls, self.draws, self.fighters = [], [], {}
        self.native_ran = None
        self.cpu.hook_add(UC_HOOK_CODE, self.native)

    def w(self, address, value, kind="I"):
        self.cpu.mem_write(address, struct.pack(">" + kind, value))

    def r(self, address, kind="I"):
        return struct.unpack(">" + kind, self.cpu.mem_read(address, struct.calcsize(kind)))[0]

    def vec(self, address):
        return struct.unpack(">3f", self.cpu.mem_read(address, 12))

    def returns(self, value=None):
        if value is not None:
            self.cpu.reg_write(gpr(3), value)
        self.cpu.reg_write(reg.UC_PPC_REG_PC, self.cpu.reg_read(reg.UC_PPC_REG_LR))

    def native(self, cpu, address, size, _):
        args = [cpu.reg_read(gpr(n)) for n in range(3, 7)]
        if address == MARKER:
            self.native_ran = (args[0], len(self.calls))
        elif address == GOBJ_CREATE:
            self.calls.append(("create", *args[:3]))
            self.returns(TRAILS_GOBJ)
        elif address == MEM_ALLOC:
            self.calls.append(("alloc", args[0]))
            self.returns(HEAP)
        elif address == GOBJ_ADD_USER:
            self.calls.append(("userdata", *args))
            self.w(args[0] + 0x2C, args[3])
            self.returns()
        elif address == GOBJ_ADD_PROC:
            self.calls.append(("proc", *args[:3]))
            self.proc = args[1]
            self.returns(0x80E30000)
        elif address == GOBJ_ADD_GX:
            self.calls.append(("gx", *args))
            self.gx = args[1]
            self.returns()
        elif address == SUBCHAR_GOBJ:
            self.returns(self.fighters.get((args[0], args[1]), 0))
        elif address == DRAW_CAPSULE:
            size = struct.unpack(">d", struct.pack(">Q", cpu.reg_read(fpr(1))))[0]
            self.draws.append((size, self.vec(args[0]), self.vec(args[1]),
                               self.r(args[2]), self.r(args[3])))
            self.returns()

    def run(self, address):
        self.cpu.reg_write(reg.UC_PPC_REG_LR, STOP)
        self.cpu.emu_start(address, STOP, count=2000000)
        assert self.cpu.reg_read(reg.UC_PPC_REG_PC) == STOP

    def start(self, setup=0x80BEEF00):
        self.cpu.reg_write(gpr(3), setup)
        self.run(HOOK)

    # Game state
    def player(self, ply, accent, cpu=0):
        block = PLAYERS + ply * 0xE90
        self.w(block + 8, cpu)
        self.cpu.mem_write(block + 0x45, bytes([accent]))

    def fighter(self, ply, sub=0, accent=None, cpu=0):
        n = ply * 2 + sub
        gobj, data = FIGHTER_GOBJ + n * 0x100, FIGHTER + n * 0x2400
        self.w(gobj + 0x2C, data)
        self.fighters[(ply, sub)] = gobj
        self.player(ply, ply if accent is None else accent, cpu)
        return data

    def hit(self, data, index, prev, pos, size=5.0, damage=3, item=False, active=1):
        at = data + (IT_HIT + index * IT_HIT_SIZE if item else FT_HIT + index * FT_HIT_SIZE)
        self.w(at, active)
        self.w(at + HIT_DMG, damage)
        self.w(at + HIT_SIZE, size, "f")
        self.cpu.mem_write(at + HIT_PREV, struct.pack(">3f", *prev))
        self.cpu.mem_write(at + HIT_POS, struct.pack(">3f", *pos))

    def items(self, *owners):
        """Item GObjs in list order, each with its owner's GObj (or a stale pointer)."""
        datas = []
        for n, owner in enumerate(owners):
            gobj, data = ITEM_GOBJ + n * 0x100, ITEM + n * 0x1000
            self.w(gobj + 8, ITEM_GOBJ + (n + 1) * 0x100 if n + 1 < len(owners) else 0)
            self.w(gobj + 0x2C, data)
            self.w(data + IT_OWNER, owner)
            datas.append(data)
        self.w(LOOKUP + 9 * 4, ITEM_GOBJ if owners else 0)
        return datas

    def think(self, frame):
        self.w(FRAME, frame)
        self.cpu.reg_write(gpr(3), TRAILS_GOBJ)
        self.run(self.proc)

    def draw(self, pass_=None):
        self.draws = []
        self.cpu.reg_write(gpr(3), TRAILS_GOBJ)
        self.cpu.reg_write(gpr(4), self.draw_pass if pass_ is None else pass_)
        self.run(self.gx)
        return self.draws

    def bank(self):
        return bytes(self.cpu.mem_read(HEAP, BANK_SIZE))

    def restore(self, bank):
        self.cpu.mem_write(HEAP, bank)


def started(allocation=0x81700000, gct=GCT, draw_pass=2):
    m = Machine(allocation, gct, draw_pass)
    m.start()
    return m


def drawn(draws):
    """Draws as (age alpha, rgb, prev x) sets, order aside."""
    return sorted((d[3] & 255, d[3] >> 8, d[1][0]) for d in draws)


class CommonTests:
    """Checks every code passes: Very Fast and Instant differ only in the fade,
    their translucent versions only in the alphas, and the Behind ones only in
    their GX link and render pass."""
    gct = GCT
    current, history = OPAQUE
    link, draw_pass = 5, 2  # Over the fighters: GX link 5, render pass 2.

    def started(self, allocation=0x81700000):
        return started(allocation, self.gct, self.draw_pass)

    def alpha(self, age):
        return alpha(age, self.current, self.history)

    def test_match_start_runs_start_melee_then_creates_the_trails_object(self):
        for base in [0x80010000, 0x81700000]:
            with self.subTest(base=hex(base)):
                m = Machine(base, self.gct, self.draw_pass)
                rng = random.Random(base)
                for i in range(14, 32):
                    m.cpu.reg_write(gpr(i), rng.getrandbits(32))
                    m.cpu.reg_write(fpr(i), struct.unpack(">Q", struct.pack(">d", i + 0.5))[0])
                kept = [m.cpu.reg_read(gpr(i)) for i in [1, 2, 13] + list(range(14, 32))]
                kept_fpr = [m.cpu.reg_read(fpr(i)) for i in range(14, 32)]
                m.start(0x80BEEF00)
                # The whole native StartMelee ran first, with its argument.
                self.assertEqual(m.native_ran, (0x80BEEF00, 0))
                self.assertEqual(m.calls[:2], [("create", 0, 7, 0), ("alloc", BANK_SIZE)])
                self.assertEqual(m.calls[2], ("userdata", TRAILS_GOBJ, 4, MEM_FREE, HEAP))
                self.assertEqual(m.calls[3], ("proc", TRAILS_GOBJ, m.proc, 22))
                self.assertEqual(m.calls[4], ("gx", TRAILS_GOBJ, m.gx, self.link, 0))
                self.assertEqual(len(m.calls), 5)
                for callback in (m.proc, m.gx):
                    self.assertTrue(base <= callback < base + m.size)
                self.assertEqual(m.bank(), bytes(BANK_SIZE))
                self.assertEqual([m.cpu.reg_read(gpr(i)) for i in [1, 2, 13] + list(range(14, 32))], kept)
                self.assertEqual([m.cpu.reg_read(fpr(i)) for i in range(14, 32)], kept_fpr)
                # A second match gets its own object, with the relocation done once.
                m.calls = []
                m.start()
                self.assertEqual(m.calls[3], ("proc", TRAILS_GOBJ, m.proc, 22))
                self.assertTrue(base <= m.proc < base + m.size)

    def test_port_colors_cpus_damage_subfighters_and_dead_fighters(self):
        m = self.started()
        for ply in range(4):
            m.hit(m.fighter(ply), 0, (ply, 0.0, 0.0), (ply, 1.0, 0.0))
        m.hit(m.fighter(0, sub=1), 0, (10.0, 0.0, 0.0), (10.0, 1.0, 0.0))  # Nana
        m.hit(m.fighter(4, cpu=1, accent=1), 2, (20.0, 0.0, 0.0), (20.0, 1.0, 0.0))
        p6 = m.fighter(5, accent=0)  # A sixth player with Red's accent.
        m.hit(p6, 3, (30.0, 0.0, 0.0), (30.0, 1.0, 0.0), damage=15)
        m.hit(p6, 1, (31.0, 0.0, 0.0), (31.0, 1.0, 0.0), damage=9)
        m.hit(m.fighter(3, sub=1), 0, (40.0, 0.0, 0.0), (40.0, 1.0, 0.0), active=0)
        m.think(1)
        expected = [(self.current, PORT_COLORS[ply] >> 8, float(ply)) for ply in range(4)]
        expected += [(self.current, 0xFF4646, 10.0), (self.current, CPU_COLOR >> 8, 20.0),
                     (self.current, damage_color(PORT_COLORS[0], 15), 30.0),
                     (self.current, damage_color(PORT_COLORS[0], 9), 31.0)]
        self.assertEqual(drawn(m.draw()), sorted(expected))
        self.assertEqual(damage_color(PORT_COLORS[0], 15), 0xFF00FF)
        # A dead fighter's hitboxes are skipped.
        m.cpu.mem_write(p6 + FT_DEAD, bytes([0x40]))
        m.think(2)
        self.assertNotIn(31.0, [d[1][0] for d in m.draw() if d[3] & 255 == self.current])

    def test_items_use_their_owners_color(self):
        m = self.started()
        m.fighter(1)
        blue = m.fighters[(1, 0)]
        owned, stale, unowned = m.items(blue, 0x80123456, 0)
        m.hit(owned, 0, (1.0, 0.0, 0.0), (2.0, 0.0, 0.0), item=True)
        m.hit(owned, 3, (3.0, 0.0, 0.0), (4.0, 0.0, 0.0), item=True, damage=15)
        m.hit(stale, 1, (5.0, 0.0, 0.0), (6.0, 0.0, 0.0), item=True)
        m.hit(unowned, 2, (7.0, 0.0, 0.0), (8.0, 0.0, 0.0), item=True, active=0)
        m.think(0)
        self.assertEqual(drawn(m.draw()), sorted([(self.current, 0x4691FF, 1.0), (self.current, damage_color(PORT_COLORS[1], 15), 3.0),
                                                  (self.current, CPU_COLOR >> 8, 5.0)]))

    def test_a_repeated_or_paused_frame_is_sampled_once(self):
        m = self.started()
        data = m.fighter(0)
        m.hit(data, 0, (0.0, 0.0, 0.0), (1.0, 0.0, 0.0))
        m.think(7)
        m.hit(data, 0, (9.0, 0.0, 0.0), (9.0, 0.0, 0.0))
        m.think(7)  # Paused: the counter didn't move.
        m.think(7)
        self.assertEqual(drawn(m.draw()), [(self.current, 0xFF4646, 0.0)])

    def test_other_render_passes_draw_nothing(self):
        m = self.started()
        m.hit(m.fighter(0), 0, (0.0, 0.0, 0.0), (1.0, 0.0, 0.0))
        m.think(0)
        for pass_ in {0, 1, 2} - {self.draw_pass}:
            self.assertEqual(m.draw(pass_), [])
        self.assertEqual(len(m.draw(self.draw_pass)), 1)

    def test_nothing_draws_before_the_first_frame(self):
        self.assertEqual(self.started().draw(), [])


class HitboxTrailsGeckoTests(CommonTests, unittest.TestCase):
    """Very Fast: the current frame and its fading trail."""
    fade = [84, 79, 2, 0]  # Alphas at ages 5, 6, 20 and 21.

    def test_very_fast_holds_then_fades(self):
        m = self.started()
        data = m.fighter(0)
        m.hit(data, 0, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), size=4.25)
        m.think(100)
        draws = m.draw()
        self.assertEqual(draws, [(4.25, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), 0xFF464600 | self.current, 0)])
        m.hit(data, 0, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), size=4.25, active=0)
        for age in range(1, 25):
            m.think(100 + age)
            draws = m.draw()
            if self.alpha(age):
                self.assertEqual([d[3] for d in draws], [0xFF464600 | self.alpha(age)], age)
            else:
                self.assertEqual(draws, [], age)
        self.assertEqual([self.alpha(age) for age in (5, 6, 20, 21)], self.fade)

    def test_moving_hitbox_draws_its_history_under_the_current_frame(self):
        m = self.started()
        data = m.fighter(1)
        for frame in range(4):
            m.hit(data, 0, (frame, 0.0, 0.0), (frame + 1.0, 0.0, 0.0))
            m.think(frame)
        draws = m.draw()
        self.assertEqual(sorted(d[1][0] for d in draws[:3]), [0.0, 1.0, 2.0])
        self.assertTrue(all(d[3] & 255 == self.history for d in draws[:3]))
        self.assertEqual(draws[3][1:4], ((3.0, 0.0, 0.0), (4.0, 0.0, 0.0), 0x4691FF00 | self.current))

    def test_frozen_hitbox_stays_one_current_capsule(self):
        m = self.started()
        data = m.fighter(0)
        m.hit(data, 0, (5.0, 5.0, 0.0), (6.0, 5.0, 0.0))
        for frame in range(12):  # Hitlag: the same capsule every frame.
            m.think(frame)
            self.assertEqual([d[3] & 255 for d in m.draw()], [self.current])
        m.hit(data, 0, (6.0, 5.0, 0.0), (7.0, 5.0, 0.0))
        m.think(12)
        self.assertEqual(drawn(m.draw()), [(self.history, 0xFF4646, 5.0), (self.current, 0xFF4646, 6.0)])

    def test_rollback_replaces_resimulated_frames(self):
        def simulate(m, frames, shift):
            for frame in frames:
                m.hit(data(m), 0, (frame + shift, 0.0, 0.0), (frame + shift + 0.5, 0.0, 0.0))
                m.think(frame)

        def data(m):
            return m.fighter(2)

        straight = self.started()
        simulate(straight, range(3), 0)
        simulate(straight, range(3, 7), 100)
        expected = drawn(straight.draw())
        self.assertEqual([x for _, _, x in expected], [0.0, 1.0, 2.0, 103.0, 104.0, 105.0, 106.0])
        for restored in (False, True):
            with self.subTest(restored=restored):
                m = self.started()
                simulate(m, range(3), 0)
                snapshot = m.bank()
                simulate(m, range(3, 7), 0)  # The predicted future.
                m.draw()
                if restored:  # Slippi restores the heap the history lives on.
                    m.restore(snapshot)
                simulate(m, range(3, 7), 100)  # Resimulated with the real inputs.
                self.assertEqual(drawn(m.draw()), expected)

    def test_rollbacks_never_push_visible_history_out(self):
        def positions(frame):
            return [(frame * 10.0 + i, 0.0, 0.0) for i in range(4)]

        def simulate(m, frame):
            data = m.fighter(0)
            for i, prev in enumerate(positions(frame)):
                m.hit(data, i, prev, (prev[0], 1.0, 0.0))
            m.think(frame)

        straight, m = self.started(), self.started()
        for frame in range(40):
            simulate(straight, frame)
            # Every frame, roll back 7 and resimulate, without restoring the bank.
            for again in range(max(0, frame - 7), frame + 1):
                simulate(m, again)
        expected = drawn(straight.draw())
        self.assertEqual(len(expected), 4 * 21)  # Every visible age, 4 hitboxes each.
        self.assertEqual(drawn(m.draw()), expected)

    def test_a_full_history_drops_the_oldest_samples(self):
        m = self.started()
        data = m.fighter(0)
        items = m.items(*[0] * 4)
        for frame in range(40):  # 8 hitboxes a frame: 168 would be visible, more than 128.
            for i in range(4):
                m.hit(data, i, (frame * 10.0 + i, 0.0, 0.0), (0.0, 0.0, 0.0))
                m.hit(items[i], 0, (frame * 10.0 + 4 + i, 0.0, 0.0), (0.0, 0.0, 0.0), item=True)
            m.think(frame)
        draws = m.draw()
        # The 128 newest samples stay: 16 whole frames of 8 (frames 24 to 39).
        self.assertEqual(len(draws), CAPACITY)
        self.assertEqual(sorted({int(d[1][0] // 10) for d in draws}), list(range(24, 40)))
        self.assertEqual(len([d for d in draws if d[3] & 255 == self.current]), 8)

    @unittest.skipUnless((ROOT / "melee.iso").is_file(), "Native Melee ISO not available")
    def test_native_addresses_match_the_disc(self):
        def read(iso, address, length):
            iso.seek(0x420)
            dol = struct.unpack(">I", iso.read(4))[0]
            iso.seek(dol)
            header = iso.read(0x100)
            for index in range(18):
                offset, base, size = [struct.unpack_from(">I", header, field + index * 4)[0]
                                      for field in (0, 0x48, 0x90)]
                if base <= address and address + length <= base + size:
                    iso.seek(dol + offset + address - base)
                    return iso.read(length)
            self.fail(f"Native DOL region missing: {address:x}")

        with (ROOT / "melee.iso").open("rb") as iso:
            self.assertEqual(iso.read(8), b"GALE01\x00\x02")
            # The hook: StartMelee's first two instructions.
            self.assertEqual(read(iso, HOOK, 8), bytes.fromhex("7C0802A6 90010004"))
            # StartMelee itself calls GObj_AddProc (bl 0x8038FD54 from 0x8016E900).
            self.assertEqual(read(iso, 0x8016E900, 4), bytes.fromhex("48221455"))
            # The match update adds 1 to MatchInfo + 0x24 each unpaused frame.
            self.assertEqual(read(iso, 0x8016CDE4, 24),
                             bytes.fromhex("807F0024 3800FFFF 7C030040 4080000C 38030001 901F0024"))
            # Fighter_GetTeam: player blocks at 0x80453080, 0xE90 apart.
            self.assertEqual(read(iso, 0x800333B8, 16), bytes.fromhex("1C9F0E90 3C608045 38033080 7C602214"))
            # The rest are function entries (mflr r0) at the map's addresses.
            for address in (GOBJ_CREATE, GOBJ_ADD_PROC, GOBJ_ADD_GX, GOBJ_ADD_USER, MEM_ALLOC,
                            MEM_FREE, SUBCHAR_GOBJ, DRAW_CAPSULE):
                self.assertEqual(read(iso, address, 4), bytes.fromhex("7C0802A6"), hex(address))


class InstantTests(CommonTests, unittest.TestCase):
    """Instant: Training Mode's Instant mode, the current frame only."""
    gct = INSTANT_GCT

    def test_instant_draws_only_the_current_frame(self):
        m = self.started()
        data = m.fighter(0)
        m.hit(data, 0, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), size=4.25)
        m.think(100)
        self.assertEqual(m.draw(), [(4.25, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), 0xFF464600 | self.current, 0)])
        m.hit(data, 0, (1.0, 2.0, 0.0), (3.0, 4.5, 0.0), size=4.25, active=0)
        for age in range(1, 25):  # No trail: gone the frame it isn't out.
            m.think(100 + age)
            self.assertEqual(m.draw(), [], age)

    def test_a_moving_hitbox_draws_only_where_it_is_now(self):
        m = self.started()
        data = m.fighter(1)
        for frame in range(4):
            m.hit(data, 0, (frame, 0.0, 0.0), (frame + 1.0, 0.0, 0.0))
            m.think(frame)
            self.assertEqual([d[1:4] for d in m.draw()], [((frame, 0.0, 0.0), (frame + 1.0, 0.0, 0.0), 0x4691FF00 | self.current)])

    def test_a_frozen_hitbox_stays_one_capsule(self):
        m = self.started()
        data = m.fighter(0)
        m.hit(data, 0, (5.0, 5.0, 0.0), (6.0, 5.0, 0.0))
        for frame in range(12):  # Hitlag: the same capsule every frame.
            m.think(frame)
            self.assertEqual(drawn(m.draw()), [(self.current, 0xFF4646, 5.0)])
        m.hit(data, 0, (6.0, 5.0, 0.0), (7.0, 5.0, 0.0))
        m.think(12)
        self.assertEqual(drawn(m.draw()), [(self.current, 0xFF4646, 6.0)])

    def test_a_rollback_draws_the_resimulated_frame(self):
        for restored in (False, True):
            with self.subTest(restored=restored):
                m = self.started()
                data = m.fighter(2)
                for frame in range(3):
                    m.hit(data, 0, (frame, 0.0, 0.0), (frame + 0.5, 0.0, 0.0))
                    m.think(frame)
                snapshot = m.bank()
                for frame in range(3, 7):  # The predicted future.
                    m.hit(data, 0, (frame, 0.0, 0.0), (frame + 0.5, 0.0, 0.0))
                    m.think(frame)
                if restored:  # Slippi restores the heap the history lives on.
                    m.restore(snapshot)
                for frame in range(3, 7):  # Resimulated with the real inputs.
                    m.hit(data, 0, (frame + 100.0, 0.0, 0.0), (frame + 100.5, 0.0, 0.0))
                    m.think(frame)
                self.assertEqual(drawn(m.draw()), [(self.current, 0xFFE141, 106.0)])

    def test_a_busy_screen_still_draws_every_current_hitbox(self):
        m = self.started()
        data = m.fighter(0)
        items = m.items(*[0] * 4)
        for frame in range(40):  # 8 hitboxes a frame fill the 128-sample history.
            for i in range(4):
                m.hit(data, i, (frame * 10.0 + i, 0.0, 0.0), (0.0, 0.0, 0.0))
                m.hit(items[i], 0, (frame * 10.0 + 4 + i, 0.0, 0.0), (0.0, 0.0, 0.0), item=True)
            m.think(frame)
            self.assertEqual(sorted(d[1][0] for d in m.draw()), [frame * 10.0 + i for i in range(8)], frame)


class TranslucentTests(HitboxTrailsGeckoTests):
    """Translucent Very Fast: Very Fast's capsules and fade, drawn fainter."""
    gct = TRANSLUCENT_GCT
    current, history = TRANSLUCENT
    fade = [32, 30, 1, 0]


class TranslucentInstantTests(InstantTests):
    """Translucent Instant: Instant's current frame, drawn fainter."""
    gct = TRANSLUCENT_INSTANT_GCT
    current, history = TRANSLUCENT


class BehindTests(HitboxTrailsGeckoTests):
    """Very Fast Behind: Very Fast drawn behind the fighters and items, from GX
    link 4 on pass 0, before the fighters' link 5 and the items' link 6."""
    gct = BEHIND_GCT
    link, draw_pass = 4, 0


class InstantBehindTests(InstantTests):
    """Instant Behind: Instant drawn behind the fighters and items."""
    gct = INSTANT_BEHIND_GCT
    link, draw_pass = 4, 0


class TranslucentBehindTests(TranslucentTests):
    """Translucent Very Fast Behind: Translucent Very Fast drawn behind the
    fighters and items, as Hitbox Trails See-Thru with Behind does."""
    gct = TRANSLUCENT_BEHIND_GCT
    link, draw_pass = 4, 0


class TranslucentInstantBehindTests(TranslucentInstantTests):
    """Translucent Instant Behind: Translucent Instant drawn behind the fighters and items."""
    gct = TRANSLUCENT_INSTANT_BEHIND_GCT
    link, draw_pass = 4, 0


class TranslucentMatchesOpaqueTests(unittest.TestCase):
    """Each translucent code draws exactly what its opaque code does, in the same
    order, with only the alpha lowered: the same age always maps to the same one."""

    def scenario(self, gct, draw_pass=2):
        m = started(gct=gct, draw_pass=draw_pass)
        rng = random.Random(7)
        fighters = [m.fighter(ply) for ply in range(2)]
        items = m.items(m.fighters[(0, 0)], 0)
        frames = []
        for frame in range(30):
            for data in fighters:
                for i in range(2):
                    active = rng.random() < 0.7
                    x = rng.choice([1.0, frame * 2.0 + i])  # Some frozen, some moving.
                    m.hit(data, i, (x, 0.0, 0.0), (x + 1.0, 2.0, 0.0), size=3.0 + i,
                          damage=rng.randrange(20), active=int(active))
            for item in items:
                m.hit(item, 0, (frame + 50.0, 0.0, 0.0), (frame + 51.0, 0.0, 0.0), item=True,
                      active=int(rng.random() < 0.5))
            m.think(frame)
            frames.append(m.draw())
        return frames

    def test_translucent_codes_lower_only_the_alpha(self):
        opaque_age = {alpha(age): alpha(age, *TRANSLUCENT) for age in range(22)}
        for opaque, translucent, draw_pass in ((GCT, TRANSLUCENT_GCT, 2), (INSTANT_GCT, TRANSLUCENT_INSTANT_GCT, 2),
                                               (BEHIND_GCT, TRANSLUCENT_BEHIND_GCT, 0),
                                               (INSTANT_BEHIND_GCT, TRANSLUCENT_INSTANT_BEHIND_GCT, 0)):
            with self.subTest(code=translucent.name):
                frames, faint = self.scenario(opaque, draw_pass), self.scenario(translucent, draw_pass)
                self.assertTrue(any(len(draws) > 4 for draws in frames))
                for draws, faint_draws in zip(frames, faint):
                    self.assertEqual(len(faint_draws), len(draws))
                    for d, f in zip(draws, faint_draws):
                        self.assertEqual(f[:3] + (f[3] >> 8, f[4]), d[:3] + (d[3] >> 8, d[4]))
                        self.assertEqual(f[3] & 255, opaque_age[d[3] & 255])
                        self.assertLess(f[3] & 255, d[3] & 255)

    def test_behind_codes_draw_exactly_what_their_codes_on_top_draw(self):
        """Each Behind code draws the same capsules as its code over the fighters,
        alphas included, in the same order, on pass 0 instead of 2."""
        for on_top, behind in BEHIND_PAIRS:
            with self.subTest(code=behind.name):
                frames = self.scenario(on_top)
                self.assertTrue(any(len(draws) > 4 for draws in frames))
                self.assertEqual(self.scenario(behind, draw_pass=0), frames)


if __name__ == "__main__":
    unittest.main()
