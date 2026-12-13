"""Run the production Grabs-ercise event against tests/grabercise_probe.c.

The probe's engine follows the decomp's Wait, Walk, Turn, Dash, Run, TurnRun,
Guard and roll rules (see src/grabercise.c), so these check that the CPU's
inputs walk, run, dash and roll at full speed the way the game would take
them, and turn back before the end of their floor. None of this is Dolphin.
"""
import math
import re
from pathlib import Path
import struct
import subprocess
import unittest
import test_settings as fixtures
from test_lowlaser import load_probe
from peak_dashes import DOTS, FULL_HOP, HOPS, JUMP_DOTS, SHORT_HOP, dashes, vertices as dash_vertices
from test_techchase import plco_common, iso_file, dat_roots
from unicorn import ppc_const as reg

ROOT = Path(__file__).resolve().parents[1]
BATTLEFIELD, FINAL_DESTINATION = 0, 1
FOX, MARTH, GAME_AND_WATCH, LUIGI = range(4)
STAND, WALK, RUN, DASH, DASH_FULL, DASH_HALF, ROLL = range(7)
# Battlefield's lines in the probe: the ground's halves, a wall, then the
# left, right and top platforms.
MAIN_LEFT, MAIN_RIGHT, WALL, LEFT_PLATFORM, RIGHT_PLATFORM, TOP_PLATFORM = range(6)
GROUND = (MAIN_LEFT, MAIN_RIGHT)
FLOORS = {
    MAIN_LEFT: (-68.4, 68.4, 0), MAIN_RIGHT: (-68.4, 68.4, 0),
    LEFT_PLATFORM: (-57.6, -20, 27.2), RIGHT_PLATFORM: (20, 57.6, 27.2), TOP_PLATFORM: (-18.8, 18.8, 54.4),
}
FD_EDGE = 85.6
EDGE = 68.4  # Battlefield's ground ends, in the probe.
JUGGLE_OFF_STAGE = 40  # How far past them, or below the ground, Hit mode's juggle goes before the CPU comes back.
INSET, FROM_YOU, FROM_LAST = 8, 30, 25
NEAR_END = 4  # A moving CPU's feet get this close to each end of its floor before it turns.
GRAB_WINDOW = 30  # Frames a hit CPU stays, after the hitlag, for a follow-up grab, and a juggled one once it can act.
LATE_SHOW_FRAMES = 60  # A late count a hit or grab stopped stays up this long.
LATE_RED = (255, 40, 40)  # TM_CUE_RED_COLOR, the Missed L Cancel overlay's red,
LATE_PULSE = [180, 140, 100, 60, 20, 60, 100, 140]  # and its pulse (TM_CUE_RED_PULSE).
LATE_Y, LATE_UNDER_COUNTER = 12.9, 6.65  # Late Frames OSD: under the match timer, or a grid row lower.
COUNTER_UNDER_TIMER = 4  # Counter Position's Under Timer.
# Menu rows and saved preferences.
(OPT_RETRY, OPT_STAGE, OPT_CHARACTERS, OPT_FREEPRACTICE, OPT_SUCCESS, OPT_PERCENT_MIN, OPT_PERCENT_MAX, OPT_MASH,
 OPT_DI, OPT_SDI_AMOUNT, OPT_SDI_DIR, OPT_ASDI, OPT_LATE_OSD, OPT_MOVEMENT, OPT_STANDING, OPT_WALK, OPT_RUN, OPT_DASH,
 OPT_DASH_FULL, OPT_DASH_HALF, OPT_ROLL, OPT_COLLISION, OPT_LINES, OPT_COUNTER, OPT_DEFAULTS, OPT_EXIT) = range(26)
OPT_COUNT = 26
# CPU Movement came last, then CPU DI and Late Frames OSD, then the other DI rows, then
# CPU Percent Min and Max (T11), which replaced CPU Percent: OLD_PERCENT is retired.
(BEST, FREE_PRACTICE, SUCCESS, OLD_PERCENT, STANDING, PREF_WALK, PREF_RUN, PREF_DASH, PREF_DASH_FULL, PREF_DASH_HALF,
 PREF_ROLL, COLLISION, MOVEMENT, DI, LATE_OSD, SDI_AMOUNT, SDI_DIR, ASDI, PERCENT_MIN, PERCENT_MAX) = range(20)
PREF_COUNT = 20
# Standing CPU's choices as saved (Spotdodge appended), and its menu, with each choice as saved.
STAND_STILL, STAND_SHIELD, STAND_RANDOM, STAND_SPOTDODGE = range(4)
STANDING_MENU = ['Random', 'Stand', 'Spotdodge', 'Shield']
STANDING_SAVED = [STAND_RANDOM, STAND_STILL, STAND_SPOTDODGE, STAND_SHIELD]
MOVEMENT_RANDOM, MOVEMENT_STILL, MOVEMENT_MOVING = range(3)  # CPU Movement's.
THROW, HIT = range(2)  # Success Criteria's.
MIN_PERCENT, MAX_PERCENT = 0, 120  # CPU Percent Min's and Max's defaults; each is 0% to 256%.
# CPU DI as saved: None and Natural were its old None and Random, its first two.
DI_NONE, DI_NATURAL, DI_IN, DI_OUT, DI_RANDOM, DI_AMBIGUOUS, DI_AMBIGUOUS_MIXUP = range(7)
# Its menu, and each choice as saved.
TDI_MENU = ['None', 'Random', 'Inwards', 'Outwards', 'Natural', 'Ambiguous Only', 'Ambiguous Mixup']
TDI_SAVED = [DI_NONE, DI_RANDOM, DI_IN, DI_OUT, DI_NATURAL, DI_AMBIGUOUS, DI_AMBIGUOUS_MIXUP]
# Natural: the stick all the way one of its eight ways, and the first after a spawn never down.
DI_WAYS = {(127, 0), (89, 89), (0, 127), (-89, 89), (-127, 0), (-89, -89), (0, -127), (89, -89)}
DI_LEVEL_OR_UP = {way for way in DI_WAYS if way[1] >= 0}
SDI_AUTO, SDI_RANDOM, SDI_AWAY, SDI_TOWARD, SDI_LEFT, SDI_RIGHT, SDI_UP, SDI_DOWN = range(8)  # Smash DI Direction's.
SDI_MENU = ['Auto', 'Random', 'Away', 'Towards', 'Left', 'Right', 'Up', 'Down']
ASDI_AUTO, ASDI_AWAY, ASDI_TOWARD, ASDI_LEFT, ASDI_RIGHT, ASDI_UP, ASDI_DOWN = range(7)  # ASDI's.
ASDI_MENU = ['Auto', 'Away', 'Towards', 'Left', 'Right', 'Up', 'Down']
# CPU Mashing: Grab Punish's choices and saved value (Medium its default), and the
# grab timer each takes a frame (grab_mash.h).
NO_MASH, LIGHT, MEDIUM, HEAVY, EXTREME, INHUMAN = range(6)
MASH_MENU = ['No Mash', 'Light Mash', 'Medium Mash', 'Heavy Mash', 'Extreme Mash', 'Inhuman Mash']
MASH_RATES = (1, 2, 3, 4, 5, 6)
MASH_BUTTONS = 0xF00  # A, B, X and Y.
MASH_INPUT = 6        # Timer taken by a fresh button, and by a new stick direction.
MOVE_ROWS = (OPT_WALK, OPT_RUN, OPT_DASH, OPT_DASH_FULL, OPT_DASH_HALF, OPT_ROLL)
MOVE_PREFS = (PREF_WALK, PREF_RUN, PREF_DASH, PREF_DASH_FULL, PREF_DASH_HALF, PREF_ROLL)
# States, from the MexTK enum.
ASID_WAIT, ASID_FALL, ASID_LANDING = 14, 29, 42
ASID_CAPTUREPULLEDHI, ASID_CAPTUREWAITHI, ASID_THROWNF, ASID_THROWNHI = 223, 224, 239, 241
ASID_CAPTUREDAMAGEHI, ASID_CAPTUREWAITLW, ASID_CAPTURECUT = 225, 227, 229
ASID_SHOULDEREDWAIT, ASID_THROWNFF = 266, 271
ASID_DAMAGEN1, ASID_DAMAGEN2, ASID_DAMAGEFLYN, ASID_DOWNBOUNDU = 78, 79, 88, 183
ASID_THROWF, ASID_THROWB, ASID_THROWHI, ASID_THROWLW = 219, 220, 221, 222
ASID_CAPTURECAPTAIN, ASID_SLEEP = 275, 11
ASID_GUARDON, ASID_GUARD, ASID_GUARDSETOFF = 178, 179, 181
ASID_ESCAPE = 235  # A spotdodge (EscapeN).
SPOTDODGE_LEN = 22  # The probe's, Fox's.
ASID_DEADDOWN, ASID_DEADUP, ASID_DEADUPSTAR, ASID_DEADUPFALL, ASID_DEADUPFALLHITCAMERAICE = 0, 3, 4, 6, 10
(ASID_DOWNWAITU, ASID_DOWNDAMAGEU, ASID_DOWNSTANDU, ASID_DOWNATTACKU, ASID_DOWNFOWARDU,
 ASID_DOWNBACKU) = range(184, 190)
ASID_DOWNBOUNDD = 191
ASID_DOWNSTANDD, ASID_DOWNATTACKD, ASID_DOWNFOWARDD, ASID_DOWNBACKD = range(194, 198)
ASID_PASSIVE, ASID_PASSIVESTANDF, ASID_PASSIVESTANDB = 199, 200, 201
PAD_TRIGGER_R = 0x20
# Hit mode's tech chase: the landings and getups, as techchase_logic.h numbers them.
IN_PLACE, AWAY, TOWARD, MISS = range(4)
STAND_UP, ROLL_AWAY, ROLL_TOWARD, GETUP_ATTACK = range(4)
TECH_STICK = 40  # The stick a tech or getup roll holds, and how long ago its L/R press reads.
TECH_PRESS_AGO = 10
LAND_FRAMES = 4  # A tech roll's stick goes out this many frames of falling before the floor.


def build():
    subprocess.run([
        'C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe', '-O2', '-w',
        '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestGrabsLoaded,--unresolved-symbols=ignore-all',
        'tests/grabercise_probe.c', '-o', 'build/grabercise-probe.elf'
    ], cwd=ROOT, check=True)


def signed(value): return value - (1 << 32) if value >> 31 else value


class Probe:
    def __init__(self, stage=BATTLEFIELD, character=FOX, signed_timer=0, prefs=None, follower=False, mash=NO_MASH):
        """`mash` is Grab Punish's saved CPU Mashing, which Grabs-ercise reads."""
        self.m = fixtures.Machine()
        load_probe(self.m, 'grabercise-probe.elf', 'TestGrabsLoaded')
        self.m.call('TestGrabsMashPref', mash)
        defaults = {BEST: 0, FREE_PRACTICE: 0, SUCCESS: THROW, PERCENT_MIN: MIN_PERCENT, PERCENT_MAX: MAX_PERCENT,
                    STANDING: STAND_RANDOM,
                    COLLISION: 0, MOVEMENT: MOVEMENT_RANDOM, DI: DI_NONE, LATE_OSD: 1, SDI_AMOUNT: 0,
                    SDI_DIR: SDI_AUTO, ASDI: ASDI_AUTO,
                    **{pref: 1 for pref in MOVE_PREFS}}
        defaults.update(prefs or {})
        for index, value in defaults.items():
            self.m.call('TestGrabsPref', index, value)
        self.m.call('TestGrabsInit', stage, character, signed_timer)
        if follower:
            self.m.call('TestGrabsFollower')

    def run(self, frames):
        while frames > 0:
            self.m.call('TestGrabsRun', min(frames, 10))
            frames -= 10

    def place(self, x, line, move, direction):
        self.m.call('TestGrabsPlace', int(x * 1000), line, move, direction)

    def spot(self):
        x, y, line, move, direction = (signed(self.m.call('TestGrabsSpot', key)) for key in range(5))
        return x / 1000, y / 1000, line, move, direction

    def state(self): return self.m.call('TestGrabsSpot', 6)
    def info(self, key): return signed(self.m.call('TestGrabsInfo', key))
    def stat(self, key): return signed(self.m.call('TestGrabsStat', key))
    def speed(self, key): return self.stat(key) / 1000
    def row(self, row, key=0): return self.m.call('TestGrabsRow', row, key)
    def pref(self, index): return self.m.call('TestGrabsPrefValue', index)
    def menu(self, row, value): self.m.call('TestGrabsMenu', row, value)
    def select(self, row): self.m.call('TestGrabsSelect', row)
    def respawn(self, you=-40): self.m.call('TestGrabsRespawn', int(you * 1000))
    def set_state(self, state, hitlag=0, air=0): self.m.call('TestGrabsState', state, hitlag, air)
    def char(self, key): return self.m.call('TestGrabsChar', key) / 1000
    def string(self, address):
        return bytes(self.m.cpu.mem_read(address, 40)).split(b'\0', 1)[0].decode()


class GrabSettingsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def test_the_menu_has_the_stage_and_character_selects(self):
        p = Probe()
        names = [p.string(p.m.call('TestGrabsRowName', row)) for row in range(OPT_COUNT)]
        self.assertEqual(names, ['Retry', 'Change Stage', 'Change Characters', 'Free Practice',
                                 'Success Criteria', 'CPU Percent Min', 'CPU Percent Max', 'CPU Mashing',
                                 'CPU DI', 'Smash DI Amount',
                                 'Smash DI Direction', 'ASDI', 'Late Frames OSD', 'CPU Movement', 'Standing CPU',
                                 'Full Speed Walk', 'Full Speed Run', 'Traveling Dash Dance',
                                 'Full Dash Dance', 'Half Dash Dance', 'Rolling',
                                 'Fighter Collision', 'Jump Lines', 'Counter Position', 'Reset Event Settings',
                                 'Exit'])

    def test_timed_runs_grey_out_the_movement_rows_and_free_practice_opens_them(self):
        # The Free Practice row itself is never greyed out, and shows the saved mode.
        p = Probe()
        rows = (OPT_SUCCESS, OPT_MOVEMENT, OPT_STANDING) + MOVE_ROWS + (OPT_COLLISION,)
        self.assertEqual([p.row(row, 1) for row in rows], [1] * 10)
        self.assertEqual((p.row(OPT_FREEPRACTICE), p.row(OPT_FREEPRACTICE, 1), p.info(12)), (0, 0, 0))
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual([p.row(row, 1) for row in rows], [0] * 10)
        self.assertEqual((p.row(OPT_FREEPRACTICE), p.row(OPT_FREEPRACTICE, 1), p.info(12)), (1, 0, 1))

    def test_the_free_practice_toggle_is_saved_and_restarts_either_way(self):
        p = Probe()
        self.assertEqual(p.row(OPT_FREEPRACTICE, 2), 5)  # OPTKIND_TOGGLE
        p.menu(OPT_FREEPRACTICE, 1)
        self.assertEqual((p.pref(FREE_PRACTICE), p.info(4)), (1, 1))
        # The next match starts from the saved choice: Free Practice.
        p = Probe(prefs={FREE_PRACTICE: p.pref(FREE_PRACTICE)})
        self.assertEqual((p.row(OPT_FREEPRACTICE), p.info(12)), (1, 1))
        p.menu(OPT_FREEPRACTICE, 0)
        self.assertEqual((p.pref(FREE_PRACTICE), p.info(4)), (0, 1))
        p = Probe(prefs={FREE_PRACTICE: p.pref(FREE_PRACTICE)})
        self.assertEqual((p.row(OPT_FREEPRACTICE), p.info(12)), (0, 0))

    def test_the_movement_rows_are_saved_and_the_last_one_stays_on(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        for row, pref in zip(MOVE_ROWS[:-1], MOVE_PREFS[:-1]):
            p.menu(row, 0)
            self.assertEqual((p.row(row), p.pref(pref)), (0, 0))
        p.menu(OPT_ROLL, 0)
        self.assertEqual((p.row(OPT_ROLL), p.pref(PREF_ROLL), p.info(8)), (1, 1, 1))
        p.menu(OPT_DASH, 1)
        p.menu(OPT_ROLL, 0)
        self.assertEqual((p.row(OPT_ROLL), p.pref(PREF_ROLL), p.info(8)), (0, 0, 1))

    def test_a_save_with_every_movement_off_reads_as_all_on(self):
        p = Probe(prefs={FREE_PRACTICE: 1, **{pref: 0 for pref in MOVE_PREFS}})
        self.assertEqual([p.row(row) for row in MOVE_ROWS], [1] * 6)

    def test_cpu_movement_is_random_still_only_or_moving_only_and_saved(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_MOVEMENT, i)) for i in range(3)],
                         ['Random', 'Still Only', 'Moving Only'])
        self.assertEqual((p.row(OPT_MOVEMENT), p.row(OPT_MOVEMENT, 2)), (MOVEMENT_RANDOM, 1))  # OPTKIND_STRING
        for choice in (MOVEMENT_STILL, MOVEMENT_MOVING, MOVEMENT_RANDOM):
            p.menu(OPT_MOVEMENT, choice)
            self.assertEqual(p.pref(MOVEMENT), choice)
        self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, MOVEMENT: MOVEMENT_MOVING}).row(OPT_MOVEMENT), MOVEMENT_MOVING)

    def test_cpu_movement_picks_standing_moving_or_both_and_timed_runs_mix(self):
        def moves(count, **prefs):
            p = Probe(prefs={globals()[name]: value for name, value in prefs.items()})
            return [p.m.call('TestGrabsChooseMove') for _ in range(count)]
        self.assertEqual(set(moves(200, FREE_PRACTICE=1, MOVEMENT=MOVEMENT_STILL)), {STAND})
        moving = moves(400, FREE_PRACTICE=1, MOVEMENT=MOVEMENT_MOVING)
        self.assertEqual(set(moving), {WALK, RUN, DASH, DASH_FULL, DASH_HALF, ROLL})
        only = moves(200, FREE_PRACTICE=1, MOVEMENT=MOVEMENT_MOVING, PREF_WALK=0, PREF_RUN=0, PREF_DASH=0, PREF_ROLL=0)
        self.assertEqual(set(only), {DASH_FULL, DASH_HALF})  # Only the movements that are on.
        # Random, and timed runs whatever's saved, stand half the time.
        for prefs in ({'FREE_PRACTICE': 1}, {'MOVEMENT': MOVEMENT_STILL}, {'MOVEMENT': MOVEMENT_MOVING}):
            picks = moves(600, **prefs)
            self.assertEqual(set(picks), {STAND, WALK, RUN, DASH, DASH_FULL, DASH_HALF, ROLL})
            self.assertAlmostEqual(picks.count(STAND) / len(picks), .5, delta=.08)

    def test_a_cpu_spawned_after_a_cpu_movement_change_follows_it(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        def spawned_moves():
            moves = set()
            for _ in range(30):
                p.respawn()
                moves.add(p.spot()[3])
            return moves
        p.menu(OPT_MOVEMENT, MOVEMENT_STILL)
        self.assertEqual(spawned_moves(), {STAND})
        p.menu(OPT_MOVEMENT, MOVEMENT_MOVING)
        self.assertNotIn(STAND, spawned_moves())

    def test_cpu_movement_greys_out_the_rows_it_makes_do_nothing(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        greyed = lambda: (p.row(OPT_STANDING, 1), [p.row(row, 1) for row in MOVE_ROWS])
        self.assertEqual(greyed(), (0, [0] * 6))
        p.menu(OPT_MOVEMENT, MOVEMENT_STILL)  # Nothing moves: the movements do nothing.
        self.assertEqual(greyed(), (0, [1] * 6))
        p.menu(OPT_MOVEMENT, MOVEMENT_MOVING)  # Everything moves: Standing CPU does nothing.
        self.assertEqual(greyed(), (1, [0] * 6))
        p.menu(OPT_MOVEMENT, MOVEMENT_RANDOM)
        self.assertEqual(greyed(), (0, [0] * 6))
        p = Probe(prefs={FREE_PRACTICE: 1, MOVEMENT: MOVEMENT_STILL})  # From the save too.
        self.assertEqual(greyed(), (0, [1] * 6))
        p = Probe(prefs={MOVEMENT: MOVEMENT_RANDOM})  # Timed runs grey out every one.
        self.assertEqual(greyed(), (1, [1] * 6))

    def test_timed_runs_mix_every_movement_and_free_practice_only_the_ones_on(self):
        p = Probe(prefs={**{pref: 0 for pref in MOVE_PREFS}, PREF_WALK: 1})
        moves = [p.m.call('TestGrabsChooseMove') for _ in range(600)]
        self.assertEqual(set(moves), {STAND, WALK, RUN, DASH, DASH_FULL, DASH_HALF, ROLL})
        self.assertAlmostEqual(moves.count(STAND) / len(moves), .5, delta=.08)
        p = Probe(prefs={FREE_PRACTICE: 1, **{pref: 0 for pref in MOVE_PREFS}, PREF_RUN: 1, PREF_DASH_HALF: 1})
        moves = [p.m.call('TestGrabsChooseMove') for _ in range(400)]
        self.assertEqual(set(moves), {STAND, RUN, DASH_HALF})
        self.assertAlmostEqual(moves.count(STAND) / len(moves), .5, delta=.08)

    def test_success_criteria_is_throw_or_hit_and_saved(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_SUCCESS, i)) for i in range(2)],
                         ['Throw', 'Hit'])
        self.assertEqual(p.row(OPT_SUCCESS), THROW)  # The default.
        p.m.call('TestGrabsClock', 1, 7)
        p.menu(OPT_SUCCESS, HIT)
        self.assertEqual((p.pref(SUCCESS), p.info(0)), (HIT, 0))  # Saved, and the count starts over.
        self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT}).row(OPT_SUCCESS), HIT)

    def range_(self, p): return (p.row(OPT_PERCENT_MIN), p.row(OPT_PERCENT_MAX), p.pref(PERCENT_MIN), p.pref(PERCENT_MAX))

    def test_cpu_percent_min_and_max_are_0_to_256_and_saved(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT})
        for row in (OPT_PERCENT_MIN, OPT_PERCENT_MAX):
            self.assertEqual((p.row(row, 2), p.row(row, 3)), (2, 257))  # OPTKIND_INT, 0% to 256%.
            self.assertEqual(p.string(p.m.call('TestGrabsRowFormat', row)), '%d%%')
        self.assertEqual(self.range_(p), (MIN_PERCENT, MAX_PERCENT, MIN_PERCENT, MAX_PERCENT))  # The defaults.
        p.menu(OPT_PERCENT_MIN, 50)
        self.assertEqual(self.range_(p), (50, 120, 50, 120))
        p.menu(OPT_PERCENT_MAX, 256)
        self.assertEqual(self.range_(p), (50, 256, 50, 256))
        p.menu(OPT_PERCENT_MIN, 0)
        self.assertEqual(self.range_(p), (0, 256, 0, 256))
        self.assertEqual(self.range_(Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 40, PERCENT_MAX: 70})),
                         (40, 70, 40, 70))

    def test_cpu_percent_min_and_max_stay_in_order(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 40, PERCENT_MAX: 70})
        p.menu(OPT_PERCENT_MIN, 90)  # Past Max takes Max with it,
        self.assertEqual(self.range_(p), (90, 90, 90, 90))
        p.menu(OPT_PERCENT_MAX, 20)  # and under Min takes Min.
        self.assertEqual(self.range_(p), (20, 20, 20, 20))
        p.menu(OPT_PERCENT_MAX, 20)
        p.menu(OPT_PERCENT_MIN, 20)  # Equal is one percent.
        self.assertEqual(self.range_(p), (20, 20, 20, 20))

    def test_cpu_percent_is_greyed_out_but_in_hit_mode(self):
        for row in (OPT_PERCENT_MIN, OPT_PERCENT_MAX):
            with self.subTest(row=row):
                self.assertEqual(Probe(prefs={SUCCESS: HIT}).row(row, 1), 1)  # Timed runs.
                p = Probe(prefs={FREE_PRACTICE: 1})
                self.assertEqual(p.row(row, 1), 1)  # Throw.
                p.menu(OPT_SUCCESS, HIT)
                self.assertEqual(p.row(row, 1), 0)
                p.menu(OPT_SUCCESS, THROW)
                self.assertEqual(p.row(row, 1), 1)
                self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT}).row(row, 1), 0)

    def test_standing_cpu_is_random_stand_spotdodge_or_shield_and_saved(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual(p.row(OPT_STANDING, 3), 4)
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_STANDING, i)) for i in range(4)], STANDING_MENU)
        self.assertEqual(p.row(OPT_STANDING), STANDING_MENU.index('Random'))  # The default.
        # Each menu choice saves its own value: T10's three keep theirs.
        for menu in (1, 2, 3, 0):
            p.menu(OPT_STANDING, menu)
            self.assertEqual(p.pref(STANDING), STANDING_SAVED[menu])
        for menu, saved in enumerate(STANDING_SAVED):
            self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, STANDING: saved}).row(OPT_STANDING), menu)

    def test_standing_cpus_do_as_it_says_and_random_and_timed_runs_mix_all_three(self):
        def stances(**prefs):
            p = Probe(prefs={globals()[name]: value for name, value in prefs.items()})
            return [p.m.call('TestGrabsChooseStance') for _ in range(300)]
        for saved in (STAND_STILL, STAND_SPOTDODGE, STAND_SHIELD):
            self.assertEqual(set(stances(FREE_PRACTICE=1, STANDING=saved)), {saved})
        for prefs in ({'FREE_PRACTICE': 1, 'STANDING': STAND_RANDOM}, {'STANDING': STAND_SHIELD}):
            picks = stances(**prefs)
            for stance in (STAND_STILL, STAND_SPOTDODGE, STAND_SHIELD):
                self.assertAlmostEqual(picks.count(stance) / len(picks), 1 / 3, delta=.1)

    def test_fighter_collision_is_saved_and_shown_in_free_practice(self):
        p = Probe(prefs={FREE_PRACTICE: 1, COLLISION: 1})
        self.assertEqual(p.info(16), 1)
        p.menu(OPT_COLLISION, 0)
        self.assertEqual((p.pref(COLLISION), p.info(16)), (0, 0))
        self.assertEqual(Probe(prefs={COLLISION: 1}).info(16), 0)  # Timed runs never show it.

    def test_reset_event_settings_restores_the_defaults_but_keeps_your_best(self):
        p = Probe(prefs={BEST: 17, FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 30, PERCENT_MAX: 90, PREF_WALK: 0,
                         PREF_DASH: 0,
                         COLLISION: 1, MOVEMENT: MOVEMENT_STILL, DI: DI_RANDOM, LATE_OSD: 0, SDI_AMOUNT: 5,
                         SDI_DIR: SDI_UP, ASDI: ASDI_DOWN}, mash=INHUMAN)
        p.menu(OPT_COUNTER, 3)
        p.select(OPT_DEFAULTS)
        self.assertEqual([p.pref(i) for i in range(PREF_COUNT)],
                         [17, 0, THROW, 0, STAND_RANDOM, 1, 1, 1, 1, 1, 1, 0, MOVEMENT_RANDOM, DI_NONE, 1,
                          0, SDI_AUTO, ASDI_AUTO, MIN_PERCENT, MAX_PERCENT])  # The retired CPU Percent is never written.
        self.assertEqual([p.row(row) for row in (OPT_PERCENT_MIN, OPT_PERCENT_MAX)], [MIN_PERCENT, MAX_PERCENT])
        self.assertEqual([p.row(row) for row in (OPT_DI, OPT_SDI_AMOUNT, OPT_SDI_DIR, OPT_ASDI)], [0, 0, 0, 0])
        self.assertEqual((p.info(17), p.info(4)), (3, 1))
        self.assertEqual(p.row(OPT_FREEPRACTICE), 0)
        # CPU Mashing is Grab Punish's too, so it stays, like the shared counter position.
        self.assertEqual((p.info(41), p.row(OPT_MASH)), (INHUMAN, INHUMAN))


class GrabSpawnTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def spawns(self, p, count, you=(-40,)):
        spots = []
        for i in range(count):
            p.respawn(you[i % len(you)])
            spots.append(p.spot())
        return spots

    def test_spawns_cover_the_platforms_the_ground_under_them_and_open_ground(self):
        p = Probe()
        # You under the left platform keep the CPU off it, so you move around.
        spots = self.spawns(p, 300, you=(-40, 0, 40))
        on = {line: [s for s in spots if s[2] == line] for line in FLOORS}
        for line in (LEFT_PLATFORM, RIGHT_PLATFORM, TOP_PLATFORM):
            self.assertGreater(len(on[line]), 15, line)
        ground = on[MAIN_LEFT] + on[MAIN_RIGHT]
        under = [s for s in ground if any(FLOORS[l][0] <= s[0] <= FLOORS[l][1] for l in (LEFT_PLATFORM, RIGHT_PLATFORM, TOP_PLATFORM))]
        open_ground = [s for s in ground if s not in under]
        self.assertGreater(len(under), 30)
        self.assertGreater(len(open_ground), 10)
        for x, y, line, move, direction in spots:
            left, right, height = FLOORS[line]
            self.assertAlmostEqual(y, height, places=2)
            self.assertGreaterEqual(x, left + INSET - .01)
            self.assertLessEqual(x, right - INSET + .01)

    def test_spawns_keep_away_from_you_and_the_last_spot(self):
        p = Probe()
        last = None
        for you in (-40, 0, 40, -10, 25) * 20:
            p.respawn(you)
            x, y, *_ = p.spot()
            self.assertGreaterEqual(((x - you) ** 2 + y ** 2) ** .5, FROM_YOU - .01)
            if last:
                self.assertGreaterEqual(((x - last[0]) ** 2 + (y - last[1]) ** 2) ** .5, FROM_LAST - .01)
            last = (x, y)

    def test_final_destination_spawns_anywhere_along_the_ground(self):
        p = Probe(stage=FINAL_DESTINATION)
        xs = [s[0] for s in self.spawns(p, 200, you=(0,))]
        self.assertLess(min(xs), -FD_EDGE + INSET + 15)
        self.assertGreater(max(xs), FD_EDGE - INSET - 15)
        self.assertTrue(all(abs(x) <= FD_EDGE - INSET + .01 for x in xs))

    def test_a_spawn_resets_the_cpu_and_picks_its_movement(self):
        p = Probe()
        p.m.call('TestGrabsPercent', 45)
        p.respawn()
        self.assertEqual((p.state(), p.info(3), p.info(9), p.info(2)), (ASID_WAIT, 0, 15, 0))
        x, y, line, move, direction = p.spot()
        self.assertIn(move, (STAND, WALK, RUN, DASH, ROLL))
        self.assertEqual(signed(p.m.call('TestGrabsSpot', 5)), direction)

    def percents(self, p, count=1):
        spawns = []
        for _ in range(count):
            p.respawn()
            spawns.append(p.info(3))
        return spawns

    def test_hit_mode_cpus_appear_at_one_percent_when_min_and_max_match(self):
        for percent in (0, 80, 256):
            p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: percent, PERCENT_MAX: percent})
            self.assertEqual(set(self.percents(p, 5)), {percent})

    def test_each_spawn_is_a_new_pick_from_min_to_max(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT})  # 0% to 120%, the defaults.
        spawns = self.percents(p, 400)
        self.assertTrue(set(spawns) <= set(range(121)))
        self.assertGreater(len(set(spawns)), 90)
        self.assertLessEqual(min(spawns), 3)
        self.assertGreaterEqual(max(spawns), 117)
        self.assertGreater(sum(a != b for a, b in zip(spawns, spawns[1:])), 380)
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 40, PERCENT_MAX: 43})
        self.assertEqual(set(self.percents(p, 100)), {40, 41, 42, 43})  # Both ends included.
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 255, PERCENT_MAX: 256})
        self.assertEqual(set(self.percents(p, 50)), {255, 256})

    def test_a_save_with_min_over_max_picks_between_them(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 62, PERCENT_MAX: 60})
        self.assertEqual(set(self.percents(p, 60)), {60, 61, 62})

    def test_throw_mode_and_timed_runs_appear_at_0(self):
        for prefs in ({FREE_PRACTICE: 1, PERCENT_MIN: 80, PERCENT_MAX: 80}, {FREE_PRACTICE: 1},
                      {SUCCESS: HIT, PERCENT_MIN: 80, PERCENT_MAX: 80}):
            p = Probe(prefs=prefs)
            p.m.call('TestGrabsPercent', 45)
            self.assertEqual(set(self.percents(p, 20)), {0}, prefs)

    def test_a_change_reaches_a_cpu_waiting_to_be_grabbed_at_once(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 10, PERCENT_MAX: 10})
        p.run(1)  # The first spawn.
        self.assertEqual(p.info(3), 10)
        p.menu(OPT_PERCENT_MIN, 60)  # Max follows it up.
        self.assertEqual(p.info(3), 60)
        p.menu(OPT_PERCENT_MAX, 30)  # Min follows it down.
        self.assertEqual(p.info(3), 30)
        p.menu(OPT_SUCCESS, THROW)  # Throw is 0%,
        self.assertEqual(p.info(3), 0)
        p.menu(OPT_SUCCESS, HIT)  # and Hit the range's again.
        self.assertEqual(p.info(3), 30)

    def test_a_change_leaves_a_hit_grabbed_or_juggled_cpu_its_damage(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, PERCENT_MIN: 10, PERCENT_MAX: 10})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsPercent', 33)
        p.set_state(ASID_DAMAGEN1, hitlag=4)  # Hit, before any grab.
        p.run(1)
        p.menu(OPT_PERCENT_MIN, 60)
        self.assertEqual(p.info(3), 33)
        p.set_state(ASID_CAPTUREPULLEDHI)  # Grabbed.
        p.run(1)
        p.menu(OPT_PERCENT_MIN, 70)
        self.assertEqual(p.info(3), 33)
        p.set_state(ASID_THROWNF)
        p.run(10)
        p.set_state(ASID_DAMAGEFLYN, air=1)  # Thrown, and juggled.
        p.m.call('TestGrabsMoveCPU', -20000, 200000)
        p.run(1)
        p.menu(OPT_SUCCESS, THROW)
        p.menu(OPT_SUCCESS, HIT)
        p.menu(OPT_PERCENT_MIN, 80)
        self.assertEqual((p.info(3), p.info(23)), (33, 1))
        p.respawn()  # Its next appearance is at the new percent.
        self.assertEqual(p.info(3), 80)

    def test_the_first_spawn_is_on_the_first_frame(self):
        p = Probe()
        p.run(1)
        x, y, line, *_ = p.spot()
        self.assertIn(line, FLOORS)
        self.assertEqual(p.state() in (ASID_WAIT,) or p.stat(0) == 1, True)


class GrabMovementTests(unittest.TestCase):
    """Each movement, for four characters and both ways the tilt timer might
    treat a stick flipped across the middle."""
    @classmethod
    def setUpClass(cls): build()

    def moving(self, move, character, signed_timer, line=MAIN_LEFT, x=-20, direction=1, frames=600, stage=BATTLEFIELD):
        p = Probe(stage=stage, character=character, signed_timer=signed_timer)
        p.place(x, line, move, direction)
        p.run(frames)
        return p

    def cases(self):
        for character in (FOX, MARTH, GAME_AND_WATCH, LUIGI):
            for signed_timer in (0, 1):
                yield character, signed_timer

    def assert_crosses(self, p, reach=NEAR_END, line=MAIN_LEFT):
        """Back and forth across a floor, right up to each end: within reach."""
        left, right, _ = FLOORS[line]
        self.assertLessEqual(p.stat(13) / 1000, left + reach)
        self.assertGreaterEqual(p.stat(14) / 1000, right - reach)

    def assert_stays_on(self, p, line):
        left, right, height = FLOORS[line]
        self.assertEqual(p.stat(1), 0, 'fell off')
        self.assertGreaterEqual(p.stat(13) / 1000, left - .01)
        self.assertLessEqual(p.stat(14) / 1000, right + .01)
        self.assertAlmostEqual(p.stat(15) / 1000, height, places=2)
        self.assertAlmostEqual(p.stat(16) / 1000, height, places=2)

    def test_walking_reaches_full_speed_without_dashing_and_turns_at_each_end(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                p = self.moving(WALK, character, signed_timer)
                self.assertGreaterEqual(p.speed(10), p.char(0) * .98)
                self.assertEqual((p.stat(7), p.stat(2), p.stat(3)), (0, 0, 0))
                self.assertGreaterEqual(p.stat(8), 3)
                self.assert_stays_on(p, MAIN_LEFT)
                self.assert_crosses(p)

    def test_running_turns_around_by_crouching_and_dashing_out(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                p = self.moving(RUN, character, signed_timer)
                self.assertGreaterEqual(p.stat(2), 3)
                self.assertGreaterEqual(p.speed(11), p.char(1) * .98)
                # Every end: a crouch, then a dash out of it, and never a run
                # turnaround or a drop through a floor.
                self.assertGreaterEqual(p.stat(29), 3)
                self.assertGreaterEqual(p.stat(30), p.stat(29) - 1)
                self.assertEqual((p.stat(5), p.stat(31)), (0, 0))
                self.assert_stays_on(p, MAIN_LEFT)
                self.assert_crosses(p)

    def test_dash_dancing_cuts_each_dash_off_with_a_quick_dash_back(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                p = self.moving(DASH, character, signed_timer)
                self.assertEqual(p.stat(2), 0, 'ran')
                # Each dash the way it's heading lasts until the frame its
                # script would make it a run, and no longer.
                self.assertLessEqual(p.stat(22), p.m.call('TestGrabsChar', 3) + 1)
                self.assertGreaterEqual(p.stat(18), 20)
                # Then a dash back of a frame or two, against that dash, that
                # really moves the CPU back, before the next dash forward.
                self.assertGreaterEqual(p.stat(19), 15)
                self.assertEqual(p.stat(20), p.stat(19))
                self.assertEqual(p.stat(21), p.stat(20))
                self.assertGreaterEqual(p.speed(12), p.char(2) * .99)
                self.assert_stays_on(p, MAIN_LEFT)
                self.assert_crosses(p)

    def test_full_dash_dance_dashes_full_dashes_back_and_forth_in_place(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                p = self.moving(DASH_FULL, character, signed_timer)
                run_frame = p.m.call('TestGrabsChar', 3)
                self.assertEqual(p.stat(2), 0, 'ran')
                self.assertGreaterEqual(p.stat(23), 25)
                self.assertEqual(p.stat(24), p.stat(23) - 1)  # Each dash goes the other way.
                # Every dash after the first (from standing) goes until it would
                # become a run, and as far one way as the other, so it stays put.
                self.assertEqual((p.stat(25), p.stat(26)), (run_frame + 1, run_frame + 1))
                self.assertLess((p.stat(27) - p.stat(28)) / 1000, 1)
                self.assertLess(p.stat(14) - p.stat(13), p.stat(27) * 1.5)
                self.assert_stays_on(p, MAIN_LEFT)

    def test_half_dash_dance_dashes_half_as_far_back_and_forth(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                full = self.moving(DASH_FULL, character, signed_timer)
                p = self.moving(DASH_HALF, character, signed_timer)
                run_frame = p.m.call('TestGrabsChar', 3)
                self.assertEqual(p.info(18), run_frame)  # Learned from its first dash, a full one.
                self.assertEqual(p.stat(2), 0, 'ran')
                self.assertGreaterEqual(p.stat(23), 40)
                self.assertEqual(p.stat(24), p.stat(23) - 1)
                self.assertEqual((p.stat(25), p.stat(26)), (run_frame // 2 + 1, run_frame // 2 + 1))
                self.assertLess((p.stat(27) - p.stat(28)) / 1000, 1)
                self.assertAlmostEqual(p.stat(27) / full.stat(27), .5, delta=.1)
                self.assert_stays_on(p, MAIN_LEFT)

    def test_a_dance_in_place_near_an_end_or_on_a_platform_stays_on(self):
        for move in (DASH_FULL, DASH_HALF):
            for character in (FOX, LUIGI):
                for line, x, direction in ((MAIN_RIGHT, 60, 1), (MAIN_LEFT, -60, -1), (LEFT_PLATFORM, -38.8, 1),
                                           (LEFT_PLATFORM, -52, -1), (TOP_PLATFORM, 12, 1)):
                    with self.subTest(move=move, character=character, line=line, x=x):
                        p = self.moving(move, character, 0, line=line, x=x, direction=direction, frames=400)
                        self.assert_stays_on(p, line if line != MAIN_RIGHT else MAIN_LEFT)
                        self.assertGreaterEqual(p.stat(23), 10)
                        self.assertEqual(p.stat(2), 0)

    def test_rolling_rolls_again_and_again_and_rolls_back_at_each_end(self):
        for character, signed_timer in self.cases():
            with self.subTest(character=character, signed_timer=signed_timer):
                p = self.moving(ROLL, character, signed_timer)
                self.assertGreaterEqual(p.stat(6), 12)
                self.assertGreaterEqual(p.stat(8), 2)
                self.assertEqual(p.stat(2), 0)
                self.assert_stays_on(p, MAIN_LEFT)
                self.assert_crosses(p)
                self.assertTrue(p.info(10) & PAD_TRIGGER_R)
                self.assertEqual(p.info(15), 60)  # The shield stays full.

    def test_every_movement_goes_right_up_to_each_end_of_a_platform(self):
        for move in (WALK, RUN, DASH, ROLL):
            for line in (LEFT_PLATFORM, TOP_PLATFORM):
                for character in (FOX, MARTH, GAME_AND_WATCH, LUIGI):
                    for direction in (1, -1):
                        with self.subTest(move=move, line=line, character=character, direction=direction):
                            left, right, _ = FLOORS[line]
                            p = self.moving(move, character, 0, line=line, x=(left + right) / 2, direction=direction, frames=600)
                            self.assert_stays_on(p, line)
                            self.assertGreaterEqual(p.stat(8), 2)
                            self.assert_crosses(p, line=line)
                            self.assertEqual(p.stat(31), 0)  # A crouch never drops through.

    def test_a_crouch_on_a_platform_waits_for_an_old_down_tilt(self):
        # Game & Watch and Luigi get to run on Battlefield's platforms, so they
        # crouch there: never dropping through, and still dashing out.
        for character in (GAME_AND_WATCH, LUIGI):
            with self.subTest(character=character):
                p = self.moving(RUN, character, 0, line=LEFT_PLATFORM, x=-38.8, frames=600)
                self.assertGreaterEqual(p.stat(29), 10)
                self.assertGreaterEqual(p.stat(30), p.stat(29) - 1)
                self.assertEqual((p.stat(31), p.stat(1), p.stat(5)), (0, 0, 0))

    def test_a_cpu_spawned_facing_the_edge_heads_back_first(self):
        for move in (WALK, RUN, DASH, ROLL):
            with self.subTest(move=move):
                p = self.moving(move, FOX, 0, line=MAIN_RIGHT, x=60, direction=1, frames=200)
                self.assert_stays_on(p, MAIN_LEFT)

    def test_final_destination_runs_end_to_end(self):
        for move in (WALK, RUN, DASH, ROLL):
            with self.subTest(move=move):
                p = self.moving(move, FOX, 0, x=0, frames=900, stage=FINAL_DESTINATION)
                self.assertEqual(p.stat(1), 0)
                self.assertLess(p.stat(13) / 1000, -FD_EDGE + 45)
                self.assertGreater(p.stat(14) / 1000, FD_EDGE - 45)

    def test_a_standing_cpu_presses_nothing(self):
        p = self.moving(STAND, FOX, 0, frames=120)
        self.assertEqual((p.stat(9), p.stat(13), p.stat(14)), (0, -20000, -20000))

    def test_a_shielding_cpu_holds_shield_that_never_runs_out(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsShield', 1)
        p.run(20)
        self.assertEqual(p.info(20), ASID_GUARD)
        self.assertTrue(p.info(10) & PAD_TRIGGER_R)
        p.m.call('TestGrabsShieldHealth', 5)
        p.run(1)
        self.assertEqual(p.info(15), 60)
        self.assertEqual((p.stat(13), p.stat(14)), (-20000, -20000))  # It doesn't go anywhere.

    def test_a_hit_on_the_shield_keeps_the_cpu_where_it_is(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsShield', 1)
        p.run(20)
        p.set_state(ASID_GUARDSETOFF, hitlag=6)
        p.run(30)
        # Shield stun and its hitlag are the CPU's own: no respawn, no count,
        # and it's back in shield.
        self.assertEqual((p.info(20), p.info(0)), (ASID_GUARD, 0))
        self.assertEqual(p.spot()[:3], (-20.0, 0.0, MAIN_LEFT))

    def test_a_spotdodging_cpu_spotdodges_again_the_frame_each_one_ends(self):
        for character in (FOX, MARTH):
            with self.subTest(character=character):
                p = Probe(character=character)
                p.place(-20, MAIN_LEFT, STAND, 1)
                p.m.call('TestGrabsStance', STAND_SPOTDODGE)
                p.run(1)  # Straight out of Wait, R and a fresh down at once.
                self.assertEqual((p.info(20), p.stat(44)), (ASID_ESCAPE, 1))
                p.run(SPOTDODGE_LEN * 10 - 1)
                # One every SPOTDODGE_LEN frames: none waits in Wait.
                self.assertEqual((p.stat(44), p.stat(45)), (10, 0))
                self.assertTrue(p.info(10) & PAD_TRIGGER_R)
                self.assertEqual(p.info(15), 60)  # The shield it holds R for stays full.
                # Its own state: no grab window, no count, and it stays where it is.
                self.assertEqual((p.info(21), p.info(0)), (0, 0))
                self.assertEqual((p.stat(13), p.stat(14)), (-20000, -20000))

    def test_a_spotdodging_cpu_lets_the_stick_go_through_each_spotdodge(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsStance', STAND_SPOTDODGE)
        p.run(1)
        for _ in range(SPOTDODGE_LEN - 1):
            p.run(1)
            self.assertEqual((p.info(20), p.info(29)), (ASID_ESCAPE, 0))

    def test_a_hit_on_a_spotdodging_cpus_shield_keeps_it_spotdodging_where_it_is(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsStance', STAND_SPOTDODGE)
        p.run(SPOTDODGE_LEN + 2)
        p.set_state(ASID_GUARDSETOFF, hitlag=6)
        dodges = p.stat(44)
        for _ in range(30):
            p.run(1)
            if p.stat(44) > dodges: break
            self.assertIn(p.info(20), (ASID_GUARDSETOFF, ASID_GUARD))
        # Out of shield stun, back in shield with R held, the next spotdodge comes at once.
        self.assertEqual((p.info(20), p.stat(44)), (ASID_ESCAPE, dodges + 1))
        self.assertEqual((p.info(21), p.info(0)), (0, 0))
        self.assertEqual(p.spot()[:3], (-20.0, 0.0, MAIN_LEFT))

    def test_a_spotdodging_cpu_can_be_grabbed(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsStance', STAND_SPOTDODGE)
        p.run(SPOTDODGE_LEN - 3)  # The spotdodge's end.
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(0), p.info(2)), (1, 1))

    def test_a_cpu_that_appears_standing_with_spotdodge_on_spotdodges(self):
        p = Probe(prefs={FREE_PRACTICE: 1, MOVEMENT: MOVEMENT_STILL, STANDING: STAND_SPOTDODGE})
        p.run(SPOTDODGE_LEN * 3)
        self.assertEqual((p.info(19), p.m.call('TestGrabsSpot', 3)), (STAND_SPOTDODGE, STAND))
        self.assertGreaterEqual(p.stat(44), 2)


class GrabCountTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def start(self, **kwargs):
        p = Probe(**kwargs)
        p.place(-20, MAIN_LEFT, STAND, 1)
        return p

    def test_a_grab_counts_once_and_the_throw_sends_the_cpu_somewhere_else(self):
        p = self.start()
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(0), p.info(2)), (1, 1))
        for state, frames in ((ASID_CAPTUREWAITHI, 30), (ASID_THROWNF, 10)):
            p.set_state(state)
            p.run(frames)
            self.assertEqual((p.info(0), p.state()), (1, state))
        self.assertEqual(p.info(11), 0)  # No mashing out.
        p.m.call('TestGrabsPercent', 9)
        p.set_state(ASID_DAMAGEFLYN, hitlag=3, air=1)
        p.run(2)
        self.assertEqual(p.state(), ASID_DAMAGEFLYN)  # Still in the throw's hitlag.
        p.run(1)
        self.assertEqual((p.state(), p.info(2), p.info(3), p.info(0)), (ASID_WAIT, 0, 0, 1))
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual(p.info(0), 2)

    def test_a_hit_leaves_the_cpu_for_a_grab_then_sends_it_away_without_counting(self):
        p = Probe()
        p.place(-20, MAIN_LEFT, WALK, 1)
        p.run(30)
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        for frame in range(1, 4 + GRAB_WINDOW):  # The hitlag, then the window.
            if frame == 15:
                p.set_state(ASID_WAIT)  # Its hitstun is over: it stays, and doesn't walk on.
            p.run(1)
            self.assertEqual((p.info(21), p.info(10), p.info(11)), (1, 0, 0), frame)
        self.assertEqual(p.state(), ASID_WAIT)
        p.run(1)
        self.assertEqual((p.info(21), p.info(0)), (0, 0))  # Back somewhere else, uncounted.

    def test_a_grab_after_a_hit_counts_and_the_throw_sends_the_cpu_away(self):
        p = self.start()
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(4 + GRAB_WINDOW - 1)  # The window's last frame.
        self.assertEqual(p.state(), ASID_DAMAGEN1)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(0), p.info(2)), (1, 1))
        p.set_state(ASID_DAMAGEFLYN, hitlag=3, air=1)  # The throw.
        p.run(2)
        self.assertEqual(p.state(), ASID_DAMAGEFLYN)
        p.run(1)
        self.assertEqual((p.state(), p.info(21), p.info(0)), (ASID_WAIT, 0, 1))

    def test_each_new_hit_starts_the_window_over(self):
        p = self.start()
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(4 + GRAB_WINDOW - 5)
        p.set_state(ASID_DAMAGEN2, hitlag=4)  # Five frames before the first window would end.
        p.run(4 + GRAB_WINDOW - 1)
        self.assertEqual((p.state(), p.info(21)), (ASID_DAMAGEN2, 1))
        p.run(1)
        self.assertEqual((p.state(), p.info(21), p.info(0)), (ASID_WAIT, 0, 0))

    def test_a_knockdown_sends_the_cpu_away_at_once(self):
        p = self.start()
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(10)
        p.set_state(ASID_DOWNBOUNDU)
        p.run(1)
        self.assertEqual((p.state(), p.info(21), p.info(0)), (ASID_WAIT, 0, 0))

    def test_a_hit_off_the_stage_still_comes_back_at_once(self):
        # Hit mode too: only a juggle, after the throw, gets JUGGLE_OFF_STAGE.
        for prefs in ({}, {FREE_PRACTICE: 1, SUCCESS: HIT}):
            with self.subTest(prefs=prefs):
                p = self.start(prefs=prefs)
                p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)
                p.m.call('TestGrabsMoveCPU', -90000, 20000)
                p.run(3)
                self.assertEqual(p.state(), ASID_DAMAGEFLYN)  # Hitlag.
                p.run(1)
                self.assertEqual((p.state(), p.info(21)), (ASID_WAIT, 0))

    def test_a_command_grab_plays_out_without_counting(self):
        p = self.start()
        p.set_state(ASID_CAPTURECAPTAIN)
        p.run(20)
        self.assertEqual((p.state(), p.info(0)), (ASID_CAPTURECAPTAIN, 0))
        p.set_state(ASID_DAMAGEFLYN, air=1)
        p.run(1)
        self.assertEqual((p.state(), p.info(0)), (ASID_WAIT, 0))

    def test_a_cpu_off_the_stage_comes_back(self):
        p = self.start()
        p.set_state(ASID_FALL, air=1)
        p.m.call('TestGrabsMoveCPU', -90000, -20000)
        p.run(1)
        self.assertEqual(p.state(), ASID_WAIT)
        x, y, line, *_ = p.spot()
        self.assertIn(line, FLOORS)

    def test_a_fall_onto_a_lower_floor_keeps_moving(self):
        p = self.start()
        p.set_state(ASID_FALL, air=1)
        p.m.call('TestGrabsMoveCPU', -40000, 10000)
        p.run(20)
        self.assertEqual((p.info(0), p.spot()[0]), (0, -40))

    def test_the_timed_minute_saves_a_new_best(self):
        p = self.start(prefs={BEST: 4})
        p.m.call('TestGrabsClock', 3600, 9)
        p.run(1)
        self.assertEqual((p.info(5), p.pref(BEST), p.info(6), p.info(7)), (1, 9, 325, 1))

    def test_the_timed_minute_keeps_a_higher_best(self):
        p = self.start(prefs={BEST: 12})
        p.m.call('TestGrabsClock', 3600, 9)
        p.run(1)
        self.assertEqual((p.info(5), p.pref(BEST), p.info(6), p.info(7)), (1, 12, 324, 0))

    def test_a_best_past_six_bits_saves_as_the_most_it_holds(self):
        p = self.start()
        p.m.call('TestGrabsClock', 3600, 300)
        p.run(1)
        self.assertEqual(p.pref(BEST), 63)

    def test_free_practice_never_ends(self):
        p = self.start(prefs={FREE_PRACTICE: 1})
        p.m.call('TestGrabsClock', 3600, 9)
        p.run(1)
        self.assertEqual((p.info(5), p.pref(BEST)), (0, 0))

    def test_a_cpu_nana_sits_out(self):
        p = Probe(follower=True)
        p.run(2)
        self.assertEqual(p.info(13), ASID_SLEEP)
        self.assertEqual(p.info(14), -999)


class GrabHitModeTests(unittest.TestCase):
    """Success Criteria Hit: a grab counts once a hit follows its throw."""
    @classmethod
    def setUpClass(cls): build()

    def thrown(self, timed=False, high=False):
        p = Probe(prefs={SUCCESS: HIT} if timed else {FREE_PRACTICE: 1, SUCCESS: HIT})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        p.set_state(ASID_THROWNF)
        p.run(10)
        p.set_state(ASID_DAMAGEFLYN, air=1)  # The throw lets go.
        if high:
            p.m.call('TestGrabsMoveCPU', -20000, 200000)
        p.run(1)
        return p

    def hit(self, p, hitlag=4):
        p.set_state(ASID_DAMAGEFLYN, hitlag=hitlag, air=1)
        p.run(1)

    def test_the_grab_and_throw_alone_dont_count_and_the_cpu_stays_up(self):
        p = self.thrown(high=True)
        self.assertEqual((p.info(0), p.info(22), p.state(), p.info(23)), (0, 0, ASID_DAMAGEFLYN, 1))

    def test_the_first_hit_counts_once_and_every_hit_adds_to_the_hits(self):
        p = self.thrown(high=True)
        self.hit(p)
        self.assertEqual((p.info(0), p.info(22)), (1, 1))
        p.run(20)
        for hits in (2, 3):
            self.hit(p)
            p.run(20)
            self.assertEqual((p.info(0), p.info(22), p.state()), (1, hits, ASID_DAMAGEFLYN))
        # A hit landing during another's hitlag is a hit too.
        self.hit(p, hitlag=8)
        p.run(3)
        self.hit(p, hitlag=8)
        self.assertEqual((p.info(0), p.info(22)), (1, 5))

    def test_hitlag_running_down_isnt_a_new_hit(self):
        p = self.thrown(high=True)
        self.hit(p, hitlag=10)
        p.run(15)
        self.assertEqual(p.info(22), 1)

    def test_the_juggle_lasts_half_a_second_once_the_cpu_could_act_landed_or_not(self):
        # Out of hitstun without tumbling, high up: it would fall for over a second.
        p = self.thrown(high=True)
        p.set_state(ASID_FALL, air=1)
        p.run(GRAB_WINDOW - 1)  # (The thrown CPU could act from the frame after the throw.)
        self.assertEqual((p.state(), p.info(23), p.info(33)), (ASID_FALL, 1, GRAB_WINDOW))
        p.run(1)
        self.assertEqual((p.state(), p.info(21), p.info(23), p.info(0)), (ASID_WAIT, 0, 0, 0))
        # A CPU that lands first gets no more for it: the count runs through its landing.
        p = self.thrown()
        p.set_state(ASID_FALL, air=1)
        p.run(5)
        self.assertEqual(p.state(), ASID_WAIT)  # Landed, on its feet.
        p.run(GRAB_WINDOW - 6)
        self.assertEqual((p.info(23), p.info(33)), (1, GRAB_WINDOW))
        p.run(1)
        self.assertEqual((p.info(23), p.info(0)), (0, 0))

    def test_a_hit_on_the_ground_starts_its_window_over(self):
        p = self.thrown()
        p.run(5)  # Landed.
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(3 + GRAB_WINDOW)
        self.assertEqual((p.state(), p.info(0), p.info(22)), (ASID_DAMAGEN1, 1, 1))
        p.run(1)
        self.assertEqual((p.state(), p.info(23), p.info(0)), (ASID_WAIT, 0, 1))

    def test_a_knockdown_doesnt_end_the_juggle(self):
        p = self.thrown()
        self.hit(p)
        p.run(4)
        p.m.call('TestGrabsDownBound')
        p.run(1)
        # A tech chase: it stays down, for its getup (GrabTechChaseTests).
        self.assertEqual((p.state(), p.info(23), p.info(24), p.info(0), p.info(22)), (ASID_DOWNBOUNDU, 1, 1, 1, 1))

    def test_a_cpu_knocked_off_the_top_comes_back_at_once(self):
        for state in range(ASID_DEADUP, ASID_DEADUPFALLHITCAMERAICE + 1):  # Star and screen KOs.
            with self.subTest(state=state):
                p = self.thrown(high=True)
                self.hit(p)  # Up air, say: it counts,
                p.run(5)
                self.assertEqual((p.state(), p.info(23)), (ASID_DAMAGEFLYN, 1))
                p.set_state(state, air=1)
                p.run(1)  # and the next CPU is out.
                self.assertEqual((p.state(), p.info(23), p.info(0), p.info(22)), (ASID_WAIT, 0, 1, 1))
                x, y, line, *_ = p.spot()
                self.assertIn(line, FLOORS)

    def test_a_throw_off_the_top_comes_back_at_once_too(self):
        p = self.thrown(high=True)
        p.set_state(ASID_DEADUPSTAR, air=1)
        p.run(1)
        self.assertEqual((p.state(), p.info(23), p.info(0), p.info(22)), (ASID_WAIT, 0, 0, 0))

    def test_a_hit_off_the_top_comes_back_at_once_in_any_mode(self):
        for prefs in ({}, {FREE_PRACTICE: 1}, {FREE_PRACTICE: 1, SUCCESS: HIT}):
            with self.subTest(prefs=prefs):
                p = Probe(prefs=prefs)
                p.place(-20, MAIN_LEFT, STAND, 1)
                p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)  # A hit before any grab,
                p.m.call('TestGrabsMoveCPU', -20000, 100000)
                p.run(10)
                self.assertEqual((p.state(), p.info(21)), (ASID_DAMAGEFLYN, 1))
                p.set_state(ASID_DEADUPFALL, air=1)  # off the top.
                p.run(1)
                self.assertEqual((p.state(), p.info(21), p.info(0)), (ASID_WAIT, 0, 0))

    def test_a_juggle_has_room_off_the_stage_for_a_follow_up(self):
        # Past each end of the ground, and below it, short of JUGGLE_OFF_STAGE.
        for x, y in ((-EDGE - JUGGLE_OFF_STAGE + 2, 20), (EDGE + JUGGLE_OFF_STAGE - 2, 20),
                     (-EDGE - 20, -JUGGLE_OFF_STAGE + 2)):
            with self.subTest(x=x, y=y):
                p = self.thrown(high=True)
                p.m.call('TestGrabsMoveCPU', int(x * 1000), int(y * 1000))
                p.run(1)
                self.assertEqual((p.state(), p.info(23)), (ASID_DAMAGEFLYN, 1))
                self.hit(p)  # A bair out there counts.
                self.assertEqual((p.state(), p.info(23), p.info(0), p.info(22)), (ASID_DAMAGEFLYN, 1, 1, 1))

    def test_a_cpu_thrown_past_the_juggles_room_comes_back(self):
        for x, y in ((-EDGE - JUGGLE_OFF_STAGE - 2, 20), (EDGE + JUGGLE_OFF_STAGE + 2, 20),
                     (-EDGE - 20, -JUGGLE_OFF_STAGE - 2)):
            with self.subTest(x=x, y=y):
                p = self.thrown(high=True)
                p.m.call('TestGrabsMoveCPU', int(x * 1000), int(y * 1000))
                p.run(1)
                self.assertEqual((p.state(), p.info(23)), (ASID_WAIT, 0))

    def test_the_cpu_presses_nothing_while_its_juggled(self):
        p = self.thrown(high=True)
        for _ in range(20):
            p.run(1)
            self.assertEqual((p.info(10), p.info(11)), (0, 0))

    def test_hits_before_the_grab_dont_count(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(10)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(0), p.info(22), p.info(21)), (0, 0, 0))

    def test_timed_runs_count_throws(self):
        p = self.thrown(timed=True)
        self.assertEqual((p.info(0), p.state()), (1, ASID_WAIT))

    def test_a_command_grab_still_sends_the_cpu_away(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.set_state(ASID_CAPTURECAPTAIN)
        p.run(5)
        p.set_state(ASID_DAMAGEFLYN, air=1)
        p.run(1)
        self.assertEqual((p.state(), p.info(0), p.info(23)), (ASID_WAIT, 0, 0))


def juggled(landing=None, getup=-1, x=10, height=30, you=-40, facing=1, di=DI_NONE, prefs=None):
    """Hit mode: grabbed, thrown, and falling in knockback onto open ground
    (under the top platform's right half), with its landing and a missed
    tech's getup picked, or (None, -1) left to the event, Trajectory DI and
    any other preferences."""
    p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, DI: di, **(prefs or {})})
    p.place(-20, MAIN_LEFT, STAND, 1)
    p.set_state(ASID_CAPTUREPULLEDHI)
    p.run(1)
    p.set_state(ASID_THROWNF)
    p.run(10)
    p.set_state(ASID_DAMAGEFLYN, air=1)
    p.m.call('TestGrabsMoveCPU', int(x * 1000), int(height * 1000))
    p.m.call('TestGrabsHuman', int(you * 1000))
    p.m.call('TestGrabsFace', facing)
    p.run(1)
    if landing is not None:
        p.m.call('TestGrabsPlan', landing, getup)
    p.m.call('TestGrabsResetStats')
    return p


class GrabTechChaseTests(unittest.TestCase):
    """Hit mode's juggle: a knockback landing techs or misses with Techchase's
    Tyro setting's chances, and the CPU stays for its tech or getup."""
    @classmethod
    def setUpClass(cls): build()

    def land(self, p):
        frames = 0
        while p.state() == ASID_DAMAGEFLYN:
            p.run(1)
            frames += 1
            self.assertLess(frames, 200)
        return frames

    def chase(self, p):
        """Lands, then runs out the tech or the getup: the frames it stayed."""
        self.land(p)
        p.run(1)  # The event's think sees the landing.
        frames = 1
        while p.info(24):
            self.assertEqual(p.info(23), 1)
            p.run(1)
            frames += 1
            self.assertLess(frames, 400)
        return frames

    def run_out_late(self, p):
        """Up again and unhit, the CPU could act: half a second of it, pulsing
        red, then it's back somewhere else, uncounted."""
        self.assertEqual((p.state(), p.info(23), p.info(33), p.info(34)), (ASID_WAIT, 1, 1, 1))
        p.run(GRAB_WINDOW - 1)
        self.assertEqual((p.state(), p.info(23), p.info(33), p.info(34)), (ASID_WAIT, 1, GRAB_WINDOW, 1))
        p.run(1)
        self.assertEqual((p.state(), p.info(23), p.info(33), p.info(34)), (ASID_WAIT, 0, 0, 0))
        self.assertEqual((p.info(0), p.info(22)), (0, 0))

    def test_the_landings_and_getups_follow_techchases_tyro_setting(self):
        p = Probe()
        landings = [p.m.call('TestGrabsPick', 0, roll) for roll in range(100)]
        self.assertEqual([landings.count(i) for i in range(4)], [60, 15, 15, 10])
        getups = [p.m.call('TestGrabsPick', 1, roll) for roll in range(100)]
        self.assertEqual([getups.count(i) for i in range(4)], [25, 25, 25, 25])

    def test_each_flight_picks_its_landing_once_and_each_hit_picks_again(self):
        p = juggled()
        picks = set()
        while p.state() == ASID_DAMAGEFLYN:
            picks.add(p.info(25))
            p.run(1)
        self.assertEqual(len(picks), 1)
        self.assertIn(picks.pop(), range(4))
        # Hit after hit, high up: each picks anew, with the Tyro setting's chances.
        p = juggled(height=3000)
        picks = []
        for _ in range(400):
            p.set_state(ASID_DAMAGEFLYN, hitlag=2, air=1)
            p.run(1)
            picks.append(p.info(25))
            p.run(2)  # Its hitlag runs out.
        self.assertEqual(p.info(22), 400)
        for landing, chance in zip(range(4), (.6, .15, .15, .1)):
            self.assertAlmostEqual(picks.count(landing) / len(picks), chance, delta=.06)

    def test_each_landing_techs_as_picked_and_the_cpu_stays_for_it(self):
        for you in (-40, 60):
            for facing in (1, -1):
                away = 1 if 10 > you else -1
                for landing in (IN_PLACE, AWAY, TOWARD, MISS):
                    with self.subTest(you=you, facing=facing, landing=landing):
                        p = juggled(landing, you=you, facing=facing)
                        frames = self.chase(p)
                        first, moved = p.stat(32), p.stat(33) / 1000
                        if landing == IN_PLACE:
                            self.assertEqual((first, moved), (ASID_PASSIVE, 0))
                        elif landing == MISS:
                            self.assertEqual(first, ASID_DOWNBOUNDU)
                        else:
                            self.assertIn(first, (ASID_PASSIVESTANDF, ASID_PASSIVESTANDB))
                            self.assertGreater(moved * (away if landing == AWAY else -away), 10)
                        self.assertGreaterEqual(frames, 26)  # The whole tech or getup.
                        self.run_out_late(p)

    def test_a_missed_tech_gets_up_as_picked_right_away(self):
        for facing in (1, -1):
            for getup in (STAND_UP, ROLL_AWAY, ROLL_TOWARD, GETUP_ATTACK):
                with self.subTest(facing=facing, getup=getup):
                    p = juggled(MISS, getup, facing=facing)
                    frames = self.chase(p)
                    state, moved = p.stat(34), p.stat(33) / 1000
                    if getup == STAND_UP:
                        self.assertEqual(state, ASID_DOWNSTANDU)
                    elif getup == GETUP_ATTACK:
                        self.assertEqual(state, ASID_DOWNATTACKU)
                    else:
                        self.assertIn(state, (ASID_DOWNFOWARDU, ASID_DOWNBACKU))
                        self.assertGreater(moved * (1 if getup == ROLL_AWAY else -1), 10)  # You're on the left.
                    self.assertLessEqual(frames, 26 + 30 + 3)  # DownBound, then the getup.
                    self.run_out_late(p)

    def test_a_missed_tech_picks_its_getup_as_it_lands(self):
        p = juggled(MISS)
        self.land(p)
        p.run(1)
        self.assertIn(p.info(26), range(4))

    def test_the_tech_reads_l_r_as_pressed_and_a_missed_tech_as_never(self):
        for landing in (IN_PLACE, AWAY, TOWARD, MISS):
            with self.subTest(landing=landing):
                p = juggled(landing)
                p.run(1)
                # The input proc counts the frame since the press.
                expect = (255,) if landing == MISS else (TECH_PRESS_AGO + 1, 255)
                self.assertEqual((p.info(27), p.info(28))[:len(expect)], expect)

    def test_a_tech_rolls_stick_goes_out_only_as_it_lands(self):
        for landing, stick in ((AWAY, TECH_STICK), (TOWARD, -TECH_STICK), (IN_PLACE, 0), (MISS, 0)):
            with self.subTest(landing=landing):
                p = juggled(landing, height=40)
                sticks = []
                while p.state() == ASID_DAMAGEFLYN:
                    p.run(1)
                    sticks.append(p.info(11))
                held = [i for i, s in enumerate(sticks) if s]
                if not stick:
                    self.assertEqual(held, [])
                    continue
                # Nothing on the way down, then away from you (on the left) or toward
                # you for its last frames, right through the landing.
                self.assertEqual({sticks[i] for i in held}, {stick})
                self.assertEqual(held, list(range(len(sticks) - len(held), len(sticks))))
                self.assertLessEqual(len(held), LAND_FRAMES + 1)

    def test_a_tech_rolls_stick_stays_out_in_hitstun_but_never_in_hitlag(self):
        p = juggled(AWAY, height=3000)
        p.m.call('TestGrabsFall', 0, 1)  # In hitstun, which doesn't drift.
        p.run(1)
        self.assertEqual(p.info(11), TECH_STICK)
        p.set_state(ASID_DAMAGEFLYN, hitlag=5, air=1)  # Another hit,
        p.m.call('TestGrabsFall', 0, 1)
        p.run(1)
        p.m.call('TestGrabsPlan', AWAY, -1)  # with the same landing picked.
        sticks = [p.info(11)]
        for _ in range(4):
            p.run(1)
            sticks.append(p.info(11))
        self.assertEqual(sticks, [0, 0, 0, 0, TECH_STICK])  # Its hitlag, then out again.

    def test_a_hit_on_the_tech_or_the_knockdown_counts_and_the_juggle_goes_on(self):
        for landing in (IN_PLACE, MISS):
            with self.subTest(landing=landing):
                p = juggled(landing)
                self.land(p)
                p.run(10)  # Partway into the tech, or still down.
                self.assertEqual(p.info(24), 1)
                p.set_state(ASID_DAMAGEN1, hitlag=4)
                p.run(1)
                self.assertEqual((p.info(0), p.info(22), p.info(24), p.info(23), p.info(25)), (1, 1, 0, 1, -1))
                p.run(2 + GRAB_WINDOW)  # Then the window, as after any hit on the ground.
                self.assertEqual((p.state(), p.info(23)), (ASID_DAMAGEN1, 1))
                p.run(1)
                self.assertEqual((p.state(), p.info(23), p.info(0)), (ASID_WAIT, 0, 1))

    def test_a_hit_on_a_cpu_lying_down_counts_and_keeps_the_chase(self):
        p = juggled(MISS)
        self.land(p)
        p.set_state(ASID_DOWNDAMAGEU, hitlag=4)  # A jab that keeps it down.
        p.run(1)
        self.assertEqual((p.info(0), p.info(22), p.info(24), p.info(23)), (1, 1, 1, 1))

    def test_a_tech_regrabbed_starts_the_juggle_over_at_its_throw(self):
        p = juggled(IN_PLACE)
        self.land(p)
        p.run(30)  # The tech's end, which a grab can catch.
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(23), p.info(24), p.info(0)), (0, 0, 0))
        p.set_state(ASID_THROWNF)
        p.run(10)
        p.set_state(ASID_DAMAGEFLYN, hitlag=3, air=1)  # Its throw lets go, with hitlag:
        p.m.call('TestGrabsMoveCPU', 10000, 30000)
        p.run(1)
        self.assertEqual((p.info(23), p.info(22), p.info(0)), (1, 0, 0))  # not a hit.
        self.assertIn(p.info(25), range(4))  # A new landing.

    def test_throw_mode_and_hits_before_a_grab_never_tech(self):
        for prefs in ({}, {FREE_PRACTICE: 1}, {FREE_PRACTICE: 1, SUCCESS: HIT}):
            with self.subTest(prefs=prefs):
                p = Probe(prefs=prefs)
                p.place(10, MAIN_RIGHT, STAND, 1)
                p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)  # Hit, not grabbed.
                p.m.call('TestGrabsMoveCPU', 10000, 20000)
                p.m.call('TestGrabsResetStats')
                while p.state() == ASID_DAMAGEFLYN:
                    p.run(1)
                    self.assertEqual((p.info(11), p.info(27)), (0, 255))
                self.assertEqual(p.stat(32), ASID_DOWNBOUNDU)  # Knocked down,
                p.run(1)
                self.assertEqual((p.state(), p.info(21)), (ASID_WAIT, 0))  # and sent away at once.


def lab_tdi(launch_angle, toward, inward):
    """The Training Lab's Inwards or Outwards stick (CPUOnHit in lab.c): the
    launch's angle turned 90 degrees, by whether it goes up or down and which
    side, `toward` (-1 or 1), DIing inwards leans to."""
    launch_angle %= 2 * math.pi
    turn = math.pi / 2 * toward
    if launch_angle <= math.pi:
        angle = launch_angle - turn if inward else launch_angle + turn
    else:
        angle = launch_angle + turn if inward else launch_angle - turn
    return int(math.cos(angle) * 127), int(math.sin(angle) * 127)


def lab_throw_launch(state, facing, degrees, cpu_facing):
    """Where the Training Lab says a throw will go, and the side DIing inwards
    leans to: the throw hitbox's angle, the way the thrower faces, or back
    past 95 degrees; a back throw the way the CPU faces."""
    angle, reverse = math.radians(degrees), math.radians(95)
    if state != ASID_THROWB:
        if angle < reverse:
            toward = -facing
        else:
            toward, angle = facing, math.pi - angle
    else:
        toward = cpu_facing
        if angle > reverse:
            angle = math.pi - angle
    return (angle if toward < 0 else math.pi - angle), toward


def game_di(kb, stick):
    """ftCo_8008E5A4: the knockback turned toward the stick's side of it by PlCo
    0x1A8 (18 degrees) times the square of the stick's part across it."""
    kx, ky = kb
    lx, ly = stick[0] / 127, stick[1] / 127
    across = (ky * lx - kx * ly) ** 2 / (kx * kx + ky * ky)
    if kx * ly - ky * lx < 0:
        across = -across
    angle = math.atan2(ky, kx) + math.radians(18) * across
    return math.hypot(kx, ky) * math.cos(angle), math.hypot(kx, ky) * math.sin(angle)


class GrabDITests(unittest.TestCase):
    """Hit mode's DI rows, the Training Lab's: CPU DI (None, Random,
    Inwards, Outwards, Natural) for each throw and hit, held through it, and for
    each hit Smash DI flicks (an amount and a direction) and the C-stick's ASDI.
    The probe reads them where the game does: DI as the throw lets go
    (TestGrabsRelease) and as the hitlag ends, from the stick of the last input
    proc, ASDI just before that from the C-stick or the stick, and Smash DI each
    hitlag frame from a flick."""
    @classmethod
    def setUpClass(cls): build()

    def stick(self, p): return p.info(11), p.info(29)  # cpu.lstickX and Y.
    def cstick(self, p): return p.info(37), p.info(38)
    def processed(self, p): return p.info(30), p.info(31)  # input.lstick, in the same units.
    def read(self, p): return p.stat(37), p.stat(38)  # The last stick the game DI'd with.
    def asdi(self, p): return p.stat(41), (p.stat(42), p.stat(43))  # How the last hitlag's end ASDI'd: 0, 1 stick, 2 C-stick.
    def sdi_way(self, p): return p.stat(39), p.stat(40)  # The last Smash DI's stick.

    def hit_mode(self, di=DI_NATURAL, prefs=None):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, DI: di, **(prefs or {})})
        p.place(-20, MAIN_LEFT, STAND, 1)
        return p

    def grab(self, p):
        """A standard grab: the stick stays out of the hold, where it would mash."""
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        p.set_state(ASID_CAPTUREWAITHI)
        for _ in range(5):
            p.run(1)
            self.assertEqual((self.stick(p), p.info(10)), ((0, 0), 0))

    def throw(self, p, state=ASID_THROWNF, frames=8):
        """Thrown for `frames`, then let go: the sticks held, and what the release read."""
        p.set_state(state)
        held = []
        for _ in range(frames):
            p.run(1)
            held.append(self.stick(p))
            self.assertEqual(self.processed(p), held[-1])  # What the input proc decodes.
            self.assertEqual(self.cstick(p), (0, 0))  # A throw has no ASDI.
        p.m.call('TestGrabsRelease')
        return held, self.read(p)

    def hit(self, p, hitlag=4, kb=(2, 2), air=1, state=ASID_DAMAGEFLYN):
        """A hit with this knockback, run out: each hitlag frame's stick, and
        what the game DI'd with as it ended."""
        p.set_state(state, hitlag=hitlag, air=air)
        p.m.call('TestGrabsKnockback', int(kb[0] * 1000), int(kb[1] * 1000))
        sticks = []
        for _ in range(hitlag - 1):  # The think sees hitlag - 1 frames of it.
            p.run(1)
            sticks.append(self.stick(p))
        reads = p.stat(36)
        p.run(1)
        self.assertEqual(p.stat(36), reads + 1)
        return sticks, self.read(p)

    def hits(self, p, count, hitlag=4):
        """`count` hits high in the air, each run out: the way each held."""
        ways = []
        for _ in range(count):
            p.set_state(ASID_DAMAGEFLYN, hitlag=hitlag, air=1)
            held = []
            for _ in range(hitlag - 1):
                p.run(1)
                held.append(self.stick(p))
                self.assertEqual(self.processed(p), held[-1])
            self.assertEqual(len(set(held)), 1)  # One way, held through the hitlag.
            reads = p.stat(36)
            p.run(1)  # The hitlag ends: the game DIs with what was held,
            self.assertEqual((p.stat(36), self.read(p)), (reads + 1, held[0]))
            self.assertNotIn(self.stick(p), DI_WAYS)  # and the stick is let go.
            ways.append(held[0])
        return ways

    def assertEvenly(self, ways, among=DI_WAYS, delta=.07):
        self.assertEqual(set(ways), among)
        for way in among:
            self.assertAlmostEqual(ways.count(way) / len(ways), 1 / len(among), delta=delta)

    def assertNear(self, stick, want):
        """Within a unit on each axis: the probe's trig isn't the game's."""
        self.assertTrue(all(abs(a - b) <= 1 for a, b in zip(stick, want)), (stick, want))

    # The rows -----------------------------------------------------------------

    def test_trajectory_di_has_the_labs_choices_saved_as_their_values(self):
        p = self.hit_mode(DI_NONE)
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_DI, i)) for i in range(7)], TDI_MENU)
        self.assertEqual((p.row(OPT_DI), p.row(OPT_DI, 2), p.row(OPT_DI, 3)), (0, 1, 7))  # None; OPTKIND_STRING.
        for choice in (4, 1, 5, 2, 6, 3, 0, 4):
            p.menu(OPT_DI, choice)
            self.assertEqual(p.pref(DI), TDI_SAVED[choice])
        # The next match's menu shows what was saved: CPU DI's old Random, 1, is Natural.
        for choice, saved in enumerate(TDI_SAVED):
            self.assertEqual(self.hit_mode(saved).row(OPT_DI), choice)
        self.assertEqual(self.hit_mode(7).row(OPT_DI), 0)  # No choice: None.  The Ambiguous two took 5 and 6.

    def test_smash_di_amount_direction_and_asdi_are_the_labs_and_saved(self):
        p = self.hit_mode()
        self.assertEqual([p.row(OPT_SDI_AMOUNT, key) for key in (0, 2, 3)], [0, 2, 8])  # 0 to 7; OPTKIND_INT.
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_SDI_DIR, i)) for i in range(8)], SDI_MENU)
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_ASDI, i)) for i in range(7)], ASDI_MENU)
        self.assertEqual((p.row(OPT_SDI_DIR), p.row(OPT_ASDI)), (SDI_AUTO, ASDI_AUTO))
        for row, pref, values in ((OPT_SDI_AMOUNT, SDI_AMOUNT, (7, 3, 0)),
                                  (OPT_SDI_DIR, SDI_DIR, (SDI_DOWN, SDI_RANDOM, SDI_AUTO)),
                                  (OPT_ASDI, ASDI, (ASDI_DOWN, ASDI_AWAY, ASDI_AUTO))):
            for value in values:
                p.menu(row, value)
                self.assertEqual(p.pref(pref), value)
        p = self.hit_mode(prefs={SDI_AMOUNT: 5, SDI_DIR: SDI_LEFT, ASDI: ASDI_UP})
        self.assertEqual([p.row(row) for row in (OPT_SDI_AMOUNT, OPT_SDI_DIR, OPT_ASDI)], [5, SDI_LEFT, ASDI_UP])

    def test_the_di_rows_are_greyed_out_but_in_hit_mode_and_the_direction_without_smash_di(self):
        greyed = lambda p: [p.row(row, 1) for row in (OPT_DI, OPT_SDI_AMOUNT, OPT_SDI_DIR, OPT_ASDI)]
        self.assertEqual(greyed(Probe(prefs={SUCCESS: HIT, DI: DI_NATURAL, SDI_AMOUNT: 3})), [1] * 4)  # Timed runs.
        p = Probe(prefs={FREE_PRACTICE: 1, SDI_AMOUNT: 3})
        self.assertEqual(greyed(p), [1] * 4)  # Throw.
        p.menu(OPT_SUCCESS, HIT)
        self.assertEqual(greyed(p), [0] * 4)
        p.menu(OPT_SDI_AMOUNT, 0)  # No Smash DI: its direction does nothing.
        self.assertEqual(greyed(p), [0, 0, 1, 0])
        p.menu(OPT_SDI_AMOUNT, 1)
        self.assertEqual(greyed(p), [0] * 4)
        p.menu(OPT_SUCCESS, THROW)
        self.assertEqual(greyed(p), [1] * 4)
        self.assertEqual(greyed(self.hit_mode()), [0, 0, 1, 0])  # From the save, with no Smash DI.

    # CPU DI ---------------------------------------------------------------------

    def test_natural_holds_one_way_through_each_throw_and_the_release_takes_it(self):
        p = self.hit_mode()
        ways = []
        for _ in range(240):
            self.grab(p)  # Each a regrab in the juggle, as a tech regrabbed is.
            held, read = self.throw(p)
            self.assertEqual(len(set(held)), 1)
            self.assertIn(held[0], DI_WAYS)
            self.assertEqual(read, held[0])
            ways.append(read)
            p.m.call('TestGrabsMoveCPU', -20000, 200000)
            p.run(1)
            self.assertEqual(self.stick(p), (0, 0))  # Let go, it holds nothing.
        self.assertIn(ways[0], DI_LEVEL_OR_UP)  # The first since it appeared.
        self.assertEvenly(ways[1:])

    def test_natural_never_dis_down_the_first_time_after_the_cpu_appears(self):
        p = self.hit_mode()
        firsts, seconds = [], []
        for _ in range(300):
            p.respawn()
            for ways in (firsts, seconds):  # A hit before any grab, and another after it.
                ways.append(self.hit(p, air=0, state=ASID_DAMAGEN1)[1])
        self.assertEvenly(firsts, DI_LEVEL_OR_UP, delta=.08)
        self.assertEvenly(seconds)

    def test_dks_cargo_throws_take_di_but_carrying_doesnt(self):
        p = self.hit_mode()
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        p.set_state(ASID_SHOULDEREDWAIT)  # Carried, where the stick would mash.
        for _ in range(5):
            p.run(1)
            self.assertEqual(self.stick(p), (0, 0))
        held, read = self.throw(p, ASID_THROWNFF)
        self.assertEqual((len(set(held)), read), (1, held[0]))
        self.assertIn(read, DI_WAYS)

    def test_natural_holds_one_way_through_each_hit_and_the_hitlags_end_takes_it(self):
        p = juggled(height=3000, di=DI_NATURAL)
        self.assertEvenly(self.hits(p, 240))
        self.assertEqual(p.stat(35), 0)  # Held all along, never a flick: never a Smash DI.

    def test_a_hit_during_anothers_hitlag_picks_again_without_a_smash_di(self):
        p = juggled(height=3000, di=DI_NATURAL)
        changed = 0
        for _ in range(60):
            p.set_state(ASID_DAMAGEFLYN, hitlag=8, air=1)
            p.run(2)
            first = self.stick(p)
            p.set_state(ASID_DAMAGEFLYN, hitlag=8, air=1)  # More hitlag than was left: a new hit.
            p.run(1)
            second = self.stick(p)
            self.assertIn(second, DI_WAYS)
            changed += first != second
            p.run(8)
        self.assertGreater(changed, 40)  # About 7 in 8 pick another way.
        self.assertEqual(p.stat(35), 0)

    def test_inwards_and_outwards_hold_the_stick_across_a_hits_knockback_as_the_lab_aims_it(self):
        for di, inward in ((DI_IN, True), (DI_OUT, False)):
            for you in (-40, 60):  # The CPU is at 10: you're on its left, or its right.
                toward = 1 if you > 10 else -1
                for kb in ((2, 2), (-2, 2), (3, -1), (-1, -3), (0, 3), (3, 0), (-3, 0), (0, -2)):
                    with self.subTest(inward=inward, you=you, kb=kb):
                        p = juggled(height=3000, you=you, di=di)
                        held, read = self.hit(p, kb=kb)
                        self.assertEqual((len(set(held)), read), (1, held[0]))
                        self.assertNear(read, lab_tdi(math.atan2(kb[1], kb[0]), toward, inward))
                        self.assertGreaterEqual(math.hypot(*read), 125)  # All the way, past ASDI's 0.7.
                        self.assertEqual(p.stat(35), 0)

    def test_the_games_di_sends_a_launch_away_from_you_less_far_inwards_and_farther_outwards(self):
        for you in (-40, 60):
            away = 1 if you < 10 else -1
            for kb in ((2 * away, 2), (2 * away, -2), (away, 3), (3 * away, 1)):
                with self.subTest(you=you, kb=kb):
                    sticks = {di: self.hit(juggled(height=3000, you=you, di=di), kb=kb)[1] for di in (DI_IN, DI_OUT)}
                    self.assertLess(game_di(kb, sticks[DI_IN])[0] * away, kb[0] * away)
                    self.assertGreater(game_di(kb, sticks[DI_OUT])[0] * away, kb[0] * away)

    def test_inwards_and_outwards_aim_a_throw_as_the_lab_does(self):
        throws = ((ASID_THROWF, 1, 45, -1), (ASID_THROWF, -1, 45, 1), (ASID_THROWHI, 1, 90, -1),
                  (ASID_THROWLW, -1, 70, 1),
                  (ASID_THROWLW, 1, 100, -1),  # Past 95 it goes back, as Marth's down throw does.
                  (ASID_THROWB, 1, 135, -1), (ASID_THROWB, -1, 45, 1), (ASID_THROWB, 1, 45, 1))
        for di, inward in ((DI_IN, True), (DI_OUT, False)):
            for state, facing, degrees, cpu_facing in throws:
                with self.subTest(inward=inward, state=state, facing=facing, degrees=degrees, cpu_facing=cpu_facing):
                    p = self.hit_mode(di)
                    p.m.call('TestGrabsThrower', state, facing, degrees, cpu_facing)
                    self.grab(p)
                    held, read = self.throw(p)
                    self.assertEqual((len(set(held)), read), (1, held[0]))
                    self.assertNear(read, lab_tdi(*lab_throw_launch(state, facing, degrees, cpu_facing), inward))

    def test_random_is_inwards_outwards_or_none_a_third_each(self):
        p = juggled(height=3000, di=DI_RANDOM)
        launch = math.atan2(2, 2)
        inward, outward = lab_tdi(launch, -1, True), lab_tdi(launch, -1, False)
        picks = []
        for _ in range(300):
            held, read = self.hit(p)
            self.assertEqual(len(set(held)), 1)
            near = lambda want: all(abs(a - b) <= 1 for a, b in zip(read, want))
            picks.append('in' if near(inward) else 'out' if near(outward) else 'none' if read == (0, 0) else read)
        for kind in ('in', 'out', 'none'):
            self.assertAlmostEqual(picks.count(kind) / len(picks), 1 / 3, delta=.08)

    def test_natural_takes_hits_before_the_grab_but_not_shield_hits(self):
        p = self.hit_mode()
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(1)
        way = self.stick(p)
        self.assertIn(way, DI_WAYS)
        p.run(3)
        self.assertEqual((self.read(p), p.stat(35)), (way, 0))
        p = self.hit_mode(prefs={SDI_AMOUNT: 7, SDI_DIR: SDI_UP, ASDI: ASDI_UP})
        p.m.call('TestGrabsShield', 1)
        p.run(20)
        p.set_state(ASID_GUARDSETOFF, hitlag=6)
        for _ in range(6):
            p.run(1)
            self.assertEqual((self.stick(p), self.cstick(p)), ((0, 0), (0, 0)))  # In shield, holding R and nothing else.
            self.assertTrue(p.info(10) & PAD_TRIGGER_R)
        self.assertEqual(p.stat(35), 0)

    def test_none_throw_mode_and_timed_runs_never_di(self):
        rows = {SDI_AMOUNT: 7, SDI_DIR: SDI_UP, ASDI: ASDI_UP}
        for prefs in ({FREE_PRACTICE: 1, SUCCESS: HIT, DI: DI_NONE},  # None.
                      {FREE_PRACTICE: 1, SUCCESS: THROW, DI: DI_NATURAL, **rows},  # Throw mode,
                      {SUCCESS: HIT, DI: DI_NATURAL, **rows}):  # and timed runs, whatever's saved.
            with self.subTest(prefs=prefs):
                p = Probe(prefs=prefs)
                p.place(-20, MAIN_LEFT, STAND, 1)
                p.set_state(ASID_DAMAGEN1, hitlag=4)  # A hit before the grab,
                for _ in range(4):
                    p.run(1)
                    self.assertEqual((self.stick(p), self.cstick(p)), ((0, 0), (0, 0)))
                self.assertEqual((p.stat(36), self.read(p), self.asdi(p), p.stat(35)), (1, (0, 0), (0, (0, 0)), 0))
                self.grab(p)  # and the throw.
                held, read = self.throw(p, ASID_THROWNHI)
                self.assertEqual((set(held), read), ({(0, 0)}, (0, 0)))

    def test_a_juggle_with_natural_di_still_techs_as_picked(self):
        for landing, stick in ((AWAY, TECH_STICK), (TOWARD, -TECH_STICK)):
            with self.subTest(landing=landing):
                p = juggled(landing, height=3000, di=DI_NATURAL)
                p.set_state(ASID_DAMAGEFLYN, hitlag=5, air=1)
                p.m.call('TestGrabsFall', 0, 1)  # In hitstun.
                p.run(1)
                p.m.call('TestGrabsPlan', landing, -1)
                sticks = [self.stick(p)]
                for _ in range(4):
                    p.run(1)
                    sticks.append(self.stick(p))
                self.assertEqual(len(set(sticks[:4])), 1)  # Its DI through the hitlag,
                self.assertIn(sticks[0], DI_WAYS)
                self.assertEqual(sticks[4], (stick, 0))  # then the tech roll's stick.

    # Smash DI -------------------------------------------------------------------

    def test_smash_di_flicks_every_other_hitlag_frame_up_to_its_amount_but_never_the_last(self):
        # The hitlag frames the think sees but the last take a flick: every other one, from the first.
        for amount, hitlag, flicks in ((1, 8, 1), (3, 8, 3), (7, 8, 3), (7, 6, 2), (2, 3, 1), (7, 13, 6), (0, 8, 0)):
            with self.subTest(amount=amount, hitlag=hitlag):
                p = juggled(height=3000, di=DI_NATURAL, prefs={SDI_AMOUNT: amount, SDI_DIR: SDI_UP})
                sticks, read = self.hit(p, hitlag=hitlag)
                self.assertIn(read, DI_WAYS)  # The last frame holds Trajectory DI, which the game takes.
                want, flicked = [], 0
                for frame in range(hitlag - 1):
                    if frame < hitlag - 2 and flicked < amount:
                        want.append((0, 127) if frame % 2 == 0 else (0, 0))
                        flicked += frame % 2 == 0
                    else:
                        want.append(read)
                self.assertEqual(sticks, want)
                self.assertEqual(p.stat(35), flicks)
                if flicks:
                    self.assertEqual(self.sdi_way(p), (0, 127))

    def test_smash_di_waits_a_frame_for_a_stick_still_out_as_the_hit_lands(self):
        p = juggled(height=3000, di=DI_NONE, prefs={SDI_AMOUNT: 2, SDI_DIR: SDI_RIGHT})
        p.m.call('TestGrabsLastStick', TECH_STICK, 0)  # A tech roll's stick, say.
        sticks, read = self.hit(p, hitlag=8)
        self.assertEqual(sticks, [(0, 0), (127, 0), (0, 0), (127, 0), (0, 0), (0, 0), (0, 0)])
        self.assertEqual((p.stat(35), read), (2, (0, 0)))  # Smash DI with no Trajectory DI: the lab's does too.

    def test_each_hit_takes_its_own_smash_di_even_during_anothers_hitlag(self):
        p = juggled(height=3000, di=DI_NONE, prefs={SDI_AMOUNT: 1, SDI_DIR: SDI_DOWN})
        p.set_state(ASID_DAMAGEFLYN, hitlag=8, air=1)
        p.run(2)  # Its flick, then nothing.
        self.assertEqual((p.stat(35), p.info(39)), (1, 0))
        p.set_state(ASID_DAMAGEFLYN, hitlag=8, air=1)  # More hitlag than was left: a new hit.
        p.run(1)
        self.assertEqual((p.stat(35), p.info(39), self.sdi_way(p)), (2, 0, (0, -127)))
        p.run(7)
        self.assertEqual(p.stat(35), 2)

    def test_smash_di_goes_the_way_its_direction_says(self):
        for you in (-40, 60):
            toward = 1 if you > 10 else -1
            for direction, way in ((SDI_AWAY, (-127 * toward, 0)), (SDI_TOWARD, (127 * toward, 0)),
                                   (SDI_LEFT, (-127, 0)), (SDI_RIGHT, (127, 0)), (SDI_UP, (0, 127)),
                                   (SDI_DOWN, (0, -127))):
                with self.subTest(you=you, direction=direction):
                    p = juggled(height=3000, you=you, prefs={SDI_AMOUNT: 1, SDI_DIR: direction})
                    self.hit(p)
                    self.assertEqual((p.stat(35), self.sdi_way(p)), (1, way))

    def test_auto_smash_di_follows_trajectory_di(self):
        p = juggled(height=3000, di=DI_IN, prefs={SDI_AMOUNT: 1})
        sticks, read = self.hit(p, hitlag=6)
        self.assertEqual((p.stat(35), self.sdi_way(p)), (1, read))
        self.assertEqual(sticks, [read] * 5)  # Its one flick, then the hold, which is no flick.
        p = juggled(height=3000, di=DI_NONE, prefs={SDI_AMOUNT: 7})
        self.hit(p, hitlag=8)
        self.assertEqual(p.stat(35), 0)  # No Trajectory DI to follow.

    def test_random_smash_di_goes_left_or_right_on_the_ground_and_any_way_in_the_air(self):
        p = self.hit_mode(DI_NONE, prefs={SDI_AMOUNT: 1, SDI_DIR: SDI_RANDOM})
        ground = []
        for _ in range(60):
            self.hit(p, air=0, state=ASID_DAMAGEN1)  # Hits before the grab, on the ground.
            ground.append(self.sdi_way(p))
        self.assertEqual(p.stat(35), 60)
        self.assertEqual(set(ground), {(127, 0), (-127, 0)})
        self.assertAlmostEqual(ground.count((127, 0)) / 60, .5, delta=.2)
        p = juggled(height=3000, prefs={SDI_AMOUNT: 1, SDI_DIR: SDI_RANDOM})
        air = []
        for _ in range(80):
            self.hit(p)
            air.append(self.sdi_way(p))
        self.assertEqual(p.stat(35), 80)
        for x, y in air:
            self.assertAlmostEqual(math.hypot(x, y), 127, delta=2)
        quarters = [sum(1 for x, y in air if (x >= 0) == right and (y >= 0) == up)
                    for right in (True, False) for up in (True, False)]
        self.assertTrue(all(count > 8 for count in quarters), quarters)
        self.assertGreater(len(set(air)), 60)

    # ASDI -------------------------------------------------------------------

    def test_asdi_holds_the_c_stick_through_the_hitlag_and_its_end_takes_it_over_the_stick(self):
        for you in (-40, 60):
            toward = 1 if you > 10 else -1
            for asdi, way in ((ASDI_AWAY, (-127 * toward, 0)), (ASDI_TOWARD, (127 * toward, 0)),
                              (ASDI_LEFT, (-127, 0)), (ASDI_RIGHT, (127, 0)), (ASDI_UP, (0, 127)),
                              (ASDI_DOWN, (0, -127))):
                with self.subTest(you=you, asdi=asdi):
                    p = juggled(height=3000, you=you, di=DI_NATURAL, prefs={ASDI: asdi})
                    p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)
                    for _ in range(3):
                        p.run(1)
                        self.assertEqual(self.cstick(p), way)
                    p.run(1)
                    self.assertEqual(self.asdi(p), (2, way))  # The C-stick's, though the stick is out too.
                    self.assertIn(self.read(p), DI_WAYS)  # Trajectory DI is still the stick's.
                    self.assertEqual(self.cstick(p), (0, 0))  # Let go after.

    def test_auto_asdi_leaves_it_to_trajectory_dis_stick(self):
        p = juggled(height=3000, di=DI_NATURAL)
        sticks, read = self.hit(p)
        self.assertEqual(self.asdi(p), (1, read))
        p = juggled(height=3000, di=DI_NONE)
        self.hit(p)
        self.assertEqual(self.asdi(p), (0, (0, 0)))

    def test_a_throw_holds_only_its_trajectory_di(self):
        p = self.hit_mode(prefs={SDI_AMOUNT: 7, SDI_DIR: SDI_UP, ASDI: ASDI_UP})
        self.grab(p)
        held, read = self.throw(p)  # No C-stick throughout,
        self.assertEqual((len(set(held)), read), (1, held[0]))
        self.assertEqual(p.stat(35), 0)  # and no Smash DI.


# Ambiguous DI (ambiguous_di.h), from the decomp with PlCo.dat's values ------------

AMBIGUOUS_PAST = 2  # How far past you Ambiguous Only lands.
FOX_FALL = (2300, 28000)  # Fox's gravity and fall speed, x 10000, for the CPU.
_plco = []


def plco_through_asdi():
    """PlCo.dat's common data through its ASDI terms (0x4BC), well inside the 0x814 of ftCommonData."""
    if not _plco:
        dat = iso_file("PlCo.dat")
        common = 32 + struct.unpack_from(">I", dat, dat_roots(dat)["ftLoadCommonData"])[0]
        _plco.append(dat[common:common + 0x500])
    return _plco[0]


def plco(offset):
    """A float of PlCo.dat's common data."""
    return struct.unpack_from('>f', plco_through_asdi(), offset)[0]


def stick_axis(value, deadzone_at):
    """A stick axis as the input proc reads it, past PlCo's deadzone (0x0 or 0x4), or 0."""
    axis = value / 127
    return 0 if abs(axis) <= plco(deadzone_at) else axis


def di_turn(kb, x, y):
    """ftCo_8008E5A4: the launch turned toward the stick's side by PlCo 0x1A8 degrees
    times the square of the stick's part across it."""
    kx, ky = kb
    length = kx * kx + ky * ky
    if (not x and not y) or length < .00001:
        return kb
    across = (ky * x - kx * y) ** 2 / length
    if kx * y - ky * x < 0:
        across = -across
    turn = math.radians(plco(0x1A8)) * across
    return kx * math.cos(turn) - ky * math.sin(turn), kx * math.sin(turn) + ky * math.cos(turn)


def flight_x(pos, kb, fall=FOX_FALL, floor=0.0):
    """Where a launch comes down to the floor: each frame gravity, down to the fall
    speed, then the knockback slows by PlCo 0x204 along its heading, then both move it."""
    gravity, terminal = fall[0] / 10000, fall[1] / 10000
    x, y = pos
    speed = math.hypot(*kb)
    ux, uy = (kb[0] / speed, kb[1] / speed) if speed else (0, 0)
    vy, above = 0, y >= floor
    for _ in range(2000):
        vy = max(vy - gravity, -terminal)
        speed = 0 if speed < plco(0x204) else speed - plco(0x204)
        dx, ny = ux * speed, y + uy * speed + vy
        if above and ny < floor:
            return x + dx * (y - floor) / (y - ny)
        x, y = x + dx, ny
        above = above or y >= floor
        if not speed:
            return x
    return x


def ambiguous_landing(pos, kb, stick, hit=True, cstick=(0, 0), fall=FOX_FALL, floor=0.0):
    """Where a launch lands with this stick: a hit's hitlag end ASDIs by PlCo 0x4BC,
    with the C-stick if it's PlCo 0x4B0 out, else with the stick if that is; then DI."""
    x, y = stick_axis(stick[0], 0x0), stick_axis(stick[1], 0x4)
    px, py = pos
    if hit:
        out = plco(0x4B0) ** 2
        cx, cy = cstick[0] / 127, cstick[1] / 127
        way = (cx, cy) if cx * cx + cy * cy >= out else (x, y) if x * x + y * y >= out else (0, 0)
        px, py = px + way[0] * plco(0x4BC), py + way[1] * plco(0x4BC)
    return flight_x((px, py), di_turn(kb, x, y), fall, floor)


def throw_speed(percent, pending, damage, growth, set_kb, base):
    """ftColl_80079AB0 for a throw (ftCo_800DDDE4): at the set throw weight PlCo 0x10C,
    with the throw's damage pending, times PlCo 0x100."""
    w = plco(0x10C) * plco(0xF4)
    if set_kb:
        inner = plco(0x118) * plco(0x110) + plco(0x114) * (plco(0x118) * set_kb)
    else:
        p = int(percent) + pending + damage
        inner = plco(0x110) * p + plco(0x114) * (int(damage) * p)
    kb = .01 * growth * (plco(0x11C) * ((plco(0xF8) - w * plco(0xF8) / (1 + w)) * inner) + plco(0x120)) + base
    return min(kb, plco(0x108)) * plco(0x100)


def install_knockback(p):
    """The game's knockback (ftColl_80079AB0) copied from the DOL, its r2 constants,
    and PlCo's common data, for the probe's Fighter_KnockbackCalculate."""
    m = p.m
    dol = (ROOT / 'build/Start.dol').read_bytes()
    def native(address, size):
        for i in range(18):
            offset, base, length = [struct.unpack_from('>I', dol, at + i * 4)[0] for at in (0, 0x48, 0x90)]
            if base <= address and address + size <= base + length:
                return dol[offset + address - base:offset + address - base + size]
        raise AssertionError('Native routine missing from DOL')
    address, size = 0x80079AB0, 0x1C0
    code = native(address, size)
    for i in range(0, size, 4):
        word = struct.unpack_from('>I', code, i)[0]
        op, base, displacement = word >> 26, word >> 16 & 31, word & 0xFFFF
        if op in (48, 50) and base == 2:  # lfs/lfd from r2's constants
            constant = R2 + displacement - (0x10000 if displacement & 0x8000 else 0)
            m.cpu.mem_write(constant, native(constant, 8 if op == 50 else 4))
    m.cpu.mem_write(address, code)
    m.cpu.reg_write(reg.UC_PPC_REG_2, R2)  # The probe itself uses neither (-msdata=none).
    m.cpu.reg_write(reg.UC_PPC_REG_13, R13)
    m.cpu.mem_write(m.symbols['knockback_native'], struct.pack('>I', address))
    use_plco(p)


def use_plco(p):
    """PlCo.dat's common data in place of the probe's."""
    common = struct.unpack('>I', p.m.cpu.mem_read(R13 - 0x514C, 4))[0]  # stc_ftcommon
    p.m.cpu.mem_write(common, plco_through_asdi())


class GrabAmbiguousDITests(unittest.TestCase):
    """CPU DI's Ambiguous Only: the CPU leans the stick off the launch just enough
    to land AMBIGUOUS_PAST past you, on the other side of you from where no DI
    lands it, or as far toward there as it can; and Ambiguous Mixup, that or no
    DI, half each. Each landing here is the game's, worked out from the decomp
    with PlCo.dat's values (ambiguous_landing)."""
    @classmethod
    def setUpClass(cls): build()

    def stick(self, p): return p.info(11), p.info(29)
    def read(self, p): return p.stat(37), p.stat(38)

    def juggle(self, di=DI_AMBIGUOUS, you=0, prefs=None):
        p = juggled(you=you, height=3000, di=di, prefs=prefs)
        p.m.call('TestGrabsCPUFall', *FOX_FALL, 0)
        use_plco(p)
        return p

    def hit(self, p, at, kb, hitlag=4):
        """The CPU at `at`, hit with knockback `kb`: each hitlag frame's stick, and the
        stick the game DI'd with as it ended."""
        p.m.call('TestGrabsMoveCPU', int(at[0] * 1000), int(at[1] * 1000))
        p.set_state(ASID_DAMAGEFLYN, hitlag=hitlag, air=1)
        p.m.call('TestGrabsKnockback', int(kb[0] * 1000), int(kb[1] * 1000))
        sticks = []
        for _ in range(hitlag - 1):
            p.run(1)
            sticks.append(self.stick(p))
        p.run(1)
        return sticks, self.read(p)

    def assertJustPast(self, landed, you, side):
        """At least AMBIGUOUS_PAST past you from `side`, where no DI lands, and only just."""
        past = -side * (landed - you)
        self.assertGreaterEqual(past, AMBIGUOUS_PAST - .05, (landed, you, side))
        self.assertLess(past, AMBIGUOUS_PAST + 2, (landed, you, side))

    def test_ambiguous_only_dis_a_hit_just_enough_to_land_behind_you(self):
        cases = (  # Where you and the CPU are, and its knockback, from both sides.
            (0, (6, 10), (.3, 3)), (0, (-6, 10), (-.3, 3)),
            (0, (4, 0), (0, 2.6)), (30, (36, 25), (.3, 3)),
            (30, (24, 25), (-.3, 3)), (-50, (-40, 5), (.4, 3.4)),
        )
        for you, at, kb in cases:
            with self.subTest(you=you, at=at, kb=kb):
                p = self.juggle(you=you)
                sticks, read = self.hit(p, at, kb)
                self.assertEqual(set(sticks), {read})  # Held through the hitlag, which the game takes.
                none = ambiguous_landing(at, kb, (0, 0))
                side = 1 if none >= you else -1
                self.assertEqual(side, 1 if at[0] > you else -1)  # No DI lands it on its own side,
                self.assertJustPast(ambiguous_landing(at, kb, read), you, side)  # this, just behind you.
                self.assertGreaterEqual(math.hypot(*read), 115)  # All the way out, leaning,
                self.assertGreater(read[0] * side * -1, 0)  # toward behind you.

    def test_ambiguous_only_takes_the_c_sticks_asdi_into_account(self):
        at, kb = (6, 10), (.3, 3)
        for asdi, cstick in ((ASDI_LEFT, (-127, 0)), (ASDI_UP, (0, 127))):
            with self.subTest(asdi=asdi):
                p = self.juggle(prefs={ASDI: asdi})
                sticks, read = self.hit(p, at, kb)
                self.assertJustPast(ambiguous_landing(at, kb, read, cstick=cstick), 0, 1)
                self.assertNotEqual(read, self.hit(self.juggle(), at, kb)[1])  # Not the stick it holds without.

    def test_ambiguous_only_does_its_best_when_no_di_can_get_it_behind_you(self):
        p = self.juggle(you=-40, prefs={ASDI: ASDI_UP})  # The C-stick's ASDI, whatever the stick.
        at, kb = (10, 0), (1.6, 1.4)
        sticks, read = self.hit(p, at, kb)
        best = min(ambiguous_landing(at, kb, (round(126 * math.cos(math.radians(a))),
                                             round(126 * math.sin(math.radians(a)))), cstick=(0, 127))
                   for a in range(360))
        landed = ambiguous_landing(at, kb, read, cstick=(0, 127))
        self.assertGreater(best, -40)  # Nothing gets it past you,
        self.assertLess(landed, ambiguous_landing(at, kb, (0, 0), cstick=(0, 127)) - 2)
        self.assertLess(landed - best, .5)  # so it gets as close as any stick can.

    def test_ambiguous_only_lands_by_the_floor_under_you(self):
        at, kb = (6, 70), (.3, 3)
        for you_y, air, floor in ((0, 0, 0), (20, 1, 0), (60, 1, 54.4)):  # The top platform's under you at 60.
            with self.subTest(you_y=you_y, air=air):
                p = self.juggle()
                p.m.call('TestGrabsHumanAt', 0, int(you_y * 1000), air)
                sticks, read = self.hit(p, at, kb)
                self.assertJustPast(ambiguous_landing(at, kb, read, floor=floor), 0, 1)

    def test_ambiguous_only_aims_a_throw_by_the_knockback_its_release_will_have(self):
        throws = (  # Your throw, facing, angle and the CPU's facing; where it is; the hitbox; its percent.
            (ASID_THROWHI, 1, 90, -1, (5, 12), (4, 100, 0, 70), 50),
            (ASID_THROWHI, -1, 90, 1, (-5, 12), (4, 100, 0, 70), 50),
            (ASID_THROWLW, 1, 80, -1, (8, 0), (5, 110, 0, 60), 90),
            (ASID_THROWF, -1, 88, 1, (-8, 4), (0, 100, 130, 0), 0),  # Set knockback.
        )
        for state, facing, degrees, cpu_facing, at, hitbox, percent in throws:
            with self.subTest(state=state, facing=facing, degrees=degrees):
                p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, DI: DI_AMBIGUOUS})
                p.place(-20, MAIN_LEFT, STAND, 1)
                install_knockback(p)
                you = -40
                p.m.call('TestGrabsHumanAt', you * 1000, 0, 0)
                p.m.call('TestGrabsThrower', state, facing, degrees, cpu_facing)
                p.m.call('TestGrabsThrowHitbox', hitbox[0] * 1000, *hitbox[1:])
                p.m.call('TestGrabsCPUFall', *FOX_FALL, 1500)  # 1.5% pending already.
                p.m.call('TestGrabsPercent', percent)
                p.set_state(ASID_CAPTUREPULLEDHI)
                p.run(1)
                p.set_state(state - ASID_THROWF + ASID_THROWNF)
                cpu = (you + at[0], at[1])
                held = []
                for _ in range(6):
                    p.m.call('TestGrabsMoveCPU', int(cpu[0] * 1000), int(cpu[1] * 1000))
                    p.run(1)
                    held.append(self.stick(p))
                p.m.call('TestGrabsRelease')
                read = self.read(p)
                self.assertEqual((set(held), read), ({read}, held[0]))
                self.assertEqual(p.m.call('TestGrabsPending'), 1500)  # Its pending damage is as it was.
                angle, _ = lab_throw_launch(state, facing, degrees, cpu_facing)
                speed = throw_speed(percent, 1.5, *hitbox)
                kb = (speed * math.cos(angle), speed * math.sin(angle))
                none = ambiguous_landing(cpu, kb, (0, 0), hit=False)
                side = 1 if none >= you else -1
                self.assertEqual(side, facing)  # In front of you with no DI,
                self.assertJustPast(ambiguous_landing(cpu, kb, read, hit=False), you, side)  # just behind with it.

    def test_ambiguous_mixup_is_ambiguous_only_or_none_half_each(self):
        p = self.juggle(di=DI_AMBIGUOUS_MIXUP)
        at, kb = (6, 10), (.3, 3)
        ambiguous = self.hit(self.juggle(), at, kb)[1]
        picks = []
        for _ in range(200):
            sticks, read = self.hit(p, at, kb)
            self.assertEqual(set(sticks), {read})
            self.assertIn(read, ((0, 0), ambiguous))
            picks.append(read)
        self.assertAlmostEqual(picks.count((0, 0)) / len(picks), .5, delta=.1)

    def test_auto_smash_di_follows_ambiguous_onlys_stick(self):
        p = self.juggle(prefs={SDI_AMOUNT: 1})
        sticks, read = self.hit(p, (6, 10), (.3, 3), hitlag=6)
        self.assertEqual((p.stat(35), p.stat(39), p.stat(40)), (1, *read))


class GrabMashTests(unittest.TestCase):
    """CPU Mashing: Grab Punish's choices and saved setting, mashed through Hit
    mode's holds, and a CPU that breaks free isn't thrown, so isn't juggled."""
    @classmethod
    def setUpClass(cls): build()

    def hit_mode(self, mash=MEDIUM, prefs=None):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, **(prefs or {})}, mash=mash)
        p.place(-20, MAIN_LEFT, STAND, 1)
        return p

    def inputs(self, p): return p.info(10), p.info(11)  # The CPU's buttons and stick.

    def grabbed(self, p, timer=None):
        """A standard grab, with the grab timer it sets as it connects (or none, so it holds)."""
        p.set_state(ASID_CAPTUREPULLEDHI)
        if timer is not None:
            p.m.call('TestGrabsGrabTimer', timer)
        p.run(1)
        p.set_state(ASID_CAPTUREWAITHI)

    def mashed_out(self, mash=EXTREME):
        """Grabbed at 0% (a 75-frame hold) and mashed out, on the release's first frame."""
        p = self.hit_mode(mash)
        self.grabbed(p, 75)
        while p.state() != ASID_CAPTURECUT:
            p.run(1)
        return p

    def test_its_grab_punishs_choices_and_saved_setting(self):
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT}, mash=EXTREME)
        self.assertEqual([p.string(p.m.call('TestGrabsRowChoice', OPT_MASH, i)) for i in range(p.row(OPT_MASH, 3))],
                         MASH_MENU)
        self.assertEqual(p.row(OPT_MASH), EXTREME)  # Grab Punish's, read as the event starts.
        for choice in (NO_MASH, INHUMAN, LIGHT):
            p.menu(OPT_MASH, choice)
            self.assertEqual(p.info(41), choice)  # And written back there.
        self.assertEqual(Probe(mash=HEAVY).row(OPT_MASH), HEAVY)

    def test_its_greyed_out_but_in_hit_mode(self):
        self.assertEqual(Probe(prefs={SUCCESS: HIT}).row(OPT_MASH, 1), 1)  # Timed runs.
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual(p.row(OPT_MASH, 1), 1)  # Throw.
        p.menu(OPT_SUCCESS, HIT)
        self.assertEqual(p.row(OPT_MASH, 1), 0)
        p.menu(OPT_SUCCESS, THROW)
        self.assertEqual(p.row(OPT_MASH, 1), 1)
        self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT}).row(OPT_MASH, 1), 0)

    # What ftCommon_GrabMash (8007DC08) takes from the timer: 1 a frame, then 6
    # for any fresh button and 6 if the stick crossed into a new direction, as
    # Grab Punish's test counts it.
    def test_each_setting_takes_what_it_says_off_the_timer_through_the_hold(self):
        for mash, rate in enumerate(MASH_RATES):
            with self.subTest(mash=MASH_MENU[mash]):
                p = self.hit_mode(mash)
                self.grabbed(p)
                p.run(11)  # In step with every setting's pattern.
                (held, direction), taken = self.inputs(p), 0
                for _ in range(48):  # A whole number of every setting's patterns.
                    p.run(1)
                    now_held, now_direction = self.inputs(p)
                    taken += 1 + MASH_INPUT * bool(now_held & ~held & MASH_BUTTONS)
                    if now_direction and now_direction != direction:
                        taken += MASH_INPUT
                        direction = now_direction
                    held = now_held
                self.assertEqual(taken, 48 * rate)

    def test_a_cpu_breaks_free_when_grab_punishs_hold_says(self):
        # A 75-frame hold (0%), as Grab Punish's table has it: No Mash 75, Light 38,
        # Medium 25, Heavy 19, Extreme 15, Inhuman 13, within the frame a press takes to count.
        for mash, frames in zip(range(6), (75, 38, 25, 19, 15, 13)):
            with self.subTest(mash=MASH_MENU[mash]):
                p = self.hit_mode(mash)
                p.set_state(ASID_CAPTUREPULLEDHI)
                p.m.call('TestGrabsGrabTimer', 75)
                held = 0
                while p.state() != ASID_CAPTURECUT and held < 100:
                    p.run(1)
                    held += 1
                self.assertAlmostEqual(held, frames, delta=1)

    def test_each_hold_is_grab_punishs_as_if_the_match_were_tied_with_handicap_off(self):
        # The grab's own timer at 0%, with the CPU second (placing 1) and handicap 5:
        # 30 + 8 x (9 - 5) + 15 x (3 - 1) = 92. The hold takes the 17 back off, once.
        for mash in (NO_MASH, MEDIUM):
            with self.subTest(mash=MASH_MENU[mash]):
                p = self.hit_mode(mash)
                p.m.call('TestGrabsStanding', 1, 5)
                p.set_state(ASID_CAPTUREPULLEDHI)
                p.m.call('TestGrabsGrabTimer', 92)
                p.run(1)
                self.assertEqual(p.info(42), 75 - 1)  # Less the first frame's tick.
        p.set_state(ASID_CAPTUREWAITHI)  # (Medium's.) Not again: just the ticks and the mash from here.
        p.run(6)
        self.assertEqual(p.info(42), 75 - 7 - 2 * MASH_INPUT)
        # Throw mode leaves the game's timer alone: nothing there mashes.
        p = Probe(prefs={FREE_PRACTICE: 1})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.m.call('TestGrabsStanding', 1, 5)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.m.call('TestGrabsGrabTimer', 92)
        p.run(1)
        self.assertEqual(p.info(42), 92 - 1)

    def test_it_mashes_through_pummels_and_dks_carry_but_not_a_throw(self):
        p = self.hit_mode(INHUMAN)
        self.grabbed(p)
        for state in (ASID_CAPTUREWAITHI, ASID_CAPTUREDAMAGEHI, ASID_CAPTUREWAITLW, ASID_SHOULDEREDWAIT):
            p.set_state(state)
            pressed = []
            for _ in range(6):
                p.run(1)
                buttons, stick = self.inputs(p)
                pressed.append(bool(buttons & MASH_BUTTONS))
                self.assertIn(stick, (-127, 127), state)  # Inhuman's stick never rests.
            self.assertEqual(pressed.count(True), 3, state)  # A every other frame.
        p.set_state(ASID_THROWNF)  # No DI: the throw presses nothing.
        for _ in range(8):
            p.run(1)
            self.assertEqual(self.inputs(p), (0, 0))

    def test_throw_mode_timed_runs_and_no_mash_press_nothing_in_the_hold(self):
        for prefs, mash in (({FREE_PRACTICE: 1}, INHUMAN), ({SUCCESS: HIT}, INHUMAN),
                            ({FREE_PRACTICE: 1, SUCCESS: HIT}, NO_MASH)):
            with self.subTest(prefs=prefs, mash=mash):
                p = Probe(prefs=prefs, mash=mash)
                p.place(-20, MAIN_LEFT, STAND, 1)
                self.grabbed(p)
                for _ in range(12):
                    p.run(1)
                    self.assertEqual(self.inputs(p), (0, 0))

    def test_breaking_free_isnt_a_throw_so_the_cpu_comes_back_somewhere_else(self):
        p = self.mashed_out()
        for _ in range(30):  # The ground release: nothing pressed, no juggle, no late count.
            self.assertEqual((p.state(), self.inputs(p), p.info(43), p.info(23), p.info(33), p.info(2)),
                             (ASID_CAPTURECUT, (0, 0), 0, 0, 0, 1))
            p.run(1)
        # It could act: back somewhere else, uncounted.
        self.assertEqual((p.state(), p.info(2), p.info(23), p.info(0), p.info(22)), (ASID_WAIT, 0, 0, 0, 0))

    def test_a_hold_that_runs_out_isnt_juggled_either(self):
        p = self.hit_mode(NO_MASH)
        self.grabbed(p, 20)
        p.run(19)
        self.assertEqual(p.state(), ASID_CAPTURECUT)
        p.run(30)
        self.assertEqual((p.state(), p.info(2), p.info(23), p.info(0)), (ASID_WAIT, 0, 0, 0))

    def test_a_hit_in_the_release_doesnt_count(self):
        p = self.mashed_out()
        p.run(5)
        p.set_state(ASID_DAMAGEN1, hitlag=4)
        p.run(3)
        self.assertEqual((p.state(), p.info(22), p.info(0), p.info(23)), (ASID_DAMAGEN1, 0, 0, 0))  # Its hitlag.
        p.run(1)
        self.assertEqual((p.state(), p.info(2), p.info(22), p.info(0)), (ASID_WAIT, 0, 0, 0))

    def test_a_regrab_in_the_release_mashes_anew_and_its_throw_is_juggled(self):
        p = self.mashed_out(MEDIUM)
        p.run(10)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.m.call('TestGrabsGrabTimer', 75)  # The regrab's own hold.
        p.run(1)
        self.assertEqual((p.state(), p.info(43), p.info(10) & MASH_BUTTONS != 0), (ASID_CAPTUREPULLEDHI, 0, True))
        p.set_state(ASID_THROWNF)
        p.run(8)
        p.m.call('TestGrabsRelease')
        p.m.call('TestGrabsMoveCPU', -20000, 200000)
        p.run(1)
        self.assertEqual((p.info(43), p.info(23), p.info(2), p.info(0)), (1, 1, 1, 0))  # Thrown: juggled.
        p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)
        p.run(1)
        self.assertEqual((p.info(0), p.info(22)), (1, 1))  # And its hit counts.

    def test_mashed_out_of_dks_carry_it_isnt_juggled(self):
        p = self.hit_mode()
        self.grabbed(p)
        p.set_state(ASID_SHOULDEREDWAIT)
        p.run(10)
        # ftCo_Shouldered_Anim knocks both back: the CPU's knockback, with hitlag.
        p.set_state(ASID_DAMAGEFLYN, hitlag=3, air=1)
        p.m.call('TestGrabsMoveCPU', -20000, 20000)
        p.run(2)
        self.assertEqual((p.state(), p.info(23), p.info(22)), (ASID_DAMAGEFLYN, 0, 0))
        p.run(1)
        self.assertEqual((p.state(), p.info(2), p.info(0)), (ASID_WAIT, 0, 0))


class GrabLateTests(unittest.TestCase):
    """Hit mode: once the juggled CPU could act again, it pulses red, Late
    Frames OSD counts the frames under the match timer, and half a second of it
    sends the CPU away. A hit or grab stops the count and shows it a second."""
    @classmethod
    def setUpClass(cls): build()

    def late_juggle(self, prefs=None):
        """Grabbed, thrown, and in the throw's hitstun high up, where it can't act."""
        p = Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, **(prefs or {})})
        p.place(-20, MAIN_LEFT, STAND, 1)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        p.set_state(ASID_THROWNF)
        p.run(10)
        p.set_state(ASID_DAMAGEFLYN, air=1)
        p.m.call('TestGrabsMoveCPU', 10000, 3000000)
        p.m.call('TestGrabsFall', 0, 1)
        p.run(1)
        return p

    def overlay(self, p):
        """The CPU's timing overlay: None, or its color and alpha."""
        if not p.info(34): return None
        color = p.info(35) & 0xFFFFFFFF
        return (color >> 24, color >> 16 & 255, color >> 8 & 255), color & 255

    def drawn(self, p):
        """What Late Frames OSD draws: None, or its text, its rect's y and its color."""
        if not p.m.call('TestGrabsDraw'): return None
        color = p.m.call('TestGrabsDrawn', 2)
        return (p.string(p.m.call('TestGrabsDrawn', 0)), signed(p.m.call('TestGrabsDrawn', 1)) / 1000,
                (color >> 24, color >> 16 & 255, color >> 8 & 255, color & 255))

    def test_late_frames_osd_is_on_saved_and_greyed_out_but_in_hit_mode(self):
        p = Probe(prefs={FREE_PRACTICE: 1})
        self.assertEqual((p.row(OPT_LATE_OSD), p.row(OPT_LATE_OSD, 1), p.row(OPT_LATE_OSD, 2)), (1, 1, 5))  # Toggle.
        p.menu(OPT_SUCCESS, HIT)
        self.assertEqual(p.row(OPT_LATE_OSD, 1), 0)
        for value in (0, 1, 0):
            p.menu(OPT_LATE_OSD, value)
            self.assertEqual(p.pref(LATE_OSD), value)
        self.assertEqual(Probe(prefs={FREE_PRACTICE: 1, SUCCESS: HIT, LATE_OSD: 0}).row(OPT_LATE_OSD), 0)
        self.assertEqual(Probe(prefs={SUCCESS: HIT}).row(OPT_LATE_OSD, 1), 1)  # Timed runs.

    def test_it_isnt_late_in_hitstun_and_pulses_red_from_the_first_frame_it_could_act(self):
        p = self.late_juggle()
        for _ in range(20):
            p.run(1)
            self.assertEqual((p.info(33), self.overlay(p), self.drawn(p)), (0, None, None))
        p.m.call('TestGrabsFall', 0, 0)  # Its hitstun ends.
        alphas = []
        for frame in range(1, 17):
            p.run(1)
            color, alpha = self.overlay(p)
            self.assertEqual((p.info(33), color), (frame, LATE_RED))
            self.assertEqual(self.drawn(p), ('Late %df' % frame, LATE_Y, LATE_RED + (255,)))
            alphas.append(alpha)
        self.assertEqual(alphas, LATE_PULSE * 2)

    def test_half_a_second_of_it_sends_the_cpu_away_even_high_in_the_air(self):
        p = self.late_juggle()
        p.m.call('TestGrabsFall', 0, 0)
        p.run(GRAB_WINDOW)
        self.assertEqual((p.state(), p.info(23), p.info(33)), (ASID_DAMAGEFLYN, 1, GRAB_WINDOW))
        self.assertGreater(p.spot()[1], 2000)  # Still far up.
        p.run(1)
        self.assertEqual((p.state(), p.info(23), p.info(33), self.overlay(p), p.info(0)), (ASID_WAIT, 0, 0, None, 0))
        self.assertEqual(self.drawn(p)[0], 'Late %df' % GRAB_WINDOW)  # The count that ran out stays up.

    def test_a_hit_stops_the_count_and_shows_how_late_it_was_for_a_second(self):
        p = self.late_juggle()
        p.m.call('TestGrabsFall', 0, 0)
        p.run(7)
        p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)
        p.m.call('TestGrabsFall', 0, 1)
        p.run(1)
        self.assertEqual((p.info(33), self.overlay(p), p.info(36), p.info(22), p.info(0)), (0, None, 7, 1, 1))
        self.assertEqual(self.drawn(p), ('Late 7f', LATE_Y, LATE_RED + (255,)))
        p.run(LATE_SHOW_FRAMES - 1)
        self.assertEqual(self.drawn(p)[0], 'Late 7f')
        p.run(1)
        self.assertIsNone(self.drawn(p))
        self.assertEqual(p.info(23), 1)  # The juggle goes on.

    def test_a_hit_before_it_could_act_isnt_late(self):
        p = self.late_juggle()
        p.set_state(ASID_DAMAGEFLYN, hitlag=4, air=1)
        p.m.call('TestGrabsFall', 0, 1)
        p.run(1)
        self.assertEqual((p.info(22), p.info(36), self.overlay(p), self.drawn(p)), (1, 0, None, None))

    def test_a_late_regrab_stops_the_count_too(self):
        p = self.late_juggle()
        p.m.call('TestGrabsFall', 0, 0)
        p.run(5)
        p.set_state(ASID_CAPTUREPULLEDHI)
        p.run(1)
        self.assertEqual((p.info(33), self.overlay(p), p.info(36)), (0, None, 5))
        self.assertEqual(self.drawn(p)[0], 'Late 5f')

    def test_a_tech_drops_the_count_until_the_cpu_could_act_again(self):
        p = juggled(IN_PLACE)  # Thrown with no hitstun: it could act on the way down.
        self.assertGreater(p.info(33), 0)
        while p.state() == ASID_DAMAGEFLYN:
            self.assertEqual(self.overlay(p)[0], LATE_RED)
            p.run(1)
        p.run(1)  # The think sees the tech.
        while p.info(24):
            self.assertEqual((p.info(33), self.overlay(p), self.drawn(p)), (0, None, None))
            p.run(1)
        self.assertEqual((p.state(), p.info(33), self.drawn(p)[0]), (ASID_WAIT, 1, 'Late 1f'))

    def test_with_the_osd_off_it_still_pulses_and_goes(self):
        p = self.late_juggle({LATE_OSD: 0})
        p.m.call('TestGrabsFall', 0, 0)
        p.run(5)
        self.assertEqual((p.info(33), self.overlay(p)[0], self.drawn(p)), (5, LATE_RED, None))
        p.run(GRAB_WINDOW - 4)
        self.assertEqual((p.info(23), self.drawn(p)), (0, None))

    def test_the_osd_goes_a_row_lower_with_the_grab_count_under_the_timer_and_hides_while_paused(self):
        p = self.late_juggle()
        p.m.call('TestGrabsFall', 0, 0)
        p.run(3)
        self.assertAlmostEqual(self.drawn(p)[1], LATE_Y, delta=.002)
        p.menu(OPT_COUNTER, COUNTER_UNDER_TIMER)
        self.assertAlmostEqual(self.drawn(p)[1], LATE_Y - LATE_UNDER_COUNTER, delta=.002)
        p.m.call('TestGrabsPause', 1)
        self.assertIsNone(self.drawn(p))
        p.run(5)  # Paused, nothing counts.
        p.m.call('TestGrabsPause', 0)
        self.assertEqual(self.drawn(p)[0], 'Late 3f')

    def test_throw_mode_and_hits_before_the_grab_are_never_late(self):
        for prefs in ({FREE_PRACTICE: 1}, {FREE_PRACTICE: 1, SUCCESS: HIT}):
            with self.subTest(prefs=prefs):
                p = Probe(prefs=prefs)
                p.place(-20, MAIN_LEFT, STAND, 1)
                p.set_state(ASID_DAMAGEN1, hitlag=4)  # A hit before any grab: its own window.
                for _ in range(GRAB_WINDOW):
                    p.run(1)
                    self.assertEqual((p.info(33), self.overlay(p), self.drawn(p)), (0, None, None))


# The native tech and getup checks the event's inputs go through, run from the
# local DOL (sizes from GTME01.map) with the game's r2 constants, r13 and
# PlCo.dat's common data. Their state entries and the stick angle go to the
# probe; every other call out of them is stubbed to return 0 (no hammer, no
# C-stick, no animation frames left).
R2, R13 = 0x804DF9E0, 0x804DB6A0
NATIVE = {
    0x800986B0: 0x7C,   # Tech_L/RCheck&FrameWindowCheck
    0x8009872C: 0xA4,   # Interrupt_NeutralTech
    0x80098928: 0xAC,   # Interrupt_TechRollF/B
    0x80097DC0: 0x5C,   # AnimationInterrupt_DownBoundU/D
    0x8009802C: 0x50,   # Interrupt_AS_DownWaitU/D
    0x800980BC: 0xA4,   # Interrupt_DownStandU/D
    0x80098214: 0x110,  # Interrupt_DownBack/ForwardU/D
    0x80098400: 0xD4,   # Interrupt_DownAttackU/D_FromDownBound
    0x800984D4: 0x98,   # Interrupt_DownAttackU/D_FromDownBoundWait
}
ENTRIES = {
    0x800987D0: 'TestGrabsNativePassive',   # AS_199_Passive_NeutralTech
    0x800989D4: 'TestGrabsNativeEnter',     # AS_200/201_PassiveStandF/B (r4: the state)
    0x80098160: 'TestGrabsNativeEnter',     # DownStand's entry
    0x80098324: 'TestGrabsNativeEnter',     # a getup roll's
    0x8009856C: 'TestGrabsNativeEnter',     # DownAttack's
    0x80097E8C: 'TestGrabsNativeDownWait',  # AS_184/192_DownWaitU/D
    0x8007D964: 'TestGrabsStickAngle',      # Joystick_Angle_Retrieve_AbsX
}


class NativeChecks:
    def __init__(self, p):
        self.m = m = p.m
        dol = (ROOT / 'build/Start.dol').read_bytes()
        def native(address, size):
            for i in range(18):
                offset, base, length = [struct.unpack_from('>I', dol, at + i * 4)[0] for at in (0, 0x48, 0x90)]
                if base <= address and address + size <= base + length:
                    return dol[offset + address - base:offset + address - base + size]
            raise AssertionError('Native routine missing from DOL')
        def jump(address, target):
            m.cpu.mem_write(address, struct.pack('>4I', 0x3D800000 | target >> 16,
                0x618C0000 | target & 0xFFFF, 0x7D8903A6, 0x4E800420))
        for address, size in NATIVE.items():
            code = native(address, size)
            for i in range(0, size, 4):
                word = struct.unpack_from('>I', code, i)[0]
                op, base, displacement = word >> 26, word >> 16 & 31, word & 0xFFFF
                if op == 18 and word & 1:  # bl
                    target = address + i + (word & 0x03FFFFFC) - (0x04000000 if word & 0x02000000 else 0)
                    if target in ENTRIES:
                        jump(target, m.symbols[ENTRIES[target]])
                    elif target not in NATIVE:
                        m.cpu.mem_write(target, bytes.fromhex('386000004e800020'))
                elif op in (32, 48, 50) and base == 2:  # lwz/lfs/lfd from r2's constants
                    constant = R2 + displacement - (0x10000 if displacement & 0x8000 else 0)
                    m.cpu.mem_write(constant, native(constant, 8 if op == 50 else 4))
        for address, size in NATIVE.items():
            m.cpu.mem_write(address, native(address, size))
        common = struct.unpack('>I', m.cpu.mem_read(R13 - 0x514C, 4))[0]  # stc_ftcommon
        m.cpu.mem_write(common, plco_common())

    def run(self, address):
        """Runs a native check on the CPU: the state it entered, or None."""
        m = self.m
        m.call('TestGrabsNativeEntered')
        cpu = m.call('TestGrabsCPU')
        m.symbols['native'] = address
        saved = m.cpu.reg_read(reg.UC_PPC_REG_2)
        m.cpu.reg_write(reg.UC_PPC_REG_2, R2)
        m.cpu.reg_write(reg.UC_PPC_REG_13, R13)
        try:
            m.call('native', cpu)
        finally:
            m.cpu.reg_write(reg.UC_PPC_REG_2, saved)
        state = signed(m.call('TestGrabsNativeEntered'))
        return None if state < 0 else state


FORWARD, BACK = (ASID_DOWNFOWARDU, ASID_DOWNFOWARDD), (ASID_DOWNBACKU, ASID_DOWNBACKD)


class GrabNativeChaseTests(unittest.TestCase):
    """The event's tech and getup inputs, through the game's own checks."""
    @classmethod
    def setUpClass(cls): build()

    def landing(self, landing, you, facing):
        p = juggled(landing, you=you, facing=facing)
        checks = NativeChecks(p)
        p.m.call('TestGrabsMoveCPU', 10000, 2000)  # About to land.
        p.m.call('TestGrabsFall', -2000, 0)
        p.m.call('TestGrabsThinkInput')
        # ftCo_80090184's order: a tech roll, a tech in place, or else a knockdown.
        return checks.run(0x80098928) or checks.run(0x8009872C) or ASID_DOWNBOUNDU

    def test_the_games_tech_check_takes_each_landing(self):
        for you in (-40, 60):
            for facing in (1, -1):
                away = 1 if 10 > you else -1
                for landing in (IN_PLACE, AWAY, TOWARD, MISS):
                    with self.subTest(you=you, facing=facing, landing=landing):
                        if landing in (AWAY, TOWARD):
                            way = away if landing == AWAY else -away
                            expect = ASID_PASSIVESTANDF if way == facing else ASID_PASSIVESTANDB
                        else:
                            expect = ASID_PASSIVE if landing == IN_PLACE else ASID_DOWNBOUNDU
                        self.assertEqual(self.landing(landing, you, facing), expect)

    def knockdown(self, getup, facing):
        p = juggled(MISS, getup, facing=facing)
        checks = NativeChecks(p)
        while p.state() == ASID_DAMAGEFLYN:
            p.run(1)
        self.assertEqual(p.state(), ASID_DOWNBOUNDU)
        return p, checks

    def getup_ways(self, getup, facing):
        """You're on the left: away is right."""
        way = 1 if getup == ROLL_AWAY else -1
        return FORWARD if way == facing else BACK

    def test_the_games_getup_checks_take_each_getup_from_a_knockdown(self):
        for facing in (1, -1):
            for getup in (STAND_UP, ROLL_AWAY, ROLL_TOWARD, GETUP_ATTACK):
                with self.subTest(facing=facing, getup=getup):
                    p, checks = self.knockdown(getup, facing)
                    for _ in range(3):
                        p.m.call('TestGrabsThinkInput')
                    entered = checks.run(0x80097DC0)  # DownBound's last frame.
                    if getup == GETUP_ATTACK:
                        self.assertEqual(entered, ASID_DOWNATTACKU)
                    elif getup == STAND_UP:
                        # Standing waits for DownWait, which takes it at once.
                        self.assertEqual(entered, ASID_DOWNWAITU)
                        p.m.call('TestGrabsDownWait')
                        p.m.call('TestGrabsThinkInput')
                        self.assertEqual(checks.run(0x8009802C), ASID_DOWNSTANDU)
                    else:
                        self.assertIn(entered, self.getup_ways(getup, facing))

    def test_the_games_getup_checks_take_each_getup_from_down_wait(self):
        # As after a jab that keeps it down: the getup comes from DownWait.
        for facing in (1, -1):
            for getup in (STAND_UP, ROLL_AWAY, ROLL_TOWARD, GETUP_ATTACK):
                with self.subTest(facing=facing, getup=getup):
                    p, checks = self.knockdown(getup, facing)
                    p.m.call('TestGrabsDownWait')
                    entered = None
                    for _ in range(2):  # A comes afresh every other frame.
                        p.m.call('TestGrabsThinkInput')
                        entered = entered or checks.run(0x8009802C)
                    if getup == STAND_UP:
                        self.assertEqual(entered, ASID_DOWNSTANDU)
                    elif getup == GETUP_ATTACK:
                        self.assertEqual(entered, ASID_DOWNATTACKU)
                    else:
                        self.assertIn(entered, self.getup_ways(getup, facing))


# Jump Lines: Target Practice's Hop Peak Lines and Double Jump Height for any character.
# Characters by internal kind (MexTK's FTKIND_*), and jump_tops.NAMES's.
(KIND_MARIO, KIND_FOX, KIND_FALCON, KIND_DK, KIND_KIRBY, KIND_BOWSER, KIND_LINK, KIND_SHEIK, KIND_NESS, KIND_PEACH,
 KIND_POPO, KIND_NANA, KIND_PIKACHU, KIND_SAMUS, KIND_YOSHI, KIND_PUFF, KIND_MEWTWO, KIND_LUIGI, KIND_MARTH, KIND_ZELDA,
 KIND_YLINK, KIND_DOC, KIND_FALCO, KIND_PICHU, KIND_GAW, KIND_GANON, KIND_ROY) = range(27)
LASER_NAMES = {KIND_FOX: 'Fox', KIND_FALCO: 'Falco'}
# Target Practice's saved rows that Jump Lines share, and its line color defaults (Sky Blue, Gray).
TP_LINES, TP_DOUBLE_JUMP, TP_SH_COLOR, TP_FH_COLOR = 3, 5, 6, 7
# Attack kinds, the move IDs Fighter_ChangeMotionState gives atk_kind (MexTK's ATKKIND_*).
ATK_NONE, ATK_NAIR, ATK_SPECIALN, ATK_SPECIALS, ATK_SPECIALHI, ATK_SPECIALLW = 1, 13, 18, 19, 20, 21
ASID_REBIRTHWAIT, ASID_JUMPF, ASID_JUMPAERIALF, ASID_JUMPAERIALB = 13, 25, 27, 28
ASID_FALLSPECIAL, ASID_FALLSPECIALB, ASID_ATTACKAIRN, ASID_ESCAPEAIR = 35, 37, 65, 236
ASID_CLIFFCATCH, ASID_CLIFFWAIT, ASID_CLIFFESCAPEQUICK = 252, 253, 259
SPECIAL = 345  # Any of a character's own states, after the common 341.
MULTI_JUMP_FIRST = 341  # Kirby's and Jigglypuff's JumpAerialF1, then F2 to F5 (Kirby's F1Met to F5Met after).
OPTKIND_MENU, OPTKIND_STRING, OPTKIND_TOGGLE = 0, 1, 5
MATCHGX_4 = 4  # LINES_GX_LINK
# Battlefield's floors in the probe, as the lines go over them: the main floor from blast zone to blast
# zone (dark), the left platform to the middle (base), the top one across (light), the right one from the
# middle (base). The Hop Peak Lines over them are dashed, and the double jump's line dotted
# (src/peak_dashes.h).
BLAST = (-224, 224)
BATTLEFIELD_LINES = [(BLAST[0], BLAST[1]), (BLAST[0], 0), (BLAST[0], BLAST[1]), (0, BLAST[1])]


def hop_vertices():
    """How many vertices both hops' dashed lines over Battlefield's floors take."""
    return dash_vertices(BATTLEFIELD_LINES, (SHORT_HOP,)) + dash_vertices(BATTLEFIELD_LINES, (FULL_HOP,))


def dot_vertices(blast=BLAST, jumps=1):
    """How many vertices the double jump's dotted lines from blast zone to blast zone take: the
    first jump in the air's, or the first `jumps` (PeakDots')."""
    return sum(2 * len(dashes(*blast, pattern)) for pattern in JUMP_DOTS[:jumps])


def top_batch(jumps=1):
    """The Hop Peak Lines' last batch: the highest double jump's dotted line (Kirby's and
    Jigglypuff's five), as TestGrabsDrawInfo gives it."""
    import test_targets
    return (test_targets.GX_LINES, dot_vertices(jumps=jumps), 12, 1)


def jump_tops_measured():
    """jump_tops.measure's tops and multi jumps, and each kind's jump attributes."""
    import sys
    sys.path.insert(0, str(ROOT / 'scripts'))
    import jump_tops
    attrs = {}
    with open(ROOT / 'melee.iso', 'rb') as iso:
        tops, multi = jump_tops.measure(iso, attrs)
    return tops, multi, attrs


def laser_fighters():
    import sys
    sys.path.insert(0, str(ROOT / 'scripts'))
    import laser_heights
    with open(ROOT / 'melee.iso', 'rb') as iso:
        return {kind: laser_heights.Fighter(iso, name) for kind, name in LASER_NAMES.items()}


def samus_missile_lines():
    """scripts/samus_missile.py's numbers: Samus's lines are her super missile's (T11)."""
    import sys
    sys.path.insert(0, str(ROOT / 'scripts'))
    import samus_missile
    with open(ROOT / 'melee.iso', 'rb') as iso:
        return samus_missile.missile(iso)


class LinesProbe(Probe):
    """A Grabs-ercise probe with Target Practice's saved line rows and the GX FIFO recorded."""
    def __init__(self, lines=0, double_jump=0, colors=(13, 12), kind=KIND_MARTH, attr=None, **kw):
        super().__init__(**kw)
        for index, value in ((TP_LINES, lines), (TP_DOUBLE_JUMP, double_jump), (TP_SH_COLOR, colors[0]),
                             (TP_FH_COLOR, colors[1])):
            self.m.call('TestGrabsTargetPref', index, value)
        self.m.call('TestGrabsInit', BATTLEFIELD, FOX, 0)  # Again, so the event loads them.
        self.you(kind, attr)
        from unicorn import UC_HOOK_MEM_WRITE
        self.m.cpu.mem_map(0xCC008000, 0x1000)
        self.fifo = []
        self.m.cpu.hook_add(UC_HOOK_MEM_WRITE, lambda cpu, access, address, size, value, user:
                            self.fifo.append((size, value & 0xFFFFFFFF)), begin=0xCC008000, end=0xCC008003)

    def you(self, kind, attr=None):
        a = attr or {'jump_v': 0, 'hop_v': 0, 'air_jump_mult': 0, 'gravity': 0, 'terminal': 0}
        self.m.call('TestGrabsYou', kind, *[round(a[k] * 10000) for k in
                                            ('jump_v', 'hop_v', 'air_jump_mult', 'gravity', 'terminal')])
        if 'multi' in a:  # Kirby's and Jigglypuff's jumps in the air, where the game points multi_jump_desc.
            self.m.call('TestGrabsYouMultiJumps', *[round(v * 10000) for v in a['multi']])

    def air(self, air=1, used=1, max_jumps=2, state=ASID_FALL, atk=ATK_NONE, x=0, y=20):
        self.m.call('TestGrabsYouAir', air, used, max_jumps, state, atk, round(x * 1000), round(y * 1000))

    def track(self): self.m.call('TestGrabsTrackLines')
    def lines(self, key): return signed(self.m.call('TestGrabsLines', key))
    def height(self, key): return self.lines(key) / 10000

    def highest(self):
        """Each of JumpLines.highest's lines above the floor."""
        return [signed(self.m.call('TestGrabsHighest', jump)) / 10000 for jump in range(self.lines(16))]
    def lines_row(self, row, key=0): return self.m.call('TestGrabsLinesRow', row, key)
    def lines_menu(self, row, value): self.m.call('TestGrabsLinesMenu', row, value)
    def target_pref(self, index): return self.m.call('TestGrabsTargetPrefValue', index)

    def draw(self, pass_=None):
        """The batches a frame's GX passes start (0, 1 and 2, in that order, as the match camera
        draws them), or just pass_'s: (shape, count, width, no depth), and the vertices, each
        (x, y, z, color)."""
        self.fifo.clear()
        batches = []
        for one in (0, 1, 2) if pass_ is None else (pass_,):
            count = self.m.call('TestGrabsDrawLines', one)
            batches += [tuple(signed(self.m.call('TestGrabsDrawInfo', i, k)) for k in range(4)) for i in range(count)]
        vertices = []
        for at in range(0, len(self.fifo), 7):
            sizes, values = zip(*self.fifo[at:at + 7])
            assert sizes == (4, 4, 4, 1, 1, 1, 1), sizes
            vertices.append((*struct.unpack('>3f', struct.pack('>3I', *values[:3])), tuple(values[3:])))
        return batches, vertices


class GrabJumpLineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build()
        cls.tops, cls.multi, cls.attrs = jump_tops_measured()
        cls.lasers = laser_fighters()
        cls.missile = samus_missile_lines()
        import test_targets
        cls.tt = test_targets

    def laser_lines(self, kind):
        """Fox's or Falco's hop lines and double jump line over TopN, by laser_heights."""
        import laser_heights
        f = self.lasers[kind]
        a, c = f.attr, f.constants()
        hops = [laser_heights.peak_laser(a, c, a[v])[0] for v in ('hop_v', 'jump_v')]
        return hops, laser_heights.rise(a['jump_v'] * a['air_jump_mult'], a['gravity']) + c['air']

    def attr(self, kind):
        """The kind's jump attributes from the ISO."""
        return self.lasers[kind].attr if kind in self.lasers else self.attrs[kind]

    def apex(self, kind):
        """A full hop's apex above the floor, from the ISO: its first frame rises the whole
        speed, then gravity before each move."""
        import laser_heights
        a = self.attr(kind)
        return a['jump_v'] + laser_heights.rise(a['jump_v'], a['gravity'])

    def highest(self, kind):
        """The highest double jump's line above the floor: from a full hop's apex, the double
        jump's top above where it started, or for Fox and Falco its rise and the aerial laser, and
        for Samus its rise and her super missile. Kirby's and Jigglypuff's five: each jump in the
        air from the last one's apex, its rise from the ISO's speed for it."""
        import laser_heights
        if kind in (KIND_KIRBY, KIND_PUFF):
            a, apex, lines = self.attr(kind), self.apex(kind), []
            for top, speed in zip(self.multi[kind], a['multi']):
                lines.append(apex + top)
                apex += laser_heights.rise(speed, a['gravity'])
            return lines
        if kind == KIND_SAMUS:
            return [self.missile['highest']]
        return [self.apex(kind) + (self.laser_lines(kind)[1] if kind in self.lasers else self.tops[kind][2])]

    def start(self, kind=KIND_MARTH, **kw):
        p = LinesProbe(kind=kind, attr=self.attr(kind), **kw)
        p.air()
        p.track()
        return p

    def test_jump_tops_table_is_the_isos(self):
        # src/jump_lines.h's table, against scripts/jump_tops.py on melee.iso.
        header = (ROOT / 'src/jump_lines.h').read_text()
        rows = re.findall(r'\{([\d.]+)f, ([\d.]+)f, ([\d.]+)f\}, // (.+)', header.split('MultiJumpTops[2]', 1)[0])
        self.assertEqual([name for *_, name in rows], self.jump_names())
        for kind, (*values, name) in enumerate(rows):
            for got, want in zip(map(float, values), self.tops[kind]):
                self.assertAlmostEqual(got, want, delta=.0002, msg=name)
        multi = re.findall(r'\{([\d.f, ]+)\}, // (Kirby|Jigglypuff)', header.split('MultiJumpTops[2]', 1)[1])
        self.assertEqual([name for _, name in multi], ['Kirby', 'Jigglypuff'])
        for (values, name), kind in zip(multi, (KIND_KIRBY, KIND_PUFF)):
            got = [float(v.strip().rstrip('f')) for v in values.split(',')]
            self.assertEqual(len(got), 5)
            for g, w in zip(got, self.multi[kind]):
                self.assertAlmostEqual(g, w, delta=.0002, msg=name)
            self.assertAlmostEqual(self.tops[kind][2], self.multi[kind][0], delta=1e-9)  # The first is the double jump.
        self.assertEqual(self.tops[KIND_NANA], self.tops[KIND_POPO])

    def jump_names(self):
        import jump_tops
        return jump_tops.NAMES

    def test_the_tops_are_above_each_jumps_rise(self):
        # Sanity: each line is the jump's height plus a top between a small character's and a big one's.
        for kind, (sh, fh, dj) in self.tops.items():
            with self.subTest(fighter=self.jump_names()[kind]):
                self.assertLess(sh, fh)
                for line in (sh, fh, dj):
                    self.assertGreater(line, 15)
                    self.assertLess(line, 80)
        for kind in (KIND_KIRBY, KIND_PUFF):
            jumps = self.multi[kind]
            self.assertEqual(jumps, sorted(jumps, reverse=True))  # Each jump in the air is lower.

    def test_the_menu_row_opens_the_jump_lines_submenu(self):
        p = LinesProbe()
        self.assertEqual((p.row(OPT_LINES, 2), p.lines(10), p.lines(11)), (OPTKIND_MENU, 1, 4))
        names = [p.string(p.m.call('TestGrabsLinesRowName', row)) for row in range(4)]
        self.assertEqual(names, ['Hop Peak Lines', 'Short Hop Line Color', 'Full Hop Line Color', 'Double Jump Height'])
        self.assertEqual([p.lines_row(row, 2) for row in range(4)],
                         [OPTKIND_TOGGLE, OPTKIND_STRING, OPTKIND_STRING, OPTKIND_TOGGLE])
        for row in (1, 2):
            self.assertEqual(p.lines_row(row, 3), 15)
            self.assertEqual([p.string(p.m.call('TestGrabsLinesRowChoice', row, i)) for i in range(15)],
                             self.tt.LINE_NAMES)
        # Neither timed runs nor Free Practice grey any out.
        for free in (0, 1):
            p = LinesProbe(prefs={FREE_PRACTICE: free})
            self.assertEqual([p.lines_row(row, 1) for row in range(4)] + [p.row(OPT_LINES, 1)], [0] * 5)

    def test_the_rows_are_target_practices_saved_rows(self):
        p = LinesProbe(lines=1, double_jump=1, colors=(2, 13))
        self.assertEqual([p.lines_row(row, k) for row in range(4) for k in (0, 4)], [1, 1, 2, 2, 13, 13, 1, 1])
        for row, index, value in ((0, TP_LINES, 0), (1, TP_SH_COLOR, 4), (2, TP_FH_COLOR, 0), (3, TP_DOUBLE_JUMP, 0)):
            p.lines_menu(row, value)
            self.assertEqual(p.target_pref(index), value)
        self.assertEqual((p.lines(12), p.info(4)), (4, 0))  # Each saved once, with no retry or restart.
        # Reset Event Settings keeps them, as Target Practice's.
        p = LinesProbe(lines=1, double_jump=1, colors=(2, 13))
        p.select(OPT_DEFAULTS)
        self.assertEqual([p.target_pref(i) for i in (TP_LINES, TP_DOUBLE_JUMP, TP_SH_COLOR, TP_FH_COLOR)], [1, 1, 2, 13])
        self.assertEqual([p.lines_row(row) for row in range(4)], [1, 2, 13, 1])

    def test_its_proc_runs_after_the_fighters_and_draws_with_the_effects(self):
        p = LinesProbe()
        self.assertEqual((p.lines(3), p.lines(0), p.lines(13)), (1, 15, 1))
        self.assertEqual((p.lines(1), p.lines(2)), (MATCHGX_4, 255))  # As Target Practice's: behind the fighters.

    def test_each_characters_lines_are_the_top_of_the_character(self):
        for kind in range(27):
            if kind in self.lasers or kind == KIND_SAMUS:
                continue
            with self.subTest(fighter=self.jump_names()[kind]):
                p = self.start(kind)
                self.assertEqual(p.lines(4), kind)
                self.assertAlmostEqual(p.height(5), self.tops[kind][0], delta=.001)
                self.assertAlmostEqual(p.height(6), self.tops[kind][1], delta=.001)
                if kind not in (KIND_KIRBY, KIND_PUFF):
                    self.assertAlmostEqual(p.height(9), self.tops[kind][2], delta=.001)

    def test_fox_and_falco_get_their_laser_lines(self):
        for kind in self.lasers:
            with self.subTest(fighter=LASER_NAMES[kind]):
                p = self.start(kind)
                hops, dj = self.laser_lines(kind)
                self.assertAlmostEqual(p.height(5), hops[0], delta=.001)
                self.assertAlmostEqual(p.height(6), hops[1], delta=.001)
                self.assertAlmostEqual(p.height(9), dj, delta=.001)
        # By hand, as Target Practice's: Fox's double jump laser 40.204 + 9.5471, Falco's 41.778 + 9.3201.
        self.assertAlmostEqual(self.start(KIND_FOX).height(9), 49.751, delta=.001)
        self.assertAlmostEqual(self.start(KIND_FALCO).height(9), 51.098, delta=.001)

    def test_samus_gets_her_super_missile_lines(self):
        # T11: where a super missile from each jump's apex flies, her cannon over her feet
        # (scripts/samus_missile.py), as Fox's and Falco's are their lasers.
        p, n = self.start(KIND_SAMUS), self.missile
        self.assertAlmostEqual(p.height(5), n['short'], delta=.001)
        self.assertAlmostEqual(p.height(6), n['full'], delta=.001)
        self.assertAlmostEqual(p.height(9), n['double'], delta=.001)
        self.assertAlmostEqual(p.height(15), n['highest'], delta=.001)
        # By hand: her short hop's apex is 22.75 up, her full hop's 34.464, her double jump rises
        # 26.124, and her cannon is 9.9186 over her feet. Under the top of her character (JumpTops).
        for key, by_hand in ((5, 22.75), (6, 34.464), (9, 26.124), (15, 34.464 + 26.124)):
            self.assertAlmostEqual(p.height(key), by_hand + 9.9186, delta=.001)
        self.assertLess(p.height(5), self.tops[KIND_SAMUS][0])
        self.assertLess(p.height(6), self.tops[KIND_SAMUS][1])

    def test_the_highest_double_jump_is_from_a_full_hops_apex(self):
        for kind in range(27):
            with self.subTest(fighter=self.jump_names()[kind]):
                p = self.start(kind)
                want = self.highest(kind)
                self.assertEqual(p.lines(16), len(want))
                for got, line in zip(p.highest(), want):
                    self.assertAlmostEqual(got, line, delta=.002)
                self.assertAlmostEqual(p.height(15), want[0], delta=.002)
                self.assertGreater(p.height(15), p.height(6))  # Over the full hop's line.
        # By hand: Marth's full hop rises 2.4 on its first frame, then 2.315, 2.23 and on, 0.085 less
        # each frame down to 0.02: 2.4 + 32.69 = 35.09 at its apex, and his top reaches 41.67 above
        # that in the double jump. Kirby's and Jigglypuff's first is their first jump in the air.
        self.assertAlmostEqual(self.start(KIND_MARTH).height(15), 35.09 + self.tops[KIND_MARTH][2], delta=.002)
        for kind in (KIND_KIRBY, KIND_PUFF):
            self.assertAlmostEqual(self.start(kind).height(15) - self.apex(kind), self.multi[kind][0], delta=.002)
        # Kirby's full hop's apex is 26 up, and his first two jumps in the air start at 2 and lose
        # 0.08 a frame, 1.92 + 1.84 + ... + 0.08 = 24 each, so his second tops out 26 + 24 + 36.00
        # up and his third 26 + 48 + 29.32. Each one is higher than the last.
        kirby = self.start(KIND_KIRBY).highest()
        self.assertEqual([round(h, 2) for h in kirby[:3]], [62.53, 86.0, 103.32])
        for kind in (KIND_KIRBY, KIND_PUFF):
            lines = self.start(kind).highest()
            self.assertEqual(lines, sorted(lines))
            self.assertEqual(len(set(lines)), 5)
        # Fox's and Falco's are the laser, as Target Practice's: 81.031 and 102.598.
        self.assertAlmostEqual(self.start(KIND_FOX).height(15), 81.031, delta=.001)
        self.assertAlmostEqual(self.start(KIND_FALCO).height(15), 102.598, delta=.001)

    def test_the_highest_double_jump_tops_the_hop_lines_over_the_top_platform(self):
        for kind in (KIND_MARTH, KIND_YOSHI, KIND_FALCO, KIND_KIRBY, KIND_PUFF):
            with self.subTest(fighter=self.jump_names()[kind]):
                p = self.start(kind, lines=1, colors=(2, 13))
                jumps = p.lines(16)
                self.assertEqual(jumps, 5 if kind in (KIND_KIRBY, KIND_PUFF) else 1)
                batches, vertices = p.draw()
                # One batch, Kirby's and Jigglypuff's five lines too.
                self.assertEqual(batches, [(self.tt.GX_LINES, hop_vertices(), 12, 1), top_batch(jumps)])
                vertices = vertices[hop_vertices():]
                # Battlefield's top platform, the highest floor: each jump's line, first to last, in
                # its own dots, the first dense and the rest in groups of 2 to 5.
                want = [(x, 54.4 + line) for line, pattern in zip(p.highest(), JUMP_DOTS)
                        for dot in dashes(*BLAST, pattern) for x in dot]
                self.assertEqual(len(vertices), len(want))
                for (x, vy, z, rgba), (wx, wy) in zip(vertices, want):
                    self.assertAlmostEqual(x, wx, delta=.002)
                    self.assertAlmostEqual(vy, wy, delta=.002)
                    # The Double Jump Lines color, red, lightened as over the top platform.
                    self.assertEqual((z, rgba), (0, self.tt.line_color(1, self.tt.LIGHT)))
        # By hand, Kirby's second jump's line: pairs of dots from each multiple of 6, so from -228
        # (both before -224), -222 and -220.5, then -216 and -214.5, and on to 222 and 223.5.
        p = self.start(KIND_KIRBY, lines=1)
        _, vertices = p.draw()
        second = [x for x, y, _, _ in vertices[hop_vertices() + dot_vertices():] if abs(y - 54.4 - 86.0) < .01]
        self.assertEqual(second[:8], [-222, -221.5, -220.5, -220, -216, -215.5, -214.5, -214])
        self.assertEqual(second[-4:], [222, 222.5, 223.5, 224])
        self.assertEqual(len(second), 2 * 2 * 75)

    def test_kirby_and_jigglypuff_each_jump_in_the_air_has_its_own_line(self):
        for kind in (KIND_KIRBY, KIND_PUFF):
            for used in range(6):
                with self.subTest(fighter=self.jump_names()[kind], used=used):
                    p = self.start(kind, double_jump=1)
                    p.air(used=used, max_jumps=6, y=20)
                    # The first in the air comes with one jump used, or none off a ledge.
                    jump = max(used, 1) - 1
                    self.assertEqual(p.lines(17), jump)
                    self.assertAlmostEqual(p.height(9), self.multi[kind][jump], delta=.001)
                    # In that jump's dots.
                    batches, vertices = p.draw()
                    self.assertEqual(batches, [(self.tt.GX_LINES, 2 * len(dashes(*BLAST, JUMP_DOTS[jump])), 12, 1)])
                    for (x, *_), wx in zip(vertices, [x for dot in dashes(*BLAST, JUMP_DOTS[jump]) for x in dot]):
                        self.assertAlmostEqual(x, wx, delta=.002)
        # Everyone else's is the first jump's, however many they've used.
        for kind in (KIND_MARTH, KIND_FOX):
            p = self.start(kind)
            p.air(used=1, max_jumps=6)
            self.assertEqual(p.lines(17), 0)

    def test_the_hop_lines_go_over_each_floor_in_their_colors(self):
        for kind in (KIND_MARTH, KIND_FOX):
            with self.subTest(kind=kind):
                p = self.start(kind, lines=1, colors=(2, 13))
                hops = [p.height(5), p.height(6)]
                batches, vertices = p.draw()
                self.assertEqual(batches, [(self.tt.GX_LINES, hop_vertices(), 12, 1), top_batch()])
                vertices = vertices[:hop_vertices()]
                floors = [(BLAST[0], BLAST[1], 0, self.tt.DARK), (BLAST[0], 0, 27.2, self.tt.BASE),
                          (BLAST[0], BLAST[1], 54.4, self.tt.LIGHT), (0, BLAST[1], 27.2, self.tt.BASE)]
                want = []
                for left, right, y, shade in floors:
                    for hop, color, pattern in zip(hops, (2, 13), HOPS):
                        rgba = self.tt.line_color(color, shade)
                        for s, e in dashes(left, right, pattern):
                            want += [(s, y + hop, rgba), (e, y + hop, rgba)]
                self.assertEqual(len(vertices), len(want))
                for (x, y, z, rgba), (wx, wy, wrgba) in zip(vertices, want):
                    self.assertAlmostEqual(x, wx, delta=.002)
                    self.assertAlmostEqual(y, wy, delta=.002)
                    self.assertEqual((z, rgba), (0, wrgba))
        # A color out of range draws the default, Sky Blue or Gray.
        p = self.start(lines=1, colors=(15, 99))
        _, vertices = p.draw()
        first_fh = 2 * len(dashes(*BLAST, SHORT_HOP))  # The main floor's full hop line comes after its short hop's dashes.
        self.assertEqual((vertices[0][3], vertices[first_fh][3]),
                         (self.tt.line_color(self.tt.SKY_BLUE, self.tt.DARK), self.tt.line_color(self.tt.GRAY, self.tt.DARK)))

    def test_the_rows_draw_at_once_and_only_what_they_say(self):
        p = self.start()
        self.assertEqual(p.draw(), ([], []))
        p.lines_menu(0, 1)
        self.assertEqual(p.draw()[0], [(self.tt.GX_LINES, hop_vertices(), 12, 1), top_batch()])
        p.lines_menu(3, 1)
        self.assertEqual(p.draw()[0], [(self.tt.GX_LINES, hop_vertices(), 12, 1), top_batch(),
                                       (self.tt.GX_LINES, dot_vertices(), 12, 1)])  # Hops, then this.
        p.lines_menu(0, 0)
        self.assertEqual(p.draw()[0], [(self.tt.GX_LINES, dot_vertices(), 12, 1)])
        # Behind the paused menu too, but on no other pass.
        p.m.call('TestGrabsPause', 1)
        self.assertEqual(len(p.draw()[0]), 1)
        p.m.call('TestGrabsPause', 0)
        for pass_ in (1, 2, 3):  # The lines draw on pass 0.
            self.assertEqual(p.draw(pass_), ([], []))

    def test_hop_peak_lines_you_shows_the_hop_lines_with_the_row_off(self):
        """The global Hop Peak Lines (You) leaves Grabs-ercise to draw them (own_hop_lines),
        so they show as the row's do, and the row stays Off."""
        p = self.start()
        p.m.call('TestGrabsHopLinesYou', 1)
        self.assertEqual(p.draw()[0], [(self.tt.GX_LINES, hop_vertices(), 12, 1), top_batch()])
        self.assertEqual(p.lines_row(0), 0)
        p.m.call('TestGrabsHopLinesYou', 0)
        self.assertEqual(p.draw(), ([], []))

    def test_nothing_before_your_first_frame(self):
        p = LinesProbe(lines=1, double_jump=1)
        p.air()
        self.assertEqual(p.draw(), ([], []))  # Your heights aren't known yet.
        p.track()
        self.assertEqual(len(p.draw()[0]), 3)  # The hop lines, the highest double jump's and the double jump's.

    def test_the_double_jump_line_spans_the_stage_from_where_you_are(self):
        for kind in (KIND_MARTH, KIND_YOSHI, KIND_FALCO):
            with self.subTest(kind=kind):
                p = self.start(kind, double_jump=1)
                p.m.call('TestGrabsBlast', -230500, 198250)
                p.air(x=150, y=33.5)
                batches, vertices = p.draw()
                self.assertEqual(batches, [(self.tt.GX_LINES, dot_vertices((-230.5, 198.25)), 12, 1)])
                y = 33.5 + p.height(9)
                dots = [x for dot in dashes(-230.5, 198.25, DOTS) for x in dot]
                self.assertEqual(len(vertices), len(dots))
                for (x, vy, z, rgba), wx in zip(vertices, dots):
                    self.assertAlmostEqual(x, wx, delta=.002)
                    self.assertAlmostEqual(vy, y, delta=.002)
                    self.assertEqual((z, rgba), (0, self.tt.DJ_RED))

    def ready(self, kind, **air):
        p = self.start(kind)
        p.air(**air)
        return p.lines(14)

    def test_the_double_jump_line_shows_only_while_the_jump_can_come(self):
        for kind in (KIND_MARTH, KIND_FOX, KIND_PEACH):
            with self.subTest(kind=kind):
                for state, atk in ((ASID_JUMPF, ATK_NONE), (ASID_FALL, ATK_NONE), (ASID_ATTACKAIRN, ATK_NAIR),
                                   (SPECIAL, ATK_SPECIALN), (SPECIAL, ATK_SPECIALLW)):
                    self.assertEqual(self.ready(kind, state=state, atk=atk), 1, (state, atk))
                self.assertEqual(self.ready(kind, used=0), 1)  # Off the edge with both jumps.
                for air in ({'air': 0}, {'used': 2}, {'used': 3}):
                    self.assertEqual(self.ready(kind, **air), 0, air)
                for state in (ASID_DEADDOWN, ASID_REBIRTHWAIT, ASID_FALLSPECIAL, ASID_FALLSPECIALB, ASID_ESCAPEAIR,
                              ASID_CLIFFCATCH, ASID_CLIFFWAIT, ASID_CLIFFESCAPEQUICK):
                    self.assertEqual(self.ready(kind, state=state), 0, state)
                for state in (ASID_REBIRTHWAIT + 1, ASID_FALLSPECIAL - 1, ASID_FALLSPECIALB + 1):
                    self.assertEqual(self.ready(kind, state=state), 1, state)

    def test_up_b_takes_it_away_but_yoshis_and_jigglypuffs(self):
        for kind in range(27):
            with self.subTest(fighter=self.jump_names()[kind]):
                keeps = kind in (KIND_YOSHI, KIND_PUFF)
                self.assertEqual(self.ready(kind, state=SPECIAL, atk=ATK_SPECIALHI, max_jumps=6), keeps)

    def test_a_side_b_that_ends_helpless_takes_it_away(self):
        # Those that enter FallSpecial in the air (ftCo_80096900).
        helpless = {KIND_FOX, KIND_FALCO, KIND_FALCON, KIND_GANON, KIND_POPO, KIND_NANA, KIND_YOSHI, KIND_ZELDA}
        for kind in range(27):
            with self.subTest(fighter=self.jump_names()[kind]):
                self.assertEqual(self.ready(kind, state=SPECIAL, atk=ATK_SPECIALS, max_jumps=6), kind not in helpless)

    def test_the_line_holds_at_the_jumps_peak_until_landing(self):
        for kind in (KIND_MARTH, KIND_NESS, KIND_FALCO):
            for jump in (ASID_JUMPAERIALF, ASID_JUMPAERIALB):
                with self.subTest(kind=kind, jump=jump):
                    p = self.start(kind, double_jump=1)
                    p.air(x=4, y=23.5); p.track()
                    held = 23.5 + p.height(9)
                    self.assertEqual(p.lines(7), 0)
                    p.air(used=2, state=jump, x=4.5, y=27.9); p.track()  # The jump's first frame.
                    self.assertEqual((p.lines(7), round(p.height(8), 3)), (1, round(held, 3)))
                    for x, y, state, atk in ((11, 50, jump, ATK_NONE), (8, 40, ASID_ATTACKAIRN, ATK_NAIR),
                                             (6, 5, ASID_FALLSPECIAL, ATK_NONE)):
                        p.air(used=2, state=state, atk=atk, x=x, y=y); p.track()
                        _, vertices = p.draw()
                        self.assertAlmostEqual(vertices[0][1], held, delta=.002)
                        self.assertEqual({v[3] for v in vertices}, {self.tt.DJ_HELD})  # Darkened.
                    # Paused, the proc does nothing: a landing isn't seen until the match goes on.
                    p.m.call('TestGrabsPause', 1)
                    p.air(air=0, used=0); p.track()
                    self.assertEqual(p.lines(7), 1)
                    p.m.call('TestGrabsPause', 0)
                    p.track()
                    self.assertEqual((p.lines(7), p.draw()), (0, ([], [])))

    def test_the_ledge_or_a_ko_ends_it_and_up_b_holds_nothing(self):
        for end in (ASID_CLIFFCATCH, ASID_CLIFFWAIT, ASID_DEADDOWN, ASID_REBIRTHWAIT):
            with self.subTest(end=end):
                p = self.start(double_jump=1)
                p.air(used=2, state=ASID_JUMPAERIALF); p.track()
                self.assertEqual(p.lines(7), 1)
                p.air(used=2, state=end); p.track()
                self.assertEqual(p.lines(7), 0)
        p = self.start(double_jump=1)
        for state, atk in ((SPECIAL, ATK_SPECIALHI), (ASID_FALLSPECIAL, ATK_NONE), (ASID_JUMPAERIALF, ATK_NONE)):
            p.air(used=2, state=state, atk=atk); p.track()
            self.assertEqual((p.lines(7), p.draw()), (0, ([], [])))

    def dot_lines(self, p):
        """The double jump's lines as drawn, each (y, color, vertices), and the batches' counts."""
        batches, vertices = p.draw()
        lines, at = [], 0
        for _, count, _, _ in batches:
            line = vertices[at:at + count]
            self.assertEqual(len({(v[1], v[3]) for v in line}), 1)
            lines.append((line[0][1], line[0][3], count))
            at += count
        return lines

    def test_kirby_and_jigglypuff_hold_the_last_jump_used_and_show_the_next(self):
        dots = lambda jump: 2 * len(dashes(*BLAST, JUMP_DOTS[jump]))
        for kind, states in ((KIND_KIRBY, (0, 5)), (KIND_PUFF, (0,))):
            for offset in states:
                with self.subTest(kind=kind, offset=offset):
                    p = self.start(kind, double_jump=1)
                    p.air(used=1, max_jumps=6, y=10); p.track()
                    held = 10 + self.multi[kind][0]
                    for used in range(2, 7):
                        p.air(used=used, max_jumps=6, state=MULTI_JUMP_FIRST + offset + used - 2, y=10 * used)
                        p.track()
                        self.assertEqual(p.lines(7), 1)
                        # The jump just used holds darkened, where its line was the frame before,
                        # in its dots; only the last one used.
                        lines = self.dot_lines(p)
                        self.assertAlmostEqual(lines[0][0], held, delta=.002)
                        self.assertEqual(lines[0][1:], (self.tt.DJ_HELD, dots(used - 2)))
                        if used < 6:  # The next jump's live, in its sparser dots, on top.
                            live = 10 * used + self.multi[kind][used - 1]
                            self.assertEqual(len(lines), 2)
                            self.assertAlmostEqual(lines[1][0], live, delta=.002)
                            self.assertEqual(lines[1][1:], (self.tt.DJ_RED, dots(used - 1)))
                            held = live
                        else:
                            self.assertEqual(len(lines), 1)  # None to come after the last.
                    # The last one used holds through aerials and the fall.
                    for state in (ASID_ATTACKAIRN, ASID_FALL):
                        p.air(used=6, max_jumps=6, state=state, y=-20); p.track()
                        self.assertEqual([line[1:] for line in self.dot_lines(p)], [(self.tt.DJ_HELD, dots(4))])
                    # Landing lets it go and gives them back.
                    p.air(air=0, used=0, max_jumps=6, state=ASID_JUMPF, y=0); p.track()
                    self.assertEqual((p.lines(7), p.draw()), (0, ([], [])))
                    p.air(used=1, max_jumps=6, y=5); p.track()
                    lines = self.dot_lines(p)
                    self.assertEqual(len(lines), 1)
                    self.assertAlmostEqual(lines[0][0], 5 + self.multi[kind][0], delta=.002)
                    self.assertEqual(lines[0][1:], (self.tt.DJ_RED, dots(0)))
        # A jump in the air holds only when it's counted: staying in it, an aerial, or a jump state
        # with no jump used, holds nothing new.
        p = self.start(KIND_KIRBY, double_jump=1)
        p.air(used=1, max_jumps=6, y=10); p.track()
        for state in (MULTI_JUMP_FIRST, MULTI_JUMP_FIRST + 1):
            p.air(used=1, max_jumps=6, state=state, y=20); p.track()
            self.assertEqual(p.lines(7), 0)
        # Someone else's state 341 isn't a jump.
        p = self.start(KIND_MARTH, double_jump=1)
        p.air(used=2, state=MULTI_JUMP_FIRST); p.track()
        self.assertEqual(p.lines(7), 0)
        # Nor are Jigglypuff's states past her five.
        p = self.start(KIND_PUFF, double_jump=1)
        p.air(used=1, max_jumps=6); p.track()
        p.air(used=2, max_jumps=6, state=MULTI_JUMP_FIRST + 5); p.track()
        self.assertEqual(p.lines(7), 0)

    def test_zelda_and_sheik_swap_lines_in_the_match(self):
        p = self.start(KIND_ZELDA)
        self.assertAlmostEqual(p.height(5), self.tops[KIND_ZELDA][0], delta=.001)
        p.you(KIND_SHEIK)
        p.track()
        self.assertEqual(p.lines(4), KIND_SHEIK)
        self.assertAlmostEqual(p.height(5), self.tops[KIND_SHEIK][0], delta=.001)
        self.assertAlmostEqual(p.height(9), self.tops[KIND_SHEIK][2], delta=.001)

    def test_a_retry_starts_over(self):
        p = self.start(KIND_SHEIK, double_jump=1)
        p.air(used=2, state=ASID_JUMPAERIALF); p.track()
        self.assertEqual(p.lines(7), 1)
        p.m.call('TestGrabsInit', BATTLEFIELD, FOX, 0)
        self.assertEqual((p.lines(4), p.lines(7), p.draw()), (-1, 0, ([], [])))


if __name__ == '__main__':
    unittest.main()
