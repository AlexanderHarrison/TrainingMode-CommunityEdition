"""Threat Range Lines: each fighter's dash, hops and platform drop, on every floor they reach,
in a run its short hop, double jump and wavedash, and in a dash its short hop, full hop and
wavedash following it and its dash line held where the dash started.

python tests/test_threat_lines.py -v
Builds tests/threat_lines_probe.c, which includes the production
src/stage_overlay_game.c, and runs it as PowerPC code. The fighters (with their
attributes from melee.iso), the stage's floor lines, PlCo's drop speed, the
settings and the savestate restore serial are fixtures, and the GX FIFO writes
are recorded, so this checks what the overlay asks the GPU to draw, not the
picture. Mirror (below) replays src/threat_lines.h's plan and lines in Python
with scripts/threat_ranges.py's fly() and run_reach(): every draw is checked
against it vertex by vertex, and the hand-written tests check what the lines
mean. It also checks the header's table and docs/THREAT-RANGE-LINES.md against
the script, the flights (standing and in a run) against the script's bit for
bit, and the hops' ECB shortcut against the script's full per-frame model. It
needs melee.iso at the repo root.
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
FLAG, COUNT, WIDTH, REBIRTHWAIT, ROY, ALPHA, BLAST_ZONES, LIVE, FLAG_YOU, FLOORS = range(10)
GROUND_INDEX, ATTR, GROUND_SPEED, OUTLINE_WIDTH = 29, 30, 31, 32
DASH, SH, FH, DROP, DJ, WD = range(6)
LINES = 6
SH_FAR, SH_NEAR, FH_FAR, FH_NEAR, DROP_FAR = range(5)
# The OSD palette (OSD_PaletteColor): Teal, Sky Blue, Gray, Blue, Red, Lavender, the line colors'
# defaults (ThreatColors).
PALETTE = [0x00B4A0, 0x78C8FF, 0xA0A0A0, 0x4691FF, 0xFF4646, 0xC8A0FF]
# The line colors (TMLine), by the TestSet line color they're set with, and each line's.
LINE_DOUBLE_JUMP, LINE_FULL_HOP, LINE_SHORT_HOP, LINE_DASH, LINE_WAVEDASH, LINE_DROP = range(6)
LINE_OF = {DASH: LINE_DASH, SH: LINE_SHORT_HOP, FH: LINE_FULL_HOP, DROP: LINE_DROP, DJ: LINE_DOUBLE_JUMP,
           WD: LINE_WAVEDASH}
# The OSD palette's White..Lavender, the line colors' values (osd_style.c).
LINE_COLORS = [0xFFFFFF, 0xFF4646, 0x8DFF6E, 0x4691FF, 0xFFF000, 0x00FFFF, 0xFF50FF, 0xFF9628, 0xFF8CC8,
               0xA064FF, 0x00B4A0, 0xC8FF32, 0xA0A0A0, 0x78C8FF, 0xC8A0FF]
OUTLINE = (0, 0, 0, 230)  # ThreatOutline: black at THREAT_LINE_ALPHA.
REACH = 0.25  # THREAT_OUTLINE_REACH: how far the outline goes past each piece's ends.
MARIO, FOX, FALCON, PEACH, POPO, NANA, GANONDORF, GAW = 0, 1, 2, 9, 10, 11, 25, 24
KIRBY, NESS, YOSHI, JIGGLYPUFF, MEWTWO, MARTH = 4, 8, 14, 15, 16, 18
# Whose double jump has no line: their table rows have dj_frames 0.
SPECIAL_DOUBLE_JUMPS = (KIRBY, NESS, PEACH, YOSHI, JIGGLYPUFF, MEWTWO)
# The run flights TestRun gives: the short hop's landings forward, back fast falling and back
# floating, and its apex; the double jump's landings forward and back, and its highest; the
# wavedash forward and back; and the short hop's takeoff (where, how fast forward and back).
RUN_SH, RUN_SH_FAST, RUN_SH_FLOAT, RUN_SH_APEX, RUN_DJ, RUN_DJ_BACK, RUN_DJ_TOP, RUN_WD, RUN_WD_BACK, \
    RUN_TAKEOFF_X, RUN_TAKEOFF_VX, RUN_TAKEOFF_BACK_VX = range(12)
RUN_FULL = 12  # Added to any of them: the full hop's instead of the short hop's.
# ASID_*: TestInfo gives the build's, which test_the_build_s_constants checks against these.
WAIT, TURN, TURNRUN, DASH_STATE, RUN, RUNDIRECT, RUNBRAKE, KNEEBEND, JUMPF = 14, 18, 19, 20, 21, 22, 23, 24, 25
FALL, LANDING, LANDINGFALLSPECIAL, ATTACKDASH, LANDINGAIRN, LANDINGAIRLW = 29, 42, 43, 50, 70, 74
DAMAGEFALL, DAMAGEHI1, DAMAGEFLYROLL, DAMAGESCREW, DAMAGESCREWAIR, PASSIVE, PASSIVECEIL = 38, 75, 91, 156, 157, 199, 204
# A stage line: (x0, y0, x1, y1, how, line_prev, line_next). how: a floor, a platform, disabled
# in its flags, or switched off (GrColl_CheckIfLineEnabled says no).
FLOOR, PLATFORM, DISABLED, OFF = 1, 2, 4, 8
TOP = 2 * 27.2
# Battlefield-like: the main floor in two connected halves between its walls, the side
# platforms and the top one.
STAGE = [
    (-68.4, 0, 0, 0, FLOOR, 2, 1),
    (0, 0, 68.4, 0, FLOOR, 0, 3),
    (-68.4, -30, -68.4, 0, 0, -1, 0),
    (68.4, 0, 68.4, -30, 0, 1, -1),
    (-57.6, 27.2, -20, 27.2, FLOOR | PLATFORM, -1, -1),
    (20, 27.2, 57.6, 27.2, FLOOR | PLATFORM, -1, -1),
    (-18.8, TOP, 18.8, TOP, FLOOR | PLATFORM, -1, -1),
]
LEFT_PLATFORM, RIGHT_PLATFORM, TOP_PLATFORM = 4, 5, 6
# One flat floor and nothing over it, where every line is whole.
FLAT = [(-200, 0, 200, 0, FLOOR, -1, -1)]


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


def signed(word):
    return word - (1 << 32) if word >> 31 else word


def header_table():
    """src/threat_lines.h's rows: [(name, [ThreatChar's eight values])], by internal kind."""
    text = HEADER.read_text()
    number = r'(-?[\d.]+(?:e-?\d+)?)f'
    rows = re.findall(r'\{' + ', '.join([number] * 8) + r'\}, // (.+)', text)
    return [(name, [float(v) for v in values]) for *values, name in rows]


def premultiplied(rgb):
    return tuple(c * 230 // 255 for c in (rgb >> 16, rgb >> 8 & 255, rgb & 255)) + (230,)


def color(line):
    return premultiplied(PALETTE[line])


ISO_DATA = None


def iso_data():
    """(threat_ranges.measure()'s rows, PlCo's common values), read once."""
    global ISO_DATA
    if ISO_DATA is None:
        import threat_ranges as tr
        with open(ISO, "rb") as iso:
            ISO_DATA = tr.measure(iso), tr.read_common(iso)
    return ISO_DATA


class Mirror:
    """src/threat_lines.h's ThreatLines_Plan and ThreatLines_Emit in Python, in single
    precision, on a stage of STAGE-style lines. common: PlCo's values (read_common()), which a
    run's lines use."""

    def __init__(self, stage, pass_vy, common=None):
        import threat_ranges as tr
        self.tr = tr
        self.stage = stage
        self.pass_vy = pass_vy
        self.common = common
        self.table = [dict(zip(tr.TABLE, [single(v) for v in values])) for _, values in header_table()]

    def ends(self, i):
        """ThreatLines_Line: an enabled floor line's ends, left first, or None."""
        if not 0 <= i < len(self.stage):
            return None
        x0, y0, x1, y1, how, _, _ = self.stage[i]
        if not how & FLOOR or how & (DISABLED | OFF):
            return None
        a, b = (single(x0), single(y0)), (single(x1), single(y1))
        if a[0] > b[0]:
            a, b = b, a
        return (a, b) if single(b[0] - a[0]) >= single(0.01) else None

    def chain(self, i):
        lowest = i
        for way in (0, 1):
            at = i
            for _ in range(64):
                if self.ends(at) is None:
                    break
                lowest = min(lowest, at)
                at = self.stage[at][6 if way else 5]
                if at == i:
                    break
        return lowest

    def plan(self, kind, attrs, anchor):
        row = self.table[kind]
        stood = self.ends(anchor["line"])
        mine = self.chain(anchor["line"]) if stood else -1
        floors = []
        for i in range(len(self.stage)):
            if len(floors) >= 32:
                break
            ends = self.ends(i)
            if ends is None:
                continue
            (x0, y0), (x1, y1) = ends
            chain = self.chain(i)
            h = 0.0 if chain == mine else single(single(y0 + y1) * 0.5 - anchor["y"])
            floors.append(dict(x0=x0, y0=y0, x1=x1, y1=y1, h=h, chain=chain, lo=[0.0] * LINES,
                               hi=[0.0] * LINES))
        heights = [f["h"] for f in floors]
        if anchor.get("run") or anchor.get("dash"):
            return self.plan_run(row, attrs, anchor, floors, heights, mine)
        lands, apexes = zip(*(self.tr.fly(attrs, row, flight, heights, self.pass_vy) for flight in range(5)))
        ceiling = [0.0] * LINES
        ceiling[SH], ceiling[FH] = apexes[SH_FAR], apexes[FH_FAR]
        platform = stood is not None and self.stage[anchor["line"]][4] & PLATFORM
        for i, f in enumerate(floors):
            if f["chain"] == mine:
                f["hi"][DASH] = row["dash"]
            for line, far_flight, near_flight in ((SH, SH_FAR, SH_NEAR), (FH, FH_FAR, FH_NEAR)):
                far, near = lands[far_flight][i], lands[near_flight][i]
                if far is None:
                    continue
                lo = 0.0 if near is None or near < 0 else near
                if far > lo:
                    f["lo"][line], f["hi"][line] = lo, far
            drop = lands[DROP_FAR][i]
            if platform and f["chain"] != mine and f["h"] < 0 and drop is not None and drop > 0:
                f["hi"][DROP] = drop
        return dict(floors=floors, ceiling=ceiling)

    def plan_run(self, row, attrs, anchor, floors, heights, mine):
        """ThreatLines_PlanRun: a run's lines, or a dash's. A run's double jump (DJ, the
        script's "dj") is commented out there, so it's left out here too: to bring it back,
        put back `second = FH if dash else DJ` and "fh" if dash else "dj" for its reach."""
        dash = anchor.get("dash", False)
        got = self.tr.run_reach(attrs, row, self.common or iso_data()[1], anchor["speed"], heights, dash)
        ceiling = [0.0] * LINES
        ceiling[SH] = got["ceiling"]["sh"]
        hops = [(SH, got["sh"])]
        if dash:
            ceiling[FH] = got["ceiling"]["fh"]
            hops.append((FH, got["fh"]))
        for i, f in enumerate(floors):
            for line, reaches in hops:
                if reaches[i] is not None:
                    f["lo"][line], f["hi"][line] = reaches[i]
            if f["chain"] == mine:
                if got["wd"] is not None:
                    f["lo"][WD], f["hi"][WD] = got["wd"]
                if dash:
                    f["hi"][DASH] = row["dash"]
        return dict(floors=floors, ceiling=ceiling)

    @staticmethod
    def catches(p, g, f, m):
        return g["chain"] != f["chain"] and g["h"] > f["h"] and g["h"] < p["ceiling"][m]

    @staticmethod
    def floor_y(f, x):
        return f["y0"] + (f["y1"] - f["y0"]) * (x - f["x0"]) / (f["x1"] - f["x0"])

    def stretch(self, p, f, m, s, e, side, start, ticks):
        out = []
        far, near = (e, s) if side > 0 else (s, e)
        s, e = max(s, f["x0"]), min(e, f["x1"])
        at = s
        while at < e:
            moved = True
            while moved:
                moved = False
                for g in p["floors"]:
                    if self.catches(p, g, f, m) and g["x0"] <= at < g["x1"]:
                        at, moved = g["x1"], True
            if at >= e:
                break
            nxt = e
            for g in p["floors"]:
                if self.catches(p, g, f, m) and at < g["x0"] < nxt:
                    nxt = g["x0"]
            if not ticks:
                out += [(at, self.floor_y(f, at), m), (nxt, self.floor_y(f, nxt), m)]
            else:
                if far in (at, nxt):
                    y = self.floor_y(f, far)
                    out += [(far, y, m), (far, y + 3, m)]
                if start and near in (at, nxt):
                    y = self.floor_y(f, near)
                    out += [(near, y, m), (near, y - 1.5, m)]
            at = nxt
        return out

    def emit(self, p, anchor):
        """[(x, y, line)]: the lines, the dash's over them, then their ticks."""
        out = []
        held, eaten, dash = anchor["dir"], anchor["eaten"], anchor.get("dash", False)
        follow = anchor.get("run", False) or dash
        for ticks in (False, True):
            for dash_pass in (False, True):
                for f in p["floors"]:
                    for m in sorted(range(LINES), key=lambda m: -f["hi"][m]):
                        if (m == DASH) != dash_pass or not f["hi"][m] > f["lo"][m]:
                            continue
                        for side in (-1, 1):
                            near, start = f["lo"][m], f["lo"][m] > 0
                            x = anchor.get("dash_x", anchor["x"]) if dash_pass else anchor["x"]
                            if dash_pass:
                                if dash and side == held and eaten > near:
                                    near, start = eaten, False
                            elif follow:
                                if side != held:
                                    continue
                                start = True
                            if near >= f["hi"][m]:
                                continue
                            hi = f["hi"][m]
                            s, e = (single(x + near), single(x + hi)) if side > 0 else (single(x - hi), single(x - near))
                            out += self.stretch(p, f, m, s, e, side, start, ticks)
        return out


def ground_line(stage, x, y):
    """The floor line under (x, y) in stage, as coll_data.ground_index would be, or -1."""
    mirror = Mirror(stage, 0.0)
    for i in range(len(stage)):
        ends = mirror.ends(i)
        if ends and ends[0][0] <= x <= ends[1][0]:
            f = dict(x0=ends[0][0], y0=ends[0][1], x1=ends[1][0], y1=ends[1][1])
            if abs(Mirror.floor_y(f, x) - y) < 0.01:
                return i
    return -1


def expected(stage, kind, x, y, line=None, held=0, eaten=0.0, speed=None, dash=None):
    """[(x, y, line)]: a fighter's lines from (x, y), stood on floor line line (the one under it by
    default), as Mirror draws them: whole, or with speed a run's lines going the way held says (1
    right, -1 left) that fast, or with dash (where it started) a dash's going the way held says at
    speed (0 by default; negative going back), its dash line eaten that far."""
    rows, common = iso_data()
    mirror = Mirror(stage, common["pass_vy"], common)
    if line is None:
        line = ground_line(stage, x, y)
    anchor = dict(x=single(x), y=single(y), line=line, dir=held, eaten=single(eaten),
                  run=speed is not None and dash is None, dash=dash is not None,
                  dash_x=single(x if dash is None else dash), speed=single(speed or 0.0))
    return mirror.emit(mirror.plan(kind, rows[kind]["attrs"], anchor), anchor)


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
        self.rows, self.common = iso_data()
        self.pass_vy = self.common["pass_vy"]
        self.fn("TestInit")
        for what, name in enumerate(("above_walk", "dodge_speed", "dodge_decay", "dodge_landing")):
            self.fn("TestCommon", what, bits(self.common[name]))
        self.fn("TestSet", 0, 1 << self.info(FLAG) | 1 << self.info(FLAG_YOU))  # Everyone's.
        self.lines(STAGE)

    def write(self, uc, access, address, size, value, data):
        self.fifo.append((size, value & 0xFFFFFFFF))

    def fn(self, name, *args):
        return self.call(self.symbols[name], *args, count=100000000)

    def info(self, what):
        return signed(self.fn("TestInfo", what))

    def lines(self, stage):
        self.stage = stage
        for i, (x0, y0, x1, y1, how, prev, nxt) in enumerate(stage):
            self.fn("TestLine", i, bits(x0), bits(y0), bits(x1), bits(y1), how, prev, nxt)
        self.fn("TestSet", 3, len(stage))

    def ground(self, x, y):
        return ground_line(self.stage, x, y)

    def fighter(self, ply, kind, x, y, air=False, state=WAIT, dead=False, present=True, which=0, cpu=False,
                facing=1, frame=0, interruptible=False, landing_lag=4, ground=None, speed=0.0):
        """A port's fighter. ground: the floor line it stands on, or the one under it; speed: its
        ground speed."""
        self.fn("TestFighter", ply, kind, bits(x), bits(y), state,
                int(present) | which << 1 | int(air) << 2 | int(dead) << 3 | int(cpu) << 4)
        if ground is None:
            ground = -1 if air else self.ground(x, y)
        self.fn("TestFighterMore", ply, bits(facing), bits(frame), int(interruptible), bits(landing_lag), ground,
                bits(speed))
        if kind in self.rows:
            import threat_ranges as tr
            attrs = self.rows[kind]["attrs"]
            for index, name in enumerate(tr.ATTRS):
                value = attrs[name]
                self.fn("TestAttr", ply, index, value if name == "max_jumps" else bits(value))

    def anchor(self, ply):
        """(x, y, live)."""
        return (f32(self.fn("TestAnchor", ply, 0)), f32(self.fn("TestAnchor", ply, 1)), self.fn("TestAnchor", ply, 2))

    def held(self, ply):
        """The anchor's dash hold or run: (eaten, dir, run, dashing)."""
        a = [self.fn("TestAnchor", ply, what) for what in range(3, 7)]
        return (f32(a[0]), signed(a[1]), a[2], a[3])

    def speed(self, ply):
        return f32(self.fn("TestAnchor", ply, 8))

    def dash(self, ply):
        """(whether its lines are a dash's, where its dash line starts)."""
        return self.fn("TestAnchor", ply, 9), f32(self.fn("TestAnchor", ply, 10))

    def line(self, ply):
        return signed(self.fn("TestAnchor", ply, 7))

    def plan(self):
        """The last planned fighter's floors: [(h, chain, lo, hi, (x0, y0, x1, y1))], and the ceilings."""
        count = self.fn("TestPlan", 0, 0, 0)
        floors = []
        for i in range(count):
            floors.append((f32(self.fn("TestPlan", i, 1, 0)), self.fn("TestPlan", i, 2, 0),
                           [f32(self.fn("TestPlan", i, 3, n)) for n in range(LINES)],
                           [f32(self.fn("TestPlan", i, 4, n)) for n in range(LINES)],
                           tuple(f32(self.fn("TestPlan", i, 5, n)) for n in range(4))))
        return floors, [f32(self.fn("TestPlan", 0, 6, n)) for n in range(LINES)]

    def run(self, ply, what, speed, h=0.0):
        """TestRun: a run flight's value, None for no landing."""
        value = f32(self.fn("TestRun", ply, what, bits(speed), bits(h)))
        return None if value >= 1e29 else value

    def fly(self, ply, flight, h):
        """ThreatLines_Fly to one height: (where it lands or None, its apex)."""
        land = f32(self.fn("TestFly", ply, flight, bits(h), 0))
        return (None if land >= 1e29 else land), f32(self.fn("TestFly", ply, flight, bits(h), 1))

    def draws(self, render_pass=2):
        """Each fighter's lines' GXBegin as (shape, line width, depth compare, depth update,
        vertices), after checking the outline batch drawn just before each (outlined())."""
        batches = self.batches(render_pass)
        assert len(batches) % 2 == 0, "each fighter's lines come after their outline"
        for outline, lines in zip(batches[::2], batches[1::2]):
            assert outline[:4] == (GX_LINES, 36, 0, 0), outline[:4]
            assert outline_matches(outline[4], lines[4])
        return batches[1::2]

    def batches(self, render_pass=2):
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


def outlined(vertices):
    """ThreatLines_Piece's outline of GX_LINES vertices' (x, y): each piece REACH longer at
    each end, along it."""
    out = []
    for a, b in zip(vertices[::2], vertices[1::2]):
        (x0, y0), (x1, y1) = a[:2], b[:2]
        if x0 == x1:
            d = REACH if y1 > y0 else -REACH
            y0, y1 = y0 - d, y1 + d
        else:
            d = REACH if x1 > x0 else -REACH
            rise = (y1 - y0) / (x1 - x0) * d
            x0, y0, x1, y1 = x0 - d, y0 - rise, x1 + d, y1 + rise
        out += [(x0, y0), (x1, y1)]
    return out


def outline_matches(outline, lines, black=OUTLINE):
    """Whether outline's vertices, (x, y, ..., color), are lines' outlined() in black, to
    within single precision."""
    return len(outline) == len(lines) and all(
        abs(g[0] - w[0]) < 1e-3 and abs(g[1] - w[1]) < 1e-3 and g[-1] == black
        for g, w in zip(outline, outlined(lines)))


def segments(draw, line, ticks=False):
    """A draw's pieces of one line as ((x0, y0), (x1, y1)) pairs: its lines, or with ticks
    its ticks."""
    vertices = draw[4]
    pairs = [(vertices[i], vertices[i + 1]) for i in range(0, len(vertices), 2)]
    out = [((a[0], a[1]), (b[0], b[1])) for a, b in pairs if a[3] == color(line)]
    return [s for s in out if (s[0][0] == s[1][0]) == ticks and (s[0][1] != s[1][1] or not ticks)]


@unittest.skipUnless(ISO.exists(), "needs melee.iso at the repo root")
class ThreatLineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build()

    def setUp(self):
        self.m = Machine()

    def assertDrawn(self, draw, kind, x, y, line=None, held=0, eaten=0.0, speed=None, dash=None):
        """draw is a fighter's lines as expected() has them."""
        shape, width, compare, update, vertices = draw
        self.assertEqual((shape, width, compare, update), (GX_LINES, 18, 0, 0))
        want = expected(self.m.stage, kind, x, y, line, held, eaten, speed, dash)
        self.assertEqual(len(vertices), len(want))
        for (gx, gy, gz, gc), (wx, wy, wm) in zip(vertices, want):
            self.assertAlmostEqual(gx, wx, places=3)
            self.assertAlmostEqual(gy, wy, places=3)
            self.assertEqual(gz, 0)
            self.assertEqual(gc, color(wm))

    def reach(self, kind, line, h):
        import threat_ranges as tr
        mirror = Mirror(STAGE, self.m.pass_vy)
        return tr.reach(self.m.rows[kind]["attrs"], mirror.table[kind], line, single(h), self.m.pass_vy)

    # The build and the table.

    def test_the_build_s_constants(self):
        m = self.m
        self.assertEqual((m.info(COUNT), m.info(WIDTH), m.info(ALPHA), m.info(ROY)), (LINES, 18, 230, 26))
        self.assertEqual((m.info(FLAG), m.info(FLAG_YOU), m.info(FLOORS)), (18, 19, 32))
        states = (TURN, TURNRUN, DASH_STATE, RUN, RUNDIRECT, RUNBRAKE, KNEEBEND, LANDING, LANDINGFALLSPECIAL,
                  LANDINGAIRN, LANDINGAIRLW, GAW)
        self.assertEqual(tuple(m.info(what) for what in range(10, 22)), states)
        self.assertEqual(tuple(m.info(what) for what in range(22, 29)),
                         (DAMAGEFALL, DAMAGEHI1, DAMAGEFLYROLL, DAMAGESCREW, DAMAGESCREWAIR, PASSIVE, PASSIVECEIL))
        self.assertEqual((m.info(GROUND_INDEX), m.info(ATTR), m.info(GROUND_SPEED)), (0x83C, 0x110, 0xEC))
        self.assertEqual((f32(m.fn("TestConstant", 0)), f32(m.fn("TestConstant", 1))), (3.0, 1.5))
        import threat_ranges as tr
        self.assertEqual(f32(m.fn("TestConstant", 2)), tr.WD_COS)
        self.assertEqual((m.info(OUTLINE_WIDTH), f32(m.fn("TestConstant", 3))), (36, REACH))

    def test_the_colors_are_premultiplied(self):
        for line in range(-1, LINES):
            c = self.m.fn("TestColor", line) & 0xFFFFFFFF
            self.assertEqual((c >> 24, c >> 16 & 255, c >> 8 & 255, c & 255), OUTLINE if line < 0 else color(line))

    def test_the_probe_s_table_is_the_header_s(self):
        rows = header_table()
        self.assertEqual(len(rows), 27)
        for kind, (_, values) in enumerate(rows):
            self.assertEqual([f32(self.m.fn("TestChar", kind, what)) for what in range(8)],
                             [single(v) for v in values])
        self.assertEqual(rows[NANA][1], rows[POPO][1])

    def test_the_header_s_table_is_the_script_s(self):
        import threat_ranges as tr
        for kind, (name, values) in enumerate(header_table()):
            with self.subTest(name=name):
                self.assertEqual(name, tr.NAMES[kind])
                self.assertEqual([single(v) for v in values], [single(v) for v in tr.table_row(self.m.rows[kind])])

    def test_the_doc_s_table_is_the_script_s(self):
        import threat_ranges as tr
        doc = DOC.read_text(encoding="utf-8")
        for row in tr.markdown(self.m.rows, self.m.pass_vy) + tr.run_markdown(self.m.rows, self.m.common):
            self.assertIn(row + "\n", doc)

    def test_the_flights_are_the_script_s_bit_for_bit(self):
        import threat_ranges as tr
        m = self.m
        table = Mirror(STAGE, m.pass_vy).table
        for kind in range(27):
            m.fighter(0, kind, 0, 0)
            for flight in range(5):
                for h in (0.0, 27.2, TOP, -27.2, -TOP, -120.0, 3.5):
                    with self.subTest(kind=kind, flight=flight, h=h):
                        land, apex = tr.fly(m.rows[kind]["attrs"], table[kind], flight, [single(h)], m.pass_vy)
                        self.assertEqual(m.fly(0, flight, h), (land[0], apex))

    def test_the_drop_falls_at_plco_s_speed(self):
        m = self.m
        m.fighter(0, FOX, 0, 0)
        before = m.fly(0, DROP_FAR, -27.2)
        m.fn("TestPassSpeed", bits(-3.0))
        after = m.fly(0, DROP_FAR, -27.2)
        self.assertLess(after[0], before[0])  # Falling faster, it drifts less before it lands.

    def test_the_flights_ecb_shortcut_lands_within_a_frame_of_the_full_model(self):
        """The header's flights use one ECB bottom for JumpF and one for Fall (the table's);
        the script's jump() poses the ECB every frame. Drifting forward with no fast fall,
        both land on the floor they left within one frame's drift."""
        import threat_ranges as tr
        m = self.m
        table = Mirror(STAGE, m.pass_vy).table
        for kind in range(27):
            row = m.rows[kind]
            for full, flight in ((False, SH_FAR), (True, FH_FAR)):
                with self.subTest(kind=kind, full=full):
                    land = tr.fly(row["attrs"], table[kind], flight, [0.0], m.pass_vy)[0][0]
                    self.assertLessEqual(abs(land - row[(full, 1)][0]), 1.5)

    # What the lines mean.

    def test_standing_shows_the_dash_and_each_hop_s_range_on_its_own_floor(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, -10, 0)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, -10, 0)
        dash = single(header_table()[FOX][1][0])
        sh, fh = self.reach(FOX, "sh", 0), self.reach(FOX, "fh", 0)
        self.assertGreater(sh[0], 0)  # A hop can't land closer than its shortest.
        # The dash from the fighter out each way; each hop from its shortest landing to its farthest.
        self.assertEqual(sorted(segments(draw, DASH)), [((single(-10 - dash), 0), (-10, 0)),
                                                        ((-10, 0), (single(-10 + dash), 0))])
        for line, (lo, hi) in ((SH, sh), (FH, fh)):
            got = sorted((a[0], b[0]) for a, b in segments(draw, line) if a[1] == 0)
            self.assertEqual(got, [(single(-10 - hi), single(-10 - lo)), (single(-10 + lo), single(-10 + hi))])
            # A tall tick up at the farthest, a short one down at the shortest.
            ticks = sorted(segments(draw, line, ticks=True))
            self.assertIn(((single(-10 + hi), 0), (single(-10 + hi), 3)), ticks)
            self.assertIn(((single(-10 + lo), 0), (single(-10 + lo), -1.5)), ticks)
        # The dash starts at the fighter: no start tick, only the far ones.
        self.assertEqual(len(segments(draw, DASH, ticks=True)), 2)
        self.assertEqual(segments(draw, DROP), [])  # No platform under it to drop through.

    def test_each_line_is_drawn_in_its_line_color(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, -10, 0)
        # The defaults: teal dash, sky blue short hop, gray full hop.
        self.assertEqual(set(v[3] for v in m.draws()[0][4]), {color(DASH), color(SH), color(FH)})
        # And the platform drop's blue.
        m.lines(STAGE)
        m.fighter(0, FOX, -40, 27.2)
        self.assertIn(color(DROP), set(v[3] for v in m.draws()[0][4]))
        m.lines(FLAT)
        m.fighter(0, FOX, -10, 0)
        picks = {LINE_DASH: 14, LINE_SHORT_HOP: 0, LINE_FULL_HOP: 4, LINE_DOUBLE_JUMP: 8, LINE_WAVEDASH: 11, LINE_DROP: 9}
        for line, value in picks.items():
            m.fn("TestSet", 5, line << 8 | value)
        self.assertEqual(set(v[3] for v in m.draws()[0][4]),
                         {premultiplied(LINE_COLORS[picks[LINE_OF[line]]]) for line in (DASH, SH, FH)})
        # In a run, the wavedash's.
        m.fighter(0, FOX, 20, 0, state=RUN, facing=1, speed=2.0)
        self.assertEqual(set(v[3] for v in m.draws()[0][4]),
                         {premultiplied(LINE_COLORS[picks[LINE_OF[line]]]) for line in (SH, WD)})
        # The platform drop's too.
        m.lines(STAGE)
        m.fighter(0, FOX, -40, 27.2)
        drawn = set(v[3] for v in m.draws()[0][4])
        self.assertIn(premultiplied(LINE_COLORS[picks[LINE_DROP]]), drawn)
        self.assertNotIn(color(DROP), drawn)

    def test_the_longest_line_on_a_floor_is_drawn_first(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, -10, 0)
        vertices = m.draws()[0][4]
        on_floor = [v[3] for v in vertices if v[1] == 0]
        firsts = list(dict.fromkeys(on_floor))
        self.assertEqual(firsts, [color(FH), color(SH), color(DASH)])  # Fox: FH 53.4, SH 37.6, dash 21.8.

    def test_the_lines_draw_over_a_wider_black_outline_that_goes_round_their_ends(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, -10, 0)
        outline, lines = m.batches()
        self.assertEqual(outline[:4], (GX_LINES, 36, 0, 0))
        self.assertEqual(lines[:4], (GX_LINES, 18, 0, 0))
        self.assertEqual({v[3] for v in outline[4]}, {OUTLINE})
        self.assertEqual(len(outline[4]), len(lines[4]))
        pieces = [((a[0], a[1]), (b[0], b[1])) for a, b in zip(outline[4][::2], outline[4][1::2])]
        dash = single(header_table()[FOX][1][0])
        # The dash out to the right, a quarter unit longer each way, and its far tick up, a
        # quarter longer at the top and the bottom.
        self.assertIn(((-10 - REACH, 0), (single(single(-10 + dash) + REACH), 0)), pieces)
        self.assertIn(((single(-10 + dash), -REACH), (single(-10 + dash), 3 + REACH)), pieces)
        # A hop's start tick goes down: the outline reaches past its bottom too.
        lo = self.reach(FOX, "sh", 0)[0]
        self.assertIn(((single(-10 + lo), REACH), (single(-10 + lo), -1.5 - REACH)), pieces)

    def test_a_line_over_a_join_between_floor_lines_is_drawn_on_both_with_one_end_tick(self):
        m = self.m
        m.fighter(0, FOX, -5, 0)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, -5, 0)
        dash = single(header_table()[FOX][1][0])
        self.assertIn(((-5, 0), (0, 0)), segments(draw, DASH))
        self.assertIn(((0, 0), (single(-5 + dash), 0)), segments(draw, DASH))
        ticks = segments(draw, DASH, ticks=True)
        self.assertEqual(sorted(t[0][0] for t in ticks), [single(-5 - dash), single(-5 + dash)])

    def test_hops_up_land_on_the_platforms_they_reach(self):
        m = self.m
        m.fighter(0, FOX, 0, 0)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, 0, 0)
        lo, hi = self.reach(FOX, "fh", 27.2)
        self.assertIsNone(self.reach(FOX, "sh", 27.2))  # Fox's short hop doesn't get up there.
        up = sorted((a[0], b[0]) for a, b in segments(draw, FH) if a[1] == single(27.2))
        self.assertEqual(up, [(single(-hi), single(-lo)), (single(lo), single(hi))])
        self.assertEqual([s for s in segments(draw, SH) if s[0][1] != 0], [])
        self.assertEqual([s for s in segments(draw, FH) if s[0][1] == single(TOP)], [])  # Nor the top.
        self.assertEqual([s for s in segments(draw, DASH) if s[0][1] != 0], [])  # A dash stays on its floor.

    def test_a_platform_s_drop_and_hops_down_show_on_the_floor_below_only_past_the_platforms(self):
        m = self.m
        m.fighter(0, FOX, -40, 27.2)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, -40, 27.2)
        lo, hi = self.reach(FOX, "drop", -27.2)
        # The drop from the platform, out each way, on the main floor.
        self.assertEqual(lo, 0)
        drop = sorted((a[0], b[0]) for a, b in segments(draw, DROP))
        self.assertEqual(drop, [(single(-40 - hi), -40), (-40, single(-40 + hi))])
        self.assertTrue(all(a[1] == 0 for a, _ in segments(draw, DROP)))
        # The hops can't fall through a platform, so on the main floor they're only where no
        # platform the fighter could come down on is above it: past the side platforms, and
        # for the full hop, which gets above the top platform, past that too.
        sides = [(-57.6, -20.0), (20.0, 57.6)]
        for line, platforms in ((SH, sides), (FH, sides + [(-18.8, 18.8)])):
            low = [(a[0], b[0]) for a, b in segments(draw, line) if a[1] == 0]
            self.assertTrue(low)
            for x0, x1 in low:
                for p0, p1 in platforms:
                    self.assertFalse(x0 < single(p1) and x1 > single(p0), (line, x0, x1, p0, p1))
        # The dash only on its own platform, cut at its ends: no end ticks there.
        self.assertEqual(sorted(segments(draw, DASH)), [((single(-57.6), single(27.2)), (-40, single(27.2))),
                                                        ((-40, single(27.2)), (-20, single(27.2)))])
        self.assertEqual(segments(draw, DASH, ticks=True), [])

    def test_the_drop_shows_only_from_a_platform(self):
        m = self.m
        m.fighter(0, FOX, 0, TOP)  # The top platform: the side ones and the main floor are below.
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, 0, TOP)
        self.assertTrue(segments(draw, DROP))
        m.fighter(0, FOX, 0, 0)  # The main floor isn't a platform.
        self.assertEqual(segments(m.draws()[0], DROP), [])

    def test_the_drop_isn_t_caught_by_the_platform_it_leaves(self):
        m = self.m
        m.fighter(0, FOX, 0, TOP)
        floors, ceiling = (m.draws(), m.plan())[1]
        self.assertEqual((ceiling[DASH], ceiling[DROP]), (0, 0))
        mine = [f for f in floors if f[0] == 0]
        self.assertEqual(len(mine), 1)
        self.assertGreater(mine[0][3][DASH], 0)
        self.assertEqual(mine[0][3][DROP], 0)

    def test_the_plan_is_the_mirror_s_for_every_character(self):
        m = self.m
        mirror = Mirror(STAGE, m.pass_vy)
        for kind in range(27):
            for x, y in ((-10, 0), (-40, 27.2), (5, TOP)):
                with self.subTest(kind=kind, x=x, y=y):
                    m.fighter(0, kind, x, y)
                    draws = m.draws()
                    line = m.ground(x, y)
                    anchor = dict(x=single(x), y=single(y), line=line, dir=0, eaten=0.0)
                    want = mirror.plan(kind, m.rows[kind]["attrs"], anchor)
                    floors, ceiling = m.plan()
                    self.assertEqual(ceiling, want["ceiling"])
                    self.assertEqual(len(floors), len(want["floors"]))
                    for got, f in zip(floors, want["floors"]):
                        self.assertEqual(got[:4], (f["h"], f["chain"], f["lo"], f["hi"]))
                        self.assertEqual(got[4], (f["x0"], f["y0"], f["x1"], f["y1"]))
                    self.assertEqual(len(draws), 1)
                    self.assertDrawn(draws[0], kind, x, y)

    def test_connected_floor_lines_share_a_chain_and_walls_and_switched_off_lines_aren_t_floors(self):
        m = self.m
        stage = list(STAGE) + [
            (70, -10, 90, -10, FLOOR, -1, 8),  # 7, 8, 9: a floor in three lines, the last sloped.
            (90, -10, 100, -10, FLOOR, 7, 9),
            (100, -10, 130, 5, FLOOR, 8, -1),
            (-90, -10, -70, -10, FLOOR | DISABLED, -1, -1),
            (-90, -20, -70, -20, FLOOR | OFF, -1, -1),
            (-90, -30, -90, -30, FLOOR, -1, -1),  # No length.
        ]
        m.lines(stage)
        m.fighter(0, FOX, 95, -10)
        draws = m.draws()
        floors, _ = m.plan()
        self.assertEqual([f[1] for f in floors], [0, 0, 4, 5, 6, 7, 7, 7])
        self.assertEqual([f[0] for f in floors][-3:], [0, 0, 0])
        self.assertDrawn(draws[0], FOX, 95, -10)
        # The dash runs up the slope.
        dash = single(header_table()[FOX][1][0])
        tick = [t for t in segments(draws[0], DASH, ticks=True) if t[0][0] > 95][0]
        self.assertAlmostEqual(tick[0][0], single(95 + dash), places=4)
        self.assertAlmostEqual(tick[0][1], -10 + (95 + dash - 100) / 2, places=3)
        self.assertGreater(m.fn("TestEnabledRequests"), 0)

    def test_a_stage_s_first_32_floor_lines_are_used(self):
        m = self.m
        stage = [(-100 + 5 * i, -40, -97 + 5 * i, -40, FLOOR, -1, -1) for i in range(36)]
        stage[0] = (-200, 0, 200, 0, FLOOR, -1, -1)
        m.lines(stage)
        m.fighter(0, FOX, 0, 0)
        draws = m.draws()
        self.assertEqual(len(m.plan()[0]), 32)
        self.assertDrawn(draws[0], FOX, 0, 0)

    def test_a_stood_line_the_stage_no_longer_has_draws_the_hops_on_floors_at_its_height(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, ground=99)
        draws = m.draws()
        self.assertDrawn(draws[0], FOX, 10, 0, line=99)
        self.assertEqual(segments(draws[0], DASH), [])  # No floor of its own.

    # Where the lines are and when they show.

    def test_off_draws_nothing(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.fn("TestSet", 0, 0)
        self.assertEqual(m.draws(), [])
        self.assertEqual(m.anchor(0)[2], 0)

    def test_in_the_air_nothing_moves(self):
        m = self.m
        m.fighter(0, FOX, -30, 0)
        first = m.draws()
        self.assertEqual((m.anchor(0), m.line(0)), ((-30, 0, 1), 0))
        for x, y in ((-35, 10), (-40, 30), (-10, 60), (30, 5), (-100, -20)):
            with self.subTest(x=x, y=y):
                m.fighter(0, FOX, x, y, air=True, state=JUMPF)
                self.assertEqual(m.draws(), first)
        self.assertEqual((m.anchor(0), m.line(0)), ((-30, 0, 1), 0))
        # Landing on a platform puts them there.
        m.fighter(0, FOX, 40, 27.2)
        self.assertDrawn(m.draws()[0], FOX, 40, 27.2)
        self.assertEqual(m.line(0), RIGHT_PLATFORM)

    def test_starting_in_the_air_waits_for_the_ground(self):
        m = self.m
        m.fighter(0, FOX, -60, 30, air=True, state=JUMPF)
        self.assertEqual(m.draws(), [])
        self.assertEqual(m.anchor(0)[2], 0)
        m.fighter(0, FOX, -60, 0)
        self.assertDrawn(m.draws()[0], FOX, -60, 0)

    def test_knockback_and_teching_hide_them_until_the_ground(self):
        m = self.m
        for state, air in ((DAMAGEHI1, True), (DAMAGEFLYROLL, True), (DAMAGEFALL, True), (DAMAGESCREW, False),
                           (DAMAGESCREWAIR, True), (PASSIVE, False), (PASSIVECEIL, True), (200, False)):
            with self.subTest(state=state):
                m.fighter(0, FOX, 10, 0)
                m.draws()
                m.fighter(0, FOX, 15, 0 if not air else 20, air=air, state=state)
                self.assertEqual(m.draws(), [])
                self.assertEqual(m.anchor(0)[2], 0)
                # Out of it in the air: still hidden.
                m.fighter(0, FOX, 20, 25, air=True, state=FALL)
                self.assertEqual(m.draws(), [])
                m.fighter(0, FOX, -20, 0)
                self.assertDrawn(m.draws()[0], FOX, -20, 0)
        # The states around them don't hide them.
        for state in (DAMAGEFALL - 1, DAMAGEFALL + 1, DAMAGEHI1 - 1, DAMAGEFLYROLL + 1, DAMAGESCREW - 1,
                      DAMAGESCREWAIR + 1, PASSIVE - 1, PASSIVECEIL + 1):
            m.fighter(0, FOX, 10, 0, state=state)
            self.assertEqual(len(m.draws()), 1)

    def test_dead_asleep_or_reviving_fighters_have_none_and_start_over_after(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        for state, dead in ((WAIT, True), (0, False), (11, False), (12, False), (m.info(REBIRTHWAIT), False)):
            with self.subTest(state=state, dead=dead):
                m.fighter(0, FOX, 0, 80, air=True, state=state, dead=dead)
                self.assertEqual(m.draws(), [])
                self.assertEqual(m.anchor(0)[2], 0)
        m.fighter(0, FOX, 5, 60, air=True, state=FALL)
        self.assertEqual(m.draws(), [])
        m.fighter(0, FOX, 5, TOP)
        self.assertDrawn(m.draws()[0], FOX, 5, TOP)

    def test_a_savestate_load_places_them_again(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, FOX, 25, 15, air=True, state=JUMPF)
        self.assertDrawn(m.draws()[0], FOX, 10, 0)
        m.fn("TestSet", 1, 7)  # A restore, in the air: they wait for the ground.
        self.assertEqual(m.draws(), [])
        m.fighter(0, FOX, 25, 0)
        self.assertDrawn(m.draws()[0], FOX, 25, 0)

    def test_another_fighter_in_the_slot_starts_over(self):
        m = self.m
        m.fighter(0, FOX, 10, 0)
        m.draws()
        m.fighter(0, PEACH, 30, 27.2, which=1)
        self.assertDrawn(m.draws()[0], PEACH, 30, 27.2)

    def test_kinds_outside_the_table_have_none(self):
        m = self.m
        for kind in (27, 28, 32, -1):
            with self.subTest(kind=kind):
                m.fighter(0, kind, 0, 0)
                self.assertEqual(m.draws(), [])

    def test_each_port_s_main_fighter_gets_its_own_batch(self):
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG) | 1 << m.info(FLAG_YOU))
        m.fighter(0, FOX, -20, 0)
        m.fighter(2, POPO, 10, 0, cpu=True)
        m.fighter(5, GANONDORF, 30, 27.2, cpu=True)
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 3)
        self.assertDrawn(draws[0], FOX, -20, 0)
        self.assertDrawn(draws[1], POPO, 10, 0)
        self.assertDrawn(draws[2], GANONDORF, 30, 27.2)
        self.assertEqual(m.fn("TestSubRequests"), 0)  # Never Nana's.
        self.assertEqual(m.fn("TestSlotRequests"), 0)  # Both On: everyone, no need to ask who's human.
        m.fn("TestNoUserdata", 2)
        self.assertEqual(len(m.draws()), 2)

    def test_only_render_pass_two_draws(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, cpu=True)
        for render_pass in (0, 1, 3):
            self.assertEqual(m.draws(render_pass), [])
        self.assertEqual(len(m.draws(2)), 1)

    def test_drawing_again_in_the_same_frame_or_paused_changes_nothing(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, state=DASH_STATE)
        m.draws()
        m.fighter(0, FOX, 16, 0, state=DASH_STATE)
        first = m.draws()
        self.assertEqual(m.draws(), first)
        self.assertEqual(m.held(0), (6, 1, 0, 1))

    def test_turning_them_off_forgets_where_they_were(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 30, 40, air=True, state=JUMPF, cpu=True)
        m.fn("TestSet", 0, 0)
        self.assertEqual(m.draws(), [])
        m.fn("TestSet", 0, 1 << m.info(FLAG))
        self.assertEqual(m.draws(), [])  # In the air: they wait for the ground.
        m.fighter(0, FOX, 30, 27.2, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 30, 27.2)

    def test_opponents_draws_every_fighter_but_human_players(self):
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG))
        m.fighter(0, FOX, -20, 0)
        m.fighter(1, PEACH, 20, 0, cpu=True)
        m.fighter(3, FALCON, 40, 27.2, cpu=True)
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 2)
        self.assertDrawn(draws[0], PEACH, 20, 0)
        self.assertDrawn(draws[1], FALCON, 40, 27.2)
        self.assertEqual(m.anchor(0)[2], 0)  # The human's are never placed.
        self.assertEqual(m.fn("TestSlotRequests"), 3)  # Asked only for the ports with a fighter.

    def test_you_draws_only_human_players(self):
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU))
        m.fighter(0, FOX, -20, 0)
        m.fighter(1, PEACH, 20, 0, cpu=True)
        m.fighter(3, FALCON, 40, 27.2)
        m.fn("TestSet", 4, 0)
        draws = m.draws()
        self.assertEqual(len(draws), 2)
        self.assertDrawn(draws[0], FOX, -20, 0)
        self.assertDrawn(draws[1], FALCON, 40, 27.2)
        self.assertEqual(m.anchor(1)[2], 0)
        self.assertEqual(m.fn("TestSlotRequests"), 3)
        # Both On: everyone.
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU) | 1 << m.info(FLAG))
        self.assertEqual(len(m.draws()), 3)

    def test_switching_from_you_to_opponents_drops_the_human_s_and_places_the_cpu_s_on_the_ground(self):
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU) | 1 << m.info(FLAG))
        m.fighter(0, FOX, 10, 0)
        m.fighter(1, PEACH, -10, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 30, 40, air=True, state=JUMPF)
        m.fighter(1, PEACH, -30, 40, air=True, state=JUMPF, cpu=True)
        m.fn("TestSet", 0, 1 << m.info(FLAG_YOU))
        draws = m.draws()
        self.assertEqual(len(draws), 1)
        self.assertDrawn(draws[0], FOX, 10, 0)  # Still where Fox jumped from.
        self.assertEqual(m.anchor(1)[2], 0)
        m.fn("TestSet", 0, 1 << m.info(FLAG))
        self.assertEqual(m.draws(), [])  # Peach is in the air: hers wait for the ground.
        self.assertEqual(m.anchor(0)[2], 0)

    def test_a_new_scene_forgets_where_they_were(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, cpu=True)
        m.draws()
        m.fn("TestSceneChange")
        self.assertEqual(m.anchor(0)[2], 0)
        self.assertEqual(m.info(LIVE), 0)
        self.assertEqual(m.draws(), [])

    # Holding them through landing lag and dashes.

    def test_a_wavedash_slides_across_the_lines_until_it_s_actionable(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 0, 0, state=KNEEBEND, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0)
        for x, frame in ((4, 1), (9, 4), (12.5, 9)):
            with self.subTest(x=x):
                m.fighter(0, FOX, x, 0, state=LANDINGFALLSPECIAL, frame=frame, cpu=True)
                self.assertDrawn(m.draws()[0], FOX, 0, 0, line=0)  # Whole, not eaten.
        m.fighter(0, FOX, 13, 0, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 13, 0)

    def test_landing_lag_holds_them_until_the_landing_can_act(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 10, 20, air=True, state=JUMPF, cpu=True)
        m.draws()
        m.fighter(0, FOX, 20, 0, state=LANDING, frame=3, interruptible=True, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0, line=0)
        m.fighter(0, FOX, 21, 0, state=LANDING, frame=4, interruptible=True, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 21, 0)
        m.fighter(0, FOX, 21, 20, air=True, state=FALL, cpu=True)
        m.draws()
        m.fighter(0, FOX, 25, 0, state=LANDINGFALLSPECIAL, frame=20, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 21, 0)
        for state in (LANDINGAIRN, LANDINGAIRLW):
            with self.subTest(state=state):
                m.fighter(0, FOX, 30, 0, state=state, frame=50, interruptible=True, cpu=True)
                self.assertDrawn(m.draws()[0], FOX, 21, 0)

    def test_a_waveland_keeps_them_on_the_floor_it_left_until_it_s_actionable(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 25, 30, air=True, state=JUMPF, cpu=True)
        m.draws()
        m.fighter(0, FOX, 30, 27.2, state=LANDINGFALLSPECIAL, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 10, 0)
        self.assertEqual(m.line(0), 1)
        m.fighter(0, FOX, 33, 27.2, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 33, 27.2)
        self.assertEqual(m.line(0), RIGHT_PLATFORM)

    def test_mr_game_and_watch_s_own_aerial_landings_are_landing_lag(self):
        m = self.m
        for kind, holds in ((GAW, True), (FOX, False)):
            for state in (350, 351, 352):
                with self.subTest(kind=kind, state=state):
                    m.fighter(0, kind, 0, 0, cpu=True)
                    m.draws()
                    m.fighter(0, kind, 8, 0, state=state, cpu=True)
                    self.assertDrawn(m.draws()[0], kind, 0 if holds else 8, 0, line=0 if holds else 1)

    def test_starting_in_landing_lag_places_them_at_its_feet(self):
        m = self.m
        m.fighter(0, FOX, 15, 0, state=LANDINGFALLSPECIAL, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 15, 0)
        m.fighter(0, FOX, 18, 0, state=LANDINGFALLSPECIAL, frame=3, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 15, 0)

    def test_a_dash_holds_its_line_where_it_started_and_its_hops_and_wavedash_follow(self):
        m = self.m
        m.lines(FLAT)
        dash = single(header_table()[FOX][1][0])
        initial = m.rows[FOX]["attrs"]["dash_initial_velocity"]
        m.fighter(0, FOX, 0, 0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 0, 0, state=DASH_STATE, speed=initial, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0, held=1, speed=initial, dash=0)
        self.assertEqual((m.held(0), m.dash(0)), ((0, 1, 0, 1), (1, 0)))
        for x, v in ((8, 2.1), (30, 2.2)):
            with self.subTest(x=x):
                m.fighter(0, FOX, x, 0, state=DASH_STATE, speed=v, cpu=True)
                draw = m.draws()[0]
                self.assertDrawn(draw, FOX, x, 0, held=1, eaten=x, speed=v, dash=0)
                self.assertEqual((m.anchor(0), m.held(0), m.dash(0), m.speed(0)),
                                 ((x, 0, 1), (x, 1, 0, 1), (1, 0), single(v)))
                # The dash line: its back half whole from where the dash started, its front from
                # Fox to its end, and gone once Fox is past it.
                front = [((x, 0), (dash, 0))] if x < dash else []
                self.assertEqual(sorted(segments(draw, DASH)), [((single(-dash), 0), (0, 0))] + front)
                # The hops and the wavedash out of the dash now, ahead of Fox: each one piece from
                # its back end to its front, with both ticks, wherever the dash has got to.
                floors, ceiling = m.plan()
                lo, hi = floors[0][2], floors[0][3]
                for line in (SH, FH, WD):
                    s, e = single(x + lo[line]), single(x + hi[line])
                    self.assertEqual(segments(draw, line), [((s, 0), (e, 0))])
                    self.assertEqual(sorted(segments(draw, line, ticks=True)), [((s, 0), (s, -1.5)), ((e, 0), (e, 3))])
                self.assertEqual((hi[DJ], hi[DROP], ceiling[DJ]), (0, 0, 0))  # (Its gray is the full hop.)
                self.assertGreater(ceiling[FH], ceiling[SH])
                self.assertGreater(hi[FH], hi[SH])
                self.assertGreater(hi[SH], hi[WD])

    def test_a_dash_s_line_is_drawn_over_its_other_lines(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, 0, 0, state=DASH_STATE, cpu=True)
        m.draws()
        m.fighter(0, FOX, 6, 0, state=DASH_STATE, speed=2.1, cpu=True)
        vertices = m.draws()[0][4]
        pairs = [(vertices[i], vertices[i + 1]) for i in range(0, len(vertices), 2)]
        lines = [a[3] for a, b in pairs if a[1] == b[1]]  # On the flat floor: the lines, not the ticks.
        first = lines.index(color(DASH))
        self.assertGreater(first, 0)
        self.assertEqual(set(lines[first:]), {color(DASH)})
        # Then every tick.
        self.assertEqual(len(lines), pairs.index(next(p for p in pairs if p[0][1] != p[1][1])))

    def test_a_dash_left_draws_to_the_left_and_eats_its_left_half(self):
        m = self.m
        m.lines(FLAT)
        dash = single(header_table()[FOX][1][0])
        m.fighter(0, FOX, 10, 0, state=DASH_STATE, facing=-1, speed=-2.0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 4, 0, state=DASH_STATE, facing=-1, speed=-2.2, cpu=True)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, 4, 0, held=-1, eaten=6, speed=2.2, dash=10)
        self.assertEqual((m.held(0), m.speed(0)), ((6, -1, 0, 1), single(2.2)))
        floors, _ = m.plan()
        for line in (SH, FH, WD):
            lo, hi = floors[0][2][line], floors[0][3][line]
            self.assertEqual(segments(draw, line), [((single(4 - hi), 0), (single(4 - lo), 0))])
        self.assertEqual(sorted(segments(draw, DASH)), [((single(10 - dash), 0), (4, 0)),
                                                        ((10, 0), (single(10 + dash), 0))])

    def test_a_dash_back_is_a_new_dash(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE, cpu=True)
        m.draws()
        m.fighter(0, FOX, 10, 0, state=DASH_STATE, speed=2.0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 10, 0, state=DASH_STATE, facing=-1, speed=1.0, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 10, 0, held=-1, speed=-1.0, dash=10)
        self.assertEqual(m.speed(0), -1.0)  # Still sliding the old way.
        m.fighter(0, FOX, 6, 0, state=DASH_STATE, facing=-1, speed=-2.0, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 6, 0, held=-1, eaten=4, speed=2.0, dash=10)
        m.fighter(0, FOX, 5, 0, state=TURN, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 5, 0)
        m.fighter(0, FOX, 5, 0, state=DASH_STATE, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 5, 0, held=1, dash=5)

    def test_a_jump_out_of_a_dash_keeps_its_lines_where_it_pressed_jump(self):
        m = self.m
        m.fighter(0, FOX, 0, 0, state=DASH_STATE, speed=2.0, cpu=True)
        m.draws()
        m.fighter(0, FOX, 2, 0, state=DASH_STATE, speed=2.1, cpu=True)
        m.draws()
        m.fighter(0, FOX, 5, 0, state=KNEEBEND, speed=1.9, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 2, 0, held=1, eaten=5, speed=2.1, dash=0)
        m.fighter(0, FOX, 25, 30, air=True, state=JUMPF, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 2, 0, held=1, eaten=5, speed=2.1, dash=0)
        self.assertEqual(m.held(0), (5, 1, 0, 0))
        m.fighter(0, FOX, 35, 27.2, state=LANDING, interruptible=True, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 2, 0, held=1, eaten=5, speed=2.1, dash=0)
        m.fighter(0, FOX, 36, 27.2, state=DASH_STATE, cpu=True)  # A new dash, on the platform.
        self.assertDrawn(m.draws()[0], FOX, 36, 27.2, held=1, dash=36)
        m.fighter(0, FOX, 40, 27.2, cpu=True)  # Stopped: whole standing lines again.
        self.assertDrawn(m.draws()[0], FOX, 40, 27.2)
        self.assertEqual((m.held(0), m.dash(0)), ((0, 0, 0, 0), (0, 40)))

    def test_the_dash_plan_is_the_mirror_s_for_every_character(self):
        m = self.m
        mirror = Mirror(STAGE, m.pass_vy, m.common)
        serial = 0
        for kind in range(27):
            top = m.rows[kind]["attrs"]["dash_max_velocity"]
            # Forward at the dash's top speed, left, and still sliding back at its start.
            for x, y, v, facing in ((-10, 0, top, 1), (-40, 27.2, -0.8 * top, -1), (5, TOP, -0.4, 1)):
                with self.subTest(kind=kind, x=x, y=y):
                    serial += 1
                    m.fn("TestSet", 1, serial)  # A new dash each time.
                    m.fighter(0, kind, x, y, state=DASH_STATE, speed=v, facing=facing)
                    draws = m.draws()
                    speed = single(facing * single(v))
                    anchor = dict(x=single(x), y=single(y), line=m.ground(x, y), dir=facing, eaten=0.0, dash=True,
                                  dash_x=single(x), speed=speed)
                    want = mirror.plan(kind, m.rows[kind]["attrs"], anchor)
                    floors, ceiling = m.plan()
                    self.assertEqual(ceiling, want["ceiling"])
                    self.assertEqual(len(floors), len(want["floors"]))
                    for got, f in zip(floors, want["floors"]):
                        self.assertEqual(got[:4], (f["h"], f["chain"], f["lo"], f["hi"]))
                    self.assertEqual(len(draws), 1)
                    self.assertDrawn(draws[0], kind, x, y, held=facing, speed=speed, dash=x)

    def test_a_dash_s_hops_land_within_a_frame_of_the_full_model_on_every_dash_frame(self):
        """The lines on each dash frame are a jump pressed on the next: the script's full
        per-frame model of that jump (the dash, jumpsquat and the hop with the ECB posed every
        frame, holding forward) lands within one frame's drift of each hop line's front end."""
        import threat_ranges as tr
        m = self.m
        table = Mirror(STAGE, m.pass_vy).table
        with open(ISO, "rb") as iso:
            import fighter_move_data as fmd
            co = fmd.archive(fmd.read_file(iso, "PlCo.dat"))
            for kind, prefix in enumerate(tr.jt.CAST):
                if prefix is None:
                    continue
                ft = tr.Fighter(iso, prefix, kind, co)
                frames = tr.dash_frames(ft)
                xs, vs = tr.dash(ft, m.common, frames)
                for n in range(2, frames + 2):
                    for full in (False, True):
                        with self.subTest(kind=kind, frame=n, full=full):
                            (reach,), _ = tr.hop_reach(ft.a, table[kind], m.common, vs[n - 1], [0.0], full)
                            x, vx = tr.takeoff(ft, m.common, n)
                            land = tr.jump(ft, m.common, x, vx, full, 1)[0]
                            self.assertLessEqual(abs(xs[n - 1] + reach[1] - land), 1.5)

    # A run's lines.

    def test_a_run_switches_to_its_lines_and_follows_the_fighter(self):
        m = self.m
        speed = self.m.rows[FOX]["attrs"]["dash_max_velocity"]
        m.fighter(0, FOX, -60, 0, state=DASH_STATE, cpu=True)
        m.draws()
        m.fighter(0, FOX, -39, 0, state=DASH_STATE, speed=2.0, cpu=True)
        m.draws()
        for state, x, v in ((RUN, -30, 2.1), (RUNDIRECT, -25, speed), (RUN, -20, speed), (RUNBRAKE, -15, 1.4)):
            with self.subTest(state=state, x=x):
                m.fighter(0, FOX, x, 0, state=state, speed=v, cpu=True)
                self.assertDrawn(m.draws()[0], FOX, x, 0, held=1, speed=v)
                self.assertEqual(m.anchor(0), (x, 0, 1))
                self.assertEqual(m.held(0), (0, 1, 1, 0))
                self.assertEqual(m.speed(0), single(v))
        m.fighter(0, FOX, -10, 0, cpu=True)  # Stopped: whole standing lines where it stands.
        self.assertDrawn(m.draws()[0], FOX, -10, 0)
        self.assertEqual(m.held(0), (0, 0, 0, 0))

    def test_a_run_shows_its_short_hop_and_wavedash_ahead_with_start_ticks(self):
        m = self.m
        m.lines(FLAT)
        speed = self.m.rows[FOX]["attrs"]["dash_max_velocity"]
        m.fighter(0, FOX, 0, 0, state=RUN, speed=speed, cpu=True)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, 0, 0, held=1, speed=speed)
        floors, ceiling = m.plan()
        lo, hi = floors[0][2], floors[0][3]
        for line in (DASH, FH, DROP, DJ):  # (The run's double jump is commented out.)
            self.assertEqual(segments(draw, line), [])
        self.assertEqual((hi[DASH], hi[FH], hi[DROP], hi[DJ]), (0, 0, 0, 0))
        self.assertEqual((ceiling[DASH], ceiling[FH], ceiling[DROP], ceiling[DJ], ceiling[WD]), (0, 0, 0, 0, 0))
        for line in (SH, WD):
            with self.subTest(line=line):
                # One piece, from the back end to the front, ahead of the fighter only.
                self.assertEqual(segments(draw, line), [((lo[line], 0), (hi[line], 0))])
                self.assertEqual(sorted(segments(draw, line, ticks=True)),
                                 [((lo[line], 0), (lo[line], -1.5)), ((hi[line], 0), (hi[line], 3))])
        # The back wavedash lands behind where Fox pressed jump.
        self.assertLess(lo[WD], 0)
        self.assertGreater(hi[SH], hi[WD])
        # The longest is drawn first.
        firsts = list(dict.fromkeys(v[3] for v in draw[4]))
        self.assertEqual(firsts[:2], [color(SH), color(WD)])

    def test_a_run_left_draws_to_the_left(self):
        m = self.m
        m.lines(FLAT)
        m.fighter(0, FOX, 20, 0, state=RUN, facing=-1, speed=-2.0, cpu=True)
        draw = m.draws()[0]
        self.assertDrawn(draw, FOX, 20, 0, held=-1, speed=2.0)
        self.assertEqual(m.held(0), (0, -1, 1, 0))
        self.assertEqual(m.speed(0), 2.0)
        floors, _ = m.plan()
        for line in (SH, WD):
            lo, hi = floors[0][2][line], floors[0][3][line]
            self.assertEqual(segments(draw, line), [((single(20 - hi), 0), (single(20 - lo), 0))])

    def test_runbrake_and_turnrun_go_the_way_the_speed_does(self):
        m = self.m
        m.lines(FLAT)
        # TurnRun faces the new way while it's still sliding the old way.
        m.fighter(0, FOX, 0, 0, state=TURNRUN, facing=-1, speed=1.2, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0, held=1, speed=1.2)
        m.fighter(0, FOX, 1, 0, state=TURNRUN, facing=-1, speed=-0.4, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 1, 0, held=-1, speed=0.4)
        # Stopped, the way it faces.
        m.fighter(0, FOX, 1, 0, state=RUNBRAKE, facing=-1, speed=0.0, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 1, 0, held=-1, speed=0.0)
        self.assertEqual(m.held(0), (0, -1, 1, 0))

    def test_a_jump_or_wavedash_out_of_a_run_keeps_them_where_it_pressed_jump(self):
        m = self.m
        m.fighter(0, FOX, -30, 0, state=RUN, speed=2.2, cpu=True)
        m.draws()
        m.fighter(0, FOX, -28, 0, state=KNEEBEND, speed=1.9, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, -30, 0, held=1, speed=2.2)
        # A wavedash: through the air dodge and the landing's slide.
        m.fighter(0, FOX, -24, 1, air=True, state=236, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, -30, 0, line=0, held=1, speed=2.2)
        m.fighter(0, FOX, -20, 0, state=LANDINGFALLSPECIAL, frame=3, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, -30, 0, line=0, held=1, speed=2.2)
        m.fighter(0, FOX, -10, 0, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, -10, 0)
        # A jump, landing on a platform.
        m.fighter(0, FOX, 0, 0, state=RUN, speed=2.2, cpu=True)
        m.draws()
        m.fighter(0, FOX, 2, 0, state=KNEEBEND, speed=1.9, cpu=True)
        m.draws()
        m.fighter(0, FOX, 20, 30, air=True, state=JUMPF, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0, held=1, speed=2.2)
        m.fighter(0, FOX, 30, 27.2, state=LANDING, frame=1, interruptible=True, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 0, 0, held=1, speed=2.2)
        m.fighter(0, FOX, 31, 27.2, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 31, 27.2)

    def test_starting_in_a_run_follows_from_there(self):
        m = self.m
        m.fighter(0, FOX, 10, 0, state=RUN, speed=2.2, cpu=True)
        self.assertDrawn(m.draws()[0], FOX, 10, 0, held=1, speed=2.2)

    def test_no_run_draws_a_double_jump_line(self):
        """The run's double jump is commented out, for everyone. The table still gives the six
        special double jumps no length, for if it comes back."""
        m = self.m
        m.lines(FLAT)
        for kind in range(27):
            with self.subTest(kind=kind):
                m.fighter(0, kind, 0, 0, state=RUN, speed=1.2, cpu=True)
                draw = m.draws()[0]
                self.assertEqual(header_table()[kind][1][7] == 0, kind in SPECIAL_DOUBLE_JUMPS)
                self.assertEqual(segments(draw, DJ), [])
                self.assertTrue(segments(draw, SH))

    def test_the_run_plan_is_the_mirror_s_for_every_character(self):
        m = self.m
        mirror = Mirror(STAGE, m.pass_vy, m.common)
        for kind in range(27):
            top = m.rows[kind]["attrs"]["dash_max_velocity"]
            for x, y, v in ((-10, 0, top), (-40, 27.2, -0.9 * top), (5, TOP, 0.5)):
                with self.subTest(kind=kind, x=x, y=y):
                    m.fighter(0, kind, x, y, state=RUN, speed=v, facing=-1 if v < 0 else 1)
                    draws = m.draws()
                    anchor = dict(x=single(x), y=single(y), line=m.ground(x, y), dir=-1 if v < 0 else 1, eaten=0.0,
                                  run=True, speed=single(abs(v)))
                    want = mirror.plan(kind, m.rows[kind]["attrs"], anchor)
                    floors, ceiling = m.plan()
                    self.assertEqual(ceiling, want["ceiling"])
                    self.assertEqual(len(floors), len(want["floors"]))
                    for got, f in zip(floors, want["floors"]):
                        self.assertEqual(got[:4], (f["h"], f["chain"], f["lo"], f["hi"]))
                    self.assertEqual(len(draws), 1)
                    self.assertDrawn(draws[0], kind, x, y, held=anchor["dir"], speed=abs(v))

    def test_the_run_flights_are_the_script_s_bit_for_bit(self):
        import threat_ranges as tr
        m = self.m
        table = Mirror(STAGE, m.pass_vy).table
        for kind in range(27):
            m.fighter(0, kind, 0, 0)
            a, row, c = m.rows[kind]["attrs"], table[kind], m.common
            # A dash's speed can be negative: still sliding back as it starts.
            for v in (a["dash_max_velocity"], a["walk_max_vel"], 0.3, 0.0, -0.6):
                v = single(v)
                with self.subTest(kind=kind, v=v):
                    for full, stick, fast, what in ((full, *flight) for full in (False, True) for flight in
                                                    ((1.0, False, RUN_SH), (-1.0, True, RUN_SH_FAST),
                                                     (-1.0, False, RUN_SH_FLOAT))):
                        l = tr.run_launch(a, row, c, v, stick, full, fast)
                        hop = RUN_FULL if full else 0
                        if what == RUN_SH:
                            self.assertEqual((m.run(0, hop + RUN_TAKEOFF_X, v), m.run(0, hop + RUN_TAKEOFF_VX, v)),
                                             (l["x"], l["vx"]))
                        if what == RUN_SH_FAST:
                            self.assertEqual(m.run(0, hop + RUN_TAKEOFF_BACK_VX, v), l["vx"])
                        for h in (0.0, 27.2, -27.2, -TOP, 3.5):
                            land, apex = tr.fly_launch(a, row, l, [single(h)])
                            self.assertEqual(m.run(0, hop + what, v, h), land[0])
                            if what == RUN_SH:
                                self.assertEqual(m.run(0, hop + RUN_SH_APEX, v, h), apex)
                    self.assertEqual((m.run(0, RUN_WD, v), m.run(0, RUN_WD_BACK, v)),
                                     (tr.wavedash(a, c, v, 1.0), tr.wavedash(a, c, v, -1.0)))
                    if row["dj_frames"] == 0:
                        continue
                    for h in (0.0, 27.2, TOP, -27.2):
                        far, top = tr.double_jump(a, row, c, v, False, [single(h)])
                        near, _ = tr.double_jump(a, row, c, v, True, [single(h)])
                        self.assertEqual((m.run(0, RUN_DJ, v, h), m.run(0, RUN_DJ_BACK, v, h),
                                          m.run(0, RUN_DJ_TOP, v, h)), (far[0], near[0], top))

    def test_the_run_short_hop_lands_within_a_frame_of_the_full_model(self):
        """As the standing hops: the run's short hop forward with the table's ECB bottoms lands
        within one frame's drift of the script's per-frame model."""
        import threat_ranges as tr
        m = self.m
        table = Mirror(STAGE, m.pass_vy).table
        with open(ISO, "rb") as iso:
            import fighter_move_data as fmd
            co = fmd.archive(fmd.read_file(iso, "PlCo.dat"))
            for kind, prefix in enumerate(tr.jt.CAST):
                if prefix is None:
                    continue
                ft = tr.Fighter(iso, prefix, kind, co)
                for v in (ft.a["dash_max_velocity"], ft.a["walk_max_vel"], 0.5):
                    with self.subTest(kind=kind, v=v):
                        l = tr.run_launch(ft.a, table[kind], m.common, single(v), 1.0, False, False)
                        land = tr.fly_launch(ft.a, table[kind], l, [0.0])[0][0]
                        self.assertLessEqual(abs(land - tr.jump(ft, m.common, l["x"], l["vx"], False, 1)[0]), 1.5)

    def test_a_run_s_lines_fit_in_a_frame(self):
        """Every fighter running at once on the Battlefield-like stage: the GX pass, planning and
        drawing all six, each its outline and then its lines, finishes within 1.5 million instructions (a frame is about 8 million
        cycles; each runner is about 27,000 to 34,000, a dash 46,000 to 63,000 and standing 40,000 to 51,000).
        It was the costliest by far, 120,000 to 200,000 a runner, while it searched the run's double jump."""
        m = self.m
        m.fn("TestSet", 0, 1 << m.info(FLAG) | 1 << m.info(FLAG_YOU))
        for ply, (kind, x) in enumerate(((MARIO, -50), (MARIO, -30), (FALCON, -10), (MARTH, 10), (FOX, 30),
                                         (GANONDORF, 50))):
            m.fighter(ply, kind, x, 0, state=RUN, speed=m.rows[kind]["attrs"]["dash_max_velocity"], cpu=True)
        m.fifo = []
        m.call(m.symbols["TestStageGX"], 2, count=1500000)
        self.assertEqual(m.fn("TestBegins"), 12)


if __name__ == "__main__":
    unittest.main()
