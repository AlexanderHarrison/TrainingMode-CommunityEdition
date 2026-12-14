"""Production event plus real native laser/reflection paths and shared DAT."""
import importlib.util
from pathlib import Path
import struct
import subprocess
import unittest
import test_settings as fixtures  # Puts build/test-deps on sys.path first.
from unicorn import UC_HOOK_CODE
from test_score_storage import NativeMachine
from test_techchase import plco_common

ROOT = Path(__file__).resolve().parents[1]
YELLOW, GREEN = 0xFFF000DC, 0x50FF5ADC
# Act out of Laser's timing colors: 1f, 2f, 3f, 4+f, and the OSD palette's
# Lavender for acting before a regular shield's 1f (only a powershield can).
ACT_CYAN, ACT_GREEN, ACT_YELLOW, ACT_RED, ACT_EARLY = 0x00FFFFFF, 0x8DFF6EFF, 0xFFF000FF, 0xFF5050FF, 0xC8A0FFFF
_spec = importlib.util.spec_from_file_location('airdodge_ledge_lines', ROOT / 'scripts/airdodge_ledge_lines.py')
iso_data = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(iso_data)


def regular_shield_frame(damage):
    """Act out of Laser's (s) number for acting on a hard powershield's 1f, from
    the community's formulas: hitlag floor(d / 3 + 3), at most 20, and hard
    shieldstun floor((0.45d + 2) * 200 / 201). A regular shield hit's 1f is
    hitlag + shieldstun frames after the hit, and a powershield's the frame after it.
    You act on 1f, so there's no 0f: the frame before it is -1f."""
    hitlag = min(damage // 3 + 3, 20)
    stun = int((0.45 * damage + 2) * 200 / 201)
    frame = 1 - (hitlag + stun - 1)
    return frame if frame > 0 else frame - 1


def build():
    subprocess.run(['C:/devkitPro/devkitPPC/bin/powerpc-eabi-gcc.exe', '-O2', '-w',
        '-ffreestanding', '-fno-builtin', '-msdata=none', '-mcpu=750', '-nostdlib',
        '-Wl,-Ttext=0x101000,-e,TestPSInit,--unresolved-symbols=ignore-all',
        'tests/powershield_probe.c', '-o', 'build/powershield-probe.elf'], cwd=ROOT, check=True)


def load_probe(m):
    data = (ROOT / 'build/powershield-probe.elf').read_bytes()
    at = struct.unpack_from('>I', data, 0x20)[0]
    stride, count = struct.unpack_from('>HH', data, 0x2E)
    sections = [struct.unpack_from('>10I', data, at + i * stride) for i in range(count)]
    for _, kind, flags, address, offset, size, link, _, _, entry in sections:
        if flags & 2 and size:
            m.cpu.mem_write(address, bytes(size) if kind == 8 else data[offset:offset+size])
        if kind == 2:
            strings = sections[link]
            names = data[strings[4]:strings[4]+strings[5]]
            for i in range(0, size, entry):
                name, value, *_ = struct.unpack_from('>IIIBBH', data, offset+i)
                m.symbols[names[name:].split(b'\0',1)[0].decode()] = value
    m.call('TestPSInit')


def load_event_dat(m):
    data=(ROOT/'build/powershield-test.dat').read_bytes()
    _,size,relocs,roots,refs=struct.unpack_from('>5I',data)
    nodes=32+size+relocs*4;strings=nodes+(roots+refs)*8
    for i in range(roots):
        offset,name=struct.unpack_from('>II',data,nodes+i*8)
        if data[strings+name:].split(b'\0',1)[0]==b'evFunction':
            code,table,count,exports,num_exports,size=struct.unpack_from('>6I',data,32+offset)
            break
    else:raise AssertionError('Event DAT missing exports')
    base=0x80900000;payload=bytearray(data[32+code:32+code+size])
    for i in range(count):
        word,target=struct.unpack_from('>II',data,32+table+i*8)
        kind,offset=word>>24,word&0xFFFFFF
        if target&0xF0000000!=0x80000000:target+=base
        if kind==1:struct.pack_into('>I',payload,offset,target)
        elif kind==4:struct.pack_into('>H',payload,offset,target&65535)
        elif kind==6:struct.pack_into('>H',payload,offset,((target+0x8000)>>16)&65535)
        elif kind==10:
            old=struct.unpack_from('>I',payload,offset)[0]
            struct.pack_into('>I',payload,offset,old|((target-base-offset)&0x3FFFFFC))
        elif kind==26:struct.pack_into('>I',payload,offset,(target-base-offset)&0xFFFFFFFF)
        else:raise AssertionError(f'Unexpected relocation {kind}')
    m.cpu.mem_write(base,bytes(payload))
    return {index:base+offset for index,offset in
            (struct.unpack_from('>II',data,32+exports+i*8) for i in range(num_exports))}


class EventTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls): build()
    def setUp(self):
        self.m = fixtures.Machine()
        load_probe(self.m)
    def info(self, key):
        value = self.m.call('TestPSInfo', key)
        return value if value < 0x80000000 else value - 0x100000000
    def color(self): return self.info(2) & 0xFFFFFFFF
    def sample(self, tick, state=87, stun=0, frozen=0):
        self.m.call('TestPSSample',tick,state,stun,frozen)
        self.m.call('TestPSTiming',4,0)
    def phase(self, phase, next=0): self.m.call('TestPSTiming',phase,next)
    def contact(self, kind=0, frame=0, reason=4, slot=0, damage=0):
        self.m.call('TestPSContact',kind,frame,reason,slot,damage)
    def label(self, which, row):
        return bytes(self.m.call('TestPSLabel',which,row,i) for i in range(80)).split(b'\0',1)[0].decode()

    def test_laser_stun_two_yellow_two_green_with_immediate_action(self):
        self.contact()
        colors = []
        for tick, stun in enumerate([5,4,3,2,1,0],1):
            self.sample(tick,87,stun); colors.append(self.color())
        self.phase(0); self.phase(2,20)
        self.assertEqual(self.info(0),1)
        self.sample(7,20); colors.append(self.color())
        self.sample(8,20); colors.append(self.color())
        self.assertEqual(colors,[0,0,0,YELLOW,YELLOW,GREEN,GREEN,0])
        self.assertEqual(self.label(0,2),'Laser hit')

    def test_hitlag_pause_and_duplicate_native_callbacks_do_not_advance(self):
        self.contact()
        self.sample(1,87,2)
        for _ in range(3): self.phase(4)
        self.assertEqual(self.color(),YELLOW)
        self.sample(2,87,2,1); self.phase(0); self.phase(2,20)
        self.assertEqual((self.color(),self.info(0),self.info(3)),(0,-1,0))
        self.sample(3,87,1); self.sample(4,87,0)
        self.m.call('TestPSPause',1)
        self.assertEqual((self.info(4),self.info(5)),(1,1))
        self.m.call('TestPSPause',0)
        self.phase(0); self.phase(0)
        self.assertEqual(self.info(3),1)
        self.phase(2,24)
        self.assertEqual(self.info(0),1)

    def test_shield_hit_and_powershield_have_their_own_recovery_sources(self):
        for kind, reason in [(1,2),(2,0)]:
            with self.subTest(kind=kind):
                self.m.call('TestPSRestore')
                self.contact(kind,2,reason)
                self.sample(10,181 if kind==1 else 182,0,1)
                self.assertEqual(self.color(),0)
                self.sample(11,181 if kind==1 else 182)
                self.phase(0)
                if kind == 1:
                    self.assertEqual(self.info(3),0)
                    self.sample(12,179)
                    self.phase(0)
                self.phase(2,24)
                self.assertEqual(self.info(0),1)
                self.assertEqual(self.label(0,2), 'Shield hit' if kind==1 else 'Powershield')
                self.assertEqual(self.color(),GREEN)

    def test_shieldstun_cue_uses_scaled_animation_then_two_recovery_frames(self):
        for yoshi in (False,True):
            for rate in (5,10,23):
                with self.subTest(yoshi=yoshi,rate=rate):
                    self.m.call('TestPSRestore')
                    if yoshi: self.m.call('TestPSYoshi')
                    self.contact(1,5,2)
                    colors=[]
                    for tick,left in enumerate((4,3,2,1),1):
                        self.m.call('TestPSAnimation',300-left*rate,rate,300)
                        self.sample(tick,344 if yoshi else 181)
                        colors.append(self.color()); self.phase(0)
                        self.assertEqual(self.info(3),0)
                    self.sample(5,342 if yoshi else 179); colors.append(self.color())
                    self.phase(0); self.phase(2,24)  # Immediate jump retains green.
                    self.assertEqual(self.info(0),1)
                    self.sample(6,24); colors.append(self.color())
                    self.sample(7,24); colors.append(self.color())
                    self.assertEqual(colors,[0,0,YELLOW,YELLOW,GREEN,GREEN,0])

    def test_shield_cue_freeze_duplicates_toggle_and_new_contact(self):
        self.contact(1,5,2)
        self.m.call('TestPSAnimation',290,10,300)
        self.sample(1,181); self.assertEqual(self.color(),YELLOW)
        self.sample(2,181,0,1); self.assertEqual(self.color(),0)
        self.sample(3,181); self.assertEqual(self.color(),YELLOW)
        self.sample(4,179); self.assertEqual(self.color(),GREEN)
        for _ in range(3): self.phase(4)
        self.sample(5,179,0,1); self.assertEqual(self.color(),0)
        self.sample(6,179); self.assertEqual(self.color(),GREEN)
        self.m.call('TestPSChoice',9,0); self.assertEqual(self.color(),0)
        self.m.call('TestPSChoice',9,1); self.assertEqual(self.color(),GREEN)
        self.contact(2,1,0); self.assertEqual(self.color(),0)
        self.sample(7,182); self.assertEqual(self.color(),GREEN)
        self.sample(8,182); self.assertEqual(self.color(),GREEN)
        self.sample(9,179); self.assertEqual(self.color(),GREEN)
        self.sample(10,179); self.assertEqual(self.color(),GREEN)
        self.sample(11,179); self.assertEqual(self.color(),0)

    def test_reflection_green_lasts_four_unfrozen_frames_after_immediate_action(self):
        self.contact(2,1,0)
        self.sample(1,182); self.assertEqual(self.color(),GREEN)
        self.phase(0); self.phase(2,24); self.assertEqual(self.info(0),1)
        self.sample(2,24); self.assertEqual(self.color(),GREEN)
        self.sample(3,24,0,1); self.assertEqual(self.color(),0)
        self.sample(4,24); self.assertEqual(self.color(),GREEN)
        for _ in range(3): self.phase(4)
        self.sample(5,24); self.assertEqual(self.color(),GREEN)
        self.sample(6,24); self.assertEqual(self.color(),0)

    def test_invalid_shield_animation_does_not_invent_a_yellow_window(self):
        for frame,rate,end in ((290,0,300),(290,-10,300),(0,10,0),(-10,10,300)):
            with self.subTest(frame=frame,rate=rate,end=end):
                self.m.call('TestPSRestore'); self.contact(1)
                self.m.call('TestPSAnimation',frame,rate,end)
                self.sample(1,181); self.assertEqual(self.color(),0)
                self.sample(2,179); self.assertEqual(self.color(),GREEN)

    def test_automatic_transitions_do_not_report_actions_and_late_action_counts(self):
        self.contact()
        self.sample(1,87,1)
        self.phase(2,14)  # Native animation recovery, outside IASA.
        self.assertEqual(self.info(0),-1)
        for tick in (2,3,4):
            self.sample(tick,14); self.phase(0); self.phase(1)
        self.sample(5,14); self.phase(0); self.phase(2,20)
        self.assertEqual(self.info(0),4)
        self.assertEqual(self.info(7)&0xFFFFFFFF,0xFF5050FF)

    def test_shielding_and_walking_keep_counting_until_another_action(self):
        for kind in (0,1,2):
            with self.subTest(kind=kind):
                self.m.call('TestPSRestore'); self.contact(kind)
                self.sample(1,14)
                # Shield startup, hold, release, stun, reflect, walking speeds,
                # turnaround and stopping must all leave the attempt pending.
                for tick, target in enumerate((178,179,180,181,182,15,16,17,18,14),1):
                    self.phase(0); self.phase(2,target); self.phase(1)
                    self.assertEqual(self.info(0),-1)
                    self.sample(tick+1,target)
                self.phase(0); self.phase(2,24)  # Jump finally completes it.
                self.assertEqual(self.info(0),11)
                self.assertEqual(self.info(1),kind)

    def test_yoshi_shield_states_do_not_complete_an_attempt(self):
        # Use the production enum rather than assuming Yoshi's fighter index.
        self.m.call('TestPSYoshi')
        self.contact(2,1,0); self.sample(1,14)
        for tick,target in enumerate(range(341,346),1):
            self.phase(0); self.phase(2,target); self.phase(1)
            self.assertEqual(self.info(0),-1)
            self.sample(tick+1,target)
        self.phase(0); self.phase(2,24)
        self.assertEqual(self.info(0),6)

    def test_act_out_of_laser_timing_colors(self):
        for frame,color in enumerate((0x00FFFFFF,0x8DFF6EFF,0xFFF000FF,0xFF5050FF,0xFF5050FF),1):
            with self.subTest(frame=frame):
                self.m.call('TestPSRestore'); self.contact()
                self.assertEqual(self.info(7)&0xFFFFFFFF,0xFFFFFFFF)
                for tick in range(1,frame+1):
                    self.sample(tick,14); self.phase(0)
                    if tick < frame: self.phase(1)
                self.phase(2,20)
                self.assertEqual(self.info(0),frame)
                self.assertEqual(self.info(7)&0xFFFFFFFF,color)

    def powershield_act(self, damage, frame=1, light=100):
        """Powershield a shot of this damage and act on this frame: (act frame, (s) number)."""
        self.m.call('TestPSRestore'); self.m.call('TestPSLightShield', light)
        self.contact(2, 1, 0, damage=damage)
        for tick in range(1, frame + 1):
            self.sample(tick, 179); self.phase(0)
            if tick < frame: self.phase(1)
        self.phase(2, 24)
        return self.info(0), self.info(19)

    def test_powershield_act_also_counts_from_regular_shieldstun(self):
        self.m.cpu.mem_write(self.info(18), plco_common())
        # Falco's laser (3%): 4 frames of hitlag and 3 of hard shieldstun, so a
        # powershield's 7f is when a regular shield hit's 1f would be. There's
        # no (0f): the frame before (1f) is (-1f). Strict Powershield OSD is
        # Off, so the color follows (s), Lavender before its 1f.
        for frame, regular, color in ((1, -6, ACT_EARLY), (5, -2, ACT_EARLY), (6, -1, ACT_EARLY),
                                      (7, 1, ACT_CYAN), (8, 2, ACT_GREEN), (9, 3, ACT_YELLOW), (10, 4, ACT_RED)):
            with self.subTest(frame=frame):
                self.assertEqual(self.powershield_act(3, frame), (frame, regular))
                self.assertEqual(self.label(0, 1), '%df (%df)')
                self.assertEqual(self.label(0, 2), 'Powershield (s)')
                self.assertEqual(self.info(7) & 0xFFFFFFFF, color)
        # Staled lasers, missiles and the hitlag cap, against the usual formulas.
        for damage in list(range(1, 31)) + [60]:
            with self.subTest(damage=damage):
                self.assertEqual(self.powershield_act(damage), (1, regular_shield_frame(damage)))
        # A lighter press has more shieldstun: GuardSetOff's 20 frames play at
        # 20.1 / (1.5d(0.95 - 0.65 light) + 2) a frame.
        self.assertEqual(self.powershield_act(3, light=50)[1], -7)
        self.assertEqual(self.powershield_act(3, light=0)[1], -9)
        # Yoshi's egg shield has no GuardDamage animation, so only hitlag.
        self.m.call('TestPSYoshi')
        self.assertEqual(self.powershield_act(3)[1], -3)
        self.assertEqual(self.powershield_act(3, 3)[1], -1)
        self.assertEqual(self.powershield_act(3, 4)[1], 1)

    def test_strict_powershield_osd_colors_by_the_powershields_own_frames(self):
        self.m.cpu.mem_write(self.info(18), plco_common())
        self.m.call('TestPSSetRow', self.info(24), 1)
        # The same numbers, (s) still without a 0f, but the color is the act
        # frame's, counted from the powershield, never Lavender.
        for frame, regular, color in ((1, -6, ACT_CYAN), (2, -5, ACT_GREEN), (3, -4, ACT_YELLOW),
                                      (6, -1, ACT_RED), (7, 1, ACT_RED)):
            with self.subTest(frame=frame):
                self.assertEqual(self.powershield_act(3, frame), (frame, regular))
                self.assertEqual((self.label(0, 1), self.label(0, 2)), ('%df (%df)', 'Powershield (s)'))
                self.assertEqual(self.info(7) & 0xFFFFFFFF, color)
        # Turning it Off recolors the result on screen by (s).
        self.m.call('TestPSSetRow', self.info(24), 0)
        self.assertEqual(self.info(7) & 0xFFFFFFFF, ACT_CYAN)
        # A Laser hit or Shield hit has no (s), so it's colored by its frame either way.
        for strict in (0, 1):
            self.m.call('TestPSSetRow', self.info(24), strict)
            for kind in (0, 1):
                with self.subTest(strict=strict, kind=kind):
                    self.m.call('TestPSRestore'); self.contact(kind, damage=3)
                    self.sample(1, 179 if kind else 14); self.phase(0); self.phase(2, 24)
                    self.assertEqual((self.info(0), self.info(7) & 0xFFFFFFFF), (1, ACT_CYAN))

    def test_strict_powershield_osd_defaults_off_and_saves_in_the_global_flags(self):
        m = self.m
        strict = self.info(24)
        self.assertEqual(strict, m.call('TestPSPrefRow', 7) + 1)  # Right under Event OSDs.
        options = self.info(15)
        name = struct.unpack('>I', m.cpu.mem_read(options + strict * 44 + 12, 4))[0]
        self.assertEqual(bytes(m.cpu.mem_read(name, 32)).split(b'\0', 1)[0], b'Strict Powershield OSD')
        self.assertEqual((self.info(20), self.info(21), self.info(22), self.info(23)), (0, 0, 0, 0))
        prefs = tuple(m.call('TestPSPreference', i) for i in range(13))
        m.call('TestPSSetRow', strict, 1)
        self.assertEqual((self.info(22), self.info(23)), (1, 1))
        # Not one of the event's own preferences.
        self.assertEqual(tuple(m.call('TestPSPreference', i) for i in range(13)), prefs)
        m.call('TestPSSetRow', strict, 0)
        self.assertEqual((self.info(22), self.info(23)), (0, 2))
        # The next Event_Init loads the saved value into both val and val_prev.
        for saved in (1, 0):
            m.call('TestPSSavedStrict', saved)
            m.call('TestPSReenter')
            self.assertEqual((self.info(20), self.info(21)), (saved, saved))

    def test_regular_shield_frame_only_follows_a_counted_powershield(self):
        self.m.cpu.mem_write(self.info(18), plco_common())
        for kind, damage, source in ((1, 3, 'Shield hit'), (0, 3, 'Laser hit'), (2, 0, 'Powershield')):
            with self.subTest(kind=kind, damage=damage):
                self.m.call('TestPSRestore'); self.contact(kind, damage=damage)
                self.sample(1, 179 if kind else 14); self.phase(0); self.phase(2, 24)
                self.assertEqual((self.label(0, 1), self.info(19)), ('%df', -1000))
                self.assertEqual(self.label(0, 2), source)
        # Rolling out of a powershield still fails without a number.
        self.m.call('TestPSRestore'); self.contact(2, damage=3)
        self.sample(1, 179); self.phase(0)
        self.assertEqual(self.label(0, 2), 'Powershield')
        self.phase(2, self.m.call('TestPSEscape', 0))
        self.assertEqual((self.label(0, 1), self.label(0, 2)), ('ROLL', 'Powershield'))
        # Restoring forgets the powershield's frames.
        self.m.call('TestPSRestore')
        self.assertEqual((self.label(0, 1), self.label(0, 2)), ('-', '-'))

    def test_help_says_angling_the_shield_barely_moves_the_reflector(self):
        # EventMenu: option count +4, options +8; each EventOption is 44 bytes, name +12, desc +16.
        word = lambda at: struct.unpack('>I', self.m.cpu.mem_read(at, 4))[0]
        text = lambda at: bytes(self.m.cpu.mem_read(at, 96)).split(b'\0', 1)[0].decode()
        menu = self.info(16)
        options, pages = word(menu + 8), {}
        for i in range(self.m.cpu.mem_read(menu + 4, 1)[0]):
            row = options + 44 * i
            lines = [text(at) for at in (word(row + 16 + 4 * j) for j in range(4)) if at]
            self.assertTrue(lines and all(0 < len(line) <= 60 for line in lines), lines)
            pages[text(word(row + 12))] = ' '.join(lines)
        # The reflector is 0.75 (PlCo 0x2A8) on the shield's own bone, and GuardOn blends the
        # tilt in over its 8 frames: none on reflect frame 1, an eighth of it on frame 2.
        for words in ('not your body', '3/4 its size at its center', "angling won't help"):
            self.assertIn(words, pages['Angling the Shield'])
        self.assertIn('smaller than the normal shield', pages['Two Reflect Frames'])

    def test_the_reflector_is_three_quarters_of_the_shield_and_guardon_blends_tilt_in(self):
        # ftCo_8009370C puts the reflector on the shield's bone at PlCo 0x2A8 against the shield's
        # radius of 1. ftCo_80091E78 weights the tilted pose by GuardOn's frame over its length
        # (fp->x2E8, common action 37), so reflect frame 2 gets a seventh or eighth of the tilt.
        self.assertEqual(struct.unpack_from('>f', plco_common(), 0x2A8)[0], 0.75)
        with (ROOT / 'melee.iso').open('rb') as iso:
            for kind, name, file in iso_data.CHARACTERS:
                body, roots = iso_data.archive(iso_data.read_file(iso, file + '.dat'))
                ft = next(at for n, at in roots.items() if n.startswith('ftData'))
                action = iso_data.u32(body, ft + 0x0C) + 37 * 0x18
                start, size = iso_data.u32(body, action + 4), iso_data.u32(body, action + 8)
                aj = iso_data.read_file(iso, file + 'AJ.dat')
                anim, anim_roots = iso_data.archive(aj[start:start + size])
                tree = next(at for n, at in anim_roots.items() if n.endswith('_GuardOn_figatree'))
                with self.subTest(name=name):
                    self.assertIn(struct.unpack_from('>f', anim, tree + 8)[0], (7, 8))

    def test_every_shieldstun_animation_is_twenty_frames_but_yoshis(self):
        # NormalShieldDelay's GUARD_DAMAGE_END: common action 40, GuardDamage.
        with (ROOT / 'melee.iso').open('rb') as iso:
            for kind, name, file in iso_data.CHARACTERS:
                body, roots = iso_data.archive(iso_data.read_file(iso, file + '.dat'))
                ft = next(at for n, at in roots.items() if n.startswith('ftData'))
                action = iso_data.u32(body, ft + 0x0C) + 40 * 0x18
                start, size = iso_data.u32(body, action + 4), iso_data.u32(body, action + 8)
                with self.subTest(name=name):
                    if name == 'Yoshi':
                        self.assertEqual(size, 0)
                        continue
                    aj = iso_data.read_file(iso, file + 'AJ.dat')
                    anim, anim_roots = iso_data.archive(aj[start:start + size])
                    tree = next(at for n, at in anim_roots.items() if n.endswith('_GuardDamage_figatree'))
                    self.assertEqual(struct.unpack_from('>f', anim, tree + 8)[0], 20)

    def test_rolling_or_spotdodging_out_of_laser_stun_fails_in_shines_fail_color(self):
        for which,label in enumerate(('ROLL','ROLL','DODGE')):
            for kind in (0,1,2):
                with self.subTest(which=which,kind=kind):
                    self.m.call('TestPSRestore'); self.contact(kind)
                    self.sample(1,178 if kind else 14); self.phase(0)
                    self.phase(2,self.m.call('TestPSEscape',which))
                    self.assertEqual(self.label(0,1),label)
                    self.assertEqual(self.info(7)&0xFFFFFFFF,0xFFA2BAFF)
                    self.assertEqual(self.info(0),1)  # Still counted as the action.

    def test_the_next_laser_clears_a_fail(self):
        self.contact(); self.sample(1,14); self.phase(0)
        self.phase(2,self.m.call('TestPSEscape',2))
        self.contact()
        self.assertEqual(self.label(0,1),'-')
        self.assertEqual(self.info(7)&0xFFFFFFFF,0xFFFFFFFF)
        self.sample(2,14); self.phase(0); self.phase(2,20)
        self.assertEqual(self.info(0),1)
        self.assertEqual(self.info(7)&0xFFFFFFFF,0x00FFFFFF)

    def test_new_contact_replaces_pending_and_cpu_or_nana_never_owns_human_result(self):
        self.contact();self.sample(1,87,1)
        self.contact(2,1,0,1);self.contact(2,1,0,2)
        self.assertEqual(self.label(0,2),'Laser hit')
        self.contact(1,8,2)
        self.assertEqual(self.label(0,2),'Shield hit')
        self.assertEqual(self.label(1,2),'Reflect ended')
        self.sample(2,181);self.phase(0);self.phase(2,24)
        self.assertEqual(self.info(0),-1)

    def test_all_menu_values_reload_defaults_and_bounds_are_saved(self):
        m=self.m
        defaults=(0,0,20,0,0,0,1,1,0,1,0,0,0)
        self.assertEqual(tuple(m.call('TestPSPreference',i) for i in range(13)),defaults)
        # Each saved preference's menu row: Samus Pattern (10, T11) sits under the
        # heights and Laser Pattern (11, T11), Falco Position (12, T11) under Falco
        # Location. The height's range (3) is the Min row, then Max. CPU Vulnerability
        # (T11) sits under Movement, so Nana and the rows below it are one lower.
        self.assertEqual(tuple(m.call('TestPSPrefRow',i) for i in range(13)),(2,3,4,5,9,12,14,15,17,18,8,7,11))
        for index,value in [(0,3),(1,50),(2,12),(3,2),(4,1),(5,3),(6,0),(7,0),(8,1),(9,0),(10,2),(11,4),(12,3)]:
            m.call('TestPSChoice',index,value)
        # Min Mid with Max High is the range Mid-High (9); ground row 3 is Center (3).
        saved=(3,12,12,9,1,3,0,0,1,0,2,4,3)
        self.assertEqual(tuple(m.call('TestPSPreference',i) for i in range(13)),saved)
        m.call('TestPSReenter')
        options=self.info(15)
        rows=(3,12,12,2,1,3,0,0,1,0,2,4,3)  # The Min row holds Mid; Center is the ground list's row 3.
        self.assertEqual(tuple(struct.unpack('>h',m.cpu.mem_read(options+m.call('TestPSPrefRow',i)*44+6,2))[0]
                               for i in range(13)),rows)
        self.assertEqual(struct.unpack('>h',m.cpu.mem_read(options+6*44+6,2))[0],3)  # Max: High.
        self.assertEqual((self.info(4),self.info(5),self.info(6)),(1,1,1))
        self.assertEqual(m.call('TestPSDelay',12,12),1)  # Never HSD_Randi(0).
        self.assertEqual(m.call('TestPSDelay',0,60),61)  # Both endpoints available.

    def test_osds_overlay_and_global_suppression_are_independent_and_exit_detaches(self):
        m=self.m
        self.contact();self.sample(1,87,2)
        m.call('TestPSChoice',7,0)
        self.assertEqual((self.info(4),self.info(5),self.info(6)),(1,1,0))
        self.assertEqual(self.color(),YELLOW)
        m.call('TestPSChoice',8,1)
        self.assertEqual(self.info(6),1)
        m.call('TestPSChoice',9,0)
        self.assertEqual(self.color(),0)
        m.call('TestPSChoice',9,1)
        self.assertEqual(self.color(),YELLOW)
        m.call('TestPSExit')
        self.assertEqual((self.info(6),self.info(10),self.info(11),self.info(12),self.color()),(-1,0,1,1,0))

    def test_restore_rewind_and_spawn_discard_timing_and_results(self):
        for reset in ('restore','rewind','spawn'):
            self.m.call('TestPSRestore');self.contact(2,1,0)
            self.sample(10,182);self.phase(0);self.phase(2,24)
            self.assertEqual(self.info(0),1)
            if reset=='restore':self.m.call('TestPSRestore')
            elif reset=='rewind':self.sample(2,182)
            else:
                ft=self.info(17);self.m.cpu.mem_write(ft+8,struct.pack('>I',2));self.sample(11,14)
            self.assertEqual((self.info(0),self.info(9),self.color()),(-1,0,0))


LEGAL = [('GrNLa.dat', 32, None), ('GrNBa.dat', 31, None), ('GrOp.dat', 28, None),
         ('GrSt.dat', 8, {1, 2, 3, 4, 5, 6}), ('GrPs.dat', 3, {34, 35, 36, 51, 52, 53, 54})]
FD, FOUNTAIN, OTHER_STAGE = 32, 2, 4  # GRKINDEXT_FD, _IZUMI, and Kongo Jungle.
CKIND_FALCO, CKIND_SAMUS = 0x14, 0x10
FD_EDGE = 85.5656967
# Saved preferences (TM_PS_*) and their choices.
SPEED, HEIGHT, DIRECTION, PATTERN = 0, 3, 4, 10
FAST, RIGHT, LEFT = 3, 0, 1
SHORT_HOP, PLATFORM, RANDOM = 0, 1, 2
# Missile height above the floor below for Very Low, Low, Mid and High, and
# how far the model's frame timing may move one.
TARGETS = {1: 10.0, 2: 13.0, 3: 16.5, 4: 20.5}
TOLERANCE = .75
# Menu rows.
ROW_CHARACTERS, ROW_STAGE, ROW_HEIGHT, ROW_HEIGHT_MAX, ROW_LASER_PATTERN, ROW_PATTERN = 0, 1, 5, 6, 7, 8
ROW_DIRECTION, ROW_LOCATION, ROW_POSITION, ROW_MOVEMENT, ROW_STRICT, ROW_OVERLAY = 9, 10, 11, 12, 16, 18
ROW_CPU_LINES, ROW_VULN, ROW_BUBBLE, ROW_HELP = 19, 13, 20, 21
# CPU Hop Peak Lines (T11): TM_PS_CPU_LINES, saved as Off (0) or a line color plus one
# (LineColorText). The CPU's kinds (FTKIND_*), and the lines' GX link and batch shape.
CPU_LINES, CPU_VULN, BUBBLE = 13, 14, 15
KIND_SAMUS, KIND_FALCO = 13, 22
MATCHGX_4, GX_LINES = 4, 0xA8


_samus_ecb = None
# The probe model's ECB tables (SIM_ECB_*), by the ISO's action names.
SIM_ECB = ('JumpF', 'SpecialAirS', 'SpecialAir', 'Fall', 'Pass')
JUMP, HOMING, SUPER, FALL_ECB, PASS_ECB = range(5)


def samus_ecb():
    """Samus's ECB bottom over her feet on each animation frame of SIM_ECB's
    actions, and the platform cancel's numbers, from the ISO (scripts/samus_missile.py)."""
    global _samus_ecb
    if _samus_ecb is None:
        import sys
        sys.path.insert(0, str(ROOT / 'scripts'))
        import fighter_move_data as f
        import jump_tops
        import samus_missile
        with open(ROOT / 'melee.iso', 'rb') as iso:
            cancel = samus_missile.platform_cancel(iso)
            ft = jump_tops.Fighter(iso, jump_tops.CAST[samus_missile.SAMUS], samus_missile.SAMUS,
                                   f.archive(f.read_file(iso, 'PlCo.dat')))
        _samus_ecb = ([samus_missile.ecb_bottoms(ft, move) for move in SIM_ECB], cancel)
    return _samus_ecb


def cancel_walk(full_hop, homing, press, height, rise=0., tables=None):
    """The platform cancel's rules, walked apart from the event's: Samus's hop
    (1.7, or 2.1 for a full hop) from 3 frames of jumpsquat, gravity 0.066 to
    1.4 from frame 2, or frame 1 if the missile starts on it (the press's
    think); her ECB's bottom at her feet until airborne frame 10, then JumpF's
    frame k - 1 or the missile's frame k - press; landing where it crosses the
    platform (height + rise a frame) going down. A cancel is that landing
    after the missile spawns (homing frame 24, super 15) and before it ends
    (60, 50), falling slower than PlCo's no-impact speed."""
    ecb, cancel = samus_ecb() if tables is None else tables
    move = ecb[HOMING if homing else SUPER]
    spawn, last = (cancel['homing_frame'], 60) if homing else (15, 50)
    y, v, before = 0., 2.1 if full_hop else 1.7, 0.
    for k in range(1, press + last + 1):
        j = k - press
        if k > 1 or press == 1:
            v = max(v - .066, -1.4)
        y += v
        bottom = y + (0 if k < 10 else move[j] if j >= 0 else ecb[JUMP][min(k - 1, 40)])
        platform = height + rise * (3 + k)
        if before >= platform > bottom:
            return j >= spawn and v > -cancel['no_impact']
        if before >= 0 > bottom:
            return False
        before = bottom
    return False


def cancel_plan(height, rise=0.):
    """The rise: of a short hop's super missile, its homing one, a full hop's
    homing one and its super one, the first that cancels on 5 thinks in a row,
    else the one that cancels on the most (the first on a tie), pressed in the
    middle of them, or None."""
    best = None
    for full_hop, homing in ((0, 0), (0, 1), (1, 1), (1, 0)):
        runs, run = [], []
        for press in range(1, 32):
            if press <= 30 and cancel_walk(full_hop, homing, press, height, rise):
                run.append(press)
            elif run:
                runs.append(run)
                run = []
        for run in runs:
            if best is None or len(run) > best[0]:
                best = (len(run), full_hop, homing, run[(len(run) - 1) // 2])
            if best[0] >= 5:
                return best[1:]
    return best and best[1:]


class StageCase(unittest.TestCase):
    """The production event on each legal stage's native collision lines from
    the ISO, its CPU against the probe's frame models."""
    @classmethod
    def setUpClass(cls):
        build()
        import test_techchase
        cls.floors = {name: test_techchase.native_floors(name) for name, _, _ in LEGAL}

    def setUp(self):
        self.m = fixtures.Machine()
        load_probe(self.m)
        self.load_samus_ecb(samus_ecb()[0])

    def load_samus_ecb(self, tables):
        """The probe Samus's ECB, each table's frames from the ISO (or a test's)."""
        for kind, values in enumerate(tables):
            address = self.m.call('TestPSSamusECB', kind, len(values))
            self.m.cpu.mem_write(address, struct.pack(f'>{len(values)}f', *values))

    def sim(self, key):
        value = self.m.call('TestPSSim', key)
        return value if value < 0x80000000 else value - 0x100000000
    def row(self, row, key):
        value = self.m.call('TestPSRow', row, key)
        return value if value < 0x80000000 else value - 0x100000000
    def text(self, address):
        return bytes(self.m.cpu.mem_read(address, 96)).split(b'\0', 1)[0].decode()
    def label(self, which, row):
        return bytes(self.m.call('TestPSLabel', which, row, i) for i in range(80)).split(b'\0', 1)[0].decode()
    def line(self, ax, ay, bx, by, flags=0, enabled=1):
        return self.m.call('TestPSAddLine', *[round(v * 1000) for v in (ax, ay, bx, by)], flags, enabled)
    def stage(self, filename, stage, normal):
        self.m.call('TestPSStage', stage)
        lines = []
        for index, ax, ay, bx, by, flags in self.floors[filename]:
            enabled = normal is None or index in normal
            self.line(ax, ay, bx, by, flags, enabled)
            if enabled:
                a, b = sorted(((ax, ay), (bx, by)))
                lines.append((a[0], a[1], b[0], b[1], bool(flags & 0x100)))
        return lines
    def fountain(self):
        """Fountain where the game starts it: the main floor, the side platforms
        at 16.125 and 22.125, and the top at 42.75 (notes/LEGAL-STAGE-PLATFORMS.md)."""
        self.m.call('TestPSStage', FOUNTAIN)
        self.line(-63.3476, 0, 63.3476, 0)
        left = self.line(-49.5, 16.125, -21, 16.125, 0x100)
        right = self.line(21, 22.125, 49.5, 22.125, 0x100)
        self.line(-14.25, 42.75, 14.25, 42.75, 0x100)
        lines = [(-63.3476, 0, 63.3476, 0, False), (-49.5, 16.125, -21, 16.125, True),
                 (21, 22.125, 49.5, 22.125, True), (-14.25, 42.75, 14.25, 42.75, True)]
        return lines, left, right
    @staticmethod
    def edges(lines):
        return min(l[0] for l in lines if not l[4]), max(l[2] for l in lines if not l[4])
    @staticmethod
    def side_platform(lines, side):
        platforms = [l for l in lines if l[4] and (l[0] + l[2]) / 2 * side > 10]
        return min(platforms, key=lambda l: abs(l[0] + l[2])) if platforms else None
    def match(self, samus=True, pattern=SHORT_HOP, height=1, direction=RIGHT, speed=FAST):
        for index, value in ((SPEED, speed), (HEIGHT, height), (DIRECTION, direction), (PATTERN, pattern)):
            self.m.call('TestPSSetPreference', index, value)
        self.m.call('TestPSMatch', int(samus))
    def run_frames(self, frames):
        while frames > 0:  # A few frames a call, under the machine's instruction limit.
            self.m.call('TestPSRun', min(frames, 4))
            frames -= 4
    def missiles(self):
        keys = ('height', 'x', 'dir', 'smash', 'descending', 'from_platform', 'frame', 'fastfall')
        out = []
        for i in range(self.sim(0)):
            values = [self.m.call('TestPSMissile', i, k) for k in range(len(keys))]
            values = [v - 0x100000000 if v >= 0x80000000 else v for v in values]
            item = dict(zip(keys, values))
            item['height'] /= 1000; item['x'] /= 1000
            out.append(item)
        return out
    def clean(self, fastfalls=False):
        """No wrong move, and no fastfall but Battlefield's and Dream Land's drops'."""
        self.assertEqual(self.sim(1), 0)
        if not fastfalls:
            self.assertEqual(self.sim(2), 0)


class SamusTests(StageCase):
    """The production event's CPU against a frame model of Samus (see the probe)."""

    def test_falco_keeps_final_destinations_start_and_mirrors_for_left(self):
        lines = self.stage(*LEGAL[0])
        self.match(samus=False)
        self.run_frames(1)
        self.assertAlmostEqual(self.sim(8) / 1000, -60, places=2)  # You, where FD's spawn put you,
        self.assertAlmostEqual(self.sim(6) / 1000, 60, places=2)   # and Falco where his did.
        self.assertEqual((self.sim(9), self.sim(7)), (0, 0))
        self.assertEqual((self.sim(10), self.sim(11)), (-1, -1))
        self.assertEqual(self.sim(15), 1)  # Kept as the event's savestate.
        self.m.call('TestPSChoice', DIRECTION, LEFT)
        self.assertEqual(self.sim(16) & 4, 4)  # A mirrored load,
        self.assertAlmostEqual(self.sim(8) / 1000, 60, places=2)
        self.assertAlmostEqual(self.sim(6) / 1000, -60, places=2)

    def test_falco_starts_on_every_stages_scaled_spot(self):
        for filename, stage, normal in LEGAL[1:]:
            with self.subTest(stage=filename):
                lines = self.stage(filename, stage, normal)
                left, right = self.edges(lines)
                self.match(samus=False)
                self.run_frames(1)
                self.assertAlmostEqual(self.sim(6) / 1000, 60 * right / FD_EDGE, places=2)
                self.assertAlmostEqual(self.sim(8) / 1000, -60 * -left / FD_EDGE, places=2)

    def test_short_hop_missiles_fly_at_each_height_on_every_legal_stage(self):
        for filename, stage, normal in LEGAL:
            for height, target in TARGETS.items():
                with self.subTest(stage=filename, height=height):
                    lines = self.stage(filename, stage, normal)
                    self.match(height=height)
                    self.run_frames(400)
                    self.clean()
                    shots = self.missiles()
                    self.assertGreaterEqual(len(shots), 4)
                    for shot in shots:
                        self.assertTrue(shot['smash'])        # Super missiles,
                        self.assertTrue(shot['descending'])   # on the way down,
                        self.assertEqual(shot['dir'], -1)     # at you,
                        self.assertFalse(shot['from_platform'])
                        self.assertLess(abs(shot['height'] - target), TOLERANCE)
                    self.assertEqual(self.sim(3), 0)  # never landing on a platform.
                    x = self.sim(6) / 1000
                    for l in lines:  # She stands clear of any platform her short hop reaches.
                        if l[4] and l[1] < 29:
                            self.assertFalse(l[0] - 7.99 < x < l[2] + 7.99, (x, l))

    def test_random_height_picks_each_of_the_four(self):
        self.stage(*LEGAL[0])
        self.m.call('TestPSRandom', 4, 0, 1, 2, 3)
        self.match(height=0)
        self.run_frames(500)
        self.clean()
        heights = sorted(round(s['height']) for s in self.missiles())
        for target in TARGETS.values():
            self.assertTrue(any(abs(h - target) < TOLERANCE + .5 for h in heights), (target, heights))

    def platform_height(self, lines, platform):
        """A side platform's height over the floor under its middle."""
        x = (platform[0] + platform[2]) / 2
        floor = max(ay + (by - ay) * (x - ax) / (bx - ax) for ax, ay, bx, by, plat in lines
                    if not plat and ax <= x <= bx)
        return platform[1] - floor

    def test_platform_pattern_cancels_onto_the_side_platform_then_drops_and_fires_on_the_way_down(self):
        # Each stage's rise (full hop, homing, press think): Battlefield's short hop
        # homing missile on its one think, Dream Land's full hop homing missile,
        # Yoshi's and Stadium's short hop super missiles.
        plans = {'GrNBa.dat': (0, 1, 2), 'GrOp.dat': (1, 1, 6), 'GrSt.dat': (0, 0, 5), 'GrPs.dat': (0, 0, 5)}
        for filename, stage, normal in LEGAL[1:]:
            for height in (1, 2, 4):
                with self.subTest(stage=filename, height=height):
                    lines = self.stage(filename, stage, normal)
                    platform = self.side_platform(lines, 1)
                    over = self.platform_height(lines, platform)
                    plan = plans[filename]
                    self.assertEqual(cancel_plan(over), plan)
                    full_hop, homing, press = plan
                    fastfalls = filename in ('GrNBa.dat', 'GrOp.dat')
                    self.match(pattern=PLATFORM, height=height)
                    self.run_frames(1)
                    self.assertAlmostEqual(self.sim(6) / 1000, (platform[0] + platform[2]) / 2, places=2)
                    self.run_frames(700)
                    self.clean(fastfalls)
                    shots = self.missiles()
                    rising = [s for s in shots if not s['from_platform']]
                    falling = [s for s in shots if s['from_platform']]
                    self.assertGreaterEqual(len(rising), 4)
                    self.assertGreaterEqual(len(falling), 4)
                    # Every rise lands on the platform with no lag: no-impact landings.
                    self.assertGreaterEqual((self.sim(20), self.sim(4)), (4, 4))
                    self.assertEqual(self.sim(21), 0)
                    # Each rising missile spawns where the walk has her then.
                    y, v = 0., 2.1 if full_hop else 1.7
                    for k in range(1, press + (24 if homing else 15) + 1):
                        if k > 1 or press == 1:
                            v = max(v - .066, -1.4)
                        y += v
                    for shot in rising:
                        self.assertEqual(shot['smash'], not homing)
                        self.assertFalse(shot['descending'] or shot['fastfall'])
                        self.assertLess(abs(shot['height'] - (y + 9.92)), .05)
                    # The drops: from Battlefield's and Dream Land's a fastfall, the
                    # stick flicked down the think after Pass's first, so the
                    # highest missile is pressed the think after: Pass's -0.5 and
                    # its gravity, a fastfall frame (2.3), then 16 frames of the
                    # missile at terminal speed (1.4), and within half a fastfall
                    # frame of the height. Elsewhere none: the highest is pressed on
                    # the drop's first think, 16 frames from -0.5 under gravity.
                    if fastfalls:
                        highest, tolerance = over - .566 - 2.3 - 16 * 1.4 + 9.92, 1.16
                    else:
                        highest, tolerance = over - 16 * .5 - .066 * 136 + 9.92, TOLERANCE
                    for shot in falling:
                        self.assertTrue(shot['smash'] and shot['descending'])
                        self.assertEqual(shot['fastfall'], fastfalls)
                        self.assertLess(abs(shot['height'] - min(TARGETS[height], highest)), tolerance)
                    self.assertEqual(self.sim(2), len(falling) if fastfalls else 0)
                    # They alternate: up, then down from the platform.
                    order = [s['from_platform'] for s in shots]
                    self.assertTrue(all(a != b for a, b in zip(order, order[1:])), order)
                    self.assertTrue(all(s['dir'] == -1 for s in shots))

    def test_the_platform_cancel_is_faster_than_the_old_full_hop(self):
        # Fountain's right platform where it starts (22.125: a short hop's super
        # missile cancels) and 5.25 higher, where nothing cancels and the rise is
        # the old full hop with a super missile on its first airborne frame,
        # which lands on the platform with Landing's lag. Rise to rise, the
        # cancel's cycle is 73 frames to the full hop's 90 (on Stadium it's 70
        # to about 95: there the full hop falls further to the platform).
        cycles = {}
        for dy in (0, 5250):
            lines, left, right = self.fountain()
            self.m.call('TestPSMoveLine', right, dy, 1)
            self.assertEqual(cancel_plan(22.125 + dy / 1000) is None, dy > 0)
            self.match(pattern=PLATFORM, height=1)
            self.run_frames(800)
            self.clean()
            rising = [s['frame'] for s in self.missiles() if not s['from_platform']]
            cycles[dy] = [b - a for a, b in zip(rising, rising[1:])]
            self.assertGreaterEqual(len(cycles[dy]), 4)
            self.assertEqual(len(set(cycles[dy])), 1, cycles[dy])
            # Every rise lands on the platform: with no lag, or all with lag.
            self.assertEqual((self.sim(20) > 0, self.sim(21) > 0), (dy == 0, dy > 0))
        self.assertGreater(cycles[5250][0] - cycles[0][0], 15, cycles)

    def test_a_cancel_that_misses_makes_the_next_rise_the_full_hop(self):
        # A probe whose homing missile's pose sits 0.3 lower than the event's
        # walk: Battlefield's short hop never reaches the platform, so each miss
        # makes the next rise the old full hop with a super missile, which lands
        # on the platform with Landing's lag, and then it tries again.
        tables, cancel = samus_ecb()
        lowered = list(tables)
        lowered[HOMING] = [b - .3 for b in tables[HOMING]]
        self.load_samus_ecb(lowered)
        self.stage(*LEGAL[1])
        self.match(pattern=PLATFORM, height=1)
        self.run_frames(900)
        self.clean(fastfalls=True)
        rises = [s for s in self.missiles() if not s['from_platform']]
        self.assertGreaterEqual(len(rises), 4)
        self.assertEqual([s['smash'] for s in rises], [i % 2 == 1 for i in range(len(rises))])
        self.assertEqual(self.sim(20), 0)  # Never a no-impact landing,
        self.assertGreaterEqual(self.sim(21), len(rises) // 2)  # the full hops landing with lag.

    def test_the_events_plans_and_ecb_tables_are_the_isos(self):
        tables, cancel = samus_ecb()
        self.assertEqual((cancel['homing_frame'], cancel['no_impact']), (24, 1.0))
        for kind in (JUMP, HOMING, SUPER):
            with self.subTest(table=SIM_ECB[kind]):
                self.assertEqual(self.m.call('TestPSEventECB', kind, len(tables[kind])), 0xFFFFFFFF)
                for frame, bottom in enumerate(tables[kind]):
                    self.assertAlmostEqual(self.m.call('TestPSEventECB', kind, frame) / 1000, bottom, delta=.0015)
        self.match(pattern=PLATFORM)
        # Every height Fountain's side platforms take, still and moving as they
        # do (0.15 up and 0.1 down a frame, scaled by 0.75), and the other stages'.
        heights = [12.375 + .25 * i for i in range(61)] + [27.2, 30.1333, 24.3979, 25]
        for over in heights:
            for rise in (0, .1125, -.075):
                with self.subTest(height=over, rise=rise):
                    # The probe takes thousandths, so the walk gets what it gets.
                    h, r = round(over * 1000), round(rise * 1000)
                    plan = cancel_plan(h / 1000, r / 1000)
                    got = self.m.call('TestPSSamusRise', h, r)
                    self.assertEqual(got, 0 if plan is None else 1 << 24 | plan[0] << 16 | plan[1] << 8 | plan[2])

    def test_the_rise_reads_the_platform_over_her_and_how_it_moves(self):
        lines, left, right = self.fountain()
        self.match(pattern=PLATFORM)
        self.assertEqual(self.m.call('TestPSPlatformAbove', 35250, 0), 22125)
        self.assertEqual(self.m.call('TestPSPlatformAbove', 35250, 1), 0)
        self.m.call('TestPSLineSpeed', right, 113)
        self.assertEqual(self.m.call('TestPSPlatformAbove', 35250, 1), 113)
        self.m.call('TestPSMoveLine', right, 20000, 1)  # Out of her full hop's reach.
        self.assertEqual(self.m.call('TestPSPlatformAbove', 35250, 0), 0xFFFFFFFF)

    def test_direction_left_mirrors_samus_under_the_left_platform(self):
        lines = self.stage(*LEGAL[1])  # Battlefield
        platform = self.side_platform(lines, -1)
        self.match(pattern=PLATFORM, direction=LEFT)
        self.run_frames(1)
        self.assertAlmostEqual(self.sim(6) / 1000, (platform[0] + platform[2]) / 2, places=2)
        self.run_frames(500)
        self.clean(fastfalls=True)  # Battlefield's drops.
        shots = self.missiles()
        self.assertGreaterEqual(len(shots), 4)
        self.assertTrue(all(s['dir'] == 1 for s in shots))

    def test_random_pattern_mixes_short_hops_and_the_platform(self):
        self.stage(*LEGAL[1])
        self.m.call('TestPSRandom', 2, 0, 1, 0, 0)
        self.match(pattern=RANDOM)
        self.run_frames(900)
        self.clean(fastfalls=True)
        shots = self.missiles()
        self.assertTrue(any(s['from_platform'] for s in shots))
        self.assertTrue(any(not s['from_platform'] and s['descending'] for s in shots))  # A short hop,
        self.assertTrue(any(not s['from_platform'] and not s['descending'] for s in shots))  # and a rise.

    def test_final_destination_has_no_platform_so_its_patterns_short_hop(self):
        self.stage(*LEGAL[0])
        for pattern in (PLATFORM, RANDOM):
            with self.subTest(pattern=pattern):
                self.match(pattern=pattern)
                self.assertEqual(self.text(self.m.call('TestPSRowValue', ROW_PATTERN, 1)), 'Platform (N/A)')
                self.assertEqual(self.text(self.m.call('TestPSRowValue', ROW_PATTERN, 2)), 'Random (N/A)')
                self.run_frames(300)
                self.clean()
                shots = self.missiles()
                self.assertGreaterEqual(len(shots), 3)
                self.assertTrue(all(s['descending'] and not s['from_platform'] for s in shots))
                self.assertEqual(self.sim(4), 0)
                self.assertAlmostEqual(self.sim(6) / 1000, 60, places=2)

    def test_fountain_platforms_that_move_or_sink(self):
        lines, left, right = self.fountain()
        # Short Hop stands clear of the side platform even at its lowest.
        self.match()
        self.run_frames(1)
        x = self.sim(6) / 1000
        self.assertFalse(21 - 8 < x < 49.5 + 8, x)
        # Platform: under the right platform, which rises, sinks and goes.
        self.match(pattern=PLATFORM, height=2)
        self.run_frames(1)
        self.assertAlmostEqual(self.sim(6) / 1000, 35.25, places=2)
        for dy, enabled in ((5000, 1), (-12000, 1), (0, 0), (0, 1)):
            with self.subTest(dy=dy, enabled=enabled):
                self.m.call('TestPSMoveLine', right, dy, enabled)
                before = len(self.missiles())
                self.run_frames(300)
                self.clean()
                shots = self.missiles()[before:]
                self.assertGreaterEqual(len(shots), 2)
                for shot in shots:
                    self.assertFalse(shot['fastfall'])
                    if shot['from_platform']:
                        self.assertTrue(shot['smash'])
                        self.assertTrue(shot['descending'])
                        self.assertLess(shot['height'], TARGETS[2] + TOLERANCE)
                if not enabled:  # No platform: full hops back to the ground.
                    self.assertFalse(any(s['from_platform'] for s in shots))

    def test_another_stage_restarts_on_final_destination(self):
        self.m.call('TestPSStage', OTHER_STAGE)
        self.line(-50, 0, 50, 0)
        self.match()
        self.run_frames(5)
        self.assertEqual(self.sim(12), FD)
        self.assertEqual((self.sim(14), self.sim(0), self.sim(15)), (0, 0, 0))  # No inputs, no setup.
        self.assertEqual((self.sim(18), self.sim(19)), (0, -1))  # Detached, as on Exit.

    def test_rows_follow_the_cpu(self):
        self.stage(*LEGAL[1])
        self.match(samus=False)
        self.assertEqual((self.row(ROW_PATTERN, 0), self.row(ROW_MOVEMENT, 0)), (1, 0))
        self.assertEqual(tuple(self.row(r, 0) for r in (ROW_LASER_PATTERN, ROW_LOCATION, ROW_POSITION)), (0, 0, 0))
        self.assertEqual(self.text(self.row(ROW_HEIGHT, 2)), 'Min Laser Height')
        self.assertEqual(self.text(self.row(ROW_HEIGHT_MAX, 2)), 'Max Laser Height')
        self.assertEqual(self.text(self.row(ROW_OVERLAY, 2)), 'Laser Recovery Cue')
        self.assertEqual(self.text(self.row(ROW_STRICT, 6)), "Off: after a powershield, Act out of Laser's color")
        self.assertEqual(self.label(0, 0), 'Act out of Laser')
        self.match(samus=True)
        self.assertEqual((self.row(ROW_PATTERN, 0), self.row(ROW_MOVEMENT, 0)), (0, 1))
        self.assertEqual(tuple(self.row(r, 0) for r in (ROW_LASER_PATTERN, ROW_LOCATION, ROW_POSITION)), (1, 1, 1))
        self.assertEqual(self.text(self.row(ROW_HEIGHT, 2)), 'Min Missile Height')
        self.assertEqual(self.text(self.row(ROW_HEIGHT_MAX, 2)), 'Max Missile Height')
        self.assertEqual(self.text(self.row(ROW_OVERLAY, 2)), 'Missile Recovery Cue')
        self.assertEqual(self.text(self.row(ROW_STRICT, 6)), "Off: after a powershield, Act out of Missile's color")
        self.assertEqual(self.text(self.m.call('TestPSRowValue', ROW_PATTERN, 1)), 'Platform')
        self.assertEqual(self.label(0, 0), 'Act out of Missile')
        self.m.call('TestPSContact', 0, 0, 4, 0)
        self.assertEqual(self.label(0, 2), 'Missile hit')
        self.m.call('TestPSContact', 2, 1, 0, 0)
        self.assertEqual(self.label(1, 2), 'Reflected missile')

    def test_change_characters_offers_falco_and_samus_and_change_stage_the_legal_six(self):
        self.stage(*LEGAL[1])
        self.match(samus=False)
        self.assertEqual(self.row(ROW_CHARACTERS, 5), self.m.call('TestPSSwap', 6))
        self.assertEqual(self.row(ROW_STAGE, 5), self.m.call('TestPSSwap', 5))
        self.assertEqual(self.m.call('TestPSSwap', 0), 2)
        self.assertEqual((self.text(self.m.call('TestPSSwap', 1)), self.text(self.m.call('TestPSSwap', 2))), ('Falco', 'Samus'))
        self.assertEqual((self.m.call('TestPSSwap', 3), self.m.call('TestPSSwap', 4), self.m.call('TestPSSwap', 9)), (0, 0, 0))
        self.assertEqual(self.m.call('TestPSSwap', 7), 1 << 1)  # Battlefield is current.
        self.m.call('TestPSSwapCPU', 1)
        self.assertEqual(self.m.call('TestPSSwap', 8), CKIND_SAMUS)
        self.assertEqual((self.sim(18), self.sim(19)), (0, -1))  # Let go before the restart.

    def test_samus_pattern_saves_and_moves_her(self):
        lines = self.stage(*LEGAL[1])
        platform = self.side_platform(lines, 1)
        self.match()
        self.run_frames(1)
        spot = self.sim(6) / 1000
        self.m.call('TestPSChoice', PATTERN, PLATFORM)
        self.assertEqual(self.m.call('TestPSPreference', PATTERN), PLATFORM)
        self.assertAlmostEqual(self.sim(6) / 1000, (platform[0] + platform[2]) / 2, places=2)
        self.m.call('TestPSChoice', PATTERN, SHORT_HOP)
        self.assertAlmostEqual(self.sim(6) / 1000, spot, places=2)


# Falco's saved preferences (TM_PS_*) and their choices.
MOVEMENT, LASER, POSITION = 5, 11, 12
IN_PLACE, MOVE_RANDOM, APPROACHING, RETREATING = 0, 1, 2, 3
SH, HI_HI_LOW, HIGH_MEDHIGH, HIGH_MEDIUM, HIGH_LOW, ALL_COMBOS, LASER_RANDOM = range(7)
POS_RIGHT, POS_FAR_RIGHT, POS_CENTER_RIGHT, POS_CENTER, POS_CENTER_LEFT, POS_RIGHT_PLAT, POS_TOP_PLAT, POS_LEFT_PLAT = range(8)
# Laser Height's saved ranges (TMPowershieldHeight) as Min and Max, 0 Very Low to 3 High.
RANGES = ((0, 3), (0, 0), (1, 1), (2, 2), (3, 3), (0, 1), (0, 2), (1, 2), (1, 3), (2, 3))
# Each height's short hop laser over the floor, in the model: the timings the
# short hops always had (B on airborne frame 12, 6, 5 or 3, fastfalling on 21
# or 14), read the next frame.
LEVELS = (4.52, 6.76, 10.26, 17.26)
# Target Practice's full hop combos for Falco (docs/TARGET-PRACTICE.md): shots, press, fastfall, heights.
COMBOS = {HI_HI_LOW: (3, 6, 37, (55.90, 54.86, 4.32)), HIGH_MEDHIGH: (2, 13, 0, (60.80, 40.72)),
          HIGH_MEDIUM: (2, 13, 30, (60.80, 20.70)), HIGH_LOW: (2, 14, 27, (60.82, 8.17))}
BUTTON_A = 0x100  # HSD_BUTTON_A


class FalcoTests(StageCase):
    """The production event's Falco against the probe's frame model of him:
    the short hops, Laser Pattern's combos, and Falco Location and Position."""
    def signed(self, value): return value - (1 << 32) if value >= 1 << 31 else value
    def falco_info(self, key): return self.signed(self.m.call('TestPSFalco', key))
    def random(self, values):
        self.m.call('TestPSRandom', len(values), *(list(values) + [0] * 4)[:4])
        for i, value in enumerate(values[4:], 4): self.m.call('TestPSRandomValue', i, value)
    def falco(self, laser=SH, position=POS_RIGHT, movement=IN_PLACE, height=2, direction=RIGHT, rng=()):
        for index, value in ((LASER, laser), (POSITION, position), (MOVEMENT, movement)):
            self.m.call('TestPSSetPreference', index, value)
        self.random(rng)
        self.match(samus=False, height=height, direction=direction)
    def shots(self):
        keys = ('y', 'x', 'dir', 'frame', 'hop', 'from_line', 'landed_line')
        out = []
        for i in range(self.falco_info(0)):
            shot = dict(zip(keys, (self.signed(self.m.call('TestPSFalcoShot', i, k)) for k in range(len(keys)))))
            shot['y'] /= 1000; shot['x'] /= 1000
            out.append(shot)
        return out
    def landings(self):
        keys = ('line', 'x', 'y', 'frame', 'hop', 'platform')
        out = []
        for i in range(self.falco_info(1)):
            landing = dict(zip(keys, (self.signed(self.m.call('TestPSFalcoLanding', i, k)) for k in range(len(keys)))))
            landing['x'] /= 1000; landing['y'] /= 1000
            out.append(landing)
        return out
    def hops(self):
        """Each finished hop's landing, with its shots' heights over the floor it landed on."""
        shots = self.shots()
        hops = []
        for landing in self.landings():
            if landing['hop'] < 1: continue
            heights = [round(s['y'] - landing['y'], 2) for s in shots if s['hop'] == landing['hop']]
            hops.append(dict(landing, heights=heights))
        return hops
    def falco_clean(self):
        # No wrong move, no shot cut off by a landing, no running off a floor.
        self.assertEqual((self.falco_info(2), self.falco_info(3), self.falco_info(4)), (0, 0, 0))
    def spot(self):
        return self.sim(6) / 1000, self.sim(7) / 1000
    def you(self):
        return self.sim(8) / 1000, self.sim(9) / 1000
    @staticmethod
    def top_platform(lines):
        tops = [l for l in lines if l[4] and l[0] <= 0 <= l[2]]
        return max(tops, key=lambda l: l[1]) if tops else None
    @staticmethod
    def middle(line): return (line[0] + line[2]) / 2

    def test_short_hops_fly_at_each_height_from_min_to_max(self):
        self.stage(*LEGAL[0])
        self.falco()
        self.run_frames(1)
        for level, height in enumerate(LEVELS):
            self.assertAlmostEqual(self.m.call('TestPSLevelHeight', level) / 1000, height, places=2)
        for code, level in ((1, 0), (2, 1), (3, 2), (4, 3)):
            with self.subTest(code=code):
                self.falco(height=code)
                self.run_frames(400)
                self.falco_clean()
                heights = [round(s['y'], 2) for s in self.shots()]
                self.assertGreaterEqual(len(heights), 10)
                self.assertEqual(set(heights), {LEVELS[level]})
        # Each short hop draws its movement (In-Place: one choice), then its height.
        for code, draws, expect in ((7, (0, 0, 0, 1), {LEVELS[1], LEVELS[2]}),          # Low to Mid,
                                    (0, (0, 0, 1, 2, 3), set(LEVELS)),                   # Very Low to High, Random's old value.
                                    (9, (0, 0, 0, 1), {LEVELS[2], LEVELS[3]})):          # Mid to High.
            with self.subTest(code=code):
                self.falco(height=code, rng=draws)
                self.run_frames(600)
                self.falco_clean()
                self.assertEqual({round(s['y'], 2) for s in self.shots()}, expect)

    def test_min_and_max_keep_their_order_and_save_one_range(self):
        self.stage(*LEGAL[0])
        for code, (low, high) in enumerate(RANGES):
            with self.subTest(code=code):
                self.m.call('TestPSSetPreference', HEIGHT, code)
                self.m.call('TestPSReenter')
                self.assertEqual((self.row(ROW_HEIGHT, 1), self.row(ROW_HEIGHT_MAX, 1)), (low, high))
        self.m.call('TestPSSetPreference', HEIGHT, 12)  # Not a range: Very Low to High.
        self.m.call('TestPSReenter')
        self.assertEqual((self.row(ROW_HEIGHT, 1), self.row(ROW_HEIGHT_MAX, 1)), (0, 3))
        self.falco(height=8)  # Low to High.
        for row, value, rows, code in ((ROW_HEIGHT, 3, (3, 3), 4),        # Min up to Max: just High.
                                       (ROW_HEIGHT_MAX, 0, (0, 0), 1),    # Max under Min pulls Min down.
                                       (ROW_HEIGHT_MAX, 2, (0, 2), 6),    # Very Low to Mid.
                                       (ROW_HEIGHT, 1, (1, 2), 7)):       # Low to Mid.
            self.m.call('TestPSSetRow', row, value)
            self.assertEqual((self.row(ROW_HEIGHT, 1), self.row(ROW_HEIGHT_MAX, 1)), rows)
            self.assertEqual(self.m.call('TestPSPreference', HEIGHT), code)

    def test_combos_fly_at_target_practices_heights(self):
        self.stage(*LEGAL[0])
        self.falco()
        self.run_frames(1)
        for combo, (count, press, fastfall, heights) in COMBOS.items():
            self.assertEqual(tuple(self.m.call('TestPSCombo', combo - 1, k) for k in range(3)), (count, press, fastfall))
            with self.subTest(combo=combo):
                self.falco(laser=combo)
                self.run_frames(700)
                self.falco_clean()
                hops = self.hops()
                self.assertGreaterEqual(len(hops), 6)
                for hop in hops:
                    self.assertEqual(len(hop['heights']), count)
                    for got, want in zip(hop['heights'], heights): self.assertAlmostEqual(got, want, places=1)
                    self.assertFalse(hop['platform'])
                # Hi-Hi-Low (after its second shot), High-Medium and High-Low (after their first)
                # fastfall, once a hop (the last hop may still be in the air), on the planned
                # frame: a frame off and the low shot misses its height.
                fastfalls = self.falco_info(5)
                if combo in (HI_HI_LOW, HIGH_MEDIUM, HIGH_LOW): self.assertIn(fastfalls - len(hops), (0, 1))
                else: self.assertEqual(fastfalls, 0)
        # All Combos mixes them; Random mixes them with short hops.
        for laser, singles in ((ALL_COMBOS, False), (LASER_RANDOM, True)):
            with self.subTest(laser=laser):
                self.falco(laser=laser, rng=(0, 1, 2, 3, 5))
                self.run_frames(1500)
                self.falco_clean()
                counts = {len(h['heights']) for h in self.hops()}
                self.assertTrue({2, 3} <= counts, counts)
                self.assertEqual(1 in counts, singles)

    def test_combos_come_toward_you_without_passing_you_and_stay_on_stage(self):
        self.stage(*LEGAL[0])
        for laser in (HI_HI_LOW, HIGH_LOW):
            for movement in (APPROACHING, RETREATING, MOVE_RANDOM):
                with self.subTest(laser=laser, movement=movement):
                    self.falco(laser=laser, movement=movement, rng=(5, 0, 9, 13))
                    self.run_frames(2000)
                    self.falco_clean()
                    you = self.you()[0]
                    hops = self.hops()
                    self.assertGreaterEqual(len(hops), 15)
                    xs = [h['x'] for h in hops]
                    self.assertTrue(all(x >= you + 15 - 2 for x in xs), xs)  # Short of you (steering can overshoot a unit).
                    self.assertTrue(all(x <= 85.5657 - 8 + .5 for x in xs), xs)
                    self.assertTrue(all(len(h['heights']) == COMBOS[laser][0] for h in hops))
                    if movement == APPROACHING: self.assertLess(min(xs), 50)

    def test_combos_under_platforms_drift_out_or_short_hop(self):
        # On the ground, a full hop that comes down over a platform lands on it
        # and loses its last shot: Falco drifts out from under first, or short hops.
        for filename, stage, normal in LEGAL[1:]:
            for laser in (HI_HI_LOW, HIGH_LOW):
                with self.subTest(stage=filename, laser=laser):
                    self.stage(filename, stage, normal)
                    self.falco(laser=laser, movement=MOVE_RANDOM, rng=(0, 5, 9, 13, 2))
                    self.run_frames(1500)
                    self.falco_clean()
                    hops = self.hops()
                    self.assertTrue(all(not h['platform'] for h in hops), [(h['line'], h['x']) for h in hops])
                    self.assertTrue(any(len(h['heights']) == COMBOS[laser][0] for h in hops))
                    for hop in hops: self.assertIn(len(hop['heights']), (1, COMBOS[laser][0]))

    def test_ground_positions_on_every_stage(self):
        for filename, stage, normal in LEGAL:
            lines = self.stage(filename, stage, normal)
            left, right = self.edges(lines)
            for position, x in ((POS_FAR_RIGHT, 75), (POS_CENTER_RIGHT, 30), (POS_CENTER, 0), (POS_CENTER_LEFT, -30)):
                with self.subTest(stage=filename, position=position):
                    self.falco(position=position)
                    self.run_frames(1)
                    spot = x * (right if x > 0 else -left) / FD_EDGE
                    got = self.spot()[0]
                    if filename == 'GrNLa.dat': self.assertAlmostEqual(got, spot, places=2)
                    # Off any platform his short hop reaches (only Fountain's side ones could).
                    for l in lines:
                        if l[4] and l[1] < 18: self.assertFalse(l[0] - 7.99 < got < l[2] + 7.99)
                    self.assertAlmostEqual(self.you()[0], -60 * -left / FD_EDGE, places=2)
                    self.assertTrue(any(l[0] <= got <= l[2] and not l[4] and abs(l[1] + (l[3] - l[1]) * (got - l[0]) /
                                        (l[2] - l[0]) - self.spot()[1]) < .01 for l in lines))  # On the ground there.

    def test_platform_positions_put_you_on_the_side_platform_away_from_falco(self):
        for filename, stage, normal in LEGAL[1:]:
            lines = self.stage(filename, stage, normal)
            sides = {1: self.side_platform(lines, 1), -1: self.side_platform(lines, -1), 0: self.top_platform(lines)}
            for position, side in ((POS_RIGHT_PLAT, 1), (POS_TOP_PLAT, 0), (POS_LEFT_PLAT, -1)):
                for direction, mirror in ((RIGHT, 1), (LEFT, -1)):
                    with self.subTest(stage=filename, position=position, direction=direction):
                        self.falco(position=position, direction=direction)
                        self.run_frames(1)
                        # Direction Left mirrors it. Stadium has no top platform: Falco
                        # stays on his own side's, and you on the other.
                        his = side if sides[side] else 1
                        want = sides[his * mirror or 0]
                        x, y = self.spot()
                        self.assertAlmostEqual(x, mirror * self.middle(sides[his]), delta=1)
                        self.assertAlmostEqual(y, want[1], delta=.2)
                        mine = sides[-his * mirror] if his else sides[-mirror]
                        self.assertAlmostEqual(self.you()[0], self.middle(mine), delta=1)
                        self.assertAlmostEqual(self.you()[1], mine[1], delta=.2)

    def test_final_destination_has_no_platforms_so_falco_stays_on_the_ground(self):
        self.stage(*LEGAL[0])
        self.falco(position=POS_TOP_PLAT)
        self.run_frames(1)
        self.assertEqual(self.text(self.m.call('TestPSRowValue', ROW_LOCATION, 1)), 'Platforms (N/A)')
        self.assertEqual(self.text(self.m.call('TestPSRowValue', ROW_POSITION, 1)), 'Top Plat (N/A)')
        self.assertEqual((self.spot(), self.you()), ((60, 0), (-60, 0)))
        self.run_frames(400)
        self.falco_clean()
        self.assertEqual(self.m.call('TestPSPreference', POSITION), POS_TOP_PLAT)  # Kept for other stages.

    def test_in_place_on_a_platform_stays_on_it(self):
        for filename, stage, normal in LEGAL[1:]:
            for laser in (SH, HI_HI_LOW, HIGH_LOW):
                with self.subTest(stage=filename, laser=laser):
                    self.stage(filename, stage, normal)
                    self.falco(laser=laser, position=POS_TOP_PLAT if stage != 3 else POS_RIGHT_PLAT)
                    self.run_frames(1)
                    start = self.sim(17)
                    self.run_frames(3000)
                    self.falco_clean()
                    hops = self.hops()
                    self.assertGreaterEqual(len(hops), 30 if laser == SH else 15)
                    self.assertEqual({h['line'] for h in hops}, {start})
                    if laser == SH:  # Low, or near it for a hop back to the middle.
                        self.assertTrue(all(len(h['heights']) == 1 and abs(h['heights'][0] - LEVELS[1]) < 1.6 for h in hops))
                        self.assertGreater(sum(h['heights'] == [LEVELS[1]] for h in hops), len(hops) // 2)
                    else:
                        self.assertTrue(any(len(h['heights']) == COMBOS[laser][0] for h in hops))

    def test_platforms_approaching_hops_to_your_platform_by_the_top(self):
        for filename, stage, normal in LEGAL[1:]:
            with self.subTest(stage=filename):
                lines = self.stage(filename, stage, normal)
                # Every draw approaches (2 of 11 stay, 7 come, 2 go).
                self.falco(position=POS_RIGHT_PLAT, movement=APPROACHING, rng=(5,))
                self.run_frames(1500)
                self.falco_clean()
                hops = self.hops()
                left = self.side_platform(lines, -1)
                # He ends on your platform, 6 short of you on his side, every hop with a laser.
                self.assertTrue(hops[-1]['platform'])
                self.assertAlmostEqual(hops[-1]['y'], left[1], delta=.2)
                arrival = next(h for h in hops if abs(h['y'] - left[1]) < .2 and left[0] <= h['x'] <= left[2])
                self.assertAlmostEqual(arrival['x'], self.you()[0] + 6, delta=2)
                self.assertTrue(all(len(h['heights']) == 1 for h in hops))
                # Each move's laser is near Low over the floor it lands on.
                for hop in hops: self.assertLess(abs(hop['heights'][0] - LEVELS[1]), 1.6, hop)
                if stage != 3:  # Stadium has no top platform: it goes by the ground.
                    top = self.top_platform(lines)
                    self.assertTrue(any(abs(h['y'] - top[1]) < .01 for h in hops))
                    self.assertTrue(all(h['platform'] for h in hops))
                else:
                    self.assertTrue(any(not h['platform'] for h in hops))

    def test_platforms_retreating_goes_to_the_platform_farthest_from_you(self):
        lines = self.stage(*LEGAL[1])  # Battlefield
        self.falco(position=POS_TOP_PLAT, movement=RETREATING, rng=(11,))  # Every draw goes.
        self.run_frames(800)
        self.falco_clean()
        hops = self.hops()
        right = self.side_platform(lines, 1)
        self.assertAlmostEqual(hops[-1]['y'], right[1], delta=.2)
        self.assertGreater(hops[-1]['x'], 0)
        self.assertTrue(all(h['platform'] for h in hops))
        # Then you go to the other side: he comes back across.
        self.m.call('TestPSPlacePlayer', int(self.middle(right) * 1000), self.m.call('TestPSSim', 17))
        before = len(hops)
        self.run_frames(800)
        self.falco_clean()
        hops = self.hops()[before:]
        self.assertLess(hops[-1]['x'], 0)

    def test_fountains_moving_platforms(self):
        lines, left, right = self.fountain()
        self.falco(position=POS_RIGHT_PLAT, movement=IN_PLACE)
        self.run_frames(1)
        self.assertAlmostEqual(self.spot()[1], 22.125, places=2)
        self.run_frames(300)
        self.falco_clean()
        # The platform sinks away: he lands on the ground, then hops back up to one.
        self.m.call('TestPSMoveLine', right, 0, 0)
        self.run_frames(600)
        hops = self.hops()
        self.assertTrue(any(not h['platform'] for h in hops))
        self.assertTrue(hops[-1]['platform'])

    def test_falco_position_rows_mirror_and_skip_a_missing_platform(self):
        self.stage(*LEGAL[1])
        self.falco()
        self.run_frames(1)
        values = lambda: tuple(self.text(self.m.call('TestPSRowValue', ROW_POSITION, i)) for i in range(self.row(ROW_POSITION, 4)))
        self.assertEqual(values(), ('Far Right', 'Right', 'Center Right', 'Center', 'Center Left'))
        self.assertEqual(self.row(ROW_POSITION, 1), 1)  # Right, the default.
        self.m.call('TestPSChoice', DIRECTION, LEFT)
        self.assertEqual(values(), ('Far Left', 'Left', 'Center Left', 'Center', 'Center Right'))
        self.m.call('TestPSSetRow', ROW_LOCATION, 1)
        self.assertEqual(self.m.call('TestPSPreference', POSITION), POS_RIGHT_PLAT)
        self.assertEqual(values(), ('Left Plat', 'Top Plat', 'Right Plat'))
        self.assertLess(self.spot()[0], 0)  # Direction Left: his own side's platform is the left one.
        self.m.call('TestPSChoice', DIRECTION, RIGHT)
        self.assertEqual(values(), ('Right Plat', 'Top Plat', 'Left Plat'))
        for row, code in ((1, POS_TOP_PLAT), (2, POS_LEFT_PLAT), (0, POS_RIGHT_PLAT)):
            self.m.call('TestPSSetRow', ROW_POSITION, row)
            self.assertEqual(self.m.call('TestPSPreference', POSITION), code)
        self.m.call('TestPSSetRow', ROW_LOCATION, 0)
        self.assertEqual((self.m.call('TestPSPreference', POSITION), self.row(ROW_POSITION, 1)), (POS_RIGHT, 1))
        # Pokémon Stadium has no top platform: the selector skips it either way.
        self.stage(*LEGAL[4])
        self.falco(position=POS_RIGHT_PLAT)
        self.run_frames(1)
        self.assertEqual(values(), ('Right Plat', 'Top Plat (N/A)', 'Left Plat'))
        self.m.call('TestPSSetRow', ROW_POSITION, 1)
        self.assertEqual(self.m.call('TestPSPreference', POSITION), POS_LEFT_PLAT)
        self.m.call('TestPSSetRow', ROW_POSITION, 1)
        self.assertEqual(self.m.call('TestPSPreference', POSITION), POS_RIGHT_PLAT)

    def test_a_on_falco_position_puts_only_falco_back(self):
        lines = self.stage(*LEGAL[1])
        for position in (POS_RIGHT, POS_RIGHT_PLAT):
            with self.subTest(position=position):
                self.falco(position=position, movement=APPROACHING, rng=(5,))
                self.run_frames(1)
                start, mine = self.spot(), self.you()
                self.run_frames(400)
                self.assertNotAlmostEqual(self.spot()[0], start[0], places=0)  # He's moved.
                self.m.call('TestPSPlacePlayer', 10000, 1)  # You walk to the middle.
                self.assertEqual(self.m.call('TestPSRowInput', ROW_POSITION, BUTTON_A), 1)
                self.assertAlmostEqual(self.spot()[0], start[0], places=2)
                self.assertAlmostEqual(self.spot()[1], start[1], places=2)
                self.assertEqual(self.you(), (10, 0))  # You stay put.
                self.assertEqual(self.falco_info(10), -1)  # Facing you.
                self.assertEqual(self.m.call('TestPSRowInput', ROW_LOCATION, BUTTON_A), 0)  # Only that row.
        # A new spot moves you both to the new start.
        self.m.call('TestPSSetRow', ROW_POSITION, 2)  # Left Plat.
        self.assertLess(self.spot()[0], 0)
        self.assertGreater(self.you()[0], 0)
        self.assertEqual(self.m.call('TestPSPreference', POSITION), POS_LEFT_PLAT)


class CPULinesTests(StageCase):
    """CPU Hop Peak Lines (T11): the CPU's Hop Peak Lines, its short hop's and full hop's
    alone (Falco's lasers, Samus's super missiles), and its lowest shot's dash-dotted line,
    over each floor in the row's one color."""
    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        import sys
        sys.path.insert(0, str(ROOT / 'scripts'))
        import laser_heights
        import samus_missile
        import test_targets
        from peak_dashes import HOPS, dash_dots, dashes
        cls.tt, cls.hops, cls.dashes, cls.dash_dots = test_targets, HOPS, staticmethod(dashes), staticmethod(dash_dots)
        with open(ROOT / 'melee.iso', 'rb') as iso:
            falco = laser_heights.Fighter(iso, 'Falco')
            samus = samus_missile.missile(iso)
        a, c = falco.attr, falco.constants()
        # Each CPU's jump attributes from the ISO, its hop lines above the floor, and its lowest
        # shot's: Falco's aerial laser less his laser loop's ECB bottom (Target Practice's
        # Lowest Laser Lines), Samus's cannon less her ECB's bottom the frame before it spawns.
        cls.cpus = {KIND_FALCO: (a, [laser_heights.peak_laser(a, c, a[v])[0] for v in ('hop_v', 'jump_v')],
                                 max(c['air'] - c['ecb_bottom'], 0)),
                    KIND_SAMUS: (samus['attr'], [samus['short'], samus['full']], samus['lowest'])}

    def setUp(self):
        super().setUp()
        from unicorn import UC_HOOK_MEM_WRITE
        self.m.cpu.mem_map(0xCC008000, 0x1000)
        self.fifo = []
        self.m.cpu.hook_add(UC_HOOK_MEM_WRITE, lambda cpu, access, address, size, value, user:
                            self.fifo.append((size, value & 0xFFFFFFFF)), begin=0xCC008000, end=0xCC008003)

    def lines(self, key): return self.row_signed(self.m.call('TestPSLines', key))
    @staticmethod
    def row_signed(value): return value - (1 << 32) if value >= 1 << 31 else value

    def start(self, kind=KIND_FALCO, color=0, stage=LEGAL[1]):
        """A match on Battlefield (or `stage`) with this CPU, its attributes from the ISO, and
        the row's saved value."""
        lines = self.stage(*stage)
        self.m.call('TestPSSetPreference', CPU_LINES, color)
        self.match(samus=kind == KIND_SAMUS)
        a = self.cpus[kind][0]
        self.m.call('TestPSCPUJumps', kind, *[round(a[k] * 10000) for k in
                                              ('hop_v', 'jump_v', 'air_jump_mult', 'gravity', 'terminal')])
        return lines

    def draw(self, pass_=0):
        """The batches the lines' GX link starts on a pass, (shape, count, width, no depth), and
        its vertices, each (x, y, z, color)."""
        self.fifo.clear()
        count = self.m.call('TestPSDrawLines', pass_)
        batches = [tuple(self.row_signed(self.m.call('TestPSDrawInfo', i, k)) for k in range(4)) for i in range(count)]
        vertices = []
        for at in range(0, len(self.fifo), 7):
            sizes, values = zip(*self.fifo[at:at + 7])
            self.assertEqual(sizes, (4, 4, 4, 1, 1, 1, 1))
            vertices.append((*struct.unpack('>3f', struct.pack('>3I', *values[:3])), tuple(values[3:])))
        return batches, vertices

    def peak_floors(self, lines):
        """PeakFloors' floors on these native lines: the main floor from blast zone to blast
        zone (dark), and each platform FindPlatform finds over it, a side one from the blast
        zone to the middle (base), the top one across (light)."""
        left, right = -224, 224
        ground = max(ay + (by - ay) * (0 - ax) / (bx - ax) for ax, ay, bx, by, plat in lines
                     if not plat and ax <= 0 <= bx)
        out = [(left, right, ground, self.tt.DARK)]
        for side in (-1, 0, 1):
            found = [(ax, ay, bx, by) for ax, ay, bx, by, plat in lines if plat and bx - ax >= 10 and
                     ((ax + bx) / 2 < -10 if side < 0 else (ax + bx) / 2 > 10 if side > 0 else ax <= 0 <= bx)]
            if not found:
                continue
            ax, ay, bx, by = (min(found, key=lambda l: abs(l[0] + l[2])) if side else
                              max(found, key=lambda l: (l[1] + l[3]) / 2))
            y = (ay + by) / 2
            if y >= ground + 1:
                out.append((0 if side > 0 else left, 0 if side < 0 else right, y,
                            self.tt.BASE if side else self.tt.LIGHT))
        return out

    def test_the_row_is_off_by_default_and_lists_off_then_the_line_colors(self):
        self.start()
        self.assertEqual((self.lines(7), self.m.call('TestPSPrefRow', CPU_LINES)), (ROW_CPU_LINES, ROW_CPU_LINES))
        self.assertEqual(self.text(self.row(ROW_CPU_LINES, 2)), 'CPU Hop Peak Lines')
        self.assertEqual((self.row(ROW_CPU_LINES, 1), self.row(ROW_CPU_LINES, 4)), (0, 16))
        values = [self.text(self.m.call('TestPSRowValue', ROW_CPU_LINES, i)) for i in range(16)]
        self.assertEqual(values, ['Off'] + self.tt.LINE_NAMES[:15])
        self.assertEqual(self.draw(), ([], []))  # Off draws nothing.
        # A saved color loads with the match, and a change saves it and draws at once.
        self.start(color=5)
        self.assertEqual(self.row(ROW_CPU_LINES, 1), 5)
        self.m.call('TestPSChoice', CPU_LINES, 9)
        self.assertEqual(self.m.call('TestPSPreference', CPU_LINES), 9)
        self.assertEqual(len(self.draw()[0]), 2)  # The hop lines, then the lowest shot's.
        self.m.call('TestPSChoice', CPU_LINES, 0)
        self.assertEqual((self.m.call('TestPSPreference', CPU_LINES), self.draw()), (0, ([], [])))

    def test_the_lines_draw_behind_the_fighters_on_pass_0(self):
        before = self.lines(2)
        self.start(color=3)
        self.assertEqual(self.lines(2), before + 2)  # One gobj a match, and Powershield Bubble's,
        self.assertEqual((self.lines(0), self.lines(1), self.lines(3)), (MATCHGX_4, 255, 1))  # on link 4.
        for pass_ in (1, 2):
            self.assertEqual(self.draw(pass_), ([], []))
        self.m.call('TestPSPause', 1)  # Paused too.
        self.assertEqual(len(self.draw()[0]), 2)

    def test_falcos_and_samuss_lines_are_their_shots_over_each_floor_in_the_rows_color(self):
        # By hand: Falco's lowest laser is 9.3201 - 5.2207 = 4.0994 up, and Samus's lowest
        # missile her cannon's 9.9186 less her ECB's bottom on the super missile's frame 14,
        # 3.2036, so 6.715 up.
        self.assertAlmostEqual(self.cpus[KIND_FALCO][2], 4.0994, delta=.0002)
        self.assertAlmostEqual(self.cpus[KIND_SAMUS][2], 6.715, delta=.0002)
        for kind, color in ((KIND_FALCO, 3), (KIND_SAMUS, 8)):
            with self.subTest(kind=kind):
                lines = self.start(kind, color + 1)
                batches, vertices = self.draw()
                self.assertEqual(self.lines(4), kind)
                hops = [self.lines(5) / 10000, self.lines(6) / 10000]
                for got, want in zip(hops, self.cpus[kind][1]):
                    self.assertAlmostEqual(got, want, delta=.001)
                want, low = [], []
                floors = self.peak_floors(lines)
                self.assertEqual(len(floors), 4)  # Battlefield: the floor and three platforms.
                lowest = self.cpus[kind][2]
                for left, right, y, shade in floors:
                    rgba = self.tt.line_color(color, shade)
                    for hop, pattern in zip(hops, self.hops):
                        for s, e in self.dashes(left, right, pattern):
                            want += [(s, y + hop, rgba), (e, y + hop, rgba)]
                    for s, e in self.dash_dots(left, right):
                        low += [(s, y + lowest, rgba), (e, y + lowest, rgba)]
                # The hops in one batch, then the lowest shot's line in another, each 2 pixels
                # with no depth test.
                self.assertEqual(batches, [(GX_LINES, len(want), 12, 1), (GX_LINES, len(low), 12, 1)])
                want += low
                self.assertEqual(len(vertices), len(want))
                for (x, y, z, rgba), (wx, wy, wrgba) in zip(vertices, want):
                    self.assertAlmostEqual(x, wx, delta=.002)
                    self.assertAlmostEqual(y, wy, delta=.002)
                    self.assertEqual((z, rgba), (0, wrgba))

    def test_final_destination_has_only_the_main_floors_lines(self):
        self.start(KIND_SAMUS, 2, stage=LEGAL[0])
        batches, vertices = self.draw()
        want = sum(2 * len(self.dashes(-224, 224, pattern)) for pattern in self.hops)
        self.assertEqual(batches, [(GX_LINES, want, 12, 1), (GX_LINES, 2 * len(self.dash_dots(-224, 224)), 12, 1)])
        self.assertEqual({v[3] for v in vertices}, {self.tt.line_color(1, self.tt.DARK)})

    def test_the_row_names_the_cpus_shot(self):
        self.start(KIND_FALCO)
        self.assertEqual(self.text(self.row(ROW_CPU_LINES, 6)), "Off, or a color for lines where Falco's laser flies")
        self.assertEqual(self.text(self.row(ROW_CPU_LINES, 7)), "from his hop peaks and his lowest laser, over each")
        self.start(KIND_SAMUS)
        self.assertEqual(self.text(self.row(ROW_CPU_LINES, 6)), "Off, or a color for lines where Samus's missile flies")
        self.assertEqual(self.text(self.row(ROW_CPU_LINES, 7)), "from her hop peaks and her lowest missile, over each")


class BubbleTests(unittest.TestCase):
    """Powershield Bubble (T11): a dotted circle around your powershield's reflector, where it
    would be if you pressed now and then the live one on its two frames, over you and your
    shield."""
    @classmethod
    def setUpClass(cls):
        build()
        import test_targets
        cls.tt, cls.common = test_targets, plco_common()

    def setUp(self):
        from unicorn import UC_HOOK_MEM_WRITE
        self.m = fixtures.Machine()
        load_probe(self.m)
        self.m.cpu.mem_write(self.m.call('TestPSInfo', 18), self.common)
        self.m.cpu.mem_map(0xCC008000, 0x1000)
        self.fifo = []
        self.m.cpu.hook_add(UC_HOOK_MEM_WRITE, lambda cpu, access, address, size, value, user:
                            self.fifo.append((size, value & 0xFFFFFFFF)), begin=0xCC008000, end=0xCC008003)
        self.GUARDON, self.GUARDREFLECT, self.WAIT, self.YOSHI = (self.bubble(k) for k in (5, 6, 7, 8))

    @staticmethod
    def signed(value): return value - (1 << 32) if value >= 1 << 31 else value
    def bubble(self, key): return self.signed(self.m.call('TestPSBubble', key))
    def row(self, row, key): return self.signed(self.m.call('TestPSRow', row, key))
    def text(self, address): return bytes(self.m.cpu.mem_read(address, 96)).split(b'\0', 1)[0].decode()

    def joint(self, which, scale, turn, x, y, z):
        """A joint's world matrix: scale, turned `turn` quarter turns about z, at (x, y, z)."""
        self.m.call('TestPSBubbleJoint', which, round(scale * 1000), turn,
                    *(round(v * 1000) & 0xFFFFFFFF for v in (x, y, z)))

    def you(self, state=None, air=0, health=60, size=13.5, reflector=0, offset=(0, 0, 0), mult=0):
        self.m.call('TestPSBubbleYou', self.WAIT if state is None else state, air, round(health * 100),
                    round(size * 1000))
        self.m.call('TestPSBubbleReflector', reflector, *(round(v * 1000) & 0xFFFFFFFF for v in offset),
                    round(mult * 1000))

    def model(self, color=4):
        """Your model: the body at (10, 8, .5), 1.2 times the size and turned a quarter turn (so
        its scale is its matrix's column, not its corner), and the shield bone under it, down at
        the feet at 0.6 (where the shield's start zeroes it from)."""
        self.m.call('TestPSBubbleModel', 1)
        self.joint(0, 1.2, 1, 10, 8, .5)
        self.joint(1, .6, 0, 10, .2, 0)
        self.m.call('TestPSChoice', BUBBLE, color)

    def draw(self, pass_=2):
        """The batches the bubble's GX link starts on a pass, (shape, count, width, no depth),
        and its vertices, each (x, y, z, color)."""
        self.fifo.clear()
        count = self.m.call('TestPSDrawBubble', pass_)
        batches = [tuple(self.signed(self.m.call('TestPSDrawInfo', i, k)) for k in range(4)) for i in range(count)]
        vertices = []
        for at in range(0, len(self.fifo), 7):
            sizes, values = zip(*self.fifo[at:at + 7])
            self.assertEqual(sizes, (4, 4, 4, 1, 1, 1, 1))
            vertices.append((*struct.unpack('>3f', struct.pack('>3I', *values[:3])), tuple(values[3:])))
        return batches, vertices

    def assertCircle(self, center, radius, color):
        """One GX_LINES batch, 2 pixels wide with no depth test, of dots as Double Jump Height's
        are (0.5 long, one every 1.5 around, peak_dashes.h), each a chord of the circle, at
        least 8 of them."""
        import math
        batches, vertices = self.draw()
        dots = max(8, min(96, int(2 * math.pi * radius / 1.5 + .5)))
        step = 2 * math.pi / dots
        arc = min(.5 / radius, step / 2)
        self.assertEqual(batches, [(GX_LINES, 2 * dots, 12, 1)])
        want = [a + d for a in (i * step for i in range(dots)) for d in (0, arc)]
        rgba = self.tt.line_color(color - 1, self.tt.BASE)
        self.assertEqual(len(vertices), len(want))
        for (x, y, z, got), a in zip(vertices, want):
            self.assertAlmostEqual(x, center[0] + radius * math.cos(a), delta=.002)
            self.assertAlmostEqual(y, center[1] + radius * math.sin(a), delta=.002)
            self.assertAlmostEqual(z, center[2], delta=.002)
            self.assertEqual(got, rgba)

    def test_the_row_is_off_by_default_saves_and_lists_off_then_the_line_colors(self):
        self.assertEqual((self.bubble(3), self.bubble(4), self.m.call('TestPSPrefRow', BUBBLE)),
                         (ROW_BUBBLE, BUBBLE, ROW_BUBBLE))
        self.assertEqual(self.text(self.row(ROW_BUBBLE, 2)), 'Powershield Bubble')
        self.assertEqual(self.text(self.row(ROW_HELP, 2)), 'Help')  # Under CPU Hop Peak Lines, over Help.
        self.assertEqual((self.row(ROW_BUBBLE, 1), self.row(ROW_BUBBLE, 4)), (0, 16))
        values = [self.text(self.m.call('TestPSRowValue', ROW_BUBBLE, i)) for i in range(16)]
        self.assertEqual(values, ['Off'] + self.tt.LINE_NAMES[:15])
        desc = [self.text(self.row(ROW_BUBBLE, k)) for k in (6, 7, 8)]
        self.assertTrue(all(len(line) <= 60 for line in desc), desc)
        self.assertIn('shrinking as your', desc[1])
        self.m.call('TestPSBubbleModel', 1)
        self.joint(0, 1, 0, 0, 0, 0)
        self.you()
        self.assertEqual(self.draw(), ([], []))  # Off draws nothing.
        # A saved color loads with the match, and a change saves it and draws at once.
        self.m.call('TestPSSetPreference', BUBBLE, 6)
        self.m.call('TestPSReenter')
        self.assertEqual(self.row(ROW_BUBBLE, 1), 6)
        self.m.call('TestPSChoice', BUBBLE, 9)
        self.assertEqual(self.m.call('TestPSPreference', BUBBLE), 9)
        self.assertEqual(len(self.draw()[0]), 1)
        self.m.call('TestPSChoice', BUBBLE, 0)
        self.assertEqual((self.m.call('TestPSPreference', BUBBLE), self.draw()), (0, ([], [])))

    def test_it_draws_over_the_fighters_and_shield_on_the_effects_link_pass_2(self):
        # The match camera draws the effects link (7) after the fighters (5), and the shield is
        # an effect at priority 1, so pass 2 at 255 lands over both.
        self.assertEqual((self.bubble(0), self.bubble(1), self.bubble(2)), (self.bubble(9), 255, 1))
        self.assertEqual(self.bubble(9), 7)
        self.model()
        self.you()
        for pass_ in (0, 1):
            self.assertEqual(self.draw(pass_), ([], []))
        self.assertEqual(len(self.draw()[0]), 1)
        self.m.call('TestPSPause', 1)  # Paused too.
        self.assertEqual(len(self.draw()[0]), 1)
        self.m.call('TestPSReenter')
        self.assertEqual(self.bubble(2), 2)  # One link a match.

    def test_plcos_shield_constants(self):
        # The reflector is 3/4 of the shield (0x2A8); the shield's scale is
        # (1 - 0.15) * health / 60 * (light * (0.5 - 1) + 1) + 0.15, and a powershield's
        # held L or R is a full press (light 1), so 0.575 at full health.
        x260, x264, x2a8, x2d4, x2d8 = (struct.unpack_from('>f', self.common, o)[0]
                                        for o in (0x260, 0x264, 0x2A8, 0x2D4, 0x2D8))
        self.assertEqual((x260, x2d4, x2d8, x2a8), (60, 1, .5, .75))
        self.assertAlmostEqual(x264, .15, places=6)

    def test_the_prediction_circles_the_shield_bones_parent_at_a_hard_shields_size(self):
        self.model(color=4)
        for health, shield in ((60, .575), (30, .3625), (12, .235), (0, .15)):
            with self.subTest(health=health):
                self.you(health=health)
                self.assertCircle((10, 8, .5), .75 * 1.2 * 13.5 * shield, 4)
        # A half-health shield's reflector is 63% of a full one's.
        self.assertAlmostEqual(.3625 / .575, .63, delta=.005)

    def test_yoshis_shield_keeps_its_size(self):
        self.model(color=2)
        self.m.call('TestPSKind', self.YOSHI)
        self.you(health=20)
        self.assertCircle((10, 8, .5), .75 * 1.2 * 13.5, 2)

    def test_on_the_reflect_frames_it_is_the_live_reflector(self):
        # The shield bone turned half a turn, 8 times the size, at (3, 4, -1): the reflector's
        # offset (0.25, 0.5, 0) puts it at (1, 0, -1), its size 0.75 makes it 6 across. The air
        # doesn't hide it, and neither does the state.
        self.model(color=11)
        self.joint(1, 8, 2, 3, 4, -1)
        self.you(state=self.GUARDREFLECT, air=1, reflector=1, offset=(.25, .5, 0), mult=.75)
        self.assertCircle((1, 0, -1), 6, 11)

    def test_hidden_in_the_air_in_shield_out_of_the_match_and_for_another_reflector(self):
        self.model()
        self.you()
        self.assertEqual(len(self.draw()[0]), 1)
        self.you(air=1)  # L or R in the air is an airdodge.
        self.assertEqual(self.draw(), ([], []))
        for state in range(self.GUARDON, self.GUARDREFLECT + 1):  # Shielding: no fresh press.
            self.you(state=state)
            self.assertEqual(self.draw(), ([], []), state)
        for state in (0, 13):  # DeadDown, RebirthWait.
            self.you(state=state)
            self.assertEqual(self.draw(), ([], []), state)
        self.you(state=361, reflector=2, mult=.75)  # A shine.
        self.assertEqual(self.draw(), ([], []))
        self.you()
        self.m.call('TestPSBubbleModel', 0)  # No model.
        self.assertEqual(self.draw(), ([], []))


class VulnerabilityTests(StageCase):
    """CPU Vulnerability (T11): the CPU's own shots coming back at it hit it with their
    reaction. Falco waits the row's frames once he can act, then shines and jumps out of
    the shine's loop on its first frame: on the ground into his next hop, in the air with
    a double jump into a laser and a fastfall. Samus waits those frames, then hops as soon
    as she can. Against the probe's frame models of both (TestPSHit is the reflected
    shot's hit)."""
    B, X, Y, DOWN = 0x200, 0x400, 0x800, 0x81 << 16
    SHINE, SHINE_LOOP, AIR_SHINE, AIR_SHINE_LOOP = 360, 361, 365, 366
    LASER_START = 344

    def vuln(self, key): return self.sim_signed(self.m.call('TestPSVuln', key))
    @staticmethod
    def sim_signed(value): return value - (1 << 32) if value >= 1 << 31 else value
    def falco_info(self, key): return self.sim_signed(self.m.call('TestPSFalco', key))
    def falco_clean(self):
        # No wrong move (nothing pressed in hitstun, no turn or drop in the shine), no shot
        # cut off by a landing, no running off a floor.
        self.assertEqual((self.falco_info(2), self.falco_info(3), self.falco_info(4)), (0, 0, 0))

    def start(self, vuln, samus=False, laser=SH, stage=LEGAL[0]):
        """A match with CPU Vulnerability saved as `vuln`, one frame in: the CPU on the
        ground in Wait, its first hop pressed."""
        self.stage(*stage)
        for index, value in ((CPU_VULN, vuln), (LASER, laser), (POSITION, POS_RIGHT), (MOVEMENT, IN_PLACE)):
            self.m.call('TestPSSetPreference', index, value)
        self.match(samus=samus, height=2)
        self.m.call('TestPSRun', 1)

    def steps(self, count):
        """Each think's CPU state and inputs, one frame at a time."""
        out = []
        for _ in range(count):
            self.m.call('TestPSRun', 1)
            out.append((self.sim(13), self.m.call('TestPSSim', 14)))
        return out

    def test_the_row_is_off_by_default_and_saved_and_names_each_cpus_recovery(self):
        self.start(0)
        self.assertEqual((self.vuln(10), self.m.call('TestPSPrefRow', CPU_VULN)), (ROW_VULN, ROW_VULN))
        self.assertEqual(self.text(self.row(ROW_VULN, 2)), 'CPU Vulnerability')
        self.assertEqual((self.row(ROW_VULN, 0), self.row(ROW_VULN, 1), self.row(ROW_VULN, 4)), (0, 0, 4))
        self.assertEqual([self.text(self.m.call('TestPSRowValue', ROW_VULN, i)) for i in range(4)],
                         ['Off', 'On 0f', 'On 4f', 'On 8f'])
        self.assertEqual(self.text(self.row(ROW_VULN, 6)), 'Your reflected lasers stun Falco. Once he can act,')
        self.assertEqual(self.text(self.row(ROW_VULN, 7)), 'he waits this many frames, then shines and jumps')
        self.assertEqual(self.text(self.row(ROW_VULN, 8)), 'out of it into a laser as soon as he can.')
        for value in (3, 1, 0):
            self.m.call('TestPSChoice', CPU_VULN, value)
            self.assertEqual(self.m.call('TestPSPreference', CPU_VULN), value)
        self.start(2, samus=True)
        self.assertEqual((self.row(ROW_VULN, 0), self.row(ROW_VULN, 1)), (0, 2))  # Loaded, and Samus has it too.
        self.assertEqual(self.text(self.row(ROW_VULN, 6)), 'Your reflected missiles hit Samus and knock her')
        self.assertEqual(self.text(self.row(ROW_VULN, 7)), 'back. Once she can act, she waits this many frames,')

    def test_only_its_own_shots_coming_back_let_a_hit_react(self):
        self.start(1)
        run = lambda: self.m.call('TestPSRun', 1)
        run()
        self.assertEqual(self.vuln(0), 1)  # No shot: no reaction, as always.
        self.m.call('TestPSShot', 0, 1, 0, 1)  # Its laser, on the way to you,
        run()
        self.assertEqual((self.vuln(0), self.vuln(2)), (1, 1))
        self.m.call('TestPSShot', 0, 1, 0, 0)  # reflected: now yours.
        run()
        self.assertEqual(self.vuln(0), 0)
        run()
        self.assertEqual(self.vuln(0), 0)  # Still coming back,
        self.m.call('TestPSShot', 0, 0, 0, 0)
        run()
        self.assertEqual((self.vuln(0), self.vuln(2)), (1, 0))  # until it's gone.
        # Your own laser (a Falco ditto) never was its own, nor is an item that isn't a shot.
        self.m.call('TestPSShot', 1, 1, 0, 0)
        self.m.call('TestPSShot', 2, 1, 2, 1)
        run()
        self.m.call('TestPSShot', 2, 1, 2, 0)
        run()
        self.assertEqual(self.vuln(0), 1)
        # Samus's missile counts, a missile at a time.
        self.m.call('TestPSShot', 3, 1, 1, 1)
        run()
        self.assertEqual(self.vuln(0), 1)
        self.m.call('TestPSShot', 3, 1, 1, 0)
        run()
        self.assertEqual(self.vuln(0), 0)
        # Off: never, as before.
        self.m.call('TestPSChoice', CPU_VULN, 0)
        run()
        self.assertEqual(self.vuln(0), 1)
        for slot in range(4):
            self.m.call('TestPSShot', slot, 0, 0, 0)

    def test_the_cpu_stays_at_0_percent_while_its_on(self):
        self.start(1)
        self.m.call('TestPSPercent', 125)
        self.m.call('TestPSRun', 1)
        self.assertEqual((self.vuln(5), self.vuln(3), self.vuln(4)), (0, 0, 1))  # 0%, on the HUD too,
        self.m.call('TestPSRun', 2)
        self.assertEqual(self.vuln(4), 1)  # set only when it isn't 0.
        self.m.call('TestPSChoice', CPU_VULN, 0)
        self.m.call('TestPSPercent', 125)
        self.m.call('TestPSRun', 2)
        self.assertEqual((self.vuln(5), self.vuln(4)), (125, 1))  # Off leaves it alone.

    def falco_recovery(self, vuln, delay, stun=9):
        """Falco hit on the ground: nothing pressed through the hitstun and then the delay's
        frames, down-B, the shine held through its Start, and the jump on its loop's first
        frame, into the next short hop laser."""
        self.start(vuln)
        shots = self.falco_info(0)
        self.m.call('TestPSHit', stun, -1000, 0, 0)
        steps = self.steps(stun + delay + 3 + 2)
        damage, kneebend, wait = self.vuln(12), self.vuln(14), self.vuln(16)
        press = stun - 1 + delay  # The first actionable frame, plus the delay.
        for i in range(stun - 1):
            self.assertEqual(steps[i], (damage, 0), i)
        for i in range(stun - 1, press):
            self.assertIn(steps[i], ((damage, 0), (wait, 0)), i)
        self.assertEqual(steps[press][1], self.B | self.DOWN)
        jump = press + 3  # The shine's 4th frame is the loop's first.
        for i in range(press + 1, jump):
            self.assertEqual(steps[i], (self.SHINE, self.B), i)
        self.assertEqual(steps[jump], (self.SHINE_LOOP, self.Y))
        self.assertEqual(steps[jump + 1][0], kneebend)
        self.assertEqual((self.vuln(6), self.vuln(7), self.vuln(8), self.vuln(1)), (1, 0, 1, 0))
        self.run_frames(40)
        self.assertGreater(self.falco_info(0), shots)  # Lasering again.
        self.falco_clean()

    def test_falco_waits_the_delay_once_he_can_act_then_shines_and_jumps_out_at_once(self):
        for vuln, delay in ((1, 0), (2, 4), (3, 8)):
            with self.subTest(delay=delay):
                self.falco_recovery(vuln, delay)
        with self.subTest(stun=14):
            self.falco_recovery(1, 0, stun=14)

    def air_recovery(self, vuln, delay, facing=-1):
        """Falco hit up into the air, facing `facing` (you're on his left): each think's
        state, inputs, vertical speed (thousandths, as the think sees it) and fastfalls so
        far, the double jump's index, and his laser and hop counts before the hit."""
        self.start(vuln)
        shots, hops = self.falco_info(0), self.falco_info(6)
        self.m.call('TestPSHit', 9, 0, 500, 15000)
        self.m.call('TestPSFalcoFacing', facing)
        steps = []
        for _ in range(100):
            self.m.call('TestPSRun', 1)
            steps.append((self.sim(13), self.m.call('TestPSSim', 14), self.vuln(19), self.vuln(21)))
        press = 8 + delay
        for i in range(press):  # The hitstun, then the delay, in DamageAir2.
            self.assertEqual(steps[i][:2], (self.vuln(13), 0), i)
        self.assertEqual(steps[press][1], self.B | self.DOWN)
        for i in (press + 1, press + 2):
            self.assertEqual(steps[i][:2], (self.AIR_SHINE, self.B), i)
        # The double jump on the air loop's first frame, with B let go and the stick neutral.
        self.assertEqual(steps[press + 3][:2], (self.AIR_SHINE_LOOP, self.Y))
        return steps, press + 3, shots, hops

    def test_an_air_shine_double_jumps_out_into_a_laser_and_a_fastfall(self):
        for vuln, delay in ((1, 0), (2, 4), (3, 8)):
            with self.subTest(delay=delay):
                steps, jump, shots, hops = self.air_recovery(vuln, delay)
                self.assertEqual(self.vuln(20), 1)  # His double jump,
                self.assertEqual(steps[jump + 1][:2], (self.vuln(18), self.B))  # the laser at once,
                self.assertEqual(steps[jump + 2][0], self.LASER_START)
                # nothing more pressed while he rises, then the stick down from his first falling
                # think, which fastfalls him.
                falling = next(i for i in range(jump + 2, len(steps)) if steps[i][2] < 0)
                for i in range(jump + 2, falling):
                    self.assertEqual(steps[i][1], 0, i)
                self.assertEqual(steps[falling][1], self.DOWN)
                self.assertEqual((steps[falling][3], steps[falling + 1][3]), (0, 1))
                # The shot, toward you, from the double jump's airtime.
                self.assertGreater(self.falco_info(0), shots)
                self.assertEqual([self.sim_signed(self.m.call('TestPSFalcoShot', shots, key)) for key in (2, 4)],
                                 [-1, hops + 1])
                self.assertEqual(self.vuln(1), 0)  # Down and back to his cycle,
                self.run_frames(40)
                self.assertGreater(self.falco_info(0), shots + 1)  # lasering again.
                self.assertEqual(self.vuln(6), 1)
                self.falco_clean()

    def test_facing_away_he_turns_to_laser_at_you(self):
        steps, jump, shots, _ = self.air_recovery(1, 0, facing=1)
        tilt = (-80 & 0xFF) << 8
        self.assertEqual(steps[jump + 1][:2], (self.vuln(18), tilt))  # The short hops' tilt,
        self.assertEqual(steps[jump + 2][:2], (self.vuln(18), self.B))  # then B,
        self.assertEqual(steps[jump + 3][0], self.LASER_START)
        self.run_frames(10)
        self.assertEqual(self.sim_signed(self.m.call('TestPSFalcoShot', shots, 2)), -1)  # turned toward you.
        self.falco_clean()

    def test_with_no_double_jump_an_air_shine_lands_into_the_ground_loop_and_jumps(self):
        for vuln, delay in ((1, 0), (2, 4)):
            with self.subTest(delay=delay):
                self.start(vuln)
                self.m.call('TestPSHit', 9, 0, 500, 15000)
                self.m.call('TestPSFalcoJumps', 2)
                steps = self.steps(90)
                press = 8 + delay
                self.assertEqual(steps[press][1], self.B | self.DOWN)
                landed = next(i for i, (state, _) in enumerate(steps) if state == self.SHINE_LOOP)
                self.assertGreater(landed, 20)  # A slow fall in the air shine,
                for i in range(press + 1, landed):
                    self.assertIn(steps[i][0], (self.AIR_SHINE, self.AIR_SHINE_LOOP), i)
                    self.assertEqual(steps[i][1], self.B, i)  # held, with no jump,
                self.assertEqual(steps[landed][1], self.Y)  # until the ground loop's first frame.
                self.assertEqual((self.vuln(6), self.vuln(7), self.vuln(8), self.vuln(20)), (1, 0, 1, 0))
                self.falco_clean()

    def test_a_hit_in_the_shine_starts_the_recovery_over(self):
        self.start(3)
        self.m.call('TestPSHit', 9, 0, 0, 0)
        self.steps(8 + 8 + 2)
        self.assertEqual(self.sim(13), self.SHINE)
        self.m.call('TestPSHit', 12, 0, 0, 0)
        steps = self.steps(11 + 8 + 3 + 2)
        self.assertEqual(steps[11 + 8][1], self.B | self.DOWN)
        self.assertEqual(steps[11 + 8 + 3], (self.SHINE_LOOP, self.Y))
        self.assertEqual((self.vuln(6), self.vuln(8)), (2, 1))
        self.falco_clean()

    def test_out_of_the_shine_a_combo_takes_its_full_hop(self):
        self.start(1, laser=HI_HI_LOW)
        self.m.call('TestPSHit', 9, 0, 0, 0)
        steps = self.steps(9 + 3 + 2)
        self.assertEqual(steps[11], (self.SHINE_LOOP, self.Y))
        self.assertEqual(self.falco_info(8), 1)  # The combo's planned hop,
        self.assertEqual(steps[12][0], self.vuln(14))
        self.assertTrue(steps[12][1] & self.Y)  # holding the jump through jumpsquat,
        hop = self.falco_info(6) + 1
        self.run_frames(80)
        shots = [self.falco_info(0) and self.sim_signed(self.m.call('TestPSFalcoShot', i, 4))
                 for i in range(self.falco_info(0))]
        self.assertEqual(shots.count(hop), 3)  # and all three of its lasers.
        self.falco_clean()

    def test_samus_waits_the_delay_after_her_hitstun_then_hops_at_once(self):
        for vuln, delay in ((1, 0), (2, 4), (3, 8)):
            with self.subTest(delay=delay):
                self.start(vuln, samus=True)
                self.m.call('TestPSHit', 19, 0, 0, 0)
                steps = self.steps(19 + delay + 1)
                hop = 19 + delay - 1
                for i in range(hop):  # Nothing pressed, in DamageN2 or, once its 24 frames end, Wait.
                    self.assertIn(steps[i], ((self.vuln(12), 0), (self.vuln(16), 0)), i)
                self.assertEqual(steps[hop][1], self.Y)  # Out of the Damage state, as soon as she may.
                self.assertEqual(self.vuln(1), 0)
                self.clean()

    def test_samus_fires_nothing_more_in_the_airtime_she_was_hit_in(self):
        self.start(2, samus=True)
        self.run_frames(14)
        before = len(self.missiles())
        self.assertEqual(self.vuln(11), 1)  # Rising in her short hop, her missile still to come.
        self.m.call('TestPSHit', 19, 0, 1500, 1)
        for _ in range(200):
            self.m.call('TestPSRun', 1)
            if self.vuln(11) == 0:
                break
        self.assertEqual(len(self.missiles()), before)  # None on the way down.
        self.run_frames(80)
        self.assertGreater(len(self.missiles()), before)  # Her pattern again once she's down.
        self.clean()


class NativePowershieldTests(unittest.TestCase):
    def setUp(self):
        self.m=NativeMachine();self.functions=self.m.load_services()
        self.m.call(self.functions[28],14,9,1)  # Enable the global Powershield OSD.
        self.item,self.hit,self.ft=0x805A0000,0x805B0000,0x805C0000
        self.obj=0x805D0000
        self.m.cpu.mem_write(self.ft,struct.pack('>I',self.obj))
        self.m.cpu.mem_write(self.obj+0x2c,struct.pack('>I',self.ft))
        self.m.cpu.mem_write(self.ft+0x10,struct.pack('>I',182))
        self.m.cpu.mem_write(self.ft+0x1A30,struct.pack('>I',60))
        self.m.cpu.mem_write(self.ft+0x2218,b'\x10')
        self.m.cpu.mem_write(self.hit+0xC,struct.pack('>f',3))
        self.m.cpu.mem_write(self.ft+0x2354,struct.pack('>f',1))
        # SDK double pointer to common data, matching the original global.
        self.m.cpu.mem_write(0x804DB6A0-0x514C,struct.pack('>I',0x805E1000))
        self.m.cpu.mem_write(0x805E1000,plco_common())
        self.m.cpu.mem_write(0x805E1000+0x2A4,struct.pack('>f',1))
        self.m.cpu.mem_write(self.ft+0x199C,struct.pack('>f',1))  # A hard shield.
        self.results=[]
        self.hook=self.m.cpu.hook_add(UC_HOOK_CODE,self.dependencies)
        self.m.install_hook(0x8007758C,0x806A0000)
    def dependencies(self,cpu,address,size,_):
        r=lambda n:cpu.reg_read(fixtures.gpr(n))
        if address==self.functions[21]:
            fmt=bytes(cpu.mem_read(r(6),100)).split(b'\0',1)[0].decode()
            self.results.append((r(3),r(4),r(5),fmt,r(7),r(8)))
            cpu.reg_write(fixtures.gpr(3),0)
        elif address!=0x8026FAC4:return
        cpu.reg_write(fixtures.reg.UC_PPC_REG_PC,cpu.reg_read(fixtures.reg.UC_PPC_REG_LR))
    def tearDown(self):self.m.cpu.hook_del(self.hook)
    def test_all_four_native_shield_spawns_use_the_renderer_owner_and_material_layout(self):
        m=self.m
        effect,obj,root=0x805E2000,0x805E3000,0x805E4000
        def write(address,value):m.cpu.mem_write(address,struct.pack('>I',value))
        write(effect+4,obj);write(effect+8,self.obj);write(obj+0x28,root)
        write(obj+0x2C,effect);write(root+0x10,root+0x100)
        tevs=[]
        for node in range(7):
            joint=root+0x100+node*0x100
            dobj,mobj,tobj,tev=0x805E6000+node*0x100,0x805E7000+node*0x100,0x805E8000+node*0x200,0x805EA000+node*0x100
            if node<6:write(joint+8,joint+0x100)
            write(joint+0x18,dobj);write(dobj+8,mobj);write(mobj+8,tobj)
            write(tobj+8,tobj+0x100)
            for texture in range(2):
                write(tobj+texture*0x100+0xA8,tev+texture*0x40)
                tevs.append(tev+texture*0x40)
        models=[]
        def allocate(cpu,address,size,_):
            if address!=0x8005C1B4:return
            models.append(cpu.reg_read(fixtures.gpr(3)))
            cpu.reg_write(fixtures.gpr(3),effect)
            cpu.reg_write(fixtures.reg.UC_PPC_REG_PC,cpu.reg_read(fixtures.reg.UC_PPC_REG_LR))
        hook=m.cpu.hook_add(UC_HOOK_CODE,allocate)
        try:
            for gfx,model in ((1047,11),(1048,12),(1049,13),(1050,14)):
                with self.subTest(gfx=gfx):
                    for tev in tevs:m.cpu.mem_write(tev,bytes(32))
                    write(effect+0x10,0)
                    m.call(0x8005FDDC,gfx,self.obj,root,0xFF5050)
                    self.assertEqual(models[-1],model)
                    self.assertEqual(struct.unpack('>I',m.cpu.mem_read(effect+0x10,4))[0],0x8005FAB8)
                    self.assertEqual(struct.unpack('>I',m.cpu.mem_read(effect+8,4))[0],self.obj)
                    colored=tevs[1:2] if gfx==1047 else tevs[::2] if gfx==1049 else tevs[:1]
                    for tev in colored:
                        self.assertEqual(bytes(m.cpu.mem_read(tev+0x10,3)),b'\xff\xff\xff')
                        self.assertEqual(bytes(m.cpu.mem_read(tev+0x14,3)),b'\xff\x50\x50')
        finally:m.cpu.hook_del(hook)
    def test_native_projectile_reflection_does_not_grant_physical_shield_drop_cancels(self):
        m=self.m
        m.call(0x80077464,self.item,self.hit,self.ft)
        self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.ft+0x235C,4))[0],0)
        # Intercept only the input checks called by the real GuardOff IASA.
        # With no inputs accepted, reflection gets just the ordinary checks.
        checks=set()
        for address in range(0x80092CFC,0x80092E10,4):
            word=struct.unpack('>I',m.cpu.mem_read(address,4))[0]
            if word & 0xFC000003 == 0x48000001:
                offset=word & 0x03FFFFFC
                if offset & 0x02000000: offset-=0x04000000
                checks.add(address+offset)
        calls=[]
        def input_check(cpu,address,size,_):
            if address not in checks:return
            calls.append(address)
            cpu.reg_write(fixtures.gpr(3),0)
            cpu.reg_write(fixtures.reg.UC_PPC_REG_PC,cpu.reg_read(fixtures.reg.UC_PPC_REG_LR))
        hook=m.cpu.hook_add(UC_HOOK_CODE,input_check)
        try:
            m.call(0x80092CFC,self.obj)
            self.assertEqual(calls,[0x8009980C,0x800CB024])
            # The physical powershield collision path calls this grant routine.
            m.cpu.mem_write(0x805E1000+0x2B8,struct.pack('>I',3))
            m.call(0x80094138,self.ft)
            self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.ft+0x235C,4))[0],3)
            calls.clear();m.call(0x80092CFC,self.obj)
            self.assertGreater(len(calls),2)
            self.assertEqual(calls[-2:],[0x8009980C,0x800CB024])
        finally:m.cpu.hook_del(hook)
    def test_real_reflection_acceptance_reports_success_and_overdamage_and_shine_do_not(self):
        m=self.m
        # Actual native function chooses its accepted reflection block.
        m.call(0x80077464,self.item,self.hit,self.ft)
        self.assertEqual(len(self.results),1)
        self.assertEqual(self.results[-1][2:5],(1,'Powershield\nSuccess: %df',1))
        self.assertEqual(struct.unpack('>I',m.cpu.mem_read(self.item+0xC64,4))[0],self.obj)
        self.results.clear()
        m.cpu.mem_write(self.hit+0xC,struct.pack('>f',61))
        m.call(0x80077464,self.item,self.hit,self.ft)
        self.assertEqual(self.results,[])
        m.cpu.mem_write(self.hit+0xC,struct.pack('>f',3))
        m.cpu.mem_write(self.ft+0x10,struct.pack('>I',360))
        m.call(0x80077464,self.item,self.hit,self.ft)
        self.assertEqual(self.results,[])
    def test_both_native_reflect_frames_are_successes_and_geometry_failure_has_honest_label(self):
        m=self.m
        for left,frame in [(1,1),(0,2)]:
            m.cpu.mem_write(self.ft+0x2354,struct.pack('>f',left))
            m.call(0x80077464,self.item,self.hit,self.ft)
            self.assertEqual(self.results[-1][4],frame)
        m.call(self.functions[49],self.ft,6,self.item)
        self.assertEqual(self.results[-1][3], 'Missed Powershield\n%s\nShield frame: %df')
        reason=bytes(m.cpu.mem_read(self.results[-1][4],80)).split(b'\0',1)[0].decode()
        self.assertEqual(reason,'Reflect active / shield hit')
        self.assertNotIn('Early',reason)
        m.cpu.mem_write(self.ft+0x10,struct.pack('>I',178))
        m.cpu.mem_write(self.ft+0x2218,b'\0')
        m.call(self.functions[49],self.ft,6,self.item)
        self.assertEqual(self.results[-1][3],'Missed Powershield\nNo hard press')

    def test_relocated_event_receives_all_three_real_collision_hooks_and_native_iasa_timing(self):
        m=self.m
        event_functions=load_event_dat(m)
        event,menu,menu_data,event_data=0x805D0800,0x805D1000,0x805D2000,0x805D3000
        m.cpu.mem_write(event+0x2C,struct.pack('>I',event_data))
        m.cpu.mem_write(menu+0x2C,struct.pack('>I',menu_data))
        texts=[];updates=[];subtexts={};links=[]
        def string(address):return bytes(m.cpu.mem_read(address,96)).split(b'\0',1)[0].decode()
        def engine(cpu,address,size,_):
            r=lambda n:cpu.reg_read(fixtures.gpr(n))
            if address==0x80380358:cpu.reg_write(fixtures.gpr(3),0x805F8000)
            elif address==0x80034110:cpu.reg_write(fixtures.gpr(3),self.obj)
            elif address==0x803A611C:cpu.reg_write(fixtures.gpr(3),7)
            elif address==0x803901F0:cpu.reg_write(fixtures.gpr(3),0x805F9000)  # GObj_Create: CPU Hop Peak Lines'.
            elif address==0x8039069C:links.append((r(3),r(5),r(6)))  # GObj_AddGXLink.
            elif address==0x803A6754:
                text=0x80600000+len(texts)*0x1000;texts.append(text);subtexts[text]=0
                cpu.reg_write(fixtures.gpr(3),text)
            elif address==0x803A6B98:
                row=subtexts[r(3)];subtexts[r(3)]+=1;cpu.reg_write(fixtures.gpr(3),row)
            elif address==0x803A70A0:
                fmt=string(r(5))
                value=string(r(6)) if fmt=='%s' else (r(6),r(7)-(1<<32)*(r(7)>>31)) if fmt.count('%d')==2 else r(6)
                updates.append((r(3),r(4),fmt,value))
            elif address not in (0x803A74F0,0x803A7548):return
            cpu.reg_write(fixtures.reg.UC_PPC_REG_PC,cpu.reg_read(fixtures.reg.UC_PPC_REG_LR))
        hook=m.cpu.hook_add(UC_HOOK_CODE,engine)
        try:
            m.call(self.functions[20],0x805F8000)  # Real OnFileLoad binds EventVars.
            variables=struct.unpack('>I',m.cpu.mem_read(0x803D7054,4))[0]
            m.cpu.mem_write(variables+8,struct.pack('>II',event,menu))
            m.call(event_functions[0],event)
            self.assertEqual(len(texts),2)
            # The lines' gobj on GX link 4, then Powershield Bubble's on the effects link (7).
            self.assertEqual(links,[(0x805F9000,4,255),(0x805F9000,7,255)])
            m.cpu.mem_write(self.item+0x10,struct.pack('>I',55))  # Falco laser.
            m.call(0x80077464,self.item,self.hit,self.ft)
            m.call(event_functions[1])
            self.assertIn((texts[1],1,'Success: %df',1),updates)
            self.assertIn((texts[0],2,'%s','Powershield'),updates)
            m.cpu.mem_write(0x8046B6A0+0x254,struct.pack('>I',10))
            m.call(self.functions[49],self.ft,4,0)
            m.call(self.functions[49],self.ft,0,0)
            m.call(self.functions[49],self.ft,2,24)
            m.call(self.functions[49],self.ft,1,0)
            m.call(event_functions[1])
            # The real hook's damage (3) and the real hitlag routine: 4 frames
            # of hitlag and 3 of shieldstun put a regular shield's 1f at 7f.
            self.assertIn((texts[0],1,'%df (%df)',(1,-6)),updates)
            self.assertIn((texts[0],2,'%s','Powershield (s)'),updates)
            # Run each other actual hook and displaced instruction, with the
            # original live registers at its injection point.
            for address,allocation,registers,label in [
                (0x800776A0,0x806A2000,{3:self.item,4:self.hit,5:self.ft},'Shield hit'),
                (0x800780E0,0x806A4000,{26:self.item,28:self.ft},'Laser hit')]:
                m.install_hook(address,allocation)
                for register,value in registers.items():m.cpu.reg_write(fixtures.gpr(register),value)
                m.call(address,stop=address+4)
                m.call(event_functions[1])
                self.assertEqual([u[3] for u in updates if u[:3]==(texts[0],2,'%s')][-1],label)
            # A Fox laser is excluded even when it hits the same human.
            m.cpu.mem_write(self.item+0x10,struct.pack('>I',54))
            m.call(self.functions[49],self.ft,7,self.item)
            m.call(event_functions[1])
            self.assertEqual([u[3] for u in updates if u[:3]==(texts[0],2,'%s')][-1],'Laser hit')
        finally:m.cpu.hook_del(hook)


class TimingRenderTests(unittest.TestCase):
    def setUp(self):
        self.m=fixtures.Machine();self.m.init();self.m.call('TestCueInit')
    def tint(self, color):
        m=self.m
        obj=m.call('TestCueObject',0)
        address=0x80403F00;m.cpu.mem_write(address,struct.pack('>I',color))
        m.call('ActionCues_SetTimingOverlay',obj,address if color else 0)
    def materials(self, which=0):
        m=self.m
        address=m.call('TestShieldMaterials',which)
        return bytes(m.cpu.mem_read(address,7*2*32))
    def test_shield_tint_covers_every_piece_and_white_flash_and_preserves_alpha(self):
        m=self.m
        m.call('TestCueState',0,182,0,40,100)
        m.call('TestShieldInit',0,0,1)
        original=self.materials()
        for color in (YELLOW,GREEN):
            with self.subTest(color=color):
                self.tint(color)
                self.assertEqual(m.call('TestShieldWrapped',0),1)
                m.call('TestShieldDraw',0)
                for node in range(7):
                    for texture in range(2):
                        self.assertEqual(m.call('TestShieldColor',0,node,texture,0),(color&0xFFFFFF00)|(90+node))
                        self.assertEqual(m.call('TestShieldColor',0,node,texture,1),(color&0xFFFFFF00)|(40+texture))
                self.assertEqual(self.materials(),original)
        self.tint(0);m.call('TestShieldDraw',0)
        self.assertEqual(m.call('TestShieldColor',0,0,0,0),0xFFFFFF5A)
        self.assertEqual(m.call('TestShieldColor',0,0,0,1),0xFF505028)
    def test_shield_owner_filtering_new_effects_and_scene_cleanup(self):
        m=self.m
        m.call('TestCueState',0,182,0,40,100)
        m.call('TestCueState',2,179,0,40,100)
        m.call('TestShieldInit',0,0,1)
        m.call('TestShieldInit',1,2,1)  # Opponent shield stays native.
        m.call('TestShieldInit',2,0,0)  # Other effects on the human stay native.
        self.tint(GREEN)
        self.assertEqual([m.call('TestShieldWrapped',i) for i in range(3)],[1,0,0])
        m.call('TestShieldInit',3,0,1)  # Effect born after the timing update.
        m.call('TestCueTick',1)
        self.assertEqual(m.call('TestShieldWrapped',3),1)
        for i in range(4):m.call('TestShieldDraw',i)
        self.assertEqual(m.call('TestShieldColor',0,0,0,1),0x50FF5A28)
        self.assertEqual(m.call('TestShieldColor',1,0,0,1),0xFF505028)
        self.assertEqual(m.call('TestShieldColor',2,0,0,1),0xFF505028)
        m.call('ActionCues_SceneChange')
        self.assertEqual([m.call('TestShieldWrapped',i) for i in range(4)],[0,0,0,0])
    def test_shield_shared_material_restore_missing_parts_and_spawn_reset(self):
        m=self.m
        m.call('TestCueState',0,182,0,40,100)
        m.call('TestShieldInit',0,0,1);m.call('TestShieldSharedMaterial',0)
        original=self.materials();self.tint(GREEN);m.call('TestShieldDraw',0)
        self.assertEqual(self.materials(),original)
        m.call('TestShieldMissingMaterial',0);m.call('TestShieldDraw',0)
        self.assertEqual(self.materials(),original)
        m.call('TestCueSpawn',0,2,0);m.call('TestShieldDraw',0)
        self.assertEqual(m.call('TestShieldColor',0,0,0,1),0xFF505028)
        self.assertEqual(self.materials(),original)
        self.assertEqual(m.call('TestShieldDrawCount',0),3)
    def test_shield_tint_clears_on_restore_and_death(self):
        m=self.m
        m.call('TestCueState',0,182,0,40,100);m.call('TestShieldInit',0,0,1)
        self.tint(GREEN);m.call('ActionCues_Clear');m.call('TestShieldDraw',0)
        self.assertEqual(m.call('TestShieldColor',0,0,0,1),0xFF505028)
        self.tint(YELLOW);m.call('TestCueSpawn',0,0,1);m.call('TestShieldDraw',0)
        self.assertEqual(m.call('TestShieldColor',0,0,0,1),0xFF505028)
    def test_event_timing_wins_over_global_cues_and_restores_native_colors(self):
        m=fixtures.Machine();m.init();m.call('TestCueInit')
        m.call('Settings_Set',11,4,1)
        m.call('Settings_Set',11,7,1)
        obj=m.call('TestCueObject',0);ft=m.call('TestCueData',0)
        m.call('TestCueState',0,70,3,5,100);m.call('TestCueTick',1)
        original=bytes(m.cpu.mem_read(ft+0x408,0x180))
        color=0x80403F00;m.cpu.mem_write(color,struct.pack('>I',GREEN))
        m.call('ActionCues_SetTimingOverlay',obj,color)
        m.call('TestCueDraw',0)
        self.assertEqual(m.call('TestCueDrawColor',0),GREEN)
        self.assertEqual(bytes(m.cpu.mem_read(ft+0x408,0x180)),original)
        m.call('Settings_Set',11,0,1)  # Text suppression does not affect cues.
        m.call('TestCueDraw',0)
        self.assertEqual(m.call('TestCueDrawColor',0),GREEN)
        m.call('ActionCues_SetTimingOverlay',obj,0)
        m.call('TestCueDraw',0)
        self.assertEqual(m.call('TestCueDrawColor',0),YELLOW)
        self.assertEqual(bytes(m.cpu.mem_read(ft+0x408,0x180)),original)


if __name__=='__main__':unittest.main()
