"""Execute the production Passing Practice Co-op event against a small engine, frame by frame.

tests/coop_passing_probe.c supplies the enemy's flight (gravity, knockback
that decays like the game's), hitlag, hitstun, its double jump, Final
Destination's floor, ledge and blast zones, around the real Event_Think. The
two humans' hits are scripted: the enemy launched at a given speed.

python tests/test_coop_passing.py -v
"""
from pathlib import Path
import subprocess
import unittest
import test_settings as fixtures  # Puts build/test-deps on sys.path first.
from test_lowlaser import load_probe

ROOT = Path(__file__).resolve().parents[1]
SERVE, VOLLEY, RESULT = range(3)
(PERCENT_ROW, MODE_ROW, HITSTUN_ROW, DISTANCE_ROW, SIDE_ROW, P1_FACING_ROW, P2_FACING_ROW, SPOT_ROW, HEIGHT_ROW,
 FRIENDLY_FIRE_ROW) = range(10)
FROZEN, RISING = range(2)
OFF, ON = range(2)
LEFT, RIGHT, RANDOM = range(3)
TOWARD, AWAY = range(2)
NEAR1, TOWARD1, MIDDLE, TOWARD2, NEAR2 = range(5)
HEIGHTS = (14, 22, 32, 45)
DISTANCES = (20, 30, 42, 55, 70)
HMN, CPU, NOBODY = 0, 1, 3
DPAD_LEFT, DPAD_RIGHT, DPAD_DOWN = 1, 2, 4
RESULT_FRAMES = 45
WHITE, CYAN, RED, GREEN = 0xFFFFFF, 0x00FFFF, 0xFF2828, 0x50FF50
NEW_BEST_SFX = 303
# Passing Practice CPU Partner's rows this menu shows (TMPassingPreference) and this
# event's own (TMCoopPassingPreference), with their defaults.
PASS_PERCENT, PASS_MODE, PASS_HITSTUN, PASS_DISTANCE = 1, 2, 3, 4
COOP_DEFAULTS = (LEFT, TOWARD, TOWARD, MIDDLE, 0, ON)


def build():
    subprocess.run([
        'C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe', '-O2', '-w',
        '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestCoopInit,--unresolved-symbols=ignore-all',
        'tests/coop_passing_probe.c', '-o', 'build/coop-passing-probe.elf'
    ], cwd=ROOT, check=True)


def signed(value):
    return value - (1 << 32) if value & 0x80000000 else value


def ports(*kinds):
    """Each port's kind, from port 1 up, packed for TestCoopInit."""
    kinds = list(kinds) + [NOBODY] * (4 - len(kinds))
    return sum(kind << (8 * i) for i, kind in enumerate(kinds))


class Event:
    """One run of the event: two humans and the enemy CPU, by port."""
    def __init__(self, kinds=(HMN, HMN, CPU), coop=None, passing=None):
        self.m = fixtures.Machine()
        load_probe(self.m, 'coop-passing-probe.elf', 'TestCoopInit')
        for index, value in (coop or {}).items():
            self.m.call('TestCoopSetPreference', 1, index, value)
        for index, value in (passing or {}).items():
            self.m.call('TestCoopSetPreference', 0, index, value)
        self.m.call('TestCoopInit', ports(*kinds))
        self.step()

    def info(self, key): return signed(self.m.call('TestCoopInfo', key))
    def step(self, frames=1): self.m.call('TestCoopThink', frames)
    def string(self, pointer): return bytes(self.m.cpu.mem_read(pointer, 48)).split(b'\0', 1)[0].decode()
    def text(self, row): return self.string(self.m.call('TestCoopText', row))
    def hud(self):
        """Passes, the team's row, then the lower port's corner and the higher's."""
        return [self.text(row) for row in range(4)]
    def place(self, row):
        """Where a HUD row's text is, and how it lines up: 0 left, 1 center, 2 right."""
        return self.info(400 + row), self.info(500 + row), self.info(600 + row)
    def row_name(self, row): return self.string(self.m.call('TestCoopRowName', row))
    def value_name(self, row, value): return self.string(self.m.call('TestCoopValueName', row, value))
    def color(self, row): return self.info(300 + row)
    def choose(self, row, value): self.m.call('TestCoopChoose', row, value)
    def preference(self, coop, index): return signed(self.m.call('TestCoopPreference', coop, index))
    def coop_preferences(self): return tuple(self.preference(1, i) for i in range(6))
    def phase(self): return self.info(0)
    def passes(self): return self.info(1)
    def last(self): return self.info(2)
    def kills(self): return self.info(5)
    def tally(self): return (self.info(6), self.info(7)), (self.info(8), self.info(9))
    def enemy(self): return self.info(10) / 10, self.info(11) / 10
    def float_spot(self): return self.info(14) / 10, self.info(15) / 10
    def x(self, port): return self.info(100 + port) / 10
    def facing(self, port): return self.info(200 + port)
    def loads(self): return self.info(16)

    def press(self, port, buttons):
        self.m.call('TestCoopPad', port, buttons)
        self.step()
        self.m.call('TestCoopPad', -1, 0)

    def hit(self, port, vx=0.0, vy=1.5, damage=8, hitstun=20, frames=6):
        """A hit by the player at `port`, then a few frames of its flight."""
        self.m.call('TestCoopHit', port, int(vx * 100) & 0xFFFFFFFF, int(vy * 100) & 0xFFFFFFFF, damage, hitstun)
        self.step(frames)

    def off_the_edge(self):
        """From high up near P2 at Very Far, a hit with a short hitstun that
        carries the enemy past the stage's right edge before it falls."""
        self.choose(SPOT_ROW, NEAR2)
        self.choose(DISTANCE_ROW, 4)
        self.choose(HEIGHT_ROW, 3)
        self.step()
        self.hit(1, vx=4, vy=0.5, hitstun=10, frames=40)

    def until(self, phase, limit=600):
        for _ in range(limit):
            if self.phase() == phase:
                return True
            self.step()
        return self.phase() == phase


class CoopPassingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def test_the_players_start_apart_facing_each_other_and_the_enemy_hangs_between_them(self):
        e = Event()
        self.assertEqual((e.info(18), e.info(19), e.info(20)), (0, 1, 2))
        self.assertEqual(e.info(21), 1)
        self.assertEqual(e.loads(), 1)
        # Left: the lower port on the left, Medium (42) apart, around the middle.
        self.assertEqual((e.x(0), e.x(1)), (-21, 21))
        self.assertEqual((e.facing(0), e.facing(1)), (1, -1))
        self.assertEqual(e.phase(), SERVE)
        self.assertEqual(e.info(13), 1)
        # Its body (8 over its feet) is Low's 14 over the ground, in the middle.
        self.assertEqual(e.float_spot(), (0, 6))
        e.step(300)  # It waits as long as it takes.
        self.assertEqual((e.phase(), e.info(13), e.enemy()), (SERVE, 1, (0, 6)))

    def test_side_facing_distance_spot_and_height_place_everyone(self):
        e = Event()
        e.choose(SIDE_ROW, RIGHT)
        e.step()
        self.assertEqual((e.x(0), e.x(1)), (21, -21))
        self.assertEqual((e.facing(0), e.facing(1)), (-1, 1))
        e.choose(P1_FACING_ROW, AWAY)
        e.step()
        self.assertEqual((e.facing(0), e.facing(1)), (1, 1))
        e.choose(P2_FACING_ROW, AWAY)
        e.step()
        self.assertEqual((e.facing(0), e.facing(1)), (1, -1))
        e.choose(SIDE_ROW, LEFT)
        for distance, apart in enumerate(DISTANCES):
            e.choose(DISTANCE_ROW, distance)
            e.step()
            self.assertEqual((e.x(0), e.x(1)), (-apart / 2, apart / 2))
        e.choose(DISTANCE_ROW, 2)
        # Near a player is 9 in front of them, toward the other; Toward is
        # halfway from there to the middle.
        for spot, x in ((NEAR1, -12), (TOWARD1, -6), (MIDDLE, 0), (TOWARD2, 6), (NEAR2, 12)):
            with self.subTest(spot=spot):
                e.choose(SPOT_ROW, spot)
                e.step()
                self.assertEqual(e.float_spot(), (x, 6))
                e.step(3)  # Its hurtboxes catch up: it stays on the spot.
                self.assertEqual((e.float_spot(), e.enemy()), ((x, 6), (x, 6)))
        e.choose(DISTANCE_ROW, 0)  # Very Close: 20 apart, so near is the middle less 1.
        e.choose(SPOT_ROW, NEAR2)
        e.step()
        self.assertEqual(e.float_spot()[0], 1)
        e.choose(SPOT_ROW, MIDDLE)
        for height, over in enumerate(HEIGHTS):
            e.choose(HEIGHT_ROW, height)
            e.step()
            self.assertAlmostEqual(e.float_spot()[1], over - 8, places=4)
        e.choose(SIDE_ROW, RANDOM)
        e.m.call('TestCoopRandom', 1)
        e.step()
        self.assertGreater(e.x(0), e.x(1))
        e.m.call('TestCoopRandom', 0)
        e.choose(HEIGHT_ROW, 0)
        e.step()
        self.assertLess(e.x(0), e.x(1))

    def test_a_pass_is_a_hit_by_the_player_who_did_not_touch_it_last(self):
        e = Event()
        e.hit(0)  # The serve: not a pass.
        self.assertEqual((e.phase(), e.passes(), e.last()), (VOLLEY, 0, 0))
        e.hit(0)  # However many times P1 hits it first.
        self.assertEqual((e.passes(), e.last()), (0, 0))
        e.hit(1)
        self.assertEqual((e.passes(), e.last(), e.tally()), (1, 1, ((0, 0), (1, 0))))
        e.hit(0)
        e.hit(1)
        e.hit(1)
        self.assertEqual((e.passes(), e.tally()), (3, ((1, 0), (2, 0))))
        self.assertEqual(e.hud()[0], 'Passes: 3')
        self.assertEqual(e.hud()[2:], ['P1 Passes: 1  Kills: 0', 'P2 Passes: 2  Kills: 0'])
        # The team's row is white, so it isn't mistaken for a controller port's color.
        self.assertEqual([e.color(row) for row in range(4)], [WHITE, WHITE, 0xFF5050, 0x5A8CFF])
        # It lands: the volley's over, a new best.
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.info(3), e.info(23), e.color(0)), (3, NEW_BEST_SFX, CYAN))
        self.assertEqual(e.hud()[1], 'Session Best Frozen %: 3  Team Kills: 0')
        loads = e.loads()
        e.step(RESULT_FRAMES)
        self.assertEqual((e.phase(), e.passes(), e.loads(), e.info(13)), (SERVE, 0, loads + 1, 1))
        # Each player's counts are the session's.
        self.assertEqual(e.tally(), ((1, 0), (2, 0)))
        # A shorter volley is red, and the best stays.
        e.hit(1)
        e.hit(0)
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.info(3), e.color(0), e.tally()), (3, RED, ((2, 0), (2, 0))))

    def test_a_ko_in_the_volley_is_a_kill_for_whoever_touched_it_last(self):
        e = Event()
        e.hit(0)
        e.hit(1, vx=6, vy=4, hitstun=200, frames=1)
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.kills(), e.tally(), e.info(27)), (1, ((0, 0), (1, 1)), 1))
        self.assertEqual(e.hud()[1], 'Session Best Frozen %: 1  Team Kills: 1')
        self.assertEqual(e.hud()[3], 'P2 Passes: 1  Kills: 1')
        e.step(RESULT_FRAMES)
        # P1 sends it off the top on the serve: a kill with no pass, green.
        e.hit(0, vy=8, hitstun=200, frames=1)
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.kills(), e.tally(), e.passes()), (2, ((0, 1), (1, 1)), 0))
        self.assertEqual(e.color(0), GREEN)
        # A spike under the stage still in hitstun is a kill too: off the
        # stage's right edge first, then down.
        e.step(RESULT_FRAMES)
        e.off_the_edge()
        self.assertGreater(e.enemy()[0], 85.6)
        self.assertEqual(e.phase(), VOLLEY)
        e.hit(0, vx=0, vy=-4, hitstun=200, frames=1)
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.kills(), e.tally()[0]), (3, (1, 2)))

    def test_a_ko_after_the_volley_is_over_is_no_kill(self):
        e = Event()
        # A short hitstun off the edge: it falls 40 under the stage out of
        # hitstun, which is over before it reaches the blast zone.
        e.off_the_edge()
        self.assertTrue(e.until(RESULT, 400))
        self.assertLess(e.enemy()[1], -40)
        self.assertEqual((e.kills(), e.info(27)), (0, 0))
        e.step(RESULT_FRAMES - 1)
        self.assertEqual(e.kills(), 0)

    def test_the_volley_ends_on_the_ledge_a_timeout_or_a_human_ko(self):
        e = Event()
        e.hit(0)
        e.m.call('TestCoopEnemyOnLedge')
        e.step()
        self.assertEqual(e.phase(), RESULT)
        e.step(RESULT_FRAMES)
        e.hit(0, vy=0, hitstun=10000, frames=1)
        e.m.call('TestCoopHold')  # Held still in the air: it never lands.
        e.step(8 * 60 - 1)
        self.assertEqual(e.phase(), VOLLEY)
        e.step(2)
        self.assertEqual(e.phase(), RESULT)
        e.step(RESULT_FRAMES)
        e.hit(1)
        e.m.call('TestCoopKill', 0)
        e.step()
        self.assertEqual((e.phase(), e.kills()), (RESULT, 0))
        # Before a hit, a KO starts over at once.
        e.step(RESULT_FRAMES)
        loads = e.loads()
        e.m.call('TestCoopKill', 1)
        e.step()
        self.assertEqual((e.phase(), e.loads()), (SERVE, loads + 1))

    def test_a_grab_out_of_the_float_waits_and_a_release_unhurt_starts_over(self):
        e = Event()
        e.m.call('TestCoopGrab', 1)
        e.step(30)
        self.assertEqual((e.phase(), e.info(13)), (SERVE, 0))
        loads = e.loads()
        e.m.call('TestCoopGrab', -1)
        e.step()
        self.assertEqual((e.phase(), e.loads(), e.info(13)), (SERVE, loads + 1, 1))
        # A throw is damage: P2's touch.
        e.m.call('TestCoopGrab', 1)
        e.step()
        e.hit(1)
        self.assertEqual((e.phase(), e.last()), (VOLLEY, 1))

    def test_frozen_percent_resets_each_hit_and_rising_adds_up(self):
        e = Event(passing={PASS_PERCENT: 6})
        self.assertEqual(e.info(12), 60)
        e.hit(0, damage=10)
        self.assertEqual(e.info(12), 60)
        e.choose(MODE_ROW, RISING)
        e.step()
        e.hit(0, damage=10)
        e.hit(1, damage=12)
        self.assertEqual(e.info(12), 82)
        self.assertTrue(e.until(RESULT))
        self.assertEqual((e.info(3), e.info(4)), (0, 1))
        self.assertEqual(e.hud()[1], 'Session Best Rising %: 1  Team Kills: 0')

    def test_reset_if_hitstun_ends_jumps_away_from_the_nearer_player(self):
        e = Event(passing={PASS_HITSTUN: ON})
        e.hit(0)
        # P2's pass toward P1: when its hitstun is over, P1 is nearer.
        e.hit(1, vx=-1, vy=2, hitstun=8, frames=1)
        self.assertTrue(e.until(RESULT, 60))
        x = e.enemy()[0]
        self.assertLess(abs(x - e.x(0)), abs(x - e.x(1)))
        self.assertEqual((e.passes(), e.info(26)), (1, 1))  # Away from P1, on its left.
        self.assertEqual((e.info(24), e.info(25)), (1, 127))
        self.assertEqual(e.info(27), 0)

    def test_either_players_d_pad_picks_their_own_side_and_facing(self):
        e = Event()
        loads = e.loads()
        e.press(1, DPAD_LEFT)  # P2 on the left: P1's side is Right.
        self.assertEqual(e.preference(1, 0), RIGHT)
        self.assertEqual(e.loads(), loads + 1)
        self.assertLess(e.x(1), e.x(0))
        e.press(1, DPAD_RIGHT)
        self.assertEqual(e.preference(1, 0), LEFT)
        e.press(0, DPAD_RIGHT)
        self.assertEqual(e.preference(1, 0), RIGHT)
        self.assertGreater(e.x(0), e.x(1))
        e.press(1, DPAD_DOWN)
        self.assertEqual(e.coop_preferences()[1:3], (TOWARD, AWAY))
        self.assertEqual(e.facing(1), -1)  # Away from P1, which is on its right.
        e.press(0, DPAD_DOWN)
        self.assertEqual(e.coop_preferences()[1:3], (AWAY, AWAY))
        self.assertEqual(e.facing(0), 1)
        # The enemy's pad does nothing.
        loads = e.loads()
        e.press(2, DPAD_LEFT)
        self.assertEqual((e.loads(), e.preference(1, 0)), (loads, RIGHT))

    def test_rows_save_to_passing_practice_and_this_events_bits_and_load_at_init(self):
        e = Event()
        e.choose(PERCENT_ROW, 12)
        e.choose(MODE_ROW, RISING)
        e.choose(HITSTUN_ROW, ON)
        e.choose(DISTANCE_ROW, 4)
        self.assertEqual(tuple(e.preference(0, i) for i in (PASS_PERCENT, PASS_MODE, PASS_HITSTUN, PASS_DISTANCE)),
                         (12, RISING, ON, 4))
        self.assertEqual(e.preference(0, 0), 2)  # Teammate Aerial isn't this event's.
        for row, value in ((SIDE_ROW, RANDOM), (P1_FACING_ROW, AWAY), (P2_FACING_ROW, AWAY), (SPOT_ROW, NEAR1),
                           (HEIGHT_ROW, 3), (FRIENDLY_FIRE_ROW, OFF)):
            e.choose(row, value)
        self.assertEqual(e.coop_preferences(), (RANDOM, AWAY, AWAY, NEAR1, 3, OFF))
        saved = Event(coop=dict(enumerate((RIGHT, AWAY, TOWARD, NEAR2, 2, OFF))), passing={PASS_DISTANCE: 0})
        self.assertEqual((saved.x(0), saved.x(1)), (10, -10))
        self.assertEqual((saved.facing(0), saved.facing(1)), (1, 1))
        self.assertAlmostEqual(saved.float_spot()[1], HEIGHTS[2] - 8, places=4)
        self.assertEqual(saved.info(22), 0)

    def test_friendly_fire_is_the_live_match_rule(self):
        e = Event()
        self.assertEqual(e.info(22), 1)
        e.choose(FRIENDLY_FIRE_ROW, OFF)
        self.assertEqual(e.info(22), 0)
        e.step()
        self.assertEqual(e.info(22), 0)
        e.choose(FRIENDLY_FIRE_ROW, ON)
        e.step()
        self.assertEqual(e.info(22), 1)

    def test_the_menu_and_hud_name_the_players_by_their_ports(self):
        e = Event(kinds=(HMN, CPU, HMN))
        self.assertEqual((e.info(18), e.info(19), e.info(20)), (0, 2, 1))
        self.assertEqual((e.row_name(SIDE_ROW), e.row_name(P1_FACING_ROW), e.row_name(P2_FACING_ROW)),
                         ('P1 Side', 'P1 Facing', 'P3 Facing'))
        self.assertEqual([e.value_name(SPOT_ROW, i) for i in range(5)],
                         ['Near P1', 'Toward P1', 'Middle', 'Toward P3', 'Near P3'])
        self.assertEqual(e.hud()[2:], ['P1 Passes: 0  Kills: 0', 'P3 Passes: 0  Kills: 0'])
        self.assertEqual(e.color(3), 0xFFE141)
        e.hit(2)
        e.hit(0)
        self.assertEqual(e.tally(), ((1, 0), (0, 0)))
        # P3's D-pad is the second player's, and port 2's is the enemy's.
        e.press(2, DPAD_LEFT)
        self.assertEqual(e.preference(1, 0), RIGHT)
        loads = e.loads()
        e.press(1, DPAD_LEFT)
        self.assertEqual((e.loads(), e.preference(1, 0)), (loads, RIGHT))

    def test_passes_are_under_the_timer_the_team_row_at_the_bottom_and_each_player_under_the_stocks(self):
        e = Event()
        self.assertEqual(e.info(29), 1)
        self.assertEqual(e.hud()[:2], ['Passes: 0', 'Session Best Frozen %: --  Team Kills: 0'])
        # Passes under the timer, and the team's row centered at the bottom edge.
        self.assertEqual((e.place(0), e.place(1)), ((320, 70, 1), (320, 443, 1)))
        # The lower port lines up on the left side, the higher port on the right,
        # both on one line just under the stock icons.
        self.assertEqual((e.place(2), e.place(3)), ((50, 371, 0), (590, 371, 2)))
        # By port, like the controller ports: P2 is on the left with P3, and on
        # the right with P1.
        for kinds, corners in (((CPU, HMN, HMN), ('P2', 'P3')), ((HMN, HMN, CPU), ('P1', 'P2')),
                               ((CPU, NOBODY, HMN, HMN), ('P3', 'P4'))):
            with self.subTest(kinds=kinds):
                e = Event(kinds=kinds)
                self.assertEqual(tuple(row.split()[0] for row in e.hud()[2:]), corners)

    def test_without_a_second_human_nothing_starts_and_the_hud_hides(self):
        e = Event(kinds=(HMN, CPU))
        self.assertEqual((e.info(21), e.info(19), e.loads()), (0, -1, 0))
        e.step(20)
        self.assertEqual((e.info(13), e.info(28)), (0, 1))


if __name__ == '__main__':
    unittest.main(verbosity=2)
