"""Production Powershield Powershielded Laser (src/psrally.c), run as
PowerPC code against tests/psrally_probe.c's model of the laser, the CPU's
Wait IASA and the hit check's reflect and shield bubbles."""
from pathlib import Path
import subprocess
import unittest
import test_settings as fixtures  # Puts build/test-deps on sys.path first.
from test_lowlaser import load_probe

ROOT = Path(__file__).resolve().parents[1]
REFLECTED, SHIELD, HURT = 1, 2, 3
PAD_R, PAD_LR_ANY = 0x20, 0x80000000
CKIND_FOX, CKIND_MARTH, CKIND_FALCO = 2, 9, 20
OPT_SIDE, OPT_OSDS, OPT_STRICT, OPT_CUE = 1, 2, 3, 5
# Act out of Laser's colors: 1f, 2f, 3f, 4+f, and Lavender before a regular shield's 1f.
ACT_CYAN, ACT_GREEN, ACT_YELLOW, ACT_RED, ACT_EARLY = 0x00FFFFFF, 0x8DFF6EFF, 0xFFF000FF, 0xFF5050FF, 0xC8A0FFFF
ASID_WAIT, ASID_SQUAT, ASID_GUARDREFLECT = 14, 39, 182
DPAD_LEFT, DPAD_RIGHT, DPAD_DOWN, DPAD_UP = 1, 2, 4, 8


def build():
    subprocess.run(['C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe', '-O2', '-w',
        '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestRallyInit,--unresolved-symbols=ignore-all',
        'tests/psrally_probe.c', '-o', 'build/psrally-probe.elf'], cwd=ROOT, check=True)


class RallyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()

    def setUp(self):
        self.m = fixtures.Machine()
        load_probe(self.m, 'psrally-probe.elf', 'TestRallyInit')

    def info(self, key):
        value = self.m.call('TestRallyInfo', key)
        return value if value < 0x80000000 else value - 0x100000000

    def text(self, pointer):
        return bytes(self.m.cpu.mem_read(pointer, 80)).split(b'\0', 1)[0].decode()

    def run_frames(self, frames):
        for _ in range(0, frames, 5): self.m.call('TestRallyRun', 5)

    def shoot(self, y, speed=5000, x=-50000, owner=0, slot=0):
        """A laser at height y toward the CPU, then frames until it's done with."""
        self.m.call('TestRallyLaser', slot, x, y, speed, owner)
        for _ in range(60):
            if self.info(6): break
            self.m.call('TestRallyRun', 5)
        return self.info(6)

    def test_you_and_the_cpu_start_across_final_destination_and_side_swaps_you(self):
        self.m.call('TestRallyRun', 1)
        self.assertEqual([self.info(k) for k in range(6)], [-60000, 1, 60000, -1, ASID_WAIT, ASID_WAIT])
        self.m.call('TestRallySetRow', OPT_SIDE, 1)
        self.assertEqual([self.info(k) for k in range(4)], [60000, -1, -60000, 1])
        self.m.call('TestRallySetRow', OPT_SIDE, 0)
        self.assertEqual([self.info(k) for k in range(4)], [-60000, 1, 60000, -1])

    def test_the_d_pad_picks_your_side_and_puts_you_both_back(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyPress', DPAD_RIGHT)
        self.assertEqual([self.info(k) for k in range(4)], [60000, -1, -60000, 1])
        self.assertEqual((self.info(39), self.info(40)), (1, 1))
        # The side you're on: back to the spots.
        self.m.call('TestRallyMove', 0, 10000)
        self.m.call('TestRallyMove', 1, 20000)
        self.m.call('TestRallyPress', DPAD_RIGHT)
        self.assertEqual([self.info(k) for k in range(4)], [60000, -1, -60000, 1])
        self.m.call('TestRallyPress', DPAD_LEFT)
        self.assertEqual([self.info(k) for k in range(4)], [-60000, 1, 60000, -1])
        self.assertEqual((self.info(39), self.info(40)), (0, 0))
        # Up and down do nothing, and nothing while paused.
        self.m.call('TestRallyMove', 0, 10000)
        before = self.info(34)
        self.m.call('TestRallyPress', DPAD_UP | DPAD_DOWN)
        self.m.call('TestRallyPause', 1)
        self.m.call('TestRallyPress', DPAD_RIGHT)
        self.m.call('TestRallyPause', 0)
        self.assertEqual((self.info(0), self.info(34), self.info(39)), (10000, before, 0))

    def test_the_cpu_powershields_each_laser_on_the_frame_its_reflector_meets_it(self):
        # Falco's 5.0 laser and each reflection's 0.7 times slower one, at
        # heights from near the floor to over Marth's head, at every phase.
        for speed in (5000, 3500, 2450, 1715):
            for y in (2000, 5000, 8000, 11000, 14000, 17000, 20000):
                for phase in (0, 250, 500, 750):
                    with self.subTest(speed=speed, y=y, phase=phase):
                        self.m.call('TestRallyMatch')
                        self.m.call('TestRallyRun', 1)
                        self.assertEqual(self.shoot(y, speed, -50000 + phase * speed // 1000), REFLECTED)
                        self.assertEqual(self.info(7), self.info(8))  # Reflected on the press frame.
                        self.assertEqual(self.info(9), 1)

    def test_it_powershields_a_laser_fired_point_blank_or_from_on_top_of_it(self):
        # Fired this frame: its hitbox is placed one velocity past the muzzle
        # in this frame's hit check, before it has moved once. From 50 out to
        # a muzzle past the CPU's middle (it stands at +60), at Falco's
        # lowest aerial, standing and a high laser's heights.
        for muzzle in range(10000, 61001, 3000):
            for y in (4100, 8090, 14000):
                with self.subTest(muzzle=muzzle, y=y):
                    self.m.call('TestRallyMatch')
                    self.m.call('TestRallyRun', 1)
                    self.m.call('TestRallyFire', 0, muzzle, y, 5000, 0)
                    self.assertEqual(self.shoot_until_done(), REFLECTED)
                    self.assertEqual(self.info(7), self.info(8))  # Reflected on the press frame.
                    self.assertEqual(self.info(9), 1)
        # Mirrored: fired from the right at the CPU on the left.
        self.m.call('TestRallyMatch')
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallySetRow', OPT_SIDE, 1)
        self.m.call('TestRallyFire', 0, -52000, 8090, -5000, 0)
        self.assertEqual(self.shoot_until_done(), REFLECTED)
        self.assertEqual(self.info(7), self.info(8))

    def test_a_laser_you_just_powershielded_back_is_seen_at_once(self):
        # Its last step went toward you; its velocity now comes at the CPU,
        # already inside the reflector's reach, close enough to hit it this frame.
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyReflected', 0, 51000, 11000, 3500)
        self.assertEqual(self.shoot_until_done(), REFLECTED)
        self.assertEqual(self.info(7), self.info(8))

    def test_a_laser_in_hitlag_gets_no_press_until_it_moves(self):
        # Just outside the reflector's reach: it would press now, and the
        # reflector would be gone by the time the laser moves on.
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyLaser', 0, 47500, 11000, 5000, 0)
        self.m.call('TestRallyHitlag', 0, 3)
        self.m.call('TestRallyRun', 3)
        self.assertEqual(self.info(9), 0)
        self.assertEqual(self.shoot_until_done(), REFLECTED)
        self.assertEqual(self.info(7), self.info(8))

    def test_it_powershields_from_either_side(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallySetRow', OPT_SIDE, 1)
        self.assertEqual(self.shoot(6000, -5000, 50000), REFLECTED)
        self.assertEqual(self.info(7), self.info(8))

    def test_the_press_is_a_fresh_digital_r_held_through_both_reflect_frames(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyLaser', 0, -50000, 6000, 5000, 0)
        while not self.info(9): self.m.call('TestRallyRun', 1)
        self.assertEqual(self.info(5), ASID_GUARDREFLECT)
        self.assertEqual((self.info(10), self.info(11) & 0xFFFFFFFF, self.info(12) & 0xFFFFFFFF),
                         (PAD_R, PAD_R | PAD_LR_ANY, PAD_R | PAD_LR_ANY))
        self.m.call('TestRallyRun', 1)
        self.assertEqual((self.info(10), self.info(12)), (PAD_R, 0))  # Still held, not pressed again.
        self.m.call('TestRallyRun', 1)
        self.assertEqual(self.info(10), 0)  # Let go after both reflect frames.
        self.run_frames(30)
        self.assertEqual(self.info(5), ASID_WAIT)
        self.assertEqual(self.info(9), 1)

    def test_its_own_lasers_unreflectable_shots_and_ones_going_away_get_no_press(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyLaser', 0, -50000, 6000, 5000, 1)  # Its own.
        self.run_frames(40)
        self.assertEqual(self.info(9), 0)
        self.m.call('TestRallyClearLasers')
        self.m.call('TestRallyLaser', 0, -50000, 6000, 5000, 0)
        self.m.call('TestRallyHitbox', 0, 0)  # Not reflectable: it hits.
        self.assertEqual(self.shoot_until_done(), HURT)
        self.assertEqual(self.info(9), 0)
        self.m.call('TestRallyClearLasers')
        self.m.call('TestRallyLaser', 0, 72000, 6000, 5000, 0)  # Behind it, flying away.
        self.run_frames(40)
        self.assertEqual(self.info(9), 0)

    def shoot_until_done(self):
        for _ in range(60):
            if self.info(6): break
            self.m.call('TestRallyRun', 5)
        return self.info(6)

    def test_it_presses_only_from_standing(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyState', 1, ASID_SQUAT)
        self.assertEqual(self.shoot(6000), HURT)
        self.assertEqual(self.info(9), 0)

    def test_it_learns_where_its_shield_pose_puts_the_reflector(self):
        # Marth's shield lowers his body 3.45 below where it stands: the first
        # press aims by the standing body, then each aims by the reflector.
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyPose', 400, -3450)
        self.shoot(3000)
        self.assertAlmostEqual(self.info(14), 400, delta=3)
        self.assertAlmostEqual(self.info(15), -3450, delta=3)
        self.run_frames(30)
        for y in (2000, 3000, 9000, 18000):
            for phase in (0, 400, 800):
                with self.subTest(y=y, phase=phase):
                    self.m.call('TestRallyClearLasers')
                    self.assertEqual(self.shoot(y, 2450, -50000 + phase * 2450 // 1000), REFLECTED)
                    self.assertEqual(self.info(7), self.info(8))
                    self.run_frames(30)
        # Mirrored, the offset still points the CPU's way.
        self.m.call('TestRallySetRow', OPT_SIDE, 1)
        self.m.call('TestRallyClearLasers')
        self.assertEqual(self.shoot(3000, -2450, 50000), REFLECTED)
        self.assertEqual(self.info(7), self.info(8))

    def test_a_reflector_too_far_from_the_body_is_not_learned(self):
        self.m.call('TestRallyRun', 1)
        self.m.call('TestRallyPose', 0, -8000)
        self.shoot(8000)
        self.assertEqual((self.info(14), self.info(15)), (0, 0))

    def test_the_cpu_stands_still_and_both_shields_stay_full(self):
        self.m.call('TestRallyRun', 1)
        self.assertEqual([self.info(k) for k in (16, 17, 18, 19, 36, 37)], [15, 1, 60, 60, 0x1FF, 1])

    def test_powershield_trainings_readouts_follow_you(self):
        self.assertEqual(self.info(20), 1)
        self.assertEqual(self.info(38), 2)
        self.assertEqual([self.text(self.m.call('TestRallyLabel', i, 0)) for i in (0, 1)], ['Act out of Laser', 'Powershield'])
        self.m.call('TestRallyContact', 2, 1, 0, 1)  # The CPU's own powershield isn't yours.
        self.assertEqual(self.info(23), 0)
        self.m.call('TestRallyContact', 2, 1, 0, 0)
        self.assertEqual(self.info(23), 1)
        self.assertEqual(self.text(self.m.call('TestRallyLabel', 1, 1)), 'Success: %df')
        self.assertEqual(self.text(self.m.call('TestRallyLabel', 1, 2)), 'Reflected laser')
        self.assertEqual(self.info(22), 0)
        self.m.call('TestRallySetRow', OPT_OSDS, 0)
        self.assertEqual(self.info(22), 1)
        self.m.call('TestRallySetRow', OPT_OSDS, 1)
        self.m.call('TestRallyPause', 1)
        self.m.call('TestRallyRun', 1)
        self.assertEqual(self.info(22), 1)
        self.m.call('TestRallyPause', 0)
        self.m.call('TestRallySetRow', OPT_CUE, 0)
        self.assertEqual(self.info(24), 0)
        self.assertEqual(self.info(21), 0)  # Suppress Global OSDs, registered and Off.

    def test_strict_powershield_osd_is_powershield_trainings_saved_row(self):
        self.assertEqual(self.info(47), OPT_STRICT)  # Right under Event OSDs.
        self.assertEqual(self.text(self.info(48)), 'Strict Powershield OSD')
        self.assertEqual([self.info(k) for k in (41, 42, 43, 44, 45)], [0, 0, 0, 0, 0])  # Off, and nothing else read.
        self.m.call('TestRallySetRow', OPT_STRICT, 1)
        self.assertEqual([self.info(k) for k in (43, 44, 45)], [1, 1, 0])
        self.m.call('TestRallySetRow', OPT_STRICT, 0)
        self.assertEqual([self.info(k) for k in (43, 44)], [0, 2])
        for saved in (1, 0):  # Event_Init loads the shared bit into val and val_prev.
            self.m.call('TestRallySavedStrict', saved)
            self.m.call('TestRallyReinit')
            self.assertEqual((self.info(41), self.info(42)), (saved, saved))

    def test_strict_powershield_osd_picks_act_out_of_lasers_color(self):
        # Falco's 3% laser: a regular shield hit's 1f is 7 frames after the powershield's.
        for act, color, strict_color in ((1, ACT_EARLY, ACT_CYAN), (6, ACT_EARLY, ACT_RED),
                                         (7, ACT_CYAN, ACT_RED), (8, ACT_GREEN, ACT_RED)):
            with self.subTest(act=act):
                self.m.call('TestRallySetRow', OPT_STRICT, 0)
                self.m.call('TestRallyPowershieldAct', act, 6)
                self.assertEqual(self.text(self.m.call('TestRallyLabel', 0, 1)), '%df (%df)')
                self.assertEqual(self.info(46) & 0xFFFFFFFF, color)
                self.m.call('TestRallySetRow', OPT_STRICT, 1)
                self.m.call('TestRallyPowershieldAct', act, 6)
                self.assertEqual(self.info(46) & 0xFFFFFFFF, strict_color)

    def test_change_characters_keeps_you_falco_and_offers_every_cpu_but_ice_climbers_and_yoshi(self):
        self.assertEqual((self.info(29), self.info(32)), (1, 0))
        self.assertEqual(self.text(self.m.call('TestRallyName', 0, 0)), 'Falco')
        names = [self.text(self.m.call('TestRallyName', 1, i)) for i in range(self.info(30))]
        self.assertEqual(len(names), 24)
        self.assertNotIn('Ice Climbers', names)
        self.assertNotIn('Yoshi', names)
        self.assertEqual(names[self.info(31)], 'Marth')
        self.assertEqual(self.m.call('TestRallySwapCPU', names.index('Fox')), 1)
        self.assertEqual((self.info(27), self.info(28)), (-1, CKIND_FOX))
        self.assertEqual((self.info(20), self.info(21)), (0, -1))  # Let go before the restart.

    def test_exit_and_its_combo_end_the_match(self):
        self.assertEqual(self.info(35), 1)
        self.m.call('TestRallyExit')
        self.assertEqual((self.info(25), self.info(26), self.info(20)), (1, 1, 0))

    def test_a_ko_puts_you_both_back_once_unpaused(self):
        self.m.call('TestRallyRun', 1)
        before = self.info(34)
        self.m.call('TestRallyDead', 0)
        self.m.call('TestRallyPause', 1)
        self.m.call('TestRallyRun', 1)
        self.assertEqual(self.info(34), before)  # Paused: no think.
        self.m.call('TestRallyPause', 0)
        self.m.call('TestRallyRun', 1)
        self.assertEqual(self.info(34), before + 2)
        self.assertEqual([self.info(k) for k in range(5)], [-60000, 1, 60000, -1, ASID_WAIT])


if __name__ == '__main__':
    unittest.main(verbosity=2)
