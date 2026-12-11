"""All Events (Alphabetized): the fifth Event Select page, shown left of Minigames.

python tests/test_all_events.py -v

Runs the relocated shared DAT and the actual Event Select Screen gecko codes
that tests/run_settings_tests.sh builds, against build/Start.dol. The native
routines the page switch calls to draw are stubbed, and the stubs record what
they're asked to draw.
"""
import re
import struct
import unittest
from test_score_storage import NativeMachine, gpr
from unicorn import UC_HOOK_CODE
from unicorn import ppc_const as reg

ALL_EVENTS = 4  # TM_EVENT_PAGE_ALL
NAME = 'All Events (Alphabetized)'
PAGE, SELECTION = 2, 26  # TM_SETTING_EVENT_PAGE, TM_SETTING_EVENT_SELECTION
LEFT, RIGHT = 0x40, 0x80  # Inputs_GetPlayerRapidInputs' left and right
# PAD_SUBSTICK_*: the C-stick, in the raw buttons the menu repeats (the repeat's low word).
CSTICK_UP, CSTICK_DOWN, CSTICK_LEFT, CSTICK_RIGHT = 0x100000, 0x200000, 0x400000, 0x800000
ROW_HEIGHT = -1.32  # The cursor's Y per row, as the X and Y jumps set it.
ESS = 0x80600000  # The Event Select Screen's data, at -0x4A40(r13).
CURSOR, CURSOR_JOBJ = ESS + 0x100, ESS + 0x200  # Its row (byte) and scroll (word at 4); the cursor's JObj.
STUBS = {
    0x801A36C0: 'input',        # Inputs_GetPlayerRapidInputs
    0x803A70A0: 'page_name',    # Text_UpdateSubtextContents
    0x8024D15C: 'row',          # Draw one row: (row, event)
    0x8024D7E0: 'description',  # (data, event)
    0x8024D5B0: 'score',
    0x80011E24: 'find_jobj',    # Stores the cursor's JObj at r4
    0x803732E8: 'dirty',        # HSD_JObjSetMtxDirtySub
    0x80024030: 'sfx',          # SFX_MenuCommonSound
}
# Event name colors (T11): TM_SETTING_EVENT_COLOR, _COLOR_SLOT and _NAME_COLOR.
EVENT_COLOR, EVENT_COLOR_SLOT, EVENT_NAME_COLOR = 57, 58, 59
# Each event's color slot (Events_ColorSlot) is fixed, whatever happens to the
# pages: the categorized pages' order when the colors were added. A new event
# takes the next slot.
COLOR_SLOT_NAMES = [
    'Eggs-ercise', 'Slalom', 'Shined Blind', 'Reaction Test', 'Under Fire - Ledgestall Training',
    'Ledgegrab Speedrun', 'Grabs-ercise', 'Target Practice', 'Training Lab', 'L-Cancel Training',
    'Ledgedash Training', 'Wavedash Training', 'Techchase Training', 'Combo Training', 'Attack on Shield',
    'Reversal Training', 'SDI Training', 'Powershield Training', 'Ledgetech Training', 'Amsah-Tech Training',
    'Shield Drop Training', 'Waveshine SDI', 'Slide-Off Training', 'Grab Mash Training', 'Ledgechase Training',
    'Ledgetech Marth Counter', 'Edgeguard Training', 'Side-B Sweetspot', 'Up-B Sweetspot', 'Laser Land Training',
    'Escape Sheik Techchase', 'Escape DThrow Knee', 'Float Cancel Training', 'Low Laser Puff Practice',
    'Escape Samus Up-B', 'Escape ICs Grab (Beta)', 'Grab Punish Practice', 'Passing Practice CPU Partner', 'Passing Practice Co-op (Beta)',
    'Powershield Powershielded Laser',
]
COLOR_SLOTS = 64
# OSD_PaletteColor: a saved color's RGBA, 1 White to 15 Lavender.
PALETTE = (None, 0xFFFFFFFF, 0xFF4646FF, 0x8DFF6EFF, 0x4691FFFF, 0xFFF000FF, 0x00FFFFFF, 0xFF50FFFF,
           0xFF9628FF, 0xFF8CC8FF, 0xA064FFFF, 0x00B4A0FF, 0xC8FF32FF, 0xA0A0A0FF, 0x78C8FFFF, 0xC8A0FFFF)
# Default: the screen's own colors, by EventDesc's flag byte (0x14) and .dat (0x8).
EDITED, MUTED = 0x20, 0x10
GRAY, CYAN, MUTED_CYAN = 0xB4B4B4FF, 0x00FFFFFF, 0x00B4B4FF
COMBINED_PAD = 0x80479CF0  # Held at 0x0, the menu's repeat at 0x20, 64 bits each; raw buttons in the low words.
Z, DPAD_LEFT, DPAD_RIGHT = 0x10, 0x1, 0x2


class AllEventsMachine:
    def __init__(self):
        self.m = NativeMachine()
        self.f = self.m.load_services()

    def word(self, pointer):
        return struct.unpack('>I', self.m.cpu.mem_read(pointer, 4))[0]

    def text(self, pointer):
        return bytes(self.m.cpu.mem_read(pointer, 160)).split(b'\0', 1)[0].decode()

    def get(self, field, index=0):
        return self.m.call(self.f[27], field, index)

    def set(self, field, index, value):
        self.m.call(self.f[28], field, index, value)

    def page(self, page):
        return self.word(self.f[0] + page * 4)  # EventPages[page]

    def events(self, page):
        page = self.page(page)
        return [self.word(self.word(page + 8) + i * 4) for i in range(self.word(page + 4))]

    def name(self, descriptor):
        return self.text(self.word(descriptor)).strip()

    def home(self, descriptor):
        for page in range(ALL_EVENTS):
            if descriptor in self.events(page):
                return page, self.events(page).index(descriptor)
        raise AssertionError(f'{self.name(descriptor)} is on no other page')


class CatalogueTests(unittest.TestCase):
    def setUp(self):
        self.a = AllEventsMachine()

    def test_it_is_the_last_page_and_lists_every_event_once_by_name(self):
        a = self.a
        self.assertEqual(a.m.call(a.f[9]), ALL_EVENTS)  # GetPageNum: the last page's index.
        self.assertEqual(a.text(a.word(a.page(ALL_EVENTS))), NAME)
        self.assertEqual(a.text(a.m.call(a.f[4], ALL_EVENTS)), NAME)
        listed = a.events(ALL_EVENTS)
        home = [d for page in range(ALL_EVENTS) for d in a.events(page)]
        self.assertEqual(len(home), 40)
        # The same descriptors, not copies: each event once.
        self.assertEqual(sorted(listed), sorted(home))
        self.assertEqual(len(set(listed)), len(listed))
        names = [a.name(d) for d in listed]
        self.assertEqual(names, sorted(names, key=str.lower))
        self.assertEqual((names[0], names[-1]), ('Amsah-Tech Training', 'Waveshine SDI'))
        self.assertEqual(a.m.call(a.f[5], ALL_EVENTS), 39)  # GetPageEventNum: the last event's index.
        for index, descriptor in enumerate(listed):
            self.assertEqual(a.m.call(a.f[1], ALL_EVENTS, index), descriptor)  # GetEventDesc

    def test_each_event_is_its_own_page_s_with_its_score_slot(self):
        a = self.a
        scored = set()
        for index, descriptor in enumerate(a.events(ALL_EVENTS)):
            page, event = a.home(descriptor)
            with self.subTest(event=a.name(descriptor)):
                # GetCSSType, GetIsSelectStage, GetCPUFighter, GetStage, GetEventFile, GetCSSFile, GetScoreType.
                for function in (10, 11, 12, 13, 14, 15, 22):
                    self.assertEqual(a.m.call(a.f[function], ALL_EVENTS, index), a.m.call(a.f[function], page, event))
                a.set(PAGE, 0, ALL_EVENTS)
                shared = a.m.call(a.f[43], index)  # Settings_EventScoreSlot
                a.set(PAGE, 0, page)
                self.assertEqual(shared, a.m.call(a.f[43], event))
                if shared: scored.add(a.name(descriptor))
        # Only the events that save a high score keep a slot (T11). Under Fire's
        # shows only once its save holds a refresh count.
        self.assertEqual(scored - {'Under Fire - Ledgestall Training'},
                         {'Eggs-ercise', 'Slalom', 'Shined Blind', 'Combo Training', 'SDI Training',
                          'Ledgetech Training'})

    def test_doubles_events_still_open_the_team_select(self):
        a, css = self.a, 0x80497758
        memcard = a.word(a.m.cpu.reg_read(gpr(13)) - 30656)
        names = [a.name(d) for d in a.events(ALL_EVENTS)]
        for name, kinds in (('Grab Punish Practice', (0, 1, 1, 3)), ('Passing Practice CPU Partner', (0, 1, 1, 3)),
                            ('Passing Practice Co-op (Beta)', (0, 0, 1, 3)), ('Ledgechase Training', (3, 3, 3, 3))):
            with self.subTest(event=name):
                a.set(PAGE, 0, ALL_EVENTS)
                a.m.cpu.mem_write(memcard + 0x535, bytes((names.index(name),)))
                a.m.cpu.mem_write(css, struct.pack('>H', 1))
                for door in range(4):
                    a.m.cpu.mem_write(css + 0x70 + door * 36, bytes((2, 3)))
                a.m.call(a.f[39], 2)  # Settings_EventCharacters(TM_CHARACTERS_OPEN)
                self.assertEqual(tuple(a.m.cpu.mem_read(css + 0x71 + door * 36, 1)[0] for door in range(4)), kinds)


class PageSwitchTests(unittest.TestCase):
    """Custom ESS Button Actions.asm's L/R page switch, with its drawing stubbed."""

    def setUp(self):
        a = self.a = AllEventsMachine()
        cpu, r13 = a.m.cpu, a.m.cpu.reg_read(gpr(13))
        cpu.mem_write(r13 - 0x4A40, struct.pack('>I', ESS))
        cpu.mem_write(ESS + 0x2C, struct.pack('>I', CURSOR))
        cpu.mem_write(ESS + 0x28, struct.pack('>I', ESS + 0x300))
        cpu.mem_write(r13 - 0x4EB4, struct.pack('>I', ESS + 0x400))  # The page name's text.
        a.m.install_hook(0x8024D92C, 0x80620000)
        self.pressed, self.raw, self.calls = 0, 0, []
        for address, name in STUBS.items():
            cpu.mem_write(address, struct.pack('>I', 0x4E800020))  # blr
            cpu.hook_add(UC_HOOK_CODE, self.stub, name, address, address)
        self.assertEqual(a.get(PAGE), 0)  # A new save starts on Minigames here.

    def stub(self, uc, address, size, name):
        if name == 'input':  # The menu's repeat, 64 bits: its own directions, then the raw buttons.
            uc.reg_write(gpr(3), self.pressed)
            uc.reg_write(gpr(4), self.raw)
        elif name == 'find_jobj':
            uc.mem_write(uc.reg_read(gpr(4)), struct.pack('>I', CURSOR_JOBJ))
        self.calls.append((name, uc.reg_read(gpr(3)), uc.reg_read(gpr(4)), uc.reg_read(gpr(5))))

    def press(self, button, row=0, scroll=0, raw=0):
        """One frame on the screen with the cursor at row and scroll, pressing
        button (the menu's own directions) or raw buttons (the C-stick's)."""
        a = self.a
        a.m.cpu.mem_write(CURSOR, bytes((row, 0, 0, 0)) + struct.pack('>I', scroll))
        a.m.cpu.mem_write(CURSOR_JOBJ + 0x3C, struct.pack('>f', 99))
        self.pressed, self.raw, self.calls = button, raw, []
        a.m.call(0x8024D92C, stop=0x8024D930, count=5000000)
        calls = lambda kind: [call for call in self.calls if call[0] == kind]
        self.assertEqual([(r3, r4) for _, r3, r4, _ in calls('row')], [(i, self.scroll() + i) for i in range(9)])
        self.assertEqual(len(calls('sfx')), 1)
        return {
            'page': a.get(PAGE), 'selection': a.get(SELECTION),
            'name': a.text(calls('page_name')[0][3]),
            'cursor': (self.row(), self.scroll()),
            'described': calls('description')[0][2],
            'scored': calls('score')[0][2],  # The high score shown, for this event.
            'y': round(struct.unpack('>f', a.m.cpu.mem_read(CURSOR_JOBJ + 0x3C, 4))[0], 4),
        }

    def row(self):
        return self.a.m.cpu.mem_read(CURSOR, 1)[0]

    def scroll(self):
        return self.a.word(CURSOR + 4)

    def assertShows(self, screen, page, selection, cursor):
        names = ('Minigames', 'General Tech', 'Character-specific Tech', 'Doubles', NAME)
        self.assertEqual((screen['page'], screen['name'], screen['selection'], screen['cursor'],
                          screen['described'], screen['scored']),
                         (page, names[page], selection, cursor, selection, selection))
        self.assertEqual(screen['y'], round(cursor[0] * ROW_HEIGHT, 4))

    def test_pages_wrap_with_all_events_left_of_minigames(self):
        for button, page in ((LEFT, 4), (LEFT, 3), (LEFT, 2), (LEFT, 1), (LEFT, 0), (LEFT, 4),
                             (RIGHT, 0), (RIGHT, 1), (RIGHT, 2), (RIGHT, 3), (RIGHT, 4), (RIGHT, 0)):
            self.assertShows(self.press(button), page, 0, (0, 0))

    def test_the_c_stick_turns_the_page_like_the_d_pad(self):
        for raw, page in ((CSTICK_LEFT, 4), (CSTICK_LEFT, 3), (CSTICK_RIGHT, 4), (CSTICK_RIGHT, 0),
                          (CSTICK_RIGHT, 1), (CSTICK_LEFT | CSTICK_DOWN, 0)):  # A diagonal turns the page.
            self.assertShows(self.press(0, raw=raw), page, 0, (0, 0))

    def test_each_list_keeps_its_own_cursor(self):
        # Leaving Minigames' sixth event for All Events, which starts at the top.
        self.assertShows(self.press(LEFT, row=5), ALL_EVENTS, 0, (0, 0))
        # All Events' 33rd event, scrolled to the bottom row, back to Minigames' sixth.
        self.assertShows(self.press(RIGHT, row=8, scroll=24), 0, 5, (5, 0))
        # And back: 32 tops the window but 31 is the last scroll, so it's row 1.
        self.assertShows(self.press(LEFT, row=5), ALL_EVENTS, 32, (1, 31))
        # Doubles wasn't the page All Events was entered from: the top.
        self.assertShows(self.press(LEFT, row=1, scroll=31), 3, 0, (0, 0))
        self.assertShows(self.press(RIGHT), ALL_EVENTS, 32, (1, 31))
        # Nor, now, is Minigames.
        self.assertShows(self.press(RIGHT, row=1, scroll=31), 0, 0, (0, 0))
        # A cursor short of the last nine tops the window: leave All Events at 12.
        self.assertShows(self.press(LEFT), ALL_EVENTS, 32, (1, 31))
        self.assertShows(self.press(LEFT, row=0, scroll=12), 3, 0, (0, 0))
        self.assertShows(self.press(RIGHT), ALL_EVENTS, 12, (0, 12))
        # The categorized pages still start at the top when you move between them.
        self.assertShows(self.press(RIGHT), 0, 0, (0, 0))
        self.assertShows(self.press(RIGHT, row=3), 1, 0, (0, 0))
        self.assertShows(self.press(LEFT, row=4, scroll=2), 0, 0, (0, 0))

    def test_a_saved_cursor_past_the_last_event_starts_at_the_top(self):
        a = self.a
        self.press(LEFT); self.press(RIGHT)  # Makes the extension record.
        word_80 = 0x8045A6C0 + 0x1AE0 + 80  # TYEX's words are little-endian.
        word = int.from_bytes(a.m.cpu.mem_read(word_80, 4), 'little') & ~(63 << 22) | 50 << 22
        a.m.cpu.mem_write(word_80, word.to_bytes(4, 'little'))
        self.assertShows(self.press(LEFT), ALL_EVENTS, 0, (0, 0))

    def test_both_arrows_always_show(self):
        a = self.a
        cpu, r13 = a.m.cpu, a.m.cpu.reg_read(gpr(13))
        a.m.install_hook(0x8024D84C, 0x80630000)
        for page in (0, 3, ALL_EVENTS):
            a.set(PAGE, 0, page)
            for offset, text in ((-0x4EB0, ESS + 0x500), (-0x4EAC, ESS + 0x600)):
                cpu.mem_write(r13 + offset, struct.pack('>I', text))
                cpu.mem_write(text + 0x4D, b'\x01')
            a.m.call(0x8024D84C, stop=0x8024D850)
            self.assertEqual((cpu.mem_read(ESS + 0x54D, 1)[0], cpu.mem_read(ESS + 0x64D, 1)[0]), (0, 0))


class PlayedFlagTests(unittest.TestCase):
    """The select screen shows a high score only for a played event, and the
    game marks an event played by its index on the page it's played from. Both
    go by the event's index on its own page, so All Events agrees with it."""

    def setUp(self):
        self.a = AllEventsMachine()
        self.index = [self.a.name(d) for d in self.a.events(ALL_EVENTS)].index

    def test_an_event_played_from_all_events_is_played_on_its_own_page(self):
        a = self.a
        a.m.install_hook(0x8015CEB4, 0x80640000)  # Events_SetEventAsPlayed
        flags = 0x8045A6C0 + 0x1A68  # 64 bits, event 0 the lowest.
        for page, event, home in ((ALL_EVENTS, self.index('Slalom'), 1),
                                  (ALL_EVENTS, self.index('Ledgechase Training'), 16),
                                  (ALL_EVENTS, self.index('Eggs-ercise'), 0),
                                  (1, 16, 16), (0, 4, 4)):
            with self.subTest(page=page, event=event):
                a.set(PAGE, 0, page)
                a.m.cpu.mem_write(flags, bytes(8))
                a.m.call(0x8015CEB4, event)
                self.assertEqual(int.from_bytes(a.m.cpu.mem_read(flags, 8), 'big'), 1 << home)

    def test_the_high_score_checks_the_played_bit_of_its_own_page(self):
        a, cpu = self.a, self.a.m.cpu
        a.m.install_hook(0x8024D644, 0x80650000)  # In the high score routine, after its score type.
        keep = [n for n in range(4, 32) if n not in (13, 27)]
        for page, event, home in ((ALL_EVENTS, self.index('Slalom'), 1),
                                  (ALL_EVENTS, self.index('Training Lab'), 0), (2, 9, 9)):
            a.set(PAGE, 0, page)
            for score_type, cr0 in ((0, 0x2), (1, 0x4)):  # EQ for a KO count, GT for a time.
                with self.subTest(page=page, event=event, score_type=score_type):
                    for n in keep:
                        cpu.reg_write(gpr(n), 100 + n)
                    cpu.reg_write(gpr(3), score_type)
                    cpu.reg_write(gpr(27), event)
                    cpu.reg_write(reg.UC_PPC_REG_CR, 0x08765432)
                    cpu.emu_start(0x8024D644, 0x8024D648, count=1000000)
                    self.assertEqual(cpu.reg_read(reg.UC_PPC_REG_PC), 0x8024D648)
                    self.assertEqual((cpu.reg_read(gpr(27)), cpu.reg_read(gpr(3))), (home, score_type))
                    self.assertEqual([cpu.reg_read(gpr(n)) for n in keep], [100 + n for n in keep])
                    self.assertEqual(cpu.reg_read(reg.UC_PPC_REG_CR), cr0 << 28 | 0x08765432 & 0x0FFFFFFF)


class EventColorTests(unittest.TestCase):
    """Each event's saved name color, by its fixed color slot, and the colors
    the Event Select Screen draws names in."""

    def setUp(self):
        self.a = AllEventsMachine()
        self.listed = self.a.events(ALL_EVENTS)
        self.by_name = {self.a.name(d): d for d in self.listed}

    def default(self, descriptor):
        flags, has_file = self.a.m.cpu.mem_read(descriptor + 0x14, 1)[0], self.a.word(descriptor + 8)
        return MUTED_CYAN if flags & MUTED else CYAN if flags & EDITED else 0 if has_file else GRAY

    def name_colors(self, page):
        a = self.a
        a.set(PAGE, 0, page)
        return [a.get(EVENT_NAME_COLOR, i) for i in range(len(a.events(page)))]

    def test_every_event_has_its_fixed_slot_on_both_of_its_pages(self):
        a = self.a
        self.assertEqual(sorted(COLOR_SLOT_NAMES), sorted(self.by_name))  # Each event, once.
        for slot, name in enumerate(COLOR_SLOT_NAMES):
            with self.subTest(event=name):
                page, event = a.home(self.by_name[name])
                value = slot % 15 + 1
                a.set(PAGE, 0, page)
                a.set(EVENT_COLOR, event, value)
                self.assertEqual(a.get(EVENT_COLOR_SLOT, slot), value)
                a.set(PAGE, 0, ALL_EVENTS)
                self.assertEqual(a.get(EVENT_COLOR, self.listed.index(self.by_name[name])), value)
        self.assertEqual([a.get(EVENT_COLOR_SLOT, s) for s in range(COLOR_SLOTS)],
                         [s % 15 + 1 if s < len(COLOR_SLOT_NAMES) else 0 for s in range(COLOR_SLOTS)])
        # From All Events too: the color is the event's, not the page's.
        a.set(EVENT_COLOR, self.listed.index(self.by_name['Slalom']), 0)
        a.set(PAGE, 0, 0)
        self.assertEqual(a.get(EVENT_COLOR, 1), 0)
        self.assertEqual(a.get(EVENT_COLOR, 8), 0)  # Past Minigames' last event: no event, Default.

    def test_default_names_keep_the_screen_s_own_colors(self):
        for page in range(ALL_EVENTS + 1):
            self.assertEqual(self.name_colors(page), [self.default(d) for d in self.a.events(page)])
        colors = dict(zip((self.a.name(d) for d in self.listed), self.name_colors(ALL_EVENTS)))
        self.assertEqual([colors[name] for name in ('Attack on Shield', 'Reversal Training', 'Under Fire - Ledgestall Training',
                                                    'Eggs-ercise', 'Combo Training', 'Slalom')],
                         [MUTED_CYAN, MUTED_CYAN, CYAN, CYAN, GRAY, 0])

    def test_a_saved_color_replaces_them_on_both_pages(self):
        a = self.a
        name = 'Attack on Shield'
        page, event = a.home(self.by_name[name])
        index = self.listed.index(self.by_name[name])
        for value in list(range(1, 16)) + [0]:
            a.set(PAGE, 0, ALL_EVENTS)
            a.set(EVENT_COLOR, index, value)
            expected = PALETTE[value] if value else MUTED_CYAN
            self.assertEqual(a.get(EVENT_NAME_COLOR, index), expected)
            a.set(PAGE, 0, page)
            self.assertEqual(a.get(EVENT_NAME_COLOR, event), expected)
            others = [c for i, c in enumerate(self.name_colors(page)) if i != event]
            self.assertEqual(others, [self.default(d) for i, d in enumerate(a.events(page)) if i != event])


class NameHookTests(unittest.TestCase):
    """Display Custom Event Names on ESS.asm, at 8024d470, colors each row's name."""
    TEXT = 0x80608000

    def setUp(self):
        a = self.a = AllEventsMachine()
        a.m.install_hook(0x8024D470, 0x80620000)
        self.colored = []
        stubs = {0x803A6754: 'create', 0x803A6B98: 'subtext', 0x803A74F0: 'color'}
        for address, name in stubs.items():
            a.m.cpu.mem_write(address, struct.pack('>I', 0x4E800020))  # blr
            a.m.cpu.hook_add(UC_HOOK_CODE, self.stub, name, address, address)

    def stub(self, uc, address, size, name):
        if name == 'create':
            uc.reg_write(gpr(3), self.TEXT)
        elif name == 'color':
            rgb = bytes(uc.mem_read(uc.reg_read(gpr(5)), 3))
            self.colored.append((uc.reg_read(gpr(3)), uc.reg_read(gpr(4)), int.from_bytes(rgb, 'big')))

    def draw(self, event):
        """The name of the page shown's event, and the color it was given (None for the native one)."""
        cpu = self.a.m.cpu
        cpu.reg_write(gpr(27), event)
        cpu.reg_write(gpr(23), ESS + 0x800)   # Where the screen keeps the row's text.
        cpu.reg_write(gpr(31), ESS + 0x900)   # The screen's layout floats.
        self.colored = []
        self.a.m.call(0x8024D470, stop=0x8024D4C8, count=2000000)
        self.assertEqual(self.a.word(ESS + 0x800), self.TEXT)
        self.assertLessEqual(len(self.colored), 1)
        if not self.colored:
            return None
        text, subtext, rgb = self.colored[0]
        self.assertEqual((text, subtext), (self.TEXT, 0))
        return rgb

    def test_each_name_is_drawn_in_its_color(self):
        a = self.a
        rgb = lambda rgba: rgba >> 8 if rgba else None
        listed = a.events(ALL_EVENTS)
        for page in (0, 1, ALL_EVENTS):
            a.set(PAGE, 0, page)
            expected = [rgb(a.get(EVENT_NAME_COLOR, i)) for i in range(len(a.events(page)))]
            self.assertEqual([self.draw(i) for i in range(len(a.events(page)))], expected)
        self.assertIn(None, expected)  # Some names keep the native white,
        self.assertIn(GRAY >> 8, expected)  # and some are the screen's gray.
        slalom = [a.name(d) for d in listed].index('Slalom')  # Natively white.
        a.set(EVENT_COLOR, 0, 2)  # Red,
        a.set(EVENT_COLOR, slalom, 15)  # and Lavender.
        self.assertEqual((self.draw(0), self.draw(slalom)), (PALETTE[2] >> 8, PALETTE[15] >> 8))
        a.set(EVENT_COLOR, slalom, 0)  # Back to Default: the native white again.
        self.assertEqual(self.draw(slalom), None)
        a.set(EVENT_COLOR, slalom, 1)  # White is a color of its own.
        self.assertEqual(self.draw(slalom), 0xFFFFFF)


class RecolorTests(unittest.TestCase):
    """Custom ESS Button Actions.asm: holding Z, left and right on the D-pad or
    stick pick the highlighted event's name color instead of turning the page,
    and the description box (redrawn by 'description') names the color."""
    setUp = PageSwitchTests.setUp
    stub = PageSwitchTests.stub

    def frame(self, held=0, repeated=0, stick=0, row=0, scroll=0):
        """One frame with the cursor at row and scroll; what was drawn and played.
        repeated is the raw buttons the menu repeats, and stick the stick's LEFT
        or RIGHT. The menu's own left and right (the repeat's high word, which
        Inputs_GetPlayerRapidInputs returns) are the D-pad's or the stick's."""
        cpu = self.a.m.cpu
        directions = stick | (LEFT if repeated & DPAD_LEFT else 0) | (RIGHT if repeated & DPAD_RIGHT else 0)
        cpu.mem_write(CURSOR, bytes((row, 0, 0, 0)) + struct.pack('>I', scroll))
        cpu.mem_write(COMBINED_PAD + 0x4, struct.pack('>I', held))
        cpu.mem_write(COMBINED_PAD + 0x20, struct.pack('>II', directions, repeated))
        self.pressed, self.raw, self.calls = directions, repeated, []
        self.a.m.call(0x8024D92C, stop=0x8024D930, count=5000000)
        return [(name, r3) if name == 'sfx' else (name, r3, r4) for name, r3, r4, _ in self.calls if name != 'input']

    def color(self, event):
        return self.a.get(EVENT_COLOR, event)

    def test_z_and_the_d_pad_step_through_the_sixteen_choices_both_ways(self):
        recolored = [('row', 2, 2), ('description', ESS, 2), ('sfx', 2)]
        for step in range(1, 17):
            self.assertEqual(self.frame(Z, DPAD_RIGHT, row=2), recolored)
            self.assertEqual(self.color(2), step % 16)
        self.assertEqual(self.frame(Z, DPAD_LEFT, row=2), recolored)
        self.assertEqual(self.color(2), 15)  # Left of Default is Lavender.
        self.assertEqual([self.color(i) for i in range(8)], [0, 0, 15, 0, 0, 0, 0, 0])
        self.assertEqual(self.a.get(PAGE), 0)  # Still Minigames.

    def test_the_highlighted_event_on_a_scrolled_page_is_the_one_colored(self):
        a = self.a
        a.set(PAGE, 0, ALL_EVENTS)
        self.assertEqual(self.frame(Z, DPAD_RIGHT, row=3, scroll=10),
                         [('row', 3, 13), ('description', ESS, 13), ('sfx', 2)])
        descriptor = a.events(ALL_EVENTS)[13]
        page, event = a.home(descriptor)
        a.set(PAGE, 0, page)
        self.assertEqual(self.color(event), 1)
        self.assertEqual(a.get(EVENT_COLOR_SLOT, COLOR_SLOT_NAMES.index(a.name(descriptor))), 1)

    def test_z_and_the_stick_step_like_the_d_pad(self):
        recolored = [('row', 5, 5), ('description', ESS, 5), ('sfx', 2)]
        for step in range(1, 4):
            self.assertEqual(self.frame(Z, stick=RIGHT, row=5), recolored)
            self.assertEqual(self.color(5), step)
        self.assertEqual(self.frame(Z, stick=LEFT, row=5), recolored)
        self.assertEqual(self.frame(Z, DPAD_LEFT, row=5), recolored)
        self.assertEqual(self.color(5), 1)
        self.assertEqual(self.a.get(PAGE), 0)  # Still Minigames.

    def test_z_alone_or_with_another_button_only_swaps_the_description(self):
        shown = [('description', ESS, 14)]
        self.assertEqual(self.frame(0, row=4, scroll=10), [])
        self.assertEqual(self.frame(Z, row=4, scroll=10), shown)  # Pressed: the color.
        for repeated in (0, 0x100):  # 0x100 is A.
            self.assertEqual(self.frame(Z, repeated, row=4, scroll=10), [])
        self.assertEqual(self.frame(0, row=4, scroll=10), shown)  # Released: the description again.
        self.assertEqual(self.frame(0, row=4, scroll=10), [])
        self.assertEqual((self.a.get(PAGE), self.color(14)), (0, 0))

    def test_a_change_while_help_is_open_shows_once_it_closes(self):
        cpu = self.a.m.cpu
        self.assertEqual(self.frame(Z, row=1), [('description', ESS, 1)])
        # The help screen's GObj: the three words StoreHelpGObjPtr's bl skips, then mflr r29.
        hook = 0x80620000
        body = bytes(cpu.mem_read(hook, 0x2000))
        shape = re.compile(re.escape(struct.pack('>I', 0x48000011)) + b'.{12}' + re.escape(struct.pack('>I', 0x7FA802A6)), re.S)
        found = [match.start() for match in shape.finditer(body)]
        self.assertEqual(len(found), 1)
        help_data = hook + found[0] + 4
        cpu.mem_write(help_data, struct.pack('>IIB', 0x80700000, 0x80700100, 0))
        cpu.mem_write(COMBINED_PAD + 0x8, bytes(24))  # Nothing pressed or let go, so it stays open.
        self.assertEqual(self.frame(0, row=1), [])  # Released under help: not redrawn yet.
        cpu.mem_write(help_data, bytes(8))
        self.assertEqual(self.frame(0, row=1), [('description', ESS, 1)])

    def test_the_d_pad_without_z_still_turns_the_page(self):
        screen = self.frame(0, DPAD_LEFT, stick=LEFT, row=1)
        self.assertEqual(len([call for call in screen if call[0] == 'row']), 9)
        self.assertEqual(len([call for call in screen if call[0] == 'description']), 1)
        self.assertEqual(self.a.get(PAGE), ALL_EVENTS)
        self.assertEqual([self.a.get(EVENT_COLOR_SLOT, s) for s in range(COLOR_SLOTS)], [0] * COLOR_SLOTS)


REDRAWN = 0x8024DAA0  # The end of the X jump's native redraw, which C-stick pages use too.
NATIVE_INPUT = 0x8024D930  # Back from the hook: the native screen reads its own buttons.
REDRAW_STUBS = {  # The native redraw's calls into the screen's models and the event table.
    0x801BEBA8: 'event_id', 0x801BEBF8: 'character_id', 0x801BEBC0: 'internal_id', 0x801BEB8C: 'score_type',
    0x8024D0CC: 'character', 0x8036F8BC: 'anim', 0x80370928: 'anim', 0x8024D014: 'arrows',
}


class CStickPageTests(unittest.TestCase):
    """Custom ESS Button Actions.asm: C-stick up and down turn a screen of the
    list, nine rows, and the screen is drawn by the X jump's native redraw."""
    stub = PageSwitchTests.stub

    def setUp(self):
        PageSwitchTests.setUp(self)
        a, cpu = self.a, self.a.m.cpu
        a.m.install_hook(0x8024DA98, 0x80630000)  # Jump Down - Update Cursor.asm
        for address, name in REDRAW_STUBS.items():
            cpu.mem_write(address, struct.pack('>I', 0x4E800020))  # blr
            cpu.hook_add(UC_HOOK_CODE, self.stub, name, address, address)
        cpu.hook_add(UC_HOOK_CODE, lambda uc, *_: uc.emu_stop(), None, NATIVE_INPUT, NATIVE_INPUT)

    def flick(self, raw, row=0, scroll=0, held=0):
        """One frame with the cursor at row and scroll and raw buttons repeated
        (held: the raw buttons held, for Z). Whether it paged, and what it drew."""
        a, cpu = self.a, self.a.m.cpu
        cpu.mem_write(CURSOR, bytes((row, 0, 0, 0)) + struct.pack('>I', scroll))
        cpu.mem_write(CURSOR_JOBJ + 0x3C, struct.pack('>f', 99))
        cpu.mem_write(COMBINED_PAD + 0x4, struct.pack('>I', held))
        cpu.mem_write(COMBINED_PAD + 0x20, struct.pack('>II', 0, raw))
        self.pressed, self.raw, self.calls = 0, raw, []
        cpu.reg_write(reg.UC_PPC_REG_LR, NATIVE_INPUT)
        cpu.emu_start(0x8024D92C, REDRAWN, count=5000000)
        pc = cpu.reg_read(reg.UC_PPC_REG_PC)
        self.assertIn(pc, (REDRAWN, NATIVE_INPUT))
        calls = lambda kind: [call for call in self.calls if call[0] == kind]
        if pc == NATIVE_INPUT:
            self.assertEqual((calls('row'), calls('sfx')), ([], []))
            return None
        self.assertEqual([(r3, r4) for _, r3, r4, _ in calls('row')], [(i, self.scroll() + i) for i in range(9)])
        self.assertEqual([r3 for _, r3, _, _ in calls('sfx')], [2])
        event = self.scroll() + self.row()
        self.assertEqual([r4 for _, _, r4, _ in calls('description')], [event])
        self.assertEqual([r4 for _, _, r4, _ in calls('score')], [event])
        self.assertEqual(round(struct.unpack('>f', cpu.mem_read(CURSOR_JOBJ + 0x3C, 4))[0], 4),
                         round(self.row() * ROW_HEIGHT, 4))
        return self.row(), self.scroll()

    row = PageSwitchTests.row
    scroll = PageSwitchTests.scroll

    def test_down_shows_the_next_nine_events_with_the_cursor_on_its_row(self):
        self.a.set(PAGE, 0, ALL_EVENTS)  # 40 events: the last scroll is 31.
        self.assertEqual(self.flick(CSTICK_DOWN), (0, 9))
        self.assertEqual(self.flick(CSTICK_DOWN, row=4, scroll=9), (4, 18))
        self.assertEqual(self.flick(CSTICK_DOWN, row=8, scroll=18), (8, 27))
        # Fewer than nine events left: the last screen, and nine events on, or the last.
        self.assertEqual(self.flick(CSTICK_DOWN, row=0, scroll=27), (5, 31))   # 27 to 36
        self.assertEqual(self.flick(CSTICK_DOWN, row=4, scroll=27), (8, 31))   # 31 to 39
        self.assertEqual(self.flick(CSTICK_DOWN, row=5, scroll=31), (8, 31))   # 36 to 39
        self.assertIsNone(self.flick(CSTICK_DOWN, row=8, scroll=31))           # Already on the last.
        self.assertEqual((self.row(), self.scroll()), (8, 31))

    def test_up_shows_the_nine_events_before(self):
        self.a.set(PAGE, 0, ALL_EVENTS)
        self.assertEqual(self.flick(CSTICK_UP, row=5, scroll=31), (5, 22))
        self.assertEqual(self.flick(CSTICK_UP, row=8, scroll=9), (8, 0))
        self.assertEqual(self.flick(CSTICK_UP, row=7, scroll=4), (2, 0))      # 11 to 2
        self.assertEqual(self.flick(CSTICK_UP, row=2, scroll=4), (0, 0))      # 6 to the first
        self.assertIsNone(self.flick(CSTICK_UP))                               # Already on the first.

    def test_a_page_of_nine_events_or_fewer_never_scrolls(self):
        for page in (0, 3):
            self.a.set(PAGE, 0, page)
            last = len(self.a.events(page)) - 1
            self.assertLessEqual(last, 8)
            with self.subTest(page=page):
                self.assertEqual(self.flick(CSTICK_DOWN, row=1), (last, 0))
                self.assertIsNone(self.flick(CSTICK_DOWN, row=last))
                self.assertEqual(self.flick(CSTICK_UP, row=last), (0, 0))

    def test_the_next_frame_saves_the_event_it_lands_on(self):
        a = self.a
        a.set(PAGE, 0, ALL_EVENTS)
        self.assertEqual(self.flick(CSTICK_DOWN, row=3, scroll=9), (3, 18))
        self.assertIsNone(self.flick(0, row=3, scroll=18))
        self.assertEqual(a.get(SELECTION), 21)

    def test_holding_z_it_doesn_t_page(self):
        self.a.set(PAGE, 0, ALL_EVENTS)
        for raw in (CSTICK_DOWN, CSTICK_LEFT, CSTICK_RIGHT):
            self.assertIsNone(self.flick(raw, row=2, scroll=9, held=Z))
            self.assertEqual((self.row(), self.scroll(), self.a.get(PAGE)), (2, 9, ALL_EVENTS))
        self.assertEqual(self.a.get(EVENT_COLOR, 11), 0)  # Nor does it pick a color.

    def test_the_d_pad_and_stick_still_turn_the_page(self):
        self.pressed, self.raw = LEFT, CSTICK_DOWN
        a, cpu = self.a, self.a.m.cpu
        cpu.mem_write(CURSOR, bytes(8))
        a.m.call(0x8024D92C, stop=NATIVE_INPUT, count=5000000)
        self.assertEqual(a.get(PAGE), ALL_EVENTS)


class CameraTiltTests(unittest.TestCase):
    """No C-Stick Tilt.asm, at 8022bbe0: on the Event Select Screen, the
    menus' camera doesn't tilt by the C-stick, which turns pages there."""

    def test_only_the_event_select_screen_keeps_it_level(self):
        from test_score_storage import NativeMachine as Machine
        m = Machine()
        m.install_hook(0x8022BBE0, 0x80620000)
        bits = lambda value: struct.unpack('>Q', struct.pack('>d', value))[0]
        for menu, up_down, left_right in ((7, 0.0, 0.0), (1, 12.5, -20.0), (0, 12.5, -20.0), (8, 12.5, -20.0)):
            with self.subTest(menu=menu):
                m.cpu.mem_write(0x804A04F0, bytes((menu,)))
                m.cpu.reg_write(reg.UC_PPC_REG_FPR30, bits(12.5))
                m.cpu.reg_write(reg.UC_PPC_REG_FPR31, bits(-20.0))
                m.cpu.reg_write(gpr(31), 0x80123456)
                m.cpu.emu_start(0x8022BBE0, 0x8022BBE4, count=1000)
                self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_PC), 0x8022BBE4)
                self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_FPR30), bits(up_down))
                self.assertEqual(m.cpu.reg_read(reg.UC_PPC_REG_FPR31), bits(left_right))
                self.assertEqual(m.cpu.reg_read(gpr(3)), 0x80123456)


class ColorTipTests(unittest.TestCase):
    """Event Code Version Indicator.asm, at 8024e568: above R = Help, the name
    colors' tip, Z + D-pad = Event Color, with Event over Color. Its drawing is
    stubbed, and the stubs record each subtext."""
    TEXT = 0x80608000
    PLUS, EQUALS = 0x20FB, 0x20FE  # The font's own + and =.

    def setUp(self):
        a = self.a = AllEventsMachine()
        a.m.install_hook(0x8024E568, 0x80620000)
        stubs = {0x803A6754: 'create', 0x803A6B98: 'subtext', 0x803A7548: 'scale', 0x803A74F0: 'color'}
        for address, name in stubs.items():
            a.m.cpu.mem_write(address, struct.pack('>I', 0x4E800020))  # blr
            a.m.cpu.hook_add(UC_HOOK_CODE, self.stub, name, address, address)
        self.subtexts = []

    def stub(self, uc, address, size, name):
        fpr = lambda n: round(struct.unpack('>d', struct.pack('>Q', uc.reg_read(getattr(reg, f'UC_PPC_REG_FPR{n}'))))[0], 3)
        if name == 'create':
            uc.reg_write(gpr(3), self.TEXT)
        elif name == 'subtext':
            self.subtexts.append([self.a.text(uc.reg_read(gpr(4))), fpr(1), fpr(2), None])
            uc.reg_write(gpr(3), len(self.subtexts) - 1)
        elif name == 'scale':
            self.subtexts[uc.reg_read(gpr(4))][3] = (fpr(1), fpr(2))

    def draw(self):
        """Every subtext the screen's text gets: (text, x, y, (x scale, y scale))."""
        self.a.m.cpu.reg_write(gpr(30), ESS)  # The instruction the hook replaced reads 0(r30).
        self.a.m.call(0x8024E568, stop=0x8024E56C, count=2000000)
        return [tuple(s) for s in self.subtexts]

    def test_the_tip_follows_r_help_and_the_d_pad_is_nine_pluses(self):
        drawn = self.draw()
        start = [s[0] for s in drawn].index('R = Help') + 1
        words = [('Z', 239, -276, (0.65, 0.65)), ('=', 303, -277, (0.65, 0.65)),
                 ('Event', 356, -289, (0.65, 0.65)), ('Color', 356, -263, (0.65, 0.65))]
        d_pad = [('+', round(271 + x, 3), round(-275 + y, 3), (0.75, 0.75))
                 for y in (-1.8, 0, 1.8) for x in (-1.8, 0, 1.8)]
        self.assertEqual(drawn[start:start + 13], words + d_pad)
        # Then the rest, as before: the version, and the page arrows.
        self.assertEqual(drawn[start + 13][3], (0.6, 0.6))
        self.assertEqual([s[0] for s in drawn[start + 14:]], ['<', '>'])

    def test_z_the_d_pad_and_equals_are_level_with_the_middle_of_event_and_color(self):
        subtexts = self.draw()
        middle = lambda s: s[2] - 16 * s[3][1]  # Y is a line's bottom; a line is 32 high.
        middles = {}
        for s in subtexts:
            if s[0] in ('Z', '+', '=', 'Event', 'Color'):
                middles.setdefault(s[0], []).append(middle(s))
        middles = {name: sum(ys) / len(ys) for name, ys in middles.items()}  # The D-pad's: its nine +s'.
        between = (middles['Event'] + middles['Color']) / 2
        for name in ('Z', '+', '='):
            self.assertLessEqual(abs(middles[name] - between), 1, name)
        self.assertEqual(*[s[1] for s in subtexts if s[0] in ('Event', 'Color')])

    def test_every_letter_is_in_the_font(self):
        m = self.a.m
        m.install_hook(0x803A684C, 0x80630000)  # The symbols the converter adds, + and = among them.
        source, output = 0x80603000, 0x80603200
        for text in ('Z', '=', 'Event', 'Color', '+'):
            m.cpu.mem_write(source, text.encode() + b'\0')
            size = m.call(0x803A67EC, output, source, count=200000)
            encoded, glyphs, i = bytes(m.cpu.mem_read(output, size)), [], 0
            while i < len(encoded):
                if 0x20 <= encoded[i] <= 0x2F:
                    glyphs.append(int.from_bytes(encoded[i:i + 2], 'big'))
                    i += 2
                else:
                    i += 5 if encoded[i] == 0x0A else 1
            self.assertEqual(len(glyphs), len(text), text)
            if text in '+=':
                self.assertEqual(glyphs, [self.PLUS if text == '+' else self.EQUALS])


class DescriptionHookTests(unittest.TestCase):
    """Display Custom Event Descriptions.asm, at 8024d80c: holding Z, the
    description box names the highlighted event's name color (GetEventDescription)."""
    TEXT, ALLOCATION, BUFFER = 0x80608000, 0x80608100, 0x80608200
    HOW = '\nPress left or right to change it.'
    NAMES = ('Default', 'White', 'Red', 'Green', 'Blue', 'Yellow', 'Cyan', 'Magenta', 'Orange', 'Pink',
             'Purple', 'Teal', 'Lime', 'Gray', 'Sky Blue', 'Lavender')

    def setUp(self):
        a = self.a = AllEventsMachine()
        a.m.install_hook(0x8024D80C, 0x80620000)
        stubs = {0x803A6754: 'create', 0x803A67EC: 'convert'}  # Text_CreateTextStruct, ASCII->MenuText
        for address, name in stubs.items():
            a.m.cpu.mem_write(address, struct.pack('>I', 0x4E800020))  # blr
            a.m.cpu.hook_add(UC_HOOK_CODE, self.stub, name, address, address)

    def stub(self, uc, address, size, name):
        if name == 'create':
            uc.reg_write(gpr(3), self.TEXT)
        else:
            self.shown.append(self.a.text(uc.reg_read(gpr(4))))
            uc.reg_write(gpr(3), 0)  # Its menu text's length.

    def describe(self, held, row=0, scroll=0):
        """The text the box is given for the highlighted event, holding held."""
        cpu = self.a.m.cpu
        cpu.mem_write(COMBINED_PAD + 0x4, struct.pack('>I', held))
        cpu.mem_write(CURSOR, bytes((row, 0, 0, 0)) + struct.pack('>I', scroll))
        # The new text's allocation, with room for the box's header.
        cpu.mem_write(self.TEXT + 0x5C, struct.pack('>I', self.BUFFER))
        cpu.mem_write(self.TEXT + 0x64, struct.pack('>I', self.ALLOCATION))
        cpu.mem_write(self.ALLOCATION, struct.pack('>III', self.BUFFER, self.BUFFER, 0x1000))
        cpu.reg_write(gpr(31), CURSOR)  # The screen's data: row at 0, scroll at 4.
        self.shown = []
        self.a.m.call(0x8024D80C, stop=0x8024D84C, count=2000000)
        self.assertEqual(len(self.shown), 1)
        return self.shown[0]

    def description(self, page, event):
        return self.a.text(self.a.word(self.a.events(page)[event] + 4))

    def test_holding_z_names_the_highlighted_event_s_color(self):
        a = self.a
        a.set(PAGE, 0, ALL_EVENTS)
        slalom = [a.name(d) for d in a.events(ALL_EVENTS)].index('Slalom')
        row, scroll = slalom - min(slalom, 30), min(slalom, 30)
        self.assertEqual(self.describe(0, row, scroll), self.description(ALL_EVENTS, slalom))
        self.assertEqual(self.describe(0x100, row, scroll), self.description(ALL_EVENTS, slalom))  # A isn't Z.
        self.assertEqual(self.describe(Z, row, scroll), 'Name color: Default' + self.HOW)
        a.set(EVENT_COLOR, slalom, 11)
        self.assertEqual(self.describe(Z | 0x100, row, scroll), 'Name color: Teal' + self.HOW)
        a.set(PAGE, 0, 0)  # And on its own page, the same color.
        self.assertEqual(self.describe(Z, 1), 'Name color: Teal' + self.HOW)
        self.assertEqual(self.describe(Z, 0), 'Name color: Default' + self.HOW)  # Eggs-ercise.
        self.assertEqual(self.describe(0, 0), self.description(0, 0))

    def test_every_color_has_its_name(self):
        a = self.a
        for value, name in enumerate(self.NAMES):
            a.set(EVENT_COLOR, 2, value)
            hint = a.text(a.m.call(a.f[3], 0, 2, 1))  # GetEventDescription(page, event, show_color)
            self.assertEqual(hint, f'Name color: {name}' + self.HOW)
        self.assertEqual(a.text(a.m.call(a.f[3], 0, 2, 0)), self.description(0, 2))


class OpenTests(unittest.TestCase):
    """The screen opening on All Events, through the native cursor initializer and its page hooks."""

    def test_the_screen_opens_where_all_events_was_left(self):
        a = AllEventsMachine()
        a.set(PAGE, 0, ALL_EVENTS)
        a.set(SELECTION, 0, 32)
        a.m.install_hook(0x8024E858, 0x80610000)  # Remember Selected Event
        a.m.call(0x8024E858, 0, 0, stop=0x8024E85C)
        self.assertEqual(a.m.cpu.reg_read(gpr(30)), 32)
        a.m.install_hook(0x8024E438, 0x80612000)
        a.m.install_hook(0x8024CFFC, 0x80614000)
        cursor = 0x8050A000
        for event, row, scroll in ((32, 1, 31), (39, 8, 31), (3, 0, 3), (0, 0, 0)):
            a.m.call(0x8024E420, cursor, event)
            self.assertEqual((a.m.cpu.mem_read(cursor, 1)[0], a.word(cursor + 4)), (row, scroll))


if __name__ == '__main__':
    unittest.main(verbosity=2)
