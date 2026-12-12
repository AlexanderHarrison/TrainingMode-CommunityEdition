"""Hop Peak Lines (You) and Up-B Overlay (You): the global overlays that draw Target Practice's
and Grabs-ercise's Hop Peak Lines and Edgeguard's Player Up-B Overlay for every human player.

python tests/test_player_overlays.py -v
Builds tests/player_overlays_probe.c, which includes the production
src/player_overlays_game.c, and runs it as PowerPC code. The lines and the overlay are
stand-ins that record each call (their drawing has its own tests), so this checks whose
overlays draw, where and when: humans only, each character's lines once, both ledges of
the legal stages only, behind the fighters, and never in an event that draws its own.
It needs build/Start.dol.
"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/test-deps"))
from test_score_storage import NativeMachine

ELF = ROOT / "build/player-overlays-test.elf"
MEASURE, HOPS, UPB = range(3)
HUMAN, CPU, ABSENT = 0, 1, 3
MARIO, FOX = 0, 1
(LINKS, LINK, CREATES, LINES_GX_LINK, LINES_GX_PASS, FLAG_HOPS, FLAG_UPB, EVENT,
 LINE_SH, LINE_FH, LINE_DJ, ZELDA, SHEIK, ROY) = range(14)


def build():
    compiler = Path("C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe")
    subprocess.run([
        str(compiler) if compiler.exists() else "powerpc-eabi-gcc", "-O2", "-w",
        "-ffreestanding", "-fno-builtin", "-msdata=none", "-mcpu=750", "-nostdlib",
        "-Wl,-Ttext=0x80600000,-e,TestInit,--unresolved-symbols=ignore-all",
        "tests/player_overlays_probe.c", "-o", str(ELF)
    ], cwd=ROOT, check=True)


def signed(word):
    return word - (1 << 32) if word >> 31 else word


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
        self.fn("TestInit")

    def fn(self, name, *args):
        return signed(self.call(self.symbols[name], *args, count=1000000))

    def info(self, what):
        return self.fn("TestInfo", what)

    def on(self, *flags):
        self.fn("TestFlags", sum(1 << self.info(flag) for flag in flags))

    def draw(self, pass_=None):
        """Each call the overlays make on one pass (LINES_GX_PASS's by default), as
        (what, port, a, b, c)."""
        count = self.fn("TestDraw", self.info(LINES_GX_PASS) if pass_ is None else pass_)
        return [tuple(self.fn("TestCall", i, key) for key in range(5)) for i in range(count)]


def ledge_lines():
    """Up-B Sweetspot's ledge line IDs, by external stage ID (GetLedgePositions' table)."""
    text = (ROOT / "src/upbsweetspot.c").read_text(encoding="utf-8")
    table = text[text.index("ledge_ids[34][2] = {"):]
    table = table[:table.index("};")]
    return [(int(a, 16), int(b, 16)) for a, b in re.findall(r"\{ (0x[0-9A-F]+), (0x[0-9A-F]+) \}", table)]


class PlayerOverlaysTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build()

    def setUp(self):
        self.m = Machine()

    def test_nothing_draws_until_turned_on(self):
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.assertEqual(self.m.draw(), [])

    def test_a_gobj_on_the_lines_link_made_once_a_match(self):
        """Behind the fighters and items: on LINES_GX_LINK (GX link 4, before the fighters'),
        as the events' Hop Peak Lines draw, and only on its pass."""
        self.assertEqual(self.m.info(LINES_GX_LINK), 4)
        self.assertEqual((self.m.info(LINKS), self.m.info(LINK), self.m.info(CREATES)),
                         (1, self.m.info(LINES_GX_LINK), 1))
        self.m.fn("TestMatchStart")
        self.assertEqual(self.m.info(CREATES), 1)  # Still the match's.
        self.m.fn("TestSceneChange")
        self.m.fn("TestMatchStart")
        self.assertEqual((self.m.info(LINKS), self.m.info(CREATES)), (2, 2))
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.m.on(FLAG_HOPS, FLAG_UPB)
        for pass_ in range(3):
            if pass_ != self.m.info(LINES_GX_PASS):
                self.assertEqual(self.m.draw(pass_), [])
        self.assertTrue(self.m.draw())

    def test_hop_lines_for_each_human_in_the_global_line_colors(self):
        self.m.fn("TestPort", 0, CPU, MARIO)
        self.m.fn("TestPort", 1, HUMAN, FOX)
        self.m.fn("TestPort", 2, ABSENT, MARIO)
        self.m.fn("TestPort", 3, HUMAN, MARIO)
        self.m.on(FLAG_HOPS)
        colors = tuple(10 + self.m.info(line) for line in (LINE_SH, LINE_FH, LINE_DJ))
        self.assertEqual(self.m.draw(), [(MEASURE, 1, FOX, 1, 0), (HOPS, 1, *colors),
                                         (MEASURE, 3, MARIO, 1, 0), (HOPS, 3, *colors)])
        # Measured once: a port's lines are measured again only when its kind changes.
        self.assertEqual(self.m.draw(), [(HOPS, 1, *colors), (HOPS, 3, *colors)])

    def test_two_humans_playing_one_character_share_its_lines(self):
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.m.fn("TestPort", 1, HUMAN, FOX)
        self.m.on(FLAG_HOPS)
        self.assertEqual([call[:2] for call in self.m.draw()], [(MEASURE, 0), (HOPS, 0)])

    def test_zelda_and_sheik_are_measured_as_they_transform(self):
        self.m.fn("TestPort", 0, HUMAN, self.m.info(ZELDA))
        self.m.on(FLAG_HOPS)
        self.assertEqual(self.m.draw()[0][:3], (MEASURE, 0, self.m.info(ZELDA)))
        self.m.fn("TestPort", 0, HUMAN, self.m.info(SHEIK))
        self.assertEqual(self.m.draw()[0][:4], (MEASURE, 0, self.m.info(SHEIK), 2))

    def test_no_lines_for_a_kind_past_the_cast(self):
        self.m.fn("TestPort", 0, HUMAN, self.m.info(ROY) + 1)  # Master Hand and the rest.
        self.m.on(FLAG_HOPS)
        self.assertEqual(self.m.draw(), [])

    def test_up_b_overlay_at_both_ledges_of_each_legal_stage_for_each_human(self):
        lines = ledge_lines()
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.m.fn("TestPort", 1, CPU, MARIO)
        self.m.fn("TestPort", 4, HUMAN, MARIO)
        self.m.on(FLAG_UPB)
        stages = [self.m.fn("TestStageID", i) for i in range(6)]
        for stage in stages:
            with self.subTest(stage=stage):
                self.m.fn("TestStage", stage)
                left, right = lines[stage]  # Up-B Sweetspot's ledges, at x = -100 - ID and 100 + ID.
                ledges = [(-100 - left, -1, 1), (100 + right, 1, 1)]  # x, outward, UpB_Colors.
                self.assertEqual(self.m.draw(), [(UPB, ply, *ledge) for ply in (0, 4) for ledge in ledges])
        for stage in set(range(len(lines))) - set(stages):
            with self.subTest(stage=stage):
                self.m.fn("TestStage", stage)
                self.assertEqual(self.m.draw(), [])

    def test_hop_lines_on_the_legal_stages_only(self):
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.m.on(FLAG_HOPS)
        stages = [self.m.fn("TestStageID", i) for i in range(6)]
        for stage in range(len(ledge_lines())):
            with self.subTest(stage=stage):
                self.m.fn("TestStage", stage)
                self.assertEqual(bool(self.m.draw()), stage in stages)

    def test_an_event_that_draws_its_own_is_left_alone(self):
        self.m.fn("TestPort", 0, HUMAN, FOX)
        self.m.on(FLAG_HOPS, FLAG_UPB)
        event = self.m.info(EVENT)
        self.m.fn("TestEvent", event, 1, 0)  # Target Practice, Grabs-ercise.
        self.assertEqual({call[0] for call in self.m.draw()}, {UPB})
        self.m.fn("TestEvent", event, 0, 1)  # Edgeguard, Up-B Sweetspot.
        self.assertEqual({call[0] for call in self.m.draw()}, {MEASURE, HOPS})
        self.m.fn("TestEvent", event, 0, 0)  # Any other event (Fox's lines are measured now).
        self.assertEqual({call[0] for call in self.m.draw()}, {HOPS, UPB})
        # The last event's desc stays after leaving it: out of the events, both draw.
        self.m.fn("TestEvent", event + 1, 1, 1)
        self.assertEqual({call[0] for call in self.m.draw()}, {HOPS, UPB})


if __name__ == "__main__":
    unittest.main()
