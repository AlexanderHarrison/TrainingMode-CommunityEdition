"""Execute the production 2v1 Grab Punish event, frame by frame."""
from pathlib import Path
import re
import subprocess
import unittest
import test_settings as fixtures
from test_lowlaser import load_probe

ROOT = Path(__file__).resolve().parents[1]
HMN, MATE, ENEMY = 0, 1, 2
WAIT, CATCH = 14, 0xD4
DPAD_LEFT = 1
PERCENT_ROW, MATE_PERCENT_ROW, MASH_ROW, MASH_RELEASE_ROW, RELEASE_ROW = 2, 3, 4, 5, 7
NO_MASH, MEDIUM, EXTREME, INHUMAN = 0, 2, 4, 5
GROUND, AIR, RANDOM = 0, 1, 2  # Mash Out Release.
A_B, X_Y = 0x300, 0xC00
FALL, LANDING = 0x1D, 0x2A
DEAD_UP_STAR, DOWN_BOUND_U, DOWN_WAIT_U, DOWN_STAND_U = 0x4, 0xB7, 0xB8, 0xBA
MASH_RATES = (1, 2, 3, 4, 5, 6)  # Timer taken a frame by each setting, in menu order.
RED, WHITE, YELLOW = 0xFF2828, 0xFFFFFF, 0xFFF000
RED_PULSE = (180, 140, 100, 60, 20, 60, 100, 140)
SETUP, GRAB, RELEASE, RESOLVE, FOLLOWUP = range(5)
GRACE, GRAB_WINDOW = 12, 30
OFF_STAGE = 85.5 + 40  # The probe's Final Destination edge, plus Grabs-ercise's juggle room.
SUCCESS_SFX, PARTIAL_SFX, FAILURE_SFX = 303, 0xAD, 0xAF
MASH_BUTTONS = 0xF00  # A, B, X and Y.
MASH_INPUT = 6        # Timer taken by a fresh button, and by a new stick direction.


def build():
    subprocess.run([
        'C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe', '-O2', '-w',
        '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestGPInit,--unresolved-symbols=ignore-all',
        'tests/grabpunish_probe.c', '-o', 'build/grabpunish-probe.elf'
    ], cwd=ROOT, check=True)


class GrabPunishTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def setUp(self):
        self.m = fixtures.Machine()
        load_probe(self.m, 'grabpunish-probe.elf', 'TestGPInit')
        self.m.call('TestGPChoose', MASH_ROW, NO_MASH)  # Frames left then equal the timer.

    def info(self, key): return self.m.call('TestGPInfo', key)
    def step(self, frames=1):
        # In chunks: one emulator call has an instruction budget.
        for done in range(0, frames, 50):
            self.m.call('TestGPThink', min(frames - done, 50))
    def text(self, key):
        return bytes(self.m.cpu.mem_read(self.m.call('TestGPText', key), 24)).split(b'\0', 1)[0].decode()
    def labels(self): return [self.text(i) for i in range(3)]
    def shown(self): return [self.text(i) for i in (3, 4, 5)]
    def time(self): return self.text(3)
    def big(self): return self.text(6)
    def red(self): return bool(self.info(10))
    def phase(self): return self.info(18)
    def grab(self, timer=20):
        """Frame 1 sets up, frame 2 presses Z, then the grab connects."""
        self.step(2)
        self.step()
        self.m.call('TestGPGrabbed', timer)
        self.step()
        self.assertEqual(self.phase(), GRAB)
    def let_go(self, length=30):
        self.m.call('TestGPLetGo', length)
        self.step()
    def hit(self, who, damage=10):
        self.m.call('TestGPHit', who, damage)
        self.step()
    def finish(self):
        """Through the same-attack window, so the attempt is counted."""
        self.step(GRACE)
        self.assertEqual(self.phase(), FOLLOWUP)

    # Regressions from the first Dolphin test.
    def test_enemy_percent_is_not_queued_as_damage_too(self):
        self.step(30)
        self.assertEqual((self.info(3), self.info(4), self.info(5)), (60, 0, 60))
        self.assertEqual((self.info(0), self.info(1)), (1, 1))  # One save, one load, no loop.

    def test_teammate_percent_defaults_to_zero_and_is_set_without_counting_as_a_hit(self):
        self.step(30)
        self.assertEqual((self.info(20), self.info(22)), (0, 0))
        self.m.call('TestGPChoose', MATE_PERCENT_ROW, 4)
        self.assertEqual(self.info(23), 4)
        self.m.call('TestGPDown', DPAD_LEFT)
        self.step()
        self.m.call('TestGPDown', 0)
        self.step(4)
        self.assertEqual((self.info(20), self.info(21), self.info(22)), (80, 0, 80))
        self.assertEqual((self.info(3), self.info(5)), (60, 60))  # The enemy's is separate.
        self.assertEqual(self.info(19) & 0x10, 0)

    def test_teammate_percent_doesnt_read_as_your_hit_on_them(self):
        self.m.call('TestGPChoose', MATE_PERCENT_ROW, 2)
        self.m.call('TestGPDown', DPAD_LEFT)
        self.step()
        self.m.call('TestGPDown', 0)
        self.grab()
        self.let_go()
        self.assertEqual(self.time(), 'Release 30f')
        self.step(35)
        self.assertEqual(self.shown()[2], '0/1 (0.0%)')

    def test_saving_a_row_leaves_the_saved_teams_alone(self):
        self.m.call('TestGPChoose', MATE_PERCENT_ROW, 1)
        self.assertEqual(self.info(24), 21)

    def test_big_countdown_stays_under_the_timer(self):
        self.grab(100)
        self.assertEqual(self.big(), '100')
        self.assertLessEqual(self.info(25), 129)

    def test_a_missed_grab_moves_only_the_cpus(self):
        self.m.call('TestGPMissGrabs', 1)
        self.step(2)
        loads, mate, enemy = self.info(0), self.info(7), self.info(8)
        self.m.call('TestGPMove', HMN, 40)
        self.step(30)
        self.assertEqual(self.info(0), loads)     # No savestate, so game_timer
        self.assertGreater(self.info(2), 3)       # passes the pause menu's 3.
        self.assertEqual(self.info(6), 40)        # You stay where you went.
        self.assertNotEqual((self.info(7), self.info(8)), (mate, enemy))  # Next gap.

    def test_the_teammate_presses_z_on_the_second_frame(self):
        self.step(1)
        self.assertEqual(self.info(19), 0)
        self.step(1)
        self.assertNotEqual(self.info(19), 0)

    # The panel.
    def test_panel_is_three_rows_with_no_attempts_yet(self):
        self.step(3)
        self.assertEqual(self.info(9), 3)
        self.assertEqual(self.labels(), ['Grab Time Left', 'Enemy Hits', 'Ally Hits'])
        self.assertEqual(self.shown(), ['-', '-', '-'])
        self.assertEqual(self.big(), '')

    def attempt(self, enemy, ally):
        self.grab()
        if ally:
            self.m.call('TestGPHit', MATE, 10)
        if enemy:
            self.m.call('TestGPHit', ENEMY, 10)
        self.step()
        self.let_go()
        self.step(GRACE)
        if not enemy:
            self.step(30)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.m.call('TestGPDown', DPAD_LEFT)
        self.step()
        self.m.call('TestGPDown', 0)

    def test_an_attack_on_both_counts_for_both(self):
        self.attempt(True, False)
        self.attempt(True, True)
        self.attempt(False, False)
        self.attempt(False, True)
        self.assertEqual(self.shown()[1:], ['2/4 (50.0%)', '2/4 (50.0%)'])

    def test_a_third_shows_one_decimal(self):
        self.attempt(True, False)
        self.attempt(False, False)
        self.attempt(False, False)
        self.assertEqual(self.shown()[1:], ['1/3 (33.3%)', '0/3 (0.0%)'])

    # The countdown.
    def test_grab_time_left_counts_down_then_on_through_the_release(self):
        self.grab(20)
        self.assertEqual((self.time(), self.big()), ('20f', '20'))
        self.assertEqual(self.info(14), WHITE)
        self.m.call('TestGPTimer', 7)
        self.step()
        self.assertEqual((self.time(), self.big()), ('7f', '7'))
        self.let_go(30)
        self.assertEqual((self.phase(), self.time(), self.big()), (RELEASE, 'Release 30f', '30'))
        self.assertEqual(self.info(14), YELLOW)
        self.step(1)
        self.assertEqual((self.time(), self.big()), ('Release 29f', '29'))
        self.step(28)
        self.assertEqual((self.time(), self.big()), ('Release 1f', '1'))
        self.assertFalse(self.red())
        self.step(1)
        self.assertEqual((self.phase(), self.time(), self.big()), (FOLLOWUP, 'Escaped 1f', '1'))
        self.assertEqual(self.info(14), RED)
        self.assertGreater(self.info(15), 50)  # Bigger than the panel's 0.5.

    def test_donkey_kongs_shorter_release_comes_from_the_animation(self):
        self.grab()
        self.let_go(20)
        self.assertEqual(self.time(), 'Release 20f')
        self.step(19)
        self.assertEqual(self.time(), 'Release 1f')
        self.step()
        self.assertEqual(self.time(), 'Escaped 1f')

    def test_an_escape_is_counted_when_they_can_act(self):
        self.grab()
        self.let_go()
        self.step(29)
        self.assertEqual(self.shown()[1:], ['-', '-'])
        self.step()
        self.assertEqual(self.shown()[1:], ['0/1 (0.0%)', '0/1 (0.0%)'])
        self.assertEqual(self.info(16), FAILURE_SFX)

    # The red overlay.
    def test_enemy_pulses_red_from_the_frame_they_can_act(self):
        self.grab()
        self.let_go()
        self.step(29)
        self.assertFalse(self.red())
        self.assertEqual(self.info(13), 0)  # Never earlier, even for a frame.
        seen = []
        for _ in range(9):
            self.step()
            self.assertTrue(self.red())
            seen.append(self.info(12))
        self.assertEqual(self.info(11), RED)
        self.assertEqual(seen, list(RED_PULSE) + [RED_PULSE[0]])

    def test_red_ends_with_the_attempt(self):
        self.grab()
        self.let_go()
        self.step(30)
        self.assertTrue(self.red())
        self.step(GRAB_WINDOW)
        self.assertEqual(self.phase(), SETUP)
        self.assertFalse(self.red())

    def test_a_hit_enemy_turns_red_only_once_it_can_act(self):
        self.hit_in_the_grab(20)
        self.step(18)
        self.assertEqual(self.info(13), 0)  # Not in its hitstun.
        self.step()
        self.assertTrue(self.red())
        self.assertEqual(self.info(12), RED_PULSE[0])
        self.assertEqual((self.time(), self.big(), self.info(14)), ('Grab Hit 20f', '20', WHITE))  # Still the result.

    # Hits.
    def test_a_hit_in_the_grab_shows_the_frames_that_were_left(self):
        self.grab()
        self.m.call('TestGPTimer', 12)
        self.step()
        self.m.call('TestGPTimer', 11)
        self.m.call('TestGPHit', ENEMY, 10)
        self.m.call('TestGPState', ENEMY, WAIT)
        self.step()
        self.assertEqual((self.phase(), self.time(), self.big()), (RESOLVE, 'Grab Hit 12f', '12'))
        self.assertEqual(self.info(14), WHITE)
        self.finish()
        self.assertEqual(self.shown()[1:], ['1/1 (100.0%)', '0/1 (0.0%)'])
        self.assertEqual(self.info(16), SUCCESS_SFX)

    def test_a_release_hit_shows_as_one_but_only_counts_if_the_setting_is_on(self):
        for setting, shown, sound in ((0, '0/1 (0.0%)', FAILURE_SFX), (1, '1/1 (100.0%)', SUCCESS_SFX)):
            self.setUp()
            self.m.call('TestGPChoose', RELEASE_ROW, setting)
            self.grab()
            self.let_go()
            self.step(9)
            self.hit(ENEMY)
            self.assertEqual((self.phase(), self.time(), self.big()), (RESOLVE, 'Release Hit 21f', '21'))
            self.assertEqual(self.info(14), YELLOW)
            self.finish()
            self.assertEqual(self.time(), 'Release Hit 21f')
            self.assertEqual(self.shown()[1], shown)
            self.assertEqual(self.info(16), sound)
            self.assertFalse(self.red())

    # Regrabs: grabbing them yourself in the release.
    def regrab(self, holding=True):
        self.m.call('TestGPYourGrab', int(holding))
        self.step()

    def test_a_regrab_in_the_release_freezes_the_count_and_counts_like_a_release_hit(self):
        for setting, shown, sound in ((0, '0/1 (0.0%)', FAILURE_SFX), (1, '1/1 (100.0%)', SUCCESS_SFX)):
            self.setUp()
            self.m.call('TestGPChoose', RELEASE_ROW, setting)
            self.grab()
            self.let_go()
            self.step(9)
            self.regrab()  # Like a hit, the frame before the grab showed.
            self.assertEqual((self.phase(), self.time(), self.big()), (RESOLVE, 'Regrab 21f', '21'))
            self.assertEqual(self.info(14), YELLOW)
            self.finish()
            self.step(5)
            self.assertEqual((self.time(), self.big()), ('Regrab 21f', '21'))
            self.assertEqual(self.shown()[1:], [shown, '0/1 (0.0%)'])
            self.assertEqual(self.info(16), sound)
            self.assertEqual(self.info(13), 0)  # Never red.

    def test_a_regrab_right_after_hitting_your_teammate_is_still_a_regrab(self):
        self.grab()
        self.hit(MATE)
        self.let_go()
        self.step(2)
        self.regrab()  # Not the rest of the attack that let go of them.
        self.assertEqual(self.time(), 'Regrab 28f')
        self.finish()
        self.assertEqual(self.shown()[1:], ['1/1 (100.0%)', '1/1 (100.0%)'])
        self.assertEqual(self.info(16), PARTIAL_SFX)

    def test_a_regrab_after_they_can_act_stops_the_late_count(self):
        self.grab()
        self.let_go()
        self.step(34)
        self.assertEqual(self.time(), 'Escaped 5f')
        self.regrab()
        self.assertEqual((self.time(), self.big(), self.info(14)), ('Late Regrab 5f', '5', RED))
        self.step(3)
        self.assertEqual(self.time(), 'Late Regrab 5f')
        self.assertEqual(self.shown()[1], '0/1 (0.0%)')  # Still a missed punish.

    def test_the_follow_up_waits_while_you_hold_them(self):
        self.grab()
        self.let_go()
        self.step(9)
        self.regrab()
        self.finish()
        self.step(100)  # Far past GRAB_WINDOW, with no hitstun.
        self.assertEqual(self.phase(), FOLLOWUP)
        self.assertFalse(self.red())
        self.regrab(False)
        self.assertTrue(self.red())  # Let go, they can act at once.
        self.step(GRAB_WINDOW - 1)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.step()
        self.assertEqual(self.phase(), SETUP)

    def test_a_hit_after_they_can_act_is_too_late(self):
        self.m.call('TestGPChoose', RELEASE_ROW, 1)
        self.grab()
        self.let_go()
        self.step(30)
        self.hit(ENEMY)
        self.assertEqual((self.time(), self.shown()[1]), ('Late Hit 1f', '0/1 (0.0%)'))

    # The late count.
    def test_red_frames_count_up_once_they_can_act_and_your_hit_stops_them(self):
        self.grab()
        self.let_go()
        self.step(30)
        self.assertEqual((self.big(), self.info(14)), ('1', RED))  # Right after the release's 1.
        self.step(4)
        self.assertEqual((self.time(), self.big()), ('Escaped 5f', '5'))
        self.hit(ENEMY)  # Like the time left, the frame before the hit showed.
        self.assertEqual((self.time(), self.big(), self.info(14)), ('Late Hit 5f', '5', RED))
        self.step(3)
        self.hit(ENEMY)  # Only the first hit was late.
        self.assertEqual((self.time(), self.big()), ('Late Hit 5f', '5'))
        self.assertEqual(self.shown()[1], '0/1 (0.0%)')  # It's still a missed punish.
        self.assertEqual(self.info(16), FAILURE_SFX)

    def test_red_frames_keep_counting_until_the_reset_and_start_over_after_it(self):
        self.grab()
        self.let_go()
        self.step(30 + GRAB_WINDOW - 1)
        self.assertEqual(self.big(), str(GRAB_WINDOW))
        self.step()
        self.assertEqual((self.phase(), self.time(), self.big()), (SETUP, '-', ''))

    def test_your_hit_on_your_teammate_doesnt_stop_the_count(self):
        self.grab()
        self.let_go()
        self.step(30)
        self.hit(MATE)
        self.assertEqual((self.time(), self.big()), ('Escaped 2f', '2'))

    def test_letting_go_counts_up_too(self):
        self.grab()
        self.hit(MATE)
        self.let_go()
        self.step(31)
        self.assertEqual((self.time(), self.big(), self.info(14)), ('Let Go 2f', '2', RED))
        self.hit(ENEMY)
        self.assertEqual((self.time(), self.big()), ('Late Hit 2f', '2'))

    def test_a_hit_in_time_has_no_late_count(self):
        self.grab()
        self.let_go()
        self.step(9)
        self.hit(ENEMY)
        self.finish()
        self.step()
        self.assertEqual((self.time(), self.big(), self.info(14)), ('Release Hit 21f', '21', YELLOW))

    def test_hitting_only_your_teammate_lets_go(self):
        self.grab()
        self.hit(MATE)
        self.let_go()
        self.assertEqual(self.time(), 'Release 30f')
        self.step(30)
        self.assertEqual((self.time(), self.shown()[1:]), ('Let Go 1f', ['0/1 (0.0%)', '1/1 (100.0%)']))
        self.assertTrue(self.red())

    def test_the_attack_that_hit_your_teammate_can_still_land_as_a_grab_hit(self):
        self.grab()
        self.m.call('TestGPTimer', 15)
        self.step()
        self.hit(MATE)
        self.let_go()
        self.step(GRACE - 2)
        self.hit(ENEMY)
        self.assertEqual(self.time(), 'Grab Hit 15f')
        self.finish()
        self.assertEqual(self.shown()[1:], ['1/1 (100.0%)', '1/1 (100.0%)'])
        self.assertEqual(self.info(16), PARTIAL_SFX)

    def test_a_later_hit_after_your_teammate_is_a_release_hit(self):
        self.grab()
        self.hit(MATE)
        self.let_go()
        self.step(GRACE + 2)
        self.hit(ENEMY)
        self.assertTrue(self.time().startswith('Release Hit'))
        self.finish()
        self.assertEqual(self.shown()[1:], ['1/1 (100.0%)', '1/1 (100.0%)'])

    def test_hitting_your_teammate_after_they_mash_out_isnt_a_let_go(self):
        self.grab()
        self.let_go()
        self.step(5)
        self.hit(MATE)
        self.step(30)
        self.assertEqual((self.time(), self.shown()[2]), ('Escaped 7f', '1/1 (100.0%)'))

    # The follow-up: Grabs-ercise's Hit mode juggle.
    def hit_in_the_grab(self, stun):
        """A hit that lets go of them, with `stun` frames of hitstun from it."""
        self.grab()
        self.m.call('TestGPStun', ENEMY, stun)
        self.m.call('TestGPHit', ENEMY, 10)
        self.m.call('TestGPState', ENEMY, WAIT)
        self.step()
        self.assertEqual(self.phase(), RESOLVE)

    def test_the_next_attempt_comes_half_a_second_after_a_hit_enemy_can_act(self):
        self.hit_in_the_grab(40)
        self.step(39 + GRAB_WINDOW - 1)
        self.assertEqual((self.phase(), self.time()), (FOLLOWUP, 'Grab Hit 20f'))
        self.assertTrue(self.red())
        self.step()
        self.assertEqual((self.phase(), self.time()), (SETUP, '-'))
        self.assertFalse(self.red())

    def test_the_count_runs_from_your_hits_same_attack_window(self):
        self.hit_in_the_grab(2)  # Out of hitstun before the attempt's counted.
        self.step(1)
        self.assertEqual(self.phase(), RESOLVE)
        self.assertTrue(self.red())
        self.step(GRAB_WINDOW - 1)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.step()
        self.assertEqual(self.phase(), SETUP)

    def test_your_hit_stops_the_count_and_it_starts_over_once_they_can_act_again(self):
        self.hit_in_the_grab(10)
        self.step(9 + 19)  # 20 frames into the count.
        self.assertTrue(self.red())
        self.m.call('TestGPStun', ENEMY, 10)
        self.hit(ENEMY)
        self.assertFalse(self.red())
        self.step(8)
        self.assertFalse(self.red())
        self.step()
        self.assertEqual(self.info(12), RED_PULSE[0])  # From the start of the pulse.
        self.step(GRAB_WINDOW - 1)
        self.assertEqual((self.phase(), self.time()), (FOLLOWUP, 'Grab Hit 20f'))
        self.step()
        self.assertEqual(self.phase(), SETUP)

    def test_hitlag_stops_the_count_before_the_damage_shows(self):
        self.hit_in_the_grab(1)
        self.step(10)
        self.m.call('TestGPHitlag', ENEMY, 1)
        self.step(GRAB_WINDOW)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.assertFalse(self.red())

    def test_a_knockdown_drops_the_count_and_lying_there_starts_it_over(self):
        self.hit_in_the_grab(1)
        self.step(20)
        self.m.call('TestGPState', ENEMY, DOWN_BOUND_U)
        self.step()
        self.assertFalse(self.red())
        self.step(GRAB_WINDOW)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.m.call('TestGPState', ENEMY, DOWN_WAIT_U)  # It could get up from here.
        self.step()
        self.assertTrue(self.red())
        self.m.call('TestGPState', ENEMY, DOWN_STAND_U)  # Getting up, it can't.
        self.step()
        self.assertFalse(self.red())
        self.m.call('TestGPState', ENEMY, WAIT)
        self.step(GRAB_WINDOW)
        self.assertEqual(self.phase(), FOLLOWUP)
        self.step()
        self.assertEqual(self.phase(), SETUP)

    def test_a_ko_or_a_launch_off_the_top_or_past_the_stage_starts_the_next_attempt_at_once(self):
        gone = (('TestGPDead', ENEMY), ('TestGPState', ENEMY, DEAD_UP_STAR),
                ('TestGPMove', ENEMY, int(OFF_STAGE) + 1), ('TestGPMove', ENEMY, -int(OFF_STAGE) - 1),
                ('TestGPMoveY', ENEMY, -41))
        for call in gone:
            self.setUp()
            self.hit_in_the_grab(100)
            self.finish()
            self.m.call(*call)
            self.step()
            self.assertEqual(self.phase(), SETUP, call)

    def test_just_inside_the_juggles_room_the_follow_up_goes_on(self):
        for call in (('TestGPMove', ENEMY, int(OFF_STAGE)), ('TestGPMoveY', ENEMY, -40)):
            self.setUp()
            self.hit_in_the_grab(100)
            self.finish()
            self.m.call(*call)
            self.step()
            self.assertEqual(self.phase(), FOLLOWUP, call)

    def test_a_weak_hit_keeps_the_attempt_until_they_are_let_go(self):
        self.grab()
        self.hit(ENEMY, 1)  # A weak hit that doesn't break the grab.
        self.assertEqual(self.phase(), GRAB)
        self.m.call('TestGPState', ENEMY, WAIT)
        self.step()
        self.assertEqual(self.phase(), RESOLVE)

    # Calling a callback EventVars never binds jumps to null on the console.
    def test_every_event_var_callback_called_is_bound(self):
        table = (ROOT / 'src/events.c').read_text()
        for source in (ROOT / 'src').glob('*.c'):
            for name in set(re.findall(r'event_vars->(\w+)\(', source.read_text(errors='ignore'))):
                self.assertRegex(table, rf'\.{name} = ', f'{source.name} calls an unbound {name}')

    # The setting.
    def test_changing_release_hit_success_saves_and_restarts_the_totals(self):
        self.attempt(True, False)
        self.assertEqual(self.shown()[1], '1/1 (100.0%)')
        self.m.call('TestGPChoose', RELEASE_ROW, 0)
        self.step()
        self.assertEqual(self.info(17), 0)
        self.assertEqual(self.shown()[1:], ['-', '-'])

    def test_a_release_hit_is_a_success_by_default(self):
        self.grab()
        self.let_go()
        self.step(9)
        self.hit(ENEMY)
        self.finish()
        self.assertEqual((self.shown()[1], self.info(16)), ('1/1 (100.0%)', SUCCESS_SFX))

    def reset(self):
        self.m.call('TestGPDown', DPAD_LEFT)
        self.step()
        self.m.call('TestGPDown', 0)
        self.step()

    def test_both_percents_go_up_to_200(self):
        for row, value, enemy, mate in ((PERCENT_ROW, 10, 200, 0), (MATE_PERCENT_ROW, 10, 200, 200),
                                        (PERCENT_ROW, 6, 120, 200), (MATE_PERCENT_ROW, 7, 120, 140)):
            self.m.call('TestGPChoose', row, value)
            self.reset()
            self.assertEqual((self.info(3), self.info(4), self.info(5)), (enemy, 0, enemy))
            self.assertEqual((self.info(20), self.info(21), self.info(22)), (mate, 0, mate))

    # What Fighter_CheckGrabBreakout (8007DC08) takes from the timer: 1 a frame,
    # then 6 for any fresh button and 6 if the stick crossed into a new direction.
    def test_each_mash_setting_takes_what_it_says_off_the_timer(self):
        self.grab(100000)
        for row, rate in enumerate(MASH_RATES):
            self.m.call('TestGPChoose', MASH_ROW, row)
            self.step(12)  # In step with its pattern, whatever it was on before.
            held, direction, taken = self.info(26), self.info(27), 0
            for _ in range(48):  # A whole number of every setting's patterns.
                self.step()
                now_held, now_direction = self.info(26), self.info(27)
                taken += 1 + MASH_INPUT * bool(now_held & ~held & MASH_BUTTONS)
                if now_direction and now_direction != direction:
                    taken += MASH_INPUT
                    direction = now_direction
                held = now_held
            self.assertEqual(taken, 48 * rate, row)

    def test_the_countdown_uses_the_new_rates(self):
        for row, frames in ((MEDIUM, 132), (EXTREME, 79), (INHUMAN, 66)):
            self.setUp()
            self.m.call('TestGPChoose', MASH_ROW, row)
            self.grab(395)  # 200%.
            self.assertEqual(self.big(), str(frames))

    # Mash Out Release: the ground release (CaptureCut) or the air release (CaptureJump).
    def test_mash_out_release_is_saved_under_cpu_mashing_and_defaults_to_ground(self):
        self.assertEqual(self.info(29), GROUND)
        self.m.call('TestGPChoose', MASH_RELEASE_ROW, AIR)
        self.assertEqual(self.info(29), AIR)
        self.assertEqual(self.info(30), 0 * 10 + 1)  # Teammate Facing and Release Hit = Success keep theirs.
        self.m.call('TestGPChoose', RELEASE_ROW, 0)
        self.assertEqual((self.info(29), self.info(17)), (AIR, 0))

    def mash(self, release, mash, frames=48):
        """The enemy's buttons and the timer its inputs take over a held grab."""
        self.setUp()
        self.m.call('TestGPChoose', MASH_RELEASE_ROW, release)
        self.m.call('TestGPChoose', MASH_ROW, mash)
        self.reset()  # It takes effect on the next attempt.
        self.grab(100000)
        held, direction, taken, pressed, up = self.info(26), self.info(27), 0, 0, 0
        for _ in range(frames):
            self.step()
            now_held, now_direction = self.info(26), self.info(27)
            pressed |= now_held
            up |= self.info(28)
            taken += 1 + MASH_INPUT * bool(now_held & ~held & MASH_BUTTONS)
            if now_direction and now_direction != direction:
                taken += MASH_INPUT
                direction = now_direction
            held = now_held
        return pressed, taken, up

    # 800DC014 sets CaptureJump's flag for an X or Y press, and the game's mash
    # (8007DC08) counts X and Y like A and B, so the hold doesn't change.
    def test_the_air_release_mashes_x_and_y_where_the_ground_release_mashes_a_and_b(self):
        for mash in range(1, len(MASH_RATES)):
            ground, ground_taken, ground_up = self.mash(GROUND, mash)
            air, air_taken, air_up = self.mash(AIR, mash)
            self.assertTrue(ground & A_B and not ground & X_Y, mash)
            self.assertTrue(air & X_Y and not air & A_B, mash)
            self.assertEqual((ground_up, air_up), (0, 0))  # Nothing near the end of the hold.
            self.assertEqual(ground_taken, air_taken, mash)

    def test_light_presses_x_within_every_16_frames(self):
        pressed_frames, held = [], 0
        self.m.call('TestGPChoose', MASH_RELEASE_ROW, AIR)
        self.m.call('TestGPChoose', MASH_ROW, 1)
        self.reset()
        self.grab(100000)
        for frame in range(32):
            self.step()
            now = self.info(26)
            if now & ~held & X_Y:
                pressed_frames.append(frame)
            held = now
        self.assertTrue(all(b - a <= 6 for a, b in zip(pressed_frames, pressed_frames[1:])), pressed_frames)
        self.assertLessEqual(pressed_frames[0], 6)

    # 800DC044: the stick up on the frame the timer runs out. A new direction takes
    # 6 off the timer, so it only goes up once the next frame's 1 empties it anyway.
    def test_no_mash_holds_up_only_when_the_next_frame_lets_go(self):
        for release, up_at_one in ((AIR, 127), (GROUND, 0)):
            self.setUp()
            self.m.call('TestGPChoose', MASH_RELEASE_ROW, release)
            self.reset()
            self.grab(5)
            for timer, up in ((3, 0), (2, 0), (1, up_at_one)):
                self.m.call('TestGPTimer', timer)
                self.step()
                self.assertEqual((self.info(28), self.info(26)), (up, 0), (release, timer))

    def test_random_picks_the_release_each_attempt(self):
        self.m.call('TestGPChoose', MASH_ROW, MEDIUM)
        self.m.call('TestGPChoose', MASH_RELEASE_ROW, RANDOM)
        for randi, buttons in ((1, X_Y), (0, A_B)):
            self.m.call('TestGPRandi', randi)
            self.reset()
            self.grab(100000)
            pressed = 0
            for _ in range(6):
                self.step()
                pressed |= self.info(26)
            self.assertTrue(pressed & buttons and not pressed & (X_Y ^ A_B ^ buttons), randi)

    def test_a_change_waits_for_the_next_attempt(self):
        self.m.call('TestGPChoose', MASH_ROW, MEDIUM)
        self.grab(100000)
        self.m.call('TestGPChoose', MASH_RELEASE_ROW, AIR)
        pressed = 0
        for _ in range(6):
            self.step()
            pressed |= self.info(26)
        self.assertTrue(pressed & A_B and not pressed & X_Y)

    # CaptureJump acts from its count's 30th frame (PlCo 0x3B8), the frame
    # CaptureCut's Wait would come.
    def test_the_air_release_counts_down_to_its_30th_frame(self):
        self.grab()
        self.m.call('TestGPLetGoAir')
        self.step()
        self.assertEqual((self.phase(), self.time(), self.big()), (RELEASE, 'Release 30f', '30'))
        self.assertEqual(self.info(14), YELLOW)
        self.step(29)
        self.assertEqual(self.time(), 'Release 1f')
        self.assertFalse(self.red())
        self.step()
        self.assertEqual((self.phase(), self.time()), (FOLLOWUP, 'Escaped 1f'))
        self.assertTrue(self.red())

    def test_a_hit_in_the_air_release_is_a_release_hit(self):
        self.grab()
        self.m.call('TestGPLetGoAir')
        self.step()
        self.step(9)
        self.hit(ENEMY)
        self.assertEqual((self.phase(), self.time()), (RESOLVE, 'Release Hit 21f'))
        self.finish()
        self.assertEqual(self.shown()[1], '1/1 (100.0%)')

    # Fox and Falco land before then (80082B78): Landing acts from its normal landing lag.
    def test_landing_from_the_air_release_counts_its_landing_lag(self):
        self.grab()
        self.m.call('TestGPLetGoAir')
        self.step(16)
        self.assertEqual(self.time(), 'Release 15f')
        self.m.call('TestGPLand', 4)
        self.step()
        self.assertEqual((self.phase(), self.time()), (RELEASE, 'Release 3f'))
        self.step(2)
        self.assertEqual(self.time(), 'Release 1f')
        self.step()
        self.assertEqual((self.phase(), self.time()), (FOLLOWUP, 'Escaped 1f'))

    def test_a_soft_landing_from_the_air_release_can_act_at_once(self):
        self.grab()
        self.m.call('TestGPLetGoAir')
        self.step(10)
        self.m.call('TestGPState', ENEMY, WAIT)
        self.step()
        self.assertEqual((self.phase(), self.time()), (FOLLOWUP, 'Escaped 1f'))


if __name__ == '__main__':
    unittest.main(verbosity=2)
