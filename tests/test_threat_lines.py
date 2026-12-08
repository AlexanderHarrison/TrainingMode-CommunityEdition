"""Threat Range Lines: each fighter's dash and burst jump distances at its feet.

python tests/test_threat_lines.py -v
Builds tests/threat_lines_probe.c, which includes the production
src/stage_overlay_game.c, and runs it as PowerPC code. The fighters, the floors
the ground raycast finds, the settings and the savestate restore serial are
fixtures, and the GX FIFO writes are recorded, so this checks what the overlay
asks the GPU to draw, not the picture. With melee.iso at the repo root, it also
checks src/threat_lines.h's table against scripts/threat_ranges.py, and the
script's dash and takeoff by hand.
"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
sys.path.insert(0, str(ROOT / "scripts"))
from unicorn import UC_HOOK_MEM_WRITE
from test_score_storage import NativeMachine

ELF = ROOT / "build/threat-lines-test.elf"
ISO = ROOT / "melee.iso"
HEADER = ROOT / "src/threat_lines.h"
DOC = ROOT / "docs/THREAT-RANGE-LINES.md"
FIFO = 0xCC008000
GX_LINES = 0xA8
FLAG, COUNT, WIDTH, REBIRTHWAIT, ROY, ALPHA, BLAST_ZONES, LIVE, FLAG_YOU, VERTICES = range(10)
DASH, SH_BACK, SH_FORWARD, FH_BACK, FH_FORWARD = range(5)
# The OSD palette (OSD_PaletteColor): Yellow, Blue, Cyan, Red, Magenta.
PALETTE = [0xFFF000, 0x4691FF, 0x00FFFF, 0xFF4646, 0xFF50FF]
FOX, FALCON, PEACH, POPO, NANA, GANONDORF, GAW = 1, 2, 9, 10, 11, 25, 24
# ASID_*: TestInfo 10 to 20 gives the build's, which test_the_build_s_constants checks against these.
WAIT, TURN, TURNRUN, DASH_STATE, RUN, RUNDIRECT, RUNBRAKE, KNEEBEND, JUMPF = 14, 18, 19, 20, 21, 22, 23, 24, 25
FALL, LANDING, LANDINGFALLSPECIAL, ATTACKDASH, LANDINGAIRN, LANDINGAIRLW = 29, 42, 43, 50, 70, 74
# Battlefield-like floors: the main floor, the side platforms and the top one.
FLOORS = [(-68.4, 68.4, 0.0), (-57.6, -20.0, 27.2), (20.0, 57.6, 27.2), (-18.8, 18.8, 54.4)]


def build():
    compiler = Path("C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe")
    subprocess.run([
        str(compiler) if compiler.exists() else "powerpc-eabi-gcc", "-O2", "-w",
        "-ffreestanding", "-fno-builtin", "-msdata=none", "-mcpu=750", "-nostdlib",
        "-Wl,-Ttext=0x80600000,-e,TestInit,--unresolved-symbols=ignore-all",
        "tests/threat_lines_probe.c", "-o", str(ELF)
    ], cwd=ROOT, check=True)


def bits(value):
    return struct.unpack(">I", struct.pack(">f", value))[0]


def f32(word):
    return struct.unpack(">f", struct.pack(">I", word & 0xFFFFFFFF))[0]


def single(value):
    return f32(bits(value))


def header_table():
    """src/threat_lines.h's rows: [(name, [five distances])], by internal kind."""
    text = HEADER.read_text()
    rows = re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}, // (.+)', text)
    return [(name, [float(v) for v in values]) for *values, name in rows]


class Machine(NativeMachine):
    def __init__(self):
        super().__init__()
        elf = ELF.read_bytes()
        offset = struct.unpack_from(">I", elf, 0x20)[0]
        stride, count = struct.unpack_from(">HH", elf, 0x2E)
        sections = [struct.unpack_from(">10I", elf, offset + i * stride) for i in range(count)]
        self.symbols = {}
        for _, kind, flags, address, at, size, link, _, _, entry in sections:
            if flags & 2 and size and kind != 8:
                self.cpu.mem_write(address, elf[at:at + size])
            if kind == 2:
                strings = sections[link]
                names = elf[strings[4]:strings[4] + strings[5]]
                for index in range(0, size, entry):
                    name, value, *_ = struct.unpack_from(">IIIBBH", elf, at + index)
                    self.symbols[names[name:].split(b"\0", 1)[0].decode()] = value
        self.cpu.mem_map(0xCC000000, 0x10000)
        self.fifo = []
        self.cpu.hook_add(UC_HOOK_MEM_WRITE, self.write, begin=FIFO, end=FIFO + 3)
        self.fn("TestInit")
        self.floors(FLOORS)

    def write(self, uc, access, address, size, value, data):
        self.fifo.append((size, value & 0xFFFFFFFF))

    def fn(self, name, *args):
        return self.call(self.symbols[name], *args)

    def info(self, what):
        return self.fn("TestInfo", what)

    def floors(self, floors):
        for i, (x0, x1, y) in enumerate(floors):
            self.fn("TestFloor", i, bits(x0), bits(x1), bits(y))
        self.fn("TestSet", 3, len(floors))

    def fighter(self, ply, kind, x, y, air=False, state=WAIT, dead=False, present=True, which=0, cpu=False,
                facing=1, frame=0, interruptible=False, landing_lag=4):
        self.fn("TestFighter", ply, kind, bits(x), bits(y), state,
                int(present) | which << 1 | int(air) << 2 | int(dead) << 3 | int(cpu) << 4)
        self.fn("TestFighterMore", ply, bits(facing), bits(frame), int(interruptible), bits(landing_lag))

    def anchor(self, ply):
        return (f32(self.fn("TestAnchor", ply, 0)), f32(self.fn("TestAnchor", ply, 1)), self.fn("TestAnchor", ply, 2))

    def held(self, ply):
        """The anchor's dash hold: (eaten, dir, back, dashing)."""
        a = [self.fn("TestAnchor", ply, what) for what in range(3, 7)]
        return (f32(a[0]), a[1] - (1 << 32) if a[1] >> 31 else a[1], a[2], a[3])

    def ray(self):
        return tuple(f32(self.fn("TestRay", i)) for i in range(4))

    def range(self, kind, line):
        return f32(self.fn("TestRange", kind, line))

    def color(self, line):
        c = self.fn("TestColor", line)
        return (c >> 24, c >> 16 & 255, c >> 8 & 255, c & 255)

    def draws(self, render_pass=2):
        """Each GXBegin's (shape, line width, depth compare, depth update, vertices)."""
        self.fifo = []
        self.fn("TestStageGX", render_pass)
        stream, out = list(self.fifo), []
        for i in range(self.fn("TestBegins")):
            shape, count, width, compare, update = (self.fn("TestBegin", i, w) for w in range(5))
            vertices = []
            for _ in range(count):
                (s0, x), (s1, y), (s2, z) = stream[:3]
                rgba = tuple(value for _, value in stream[3:7])
                assert (s0, s1, s2) == (4, 4, 4) and all(s == 1 for s, _ in stream[3:7])
                vertices.append((f32(x), f32(y), f32(z), rgba))
                stream = stream[7:]
            out.append((shape, width, compare, update, vertices))
        assert not stream, "every vertex belongs to a GXBegin"
        return out


class ThreatLineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build()

    def setUp(self):
        self.m = Machine()

    def expected(self, kind, x, y, held=None, eaten=0.0, back=True):
        """The lines and ticks for a fighter's lines centered on (x, y). held: the way a held dash
        went (1 right, -1 left), with how far it's gone (eaten) and whether the back half shows."""
        m = self.m
        sizes = [abs(m.range(kind, line)) for line in range(5)]
        order = sorted(range(5), key=lambda line: -sizes[line])  # Stable: a tie keeps the table's order.
        tick = f32(m.fn("TestConstant", 0))
        lines, ticks = [], []
        for line in order:
            d, c = sizes[line], m.color(line)
            e = min(eaten, d) if held else 0
            # Each side, left then right: (shown, how far in from x it starts).
            sides = [(not held or back, 0) if (held or 0) >= 0 else (e < d, e),
                     (not held or back, 0) if (held or 0) <= 0 else (e < d, e)]
            if sides[0][0] and sides[1][0] and not e:
                lines += [(single(x - d), y, c), (single(x + d), y, c)]
            else:
                if sides[0][0]:
                    lines += [(single(x - d), y, c), (single(x - sides[0][1]), y, c)]
                if sides[1][0]:
                    lines += [(single(x + sides[1][1]), y, c), (single(x + d), y, c)]
            for (shown, _), side in zip(sides, (-1, 1)):
                if shown:
                    end = single(x + side * d)
                    ticks += [(end, y, c), (end, single(y + tick), c)]
        return lines + ticks

    def assertLines(self, draw, kind, x, y, held=None, eaten=0.0, back=True):
        shape, width, compare, update, vertices = draw
        self.assertEqual((shape, width, compare, update), (GX_LINES, self.m.info(WIDTH), 0, 0))
        got = [(vx, vy, rgba) for vx, vy, vz, rgba in vertices]
        want = self.expected(kind, x, y, held, eaten, back)
        self.assertEqual(len(got), len(want))
        for (gx, gy, gc), (wx, wy, wc) in zip(got, want):
            self.assertAlmostEqual(gx, wx, places=4)
            self.assertAlmostEqual(gy, wy, places=4)
            self.assertEqual(gc, wc)
        self.assertTrue(all(vz == 0 for _, _, vz, _ in vertices))

    def test_the_build_s_constants(self):
        m = self.m
        self.assertEqual((m.info(COUNT), m.info(WIDTH), m.info(ALPHA), m.info(ROY)), (5, 18, 230, 26))
        self.assertEqual((m.info(FLAG), m.info(FLAG_YOU)), (18, 19))
        self.assertEqual(m.info(VERTICES), 40)  # Five lines, each two halves with a tick at both ends.
        states = (TURN, TURNRUN, DASH_STATE, RUN, RUNDIRECT, RUNBRAKE, KNEEBEND, LANDING, LANDINGFALLSPECIAL,
                  LANDINGAIRN, LANDINGAIRLW, GAW)
        self.assertEqual(tuple(m.info(what) for what in range(10, 22)), states)
        self.assertEqual(f32(m.fn("TestConstant", 0)), 3.0)
        self.assertEqual(f32(m.fn("TestConstant", 1)), 1.0)

    def test_the_colors_are_the_osd_palette_s_premultiplied(self):
        for line, rgb in enumerate(PALETTE):
            want = tuple(c * 230 // 255 for c in (rgb >> 16, rgb >> 8 & 255, rgb & 255)) + (230,)
            self.assertEqual(self.m.color(line), want)

    def test_the_probe_s_table_is_the_header_s(self):
        rows = header_table()
        self.assertEqual(len(rows), 27)
        for kind, (_, values) in enumerate(rows):
            self.assertEqual([self.m.range(kind, line) for line in range(5)], [single(v) for v in values])
        self.assertEqual(rows[NANA][1], rows[POPO][1])

    def test_off_draws_nothing(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.fn("TestSet", 0, 0)
        self.assertEqual(m.draws(), [])
        self.assertEqual(m.anchor(0)[2], 0)

    def test_a_grounded_fighter_s_lines_are_at_its_feet_longest_first_with_end_ticks(self):
        m = self.m
        m.fighter(0, FOX, 12.5, 3.25)
        draws = m.draws()
        self.assertEqual(len(draws), 1)
        self.assertLines(draws[0], FOX, 12.5, 3.25)
        # Fox: full hop forward, short hop forward, short hop back, dash, full hop back.
        order = [v[3] for v in draws[0][4][:10:2]]
        self.assertEqual(order, [m.color(line) for line in (FH_FORWARD, SH_FORWARD, SH_BACK, DASH, FH_BACK)])

    def test_every_character_s_lines_go_longest_first_by_each_distance_s_size(self):
        m = self.m
        for kind in range(27):
            with self.subTest(kind=kind):
                m.fighter(0, kind, -5, 0)
                draws = m.draws()
                self.assertEqual(len(draws), 1)
                self.assertLines(draws[0], kind, -5, 0)
                halves = [round(v[0] + 5, 3) for v in draws[0][4][1:10:2]]
                self.assertEqual(halves, sorted(halves, reverse=True))

    def test_a_drift_back_that_lands_behind_draws_its_size(self):
        m = self.m
        self.assertLess(m.range(PEACH, SH_BACK), 0)
        m.fighter(0, PEACH, 0, 0)
        ends = {v[3]: v[0] for v in m.draws()[0][4][:10] if v[0] > 0}
        self.assertAlmostEqual(ends[m.color(SH_BACK)], -m.range(PEACH, SH_BACK), places=4)

    def test_in_the_air_the_lines_keep_the_takeoff_x_and_sit_on_the_floor_under_the_fighter(self):
        m = self.m
        bottom = -140
        m.fighter(0, FOX, -30, 0)
        m.draws()
        self.assertEqual(m.anchor(0), (-30, 0, 1))
        for x, y, floor in ((-35, 10, 0), (-40, 30, 27.2), (-10, 40, 0), (-5, 60, 54.4), (30, 5, 0),
                            (-100, 10, 0), (-50, 40, 27.2), (-90, 20, 27.2)):
            with self.subTest(x=x, y=y):
                m.fighter(0, FOX, x, y, air=True, state=JUMPF)
                m.fn("TestSet", 4, 0)
                draws = m.draws()
                self.assertEqual(m.ray(), (x, y + 1, x, bottom))  # Straight down from just above its feet.
                self.assertEqual(m.fn("TestRays"), 1)
                self.assertLines(draws[0], FOX, -30, single(floor))
        # Off the stage there's no floor under it: they stay on the last one.
        self.assertEqual(m.anchor(0), (-30, single(27.2), 1))
        # Landing on a platform puts them there.
        m.fighter(0, FOX, 40, single(27.2))
        m.fn("TestSet", 4, 0)
        self.assertLines(m.draws()[0], FOX, 40, single(27.2))
        self.assertEqual(m.fn("TestRays"), 0)  # The ground needs no ray.

    def test_the_ray_ends_at_the_live_bottom_blast_zone(self):
        m = self.m
        m.fn("TestSet", 2, -200)
        m.fighter(0, FOX, 0, 20, air=True, state=JUMPF)
        m.draws()
        self.assertEqual(m.ray(), (0, 21, 0, -200))

    def test_starting_in_the_air_waits_for_a_floor_under_the_fighter(self):
        m = self.m
        m.fighter(0, FOX, -100, 30, air=True, state=JUMPF)  # Off the stage.
        self.assertEqual(m.draws(), [])
        self.assertEqual(m.anchor(0)[2], 0)
        m.fighter(0, FOX, -60, 30, air=True, state=JUMPF)
        self.assertLines(m.draws()[0], FOX, -60, 0)
        m.fighter(0, FOX, -45, 35, air=True, state=JUMPF)  # Drifting on, over a platform.
        self.assertLines(m.draws()[0], FOX, -60, single(27.2))

    def test_dead_asleep_or_reviving_fighters_have_none_and_start_over_after(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        for state, dead in ((WAIT, True), (0, False), (11, False), (12, False), (m.info(REBIRTHWAIT), False)):
            with self.subTest(state=state, dead=dead):
                m.fighter(0, FOX, 0, 80, air=True, state=state, dead=dead)
                self.assertEqual(m.draws(), [])
                self.assertEqual(m.anchor(0)[2], 0)
        # Off the revival platform, falling: where it is now, not where it was.
        m.fighter(0, FOX, 5, 60, air=True, state=29)
        self.assertLines(m.draws()[0], FOX, 5, single(54.4))

    def test_a_savestate_load_places_them_again(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, FOX, 25, 15, air=True, state=JUMPF)
        self.assertLines(m.draws()[0], FOX, 10, 0)
        m.fn("TestSet", 1, 7)  # A restore.
        self.assertLines(m.draws()[0], FOX, 25, 0)
        m.fighter(0, FOX, 35, 30, air=True, state=JUMPF)
        self.assertLines(m.draws()[0], FOX, 25, single(27.2))

    def test_another_fighter_in_the_slot_starts_over(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, PEACH, 30, 30, air=True, state=JUMPF, which=1)
        self.assertLines(m.draws()[0], PEACH, 30, single(27.2))

    def test_kinds_outside_the_table_have_none(self):
        m = self.m
        for kind in (27, 28, 32, -1):
            with self.subTest(kind=kind):
                m.fighter(0, kind, 0, 0)
                self.assertEqual(m.draws(), [])

    def test_each_port_s_main_fighter_gets_its_own_batch(self):
        m = self.m
        m.fighter(0, FOX, -20, 0)
        m.fighter(2, POPO, 10, 0)
        m.fighter(5, GANONDORF, 30, single(27.2))
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 3)
        self.assertLines(draws[0], FOX, -20, 0)
        self.assertLines(draws[1], POPO, 10, 0)
        self.assertLines(draws[2], GANONDORF, 30, single(27.2))
        self.assertEqual(m.fn("TestSubRequests"), 0)  # Never Nana's.
        m.fn("TestNoUserdata", 2)
        self.assertEqual(len(m.draws()), 2)

    def test_only_render_pass_two_draws(self):
        m = self.m
        m.fighter(0, FOX, 0, 0)
        for render_pass in (0, 1, 3):
            self.assertEqual(m.draws(render_pass), [])
        self.assertEqual(len(m.draws(2)), 1)

    def test_drawing_again_in_the_same_frame_or_paused_changes_nothing(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, FOX, 30, 40, air=True, state=JUMPF)
        first = m.draws()
        self.assertEqual(m.draws(), first)
        self.assertEqual(m.anchor(0), (10, single(27.2), 1))

    def test_turning_them_off_forgets_where_they_were(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, FOX, 30, 40, air=True, state=JUMPF)
        m.fn("TestSet", 0, 0)
        self.assertEqual(m.draws(), [])
        m.fn("TestSet", 0, 1 << m.info(FLAG))
        self.assertLines(m.draws()[0], FOX, 30, single(27.2))

    def test_all_draws_cpus_too(self):
        m = self.m
        m.fighter(0, FOX, -20, 0)
        m.fighter(1, PEACH, 20, 0, cpu=True)
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 2)
        self.assertLines(draws[1], PEACH, 20, 0)
        self.assertEqual(m.fn("TestSlotRequests"), 0)  # Every fighter: no need to ask who's human.

    def test_you_draws_only_human_players(self):
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU))
        m.fighter(0, FOX, -20, 0)
        m.fighter(1, PEACH, 20, 0, cpu=True)
        m.fighter(3, FALCON, 40, single(27.2))
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 2)
        self.assertLines(draws[0], FOX, -20, 0)
        self.assertLines(draws[1], FALCON, 40, single(27.2))
        self.assertEqual(m.anchor(1)[2], 0)  # The CPU's are never placed.
        self.assertEqual(m.fn("TestSlotRequests"), 3)  # Asked only for the ports with a fighter.
        # Both On: All covers the humans and adds the CPU.
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU) | 1 << m.info(FLAG))
        self.assertEqual(len(m.draws()), 3)

    def test_switching_to_you_keeps_a_human_s_lines_where_they_were_and_drops_the_cpu_s(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.fighter(1, PEACH, -10, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 30, 40, air=True, state=JUMPF)
        m.fighter(1, PEACH, -30, 40, air=True, state=JUMPF, cpu=True)
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU))
        draws = m.draws()
        self.assertEqual(len(draws), 1)
        self.assertLines(draws[0], FOX, 10, single(27.2))  # Still where Fox jumped from.
        self.assertEqual(m.anchor(1)[2], 0)
        # Back to All, still in the air: the CPU's start over where Peach is.
        m.fn("TestSet", 0, 1 << m.info(FLAG))
        draws = m.draws()
        self.assertLines(draws[0], FOX, 10, single(27.2))
        self.assertLines(draws[1], PEACH, -30, single(27.2))

    def test_a_new_scene_forgets_where_they_were(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fn("TestSceneChange")
        self.assertEqual(m.anchor(0)[2], 0)
        self.assertEqual(m.info(LIVE), 0)
        self.assertEqual(m.draws(), [])


    def test_a_wavedash_slides_across_the_lines_until_it_s_actionable(self):
        m = self.m
        m.fighter(0, FOX, 0, 0)
        m.draws()
        m.fighter(0, FOX, 0, 0, state=KNEEBEND)  # Jumpsquat from standing: at its feet.
        self.assertLines(m.draws()[0], FOX, 0, 0)
        # The air dodge lands the frame it leaves the ground, so the overlay never sees it in the air.
        for x, frame in ((4, 1), (9, 4), (12.5, 9)):
            with self.subTest(x=x):
                m.fighter(0, FOX, x, 0, state=LANDINGFALLSPECIAL, frame=frame)
                self.assertLines(m.draws()[0], FOX, 0, 0)  # Whole, not eaten.
        m.fighter(0, FOX, 13, 0)  # Wait: actionable.
        self.assertLines(m.draws()[0], FOX, 13, 0)

    def test_landing_lag_holds_them_until_the_landing_can_act(self):
        m = self.m
        m.fighter(0, FOX, 0, 0)
        m.draws()
        m.fighter(0, FOX, 10, 20, air=True, state=JUMPF)
        m.draws()
        # A jump's landing takes actions once its frame reaches the normal landing lag.
        m.fighter(0, FOX, 20, 0, state=LANDING, frame=3, interruptible=True)
        self.assertLines(m.draws()[0], FOX, 0, 0)
        m.fighter(0, FOX, 21, 0, state=LANDING, frame=4, interruptible=True)
        self.assertLines(m.draws()[0], FOX, 21, 0)
        # A special fall's or wavedash's landing that doesn't allow it holds them to its end.
        m.fighter(0, FOX, 21, 20, air=True, state=FALL)
        m.draws()
        m.fighter(0, FOX, 25, 0, state=LANDINGFALLSPECIAL, frame=20)
        self.assertLines(m.draws()[0], FOX, 21, 0)
        # An aerial's landing takes no actions, whatever its frame.
        for state in (LANDINGAIRN, LANDINGAIRLW):
            with self.subTest(state=state):
                m.fighter(0, FOX, 30, 0, state=state, frame=50, interruptible=True)
                self.assertLines(m.draws()[0], FOX, 21, 0)

    def test_landing_lag_keeps_the_x_on_the_floor_it_landed_on(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, FOX, 25, 30, air=True, state=JUMPF)  # Over the right platform.
        self.assertLines(m.draws()[0], FOX, 10, single(27.2))
        m.fighter(0, FOX, 30, single(27.2), state=LANDINGFALLSPECIAL)  # A waveland.
        self.assertLines(m.draws()[0], FOX, 10, single(27.2))
        m.fighter(0, FOX, 33, single(27.2))
        self.assertLines(m.draws()[0], FOX, 33, single(27.2))

    def test_mr_game_and_watch_s_own_aerial_landings_are_landing_lag(self):
        m = self.m
        for kind, holds in ((GAW, True), (FOX, False)):
            for state in (350, 351, 352):
                with self.subTest(kind=kind, state=state):
                    m.fighter(0, kind, 0, 0)
                    m.draws()
                    m.fighter(0, kind, 8, 0, state=state)
                    self.assertLines(m.draws()[0], kind, 0 if holds else 8, 0)

    def test_starting_in_landing_lag_places_them_at_its_feet(self):
        m = self.m
        m.fighter(0, FOX, 15, 0, state=LANDINGFALLSPECIAL)
        self.assertLines(m.draws()[0], FOX, 15, 0)
        m.fighter(0, FOX, 18, 0, state=LANDINGFALLSPECIAL, frame=3)
        self.assertLines(m.draws()[0], FOX, 15, 0)

    def test_a_dash_holds_them_where_it_started_and_eats_the_front_half(self):
        m = self.m
        dash = m.range(FOX, DASH)
        m.fighter(0, FOX, 0, 0)
        m.draws()
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)  # Its first frame doesn't move: whole lines.
        draws = m.draws()
        self.assertLines(draws[0], FOX, 0, 0)
        self.assertEqual(m.held(0), (0, 1, 1, 1))
        m.fighter(0, FOX, 8, 0, state=DASH_STATE)
        draws = m.draws()
        self.assertLines(draws[0], FOX, 0, 0, held=1, eaten=8)
        self.assertEqual(m.held(0), (8, 1, 1, 1))
        # The dash line: its back half whole, its front from Fox to its end, a tick at each end.
        yellow = [v[0] for v in draws[0][4] if v[3] == m.color(DASH)]
        self.assertEqual(yellow[:4], [single(-dash), 0, 8, single(dash)])
        self.assertEqual(yellow[4:], [single(-dash)] * 2 + [single(dash)] * 2)
        # Past its end the dash line's front is gone, tick and all; the jumps' go on.
        m.fighter(0, FOX, 22, 0, state=DASH_STATE)
        draws = m.draws()
        self.assertLines(draws[0], FOX, 0, 0, held=1, eaten=22)
        self.assertEqual([v[0] for v in draws[0][4] if v[3] == m.color(DASH)],
                         [single(-dash), 0] + [single(-dash)] * 2)
        # The full hop back (16.2) is shorter than 22 too: two halves and two ticks gone.
        self.assertLess(abs(m.range(FOX, FH_BACK)), 22)
        self.assertEqual(len(draws[0][4]), m.info(VERTICES) - 2 * 4)

    def test_a_dash_left_eats_the_left_half(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, state=DASH_STATE, facing=-1)
        m.draws()
        m.fighter(0, FOX, 4, 0, state=DASH_STATE, facing=-1)
        self.assertLines(m.draws()[0], FOX, 10, 0, held=-1, eaten=6)
        self.assertEqual(m.held(0), (6, -1, 1, 1))

    def test_a_dash_back_is_a_new_dash(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 10, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 10, 0, state=DASH_STATE, facing=-1)
        self.assertLines(m.draws()[0], FOX, 10, 0)
        m.fighter(0, FOX, 6, 0, state=DASH_STATE, facing=-1)
        self.assertLines(m.draws()[0], FOX, 10, 0, held=-1, eaten=4)
        # Through a turn too: the turn is whole lines at its feet, and the dash out of it starts over.
        m.fighter(0, FOX, 5, 0, state=TURN)
        self.assertLines(m.draws()[0], FOX, 5, 0)
        m.fighter(0, FOX, 5, 0, state=DASH_STATE)
        self.assertLines(m.draws()[0], FOX, 5, 0)

    def test_a_run_hides_the_back_half_and_keeps_eating_until_it_stops(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 21, 0, state=DASH_STATE)
        m.draws()
        for state, x in ((RUN, 30), (RUNDIRECT, 35), (RUNBRAKE, 40)):
            with self.subTest(state=state):
                m.fighter(0, FOX, x, 0, state=state)
                self.assertLines(m.draws()[0], FOX, 0, 0, held=1, eaten=x, back=False)
                self.assertEqual(m.held(0), (x, 1, 0, 1))
        # Past every line's front half there's nothing to draw, and no batch.
        m.fighter(0, FOX, 60, 0, state=RUNBRAKE)
        self.assertEqual(m.draws(), [])
        self.assertEqual(m.anchor(0), (0, 0, 1))
        m.fighter(0, FOX, 61, 0)  # Stopped: whole lines at its feet.
        self.assertLines(m.draws()[0], FOX, 61, 0)
        self.assertEqual(m.held(0), (0, 0, 1, 0))

    def test_turning_a_run_around_starts_over_where_it_turned(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 25, 0, state=RUN)
        m.draws()
        m.fighter(0, FOX, 30, 0, state=TURNRUN, facing=-1)  # It flips partway through.
        self.assertLines(m.draws()[0], FOX, 0, 0, held=1, eaten=30, back=False)
        m.fighter(0, FOX, 31, 0, state=RUN, facing=-1)
        self.assertLines(m.draws()[0], FOX, 31, 0, held=-1, eaten=0, back=False)
        m.fighter(0, FOX, 21, 0, state=RUN, facing=-1)
        self.assertLines(m.draws()[0], FOX, 31, 0, held=-1, eaten=10, back=False)

    def test_starting_in_a_run_holds_them_there(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, state=RUN)
        self.assertLines(m.draws()[0], FOX, 10, 0, held=1, eaten=0, back=False)

    def test_a_jump_out_of_a_dash_keeps_the_dash_s_start(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 2, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 5, 0, state=KNEEBEND)  # Jumpsquat slides on, eating.
        self.assertLines(m.draws()[0], FOX, 0, 0, held=1, eaten=5)
        # In the air they stay put on the floor under it, eaten no further.
        m.fighter(0, FOX, 25, 30, air=True, state=JUMPF)
        self.assertLines(m.draws()[0], FOX, 0, single(27.2), held=1, eaten=5)
        self.assertEqual(m.held(0), (5, 1, 1, 0))
        m.fighter(0, FOX, 35, 0, state=LANDING, interruptible=True)
        self.assertLines(m.draws()[0], FOX, 0, 0, held=1, eaten=5)
        # A dash the same way out of the landing is a new dash.
        m.fighter(0, FOX, 36, 0, state=DASH_STATE)
        self.assertLines(m.draws()[0], FOX, 36, 0)

    def test_a_wavedash_out_of_a_run_keeps_the_back_half_hidden_until_it_s_actionable(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 25, 0, state=RUN)
        m.draws()
        m.fighter(0, FOX, 26, 0, state=KNEEBEND)
        m.draws()
        m.fighter(0, FOX, 35, 0, state=LANDINGFALLSPECIAL)
        self.assertLines(m.draws()[0], FOX, 0, 0, held=1, eaten=26, back=False)
        m.fighter(0, FOX, 38, 0)
        self.assertLines(m.draws()[0], FOX, 38, 0)

    def test_other_ground_states_out_of_a_dash_are_whole_lines_at_its_feet(self):
        m = self.m
        for state in (ATTACKDASH, WAIT, 39):  # A dash attack, stopping, a crouch.
            with self.subTest(state=state):
                m.fighter(0, FOX, 0, 0, state=DASH_STATE)
                m.draws()
                m.fighter(0, FOX, 6, 0, state=state)
                self.assertLines(m.draws()[0], FOX, 6, 0)
        # Jumpsquat from standing isn't a dash's: at its feet.
        m.fighter(0, FOX, 7, 0, state=KNEEBEND)
        self.assertLines(m.draws()[0], FOX, 7, 0)

    def test_a_savestate_load_mid_dash_starts_the_dash_over(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 10, 0, state=DASH_STATE)
        m.draws()
        m.fn("TestSet", 1, 3)
        self.assertLines(m.draws()[0], FOX, 10, 0)


@unittest.skipUnless(ISO.exists(), "needs melee.iso at the repository root")
class ThreatRangeTableTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        import threat_ranges
        cls.tr = threat_ranges
        with open(ISO, "rb") as iso:
            cls.rows = threat_ranges.measure(iso)
            cls.co = threat_ranges.f.archive(threat_ranges.f.read_file(iso, "PlCo.dat"))
            cls.common = threat_ranges.read_common(iso)
            cls.fox = threat_ranges.Fighter(iso, "PlFx", FOX, cls.co)
            cls.falcon = threat_ranges.Fighter(iso, "PlCa", FALCON, cls.co)

    def test_the_header_s_table_is_the_script_s(self):
        rows = header_table()
        self.assertEqual([name for name, _ in rows], self.tr.NAMES)
        for kind, (name, values) in enumerate(rows):
            with self.subTest(name=name):
                for got, want in zip(values, self.tr.ranges(self.rows[kind])):
                    self.assertAlmostEqual(got, want, places=4)

    def test_the_doc_s_table_is_the_script_s(self):
        doc = DOC.read_text()
        for kind, row in self.rows.items():
            if kind == NANA:
                continue
            name = "Ice Climbers (Popo)" if kind == POPO else self.tr.NAMES[kind]
            dash, frames = row["dash"]
            cells = [f"{dash:.1f} ({frames} frames)", str(row["jump_frame"])]
            cells += [f"{row[line][0]:.1f}" for line in self.tr.LINES[1:]]
            self.assertIn(f"| {name} | " + " | ".join(cells) + " |", doc)

    def test_each_jump_comes_on_the_earliest_dash_frame_with_the_fastest_takeoff(self):
        tr = self.tr
        for kind, row in self.rows.items():
            with self.subTest(kind=kind):
                n = row["jump_frame"]
                self.assertEqual(n, {FALCON: 4, GANONDORF: 3}.get(kind, 2))
        with open(ISO, "rb") as iso:
            for kind, prefix in ((FALCON, "PlCa"), (GANONDORF, "PlGn"), (FOX, "PlFx")):
                ft = tr.Fighter(iso, prefix, kind, self.co)
                frames = tr.dash_frames(ft)
                speeds = [tr.takeoff(ft, self.common, n)[1] for n in range(2, frames + 2)]
                n = self.rows[kind]["jump_frame"]
                self.assertEqual(speeds[n - 2], max(speeds))
                self.assertTrue(all(s < max(speeds) for s in speeds[:n - 2]))

    def test_fox_s_dash_and_takeoff_by_hand(self):
        # Frame 1 doesn't move; frame 2 adds dash_accel_mul + base (0.12) to the initial 1.9, frame 3
        # again, then 2.2 a frame until frame 11, the frame before Run.
        a = self.fox.a
        self.assertEqual(self.tr.dash_frames(self.fox), 11)
        x, v = 0.0, single(a["dash_initial_velocity"])
        for _ in range(10):
            v = min(single(v + single(a["dash_accel_mul"] + a["dash_accel_base"])), single(a["dash_max_velocity"]))
            x = single(x + v)
        self.assertAlmostEqual(self.rows[FOX]["dash"][0], x, places=4)
        self.assertAlmostEqual(x, 21.76, places=4)
        # Out of dash frame 2: 1.9 slides through three frames of KneeBend friction (0.16 above walk
        # speed, then 0.08) to 1.5, and 1.5 * 0.83 + 0.72 is past jump_h_max.
        self.assertAlmostEqual(self.tr.takeoff(self.fox, self.common, 2)[0], 1.74 + 1.58 + 1.5, places=4)
        self.assertEqual(self.rows[FOX]["takeoff"], a["jump_h_max"])

    def test_nana_s_row_is_popo_s(self):
        self.assertIs(self.rows[NANA], self.rows[POPO])


if __name__ == "__main__":
    unittest.main()
