"""Exercise the independently versioned score-region preference extension."""
from pathlib import Path
import struct
import unittest
import test_settings as fixtures
from test_settings import Machine, RECORD, ROOT

EXT = 0x8045A6C0 + 0x1AE0
# Techchase. Player Distance (index 10) gained Random (T10), its top bit in word
# 9's spare bit 15; Player Side (index 11, T10) is byte 50 bits 3-4. CPU
# Followup Action (index 7, T10) was Spotdodge Punish's word 9 bit 14, still its
# low bit; its high bits are word 80's bits 4-5, so an older record reads only
# the low bit.
COUNTS = (10, 2, 2, 3, 3, 3, 4, 6, 8, 4, 5, 3)
DEFAULTS = (0, 0, 1, 0, 0, 0, 0, 0, 7, 0, 0, 0)
TECH_FOLLOWUP, TECH_DISTANCE, TECH_SIDE = 7, 10, 11
LEDGE_COUNTS = (4, 2, 7, 15, 5, 8, 33, 12, 3, 3)
LEDGE_DEFAULTS = (0, 0, 0, 0, 1, 7, 0, 0, 2, 0)
PS_COUNTS = (4,61,61,5,2,4,2,2,2,2)  # Word 16's rows (the height's 3 bits hold 0 to 4 in every version).
PS_DEFAULTS = (0,0,20,0,0,0,1,1,0,1)
# Powershield's Samus Pattern (T11, no version bump) is word 84 (version 25) bits 29-30:
# Short Hop (stored 0, the default), Platform, Random.
PS_PATTERN, PS_PATTERNS, PS_PATTERN_SHIFT = 10, 3, 29
# Laser Height became a range (T11): 10 values, its top bit word 88's bit 31.
# Laser Pattern (T11) is word 88 bits 28-30 (Short Hop stored 0, 7 values) and
# Falco Position (T11) word 80 bits 0-2 (Right stored 0, all 8 values choices).
PS_HEIGHT, PS_HEIGHTS, PS_LASER, PS_LASERS, PS_POSITION, PS_POSITIONS = 3, 10, 11, 7, 12, 8
PS_LASER_SHIFT, PS_HEIGHT_TOP = 28, 31
SHIELD_DEFAULT_BYTES = bytes.fromhex("00000100")
SHIELD_FIELDS = ((33,(17,4,2,2,2),(0,0,0,0,0)), (34,(15,5,2,4,2),(0,0,1,0,0)))
PS_DEFAULT_BYTES = bytes.fromhex("0014B000")
CURRENT, PAYLOAD = 29, 84  # TM_EXTENSION_VERSION, TM_EXTENSION_SIZE - 8
HEADER = b'TYEX\x1D\x54\xA5\x5A'
# Event name colors (T11, version 27): a nibble per color slot, low nibble
# first, in the 32 bytes below the record, score slots 20..27. 0 is Default.
EVENT_COLOR, EVENT_COLOR_SLOT, EVENT_NAME_COLOR = 57, 58, 59
COLORS, COLOR_SLOTS = 32, 64
# The global flags word (T11, version 28): the 4 bytes below the colors, score
# slot 19. Threat Lines (Opps) (TM_FLAG_THREAT_LINES, a flag) is its byte 0 bit 0,
# Threat Lines (You) (TM_FLAG_THREAT_LINES_YOU, T11, no version bump) bit 1,
# Escape ICs Grab's Escape DI (TM_FLAG_ESCAPE_IC_DI, T11, no version bump) bit 2,
# the powershield events' Strict Powershield OSD (TM_FLAG_STRICT_POWERSHIELD_OSD,
# T11, no version bump) bit 3, Hitbox Trails Behind (TM_FLAG_TRAILS_BEHIND,
# T11, no version bump) bit 4, Full Charge B Moves (TM_FLAG_FULL_CHARGE, T11,
# no version bump) bit 5, and Hop Peak Lines (You) and Up-B Overlay (You)
# (TM_FLAG_HOP_LINES_YOU, TM_FLAG_UPB_OVERLAY_YOU, T11, no version bump) bits 6 and 7.
GLOBALS, THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI, STRICT_POWERSHIELD_OSD = 4, 18, 19, 20, 21
TRAILS_BEHIND, FULL_CHARGE = 22, 23
# The second global word (T11, version 29): the 4 bytes below the global flags, score slot
# 18. Powershield Training's CPU Hop Peak Lines (TM_PS_CPU_LINES, index 13 of field 31) is
# its byte 0 bits 0-3, stored as itself: Off (0) or a line color plus one, every value a
# choice. CPU Vulnerability (TM_PS_CPU_VULN, index 14, T11, no version bump) is bits 4-5 the
# same way: Off (0), On 0f, On 4f, On 8f. Powershield Bubble (TM_PS_BUBBLE, index 15, T11, no
# version bump) is byte 1's bits 0-3, Off or a line color plus one as the lines are, but
# stored as its distance from its default, Gray (13, TM_PS_BUBBLE_DEFAULT), mod 16, so the
# word's zeros and a save without the word read Gray. BELOW is every byte the record owns
# below it.
GLOBALS2, PS_CPU_LINES, PS_CPU_LINES_COUNT = 4, 13, 16
PS_CPU_VULN, PS_CPU_VULN_COUNT = 14, 4
PS_BUBBLE, PS_BUBBLE_COUNT, PS_BUBBLE_DEFAULT = 15, 16, 13
BELOW = COLORS + GLOBALS + GLOBALS2
HOP_LINES_YOU, UPB_OVERLAY_YOU = 24, 25
HOP_LINES_YOU_ROW, UPB_OVERLAY_YOU_ROW = 50, 51  # Their logical editor rows.
# The line colors (TM_SETTING_LINE_COLOR, T11), by TMLine: the double jump's, the dash's, the
# wavedash's and the platform drop's in the global flags word's byte 1 low nibble, byte 1 high
# nibble, byte 2 low nibble and byte 2 high nibble, each its distance from its default; the hops'
# are Target Practice's colors.
LINE_COLOR = 60
LINE_DOUBLE_JUMP, LINE_FULL_HOP, LINE_SHORT_HOP, LINE_DASH, LINE_WAVEDASH, LINE_DROP = range(6)
LINES = 6
# Red, Gray, Sky Blue, Teal, Lavender, Blue: TM_COLOR_* - TM_COLOR_WHITE.
LINE_DEFAULTS = (1, 12, 13, 10, 14, 3)
# Bytes 52..63 appended by version 18: Edgeguard's three words at their defaults
# (Custom Hit Strength 100-120 / 45-60 / 50-80%, player 0%, Normal, and each
# CPU's default recovery toggles).
EDGEGUARD = 39  # TM_SETTING_EDGEGUARD
LOW_LASER = 30  # TM_SETTING_LOW_LASER
LOW_LASER_LOW_LINE = 4  # TM_LOW_LASER_LOW_LINE: word 12 bit 15.
# Recovery masks: Fox, Falco, Sheik, Falcon, Marth, then (word 64, version 19)
# Yoshi, Peach, Luigi, Dr. Mario, Ice Climbers, Jigglypuff, Samus. Then Player
# Position (At Ledge / Close / Halfway / Mid Stage) in word 60's spare bits 30-31,
# Camera (Normal / Half Zoomed Out / Zoomed Out) in word 56's spare bit 30, Side (Random / Left /
# Right) in word 20's spare bits 24-25, Fox's and Falco's side-B rows after
# their first six in word 68's spare bits 19-23 and 24-28, and Knockback
# Distance, stored plus 1 so 0 is a save from before it, in bits 29-31. Then
# word 72's spare bits: Firefox and Firebird To Ledge in 10 and 11, and Luigi's
# Up B Sweetspot and Backflip Jump Sweetspot in 12-13. Then the Player and CPU
# Up-B Overlays (T10) in word 12's retired bits 16-17, owned from version 24.
EDGEGUARD_COUNTS = (301, 301, 91, 91, 999, 1000, 1000, 7, 64, 64, 64, 32, 16, 32, 32, 32, 32, 8, 16, 32, 4, 3, 3, 32, 32, 6, 2, 2, 4,
                    2, 2)
EDGEGUARD_DEFAULTS = (100, 120, 45, 60, 0, 50, 80, 1, 1, 1, 7, 3, 3, 7, 7, 7, 3, 3, 15, 15, 1, 0, 0, 0, 0, 0, 0, 0, 0,
                      0, 0)
EG_COUNT = len(EDGEGUARD_COUNTS)
EG_FIRST_NEW = 13  # TM_EG_RECOVERY_YOSHI: the first index added after version 18
EG_POSITION = 20  # TM_EG_PLAYER_POSITION
EG_CAMERA = 21  # TM_EG_CAMERA
# Its choices in menu order. Zoomed Out keeps the stored 1 it had in word 56 bit 30; Half Zoomed Out
# (T11, no version bump) is stored as 2, its top bit the global flags word's byte 3 bit 2.
EG_CAMERA_HALF, EG_CAMERA_ZOOMED_OUT = 1, 2
EG_SIDE = 22  # TM_EG_SIDE
EG_FOX_SIDEB, EG_FALCO_SIDEB = 23, 24  # TM_EG_RECOVERY_FOX_SIDEB, TM_EG_RECOVERY_FALCO_SIDEB
EG_KB_DISTANCE = 25  # TM_EG_KB_DISTANCE
EG_FOX_UPB, EG_FALCO_UPB, EG_LUIGI2 = 26, 27, 28  # TM_EG_RECOVERY_FOX_UPB, _FALCO_UPB, _LUIGI2
EG_UPB_PLAYER, EG_UPB_CPU = 29, 30  # TM_EG_UPB_OVERLAY_PLAYER, _CPU: word 12 bits 16 and 17.
EDGEGUARD_BYTES = bytes.fromhex('64f0b47800c800050982630c')
EDGEGUARD2_BYTES = bytes.fromhex('e79cb17f')
# Word 68, appended by version 20: 2v1 Grab Punish (Random, Random, 60%, Medium
# Mash, Random, Release Hit = Success stored inverted so clear is On) in bits
# 0-13 and Up-B Sweetspot (Line Guides On, Tipper, Normal) in bits 16-18. Its
# B0XX Angles (T10, Off) is word 72's bit 28, with no version bump.
GRAB_PUNISH = 42  # TM_SETTING_GRAB_PUNISH
UPB_SWEETSPOT = 43  # TM_SETTING_UPB_SWEETSPOT
# Its menu rows, with Teammate Percent in byte 50's top bits, then your team in
# word 68's bits 14-15 and the enemy's in word 20's bits 30-31. Enemy Percent,
# Teammate Percent and CPU Mashing keep their top bits in bytes 34 and 35.
# P3's and P4's last characters follow, in word 72: 0 none yet, else ID + 1.
# Mash Out Release (T11, Ground / Air / Random, Ground stored as 0) is word 84's
# bit 31, with its top bit word 80's bit 31, with no version bump.
GRAB_PUNISH_COUNTS = (8, 8, 11, 11, 6, 3, 2, 3, 3, 27, 27, 3)
GRAB_PUNISH_DEFAULTS = (0, 0, 3, 0, 2, 0, 1, 0, 0, 0, 0, 0)
GP_PERCENT, GP_MATE_PERCENT, GP_MASH, GP_RELEASE_HITS, GP_YOUR_TEAM, GP_ENEMY_TEAM = 2, 3, 4, 6, 7, 8
GP_P3_CHARACTER, GP_P4_CHARACTER, GP_MASH_RELEASE = 9, 10, 11
LEDGEGRAB_RESET = 46  # TM_SETTING_LEDGEGRAB_RESET
# Passing Practice CPU Partner (T10) takes word 72's spare bits 14-27, 29 and 30 with no
# version bump: Teammate Aerial (Back Air), Enemy Percent (40%), Percent Mode
# (Frozen %), Reset If Hitstun Ends (Off), Distance (Medium), Your Side (Left)
# and Your Facing (Toward), each stored as its distance from its default, so
# the zeros every migration to 21 left there read as the defaults.
PASSING = 48  # TM_SETTING_PASSING
PASSING_COUNTS, PASSING_DEFAULTS = (5, 21, 2, 2, 5, 3, 2), (2, 4, 0, 0, 2, 0, 0)
PASSING_HITSTUN, PASSING_FACING = 3, 6
# (shift, width) in word 72, in menu order.
PASSING_FIELDS = ((14, 3), (17, 5), (22, 1), (29, 1), (23, 3), (26, 2), (30, 1))
PASSING_MASK = 0x3FFF << 14 | 3 << 29
# Passing Practice Co-op (T11) takes word 88's spare bits 18-27 with no version bump:
# P1 Side (Left), each player's Facing (Toward), Enemy Spot (Middle), Enemy
# Height (Low) and Friendly Fire (On), each stored as its distance from its
# default, so the zeros every migration to 26 left there read as the defaults.
COOP = 56  # TM_SETTING_COOP_PASSING
COOP_COUNTS, COOP_DEFAULTS = (3, 2, 2, 5, 4, 2), (0, 0, 0, 2, 0, 1)
COOP_FIELDS = ((18, 2), (20, 1), (21, 1), (22, 3), (25, 2), (27, 1))  # (shift, width) in word 88, in menu order.
COOP_MASK = 0x3FF << 18
UPB_COUNTS, UPB_DEFAULTS = (2, 2, 3, 2, 2), (1, 0, 0, 0, 0)
# TMUpBSweetspotPreference. Landing Line (T10) was appended, in word 80 bit 28,
# though the menu lists it third.
UPB_B0XX, UPB_MARTH, UPB_CAMERA, UPB_LANDING = 1, 2, 3, 4
MARTH_FSMASH, MARTH_DTILT, MARTH_OFF = 0, 1, 2
EVENT_MENU_BYTES = bytes.fromhex('c0040100')
# Word 76, appended by version 22 (T10): Escape Samus Up-B (Your Position,
# Distance, Samus Side, Your Percent) in bits 0-10 and Escape ICs Grab (Your
# Percent) in bits 11-15, each stored as its distance from its default, so the
# defaults (Ground, Side, Random, 0%; 0%) are all zeros. Escape Samus's Goal
# (Escape / Punish), added after, is bit 31, Escape stored as 0.
ESCAPE_SAMUS, ESCAPE_IC = 49, 50  # TM_SETTING_ESCAPE_SAMUS, TM_SETTING_ESCAPE_IC
ESCAPE_SAMUS_COUNTS, ESCAPE_SAMUS_DEFAULTS = (3, 4, 3, 21, 2), (0, 1, 0, 0, 0)
ESCAPE_SAMUS_FIELDS = ((0, 2), (2, 2), (4, 2), (6, 5), (31, 1))  # (shift, width) in word 76, in menu order.
ESCAPE_IC_COUNTS, ESCAPE_IC_DEFAULTS, ESCAPE_IC_FIELDS = (21,), (0,), ((11, 5),)  # Word 76's rows.
# Escape ICs Grab's Handoff (T11, no version bump) is word 84 (version 25) bits 13-15, stored as
# itself: None, the default, is 0, and values past the choices read as None.
ESCAPE_IC_HANDOFF, ESCAPE_IC_HANDOFFS, ESCAPE_IC_HANDOFF_SHIFT = 1, 2, 13
# Its Handoff Precision (T11, no version bump) is the global flags word's byte 3 bits 0-1, stored
# as itself: Perfect, the default, is 0, and every 2-bit value is a choice.
ESCAPE_IC_PRECISION, ESCAPE_IC_PRECISIONS = 2, 4
ESCAPE_MASK = 0x8000FFFF  # Bits 16-30 are Grabs-ercise's.
# Grabs-ercise (T10) in word 76's spare bits 16-28, no version bump: its timed
# best (7 bits), Free Practice, the four movements and Fighter Collision, each
# stored as its distance from its default, so word 76's zeros read as no best,
# timed runs, every movement on and collision off.
GRABS = 51  # TM_SETTING_GRABERCISE
# In menu order: best, Free Practice, Success Criteria, CPU Percent, Standing
# CPU, Walk, Run, Traveling, Full and Half Dash Dance, Rolling, Fighter
# Collision. The in-place dances came later (word 76 bits 29-30), then Standing
# CPU, with no room left in word 76, in byte 51's bits 3-4 (bits 27-28 of the
# word at 48), then Success Criteria in bit 22, the 7-bit best's top bit before
# T10 shipped, then CPU Percent (Random, 0% to 120%) in word 80, which version
# 23 appends, then CPU Movement (Random, Still Only, Moving Only), appended
# after Fighter Collision, in word 80 bits 7-8, then CPU DI (T11: None,
# Random), appended after that, in word 84 (version 25) bits 16-17, above
# Escape ICs Grab's Handoff, None stored as 0, then Late Frames OSD (T11, On by
# default), in bit 18, On stored as 0. CPU DI switched to the Training Lab's
# five choices (T11), with bit 19 as its top bit, then took Ambiguous Only and
# Ambiguous Mixup (T11), appended, in its spare 5 and 6, and Smash DI
# Amount, Smash DI Direction and ASDI were appended in bits 20-28, each 0 by
# default. CPU Percent became CPU Percent Min and Max (T11, version 26), 0% to 256%
# each, in word 88 (the score slot Ledgechase never used) bits 0-8 and 9-17,
# stored as their distances from 0% and 120%. The old row, index 3, is retired:
# it reads 0 and takes no writes (count 0), and migrating to version 26 turns
# its word 80 bits 0-3 (Random, then 0% to 120% in tens) into the range.
# (offset, shift, width), and CPU DI's top bit.
# Standing CPU (Stand, Shield, Random) took Spotdodge (T11), appended, in its spare 3.
GRABS_COUNTS = (64, 2, 2, 0, 4, 2, 2, 2, 2, 2, 2, 2, 3, 7, 2, 8, 8, 7, 257, 257)
GRABS_DEFAULTS = (0, 0, 0, 0, 2, 1, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 0, 120)
GRABS_FIELDS = ((76, 16, 6), (76, 23, 1), (76, 22, 1), None, (48, 27, 2), (76, 24, 1), (76, 25, 1),
                (76, 26, 1), (76, 29, 1), (76, 30, 1), (76, 27, 1), (76, 28, 1), (80, 7, 2), (84, 16, 2), (84, 18, 1),
                (84, 20, 3), (84, 23, 3), (84, 26, 3), (88, 0, 9), (88, 9, 9))
GRABS_SUCCESS, GRABS_OLD_PERCENT, GRABS_STANDING, GRABS_WALK, GRABS_MOVEMENT, GRABS_DI = 2, 3, 4, 5, 12, 13
GRABS_PERCENT_MIN, GRABS_PERCENT_MAX = 18, 19
GRABS_STAND, GRABS_SHIELD, GRABS_STAND_RANDOM, GRABS_SPOTDODGE = range(4)  # Standing CPU's values.


def grabs_stored(index, value):
    """A Grabs-ercise row's stored bits: its distance from its default, but
    Standing CPU keeps T10's three choices' distances among themselves (0
    Random, 1 Stand, 2 Shield) and stores the appended Spotdodge as 3."""
    if index == GRABS_STANDING:
        return 3 if value == GRABS_SPOTDODGE else (value + 3 - GRABS_STAND_RANDOM) % 3
    count = GRABS_COUNTS[index]
    return (value + count - GRABS_DEFAULTS[index]) % count


def range_word(low, high):
    """Word 88 holding CPU Percent Min and Max, each stored as its distance from its default."""
    return low | (high + 257 - 120) % 257 << 9


def with_old_percent(old, choice=9):
    """A version 23 to 25 record's CPU Percent (word 80 bits 0-3), 9 being 80%."""
    old[80] = old[80] & 0xF0 | choice
    return old
GRABS_LATE_OSD, GRABS_SDI_AMOUNT, GRABS_SDI_DIR, GRABS_ASDI = 14, 15, 16, 17
GRABS_DIS, GRABS_DI_SHIFT, GRABS_LATE_OSD_SHIFT, GRABS_DI_TOP_SHIFT = 7, 16, 18, 19
GRABS_DI_NATURAL, GRABS_DI_RANDOM = 1, 4  # CPU DI's old Random, a way of eight, and the Training Lab's Random.
GRABS_TOP_BITS = {GRABS_DI: (84, GRABS_DI_TOP_SHIFT)}  # Each split row's top bit: (offset, bit).
# Target Practice (T10): its timed best (8 bits), Free Practice and SH Double
# Lasers in word 80 bits 10-17, 18 and 19, and Hop Peak Lines, appended, in bit
# 29, each stored as itself. FH Multi Lasers, appended after (Off, All Combos and
# five combos), is word 12's retired bits 6-8, which version 24 claims. Double
# Jump Height, appended after that, is word 80 bit 30, stored as itself. The
# Hop Peak Lines' colors, appended after that, are word 84 (version 25) bits 0-3
# and 4-7, each stored as its distance from its default (Sky Blue, Gray), and
# Target Pointers, appended after them, bit 8, the same way: On, its default,
# is 0. Lowest Laser Lines, appended after that, is bits 9-12: Off (0, its
# default) or a line color plus one, stored as itself.
TARGETS = 53  # TM_SETTING_TARGETS
TARGETS_LINES, TARGETS_FULL_HOP, TARGETS_DOUBLE_JUMP = 3, 4, 5  # TM_TARGETS_LINES, _FULL_HOP, _DOUBLE_JUMP
TARGETS_SH_COLOR, TARGETS_FH_COLOR, TARGETS_POINTERS = 6, 7, 8  # TM_TARGETS_SH_COLOR, _FH_COLOR, _POINTERS
TARGETS_LOW_LINE = 9  # TM_TARGETS_LOW_LINE
TARGETS_FH_COUNT, TARGETS_COLORS, TARGETS_LOW_LINES = 7, 15, 16
SKY_BLUE, GRAY = 13, 12  # In the OSD palette, less Off: the colors' defaults.
TARGETS_DEFAULTS = (0, 0, 0, 0, 0, 0, SKY_BLUE, GRAY, 1, 0)
TARGETS_COUNT = len(TARGETS_DEFAULTS)  # The record's rows.
# Target Size (Single) and Target Size (Combo) (T11, no version bump), appended after them, are the
# global flags word's byte 3 bits 3-4 and 5-6: Tiny (0), Small (1) or Actual Size (2), each stored
# as its distance from its default (Tiny, Small), so the word's zeros read as those and a 3 as the
# default.
TARGETS_SIZE, TARGETS_COMBO_SIZE, TARGETS_PREF_COUNT = 10, 11, 12
TARGETS_SIZES, TARGETS_SIZE_DEFAULTS = 3, (0, 1)
GLOBAL_TARGET_SIZES = ((TARGETS, TARGETS_SIZE), (TARGETS, TARGETS_COMBO_SIZE))  # In the global flags word.
# Word 12's six retired bits: Ledgechase's preset (6-8) and action (15-17) in
# versions 2-8. Every migration to version 24 zeroes them.
RETIRED_LEDGE_BITS = 7 << 6 | 7 << 15
# All Events (Alphabetized) (T10): page 4. Word 80 bit 21 is 1 while it's the
# page shown, and bits 22-27 are its cursor; byte 5 keeps the categorized page
# and its cursor underneath.
EVENT_PAGE, EVENT_SELECTION, EVENT_LIST = 2, 26, 54  # EVENT_LIST is TM_SETTING_EVENT_LIST.
ALL_EVENTS = 4  # TM_EVENT_PAGE_ALL
# Bytes 24..87 appended by versions 15 to 25: one color nibble per OSD (all
# original colors), Low Laser's byte 35, the Fixed Grid cells (all Auto), the
# human/CPU costumes (Default), the Edgeguard defaults, the event menus, the
# team select's characters (none yet), the escape events' menus,
# Grabs-ercise's CPU Percent (Random) and Target Practice's line colors (Sky
# Blue and Gray, stored as 0).
COLOR_BYTES = bytes(28) + EDGEGUARD_BYTES + EDGEGUARD2_BYTES + EVENT_MENU_BYTES + bytes(4) + bytes(4) + bytes(4) + bytes(4) + bytes(4)
RANDALL = 0x08  # Byte 8 bit 3, claimed by version 13 and cleared by older migrations.
ATTACK = 0x70  # Byte 8 bits 4-6: Act OoAttack palette, claimed by version 14.
NEW_BITS = RANDALL | ATTACK  # Padding that pre-13 records never owned.
TIMERS = 0x80  # Byte 8 bit 7: Don't Reset Timers, flag 10 (TM_FLAG_DONT_RESET_TIMERS), no version bump.

def upgraded(raw):
    value = bytearray(raw)
    value[4:6] = bytes((CURRENT,PAYLOAD))
    value[16:20] = PS_DEFAULT_BYTES
    value[20:24] = SHIELD_DEFAULT_BYTES
    value[24:OWNED_SIZE] = COLOR_BYTES
    preset = (int.from_bytes(value[12:16], 'little') >> 6) & 7
    value[19] = preset if preset < 7 else 0
    value[12:16] = (int.from_bytes(value[12:16], 'little') & ~RETIRED_LEDGE_BITS).to_bytes(4, 'little')
    value[14] = (value[14] & 0x3F) | 0x80
    value[15] &= 0x3F
    value[8] &= ~NEW_BITS
    return bytes(value)

FIELDS = ((27, COUNTS, DEFAULTS), (28, LEDGE_COUNTS, LEDGE_DEFAULTS), (29, (2,2), (0,0)), (30, (2,2,10,5), (1,0,0,0)), (31, PS_COUNTS, PS_DEFAULTS))
REGION_SIZE, OWNED_SIZE = 92, 92  # Slot 50 joined the region in version 26 (T11).
# Under Fire's Lava Overlay (index 2) and Remove Fleshy Pillars (index 3) live outside
# FIELDS' tables: word 20 and word 9. Low Laser's Lowest Laser Lines (index 4) is word 12's
# bit 15, which only version 24 and later records own, so the old-version migrations
# FIELDS drives can't keep it; its own tests cover it. Powershield's Samus Pattern (index
# 10) is word 84's, which only version 25 records own, the same way.
PREF_COUNTS = {29: 4, LOW_LASER: 5, 31: PS_BUBBLE + 1}
# Rows whose values go past what FIELDS' old-version tests can store: Powershield's height range.
TRUE_COUNTS = {(31, PS_HEIGHT): PS_HEIGHTS}
GRID = 37  # TM_SETTING_GRID_CELL: 22 five-bit cells in bytes 36..49.
COSTUME = 38  # TM_SETTING_COSTUME: human byte 50, CPU byte 51.
EGGS_COUNTER = 44  # TM_SETTING_EGGS_COUNTER: byte 51's top three bits.
EGGS_SPAWN = 45  # TM_SETTING_EGGS_SPAWN: byte 49's top two bits.
LEDGEGRAB_RESET = 46  # TM_SETTING_LEDGEGRAB_RESET: byte 34 bits 4-5.
RESET_INSTANT, RESET_SHORT, RESET_LINGER = 0, 1, 2
SWEETSPOT_DJ = 40  # TM_SETTING_SWEETSPOT_DJ: word 20 bit 22.
SWEETSPOT = 41  # TM_SETTING_SWEETSPOT: Success Criteria word 20 bit 26, Knockback bits 27-29.
SWEETSPOT_MARTH = 2  # TM_SWEETSPOT_MARTH: word 72 bit 31, 0 Down Tilt (the default) / 1 Off.
BLAST_ZONES = 11  # TM_FLAG_BLAST_ZONES, a flag (field 11): word 20 bit 23, no version bump.
STOPLIGHT = 12  # TM_FLAG_INVINCIBILITY_ENDING, a flag (field 11): word 80 bit 6, no version bump.
DEBUG_OFF = 13  # TM_FLAG_DEBUG_CONSOLE_OFF, a flag (field 11): word 80 bit 9 (byte 81 bit 1), no version bump.
RANDALL_TIMER = 14  # TM_FLAG_RANDALL_TIMER, a flag (field 11): word 80 bit 20 (byte 82 bit 4), no version bump.
# TM_FLAG_TRAILS_TRANSLUCENT (T11), a flag: word 80 bit 3 (byte 80 bit 3), no version bump. Its
# row, Hitbox Trails See-Thru, is native row 39. The rows it replaced, Translucent Very Fast
# and Instant, left retired flags that read 0 and take no writes.
TRAILS_TRANSLUCENT, RETIRED_TRANSLUCENT = 15, (16, 17)

class ExtensionTests(unittest.TestCase):
    def setUp(self):
        self.m = Machine()
        self.m.init()
        # Canaries from score slot 17, below the second global word (slot 18), the
        # global flags (slot 19) and the event name colors (slots 20..27), through slot 51.
        self.m.cpu.mem_write(EXT - BELOW - 4, b'\xA5' * (BELOW + 100))
        self.m.call('TestClearDirty')

    def test_randall_overlay_flag_lives_in_extension_byte_eight_bit_three(self):
        m = self.m
        core = m.record()
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)
        m.call('Settings_Set', 14, 30, 5)  # A-Smash palette shares byte 8.
        m.call('Settings_Set', 11, 9, 1)
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        self.assertEqual(m.cpu.mem_read(EXT + 8, 1)[0] & 0x0F, RANDALL | 5)
        self.assertEqual(m.call('Settings_Get', 14, 30), 5)
        self.assertEqual(m.record(), core)  # The full core record has no room; it is untouched.
        m.call('Settings_Set', 11, 9, 2)  # Out of range is ignored.
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        m.call('Settings_Set', 11, 9, 0)
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)
        self.assertEqual(m.call('Settings_Get', 14, 30), 5)

    def test_dont_reset_timers_flag_lives_in_extension_byte_eight_bit_seven(self):
        m = self.m
        core = m.record()
        self.assertEqual(m.call('Settings_Get', 11, 10), 0)  # Default Off: savestates rewind the clock.
        m.call('Settings_Set', 14, 30, 5)  # Every other byte-8 field is set first.
        m.call('Settings_Set', 11, 9, 1)
        m.call('Settings_Set', 14, 27, 6)
        m.call('Settings_Set', 11, 10, 1)
        self.assertEqual(m.call('Settings_Get', 11, 10), 1)
        self.assertEqual(m.cpu.mem_read(EXT + 8, 1)[0], TIMERS | (6 << 4) | RANDALL | 5)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, 8)), HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        m.call('Settings_Set', 11, 10, 2)  # Out of range is ignored.
        self.assertEqual(m.call('Settings_Get', 11, 10), 1)
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, bytes(m.cpu.mem_read(EXT, OWNED_SIZE)))
        self.assertEqual(fresh.call('Settings_Get', 11, 10), 1)
        m.call('Settings_Set', 11, 10, 0)
        self.assertEqual(m.call('Settings_Get', 11, 10), 0)
        self.assertEqual(m.cpu.mem_read(EXT + 8, 1)[0], (6 << 4) | RANDALL | 5)
        self.assertEqual((m.call('Settings_Get', 14, 30), m.call('Settings_Get', 11, 9), m.call('Settings_Get', 14, 27)), (5, 1, 6))

    def test_version_12_padding_never_turns_randall_on(self):
        m = self.m
        m.call('Settings_Set', 31, 0, 1)  # Create a current extension.
        old = bytearray(m.cpu.mem_read(EXT, OWNED_SIZE))
        old[4:6] = bytes((12,16)); old[8] |= RANDALL
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)
        m.call('Settings_Set', 14, 30, 2)  # First edit migrates to version 13.
        after = bytes(m.cpu.mem_read(EXT, OWNED_SIZE))
        expected = bytearray(old); expected[4:6] = bytes((CURRENT,PAYLOAD)); expected[8] = (old[8] & ~(NEW_BITS | 7)) | 2
        self.assertEqual(after, bytes(expected))
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)

    def test_act_oo_attack_palette_lives_in_extension_byte_eight_bits_four_to_six(self):
        m = self.m
        core = m.record()
        self.assertEqual(m.call('Settings_Get', 14, 27), 0)  # New OSDs default Off.
        self.assertEqual(m.call('Settings_Get', 0, 0) & (1 << 27), 0)
        m.call('Settings_Set', 14, 30, 5)
        m.call('Settings_Set', 11, 9, 1)
        m.call('Settings_Set', 14, 27, 6)
        self.assertEqual(m.call('Settings_Get', 14, 27), 6)
        self.assertEqual(m.cpu.mem_read(EXT + 8, 1)[0], (6 << 4) | RANDALL | 5)
        self.assertEqual((m.call('Settings_Get', 14, 30), m.call('Settings_Get', 11, 9)), (5, 1))
        self.assertEqual(m.call('Settings_Get', 0, 0) & ((1 << 27) | (1 << 30)), (1 << 27) | (1 << 30))
        self.assertEqual((m.call('Settings_Get', 15, 27), m.call('Settings_Get', 16, 27)), (1, 1))
        self.assertEqual(m.record(), core)  # Neither the palette nor the enable touch the core record.
        m.call('Settings_Set', 14, 27, 16)  # Out of range is ignored.
        self.assertEqual(m.call('Settings_Get', 14, 27), 6)
        m.call('Settings_Set', 16, 27, 0)  # Native row Off, then On restores White.
        self.assertEqual(m.call('Settings_Get', 14, 27), 0)
        m.call('Settings_Set', 16, 27, 1)
        self.assertEqual(m.call('Settings_Get', 14, 27), 1)
        m.call('Settings_Set', 0, 0, m.call('Settings_Get', 0, 0) & ~(1 << 27))  # Whole-mask writes too.
        self.assertEqual(m.call('Settings_Get', 14, 27), 0)
        self.assertEqual((m.call('Settings_Get', 14, 30), m.call('Settings_Get', 11, 9)), (5, 1))
        self.assertEqual(m.record()[:4], core[:4])

    def test_version_13_keeps_randall_and_never_turns_act_oo_attack_on(self):
        m = self.m
        m.call('Settings_Set', 31, 0, 1)  # Create a current extension.
        old = bytearray(m.cpu.mem_read(EXT, OWNED_SIZE))
        old[4:6] = bytes((13,16)); old[8] = (old[8] & ~0x7F) | ATTACK | RANDALL | 3
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', 14, 27), 0)
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        self.assertEqual(m.call('Settings_Get', 14, 30), 3)
        m.call('Settings_Set', 14, 27, 2)  # First edit migrates to version 14.
        expected = bytearray(old); expected[4:6] = bytes((CURRENT,PAYLOAD)); expected[8] = (old[8] & ~ATTACK) | (2 << 4)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, OWNED_SIZE)), bytes(expected))
        self.assertEqual((m.call('Settings_Get', 14, 27), m.call('Settings_Get', 11, 9)), (2, 1))

    def test_act_oo_attack_editor_row_cycles_its_extension_palette(self):
        m = self.m
        fixtures.open_editor(m)
        row = fixtures.editor_row(27)[1]
        for expected in (1, 2):
            m.call('TestEditorInput', fixtures.MENU_A, row)
            self.assertEqual(m.call('Settings_Get', 14, 27), expected)
        m.call('TestEditorInput', fixtures.MENU_B, row)
        self.assertEqual(m.call('Settings_Get', 14, 27), 1)
        m.call('TestEditorAnimate', row)
        m.call('TestSettingsEditorWrite', fixtures.PHYSICAL[row], m.call('TestEditorCache', row))
        self.assertEqual(m.call('Settings_Get', 14, 27), 1)  # Native exit keeps the chosen palette.

    def test_new_colors_use_nibbles_by_category_and_keep_a_close_original_color(self):
        m = self.m
        core = bytearray(m.record())
        fallback = (5, 7, 7, 6, 3, 1, 4, 7)  # Orange..Lavender -> nearest original color.
        for slot, id in enumerate(fixtures.IDS + [30, 27]):
            color = 8 + slot % 8
            m.call('Settings_Set', 14, id, color)
            self.assertEqual(m.call('Settings_Get', 14, id), color)
            self.assertEqual(m.call('Settings_Get', 0, 0) >> id & 1, 1)
            nibble = m.cpu.mem_read(EXT + 24 + slot // 2, 1)[0] >> (slot & 1) * 4 & 15
            self.assertEqual(nibble, color - 7)
            if id < 30 and id != 27: self.assertEqual(m.read(14, id), fallback[color - 8])
        self.assertEqual(m.cpu.mem_read(EXT + 8, 1)[0] & 0x77, (fallback[4] << 4) | fallback[3])
        self.assertEqual(bytes(m.cpu.mem_read(EXT, 8)), HEADER)
        m.call('Settings_Set', 14, 20, 16)  # Out of range is ignored.
        self.assertEqual(m.call('Settings_Get', 14, 20), 8 + fixtures.IDS.index(20) % 8)
        m.call('Settings_Set', 14, 20, 3)  # An original color clears the nibble.
        self.assertEqual((m.call('Settings_Get', 14, 20), m.read(14, 20)), (3, 3))
        slot = fixtures.IDS.index(20)
        self.assertEqual(m.cpu.mem_read(EXT + 24 + slot // 2, 1)[0] >> (slot & 1) * 4 & 15, 0)
        # Off wins over a retained new color; turning the OSD back on restores it.
        m.call('Settings_Set', 14, 1, 14)
        m.call('Settings_Set', 15, 1, 0)
        self.assertEqual(m.call('Settings_Get', 14, 1), 0)
        m.call('Settings_Set', 15, 1, 1)
        self.assertEqual(m.call('Settings_Get', 14, 1), 14)
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, bytes(m.cpu.mem_read(EXT, REGION_SIZE)))
        self.assertEqual(fresh.call('Settings_Get', 14, 1), 14)
        self.assertEqual(fresh.call('Settings_Get', 14, 27), 8 + 20 % 8)

    def test_version_14_migration_keeps_every_byte_and_starts_all_original_colors(self):
        m = self.m
        m.call('Settings_Set', 14, 27, 4); m.call('Settings_Set', 11, 9, 1); m.call('Settings_Set', 14, 30, 6)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((14,16)); old[24:36] = b'\xFF' * 12  # Version 14 never owned these bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('Settings_Get', 14, id) for id in (27, 30)), (4, 6))
        self.assertEqual(m.call('Settings_Get', 14, 20), m.read(14, 20))  # Garbage is not a new color.
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        expected = bytearray(old); expected[4:6] = bytes((CURRENT,PAYLOAD)); expected[24:OWNED_SIZE] = COLOR_BYTES
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        m.cpu.mem_write(EXT + 24, b'\x9F')  # Invalid nibbles repair to the original color.
        for id in (0, 1): self.assertEqual(m.call('Settings_Get', 14, id), m.read(14, id))
        m.call('Settings_Get', 28, 0)  # Any extension access validates the record.
        self.assertEqual(m.cpu.mem_read(EXT + 24, 1)[0], 0)

    def test_version_15_migration_keeps_colors_and_low_laser_and_claims_only_grid_bytes(self):
        m = self.m
        m.call('Settings_Set', 14, 20, 12)  # Lime lives in a color nibble.
        m.call('Settings_Set', 30, 2, 9); m.call('Settings_Set', 30, 3, 4)  # Low Laser's byte 35.
        m.call('Settings_Set', 14, 27, 4); m.call('Settings_Set', 11, 9, 1)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((15, 28)); old[36:50] = b'\xFF' * 14  # Version 15 never owned these bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', GRID, 0), 0)  # Spare score bytes are not cells.
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[36:50] = bytes(14)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(tuple(m.call('Settings_Get', f, i) for f, i in ((14, 20), (30, 2), (30, 3), (14, 27), (11, 9))),
                         (12, 9, 4, 4, 1))

    def test_version_16_migration_keeps_every_byte_and_claims_only_costume_bytes(self):
        m = self.m
        m.call('Settings_Set', 14, 20, 12); m.call('Settings_Set', 30, 2, 9)
        m.call('Settings_Set', GRID, 3, 17); m.call('Settings_Set', GRID, 21, 30)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((16, 42)); old[50:72] = b'\x03' + b'\xFF' * 21  # Version 16 never owned these bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual((m.call('Settings_Get', COSTUME, 0), m.call('Settings_Get', COSTUME, 1)), (0, 0))
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[50:52] = bytes(2)
        expected[52:72] = EDGEGUARD_BYTES + EDGEGUARD2_BYTES + EVENT_MENU_BYTES
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(tuple(m.call('Settings_Get', f, i) for f, i in ((14, 20), (30, 2), (GRID, 3), (GRID, 21))),
                         (12, 9, 17, 30))

    def test_version_17_migration_keeps_every_byte_and_claims_only_edgeguard_bytes(self):
        m = self.m
        m.call('Settings_Set', 14, 20, 12); m.call('Settings_Set', GRID, 21, 30)
        m.call('Settings_Set', COSTUME, 0, 5); m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((17, 44)); old[52:72] = b'\x07' * 20  # Version 17 never owned these bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_COUNT)), EDGEGUARD_DEFAULTS)
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD))
        expected[52:72] = EDGEGUARD_BYTES + EDGEGUARD2_BYTES + EVENT_MENU_BYTES
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(tuple(m.call('Settings_Get', f, i) for f, i in ((14, 20), (GRID, 21), (COSTUME, 0), (COSTUME, 1))),
                         (12, 30, 5, 2))

    def test_version_18_migration_keeps_edgeguard_settings_and_claims_only_word_64(self):
        m = self.m
        customized = (150, 200, 30, 80, 120, 20, 300, 4, 33, 2, 63, 31, 15)
        for index, value in enumerate(customized):
            m.call('Settings_Set', EDGEGUARD, index, value)
        m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((18, 56)); old[64:72] = bytes(8)  # Version 18 never owned words 64 and 68.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_COUNT)),
                         customized + EDGEGUARD_DEFAULTS[EG_FIRST_NEW:])
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[64:72] = EDGEGUARD2_BYTES + EVENT_MENU_BYTES
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(m.call('Settings_Get', COSTUME, 1), 2)

    def test_version_18_records_read_new_recovery_defaults_without_writing(self):
        m = self.m
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((18, 56)); old[64:68] = b'\xFF' * 4  # Spare score bytes are not masks.
        m.cpu.mem_write(EXT, bytes(old))
        values = [m.call('TMExtension_Read', EXT, EDGEGUARD, i) for i in range(EG_FIRST_NEW, EG_COUNT)]
        self.assertEqual(tuple(values), EDGEGUARD_DEFAULTS[EG_FIRST_NEW:])
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_version_19_migration_keeps_every_byte_and_claims_only_word_68(self):
        m = self.m
        m.call('Settings_Set', EDGEGUARD, 19, 9)  # Samus, the end of word 64.
        m.call('Settings_Set', EDGEGUARD, EG_POSITION, 3); m.call('Settings_Set', EDGEGUARD, EG_SIDE, 2)
        m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((19, 60)); old[68:72] = b'\xFF' * 4  # Version 19 never owned word 68.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in range(len(GRAB_PUNISH_COUNTS))),
                         GRAB_PUNISH_DEFAULTS)
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[68:72] = EVENT_MENU_BYTES
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in (19, EG_POSITION, EG_SIDE)), (9, 3, 2))
        self.assertEqual(m.call('Settings_Get', COSTUME, 1), 2)

    def test_version_19_records_read_event_menu_defaults_without_writing(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        for spare in (bytes(4), b'\xFF' * 4):  # Spare score bytes are not menu choices.
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((19, 60)); old[68:72] = spare
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(tuple(m.call('TMExtension_Read', EXT, GRAB_PUNISH, i) for i in range(len(GRAB_PUNISH_COUNTS))),
                             GRAB_PUNISH_DEFAULTS)
            self.assertEqual(tuple(m.call('TMExtension_Read', EXT, UPB_SWEETSPOT, i) for i in range(len(UPB_COUNTS))),
                             UPB_DEFAULTS)
            self.assertEqual(tuple(m.call('TMExtension_Read', EXT, EDGEGUARD, i) for i in (EG_FOX_SIDEB, EG_FALCO_SIDEB, EG_KB_DISTANCE)),
                             (0, 0, 0))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def version_20_record(self):
        # What a save from before the team select's word holds: real choices in
        # the event menus and everything around them.
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_PERCENT, 7); m.call('Settings_Set', GRAB_PUNISH, GP_MASH, 5)
        m.call('Settings_Set', GRAB_PUNISH, GP_RELEASE_HITS, 0); m.call('Settings_Set', GRAB_PUNISH, GP_YOUR_TEAM, 2)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_CAMERA, 1); m.call('Settings_Set', EDGEGUARD, EG_FOX_SIDEB, 5)
        m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((20, 64))
        return old

    def test_version_20_migration_keeps_every_byte_and_claims_only_word_72(self):
        m = self.m
        old = self.version_20_record()
        old[72:76] = b'\xFF' * 4  # Version 20 never owned word 72.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in (GP_P3_CHARACTER, GP_P4_CHARACTER)), (0, 0))
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[72:76] = bytes(4)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in (GP_PERCENT, GP_MASH, GP_RELEASE_HITS, GP_YOUR_TEAM)),
                         (7, 5, 0, 2))
        self.assertEqual((m.call('Settings_Get', UPB_SWEETSPOT, UPB_CAMERA), m.call('Settings_Get', EDGEGUARD, EG_FOX_SIDEB),
                          m.call('Settings_Get', COSTUME, 1)), (1, 5, 2))

    def test_version_20_records_read_their_settings_and_no_team_characters_without_writing(self):
        m = self.m
        old = self.version_20_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Spare score bytes are not characters.
            old[72:76] = spare
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda field, index: m.call('TMExtension_Read', EXT, field, index)
            self.assertEqual((read(GRAB_PUNISH, GP_P3_CHARACTER), read(GRAB_PUNISH, GP_P4_CHARACTER)), (0, 0))
            self.assertEqual((read(GRAB_PUNISH, GP_PERCENT), read(GRAB_PUNISH, GP_MASH), read(GRAB_PUNISH, GP_RELEASE_HITS),
                              read(GRAB_PUNISH, GP_YOUR_TEAM), read(UPB_SWEETSPOT, UPB_CAMERA), read(EDGEGUARD, EG_FOX_SIDEB),
                              read(COSTUME, 1)), (7, 5, 0, 2, 1, 5, 2))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_team_characters_use_only_word_72_bits_0_to_9_and_repair_alone(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)
        m.call('Settings_Set', GRAB_PUNISH, GP_P4_CHARACTER, 21)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(int.from_bytes(after[72:76], 'little'), 26 | 21 << 5)  # Bits 10-31 stay spare.
        self.assertEqual(after[:72] + after[76:], before[:72] + before[76:])
        m.cpu.mem_write(EXT + 72, (31 | 21 << 5).to_bytes(4, 'little'))  # A damaged P3 is none yet.
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in (GP_P3_CHARACTER, GP_P4_CHARACTER)), (0, 21))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 72, 4), 'little'), 21 << 5)

    def test_up_b_b0xx_angles_use_only_word_72_bit_28(self):
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)  # Word 72's other rows,
        m.call('Settings_Set', PASSING, 1, 12)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_CAMERA, 1)  # and its row neighbors in word 68.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_B0XX), 0)
        for value in (1, 0, 1):
            m.call('Settings_Set', UPB_SWEETSPOT, UPB_B0XX, value)
            self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_B0XX), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            word, old = (int.from_bytes(record[72:76], 'little') for record in (after, before))
            self.assertEqual((word >> 28 & 1, word & ~(1 << 28)), (value, old))
            self.assertEqual(after[:72] + after[76:], before[:72] + before[76:])
        self.assertEqual(tuple(m.call('Settings_Get', UPB_SWEETSPOT, i) for i in (0, UPB_MARTH, UPB_CAMERA)), (1, 0, 1))
        self.assertEqual((m.call('Settings_Get', GRAB_PUNISH, GP_P3_CHARACTER), m.call('Settings_Get', PASSING, 1)),
                         (26, 12))

    def test_version_20_records_read_b0xx_angles_off_without_writing(self):
        m = self.m
        old = self.version_20_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Version 20 never owned word 72.
            old[72:76] = spare
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, UPB_SWEETSPOT, UPB_B0XX), 0)
            self.assertEqual(m.call('TMExtension_Read', EXT, UPB_SWEETSPOT, UPB_CAMERA), 1)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_up_b_landing_line_uses_only_word_80_bit_28(self):
        m = self.m
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_B0XX, 1)  # Its row neighbors in words 68 and 72,
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_CAMERA, 1)
        m.call('Settings_Set', TARGETS, 0, 200); m.call('Settings_Set', 11, RANDALL_TIMER, 1)  # word 80 below it,
        word = int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little')
        m.cpu.mem_write(EXT + 80, (word | 0x7F << 21).to_bytes(4, 'little'))  # and All Events' bits 21-27.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_LANDING), 0)
        for value in (1, 0, 1):
            m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, value)
            self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_LANDING), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            word, old = (int.from_bytes(record[80:84], 'little') for record in (after, before))
            self.assertEqual((word >> 28 & 1, word & ~(1 << 28)), (value, old))
            self.assertEqual(after[:80] + after[84:], before[:80] + before[84:])
        self.assertEqual(tuple(m.call('Settings_Get', UPB_SWEETSPOT, i) for i in range(4)), (1, 1, 0, 1))
        self.assertEqual((m.call('Settings_Get', TARGETS, 0), m.call('Settings_Get', 11, RANDALL_TIMER),
                          m.call('Settings_Get', EVENT_LIST, 1)), (200, 1, 63))
        # Bits 29-31 (Target Practice's Hop Peak Lines and Double Jump Height,
        # then spare) keep what's there, and they don't read as the row.
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 0)
        word = int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little')
        m.cpu.mem_write(EXT + 80, (word | 7 << 29).to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_LANDING), 0)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little') >> 28, 0xF)

    def test_version_22_records_read_the_landing_line_off_without_writing(self):
        m = self.m
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_CAMERA, 1)
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, UPB_SWEETSPOT, UPB_LANDING), 0)
        self.assertEqual(m.call('TMExtension_Read', EXT, UPB_SWEETSPOT, UPB_CAMERA), 1)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 80, and a write lands in bit 28 alone.
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 1 << 28)
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_CAMERA), 1)

    def test_side_b_marth_uses_only_word_72_bit_31(self):
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)  # Word 72's other rows,
        m.call('Settings_Set', PASSING, PASSING_FACING, 1)  # bit 30 right beside it,
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_B0XX, 1)
        m.call('Settings_Set', SWEETSPOT, 1, 7)  # and Side-B's own rows in word 20.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', SWEETSPOT, SWEETSPOT_MARTH), 0)  # Down Tilt.
        for value in (1, 0, 1):
            m.call('Settings_Set', SWEETSPOT, SWEETSPOT_MARTH, value)
            self.assertEqual(m.call('Settings_Get', SWEETSPOT, SWEETSPOT_MARTH), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            word, old = (int.from_bytes(record[72:76], 'little') for record in (after, before))
            self.assertEqual((word >> 31, word & ~(1 << 31)), (value, old))
            self.assertEqual(after[:72] + after[76:], before[:72] + before[76:])
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', SWEETSPOT, SWEETSPOT_MARTH, 2)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual([m.call('Settings_Get', SWEETSPOT, i) for i in range(2)], [0, 7])
        self.assertEqual((m.call('Settings_Get', GRAB_PUNISH, GP_P3_CHARACTER), m.call('Settings_Get', PASSING, PASSING_FACING),
                          m.call('Settings_Get', UPB_SWEETSPOT, UPB_B0XX)), (26, 1, 1))

    def test_version_20_records_read_side_b_marth_as_down_tilt_without_writing(self):
        m = self.m
        old = self.version_20_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Version 20 never owned word 72.
            old[72:76] = spare
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, SWEETSPOT, SWEETSPOT_MARTH), 0)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        old[4:6] = bytes((21, 68))  # Version 21 does, so its bit is read as is.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, SWEETSPOT, SWEETSPOT_MARTH), 1)

    def passing(self, machine=None):
        machine = machine or self.m
        return tuple(machine.call('Settings_Get', PASSING, i) for i in range(len(PASSING_COUNTS)))

    def test_passing_menu_reads_its_defaults_without_a_record_and_from_word_72s_zeros(self):
        m = self.m
        self.assertEqual(self.passing(), PASSING_DEFAULTS)
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        word = int.from_bytes(m.cpu.mem_read(EXT + 72, 4), 'little')
        self.assertEqual(word & PASSING_MASK, 0)
        self.assertEqual(self.passing(), PASSING_DEFAULTS)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', PASSING, len(PASSING_COUNTS), 1)  # Not a row.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)

    def test_passing_menu_round_trips_in_word_72_bits_14_to_27_29_and_30_beside_its_other_rows(self):
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)  # Word 72's bits 0-9,
        m.call('Settings_Set', GRAB_PUNISH, GP_P4_CHARACTER, 21)
        m.call('Settings_Set', EDGEGUARD, EG_FOX_UPB, 1)  # 10-13,
        m.call('Settings_Set', EDGEGUARD, EG_LUIGI2, 3)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_B0XX, 1)  # and 28.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        neighbors = int.from_bytes(before[72:76], 'little')
        values = list(PASSING_DEFAULTS)
        for index, count in enumerate(PASSING_COUNTS):
            for value in list(range(count)) + [PASSING_DEFAULTS[index]]:
                m.call('Settings_Set', PASSING, index, value)
                values[index] = value
                self.assertEqual(self.passing(), tuple(values))
                after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                self.assertEqual(after[:72] + after[76:], before[:72] + before[76:])
                word = int.from_bytes(after[72:76], 'little')
                self.assertEqual(word & ~PASSING_MASK, neighbors)  # Bit 31, Side-B's Marth, is kept too.
                shift, width = PASSING_FIELDS[index]
                default = PASSING_DEFAULTS[index]
                self.assertEqual(word >> shift & ((1 << width) - 1), (value + count - default) % count)
            snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            for value in (count, 0xFFFFFFFF):  # Out of range is ignored.
                m.call('Settings_Set', PASSING, index, value)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in (GP_P3_CHARACTER, GP_P4_CHARACTER)), (26, 21))
        self.assertEqual((m.call('Settings_Get', EDGEGUARD, EG_FOX_UPB), m.call('Settings_Get', EDGEGUARD, EG_LUIGI2)), (1, 3))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_B0XX), 1)

    def test_passing_menu_repairs_stored_values_past_its_choices_to_their_defaults(self):
        m = self.m
        m.call('Settings_Set', PASSING, 1, 12)  # 120%: a real choice to keep.
        m.call('Settings_Set', PASSING, PASSING_HITSTUN, 1)  # On and Away: one-bit rows are always valid.
        m.call('Settings_Set', PASSING, PASSING_FACING, 1)
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 5)
        word = int.from_bytes(m.cpu.mem_read(EXT + 72, 4), 'little')
        # Aerial 5..7, Distance 5..7 and Side 3 aren't choices; the rest are kept.
        damaged = word | 7 << 14 | 7 << 23 | 3 << 26
        m.cpu.mem_write(EXT + 72, damaged.to_bytes(4, 'little'))
        expected = list(PASSING_DEFAULTS)
        expected[1], expected[PASSING_HITSTUN], expected[PASSING_FACING] = 12, 1, 1
        self.assertEqual(self.passing(), tuple(expected))
        repaired = int.from_bytes(m.cpu.mem_read(EXT + 72, 4), 'little')
        self.assertEqual(repaired, word)  # Back to the defaults' zeros, the rest kept.
        m.cpu.mem_write(EXT + 72, (word | 31 << 17).to_bytes(4, 'little'))  # Percent 21..31 isn't one either.
        self.assertEqual(self.passing()[1], PASSING_DEFAULTS[1])

    def coop(self, read=None):
        read = read or (lambda f, i: self.m.call('Settings_Get', f, i))
        return tuple(read(COOP, i) for i in range(len(COOP_COUNTS)))

    def test_coop_passing_menu_reads_its_defaults_without_a_record_and_from_word_88s_zeros(self):
        m = self.m
        self.assertEqual(self.coop(), COOP_DEFAULTS)
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little') & COOP_MASK, 0)
        self.assertEqual(self.coop(), COOP_DEFAULTS)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', COOP, len(COOP_COUNTS), 1)  # Not a row.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)

    def test_coop_passing_menu_round_trips_in_word_88_bits_18_to_27_beside_the_percent_range(self):
        m = self.m
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 256); m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 37)
        m.call('Settings_Set', PASSING, 1, 12)  # Passing Practice CPU Partner's own rows stay in word 72.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        neighbors = int.from_bytes(before[88:92], 'little')
        values = list(COOP_DEFAULTS)
        for index, count in enumerate(COOP_COUNTS):
            for value in list(range(count)) + [COOP_DEFAULTS[index]]:
                m.call('Settings_Set', COOP, index, value)
                values[index] = value
                self.assertEqual(self.coop(), tuple(values))
                after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                self.assertEqual(after[:88], before[:88])
                word = int.from_bytes(after[88:92], 'little')
                self.assertEqual(word & ~COOP_MASK, neighbors & ~COOP_MASK)
                shift, width = COOP_FIELDS[index]
                default = COOP_DEFAULTS[index]
                self.assertEqual(word >> shift & ((1 << width) - 1), (value + count - default) % count)
            snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            for value in (count, 0xFFFFFFFF):  # Out of range is ignored.
                m.call('Settings_Set', COOP, index, value)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(self.percent_range(lambda f, i: m.call('Settings_Get', f, i)), (256, 37))
        self.assertEqual(m.call('Settings_Get', PASSING, 1), 12)

    def test_coop_passing_menu_repairs_stored_values_past_its_choices_to_their_defaults(self):
        m = self.m
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 40)
        m.call('Settings_Set', COOP, 4, 3)  # Very High: a real choice to keep.
        m.call('Settings_Set', COOP, 5, 0)  # Friendly Fire Off: one-bit rows are always valid.
        word = int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little')
        # Side 3 and Spot 5..7 aren't choices; the rest are kept.
        damaged = word | 3 << 18 | 7 << 22
        m.cpu.mem_write(EXT + 88, damaged.to_bytes(4, 'little'))
        expected = list(COOP_DEFAULTS)
        expected[4], expected[5] = 3, 0
        self.assertEqual(self.coop(), tuple(expected))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little'), word)  # The defaults' zeros, the rest kept.

    def test_records_before_version_26_read_coop_passings_defaults_without_writing(self):
        m = self.m
        old = self.version_25_record()  # Word 88 is all ones: never owned.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(self.coop(lambda f, i: m.call('TMExtension_Read', EXT, f, i)), COOP_DEFAULTS)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        self.assertEqual(self.coop(), COOP_DEFAULTS)  # Migrated: word 88's zeros.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little') & COOP_MASK, 0)

    # Version 22 (T10): word 76, the escape events' menus.
    def version_21_record(self):
        """A version 21 record, with settings in word 72 and the words before it."""
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_PERCENT, 7); m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)
        m.call('Settings_Set', PASSING, 1, 12); m.call('Settings_Set', UPB_SWEETSPOT, UPB_B0XX, 1)
        m.call('Settings_Set', EDGEGUARD, EG_LUIGI2, 3); m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((21, 68))
        return old

    def word_72_settings(self, read):
        return (read(GRAB_PUNISH, GP_PERCENT), read(GRAB_PUNISH, GP_P3_CHARACTER), read(PASSING, 1),
                read(UPB_SWEETSPOT, UPB_B0XX), read(EDGEGUARD, EG_LUIGI2), read(COSTUME, 1))

    def escape(self, field, count):
        return tuple(self.m.call('Settings_Get', field, i) for i in range(count))

    def test_version_21_migration_keeps_every_byte_and_claims_only_word_76(self):
        m = self.m
        old = self.version_21_record()
        old[76:84] = b'\xFF' * 8  # Version 21 never owned words 76 and 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(self.escape(ESCAPE_SAMUS, 5), ESCAPE_SAMUS_DEFAULTS)
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[76:84] = bytes(8)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(self.word_72_settings(lambda f, i: m.call('Settings_Get', f, i)), (7, 26, 12, 1, 3, 2))

    def test_version_21_records_read_word_72_and_the_escape_defaults_without_writing(self):
        m = self.m
        old = self.version_21_record()
        for spare in (bytes(8), b'\xFF' * 8):  # Spare score bytes are not menus.
            old[76:84] = spare
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda field, index: m.call('TMExtension_Read', EXT, field, index)
            self.assertEqual(tuple(read(ESCAPE_SAMUS, i) for i in range(5)), ESCAPE_SAMUS_DEFAULTS)
            self.assertEqual(read(ESCAPE_IC, 0), ESCAPE_IC_DEFAULTS[0])
            self.assertEqual(self.word_72_settings(read), (7, 26, 12, 1, 3, 2))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_escape_menus_read_their_defaults_without_a_record_and_from_word_76s_zeros(self):
        m = self.m
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5), self.escape(ESCAPE_IC, 1)), (ESCAPE_SAMUS_DEFAULTS, ESCAPE_IC_DEFAULTS))
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little'), 0)
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5), self.escape(ESCAPE_IC, 1)), (ESCAPE_SAMUS_DEFAULTS, ESCAPE_IC_DEFAULTS))
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), 0)  # None.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', ESCAPE_SAMUS, 5, 1)  # Not rows.
        m.call('Settings_Set', ESCAPE_IC, 3, 1)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)

    def test_escape_menus_round_trip_in_word_76_bits_0_to_15_and_31_alone(self):
        m = self.m
        m.call('Settings_Set', GRAB_PUNISH, GP_P3_CHARACTER, 26)  # Word 72's rows.
        m.call('Settings_Set', PASSING, 1, 12)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for field, counts, defaults, fields in ((ESCAPE_SAMUS, ESCAPE_SAMUS_COUNTS, ESCAPE_SAMUS_DEFAULTS, ESCAPE_SAMUS_FIELDS),
                                                (ESCAPE_IC, ESCAPE_IC_COUNTS, ESCAPE_IC_DEFAULTS, ESCAPE_IC_FIELDS)):
            values = list(defaults)
            for index, count in enumerate(counts):
                for value in list(range(count)) + [defaults[index]]:
                    m.call('Settings_Set', field, index, value)
                    values[index] = value
                    self.assertEqual(self.escape(field, len(counts)), tuple(values))
                    after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                    self.assertEqual(after[:76] + after[80:], before[:76] + before[80:])
                    word = int.from_bytes(after[76:80], 'little')
                    shift, width = fields[index]
                    self.assertEqual(word >> shift & ((1 << width) - 1), (value + count - defaults[index]) % count)
                    self.assertEqual(word & ~ESCAPE_MASK, 0)  # Grabs-ercise's bits stay clear.
                snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                for value in (count, 0xFFFFFFFF):  # Out of range is ignored.
                    m.call('Settings_Set', field, index, value)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        m.call('Settings_Set', ESCAPE_SAMUS, 3, 20)
        m.call('Settings_Set', ESCAPE_IC, 0, 13)  # Neither event's rows move the other's.
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5), self.escape(ESCAPE_IC, 1)), ((0, 1, 0, 20, 0), (13,)))
        self.assertEqual((m.call('Settings_Get', GRAB_PUNISH, GP_P3_CHARACTER), m.call('Settings_Get', PASSING, 1)), (26, 12))

    def test_escape_menus_repair_stored_values_past_their_choices_to_their_defaults(self):
        m = self.m
        m.call('Settings_Set', ESCAPE_SAMUS, 3, 15)  # 150%: a real choice to keep.
        m.call('Settings_Set', ESCAPE_IC, 0, 9)
        word = int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little')
        # Position 3 and Samus Side 3 aren't choices; all four distances are.
        m.cpu.mem_write(EXT + 76, (word | 3 << 0 | 3 << 4).to_bytes(4, 'little'))
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5), self.escape(ESCAPE_IC, 1)), ((0, 1, 0, 15, 0), (9,)))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little'), word)
        m.cpu.mem_write(EXT + 76, (word | 31 << 6 | 31 << 11).to_bytes(4, 'little'))  # Nor are percents 21..31.
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5)[3], self.escape(ESCAPE_IC, 1)[0]), (0, 0))

    def grabs(self):
        return tuple(self.m.call('Settings_Get', GRABS, i) for i in range(len(GRABS_COUNTS)))

    def test_grabercise_reads_its_defaults_without_a_record_and_from_word_76s_zeros(self):
        m = self.m
        self.assertEqual(self.grabs(), GRABS_DEFAULTS)
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little'), 0)
        self.assertEqual(self.grabs(), GRABS_DEFAULTS)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', GRABS, len(GRABS_COUNTS), 1)  # Not a row,
        m.call('Settings_Set', GRABS, GRABS_OLD_PERCENT, 0)  # nor is the retired CPU Percent.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)

    def test_grabercise_round_trips_in_word_76_bits_16_to_28_alone(self):
        m = self.m
        m.call('Settings_Set', ESCAPE_SAMUS, 3, 20)  # The escape events' rows below it.
        m.call('Settings_Set', ESCAPE_IC, 0, 13)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        values = list(GRABS_DEFAULTS)
        for index, count in enumerate(GRABS_COUNTS):
            if not count: continue  # Retired.
            for value in sorted({0, 1, count - 1, count // 2, GRABS_DEFAULTS[index]}) + [GRABS_DEFAULTS[index]]:
                m.call('Settings_Set', GRABS, index, value)
                values[index] = value
                self.assertEqual(self.grabs(), tuple(values))
                after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                offset, shift, width = GRABS_FIELDS[index]
                word = int.from_bytes(after[offset:offset + 4], 'little')
                stored = grabs_stored(index, value)
                self.assertEqual(word >> shift & ((1 << width) - 1), stored & ((1 << width) - 1))
                mask = ((1 << width) - 1) << shift
                if index in GRABS_TOP_BITS:  # The rest of the value is in its top bit.
                    top_offset, top = GRABS_TOP_BITS[index]
                    self.assertEqual(top_offset, offset)
                    self.assertEqual(word >> top & 1, stored >> width)
                    mask |= 1 << top
                # Nothing else in the record moves: the escape events' bits, bit
                # 31, and byte 51's costume and Egg Counter Position included.
                changed = bytearray(a ^ b for a, b in zip(after, before))
                for k, byte in enumerate(mask.to_bytes(4, 'little')):
                    changed[offset + k] &= ~byte & 0xFF
                self.assertEqual(bytes(changed), bytes(len(changed)))
            snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            for value in (count, 0xFFFFFFFF):  # Out of range is ignored.
                m.call('Settings_Set', GRABS, index, value)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        m.call('Settings_Set', GRABS, 0, 63)
        m.call('Settings_Set', GRABS, GRABS_SUCCESS, 1)  # Hit
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 40)
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 256)
        m.call('Settings_Set', GRABS, GRABS_STANDING, 1)  # Shield
        m.call('Settings_Set', GRABS, 7, 0)
        m.call('Settings_Set', GRABS, 9, 0)
        m.call('Settings_Set', GRABS, GRABS_MOVEMENT, 2)  # Moving Only
        m.call('Settings_Set', GRABS, GRABS_DI, GRABS_DI_RANDOM)
        m.call('Settings_Set', GRABS, GRABS_LATE_OSD, 0)  # Off
        m.call('Settings_Set', GRABS, GRABS_SDI_AMOUNT, 6)
        m.call('Settings_Set', GRABS, GRABS_SDI_DIR, 7)  # Down
        m.call('Settings_Set', GRABS, GRABS_ASDI, 2)  # Towards
        self.assertEqual(self.grabs(), (63, 0, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0, 2, GRABS_DI_RANDOM, 0, 6, 7, 2, 40, 256))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little'), range_word(40, 256))
        self.assertEqual((self.escape(ESCAPE_SAMUS, 5), self.escape(ESCAPE_IC, 1)), ((0, 1, 0, 20, 0), (13,)))

    def test_standing_cpu_shares_byte_51_with_the_cpu_costume_and_egg_counter(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 1, 4)
        m.call('Settings_Set', EGGS_COUNTER, 0, 3)
        # In bits 3-4: T10's choices keep their bits, each its distance from Random,
        # the default, and Spotdodge (T11) takes the 3 that read as Random before.
        stored = {GRABS_STAND_RANDOM: 0, GRABS_STAND: 1, GRABS_SHIELD: 2, GRABS_SPOTDODGE: 3}
        for choice in (GRABS_STAND, GRABS_SHIELD, GRABS_SPOTDODGE, GRABS_STAND_RANDOM):
            m.call('Settings_Set', GRABS, GRABS_STANDING, choice)
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_STANDING), choice)
            self.assertEqual((m.call('Settings_Get', COSTUME, 1), m.call('Settings_Get', EGGS_COUNTER, 0)), (4, 3))
            self.assertEqual(m.cpu.mem_read(EXT + 51, 1)[0] >> 3 & 3, stored[choice])
        m.call('Settings_Set', GRABS, GRABS_STANDING, GRABS_SPOTDODGE)
        m.call('Settings_Set', COSTUME, 1, 2)  # A costume change keeps it.
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_STANDING), GRABS_SPOTDODGE)
        self.assertEqual((m.call('Settings_Get', COSTUME, 1), m.call('Settings_Get', EGGS_COUNTER, 0)), (2, 3))
        m.call('Settings_Set', GRABS, GRABS_STANDING, 4)  # Not a choice: ignored.
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_STANDING), GRABS_SPOTDODGE)

    def cost(self, name, *args):
        """The instructions a settings call takes, and what it returns. Unicorn's
        translated blocks don't call a hook added after they were made, so they
        are flushed first, or code that already ran isn't counted."""
        from unicorn import UC_HOOK_CODE
        count = [0]
        hook = self.m.cpu.hook_add(UC_HOOK_CODE, lambda cpu, address, size, user: count.__setitem__(0, count[0] + 1))
        self.m.cpu.ctl_flush_tb()
        try:
            value = self.m.call(name, *args)
        finally:
            self.m.cpu.hook_del(hook)
        return count[0], value

    def test_extension_reads_validate_the_record_only_after_its_bytes_change(self):
        # A full validation checks every row of every event, about 10,000
        # instructions, and the Blast Zone and Randall overlays read the
        # extension every frame. A read that finds the bytes unchanged is
        # about 1,400.
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        m.call('Settings_Get', GRABS, GRABS_WALK)
        steady, value = self.cost('Settings_Get', GRABS, GRABS_WALK)
        self.assertLess(steady, 3000)
        self.assertEqual(value, 1)
        blast_zones, _ = self.cost('Settings_Get', 11, 11)  # TM_SETTING_FLAG, TM_FLAG_BLAST_ZONES
        self.assertLess(blast_zones, 3000)
        # Bytes changed behind the service's back are still validated and repaired.
        word = int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little')
        m.cpu.mem_write(EXT + 76, (word | 3).to_bytes(4, 'little'))  # Your Position 3 isn't a choice.
        changed, value = self.cost('Settings_Get', ESCAPE_SAMUS, 0)
        self.assertGreater(changed, 6000)
        self.assertEqual(value, ESCAPE_SAMUS_DEFAULTS[0])
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 76, 4), 'little'), word)
        again, _ = self.cost('Settings_Get', ESCAPE_SAMUS, 0)
        self.assertLess(again, 3000)

    # Version 23 (T10): word 80, Grabs-ercise's CPU Percent.
    def version_22_record(self):
        """A version 22 record, with settings in word 76, byte 51 and the words before it."""
        m = self.m
        m.call('Settings_Set', ESCAPE_SAMUS, 3, 20); m.call('Settings_Set', ESCAPE_IC, 0, 13)
        m.call('Settings_Set', GRABS, 0, 41); m.call('Settings_Set', GRABS, GRABS_SUCCESS, 1)
        m.call('Settings_Set', GRABS, GRABS_STANDING, 1); m.call('Settings_Set', PASSING, 1, 12)
        m.call('Settings_Set', COSTUME, 1, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((22, 72))
        return old

    def word_76_settings(self, read):
        return (read(ESCAPE_SAMUS, 3), read(ESCAPE_IC, 0), read(GRABS, 0), read(GRABS, GRABS_SUCCESS),
                read(GRABS, GRABS_STANDING), read(PASSING, 1), read(COSTUME, 1))

    def test_version_22_migration_keeps_every_byte_and_claims_only_word_80(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80,
        old[88:92] = b'\xFF' * 4  # nor word 88.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual((m.call('Settings_Get', GRABS, GRABS_PERCENT_MIN), m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX)),
                         (0, 120))  # Random's range.
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[80:92] = bytes(12)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(self.word_76_settings(lambda f, i: m.call('Settings_Get', f, i)), (20, 13, 41, 1, 1, 12, 2))

    def test_version_22_records_read_word_76_and_a_random_percent_without_writing(self):
        m = self.m
        old = self.version_22_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Spare score bytes are not a percent.
            old[80:84] = old[88:92] = spare
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda field, index: m.call('TMExtension_Read', EXT, field, index)
            self.assertEqual((read(GRABS, GRABS_PERCENT_MIN), read(GRABS, GRABS_PERCENT_MAX)), (0, 120))
            self.assertEqual(self.word_76_settings(read), (20, 13, 41, 1, 1, 12, 2))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def percent_range(self, read):
        return read(GRABS, GRABS_PERCENT_MIN), read(GRABS, GRABS_PERCENT_MAX)

    def test_cpu_percent_range_reads_0_to_120_from_word_88s_zeros_and_ignores_values_past_256(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little'), 0)
        get = lambda f, i: m.call('Settings_Get', f, i)
        self.assertEqual(self.percent_range(get), (0, 120))
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 80); m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 80)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little'), range_word(80, 80))
        for stored in (257, 511):  # No percent: each reads as its default, and the rest of word 88 stays.
            word = stored | stored << 9 | 0x1A5 << 18 | 0xA << 28  # Passing Practice Co-op's valid rows, and free bits.
            m.cpu.mem_write(EXT + 88, word.to_bytes(4, 'little'))
            self.assertEqual(self.percent_range(get), (0, 120))
            self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little'), word)

    def test_version_23_to_25_records_turn_cpu_percent_into_the_range_and_free_its_bits(self):
        # Random was 0% to 120% in tens; a fixed percent is Min and Max both. 14 and 15 weren't choices.
        for version, payload, record in ((23, 76, 'version_23_record'), (24, 76, 'version_24_record'),
                                         (25, 80, 'version_25_record')):
            for choice, expected in ((0, (0, 120)), (1, (0, 0)), (9, (80, 80)), (13, (120, 120)), (14, (0, 120)),
                                     (15, (0, 120))):
                with self.subTest(version=version, choice=choice):
                    self.setUp()
                    m = self.m
                    old = with_old_percent(getattr(self, record)(), choice)
                    old[4:6] = bytes((version, payload))
                    old[88:92] = b'\xFF' * 4  # No older record owns word 88.
                    m.cpu.mem_write(EXT, bytes(old))
                    read = lambda f, i: m.call('TMExtension_Read', EXT, f, i)
                    self.assertEqual(self.percent_range(read), expected)
                    self.assertEqual(read(GRABS, GRABS_OLD_PERCENT), 0)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))  # Reading writes nothing.
                    get = lambda f, i: m.call('Settings_Get', f, i)
                    self.assertEqual(self.percent_range(get), expected)  # Migrated.
                    after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                    self.assertEqual(after[:8], HEADER)
                    self.assertEqual(int.from_bytes(after[80:84], 'little'),
                                     int.from_bytes(old[80:84], 'little') & ~15)  # Bits 0-3 are free now.
                    self.assertEqual(int.from_bytes(after[88:92], 'little'), range_word(*expected))
                    self.assertEqual(after[16:80], old[16:80])  # (Version 23 also clears word 12's retired bits.)

    def test_cpu_movement_shares_word_80_and_reads_random_from_zeros_and_its_spare_value(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_MOVEMENT), 0)  # Random.
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 200)  # Word 88; bits 0-3 are free.
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 4)  # Bits 4-5 (and word 9 bit 14).
        m.call('Settings_Set', 11, 12, 1)  # TM_FLAG_INVINCIBILITY_ENDING: bit 6.
        word = lambda: int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little')
        for choice in (1, 2, 0):  # Still Only, Moving Only, Random: stored as themselves.
            m.call('Settings_Set', GRABS, GRABS_MOVEMENT, choice)
            self.assertEqual(word(), choice << 7 | 1 << 6 | 2 << 4)
            self.assertEqual((m.call('Settings_Get', GRABS, GRABS_MOVEMENT), m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX),
                              m.call('Settings_Get', 27, TECH_FOLLOWUP), m.call('Settings_Get', 11, 12)), (choice, 200, 4, 1))
        m.call('Settings_Set', GRABS, GRABS_MOVEMENT, 2)
        m.cpu.mem_write(EXT + 80, (word() | 3 << 7).to_bytes(4, 'little'))  # 3 isn't a choice: it reads as Random.
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_MOVEMENT), 0)
        self.assertEqual((m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX), m.call('Settings_Get', 27, TECH_FOLLOWUP)), (200, 4))

    # Target Practice (T10): word 80 bits 10-19, no version bump.
    def test_target_practice_reads_its_defaults_from_word_80s_zeros(self):
        m = self.m
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)), TARGETS_DEFAULTS)  # No record.
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 0)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 12, 4), 'little') & RETIRED_LEDGE_BITS, 0)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)), TARGETS_DEFAULTS)

    def test_target_practice_round_trips_in_word_80_bits_10_to_19_alone(self):
        m = self.m
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 200)  # Word 88; bits 0-3 are free.
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 4)  # Bits 4-5.
        m.call('Settings_Set', 11, STOPLIGHT, 1)  # Bit 6.
        m.call('Settings_Set', GRABS, GRABS_MOVEMENT, 2)  # Bits 7-8.
        m.call('Settings_Set', 11, DEBUG_OFF, 1)  # Bit 9.
        word = lambda: int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little')
        below = word()
        self.assertEqual(below >> 10, 0)
        for (best, free, shdl) in ((1, 0, 0), (255, 1, 0), (0, 0, 1), (137, 1, 1), (0, 0, 0)):
            for index, value in enumerate((best, free, shdl)):
                m.call('Settings_Set', TARGETS, index, value)
            self.assertEqual(word(), below | best << 10 | free << 18 | shdl << 19)
            self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(3)), (best, free, shdl))
        self.assertEqual((m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX), m.call('Settings_Get', 27, TECH_FOLLOWUP),
                          m.call('Settings_Get', 11, STOPLIGHT), m.call('Settings_Get', GRABS, GRABS_MOVEMENT),
                          m.call('Settings_Get', 11, DEBUG_OFF)), (200, 4, 1, 2, 1))
        # Bits 20-28 (the Randall Timer Minimap's 20, All Events' 21-27 and Up-B's
        # Landing Line 28), 30 (Double Jump Height) and 31 (Grab Punish's Mash Out
        # Release's top bit) keep what they hold, and the neighbors' writes leave
        # Target Practice alone.
        m.call('Settings_Set', TARGETS, 0, 200); m.call('Settings_Set', TARGETS, 2, 1)
        m.cpu.mem_write(EXT + 80, (word() | 0xDFF00000).to_bytes(4, 'little'))
        m.call('Settings_Set', GRABS, GRABS_MOVEMENT, 1); m.call('Settings_Set', 11, DEBUG_OFF, 0)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(4)), (200, 0, 1, 0))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP), 1)  # Bit 30 is its own.
        self.assertEqual(word() >> 20, 0xDFF)

    def test_target_practice_ignores_values_past_its_bits(self):
        m = self.m
        m.call('Settings_Set', TARGETS, 0, 77); m.call('Settings_Set', TARGETS, 1, 1)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((0, 256), (1, 2), (2, 2), (TARGETS_LINES, 2), (TARGETS_FULL_HOP, TARGETS_FH_COUNT),
                             (TARGETS_DOUBLE_JUMP, 2), (TARGETS_SH_COLOR, TARGETS_COLORS),
                             (TARGETS_FH_COLOR, TARGETS_COLORS), (TARGETS_POINTERS, 2),
                             (TARGETS_LOW_LINE, TARGETS_LOW_LINES), (TARGETS_SIZE, TARGETS_SIZES),
                             (TARGETS_COMBO_SIZE, TARGETS_SIZES), (TARGETS_PREF_COUNT, 1)):
            m.call('Settings_Set', TARGETS, index, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_PREF_COUNT), 0)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in (TARGETS_SIZE, TARGETS_COMBO_SIZE)),
                         TARGETS_SIZE_DEFAULTS)

    def test_hop_peak_lines_uses_only_word_80_bit_29(self):
        m = self.m
        m.call('Settings_Set', TARGETS, 0, 255); m.call('Settings_Set', TARGETS, 2, 1)  # Its rows in bits 10-19,
        m.call('Settings_Set', 11, RANDALL_TIMER, 1)  # bit 20,
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 1)  # and the bit under it.
        word = lambda record: int.from_bytes(record[80:84], 'little')
        m.cpu.mem_write(EXT + 80, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | 3 << 30).to_bytes(4, 'little'))  # Double Jump Height and Mash Out Release's top bit.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LINES), 0)
        for value in (1, 0, 1):
            m.call('Settings_Set', TARGETS, TARGETS_LINES, value)
            self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LINES), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> 29 & 1, word(after) & ~(1 << 29)), (value, word(before)))
            self.assertEqual(after[:80] + after[84:], before[:80] + before[84:])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(4)), (255, 0, 1, 1))
        self.assertEqual((m.call('Settings_Get', 11, RANDALL_TIMER), m.call('Settings_Get', UPB_SWEETSPOT, UPB_LANDING)),
                         (1, 1))
        # Its neighbors' writes keep it.
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 0); m.call('Settings_Set', TARGETS, 2, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LINES), 1)

    def test_version_22_records_read_hop_peak_lines_off_without_writing(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, TARGETS, TARGETS_LINES), 0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 80, and a write lands in bit 29 alone.
        m.call('Settings_Set', TARGETS, TARGETS_LINES, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 1 << 29)

    def test_double_jump_height_uses_only_word_80_bit_30(self):
        m = self.m
        m.call('Settings_Set', TARGETS, 0, 255); m.call('Settings_Set', TARGETS, 2, 1)  # Its rows in bits 10-19,
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_LANDING, 1)  # bit 28,
        m.call('Settings_Set', TARGETS, TARGETS_LINES, 1)  # and Hop Peak Lines under it.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 3)  # FH Multi Lasers, in word 12.
        word = lambda record: int.from_bytes(record[80:84], 'little')
        m.cpu.mem_write(EXT + 80, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | 1 << 31).to_bytes(4, 'little'))  # Mash Out Release's top bit.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP), 0)
        for value in (1, 0, 1):
            m.call('Settings_Set', TARGETS, TARGETS_DOUBLE_JUMP, value)
            self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> 30 & 1, word(after) & ~(1 << 30)), (value, word(before)))
            self.assertEqual(after[:80] + after[84:], before[:80] + before[84:])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(6)), (255, 0, 1, 1, 3, 1))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_LANDING), 1)
        # Its neighbors' writes keep it, and the bit above doesn't read as it.
        m.call('Settings_Set', TARGETS, TARGETS_LINES, 0); m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP), 1)
        m.call('Settings_Set', TARGETS, TARGETS_DOUBLE_JUMP, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 30, 2)

    def test_version_22_records_read_double_jump_height_off_without_writing(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, TARGETS, TARGETS_DOUBLE_JUMP), 0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 80, and a write lands in bit 30 alone.
        m.call('Settings_Set', TARGETS, TARGETS_DOUBLE_JUMP, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 1 << 30)

    def test_version_22_records_read_the_target_practice_defaults_without_writing(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('TMExtension_Read', EXT, TARGETS, i) for i in range(TARGETS_COUNT)), TARGETS_DEFAULTS)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 80, and a write lands in it.
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)), TARGETS_DEFAULTS)
        m.call('Settings_Set', TARGETS, 0, 12)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 12 << 10)
        self.assertEqual(self.word_76_settings(lambda f, i: m.call('Settings_Get', f, i)), (20, 13, 41, 1, 1, 12, 2))

    # Version 24 (T10): Target Practice's FH Multi Lasers in word 12's retired bits 6-8.
    def version_23_record(self):
        """A version 23 record with settings in words 80 and 12, and the retired bits of word
        12 set, as a record that came up from versions 2-8 can have them."""
        m = self.m
        m.call('Settings_Set', TARGETS, 0, 200); m.call('Settings_Set', TARGETS, 2, 1)
        m.call('Settings_Set', TARGETS, TARGETS_LINES, 1)
        m.call('Settings_Set', TARGETS, TARGETS_DOUBLE_JUMP, 1)
        # Ledgechase's side, distance, CPU action and entry, all in word 12.
        m.call('Settings_Set', 28, 0, 2); m.call('Settings_Set', 28, 4, 3)
        m.call('Settings_Set', 28, 6, 5); m.call('Settings_Set', 28, 8, 1)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((23, 76))
        old[12:16] = (int.from_bytes(old[12:16], 'little') | RETIRED_LEDGE_BITS).to_bytes(4, 'little')
        old[84:88] = b'\xFF' * 4  # Version 23 never owned word 84.
        return with_old_percent(old)  # 80%.

    def word_80_and_12_settings(self, read):
        return (read(TARGETS, 0), read(TARGETS, 2), read(TARGETS, TARGETS_LINES), self.percent_range(read),
                read(28, 0), read(28, 4), read(28, 6), read(28, 8), read(TARGETS, TARGETS_DOUBLE_JUMP))

    def test_version_23_migration_claims_only_word_12s_retired_bits(self):
        m = self.m
        old = self.version_23_record()
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 0)  # Off, not the old bits' 7.
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[84:88] = bytes(4)
        expected[12:16] = (int.from_bytes(old[12:16], 'little') & ~RETIRED_LEDGE_BITS).to_bytes(4, 'little')
        expected[80] &= 0xF0; expected[88:92] = range_word(80, 80).to_bytes(4, 'little')  # CPU Percent's range.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        self.assertEqual(self.word_80_and_12_settings(lambda f, i: m.call('Settings_Get', f, i)),
                         (200, 1, 1, (80, 80), 2, 3, 5, 1, 1))
        self.assertEqual((m.call('Settings_Get', TARGETS, TARGETS_SH_COLOR), m.call('Settings_Get', TARGETS, TARGETS_FH_COLOR),
                          m.call('Settings_Get', TARGETS, TARGETS_POINTERS), m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE)),
                         (SKY_BLUE, GRAY, 1, 0))

    def test_version_23_records_read_fh_multi_lasers_off_and_the_rest_without_writing(self):
        m = self.m
        old = self.version_23_record()
        for retired in (RETIRED_LEDGE_BITS, 5 << 6):  # Old bits are never a combo.
            word = int.from_bytes(old[12:16], 'little') & ~RETIRED_LEDGE_BITS | retired
            old[12:16] = word.to_bytes(4, 'little')
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda field, index: m.call('TMExtension_Read', EXT, field, index)
            self.assertEqual(read(TARGETS, TARGETS_FULL_HOP), 0)
            self.assertEqual((read(TARGETS, TARGETS_SH_COLOR), read(TARGETS, TARGETS_FH_COLOR)), (SKY_BLUE, GRAY))
            self.assertEqual(read(TARGETS, TARGETS_POINTERS), 1)  # Word 84's 1s aren't Off,
            self.assertEqual(read(TARGETS, TARGETS_LOW_LINE), 0)  # nor a lowest laser line.
            self.assertEqual(self.word_80_and_12_settings(read), (200, 1, 1, (80, 80), 2, 3, 5, 1, 1))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_fh_multi_lasers_uses_only_word_12_bits_6_to_8(self):
        m = self.m
        self.version_23_record()  # Word 12's settings around the bits.
        m.call('Settings_Set', 29, 0, 1); m.call('Settings_Set', LOW_LASER, 1, 1)  # Under Fire's and Low Laser's.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[:8], HEADER)
        word = lambda record: int.from_bytes(record[12:16], 'little')
        self.assertEqual(word(before) & RETIRED_LEDGE_BITS, 0)
        for value in (1, 6, 3, 0, 2):
            m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual(word(after), word(before) | value << 6)
            self.assertEqual(after[:12] + after[16:], before[:12] + before[16:])
            self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), value)
        # A stored 7 isn't a choice: it reads as Off and stays.
        m.cpu.mem_write(EXT + 12, (word(before) | 7 << 6).to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), word(before) | 7 << 6)
        # Its neighbors' writes keep it.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 4)
        m.call('Settings_Set', 28, 0, 1); m.call('Settings_Set', 28, 4, 0); m.call('Settings_Set', 28, 6, 9)
        m.call('Settings_Set', TARGETS, 0, 7)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 4)
        self.assertEqual((m.call('Settings_Get', 28, 0), m.call('Settings_Get', 28, 4), m.call('Settings_Get', 28, 6)),
                         (1, 0, 9))
        # Bit 15 (Low Laser's Lowest Laser Lines) and 16-17 (Edgeguard's Up-B Overlays) stay 0, Off.
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 15 & 7, 0)

    # Low Laser Puff Practice's Lowest Laser Lines (T10): word 12's retired bit 15, no version bump.
    def test_low_laser_lowest_laser_lines_uses_only_word_12_bit_15_with_off_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Word 12's settings around the bit.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 6)
        m.call('Settings_Set', 29, 0, 1)  # Under Fire's.
        m.call('Settings_Set', LOW_LASER, 0, 0); m.call('Settings_Set', LOW_LASER, 1, 1)  # Event OSDs, Suppress,
        m.call('Settings_Set', LOW_LASER, 2, 7); m.call('Settings_Set', LOW_LASER, 3, 4)  # Position, Height.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[:8], HEADER)
        word = lambda record: int.from_bytes(record[12:16], 'little')
        self.assertEqual(m.call('Settings_Get', LOW_LASER, LOW_LASER_LOW_LINE), 0)  # Off by default.
        self.assertEqual(word(before) >> 15 & 1, 0)
        rows = lambda: tuple(m.call('Settings_Get', LOW_LASER, i) for i in range(5))
        self.assertEqual(rows(), (0, 1, 7, 4, 0))
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(word(after), word(before) | 1 << 15)
        self.assertEqual(after[:12] + after[16:], before[:12] + before[16:])
        self.assertEqual(rows(), (0, 1, 7, 4, 1))
        # Its neighbors' writes keep it: the other Low Laser rows, FH Multi Lasers and Ledgechase.
        m.call('Settings_Set', LOW_LASER, 0, 1); m.call('Settings_Set', LOW_LASER, 1, 0)
        m.call('Settings_Set', LOW_LASER, 2, 3); m.call('Settings_Set', LOW_LASER, 3, 1)
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 2); m.call('Settings_Set', 28, 6, 9)
        self.assertEqual(rows(), (1, 0, 3, 1, 1))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 2)
        self.assertEqual(m.call('Settings_Get', 28, 6), 9)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 15 & 7, 1)  # Edgeguard's 16-17 stay Off.
        # A bad write is ignored, and Off clears the bit.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 2)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), word(before) & ~(1 << 15))
        self.assertEqual(rows(), (1, 0, 3, 1, 0))

    def test_low_laser_lowest_laser_lines_is_off_in_version_23_records_migrated_or_not(self):
        m = self.m
        old = self.version_23_record()  # Its retired bits set, as Ledgechase's old action left them.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, LOW_LASER, LOW_LASER_LOW_LINE), 0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))  # Read without writing.
        self.assertEqual(m.call('Settings_Get', LOW_LASER, LOW_LASER_LOW_LINE), 0)  # Migrated: the bit is cleared.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 12, 4), 'little') >> 15 & 1, 0)
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 1)
        self.assertEqual(m.call('Settings_Get', LOW_LASER, LOW_LASER_LOW_LINE), 1)

    def test_low_laser_lowest_laser_lines_carries_over_from_version_24(self):
        m = self.m
        old = self.version_24_record()  # Version 24 zeroed bits 15-17: Off.
        self.assertEqual(int.from_bytes(old[12:16], 'little') >> 15 & 7, 0)
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, LOW_LASER, LOW_LASER_LOW_LINE), 0)
        # Version 24 owns the bit, so On reads as On and migrating to 25 keeps it.
        old[12:16] = (int.from_bytes(old[12:16], 'little') | 1 << 15).to_bytes(4, 'little')
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, LOW_LASER, LOW_LASER_LOW_LINE), 1)
        self.assertEqual(m.call('Settings_Get', LOW_LASER, LOW_LASER_LOW_LINE), 1)
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 12, 4)), bytes(old[12:16]))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 5)

    # Edgeguard's Player and CPU Up-B Overlays (T10): word 12's retired bits 16-17, no version bump.
    def test_edgeguard_up_b_overlays_use_only_word_12_bits_16_17_with_off_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Word 12's settings around the bits.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 6)
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 1)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_ZOOMED_OUT); m.call('Settings_Set', EDGEGUARD, EG_LUIGI2, 3)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        word = lambda record: int.from_bytes(record[12:16], 'little')
        overlays = lambda: (m.call('Settings_Get', EDGEGUARD, EG_UPB_PLAYER), m.call('Settings_Get', EDGEGUARD, EG_UPB_CPU))
        self.assertEqual(overlays(), (0, 0))  # Off by default.
        self.assertEqual(word(before) >> 16 & 3, 0)
        for player, cpu in ((1, 0), (0, 1), (1, 1)):
            m.call('Settings_Set', EDGEGUARD, EG_UPB_PLAYER, player); m.call('Settings_Set', EDGEGUARD, EG_UPB_CPU, cpu)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual(overlays(), (player, cpu))
            self.assertEqual(word(after), word(before) | player << 16 | cpu << 17)
            self.assertEqual(after[:12] + after[16:], before[:12] + before[16:])
        # Their neighbors' writes keep them: Low Laser's bit 15, FH Multi Lasers, Ledgechase and Edgeguard's other rows.
        m.call('Settings_Set', LOW_LASER, LOW_LASER_LOW_LINE, 0); m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 2)
        m.call('Settings_Set', 28, 6, 9); m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 0)
        self.assertEqual(overlays(), (1, 1))
        self.assertEqual((m.call('Settings_Get', LOW_LASER, LOW_LASER_LOW_LINE), m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP),
                          m.call('Settings_Get', 28, 6), m.call('Settings_Get', EDGEGUARD, EG_LUIGI2)), (0, 2, 9, 3))
        # A bad write is ignored, and Off clears only its own bit.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', EDGEGUARD, EG_UPB_CPU, 2)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        m.call('Settings_Set', EDGEGUARD, EG_UPB_PLAYER, 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), word(before) & ~(1 << 16))
        self.assertEqual(overlays(), (0, 1))

    def test_edgeguard_up_b_overlays_are_off_in_version_23_records_migrated_or_not(self):
        m = self.m
        old = self.version_23_record()  # Its retired bits set, as Ledgechase's old action left them.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual([m.call('TMExtension_Read', EXT, EDGEGUARD, i) for i in (EG_UPB_PLAYER, EG_UPB_CPU)], [0, 0])
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))  # Read without writing.
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_UPB_CPU), 0)  # Migrated: the bits are cleared.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 12, 4), 'little') >> 16 & 3, 0)
        m.call('Settings_Set', EDGEGUARD, EG_UPB_CPU, 1)
        self.assertEqual((m.call('Settings_Get', EDGEGUARD, EG_UPB_PLAYER), m.call('Settings_Get', EDGEGUARD, EG_UPB_CPU)), (0, 1))

    def test_edgeguard_up_b_overlays_carry_over_from_version_24(self):
        m = self.m
        old = self.version_24_record()  # Version 24 zeroed bits 15-17: Off.
        old[12:16] = (int.from_bytes(old[12:16], 'little') | 3 << 16).to_bytes(4, 'little')
        m.cpu.mem_write(EXT, bytes(old))
        # Version 24 owns the bits, so On reads as On and migrating to 25 keeps them.
        self.assertEqual([m.call('TMExtension_Read', EXT, EDGEGUARD, i) for i in (EG_UPB_PLAYER, EG_UPB_CPU)], [1, 1])
        self.assertEqual((m.call('Settings_Get', EDGEGUARD, EG_UPB_PLAYER), m.call('Settings_Get', EDGEGUARD, EG_UPB_CPU)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 12, 4)), bytes(old[12:16]))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 5)

    # Version 25 (T10): the Hop Peak Lines' colors in word 84, the last free score bytes.
    def version_24_record(self):
        """A version 24 record with settings in words 80 and 12, FH Multi Lasers among them, and
        the spare score bytes after it set."""
        m = self.m
        self.version_23_record()  # Its settings, in the current record.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 5)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((24, 76))
        old[84:88] = b'\xFF' * 4  # Version 24 never owned word 84.
        return with_old_percent(old)  # 80%.

    def version_25_record(self):
        """A version 25 record with settings in words 80, 84 and 12, and the spare score slot after it set."""
        m = self.m
        self.version_23_record()  # Its settings, in the current record.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 5); m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, 3)
        m.call('Settings_Set', GRABS, GRABS_DI, GRABS_DI_RANDOM); m.call('Settings_Set', 31, PS_PATTERN, 2)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((25, 80))
        old[88:92] = b'\xFF' * 4  # Version 25 never owned word 88.
        return with_old_percent(old)  # 80%.

    def test_version_25_migration_keeps_every_byte_and_claims_only_word_88(self):
        m = self.m
        old = self.version_25_record()
        m.cpu.mem_write(EXT, bytes(old))
        get = lambda f, i: m.call('Settings_Get', f, i)
        self.assertEqual(self.percent_range(get), (80, 80))
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD))
        expected[80] &= 0xF0; expected[88:92] = range_word(80, 80).to_bytes(4, 'little')
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))  # Word 84 and word 12 stay.
        self.assertEqual((get(TARGETS, TARGETS_FULL_HOP), get(TARGETS, TARGETS_SH_COLOR), get(GRABS, GRABS_DI),
                          get(31, PS_PATTERN)), (5, 3, GRABS_DI_RANDOM, 2))
        self.assertEqual(self.word_80_and_12_settings(get), (200, 1, 1, (80, 80), 2, 3, 5, 1, 1))

    def test_version_24_migration_keeps_every_byte_and_claims_only_word_84(self):
        m = self.m
        old = self.version_24_record()
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_SH_COLOR), SKY_BLUE)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_POINTERS), 1)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE), 0)
        expected = bytearray(old); expected[4:6] = bytes((CURRENT, PAYLOAD)); expected[84:88] = bytes(4)
        expected[80] &= 0xF0; expected[88:92] = range_word(80, 80).to_bytes(4, 'little')  # CPU Percent's range.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))  # FH Multi Lasers' bits stay.
        self.assertEqual(self.word_80_and_12_settings(lambda f, i: m.call('Settings_Get', f, i)),
                         (200, 1, 1, (80, 80), 2, 3, 5, 1, 1))
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_FULL_HOP), 5)

    def test_version_24_records_read_the_default_colors_and_the_rest_without_writing(self):
        m = self.m
        old = self.version_24_record()
        for spare in (bytes(4), b'\xFF' * 4, bytes((0x56, 0x35, 0x12, 0))):  # Spare score bytes are no colors,
            old[84:88] = spare
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda field, index: m.call('TMExtension_Read', EXT, field, index)
            self.assertEqual((read(TARGETS, TARGETS_SH_COLOR), read(TARGETS, TARGETS_FH_COLOR)), (SKY_BLUE, GRAY))
            self.assertEqual(read(TARGETS, TARGETS_POINTERS), 1)  # nor Target Pointers Off,
            self.assertEqual(read(TARGETS, TARGETS_LOW_LINE), 0)  # nor a lowest laser line.
            self.assertEqual(read(TARGETS, TARGETS_FULL_HOP), 5)
            self.assertEqual(self.word_80_and_12_settings(read), (200, 1, 1, (80, 80), 2, 3, 5, 1, 1))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 84, and a write lands in its bits alone.
        m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 0)  # White: 3 past Gray, wrapping.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 84, 4), 'little'), 3 << 4)

    def test_line_colors_use_only_word_84_bits_0_to_7_as_their_distance_from_the_default(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12 around it.
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 3)
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # Bit 8 On, bits 9-12 Lowest Laser Lines' 7 (Magenta), bits 13-15 Escape ICs Grab's Handoff
        # (Down Throw: past the choices, the repair pass would set it back to None), bits 16-17
        # Grabs-ercise's CPU DI (Random), bit 18 its Late Frames OSD (Off), and bits 19-31 spare.
        around = 0xABCD2E00
        m.cpu.mem_write(EXT + 84, around.to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[:8], HEADER)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in (TARGETS_SH_COLOR, TARGETS_FH_COLOR)),
                         (SKY_BLUE, GRAY))  # Zeros are the defaults.
        for sh, fh in ((0, 14), (SKY_BLUE, GRAY), (1, 12), (14, 0), (9, 10), (6, 9)):
            m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, sh); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, fh)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            stored = ((sh + TARGETS_COLORS - SKY_BLUE) % TARGETS_COLORS, (fh + TARGETS_COLORS - GRAY) % TARGETS_COLORS)
            self.assertEqual(word(after), around | stored[1] << 4 | stored[0])
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in (TARGETS_SH_COLOR, TARGETS_FH_COLOR)),
                             (sh, fh))
        # A stored 15 is no color: it reads as the default and stays.
        m.cpu.mem_write(EXT + 84, (around | 0xFF).to_bytes(4, 'little'))
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in (TARGETS_SH_COLOR, TARGETS_FH_COLOR)),
                         (SKY_BLUE, GRAY))
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), around | 0xFF)
        # Its neighbors' writes keep it, and the rest of Target Practice reads as it was.
        m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, 2); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 4)
        m.call('Settings_Set', TARGETS, 0, 99); m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 6)
        m.call('Settings_Set', TARGETS, TARGETS_DOUBLE_JUMP, 0)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)),
                         (99, 0, 1, 1, 6, 0, 2, 4, 1, 7))

    def test_target_pointers_use_only_word_84_bit_8_with_on_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12 around it,
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 3)
        m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, 2); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 4)  # and under it.
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # Lowest Laser Lines' 14 (Sky Blue) in bits 9-12, the Handoff's Down Throw in 13-15, and CPU DI's
        # bits and the spare ones over it.
        above = 0x5ABC9E
        m.cpu.mem_write(EXT + 84, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | above << 9).to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(word(before) >> 8 & 1, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_POINTERS), 1)  # 0 is On.
        for value in (0, 1, 0):
            m.call('Settings_Set', TARGETS, TARGETS_POINTERS, value)
            self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_POINTERS), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> 8 & 1, word(after) & ~(1 << 8)), (1 - value, word(before)))
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)),
                         (200, 0, 1, 1, 3, 1, 2, 4, 0, 14))
        # Its neighbors' writes keep it.
        m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, GRAY); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 0)
        m.call('Settings_Set', TARGETS, 0, 5); m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_POINTERS), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 9, above)

    def test_lowest_laser_lines_use_only_word_84_bits_9_to_12_with_off_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12 around it,
        m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 3)
        m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, 2); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 4)
        m.call('Settings_Set', TARGETS, TARGETS_POINTERS, 0)  # and under it.
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # Escape ICs Grab's Handoff (13-15: Down Throw), and CPU DI's bits and the spare ones over it.
        above = 0x5ABC9
        m.cpu.mem_write(EXT + 84, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | above << 13).to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(word(before) >> 9 & 15, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE), 0)  # 0 is Off.
        for value in (1, 15, SKY_BLUE + 1, 0, 11):  # Every value fills the bits: Off and 15 colors.
            m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, value)
            self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> 9 & 15, word(after) & ~(15 << 9)), (value, word(before)))
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)),
                         (200, 0, 1, 1, 3, 1, 2, 4, 0, 11))
        # Its neighbors' writes keep it.
        m.call('Settings_Set', TARGETS, TARGETS_POINTERS, 1); m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 0)
        m.call('Settings_Set', TARGETS, 0, 5); m.call('Settings_Set', TARGETS, TARGETS_FULL_HOP, 0)
        self.assertEqual(m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE), 11)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 13, above)

    def test_escape_ic_handoff_uses_only_word_84_bits_13_to_15_with_none_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12,
        m.call('Settings_Set', ESCAPE_IC, 0, 13)  # its own event's percent in word 76,
        m.call('Settings_Set', TARGETS, TARGETS_SH_COLOR, 2); m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 11)
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # and Target Practice's bits under it in word 84, with CPU DI's and the spare bits over it.
        m.cpu.mem_write(EXT + 84, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | 0x5ABC << 16).to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        mask = 7 << ESCAPE_IC_HANDOFF_SHIFT
        self.assertEqual(word(before) & mask, 0)
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), 0)  # 0 is None.
        for value in (1, 0, 1):
            m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, value)
            self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> ESCAPE_IC_HANDOFF_SHIFT & 7, word(after) & ~mask), (value, word(before)))
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (ESCAPE_IC_HANDOFFS, 7, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # Stored values past the choices are repaired to None, as word 76's rows are, and the rest of
        # the word stays.
        for stored in range(ESCAPE_IC_HANDOFFS, 8):
            m.cpu.mem_write(EXT + 84, (word(snapshot) & ~mask | stored << ESCAPE_IC_HANDOFF_SHIFT).to_bytes(4, 'little'))
            self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), 0)
            self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), word(snapshot) & ~mask)
        m.cpu.mem_write(EXT + 84, word(snapshot).to_bytes(4, 'little'))
        # Its neighbors' writes keep it, and they read as they were.
        m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 3); m.call('Settings_Set', ESCAPE_IC, 0, 20)
        self.assertEqual((m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), m.call('Settings_Get', ESCAPE_IC, 0)), (1, 20))
        self.assertEqual((m.call('Settings_Get', TARGETS, TARGETS_SH_COLOR), m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE)),
                         (2, 3))
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 16, 0x5ABC)

    def test_powershield_samus_pattern_uses_only_word_84_bits_29_30_with_short_hop_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12,
        for index, count in enumerate(PS_COUNTS): m.call('Settings_Set', 31, index, count - 1)  # Powershield's word 16,
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # and every row under it in word 84 (the Handoff Down Throw, which is a choice), with bit 31 set.
        around = (0x1ABCDD5E & ~(7 << ESCAPE_IC_HANDOFF_SHIFT)) | 1 << ESCAPE_IC_HANDOFF_SHIFT | 1 << 31
        m.cpu.mem_write(EXT + 84, around.to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        mask = 3 << PS_PATTERN_SHIFT
        self.assertEqual(m.call('Settings_Get', 31, PS_PATTERN), 0)  # 0 is Short Hop.
        for value in (1, 2, 0, 2):  # Platform, Random, Short Hop.
            m.call('Settings_Set', 31, PS_PATTERN, value)
            self.assertEqual(m.call('Settings_Get', 31, PS_PATTERN), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) >> PS_PATTERN_SHIFT & 3, word(after) & ~mask), (value, word(before)))
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (PS_PATTERNS, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', 31, PS_PATTERN, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # A stored 3 isn't a pattern: it's repaired to Short Hop, and the rest of the word stays.
        m.cpu.mem_write(EXT + 84, (word(snapshot) | mask).to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', 31, PS_PATTERN), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), word(snapshot) & ~mask)
        # Powershield's other rows, and its neighbours in word 84, read as they were.
        self.assertEqual(tuple(m.call('Settings_Get', 31, i) for i in range(len(PS_COUNTS))), tuple(n - 1 for n in PS_COUNTS))
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), 1)

    # Grab Punish's Mash Out Release (T11): word 84 bit 31, its top bit word 80 bit 31.
    def test_grab_punish_mash_out_release_takes_bit_31_of_words_84_and_80_with_ground_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 (Double Jump Height right under bit 31) and 12,
        m.call('Settings_Set', 31, PS_PATTERN, 2)  # Samus Pattern right under bit 31 in word 84,
        others = tuple(count - 1 for count in GRAB_PUNISH_COUNTS[:GP_MASH_RELEASE])
        for index, value in enumerate(others):  # and Grab Punish's other rows.
            m.call('Settings_Set', GRAB_PUNISH, index, value)
        word = lambda record, at: int.from_bytes(record[at:at + 4], 'little')
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual((word(before, 80) >> 31, word(before, 84) >> 31), (0, 0))
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_MASH_RELEASE), 0)  # Ground.
        for value in (1, 2, 0, 2, 1):  # Air, Random, Ground.
            m.call('Settings_Set', GRAB_PUNISH, GP_MASH_RELEASE, value)
            self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_MASH_RELEASE), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after, 84) >> 31, word(after, 80) >> 31), (value & 1, value >> 1))
            self.assertEqual((word(after, 84) & ~(1 << 31), word(after, 80) & ~(1 << 31)),
                             (word(before, 84), word(before, 80)))
            self.assertEqual(after[:80] + after[88:], before[:80] + before[88:])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (GRAB_PUNISH_COUNTS[GP_MASH_RELEASE], 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', GRAB_PUNISH, GP_MASH_RELEASE, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # A stored 3 isn't a choice: it's repaired to Ground, and the rest of both words stays.
        for at in (80, 84):
            m.cpu.mem_write(EXT + at, (word(snapshot, at) | 1 << 31).to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_MASH_RELEASE), 0)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual((word(after, 80), word(after, 84)), (word(snapshot, 80) & ~(1 << 31), word(snapshot, 84) & ~(1 << 31)))
        # Its neighbours read as they were.
        self.assertEqual(tuple(m.call('Settings_Get', GRAB_PUNISH, i) for i in range(GP_MASH_RELEASE)), others)
        self.assertEqual((m.call('Settings_Get', 31, PS_PATTERN), m.call('Settings_Get', TARGETS, TARGETS_DOUBLE_JUMP)), (2, 1))

    def test_only_version_25_and_later_records_own_mash_out_release(self):
        """Word 80 bit 31 was never written, but versions 23 and 24 end before word 84, whose
        spare score bytes the record builders set: neither reads as Air or Random."""
        for build, version, owned in ((self.version_23_record, 23, False), (self.version_24_record, 24, False),
                                      (self.version_25_record, 25, True)):
            self.setUp()
            m = self.m
            old = build()
            old[80:84] = (int.from_bytes(old[80:84], 'little') | 1 << 31).to_bytes(4, 'little')
            old[84:88] = (int.from_bytes(old[84:88], 'little') & ~(1 << 31)).to_bytes(4, 'little')
            m.cpu.mem_write(EXT, bytes(old))  # Bits 31 set and clear: Random, if it's owned.
            read = lambda: m.call('TMExtension_Read', EXT, GRAB_PUNISH, GP_MASH_RELEASE)
            self.assertEqual(read(), 2 if owned else 0, version)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old), version)  # Reading writes nothing.

    def test_powershield_height_range_keeps_word_16s_bits_and_takes_word_88_bit_31_as_its_top(self):
        m = self.m
        self.version_23_record()
        for index, count in enumerate(PS_COUNTS): m.call('Settings_Set', 31, index, count - 1)
        word88 = 0xA5 | 0x1A5 << 18  # Grabs-ercise's percents and Passing Practice Co-op's rows.
        m.cpu.mem_write(EXT + 88, word88.to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        word = lambda record, at: int.from_bytes(record[at:at + 4], 'little')
        for value in (5, 9, 8, 0, 2, 7, 4):
            m.call('Settings_Set', 31, PS_HEIGHT, value)
            self.assertEqual(m.call('Settings_Get', 31, PS_HEIGHT), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after, 16) >> 14 & 7, word(after, 88) >> PS_HEIGHT_TOP), (value & 7, value >> 3))
            self.assertEqual(word(after, 16) & ~(7 << 14), word(before, 16) & ~(7 << 14))
            self.assertEqual(word(after, 88) & ~(1 << PS_HEIGHT_TOP), word88)
            self.assertEqual(after[:8], HEADER)  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (PS_HEIGHTS, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', 31, PS_HEIGHT, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # 10 to 15 aren't ranges: repaired to Very Low to High (0), the rest of both words kept.
        for stored in (10, 15):
            record = bytearray(snapshot)
            record[16:20] = (word(record, 16) & ~(7 << 14) | (stored & 7) << 14).to_bytes(4, 'little')
            record[88:92] = (word88 | 1 << PS_HEIGHT_TOP).to_bytes(4, 'little')
            m.cpu.mem_write(EXT, bytes(record))
            self.assertEqual(m.call('Settings_Get', 31, PS_HEIGHT), 0)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after, 16) >> 14 & 7, word(after, 88)), (0, word88))
        self.assertEqual(tuple(m.call('Settings_Get', 31, i) for i in range(len(PS_COUNTS)) if i != PS_HEIGHT),
                         tuple(n - 1 for i, n in enumerate(PS_COUNTS) if i != PS_HEIGHT))

    def test_records_before_version_26_read_the_heights_low_bits_alone(self):
        m = self.m
        m.call('Settings_Set', 31, PS_HEIGHT, 3)  # Mid, in word 16, which they all own.
        for version, old in ((25, self.version_25_record()), (23, self.version_23_record())):
            with self.subTest(version=version):
                old[88:92] = b'\xFF' * 4  # Spare score bytes: not a top bit.
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_HEIGHT), 3)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
                for stored in (5, 7):  # An older build stored 0 to 4: these read as Random's range.
                    record = bytearray(old)
                    record[16:20] = (int.from_bytes(record[16:20], 'little') & ~(7 << 14) | stored << 14).to_bytes(4, 'little')
                    m.cpu.mem_write(EXT, bytes(record))
                    self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_HEIGHT), 0)
        # Migrating zeroes word 88, so Mid stays Mid.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('Settings_Get', 31, PS_HEIGHT), 3)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little') >> PS_HEIGHT_TOP, 0)

    def test_powershield_laser_pattern_and_falco_position_take_word_88_and_80_spare_bits(self):
        m = self.m
        self.version_23_record()
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 40); m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 200)
        m.call('Settings_Set', 31, PS_HEIGHT, 9)  # The height's top bit, above the pattern.
        word = lambda at: int.from_bytes(m.cpu.mem_read(EXT + at, 4), 'little')
        w80, w88 = word(80), word(88)
        self.assertEqual((w80 & 7, w88 >> PS_LASER_SHIFT & 7), (0, 0))  # Right and Short Hop are 0.
        self.assertEqual((m.call('Settings_Get', 31, PS_LASER), m.call('Settings_Get', 31, PS_POSITION)), (0, 0))
        for value in range(PS_LASERS):
            m.call('Settings_Set', 31, PS_LASER, value)
            self.assertEqual(m.call('Settings_Get', 31, PS_LASER), value)
            self.assertEqual(word(88), w88 & ~(7 << PS_LASER_SHIFT) | value << PS_LASER_SHIFT)
        for value in range(PS_POSITIONS):
            m.call('Settings_Set', 31, PS_POSITION, value)
            self.assertEqual(m.call('Settings_Get', 31, PS_POSITION), value)
            self.assertEqual(word(80), w80 & ~7 | value)
        self.assertEqual(m.call('Settings_Get', 31, PS_HEIGHT), 9)
        self.assertEqual(self.percent_range(lambda f, i: m.call('Settings_Get', f, i)), (40, 200))
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((PS_LASER, PS_LASERS), (PS_LASER, 0xFFFFFFFF), (PS_POSITION, PS_POSITIONS)):
            m.call('Settings_Set', 31, index, value)  # Out of range is ignored.
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # A stored 7 isn't a pattern: repaired to Short Hop, the rest of word 88 kept.
        m.cpu.mem_write(EXT + 88, (word(88) | 7 << PS_LASER_SHIFT).to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', 31, PS_LASER), 0)
        self.assertEqual(word(88), int.from_bytes(snapshot[88:92], 'little') & ~(7 << PS_LASER_SHIFT))
        self.assertEqual(m.call('Settings_Get', 31, PS_HEIGHT), 9)

    def test_records_before_version_26_read_the_laser_pattern_and_position_as_defaults(self):
        m = self.m
        for version, record in ((25, 'version_25_record'), (24, 'version_24_record'), (23, 'version_23_record')):
            with self.subTest(version=version):
                self.setUp()
                m = self.m
                old = getattr(self, record)()  # Word 80 bits 0-3 hold the old CPU Percent (80%, 9).
                old[88:92] = b'\xFF' * 4
                m.cpu.mem_write(EXT, bytes(old))
                read = lambda i: m.call('TMExtension_Read', EXT, 31, i)
                self.assertEqual((read(PS_LASER), read(PS_POSITION)), (0, 0))
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
                # Migrating frees the percent's bits and zeroes word 88: still the defaults.
                self.assertEqual((m.call('Settings_Get', 31, PS_LASER), m.call('Settings_Get', 31, PS_POSITION)), (0, 0))
                m.call('Settings_Set', 31, PS_POSITION, 7); m.call('Settings_Set', 31, PS_LASER, 6)
                self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little') & 15, 7)
                self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 88, 4), 'little') >> PS_LASER_SHIFT & 7, 6)
                self.assertEqual(self.percent_range(lambda f, i: m.call('Settings_Get', f, i)), (80, 80))

    def test_records_before_version_25_read_the_samus_pattern_as_short_hop_without_writing(self):
        m = self.m
        m.call('Settings_Set', 31, 3, 4)  # Powershield's height, in word 16, which they all own.
        random = (2 << PS_PATTERN_SHIFT).to_bytes(4, 'little')  # What a version 25 record would read as Random.
        for version, old in ((24, self.version_24_record()), (22, self.version_22_record())):
            with self.subTest(version=version):
                old[84:88] = random  # Spare score bytes are not a pattern.
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_PATTERN), 0)
                self.assertEqual(m.call('TMExtension_Read', EXT, 31, 3), 4)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 84: Short Hop, and a write lands in its bits alone.
        m.call('Settings_Set', 31, PS_PATTERN, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 84, 4), 'little'), 1 << PS_PATTERN_SHIFT)
        self.assertEqual(m.call('Settings_Get', 31, 3), 4)

    def test_records_before_version_25_read_the_handoff_as_none_without_writing(self):
        m = self.m
        m.call('Settings_Set', ESCAPE_IC, 0, 13)  # A percent in word 76, which they all own.
        down_throw = (1 << ESCAPE_IC_HANDOFF_SHIFT).to_bytes(4, 'little')  # What a version 25 record would read as Down Throw.
        for version, old in ((24, self.version_24_record()), (23, None), (22, self.version_22_record())):
            with self.subTest(version=version):
                if old is None:
                    old = self.version_24_record(); old[4:6] = bytes((23, 76))
                old[84:88] = down_throw  # Spare score bytes are not a handoff.
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, ESCAPE_IC, ESCAPE_IC_HANDOFF), 0)
                self.assertEqual(m.call('TMExtension_Read', EXT, ESCAPE_IC, 0), 13)  # Word 76 is still theirs.
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 84: None, and a write lands in its bits alone.
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 84, 4), 'little'), 1 << ESCAPE_IC_HANDOFF_SHIFT)
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, 0), 13)

    def test_grabercise_trajectory_di_uses_only_word_84_bits_16_17_and_19_with_none_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12,
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 80)  # its own event's in words 88 and 76,
        m.call('Settings_Set', GRABS, GRABS_SUCCESS, 1)
        m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 11); m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 1)
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # and Target Practice's and the Handoff's bits under it in word 84, with Late Frames OSD's
        # bit (On) between its two parts, and the other DI rows and the spare bits over them.
        m.cpu.mem_write(EXT + 84, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | 0xABC << 20).to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        mask = 3 << GRABS_DI_SHIFT | 1 << GRABS_DI_TOP_SHIFT
        self.assertEqual(word(before) & mask, 0)
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_DI), 0)  # 0 is None.
        for value in (1, 4, 0, 2, 3, 5, 6, 4):
            m.call('Settings_Set', GRABS, GRABS_DI, value)
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_DI), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            stored = (word(after) >> GRABS_DI_SHIFT & 3) | (word(after) >> GRABS_DI_TOP_SHIFT & 1) << 2
            self.assertEqual((stored, word(after) & ~mask), (value, word(before)))
            self.assertEqual(after[:84], before[:84])
            self.assertEqual(after[:8], HEADER)  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (GRABS_DIS, 8, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', GRABS, GRABS_DI, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # A stored 7 isn't a choice yet: it reads as None, and stays, as Grabs-ercise's other
        # spare values do, so a later choice can take it with no migration.
        for stored in range(GRABS_DIS, 8):
            stray = word(snapshot) & ~mask | (stored & 3) << GRABS_DI_SHIFT | (stored >> 2) << GRABS_DI_TOP_SHIFT
            m.cpu.mem_write(EXT + 84, stray.to_bytes(4, 'little'))
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_DI), 0)
            self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), stray)
        m.cpu.mem_write(EXT + 84, word(snapshot).to_bytes(4, 'little'))
        # Its neighbors' writes keep it, and they read as they were.
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 0); m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 3)
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 200); m.call('Settings_Set', GRABS, GRABS_MOVEMENT, 1)
        m.call('Settings_Set', GRABS, GRABS_LATE_OSD, 1); m.call('Settings_Set', GRABS, GRABS_SDI_AMOUNT, 3)
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_DI), 4)
        self.assertEqual((m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE),
                          self.percent_range(lambda f, i: m.call('Settings_Get', f, i)),
                          m.call('Settings_Get', GRABS, GRABS_SUCCESS)),
                         (0, 3, (80, 200), 1))
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 23, 0xABC >> 3)  # Smash DI Amount changed.

    def test_grabercise_smash_di_and_asdi_use_only_word_84_bits_20_to_28_each_0_by_default(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12,
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MIN, 80)  # its own event's in words 88 and 76,
        m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 11); m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 1)
        m.call('Settings_Set', GRABS, GRABS_DI, GRABS_DI_RANDOM)  # and the rows under them in word 84,
        m.call('Settings_Set', GRABS, GRABS_LATE_OSD, 0)
        word = lambda record: int.from_bytes(record[84:88], 'little')
        spare = word(m.cpu.mem_read(EXT, REGION_SIZE)) | 5 << 29  # and spare bits over them.
        m.cpu.mem_write(EXT + 84, spare.to_bytes(4, 'little'))
        for index, shift, count in ((GRABS_SDI_AMOUNT, 20, 8), (GRABS_SDI_DIR, 23, 8), (GRABS_ASDI, 26, 7)):
            with self.subTest(index=index):
                before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                mask = 7 << shift
                self.assertEqual((word(before) & mask, m.call('Settings_Get', GRABS, index)), (0, 0))  # 0 is the default.
                for value in (1, count - 1, 0, count // 2):
                    m.call('Settings_Set', GRABS, index, value)
                    self.assertEqual(m.call('Settings_Get', GRABS, index), value)
                    after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                    self.assertEqual((word(after) >> shift & 7, word(after) & ~mask), (value, word(before)))
                    self.assertEqual((after[:84], after[:8]), (before[:84], HEADER))  # No version bump.
                snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                for value in (count, 0xFFFFFFFF):  # Out of range is ignored.
                    m.call('Settings_Set', GRABS, index, value)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # ASDI's 7 isn't a choice yet: it reads as Auto, and stays.
        stray = word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) | 7 << 26
        m.cpu.mem_write(EXT + 84, stray.to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_ASDI), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))), stray)
        # The rows under them still read as they were, and the spare bits stay.
        self.assertEqual((m.call('Settings_Get', GRABS, GRABS_DI), m.call('Settings_Get', GRABS, GRABS_LATE_OSD),
                          m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_HANDOFF), m.call('Settings_Get', TARGETS, TARGETS_LOW_LINE),
                          m.call('Settings_Get', GRABS, GRABS_PERCENT_MIN)), (GRABS_DI_RANDOM, 0, 1, 11, 80))
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 29, 5)

    def test_records_before_version_25_read_the_di_rows_as_their_defaults_without_writing(self):
        m = self.m
        # What a version 25 record would read as Natural, 6 Smash DIs Down and ASDI Towards.
        di = (1 << GRABS_DI_SHIFT | 6 << 20 | 7 << 23 | 2 << 26).to_bytes(4, 'little')
        for version, old in ((24, self.version_24_record()), (23, None), (22, self.version_22_record())):
            with self.subTest(version=version):
                if old is None:
                    old = self.version_24_record(); old[4:6] = bytes((23, 76))
                for spare in (di, b'\xFF' * 4):  # Spare score bytes are not a DI.
                    old[84:88] = spare
                    m.cpu.mem_write(EXT, bytes(old))
                    for index in (GRABS_DI, GRABS_SDI_AMOUNT, GRABS_SDI_DIR, GRABS_ASDI):
                        self.assertEqual(m.call('TMExtension_Read', EXT, GRABS, index), 0)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating zeroes word 84: None, and a write lands in its bits alone.
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_DI), 0)
        m.call('Settings_Set', GRABS, GRABS_DI, GRABS_DI_RANDOM)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 84, 4), 'little'), 1 << GRABS_DI_TOP_SHIFT)

    def test_grabercise_late_frames_osd_uses_only_word_84_bit_18_with_on_stored_as_0(self):
        m = self.m
        self.version_23_record()  # Settings in words 80 and 12,
        m.call('Settings_Set', GRABS, GRABS_DI, 1)  # and CPU DI's low bits, Target Practice's and the Handoff's under it,
        m.call('Settings_Set', TARGETS, TARGETS_LOW_LINE, 11); m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 1)
        word = lambda record: int.from_bytes(record[84:88], 'little')
        # and its top bit, the other DI rows and the spare bits over it.
        m.cpu.mem_write(EXT + 84, (word(m.cpu.mem_read(EXT, REGION_SIZE)) | 0x155E << 19).to_bytes(4, 'little'))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        bit = 1 << GRABS_LATE_OSD_SHIFT
        self.assertEqual((word(before) & bit, m.call('Settings_Get', GRABS, GRABS_LATE_OSD)), (0, 1))  # 0 is On.
        for value in (0, 1, 0):
            m.call('Settings_Set', GRABS, GRABS_LATE_OSD, value)
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_LATE_OSD), value)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((word(after) & bit, word(after) & ~bit), (0 if value else bit, word(before)))
            self.assertEqual((after[:84], after[:8]), (before[:84], HEADER))  # No version bump.
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for value in (2, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', GRABS, GRABS_LATE_OSD, value)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # Its neighbors' writes keep it.
        m.call('Settings_Set', GRABS, GRABS_DI, 0); m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 0)
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_LATE_OSD), 0)
        self.assertEqual(word(bytes(m.cpu.mem_read(EXT, REGION_SIZE))) >> 19, 0x155E)

    def test_records_before_version_25_read_late_frames_osd_as_on_without_writing(self):
        m = self.m
        off = (1 << GRABS_LATE_OSD_SHIFT).to_bytes(4, 'little')  # What a version 25 record would read as Off.
        for version, old in ((24, self.version_24_record()), (22, self.version_22_record())):
            with self.subTest(version=version):
                old[84:88] = off
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, GRABS, GRABS_LATE_OSD), 1)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_LATE_OSD), 1)  # Migrated: word 84's zeros, On.

    def test_all_events_keeps_its_own_cursor_in_word_80_and_leaves_byte_5_alone(self):
        m = self.m
        place = lambda: (m.call('Settings_Get', EVENT_PAGE, 0), m.call('Settings_Get', EVENT_SELECTION, 0))
        word = lambda: int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little')
        untouched = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        # The categorized pages alone never make the extension record.
        m.call('Settings_Set', EVENT_PAGE, 0, 2); m.call('Settings_Set', EVENT_SELECTION, 0, 7)
        m.call('Settings_Set', EVENT_PAGE, 0, 2)
        self.assertEqual(place(), (2, 7))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), untouched)
        m.call('Settings_Set', TARGETS, 0, 200); m.call('Settings_Set', 11, RANDALL_TIMER, 1)  # Bits 10-17 and 20.
        neighbors = word()
        core = bytes(m.cpu.mem_read(RECORD, 44))
        m.call('Settings_Set', EVENT_PAGE, 0, ALL_EVENTS)
        self.assertEqual(place(), (ALL_EVENTS, 0))
        for selection in (37, 63, 1):
            m.call('Settings_Set', EVENT_SELECTION, 0, selection)
            self.assertEqual(place(), (ALL_EVENTS, selection))
            self.assertEqual(word(), neighbors | 1 << 21 | selection << 22)
            self.assertEqual(bytes(m.cpu.mem_read(RECORD, 44)), core)  # Byte 5 keeps Character-specific's 7.
        m.call('Settings_Set', EVENT_SELECTION, 0, 64)  # Past its six bits: ignored.
        self.assertEqual(place(), (ALL_EVENTS, 1))
        # Back to the page it was entered from: both cursors are still there.
        m.call('Settings_Set', EVENT_PAGE, 0, 2)
        self.assertEqual((place(), word()), ((2, 7), neighbors | 1 << 22))
        m.call('Settings_Set', EVENT_PAGE, 0, ALL_EVENTS)
        self.assertEqual(place(), (ALL_EVENTS, 1))
        # Any other page starts at the top, and that's what's remembered under All Events.
        m.call('Settings_Set', EVENT_PAGE, 0, 3)
        self.assertEqual(place(), (3, 0))
        self.assertEqual(m.cpu.mem_read(RECORD + 5, 1)[0], 3)
        m.call('Settings_Set', EVENT_PAGE, 0, 1)
        self.assertEqual(place(), (1, 0))
        m.call('Settings_Set', EVENT_PAGE, 0, 5)  # Not a page: ignored.
        self.assertEqual(place(), (1, 0))
        self.assertEqual((m.call('Settings_Get', TARGETS, 0), m.call('Settings_Get', 11, RANDALL_TIMER)), (200, 1))
        # It's internal: only EVENT_PAGE and EVENT_SELECTION write it.
        before = word()
        m.call('Settings_Set', EVENT_LIST, 0, 1); m.call('Settings_Set', EVENT_LIST, 1, 9)
        self.assertEqual(word(), before)
        self.assertEqual(tuple(m.call('Settings_Get', EVENT_LIST, i) for i in range(2)), (0, 1))

    def test_version_22_records_read_the_categorized_pages_without_writing(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('TMExtension_Read', EXT, EVENT_LIST, i) for i in range(2)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        m.cpu.mem_write(RECORD + 5, bytes((5 << 2 | 1,)))  # General Tech, its sixth event.
        self.assertEqual((m.call('Settings_Get', EVENT_PAGE, 0), m.call('Settings_Get', EVENT_SELECTION, 0)), (1, 5))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 0)  # Migrated: word 80 zeroed.

    def test_version_22_records_read_cpu_movement_as_random(self):
        m = self.m
        old = self.version_22_record()
        old[80:84] = b'\xFF' * 4  # Version 22 never owned word 80.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, GRABS, GRABS_MOVEMENT), 0)
        self.assertEqual(m.call('Settings_Get', GRABS, GRABS_MOVEMENT), 0)  # Migrated: word 80 zeroed.

    def test_tech_followup_keeps_spotdodge_punishs_bit_and_takes_word_80_bits_4_and_5(self):
        m = self.m
        m.call('Settings_Set', GRABS, GRABS_PERCENT_MAX, 200)  # Word 88. Word 80's bits 0-3 are free (T11).
        word = lambda offset: int.from_bytes(m.cpu.mem_read(EXT + offset, 4), 'little')
        for value in list(range(6)) + [0]:  # None, Spotdodge, Roll Away, Roll In, Shine, Random.
            m.call('Settings_Set', 27, TECH_FOLLOWUP, value)
            self.assertEqual(m.call('Settings_Get', 27, TECH_FOLLOWUP), value)
            self.assertEqual(word(9) >> 14 & 1, value & 1)  # Spotdodge Punish's bit is the low bit.
            self.assertEqual(word(80), (value >> 1) << 4)
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX), 200)
        for value in (6, 7):  # Not choices: ignored.
            m.call('Settings_Set', 27, TECH_FOLLOWUP, value)
            self.assertEqual(m.call('Settings_Get', 27, TECH_FOLLOWUP), 0)
        # A damaged 6 or 7 repairs to None, keeping the rest of both words.
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 4)
        word9 = word(9)
        for stored in (6, 7):
            m.cpu.mem_write(EXT + 9, (word9 | (stored & 1) << 14).to_bytes(4, 'little'))
            m.cpu.mem_write(EXT + 80, ((stored >> 1) << 4 | 0xABCD00).to_bytes(4, 'little'))
            self.assertEqual(m.call('Settings_Get', 27, TECH_FOLLOWUP), 0)
            self.assertEqual((word(9), word(80)), (word9, 0xABCD00))
            self.assertEqual(m.call('Settings_Get', GRABS, GRABS_PERCENT_MAX), 200)

    def test_older_records_read_the_followup_from_word_9_alone(self):
        m = self.m
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 1)  # Spotdodge, as Spotdodge Punish On saved.
        old = self.version_22_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Version 22 never owned word 80.
            old[80:84] = spare
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, 27, TECH_FOLLOWUP), 1)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
        # Migrating keeps Spotdodge, and the high bits start clear.
        self.assertEqual(m.call('Settings_Get', 27, TECH_FOLLOWUP), 1)
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 80, 4), 'little'), 0)
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 5)
        self.assertEqual(m.call('Settings_Get', 27, TECH_FOLLOWUP), 5)

    def test_version_21_records_read_the_grabercise_defaults_without_writing(self):
        m = self.m
        old = self.version_21_record()
        for spare in (bytes(8), b'\xFF' * 8):  # Version 21 never owned words 76 and 80, nor 88.
            old[76:84] = spare; old[88:92] = spare[:4]
            m.cpu.mem_write(EXT, bytes(old))
            read = lambda index: m.call('TMExtension_Read', EXT, GRABS, index)
            self.assertEqual(tuple(read(i) for i in range(len(GRABS_COUNTS))), GRABS_DEFAULTS)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_version_20_records_read_the_passing_defaults_without_writing(self):
        m = self.m
        old = self.version_20_record()
        for spare in (bytes(4), b'\xFF' * 4):  # Version 20 never owned word 72.
            old[72:76] = spare
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(tuple(m.call('TMExtension_Read', EXT, PASSING, i) for i in range(len(PASSING_COUNTS))),
                             PASSING_DEFAULTS)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))

    def test_knockback_distance_uses_only_word_68_bits_29_to_31(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        m.call('Settings_Set', EDGEGUARD, EG_FALCO_SIDEB, 31)  # The neighbor below it.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for stored in range(1, 6):
            m.call('Settings_Set', EDGEGUARD, EG_KB_DISTANCE, stored)
            self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_KB_DISTANCE), stored)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            word = int.from_bytes(after[68:72], 'little')
            self.assertEqual(word >> 29, stored)
            self.assertEqual(after[:68] + after[72:], before[:68] + before[72:])
            self.assertEqual(word & 0x1FFFFFFF, int.from_bytes(before[68:72], 'little'))

    def test_spacie_side_b_masks_use_only_word_68_bits_19_to_28(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        m.call('Settings_Set', GRAB_PUNISH, 4, 2); m.call('Settings_Set', UPB_SWEETSPOT, UPB_CAMERA, 1)  # Word 68's neighbors.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for fox, falco in ((31, 0), (0, 31), (21, 10)):
            m.call('Settings_Set', EDGEGUARD, EG_FOX_SIDEB, fox); m.call('Settings_Set', EDGEGUARD, EG_FALCO_SIDEB, falco)
            self.assertEqual((m.call('Settings_Get', EDGEGUARD, EG_FOX_SIDEB), m.call('Settings_Get', EDGEGUARD, EG_FALCO_SIDEB)),
                             (fox, falco))
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            word = int.from_bytes(after[68:72], 'little')
            self.assertEqual((word >> 19 & 31, word >> 24 & 31), (fox, falco))
            self.assertEqual(after[:68] + after[72:], before[:68] + before[72:])
            self.assertEqual(word & ~(0x3FF << 19), int.from_bytes(before[68:72], 'little'))
        self.assertEqual((m.call('Settings_Get', GRAB_PUNISH, 4), m.call('Settings_Get', UPB_SWEETSPOT, UPB_CAMERA)), (2, 1))
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, 8), 1)  # Fox's first mask is its own field.

    def test_up_b_marth_keeps_a_saved_off_and_stores_down_tilt_in_its_top_bit(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        def stored():
            record = m.cpu.mem_read(EXT, REGION_SIZE)
            return (record[70] >> 1) & 1, record[59] >> 7  # Word 68 bit 17, byte 59 bit 7.
        self.assertEqual(stored(), (0, 0))
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_MARTH, MARTH_OFF)
        self.assertEqual(stored(), (1, 0))  # What Off was when this row was one bit.
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_MARTH), MARTH_OFF)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_MARTH, MARTH_DTILT)
        self.assertEqual(stored(), (0, 1))
        self.assertEqual(m.call('Settings_Get', UPB_SWEETSPOT, UPB_MARTH), MARTH_DTILT)
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_MARTH, MARTH_FSMASH)
        self.assertEqual(stored(), (0, 0))

    def test_up_b_marths_top_bit_leaves_the_edgeguard_camera_and_percents_alone(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', UPB_SWEETSPOT, UPB_MARTH, MARTH_DTILT)
        after = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        after[59] &= 0x7F
        self.assertEqual(bytes(after), before)

    def test_event_menus_round_trip_in_word_68_reject_and_repair_invalid_values(self):
        m = self.m
        core = m.record()
        fields = ((GRAB_PUNISH, GRAB_PUNISH_COUNTS), (UPB_SWEETSPOT, UPB_COUNTS))
        def saved(machine=m):
            return tuple(tuple(machine.call('Settings_Get', f, i) for i in range(len(c))) for f, c in fields)
        self.assertEqual(saved(), (GRAB_PUNISH_DEFAULTS, UPB_DEFAULTS))  # Without a record.
        m.call('Settings_Set', EDGEGUARD, 19, 9)  # Samus, the end of word 64 just before.
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[68:72], EVENT_MENU_BYTES)
        values = [list(GRAB_PUNISH_DEFAULTS), list(UPB_DEFAULTS)]
        for n, (field, counts) in enumerate(fields):
            for index, count in enumerate(counts):
                for value in range(count):
                    m.call('Settings_Set', field, index, value)
                    values[n][index] = value
                    self.assertEqual(saved(), tuple(map(tuple, values)))
                snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
                for value in (count, 0xFFFFFFFF):  # Out of range is ignored,
                    m.call('Settings_Set', field, index, value)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
            m.call('Settings_Set', field, len(counts), 0)  # and so is another index.
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        # Only word 68 changes, but for Teammate Percent, the enemy's team, the
        # top bits, Up-B Sweetspot's Landing Line (word 80 bit 28) and Mash Out
        # Release (word 84 bit 31, its top bit word 80 bit 31), last set to Random.
        def others(record):
            record = bytearray(record)
            record[23] &= 0x3F; record[34] &= 0x3F; record[35] &= 0x7F; record[50] &= 0x1F; record[83] &= 0x6F
            record[87] &= 0x7F
            return bytes(record[:68] + record[76:])
        self.assertEqual(others(after), others(before))
        self.assertEqual((after[23] >> 6, after[34] >> 6, after[35] >> 7, after[50] >> 5, after[83] >> 4 & 1,
                          after[83] >> 7, after[87] >> 7), (2, 3, 1, 2, 1, 1, 0))
        word = int.from_bytes(after[68:72], 'little')
        self.assertEqual(word & ~0x7FFFF, 0)  # Bits 19-31 stay spare.
        self.assertEqual(m.record(), core)
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, 19), 9)
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, after)
        self.assertEqual(saved(fresh), tuple(map(tuple, values)))
        # A damaged Enemy Percent (15, with its top bit), CPU Mashing (7, with
        # its) and Teammate Facing (3) repair to their defaults and leave their neighbors.
        m.cpu.mem_write(EXT + 68, (word | 7 << 6 | 3 << 9 | 3 << 11).to_bytes(4, 'little'))
        self.assertEqual(saved(), ((7, 7, 3, 10, 2, 0, 1, 2, 2, 26, 26, 2), (1, 1, 2, 1, 1)))
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 68, 4), 'little'),
                         word & ~(7 << 6 | 3 << 9 | 3 << 11) | 3 << 6 | 2 << 9)
        self.assertEqual((m.cpu.mem_read(EXT + 34, 1)[0] >> 6, m.cpu.mem_read(EXT + 35, 1)[0] >> 7), (2, 0))

    def test_recovery_menu_defaults_match_saved_initial_masks(self):
        # settings_extension.c and recovery.c build into different DATs; keep
        # each saved mask's initial value equal to its menu's default rows.
        source = (ROOT / 'src' / 'recovery.c').read_text()
        menus = ('Fox', 'Falco', 'Sheik', 'Falcon', 'Marth', 'Yoshi', 'Peach', 'Luigi', 'DrMario',
                 'IceClimbers', 'Puff', 'Samus')
        # Fox's and Falco's first mask keeps its six pre-side-B bits: rows 0-2,
        # Double Jump (row 4), then Instant (row 6, the old Illusion bit) and Fast
        # Fall (row 5). Their other side-B rows are a second mask, and To Ledge
        # (row 3) a bit of its own (SpacieSavedRows in edgeguard.c). Luigi's first
        # mask keeps Fast Mashing (now row 6) in bit 4, and rows 4-5 are a second.
        spacie_first, spacie_sideb, spacie_upb = (0, 1, 2, 4, 6, 5), range(7, 12), (3,)
        for offset, menu in enumerate(menus):
            body = source.split('static EventOption RecOptions_%s[] = {' % menu, 1)[1].split('\n};', 1)[0]
            rows = body.split('.kind = OPTKIND_TOGGLE')[1:]
            on = [('.val = 1' in text) for text in rows]
            index = 8 + offset
            masks = [(range(len(rows)), index)]
            if menu in ('Fox', 'Falco'):
                self.assertEqual(len(rows), len(spacie_first) + len(spacie_sideb) + len(spacie_upb), menu)
                masks = [(spacie_first, index), (spacie_sideb, EG_FOX_SIDEB if menu == 'Fox' else EG_FALCO_SIDEB),
                         (spacie_upb, EG_FOX_UPB if menu == 'Fox' else EG_FALCO_UPB)]
            elif menu == 'Luigi':
                self.assertEqual(len(rows), 7, menu)
                masks = [((0, 1, 2, 3, 6), index), ((4, 5), EG_LUIGI2)]
            for saved_rows, pref in masks:
                mask = sum(1 << bit for bit, row in enumerate(saved_rows) if on[row])
                self.assertEqual(mask, EDGEGUARD_DEFAULTS[pref], menu)
                self.assertEqual(1 << len(saved_rows), EDGEGUARD_COUNTS[pref], menu)

    def test_edgeguard_preferences_round_trip_reject_and_repair_invalid_values(self):
        m = self.m
        core = m.record()
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_COUNT)), EDGEGUARD_DEFAULTS)
        m.call('Settings_Set', COSTUME, 1, 4)  # The neighbor just before the Edgeguard words.
        values = list(EDGEGUARD_DEFAULTS)
        for index, count in enumerate(EDGEGUARD_COUNTS):
            for value in sorted({0, 1, count // 2, count - 1}):
                m.call('Settings_Set', EDGEGUARD, index, value)
                values[index] = value
                self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_COUNT)), tuple(values))
            snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8))
            for value in (count, 0xFFFFFFFF):
                m.call('Settings_Set', EDGEGUARD, index, value)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8)), snapshot)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8))
        for index in (EG_COUNT, 0xFFFFFFFF):
            m.call('Settings_Set', EDGEGUARD, index, 1)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8)), snapshot)
        self.assertEqual(m.call('Settings_Get', COSTUME, 1), 4)
        self.assertEqual(m.record(), core)
        self.assertEqual(bytes(m.cpu.mem_read(EXT + OWNED_SIZE, REGION_SIZE - OWNED_SIZE)), b'\xA5' * (REGION_SIZE - OWNED_SIZE))
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, bytes(m.cpu.mem_read(EXT, REGION_SIZE)))
        self.assertEqual(tuple(fresh.call('Settings_Get', EDGEGUARD, i) for i in range(EG_COUNT)), tuple(values))
        # A damaged Player Percent (999..1023) repairs to 0% and leaves its neighbors.
        word = int.from_bytes(m.cpu.mem_read(EXT + 56, 4), 'little') | 1023
        m.cpu.mem_write(EXT + 56, word.to_bytes(4, 'little'))
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, 4), 0)
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in (5, 6)), tuple(values[5:7]))

    def test_edgeguard_player_position_reads_close_from_existing_saves_and_uses_only_word_60_top_bits(self):
        m = self.m
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_POSITION), 1)  # Close without a record.
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        # A new record, like every record from before this setting, has bits 30-31 of word 60 clear.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 60, 4), 'little') >> 30, 0)
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_POSITION), 1)  # Close.
        before = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        for position, stored in ((0, 3), (1, 0), (2, 1), (3, 2)):
            m.call('Settings_Set', EDGEGUARD, EG_POSITION, position)
            self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_POSITION), position)
            after = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            word = int.from_bytes(after[60:64], 'little')
            self.assertEqual(word >> 30, stored)
            # Nothing else in the record changes, including Hit Strength and Marth in word 60.
            after[63] &= 0x3F
            self.assertEqual(bytes(after), bytes(before))
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_POSITION)),
                         EDGEGUARD_DEFAULTS[:EG_POSITION])

    def test_edgeguard_camera_keeps_zoomed_out_in_word_56_bit_30_and_half_zoomed_out_in_the_global_flags(self):
        m = self.m
        EventColorTests.card_ready(m)  # So a change saves.
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_CAMERA), 0)  # Normal without a record.
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        flags = EXT - COLORS - GLOBALS
        # A new record, like every record from before this setting, has bit 30 of word 56 clear,
        # and every record that owns the global flags zeroed them.
        self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 56, 4), 'little') >> 30, 0)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes(GLOBALS))
        before = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        for camera, low, top in ((EG_CAMERA_ZOOMED_OUT, 1, 0), (EG_CAMERA_HALF, 0, 1), (0, 0, 0),
                                 (EG_CAMERA_HALF, 0, 1), (EG_CAMERA_ZOOMED_OUT, 1, 0)):
            m.call('TestClearDirty')
            m.call('Settings_Set', EDGEGUARD, EG_CAMERA, camera)
            # Each change saves, Half Zoomed Out's too, though it may leave the record as it was.
            self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', EDGEGUARD, EG_CAMERA)), (1, camera))
            after = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual(int.from_bytes(after[56:60], 'little') >> 30, low)
            self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((0, 0, 0, top << 2)))
            # Nothing else in the record changes, including the CPU percents in word 56.
            after[59] &= 0xBF
            self.assertEqual(bytes(after), bytes(before))
        m.call('TestClearDirty')
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_ZOOMED_OUT)  # No change, no save.
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 3)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', EDGEGUARD, EG_CAMERA)), (0, EG_CAMERA_ZOOMED_OUT))
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_CAMERA)),
                         EDGEGUARD_DEFAULTS[:EG_CAMERA])
        # Escape ICs Grab's Handoff Precision shares byte 3: each keeps the other's bits.
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_HALF)
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 3)
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\x07')
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_CAMERA), EG_CAMERA_HALF)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 0)
        self.assertEqual((bytes(m.cpu.mem_read(flags + 3, 1)), m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION)),
                         (b'\x03', 3))
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 0)
        # Byte 3's free bits are ignored and kept.
        m.cpu.mem_write(flags + 3, b'\xF8')
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_CAMERA), 0)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_HALF)
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\xFC')
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 0)
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\xF8')
        m.cpu.mem_write(flags + 3, b'\x00')
        # Both bits, a stored 3, aren't a choice: they read as Normal.
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_ZOOMED_OUT)
        m.cpu.mem_write(flags + 3, b'\x04')
        self.assertEqual(m.call('TMExtension_Read', EXT, EDGEGUARD, EG_CAMERA), 0)
        # A version 27 record doesn't own the global flags: it reads word 56's bit alone, so a
        # saved Zoomed Out stays Zoomed Out.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, EDGEGUARD, EG_CAMERA), EG_CAMERA_ZOOMED_OUT)
        old[59] &= 0xBF
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, EDGEGUARD, EG_CAMERA), 0)

    def test_edgeguard_side_reads_random_from_existing_saves_and_uses_only_word_20_bits_24_25(self):
        m = self.m
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_SIDE), 0)  # Random without a record.
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        # A new record, like every record from before this setting, has bits 24-25 of word 20 clear.
        self.assertEqual(m.cpu.mem_read(EXT + 23, 1)[0] & 3, 0)
        before = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        for side in (1, 2, 0, 2):
            m.call('Settings_Set', EDGEGUARD, EG_SIDE, side)
            self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_SIDE), side)
            after = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual(after[23] & 3, side)
            # Nothing else in the record changes, including Blast Zone Overlay in byte 22.
            after[23] &= 0xFC
            self.assertEqual(bytes(after), bytes(before))
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', EDGEGUARD, EG_SIDE, 3)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        # An invalid side (padding an old record kept) reads as Random.
        m.cpu.mem_write(EXT + 23, bytes((m.cpu.mem_read(EXT + 23, 1)[0] | 3,)))
        self.assertEqual(m.call('Settings_Get', EDGEGUARD, EG_SIDE), 0)
        self.assertEqual(tuple(m.call('Settings_Get', EDGEGUARD, i) for i in range(EG_SIDE)),
                         EDGEGUARD_DEFAULTS[:EG_SIDE])

    def test_costumes_round_trip_reject_and_repair_invalid_values(self):
        m = self.m
        core = m.record()
        m.call('Settings_Set', GRID, 21, 30)  # The last cell borders the costume bytes.
        m.call('Settings_Set', COSTUME, 0, 5); m.call('Settings_Set', COSTUME, 1, 2)
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 50, 2)), b'\x05\x02')
        self.assertEqual(m.call('Settings_Get', GRID, 21), 30)
        self.assertEqual(m.record(), core)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((0, 6), (1, 0xFFFFFFFF), (2, 1)):
            m.call('Settings_Set', COSTUME, index, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        m.cpu.mem_write(EXT + 51, b'\x0E')  # A damaged costume (6) repairs to Default,
        self.assertEqual((m.call('Settings_Get', COSTUME, 0), m.call('Settings_Get', COSTUME, 1)), (5, 0))
        self.assertEqual(m.cpu.mem_read(EXT + 51, 1)[0], 0x08)  # leaving the spare bits 3-4 alone.

    def test_teammate_percent_shares_the_human_costume_byte_without_disturbing_it(self):
        m = self.m
        core = m.record()
        m.call('Settings_Set', COSTUME, 0, 5)
        for percent in range(11):
            m.call('Settings_Set', GRAB_PUNISH, GP_MATE_PERCENT, percent)
            self.assertEqual(m.cpu.mem_read(EXT + 50, 1)[0], 5 | (percent & 7) << 5)
            self.assertEqual(m.call('Settings_Get', COSTUME, 0), 5)
        m.call('Settings_Set', COSTUME, 0, 2)  # And a costume change keeps the percent.
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_MATE_PERCENT), 10)
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 4, 2)), bytes((CURRENT, PAYLOAD)))
        self.assertEqual(m.record(), core)
        m.cpu.mem_write(EXT + 50, bytes((2 | 7 << 5,)))  # A damaged percent keeps the costume.
        self.assertEqual((m.call('Settings_Get', GRAB_PUNISH, GP_MATE_PERCENT), m.call('Settings_Get', COSTUME, 0)), (0, 2))
        self.assertEqual((m.cpu.mem_read(EXT + 50, 1)[0], m.cpu.mem_read(EXT + 34, 1)[0] >> 7), (2, 0))

    def test_grab_punish_top_bits_leave_their_neighbors_in_word_32_alone(self):
        m = self.m
        rows = (GP_PERCENT, GP_MATE_PERCENT, GP_MASH)
        position, height = 2, 3  # TM_LOW_LASER_POSITION, TM_LOW_LASER_HEIGHT
        def top():
            return tuple(m.call('Settings_Get', GRAB_PUNISH, row) for row in rows)
        def neighbors():
            return (m.call('Settings_Get', LEDGEGRAB_RESET, 0), m.call('Settings_Get', LOW_LASER, position),
                    m.call('Settings_Get', LOW_LASER, height), m.cpu.mem_read(EXT + 34, 1)[0] & 15)
        m.call('Settings_Set', LEDGEGRAB_RESET, 0, 2)
        m.call('Settings_Set', LOW_LASER, position, 9)
        m.call('Settings_Set', LOW_LASER, height, 4)
        m.cpu.mem_write(EXT + 34, bytes((m.cpu.mem_read(EXT + 34, 1)[0] | 7,)))  # The last OSD's color nibble.
        for values in ((10, 10, 5), (0, 0, 0), (6, 9, 4)):  # High, low, then mixed.
            for row, value in zip(rows, values):
                m.call('Settings_Set', GRAB_PUNISH, row, value)
            self.assertEqual(top(), values)
            self.assertEqual(neighbors(), (2, 9, 4, 7))
        m.call('Settings_Set', LEDGEGRAB_RESET, 0, 0)  # And they leave the top bits alone.
        m.call('Settings_Set', LOW_LASER, height, 1)
        self.assertEqual(top(), (6, 9, 4))

    def test_the_old_percents_need_no_top_bit_so_earlier_saves_read_the_same(self):
        m = self.m
        for percent in range(6):
            m.call('Settings_Set', GRAB_PUNISH, GP_PERCENT, percent)
            m.call('Settings_Set', GRAB_PUNISH, GP_MATE_PERCENT, percent)
            self.assertEqual(m.cpu.mem_read(EXT + 34, 1)[0] & 0xC0, 0)
            self.assertEqual(int.from_bytes(m.cpu.mem_read(EXT + 68, 4), 'little') >> 6 & 7, percent)

    def test_release_hit_success_is_on_when_its_bit_is_clear(self):
        m = self.m
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_RELEASE_HITS), 1)  # Without a record.
        def bit():
            return int.from_bytes(m.cpu.mem_read(EXT + 68, 4), 'little') >> 13 & 1
        m.call('Settings_Set', GRAB_PUNISH, GP_RELEASE_HITS, 0)
        self.assertEqual((bit(), m.call('Settings_Get', GRAB_PUNISH, GP_RELEASE_HITS)), (1, 0))
        m.call('Settings_Set', GRAB_PUNISH, GP_RELEASE_HITS, 1)
        self.assertEqual((bit(), m.call('Settings_Get', GRAB_PUNISH, GP_RELEASE_HITS)), (0, 1))

    def test_team_colors_are_saved_apart_from_the_costumes(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 3); m.call('Settings_Set', COSTUME, 1, 4)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', GRAB_PUNISH, GP_YOUR_TEAM, 2); m.call('Settings_Set', GRAB_PUNISH, GP_ENEMY_TEAM, 1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(int.from_bytes(after[68:72], 'little') >> 14 & 3, 2)
        self.assertEqual(after[23] >> 6, 1)
        self.assertEqual((after[50], after[51]), (before[50], before[51]))
        self.assertEqual((m.call('Settings_Get', COSTUME, 0), m.call('Settings_Get', COSTUME, 1)), (3, 4))
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, after)
        self.assertEqual((fresh.call('Settings_Get', GRAB_PUNISH, GP_YOUR_TEAM), fresh.call('Settings_Get', GRAB_PUNISH, GP_ENEMY_TEAM)), (2, 1))
        record = bytearray(after); record[23] |= 0xC0  # A team that doesn't exist reads as Red.
        m.cpu.mem_write(EXT, bytes(record))
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_ENEMY_TEAM), 0)
        self.assertEqual(m.call('Settings_Get', GRAB_PUNISH, GP_YOUR_TEAM), 2)
        self.assertEqual(m.cpu.mem_read(EXT + 23, 1)[0] >> 6, 3)  # Word 20's padding is left alone.

    def test_egg_spawn_options_share_the_last_grid_byte_without_disturbing_it(self):
        m = self.m
        core = m.record()
        self.assertEqual((m.call('Settings_Get', EGGS_SPAWN, 0), m.call('Settings_Get', EGGS_SPAWN, 1)), (0, 0))
        m.call('Settings_Set', GRID, 21, 30)  # JC Shine, the byte's other owner.
        for under, air in ((1, 0), (0, 1), (1, 1), (0, 0)):
            m.call('Settings_Set', EGGS_SPAWN, 0, under); m.call('Settings_Set', EGGS_SPAWN, 1, air)
            self.assertEqual(m.cpu.mem_read(EXT + 49, 1)[0] >> 6, under | air << 1)
            self.assertEqual((m.call('Settings_Get', EGGS_SPAWN, 0), m.call('Settings_Get', EGGS_SPAWN, 1)), (under, air))
            self.assertEqual(m.call('Settings_Get', GRID, 21), 30)
        m.call('Settings_Set', EGGS_SPAWN, 1, 1)
        m.call('Settings_Set', GRID, 21, 7)  # And a grid change keeps the option.
        self.assertEqual(m.call('Settings_Get', EGGS_SPAWN, 1), 1)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((0, 2), (1, 0xFFFFFFFF), (2, 1)):
            m.call('Settings_Set', EGGS_SPAWN, index, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(m.record(), core)

    def test_records_that_own_the_grid_bytes_read_egg_spawn_options_as_off(self):
        for version, payload in ((17, 44), (18, 56), (19, 60), (20, 64), (21, 68), (22, 72), (CURRENT, PAYLOAD)):
            with self.subTest(version=version):
                m = fixtures.Machine(); m.init()
                m.call('Settings_Set', COSTUME, 1, 4)
                old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
                old[4:6] = bytes((version, payload))
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual((m.call('TMExtension_Read', EXT, EGGS_SPAWN, 0), m.call('TMExtension_Read', EXT, EGGS_SPAWN, 1)), (0, 0))

    def test_ledgegrab_reset_speed_shares_byte_34_without_disturbing_its_neighbors(self):
        m = self.m
        core = m.record()
        self.assertEqual(m.call('Settings_Get', LEDGEGRAB_RESET, 0), RESET_SHORT)
        m.call('Settings_Set', LOW_LASER, 2, 9)  # Creates the record, and byte 35's Puff position.
        m.cpu.mem_write(EXT + 34, bytes((3,)))  # The last extra OSD color.
        for speed, stored in ((RESET_LINGER, 1), (RESET_INSTANT, 2), (RESET_SHORT, 0)):
            m.call('Settings_Set', LEDGEGRAB_RESET, 0, speed)
            self.assertEqual(m.cpu.mem_read(EXT + 34, 1)[0], 3 | stored << 4)
            self.assertEqual((m.call('Settings_Get', LEDGEGRAB_RESET, 0), m.call('Settings_Get', LOW_LASER, 2)), (speed, 9))
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 4, 2)), bytes((CURRENT, PAYLOAD)))
        self.assertEqual(m.record(), core)  # The core record has no room; it lives in TYEX.

    def test_ledgegrab_reset_speed_rejects_bad_writes_and_reads_damage_as_short(self):
        m = self.m
        m.call('Settings_Set', LEDGEGRAB_RESET, 0, RESET_LINGER)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((0, 3), (0, 0xFFFFFFFF), (1, 1)):
            m.call('Settings_Set', LEDGEGRAB_RESET, index, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(m.call('Settings_Get', LEDGEGRAB_RESET, 1), 0)
        m.cpu.mem_write(EXT + 34, bytes((3 << 4,)))  # The one stored value with no speed.
        self.assertEqual(m.call('Settings_Get', LEDGEGRAB_RESET, 0), RESET_SHORT)

    def test_records_that_own_byte_34_read_its_clear_bits_as_short(self):
        for version, payload in ((15, 28), (16, 42), (17, 44), (18, 56), (19, 60), (20, 64), (21, 68), (22, 72), (CURRENT, PAYLOAD)):
            with self.subTest(version=version):
                m = fixtures.Machine(); m.init()
                m.call('Settings_Set', COSTUME, 1, 4)  # Create the record.
                old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
                old[4:6] = bytes((version, payload))
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, LEDGEGRAB_RESET, 0), RESET_SHORT)
                m.call('Settings_Set', LEDGEGRAB_RESET, 0, RESET_LINGER)
                self.assertEqual(m.call('Settings_Get', LEDGEGRAB_RESET, 0), RESET_LINGER)

    def test_records_before_version_15_do_not_read_a_speed_from_bytes_they_never_owned(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((14, 16))
        old[34] = 1 << 4  # Would read as Linger.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, LEDGEGRAB_RESET, 0), RESET_SHORT)
        self.assertEqual(m.call('Settings_Get', LEDGEGRAB_RESET, 0), RESET_SHORT)

    def test_egg_counter_position_shares_the_cpu_costume_byte_without_disturbing_it(self):
        m = self.m
        core = m.record()
        self.assertEqual(m.call('Settings_Get', EGGS_COUNTER, 0), 0)
        m.call('Settings_Set', COSTUME, 0, 5); m.call('Settings_Set', COSTUME, 1, 2)
        for position in range(5):
            m.call('Settings_Set', EGGS_COUNTER, 0, position)
            self.assertEqual(bytes(m.cpu.mem_read(EXT + 50, 2)), bytes((5, 2 | position << 5)))
            self.assertEqual((m.call('Settings_Get', EGGS_COUNTER, 0), m.call('Settings_Get', COSTUME, 0),
                              m.call('Settings_Get', COSTUME, 1)), (position, 5, 2))
        m.call('Settings_Set', COSTUME, 1, 3)  # And a costume change keeps the position.
        self.assertEqual((m.call('Settings_Get', EGGS_COUNTER, 0), m.call('Settings_Get', COSTUME, 1)), (4, 3))
        self.assertEqual(bytes(m.cpu.mem_read(EXT + 4, 2)), bytes((CURRENT, PAYLOAD)))
        self.assertEqual(m.record(), core)  # The core record has no room; it lives in TYEX.

    def test_egg_counter_position_rejects_bad_writes_and_repairs_to_top_left(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 1, 2); m.call('Settings_Set', EGGS_COUNTER, 0, 3)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for index, value in ((0, 5), (0, 0xFFFFFFFF), (1, 1)):
            m.call('Settings_Set', EGGS_COUNTER, index, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(m.call('Settings_Get', EGGS_COUNTER, 1), 0)
        m.cpu.mem_write(EXT + 51, bytes((2 | 5 << 5,)))  # A damaged position keeps the costume.
        self.assertEqual((m.call('Settings_Get', EGGS_COUNTER, 0), m.call('Settings_Get', COSTUME, 1)), (0, 2))
        self.assertEqual(m.cpu.mem_read(EXT + 51, 1)[0], 2)

    def test_records_that_own_the_costume_bytes_read_their_clear_top_bits_as_top_left(self):
        for version, payload in ((17, 44), (18, 56), (19, 60), (20, 64), (21, 68), (22, 72), (CURRENT, PAYLOAD)):
            with self.subTest(version=version):
                m = fixtures.Machine(); m.init()
                m.call('Settings_Set', COSTUME, 1, 4)
                old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
                old[4:6] = bytes((version, payload))
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, EGGS_COUNTER, 0), 0)
                self.assertEqual((m.call('Settings_Get', EGGS_COUNTER, 0), m.call('Settings_Get', COSTUME, 1)), (0, 4))
                m.call('Settings_Set', EGGS_COUNTER, 0, 4)
                self.assertEqual((m.call('Settings_Get', EGGS_COUNTER, 0), m.call('Settings_Get', COSTUME, 1)), (4, 4))

    def test_older_records_do_not_read_a_position_from_bytes_they_never_owned(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 1)  # Create the record.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((16, 42)); old[50:72] = b'\x80' * 22  # Would read as Under Timer.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, EGGS_COUNTER, 0), 0)
        self.assertEqual(m.call('Settings_Get', EGGS_COUNTER, 0), 0)  # Migrating claims the byte, zeroed.
        self.assertEqual(m.cpu.mem_read(EXT + 51, 1)[0], 0)

    def test_grid_cells_pack_five_bits_round_trip_and_reject_or_repair_invalid_values(self):
        m = self.m
        core = m.record()
        m.call('Settings_Set', 30, 2, 9)  # A neighbor in byte 35.
        values = [(slot * 7) % 31 for slot in range(22)]
        for slot, value in enumerate(values): m.call('Settings_Set', GRID, slot, value)
        self.assertEqual([m.call('Settings_Get', GRID, slot) for slot in range(22)], values)
        bits = int.from_bytes(m.cpu.mem_read(EXT + 36, 14), 'little')
        self.assertEqual([bits >> slot * 5 & 31 for slot in range(22)], values)
        self.assertEqual(bits >> 110, 0)  # The last two bits stay free.
        self.assertEqual(m.call('Settings_Get', 30, 2), 9)
        self.assertEqual(m.record(), core)
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for slot, value in ((0, 31), (0, 0xFFFFFFFF), (22, 1), (0xFFFFFFFF, 1)):
            m.call('Settings_Set', GRID, slot, value)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        self.assertEqual(m.call('Settings_Get', GRID, 22), 0)
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, snapshot)
        self.assertEqual([fresh.call('Settings_Get', GRID, slot) for slot in range(22)], values)
        bits |= 31 << 5; m.cpu.mem_write(EXT + 36, bits.to_bytes(14, 'little'))  # A damaged cell.
        self.assertEqual(m.call('Settings_Get', GRID, 1), 0)
        self.assertEqual([m.call('Settings_Get', GRID, slot) for slot in (0, 2, 21)], [values[0], values[2], values[21]])

    def test_randall_overlay_editor_row_and_lab_share_the_global_flag(self):
        m = self.m
        fixtures.open_editor(m, 1)
        row = fixtures.editor_row(31)[1]
        label = 'Randall Overlay'
        self.assertEqual(''.join(chr(m.call('TestEditorLabelChar', row, i)) for i in range(len(label))), label)
        m.call('TestEditorInput', fixtures.MENU_A, row)
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        m.call('TestEditorAnimate', row)
        m.call('TestSettingsEditorWrite', fixtures.PHYSICAL[row], m.call('TestEditorCache', row))
        self.assertEqual(m.call('Settings_Get', 11, 9), 1)
        self.assertEqual(m.call('TestSettingsEditorRow', fixtures.PHYSICAL[row]), 1)
        m.call('Settings_Set', 16, 31, 0)  # Logical row write, as the Lab and native hooks use.
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)

    def test_dont_reset_timers_editor_row_writes_its_extension_flag(self):
        m = self.m
        fixtures.open_editor(m, 1)
        row = fixtures.editor_row(34)[1]
        label = "Don't Reset Timers"
        self.assertEqual(''.join(chr(m.call('TestEditorLabelChar', row, i)) for i in range(len(label))), label)
        m.call('TestEditorInput', fixtures.MENU_A, row)
        self.assertEqual(m.call('Settings_Get', 11, 10), 1)
        self.assertEqual(m.call('Settings_Get', 11, 9), 0)  # Randall is untouched.
        m.call('TestEditorAnimate', row)
        m.call('TestSettingsEditorWrite', fixtures.PHYSICAL[row], m.call('TestEditorCache', row))
        self.assertEqual(m.call('Settings_Get', 11, 10), 1)
        self.assertEqual(m.call('TestSettingsEditorRow', fixtures.PHYSICAL[row]), 1)
        self.assertEqual(m.call('Settings_Get', 16, 34), 1)
        m.call('Settings_Set', 16, 34, 0)  # Logical row write, as the native hooks use.
        self.assertEqual(m.call('Settings_Get', 11, 10), 0)

    def test_blast_zone_overlay_editor_row_writes_its_extension_flag(self):
        m = self.m
        fixtures.open_editor(m, 1)
        row = fixtures.editor_row(35)[1]
        label = "Blast Zone Overlay"
        self.assertEqual(''.join(chr(m.call('TestEditorLabelChar', row, i)) for i in range(len(label))), label)
        m.call('TestEditorInput', fixtures.MENU_A, row)
        self.assertEqual(m.call('Settings_Get', 11, BLAST_ZONES), 1)
        self.assertEqual((m.call('Settings_Get', 11, 9), m.call('Settings_Get', 11, 10)), (0, 0))  # Randall and timers are untouched.
        m.call('TestEditorAnimate', row)
        m.call('TestSettingsEditorWrite', fixtures.PHYSICAL[row], m.call('TestEditorCache', row))
        self.assertEqual(m.call('Settings_Get', 11, BLAST_ZONES), 1)
        self.assertEqual(m.call('TestSettingsEditorRow', fixtures.PHYSICAL[row]), 1)
        self.assertEqual(m.call('Settings_Get', 16, 35), 1)
        m.call('Settings_Set', 16, 35, 0)  # Logical row write, as the native hooks use.
        self.assertEqual(m.call('Settings_Get', 11, BLAST_ZONES), 0)

    def test_absent_defaults_are_read_only_and_first_edit_owns_the_record_the_name_colors_and_the_global_words(self):
        m = self.m
        before = bytes(m.cpu.mem_read(EXT - BELOW - 4, BELOW + 100))
        core = m.record()
        for field, counts, defaults in FIELDS:
            self.assertEqual(tuple(m.call('Settings_Get', field, i) for i in range(len(counts))), defaults)
        self.assertEqual(m.call('Settings_Get', 14, 30), 0)
        # No record: every name reads Default, whatever the slots below it hold.
        self.assertEqual([m.call('Settings_Get', EVENT_COLOR_SLOT, slot) for slot in range(COLOR_SLOTS)], [0] * COLOR_SLOTS)
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)  # Nor any global flag,
        self.assertEqual(tuple(m.call('Settings_Get', 31, i) for i in (PS_CPU_LINES, PS_CPU_VULN, PS_BUBBLE)),
                         (0, 0, PS_BUBBLE_DEFAULT))  # nor the second word's settings, past their defaults.
        self.assertEqual(bytes(m.cpu.mem_read(EXT - BELOW - 4, BELOW + 100)), before)
        m.call('Settings_Set', 27, 0, 8)
        self.assertEqual(m.call('TestDirty'), 0)  # Defer while native card resources are absent.
        m.cpu.mem_write(0x80433330, struct.pack('>I', 1))
        m.cpu.mem_write(0x80433374, struct.pack('>I', 0x80407000))
        m.cpu.mem_write(0x80432A68, struct.pack('>2I', 0x80409000, 0x8040A000))
        m.call('Settings_CommitPending')
        self.assertEqual(m.call('TestDirty'), 1)
        self.assertEqual(m.record(), core)
        # The new record claims the 32 bytes below it, slots 20..27, as Default
        # name colors, slot 19 below those as global flags, all Off, and slot 18
        # as the second global word, all its defaults, and nothing past those or
        # the record.
        self.assertEqual(bytes(m.cpu.mem_read(EXT - BELOW - 4, 4)), b'\xA5' * 4)
        self.assertEqual(bytes(m.cpu.mem_read(EXT - BELOW, GLOBALS2 + GLOBALS)), bytes(GLOBALS2 + GLOBALS))
        self.assertEqual(bytes(m.cpu.mem_read(EXT - COLORS, COLORS)), bytes(COLORS))
        self.assertEqual(bytes(m.cpu.mem_read(EXT + OWNED_SIZE, 96 - OWNED_SIZE)), b'\xA5' * (96 - OWNED_SIZE))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, 8)), HEADER)

    def test_every_value_and_invalid_write_preserve_neighbors_and_reloaded_preferences(self):
        m = self.m
        for field, counts, defaults in FIELDS + SHIELD_FIELDS:
            for index, count in enumerate(counts):
                count = TRUE_COUNTS.get((field, index), count)
                for value in range(count):
                    before = {(f, i): m.call('Settings_Get', f, i)
                              for f, options, _ in FIELDS + SHIELD_FIELDS for i in range(len(options))}
                    m.call('Settings_Set', field, index, value)
                    self.assertEqual(m.call('Settings_Get', field, index), value)
                    for (other_field, other_index), old in before.items():
                        if (other_field, other_index)!=(field,index):
                            self.assertEqual(m.call('Settings_Get', other_field, other_index), old)
                snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8))
                for value in (count, 0xFFFFFFFF):
                    m.call('Settings_Set', field, index, value)
                    self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8)), snapshot)
            for index in (PREF_COUNTS.get(field, len(counts)), 0xFFFFFFFF):
                m.call('Settings_Set', field, index, 1)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8)), snapshot)
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE + 8))
        fresh = Machine(); fresh.put(m.record()); fresh.cpu.mem_write(EXT, before)
        for field, counts, _ in FIELDS + SHIELD_FIELDS:
            self.assertEqual(tuple(fresh.call('Settings_Get', field, i) for i in range(len(counts))),
                             tuple(TRUE_COUNTS.get((field, i), count) - 1 for i, count in enumerate(counts)))

    def test_new_osd_palette_and_editor_leave_core_palette_bytes_unchanged(self):
        m = self.m
        core = m.record()
        for color in range(8):
            m.call('Settings_Set', 14, 30, color)
            self.assertEqual(m.call('Settings_Get', 14, 30), color)
            self.assertEqual(bool(m.call('Settings_Get', 0, 0) & (1 << 30)), bool(color))
            self.assertEqual(m.record(), core)
        m.call('Settings_Set', 14, 30, 7)
        m.call('Settings_Set', 17, 6, 1)  # Native Boolean exit pass (A-Smash physical row 6) retains chosen palette.
        self.assertEqual(m.call('Settings_Get', 14, 30), 7)
        m.call('Settings_Set', 17, 6, 0)
        self.assertEqual(m.call('Settings_Get', 14, 30), 0)
        m.call('TestEditorInit'); m.call('TestEditorInput', 0x200, 6)  # A-Smash Release row
        self.assertEqual(m.call('Settings_Get', 14, 30), 1)
        self.assertEqual(m.record(), core)
        m.call('Settings_Set', 0, 0, m.call('Settings_Get', 0, 0) & ~(1 << 30))
        self.assertEqual(m.call('Settings_Get', 14, 30), 0)

    def test_foreign_future_core_and_future_extension_are_private_and_byte_preserving(self):
        for mode in ('foreign', 'core', 'extension'):
            with self.subTest(mode=mode):
                m = Machine(); m.init()
                m.cpu.mem_write(EXT, b'TYEX\x08\x08\xA5\x5A' + bytes(REGION_SIZE))
                if mode == 'foreign': m.cpu.mem_write(0x80000000, b'GTME01')
                elif mode == 'core':
                    core = bytearray(m.record()); core[10] &= 0x3F; m.put(core)
                before = bytes(m.cpu.mem_read(EXT, 92)); core = m.record()
                m.call('Settings_Set', 27, 0, 8); m.call('Settings_Set', 14, 30, 6)
                m.call('Settings_Set', 28, 4, 4)
                self.assertEqual(m.call('Settings_Get', 27, 0), 8)
                self.assertEqual(m.call('Settings_Get', 14, 30), 6)
                self.assertEqual(m.call('Settings_Get', 28, 4), 4)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, 92)), before)
                self.assertEqual(m.record(), core)

    def test_extension_repair_preserves_padding_and_other_preferences(self):
        m = self.m
        m.call('Settings_Set', 27, 0, 8)
        m.cpu.mem_write(EXT + 8, b'\xFD\xFF\xFF\xA5\xFF\xFF\xFF\xA5')
        before = bytes(m.cpu.mem_read(EXT, OWNED_SIZE))
        m.call('Settings_Get', 27, 0)
        after = bytes(m.cpu.mem_read(EXT, OWNED_SIZE))
        self.assertEqual(after[:9], before[:9])
        # Byte 10 bit 7 is Player Distance's top bit, so the damaged distance
        # (5, with low bits 1) repairs to Right Next To; color, height and
        # Under Fire's pillar bit keep their bits.
        self.assertEqual(after[10] & 0x80, 0)
        self.assertEqual(after[11], 0x85)
        self.assertEqual(m.call('Settings_Get', 27, TECH_DISTANCE), 0)
        self.assertEqual(after[14]&0xF8, 0xB8)
        self.assertEqual(after[15], 0x80)
        self.assertEqual(m.call('Settings_Get', 27, 0), 0)
        self.assertEqual(m.call('Settings_Get', 14, 30), 5)
        self.assertEqual(m.call('Settings_Get', 28, 2), 0)
        self.assertEqual(m.call('Settings_Get', 28, 3), 0)
        self.assertEqual(m.call('Settings_Get', 28, 4), 1)

    def test_v1_migration_preserves_osd_tech_and_padding_and_initializes_new_preferences(self):
        m = self.m
        legacy = b'TYEX\x01\x04\xA5\x5A\xFD\x98\xFA\xA5'
        m.cpu.mem_write(EXT, legacy + b'\xE5' * (REGION_SIZE - len(legacy)))
        core = m.record()
        m.cpu.mem_write(0x80433330, struct.pack('>I', 1))
        m.cpu.mem_write(0x80433374, struct.pack('>I', 0x80407000))
        m.cpu.mem_write(0x80432A68, struct.pack('>2I', 0x80409000, 0x8040A000))
        self.assertEqual(m.call('Settings_Get', 14, 30), 5)
        self.assertEqual(tuple(m.call('Settings_Get', 27, i) for i in range(len(COUNTS))),
                         (8, 1, 0, 2, 2, 2, 3, 1, 7, 0, 0, 0))
        self.assertEqual(tuple(m.call('Settings_Get', 28, i) for i in range(len(LEDGE_COUNTS))), LEDGE_DEFAULTS)
        # Byte 10's padding bit 7 becomes Player Distance's top bit, so it is cleared.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, OWNED_SIZE)),
                         HEADER + b'\x85\x98\x7A\x87\x00\x72\x90\x00' + PS_DEFAULT_BYTES + SHIELD_DEFAULT_BYTES + COLOR_BYTES)
        self.assertEqual(bytes(m.cpu.mem_read(EXT + OWNED_SIZE, REGION_SIZE - OWNED_SIZE)),
                         b'\xE5' * (REGION_SIZE - OWNED_SIZE))
        self.assertEqual(m.record(), core)
        self.assertEqual(m.call('TestDirty'), 1)
        m.call('TestClearDirty')
        m.call('Settings_Get', 28, 0)
        self.assertEqual(m.call('TestDirty'), 0)  # A completed migration is not queued repeatedly.

    def test_v1_foreign_and_future_core_records_do_not_migrate(self):
        for foreign in (False, True):
            m = Machine(); m.init()
            legacy = b'TYEX\x01\x04\xA5\x5A\xFD\x98\xFA\xA5' + b'\xE5' * 80
            m.cpu.mem_write(EXT, legacy)
            if foreign: m.cpu.mem_write(0x80000000, b'GTME01')
            else:
                core = bytearray(m.record()); core[10]&=0x3F; m.put(core)
            m.call('Settings_Get', 28, 0)
            m.call('Settings_Set', 27, 8, 1)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, len(legacy))), legacy)

    def test_v2_migration_preserves_old_actions_and_initializes_appended_bytes(self):
        for action in range(4):
            m = Machine(); m.init()
            # Valid previous preferences, with canaries in every unclaimed bit.
            legacy = bytearray(b'TYEX\x02\x08\xA5\x5A\xFD\x98\xFA\xA7\x00\x72\xFC\xA5')
            bits = int.from_bytes(legacy[12:15], 'little')
            legacy[12:15] = ((bits & ~(3 << 15)) | (action << 15)).to_bytes(3, 'little')
            m.cpu.mem_write(EXT, bytes(legacy) + b'\xE5' * (REGION_SIZE - len(legacy)))
            core = m.record()
            self.assertEqual(m.call('Settings_Get', 28, 6), (1,13,31,11)[action])
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual(after[:4], legacy[:4])
            self.assertEqual(after[4:6], bytes((CURRENT,PAYLOAD)))
            self.assertEqual(after[24:OWNED_SIZE], COLOR_BYTES)
            self.assertEqual(after[6:8], legacy[6:8])
            self.assertEqual(after[8], legacy[8] & ~NEW_BITS)  # Newly owned bits are cleared.
            self.assertEqual(after[9], legacy[9])
            self.assertEqual(after[10], legacy[10] & 0x7F)  # Bit 15 is Player Distance's top bit; v2 had no distance.
            self.assertEqual(after[11], legacy[11] & 0x87)
            mask = ~((15 << 18) | (3 << 22) | RETIRED_LEDGE_BITS) & 0xFFFFFF
            self.assertEqual(int.from_bytes(after[12:15], 'little') & mask, int.from_bytes(legacy[12:15], 'little') & mask)
            # Version 24 claims the retired bits once the old action is read out of them.
            self.assertEqual(int.from_bytes(after[12:16], 'little') & RETIRED_LEDGE_BITS, 0)
            self.assertEqual(after[15], (1,13,31,11)[action])
            self.assertEqual(after[16:20], PS_DEFAULT_BYTES)
            self.assertEqual(after[OWNED_SIZE:], b'\xE5' * (REGION_SIZE - OWNED_SIZE))
            self.assertEqual(m.record(), core)
            m.call('Settings_Set', 28, 6, 0)
            self.assertEqual(m.call('Settings_Get', 28, 6), 0)

    def test_unsupported_version_size_and_marker_remain_byte_preserving(self):
        for version, size, marker in ((0,8,0xA5), (8,8,0xA5), (2,4,0xA5), (1,8,0xA5), (2,8,0)):
            m = Machine(); m.init()
            unknown = b'TYEX' + bytes((version,size,marker,0x5A)) + bytes(range(80))
            m.cpu.mem_write(EXT, unknown)
            for field, counts, defaults in FIELDS:
                self.assertEqual(tuple(m.call('Settings_Get',field,i) for i in range(len(counts))), defaults)
                m.call('Settings_Set',field,0,counts[0]-1)
            self.assertEqual(bytes(m.cpu.mem_read(EXT, len(unknown))), unknown)

    def test_v3_migration_keeps_current_actions_and_clears_only_newly_owned_padding(self):
        for action in range(5):
            m=Machine();m.init()
            legacy=bytearray(b'TYEX\x03\x08\xA5\x5A\xFD\x98\xFA\xFF\x00\x72\xFF\xA5')
            bits=int.from_bytes(legacy[12:15],'little')
            legacy[12:15]=((bits&~(7<<15))|(action<<15)).to_bytes(3,'little')
            m.cpu.mem_write(EXT,bytes(legacy)+b'\xE5'*(REGION_SIZE-len(legacy)))
            self.assertEqual(m.call('Settings_Get',28,6),(0,1,13,31,11)[action])
            self.assertEqual(tuple(m.call('Settings_Get',27,i) for i in (9,10)),(0,0))
            self.assertEqual(m.call('Settings_Get',29,0),0)
            after=bytes(m.cpu.mem_read(EXT,REGION_SIZE))
            expected=bytearray(legacy);expected[4]=7;expected[10]&=0x7F;expected[11]&=0x87;expected[14]=(expected[14]&0xC3)|0x10;expected[15]=(expected[15]&0xC0)|(0,1,13,31,11)[action]
            self.assertEqual(after,upgraded(expected)+b'\xE5'*(REGION_SIZE-OWNED_SIZE))

    def test_v4_migration_preserves_particle_height_distance_and_clears_score_marker(self):
        m=self.m
        m.call('Settings_Set',29,0,1)
        m.call('Settings_Set',27,9,3);m.call('Settings_Set',27,10,2)
        legacy=bytearray(m.cpu.mem_read(EXT,REGION_SIZE))
        legacy[4]=4;legacy[5]=8;legacy[14]|=8  # Former padding must not identify a count record.
        m.cpu.mem_write(EXT,bytes(legacy))
        self.assertEqual(m.call('Settings_Get',29,1),0)
        self.assertEqual(m.call('Settings_Get',29,0),1)
        self.assertEqual((m.call('Settings_Get',27,9),m.call('Settings_Get',27,10)),(3,2))
        expected=bytearray(legacy);expected[4]=7;expected[14]=(expected[14]&0xC7)|0x10
        self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),upgraded(expected))

    def test_v5_migration_preserves_all_existing_preferences_and_initializes_laser_toggles(self):
        m = self.m
        for field, counts, _ in FIELDS:
            if field >= 30: continue
            for index, count in enumerate(counts): m.call('Settings_Set', field, index, count - 1)
        legacy = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        # Build a valid v5 action and preset in their original locations.
        legacy[4] = 5; legacy[5] = 8
        bits = int.from_bytes(legacy[12:15], "little")
        bits = (bits & ~((7 << 15) | (7 << 6))) | (4 << 15) | (5 << 6)
        legacy[12:15] = bits.to_bytes(3, "little")
        legacy[14] |= 0x30  # Former padding does not own the new toggles.
        m.cpu.mem_write(EXT, bytes(legacy))
        self.assertEqual((m.call('Settings_Get',30,0), m.call('Settings_Get',30,1)), (1,0))
        expected = bytearray(legacy); expected[4] = 7; expected[14] = (expected[14] & ~0x30) | 0x10; expected[15] = (expected[15] & 0xC0) | 11
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), upgraded(expected))
        self.assertEqual(m.call('Settings_Get',29,1), 1)  # Under Fire count marker survives.
        for field, counts, _ in FIELDS:
            if field >= 30: continue
            self.assertEqual(tuple(m.call('Settings_Get',field,i) for i in range(len(counts))),
                             tuple(0 if field == 27 and i == TECH_SIDE else 1 if field == 27 and i == TECH_FOLLOWUP else 5 if field == 28 and i == 3 else 11 if field == 28 and i == 6 else 0 if field == 28 and i in (7,9) else 2 if field == 28 and i == 8 else count - 1
                                   for i, count in enumerate(counts)))

    def test_v6_migration_preserves_all_other_preferences_and_spare_bits(self):
        for old_action, new_action in enumerate((0,1,13,31,11)):
            m = Machine(); m.init()
            for field, counts, _ in FIELDS:
                for index, count in enumerate(counts):
                    m.call("Settings_Set", field, index, min(count - 1, 5) if field == 28 and index == 3 else count - 1)
            legacy = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            legacy[4] = 6; legacy[5] = 8
            bits = int.from_bytes(legacy[12:15], "little")
            legacy[12:15] = ((bits & ~((7 << 15) | (7 << 6))) | old_action << 15 | 5 << 6).to_bytes(3, "little")
            legacy[15] = 0xFF
            m.cpu.mem_write(EXT, bytes(legacy))
            self.assertEqual(m.call("Settings_Get", 28, 6), new_action)
            expected = bytearray(legacy); expected[4] = 7; expected[15] = 0xC0 | new_action
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), upgraded(expected))

    def test_v7_migration_preserves_every_existing_setting_and_claims_only_four_bytes(self):
        m = self.m
        for field, counts, _ in FIELDS:
            if field == 31: continue
            for index, count in enumerate(counts): m.call('Settings_Set',field,index,count-1)
        legacy = bytearray(m.cpu.mem_read(EXT,REGION_SIZE))
        legacy[4:6] = bytes((7,8))
        bits = int.from_bytes(legacy[12:15], 'little')
        legacy[12:15] = ((bits & ~(7 << 6)) | 6 << 6).to_bytes(3, 'little')
        legacy[16:] = b'\xE5' * (REGION_SIZE-16)
        m.cpu.mem_write(EXT,bytes(legacy))
        core = m.record()
        self.assertEqual(tuple(m.call('Settings_Get',31,i) for i in range(10)),PS_DEFAULTS)
        self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),upgraded(legacy))
        for field, counts, _ in FIELDS:
            if field == 31: continue
            self.assertEqual(tuple(m.call('Settings_Get',field,i) for i in range(len(counts))),
                tuple(0 if field == 27 and i == TECH_SIDE else 1 if field == 27 and i == TECH_FOLLOWUP else 6 if field == 28 and i == 3 else 0 if field == 28 and i in (7,9) else 2 if field == 28 and i == 8 else 0 if field == 30 and i >= 2 else n-1 for i,n in enumerate(counts)))
        self.assertEqual(m.record(),core)

    def test_opaque_future_extension_cannot_be_claimed_by_powershield(self):
        m = self.m
        future = b'TYEX\x0B\x0C\xA5\x5A' + bytes(range(80))
        m.cpu.mem_write(EXT,future)
        for index, count in enumerate(PS_COUNTS): m.call('Settings_Set',31,index,count-1)
        self.assertEqual(bytes(m.cpu.mem_read(EXT,88)),future)

    def test_v8_migration_preserves_powershield_and_all_old_presets_and_defaults_aerial(self):
        for preset in range(7):
            m = Machine(); m.init()
            for field, counts, _ in FIELDS:
                for index, count in enumerate(counts): m.call('Settings_Set', field, index, count-1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((8,12))
            bits = int.from_bytes(old[12:16], 'little')
            old[12:16] = ((bits & ~(7 << 6)) | preset << 6).to_bytes(4, 'little')
            old[19] = 0xFF  # Unowned v8 byte cannot turn on aerial attacks.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, 28, 3), preset)
            self.assertEqual(m.call('TMExtension_Read', EXT, 28, 7), 0)
            self.assertEqual(tuple(m.call('TMExtension_Read', EXT, 31, i) for i in range(len(PS_COUNTS))),
                             tuple(n-1 for n in PS_COUNTS))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
            self.assertEqual(m.call('Settings_Get', 28, 3), preset)
            expected = bytearray(old); expected[4:6] = bytes((CURRENT,PAYLOAD)); expected[20:24] = SHIELD_DEFAULT_BYTES; expected[24:OWNED_SIZE] = COLOR_BYTES; expected[19] = preset; expected[8] &= ~NEW_BITS
            expected[14] = (expected[14] & 0x3F) | 0x80; expected[15] &= 0x3F
            # The preset moved to byte 19, and version 24 claims the bits it came from.
            expected[12:16] = (int.from_bytes(expected[12:16], 'little') & ~RETIRED_LEDGE_BITS).to_bytes(4, 'little')
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
            self.assertEqual(m.call('Settings_Get', 28, 7), 0)

    def test_new_ledge_fields_repair_without_touching_powershield_or_old_storage(self):
        m = self.m
        m.call('Settings_Set', 31, 0, 3)
        m.cpu.mem_write(EXT+19, b'\xFF')
        before = bytes(m.cpu.mem_read(EXT, OWNED_SIZE))
        self.assertEqual(m.call('Settings_Get', 28, 3), 0)
        self.assertEqual(m.call('Settings_Get', 28, 7), 0)
        after = bytes(m.cpu.mem_read(EXT, OWNED_SIZE))
        self.assertEqual(after[:19], before[:19])
        self.assertEqual(after[19], 0)

    def test_v9_migration_keeps_all_fourteen_presets_aerials_and_powershield(self):
        for preset in range(14):
            m = Machine(); m.init()
            for field, counts, _ in FIELDS:
                for index, count in enumerate(counts): m.call('Settings_Set', field, index, count-1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((9,12))
            old[14] |= 0xC0; old[15] |= 0xC0  # Former padding must not select entry/height.
            old[19] = 0xB0 | preset
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, 28, 3), preset)
            self.assertEqual(m.call('TMExtension_Read', EXT, 28, 7), 11)
            self.assertEqual((m.call('TMExtension_Read', EXT, 28, 8),m.call('TMExtension_Read', EXT, 28, 9)), (2,0))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
            self.assertEqual(m.call('Settings_Get', 28, 3), preset)
            expected = bytearray(old); expected[4:6] = bytes((CURRENT,PAYLOAD)); expected[20:24] = SHIELD_DEFAULT_BYTES; expected[24:OWNED_SIZE] = COLOR_BYTES; expected[8] &= ~NEW_BITS
            expected[14] = (expected[14] & 0x3F) | 0x80; expected[15] &= 0x3F
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
            self.assertEqual(m.call('Settings_Get', 28, 7), 11)
            self.assertEqual(tuple(m.call('Settings_Get',31,i) for i in range(len(PS_COUNTS))),tuple(n-1 for n in PS_COUNTS))

    def test_invalid_v9_preset_does_not_turn_into_new_preset_during_migration(self):
        m = self.m
        m.call('Settings_Set', 28, 3, 14)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4:6] = bytes((9,12))
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 28, 3), 0)
        self.assertEqual(m.call('Settings_Get', 28, 3), 0)

    def test_v10_migration_preserves_all_owned_bytes_and_initializes_only_new_word(self):
        m=self.m
        for field, counts, _ in FIELDS:
            for index, count in enumerate(counts): m.call('Settings_Set',field,index,count-1)
        old=bytearray(m.cpu.mem_read(EXT,REGION_SIZE))
        old[4:6]=bytes((10,12)); old[20:24]=b'\xFF'*4
        m.cpu.mem_write(EXT,bytes(old))
        for field, counts, defaults in SHIELD_FIELDS:
            self.assertEqual(tuple(m.call('TMExtension_Read',EXT,field,i) for i in range(len(counts))),defaults)
        self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),bytes(old))
        self.assertEqual(m.call('Settings_Get',28,8),2)
        expected=bytearray(old);expected[4:6]=bytes((CURRENT,PAYLOAD));expected[20:24]=SHIELD_DEFAULT_BYTES;expected[24:OWNED_SIZE]=COLOR_BYTES; expected[8] &= ~NEW_BITS
        self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),bytes(expected))
        for field, counts, _ in FIELDS:
            self.assertEqual(tuple(m.call('Settings_Get',field,i) for i in range(len(counts))),tuple(0 if (field == 30 and i >= 2) or (field == 27 and i == TECH_SIDE) else 1 if field == 27 and i == TECH_FOLLOWUP else n-1 for i,n in enumerate(counts)))  # Byte 35 is new in 15, byte 50 in 17, word 80 in 23 (only the followup's low bit is older)
        for field, counts, defaults in SHIELD_FIELDS:
            self.assertEqual(tuple(m.call('Settings_Get',field,i) for i in range(len(counts))),defaults)

    def test_v11_migration_keeps_actions_and_other_preferences_and_claims_only_two_padding_bits(self):
        for action in range(16):
            m=Machine();m.init()
            for field,counts,_ in FIELDS+SHIELD_FIELDS:
                for index,count in enumerate(counts):m.call('Settings_Set',field,index,count-1)
            old=bytearray(m.cpu.mem_read(EXT,REGION_SIZE))
            old[4:6]=bytes((11,16))
            word=int.from_bytes(old[20:24],'little')
            old[20:24]=((word&~(15<<9))|(action<<9)|0xFFF80000).to_bytes(4,'little')
            m.cpu.mem_write(EXT,bytes(old))
            self.assertEqual(m.call('TMExtension_Read',EXT,34,0),action if action<10 else 0)
            self.assertEqual(m.call('TMExtension_Read',EXT,34,4),0)
            self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),bytes(old))
            self.assertEqual(m.call('Settings_Get',34,0),action if action<10 else 0)
            expected=bytearray(old);expected[4:6]=bytes((CURRENT,PAYLOAD)); expected[8] &= ~NEW_BITS; expected[35]=0  # Version 15 claims byte 35
            expected[50]&=~0x18  # and version 17 byte 50, Techchase's Player Side,
            expected[80]&=~0x30  # and version 23 word 80, its CPU Followup Action's high bits.
            expected[20]=(expected[20]&0xF0) # Version-11 invalid attack padding repairs to choice zero.
            word=int.from_bytes(expected[20:24],'little')&~((1<<19)|(1<<20))
            if action>=10:word&=~(15<<9)
            expected[20:24]=word.to_bytes(4,'little')
            self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),bytes(expected))
            self.assertEqual(tuple(m.call('Settings_Get',33,i) for i in range(5)),(0,3,1,1,1))
            self.assertEqual(tuple(m.call('Settings_Get',34,i) for i in range(1,5)),(4,1,3,0))

    def test_v11_reversal_migration_keeps_fourteen_choices_and_rejects_old_invalid_values(self):
        for attack in range(16):
            m=Machine();m.init();m.call('Settings_Set',33,1,3)
            old=bytearray(m.cpu.mem_read(EXT,REGION_SIZE));old[4:6]=bytes((11,16))
            old[20]=(old[20]&0xF0)|attack
            old[22]|=0xF8;old[23]=0xA5
            m.cpu.mem_write(EXT,bytes(old))
            expected=attack if attack<14 else 0
            self.assertEqual(m.call('TMExtension_Read',EXT,33,0),expected)
            self.assertEqual(bytes(m.cpu.mem_read(EXT,REGION_SIZE)),bytes(old))
            self.assertEqual(m.call('Settings_Get',33,0),expected)
            after=bytes(m.cpu.mem_read(EXT,REGION_SIZE))
            self.assertEqual(after[22],old[22]&~0x18)
            self.assertEqual(after[23:],bytes(old[23:]))
            self.assertEqual(m.call('Settings_Get',33,1),3)


    def test_low_laser_position_and_height_own_only_byte_35_of_version_15(self):
        m = self.m
        self.assertEqual((m.call('Settings_Get',30,2), m.call('Settings_Get',30,3)), (0,0))  # Center, Grounded.
        m.call('Settings_Set',30,1,1)  # Create a current extension through an existing field.
        before = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[35], 0)
        for position in range(10):
            for height in range(5):
                m.call('Settings_Set',30,2,position); m.call('Settings_Set',30,3,height)
                self.assertEqual((m.call('Settings_Get',30,2), m.call('Settings_Get',30,3)), (position,height))
                expected = bytearray(before); expected[35] = position | height << 4
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
        m.call('Settings_Set',30,2,10); m.call('Settings_Set',30,3,5)  # Out of range is ignored.
        self.assertEqual((m.call('Settings_Get',30,2), m.call('Settings_Get',30,3)), (9,4))
        self.assertEqual((m.call('Settings_Get',30,0), m.call('Settings_Get',30,1)), (1,1))

    def test_low_laser_byte_35_invalid_values_read_and_repair_to_defaults(self):
        m = self.m
        m.call('Settings_Set',30,1,1)
        # Bit 7 is CPU Mashing's top bit. On Light's low bits it reads as a valid
        # Inhuman, so only Low Laser's nibbles need repairing.
        m.call('Settings_Set', GRAB_PUNISH, GP_MASH, 1)
        record = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); record[35] = 0xFF  # Position 15, height 7, spare bit 7.
        m.cpu.mem_write(EXT, bytes(record))
        self.assertEqual((m.call('TMExtension_Read',EXT,30,2), m.call('TMExtension_Read',EXT,30,3)), (0,0))
        m.call('Settings_Set',30,0,0)  # Any edit validates the record.
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(after[35], 0x80)
        expected = bytearray(record); expected[35] = 0x80; expected[14] &= ~0x10
        self.assertEqual(after, bytes(expected))

    def test_under_fire_lava_overlay_lives_in_word_20_bit_21(self):
        m = self.m
        m.call('Settings_Set',29,0,0)  # Create the record.
        self.assertEqual(m.call('Settings_Get',29,2), 0)
        shield = [m.call('Settings_Get',f,i) for f, counts, _ in SHIELD_FIELDS for i in range(len(counts))]
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',29,2,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[22] |= 0x20
        self.assertEqual(after, bytes(expected))
        self.assertEqual(m.call('Settings_Get',29,2), 1)
        self.assertEqual([m.call('Settings_Get',f,i) for f, counts, _ in SHIELD_FIELDS for i in range(len(counts))], shield)
        # Version 11..18 records own word 20, so the bit is read as is.
        old = bytearray(after); old[4:6] = bytes((18,56))
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,29,2), 1)

    def test_under_fire_remove_pillars_lives_in_word_9_bit_23(self):
        m = self.m
        m.call('Settings_Set',29,0,0)  # Create the record.
        self.assertEqual(m.call('Settings_Get',29,3), 0)
        tech = [m.call('Settings_Get',27,i) for i in range(11)]
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',29,3,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[11] |= 0x80
        self.assertEqual(after, bytes(expected))
        self.assertEqual(m.call('Settings_Get',29,3), 1)
        self.assertEqual([m.call('Settings_Get',27,i) for i in range(11)], tech)
        m.call('Settings_Set',29,3,0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)

    def test_techchase_random_distance_and_player_side_take_spare_bits_without_a_version_bump(self):
        m = self.m
        m.call('Settings_Set', COSTUME, 0, 5)  # Create the record. Side shares the human costume's byte
        m.call('Settings_Set', GRAB_PUNISH, GP_MATE_PERCENT, 7)  # with Teammate Percent's low bits.
        core = m.record()
        self.assertEqual((m.call('Settings_Get', 27, TECH_DISTANCE), m.call('Settings_Get', 27, TECH_SIDE)), (0, 0))
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(before[50] & 0x18, 0)
        self.assertEqual(before[10] & 0x80, 0)
        def unchanged_neighbors():
            self.assertEqual((m.call('Settings_Get', COSTUME, 0), m.call('Settings_Get', GRAB_PUNISH, GP_MATE_PERCENT)), (5, 7))
            self.assertEqual(tuple(m.call('Settings_Get', 27, i) for i in range(TECH_DISTANCE)), DEFAULTS[:TECH_DISTANCE])
        for side in range(3):  # Left, Right, Random in byte 50 bits 3-4.
            m.call('Settings_Set', 27, TECH_SIDE, side)
            expected = bytearray(before); expected[50] = (expected[50] & ~0x18) | side << 3
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(expected))
            self.assertEqual(m.call('Settings_Get', 27, TECH_SIDE), side)
            unchanged_neighbors()
        snapshot = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', 27, TECH_SIDE, 3)  # Out of range is ignored.
        m.call('Settings_Set', 27, TECH_SIDE + 1, 1)  # So is another index.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), snapshot)
        m.call('Settings_Set', COSTUME, 0, 2)  # A costume change keeps the side.
        self.assertEqual((m.call('Settings_Get', 27, TECH_SIDE), m.call('Settings_Get', COSTUME, 0)), (2, 2))
        m.call('Settings_Set', COSTUME, 0, 5)
        # Random (4) is the top bit, word 9 bit 15 (byte 10 bit 7), over clear low bits 21-22.
        for distance in range(5):
            m.call('Settings_Set', 27, TECH_DISTANCE, distance)
            record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((record[10] >> 7, record[11] >> 5 & 3), (distance >> 2, distance & 3))
            self.assertEqual(m.call('Settings_Get', 27, TECH_DISTANCE), distance)
            unchanged_neighbors()
        self.assertEqual(m.call('Settings_Get', 27, TECH_SIDE), 2)
        self.assertEqual(m.record(), core)  # The full core record is untouched.
        # A damaged side (3) or distance (5..7) repairs to its default alone.
        damaged = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); damaged[50] |= 0x18; damaged[10] |= 0x80; damaged[11] |= 0x60
        m.cpu.mem_write(EXT, bytes(damaged))
        self.assertEqual((m.call('Settings_Get', 27, TECH_DISTANCE), m.call('Settings_Get', 27, TECH_SIDE)), (0, 0))
        unchanged_neighbors()
        # Version 17 is the first record to own byte 50; older ones read Left.
        m.call('Settings_Set', 27, TECH_SIDE, 2)
        current = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        for (version, payload), side in (((20, 64), 2), ((17, 44), 2), ((16, 42), 0), ((15, 28), 0), ((11, 16), 0)):
            old = bytearray(current); old[4:6] = bytes((version, payload))
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read', EXT, 27, TECH_SIDE), side, version)

    def test_older_records_read_the_pillars_bit_as_off_and_migrating_keeps_it_off(self):
        for version, payload in ((19,60), (18,56), (11,16), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',29,0,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload))
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read',EXT,29,3), 0)
            m.call('Settings_Set',29,0,0)  # Any edit migrates.
            self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
            self.assertEqual(m.call('Settings_Get',29,3), 0)

    def test_records_before_version_11_never_read_the_lava_overlay_bit(self):
        for version, payload in ((10,12), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',29,0,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload)); old[22] = 0xFF  # Valid-looking spare score bytes.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read',EXT,29,2), 0)
            m.call('Settings_Set',29,0,0)  # Any edit migrates and claims word 20.
            self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
            self.assertEqual(m.call('Settings_Get',29,2), 0)

    def test_sweetspot_double_jump_indicator_lives_in_word_20_bit_22(self):
        m = self.m
        m.call('Settings_Set',29,2,1)  # Lava Overlay: the neighboring bit 21.
        self.assertEqual(m.call('Settings_Get',SWEETSPOT_DJ,0), 0)
        shield = [m.call('Settings_Get',f,i) for f, counts, _ in SHIELD_FIELDS for i in range(len(counts))]
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',SWEETSPOT_DJ,0,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[22] |= 0x40
        self.assertEqual(after, bytes(expected))
        self.assertEqual((m.call('Settings_Get',SWEETSPOT_DJ,0), m.call('Settings_Get',29,2)), (1, 1))
        self.assertEqual([m.call('Settings_Get',f,i) for f, counts, _ in SHIELD_FIELDS for i in range(len(counts))], shield)
        m.call('Settings_Set',SWEETSPOT_DJ,0,2)  # Out of range is ignored.
        m.call('Settings_Set',SWEETSPOT_DJ,1,0)  # So is any index but 0.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        # Version 11..18 records own word 20, so the bit is read as is.
        old = bytearray(after); old[4:6] = bytes((18,56))
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,SWEETSPOT_DJ,0), 1)
        m.cpu.mem_write(EXT, after)
        m.call('Settings_Set',SWEETSPOT_DJ,0,0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)

    def test_records_before_version_11_never_read_the_double_jump_indicator_bit(self):
        for version, payload in ((10,12), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',29,0,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload)); old[22] = 0xFF  # Valid-looking spare score bytes.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read',EXT,SWEETSPOT_DJ,0), 0)
            m.call('Settings_Set',29,0,0)  # Any edit migrates and claims word 20.
            self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
            self.assertEqual(m.call('Settings_Get',SWEETSPOT_DJ,0), 0)

    def test_sweetspot_success_and_knockback_live_in_word_20_bits_26_to_29(self):
        m = self.m
        m.call('Settings_Set',SWEETSPOT_DJ,0,1)  # The earlier Sweetspot bit, 22.
        m.call('Settings_Set',EDGEGUARD,EG_SIDE,2)  # Edgeguard Side: the neighboring bits 24-25.
        self.assertEqual([m.call('Settings_Get',SWEETSPOT,i) for i in range(2)], [0, 0])
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',SWEETSPOT,0,1)
        m.call('Settings_Set',SWEETSPOT,1,7)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[23] |= 0x04 | 7 << 3
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        self.assertEqual([m.call('Settings_Get',SWEETSPOT,i) for i in range(2)], [1, 7])
        self.assertEqual((m.call('Settings_Get',SWEETSPOT_DJ,0), m.call('Settings_Get',EDGEGUARD,EG_SIDE)), (1, 2))
        m.call('Settings_Set',SWEETSPOT,0,2)  # Out of range is ignored,
        m.call('Settings_Set',SWEETSPOT,1,8)
        m.call('Settings_Set',SWEETSPOT,3,0)  # and so is a fourth index (the third is Marth's).
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        # Version 11..18 records own word 20, so the bits are read as is.
        old = bytearray(after); old[4:6] = bytes((18,56))
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual([m.call('TMExtension_Read',EXT,SWEETSPOT,i) for i in range(2)], [1, 7])
        m.cpu.mem_write(EXT, after)
        m.call('Settings_Set',SWEETSPOT,0,0)
        m.call('Settings_Set',SWEETSPOT,1,0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)

    def test_records_before_version_11_never_read_the_sweetspot_bits(self):
        for version, payload in ((10,12), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',29,0,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload)); old[23] = 0xFF  # Valid-looking spare score bytes.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual([m.call('TMExtension_Read',EXT,SWEETSPOT,i) for i in range(2)], [0, 0])
            m.call('Settings_Set',29,0,0)  # Any edit migrates and claims word 20.
            self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
            self.assertEqual([m.call('Settings_Get',SWEETSPOT,i) for i in range(2)], [0, 0])

    def test_blast_zone_overlay_flag_lives_in_word_20_bit_23(self):
        m = self.m
        m.call('Settings_Set',29,2,1)  # Lava Overlay and the Double-Jump Indicator: bits 21 and 22.
        m.call('Settings_Set',SWEETSPOT_DJ,0,1)
        m.call('Settings_Set',11,10,1)  # Don't Reset Timers, the previous extension flag.
        self.assertEqual(m.call('Settings_Get',11,BLAST_ZONES), 0)
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',11,BLAST_ZONES,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[22] |= 0x80
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        self.assertEqual([m.call('Settings_Get',*key) for key in ((11,BLAST_ZONES), (29,2), (SWEETSPOT_DJ,0), (11,10), (11,9))], [1,1,1,1,0])
        m.call('Settings_Set',11,BLAST_ZONES,2)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        # Version 11..18 records own word 20, so the bit is read as is.
        old = bytearray(after); old[4:6] = bytes((18,56))
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,11,BLAST_ZONES), 1)
        m.cpu.mem_write(EXT, after)
        m.call('Settings_Set',11,BLAST_ZONES,0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)

    def test_invincibility_stoplight_flag_lives_in_word_80_bit_6(self):
        m = self.m
        m.call('Settings_Set',27,TECH_FOLLOWUP,5)  # Word 80 bits 4-5 and word 9 bit 14.
        m.call('Settings_Set',GRABS,GRABS_PERCENT_MAX,200)  # Word 88 (word 80 bits 0-3 are free).
        m.call('Settings_Set',11,BLAST_ZONES,1)
        self.assertEqual(m.call('Settings_Get',11,STOPLIGHT), 0)
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',11,STOPLIGHT,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[80] |= 0x40
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        self.assertEqual([m.call('Settings_Get',*key) for key in ((11,STOPLIGHT), (27,TECH_FOLLOWUP),
            (GRABS,GRABS_PERCENT_MAX), (11,BLAST_ZONES), (11,10), (11,9))], [1,5,200,1,0,0])
        m.call('Settings_Set',11,STOPLIGHT,2)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        m.call('Settings_Set',16,36,0)  # Its logical editor row, as the native hooks write it.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        m.call('Settings_Set',16,36,1)
        self.assertEqual((m.call('Settings_Get',16,36), m.call('Settings_Get',11,STOPLIGHT)), (1,1))

    def test_version_22_records_never_read_the_stoplight_bit_and_migration_clears_it(self):
        m = self.m
        m.call('Settings_Set',11,STOPLIGHT,1)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((22,72)); old[80] = 0xFF  # Valid-looking spare score bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,11,STOPLIGHT), 0)
        m.call('Settings_Set',11,BLAST_ZONES,1)  # Any edit migrates and claims word 80.
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.call('Settings_Get',11,STOPLIGHT), 0)
        m.call('Settings_Set',11,STOPLIGHT,1)  # A write to an old record migrates it first.
        m.cpu.mem_write(EXT, bytes(old))
        m.call('Settings_Set',11,STOPLIGHT,1)
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[80], 0x40)
        self.assertEqual(m.call('Settings_Get',11,STOPLIGHT), 1)

    def test_debug_menu_flag_lives_in_word_80_bit_9_above_cpu_movement(self):
        m = self.m
        m.call('Settings_Set',GRABS,GRABS_MOVEMENT,2)  # Word 80 bits 7-8, just below it.
        m.call('Settings_Set',GRABS,GRABS_PERCENT_MAX,200)  # Word 88 (bits 0-3 are free).
        m.call('Settings_Set',11,STOPLIGHT,1)  # Bit 6.
        self.assertEqual(m.call('Settings_Get',11,DEBUG_OFF), 0)
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',11,DEBUG_OFF,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[81] |= 0x02
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        self.assertEqual([m.call('Settings_Get',*key) for key in ((11,DEBUG_OFF), (GRABS,GRABS_MOVEMENT),
            (GRABS,GRABS_PERCENT_MAX), (11,STOPLIGHT))], [1,2,200,1])
        m.call('Settings_Set',GRABS,GRABS_MOVEMENT,0)  # Its neighbor's writes keep it.
        self.assertEqual(m.call('Settings_Get',11,DEBUG_OFF), 1)
        m.call('Settings_Set',GRABS,GRABS_MOVEMENT,2)
        m.call('Settings_Set',11,DEBUG_OFF,2)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        m.call('Settings_Set',16,37,0)  # Its logical editor row, as the native hooks write it.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        m.call('Settings_Set',16,37,1)
        self.assertEqual((m.call('Settings_Get',16,37), m.call('Settings_Get',11,DEBUG_OFF)), (1,1))

    def test_randall_timer_flag_lives_in_word_80_bit_20_above_target_practice(self):
        m = self.m
        m.call('Settings_Set',TARGETS,0,255); m.call('Settings_Set',TARGETS,2,1)  # Bits 10-17 and 19, just below it.
        m.call('Settings_Set',11,DEBUG_OFF,1)  # Bit 9.
        m.call('Settings_Set',11,9,1)  # Randall Overlay (flag 9), byte 8 bit 3.
        self.assertEqual(m.call('Settings_Get',11,RANDALL_TIMER), 0)
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set',11,RANDALL_TIMER,1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[82] |= 0x10
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)
        self.assertEqual([m.call('Settings_Get',*key) for key in ((11,RANDALL_TIMER), (TARGETS,0), (TARGETS,2),
            (11,DEBUG_OFF), (11,9))], [1,255,1,1,1])
        m.call('Settings_Set',TARGETS,2,0)  # Its neighbor's writes keep it.
        m.call('Settings_Set',TARGETS,0,0)
        self.assertEqual(m.call('Settings_Get',11,RANDALL_TIMER), 1)
        m.call('Settings_Set',TARGETS,0,255); m.call('Settings_Set',TARGETS,2,1)
        m.call('Settings_Set',11,RANDALL_TIMER,2)  # Out of range is ignored.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        m.call('Settings_Set',16,38,0)  # Its logical editor row, as the native hooks write it.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), before)
        m.call('Settings_Set',16,38,1)
        self.assertEqual((m.call('Settings_Get',16,38), m.call('Settings_Get',11,RANDALL_TIMER)), (1,1))
        self.assertEqual(m.call('Settings_Get',11,9), 1)  # Independent of Randall Overlay.

    def test_translucent_trails_take_word_80_bit_3_between_falco_position_and_the_followup(self):
        m = self.m
        m.call('Settings_Set', 31, PS_POSITION, 7)  # Bits 0-2, below it.
        m.call('Settings_Set', 27, TECH_FOLLOWUP, 4)  # Bits 4-5, above it.
        m.call('Settings_Set', 11, STOPLIGHT, 1)  # Bit 6.
        self.assertEqual(m.call('Settings_Get', 11, TRAILS_TRANSLUCENT), 0)
        core = m.record()
        before = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        m.call('Settings_Set', 11, TRAILS_TRANSLUCENT, 1)
        after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        expected = bytearray(before); expected[80] |= 0x08
        self.assertEqual(after, bytes(expected))
        self.assertEqual(after[:8], HEADER)  # Still the current version.
        self.assertEqual(m.record(), core)  # The trail rows keep their own core bits.
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, TRAILS_TRANSLUCENT), 1)
        self.assertEqual([m.call('Settings_Get', *key) for key in ((31, PS_POSITION), (27, TECH_FOLLOWUP),
            (11, STOPLIGHT))], [7, 4, 1])
        m.call('Settings_Set', 31, PS_POSITION, 0); m.call('Settings_Set', 27, TECH_FOLLOWUP, 0)
        self.assertEqual(m.call('Settings_Get', 11, TRAILS_TRANSLUCENT), 1)  # Its neighbors' writes keep it.
        m.call('Settings_Set', 31, PS_POSITION, 7); m.call('Settings_Set', 27, TECH_FOLLOWUP, 4)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), after)
        self.assertEqual(m.call('TMExtension_Write', EXT, 11, TRAILS_TRANSLUCENT, 2), 0)  # Out of range.
        for flag in RETIRED_TRANSLUCENT:
            m.call('Settings_Set', 11, flag, 1)
            self.assertEqual(m.call('Settings_Get', 11, flag), 0)
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()), (after, core))
        m.call('Settings_Set', 16, 39, 0)  # Its logical editor row, as the native hooks write it.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()), (before, core))
        m.call('Settings_Set', 16, 39, 1)
        self.assertEqual((m.call('Settings_Get', 16, 39), m.call('Settings_Get', 11, TRAILS_TRANSLUCENT)), (1, 1))
        self.assertEqual(m.record(), core)

    def test_records_before_version_26_read_bit_3_as_opaque_and_migration_clears_it(self):
        for version, record in ((25, 'version_25_record'), (24, 'version_24_record'), (23, 'version_23_record')):
            with self.subTest(version=version):
                self.setUp()
                m = self.m
                old = getattr(self, record)()  # Word 80 bits 0-3 hold CPU Percent 9: bit 3 set.
                self.assertTrue(old[80] & 0x08)
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, 11, TRAILS_TRANSLUCENT), 0)
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
                m.write(11, 1, 1)  # Very Fast, as an older build saves it.
                self.assertEqual([m.call('Settings_Get', 11, flag) for flag in (1, TRAILS_TRANSLUCENT)], [1, 0])
                migrated = m.cpu.mem_read(EXT, REGION_SIZE)
                self.assertEqual((migrated[4], migrated[80] & 0x08), (CURRENT, 0))

    def test_threat_range_lines_take_the_global_flags_byte_0_bit_0_below_the_name_colors(self):
        m = self.m
        EventColorTests.card_ready(m)  # So a change marks the card dirty.
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record, with another flag On.
        m.call('Settings_Set', EVENT_COLOR_SLOT, 0, 15)  # The color right above it.
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)  # Default Off.
        core = m.record()
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        colors = bytes(m.cpu.mem_read(EXT - COLORS, COLORS))
        flags = EXT - COLORS - GLOBALS
        self.assertEqual(bytes(m.cpu.mem_read(flags - 8, GLOBALS + 8)), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, THREAT_LINES, 1)
        self.assertEqual(m.call('TestDirty'), 1)
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags - 8, GLOBALS + 8)),
                         b'\xA5' * 4 + bytes(GLOBALS2) + b'\x01' + bytes(GLOBALS - 1))
        # Nothing else moves: the record, the colors, slots 17 and 18 or the core record.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(m.cpu.mem_read(EXT - COLORS, COLORS))),
                         (record, colors))
        self.assertEqual(m.record(), core)
        self.assertEqual((m.call('Settings_Get', 11, BLAST_ZONES), m.call('Settings_Get', EVENT_COLOR_SLOT, 0)), (1, 15))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, THREAT_LINES, 1)  # No change, no save.
        m.call('Settings_Set', 11, THREAT_LINES, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, THREAT_LINES)), (0, 1))
        m.cpu.mem_write(flags, b'\xFE\xFF\xFF\xFF')  # The other bits aren't its own:
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)  # only bit 0 reads,
        m.call('Settings_Set', 11, THREAT_LINES, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\xFF' * GLOBALS)  # and only bit 0 writes.
        m.call('Settings_Set', 16, 41, 0)  # Its logical editor row, as the native hooks write it.
        self.assertEqual((m.call('Settings_Get', 16, 41), m.call('Settings_Get', 11, THREAT_LINES)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\xFE\xFF\xFF\xFF')
        m.call('Settings_Set', 16, 41, 1)
        self.assertEqual((m.call('Settings_Get', 16, 41), m.call('Settings_Get', 11, THREAT_LINES)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)

    def test_threat_lines_you_takes_the_global_flags_byte_0_bit_1_beside_all(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES_YOU), 0)  # Default Off.
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, THREAT_LINES_YOU, 1)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, THREAT_LINES_YOU)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x02' + bytes(GLOBALS - 1))
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)  # Each its own bit.
        m.call('Settings_Set', 11, THREAT_LINES, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x03' + bytes(GLOBALS - 1))
        m.call('Settings_Set', 11, THREAT_LINES_YOU, 0)
        self.assertEqual((m.call('Settings_Get', 11, THREAT_LINES), m.call('Settings_Get', 11, THREAT_LINES_YOU)), (1, 0))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x01' + bytes(GLOBALS - 1))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, THREAT_LINES_YOU, 0)  # No change, no save.
        m.call('Settings_Set', 11, THREAT_LINES_YOU, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, THREAT_LINES_YOU)), (0, 0))
        m.call('Settings_Set', 16, 42, 1)  # Its logical editor row.
        self.assertEqual((m.call('Settings_Get', 16, 42), m.call('Settings_Get', 11, THREAT_LINES_YOU)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        # A version 27 record doesn't own it: it reads Off until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, THREAT_LINES_YOU), 0)

    def test_escape_ic_di_takes_the_global_flags_byte_0_bit_2_beside_the_threat_lines(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', 11, ESCAPE_IC_DI), 0)  # Default Off.
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 1)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, ESCAPE_IC_DI)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'' + bytes(GLOBALS - 1))
        for other in (THREAT_LINES, THREAT_LINES_YOU):  # Each its own bit.
            self.assertEqual(m.call('Settings_Get', 11, other), 0)
        m.call('Settings_Set', 11, THREAT_LINES, 1); m.call('Settings_Set', 11, THREAT_LINES_YOU, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'' + bytes(GLOBALS - 1))
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 0)
        self.assertEqual([m.call('Settings_Get', 11, flag) for flag in (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI)],
                         [1, 1, 0])
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'' + bytes(GLOBALS - 1))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 0)  # No change, no save.
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, ESCAPE_IC_DI)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 1)
        # A version 27 record doesn't own it: it reads Off until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, ESCAPE_IC_DI), 0)

    def test_line_colors_take_the_global_flags_bytes_1_and_2_and_the_hops_are_target_practices(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        # The word's zeros read as the defaults.
        self.assertEqual([m.call('Settings_Get', LINE_COLOR, line) for line in range(LINES)], list(LINE_DEFAULTS))
        m.call('TestClearDirty')
        m.call('Settings_Set', LINE_COLOR, LINE_DOUBLE_JUMP, 3)  # Blue: 2 past Red.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', LINE_COLOR, LINE_DOUBLE_JUMP)), (1, 3))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x02\x00\x00')
        m.call('Settings_Set', LINE_COLOR, LINE_DASH, 0)  # White: 5 past Teal, wrapping.
        m.call('Settings_Set', LINE_COLOR, LINE_WAVEDASH, 6)  # Magenta: 7 past Lavender, wrapping.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x52\x07\x00')
        m.call('Settings_Set', LINE_COLOR, LINE_DROP, 9)  # Purple: 6 past Blue.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x52\x67\x00')
        mine = (LINE_DOUBLE_JUMP, LINE_DASH, LINE_WAVEDASH, LINE_DROP)
        self.assertEqual([m.call('Settings_Get', LINE_COLOR, line) for line in mine], [3, 0, 6, 9])
        m.call('Settings_Set', 11, THREAT_LINES, 1)  # The flags beside them are their own.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x01\x52\x67\x00')
        m.call('TestClearDirty')
        m.call('Settings_Set', LINE_COLOR, LINE_DASH, 0)  # No change, no save.
        m.call('Settings_Set', LINE_COLOR, LINE_DASH, 15)  # Out of range is ignored.
        m.call('Settings_Set', LINE_COLOR, LINES, 1)  # Not a line.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', LINE_COLOR, LINE_DASH)), (0, 0))
        self.assertEqual(m.call('Settings_Get', LINE_COLOR, LINES), 0)
        # A stored 15 isn't a color: it reads as the default.
        m.cpu.mem_write(flags + 1, b'\xFF\xFF')
        self.assertEqual([m.call('Settings_Get', LINE_COLOR, line) for line in mine], [LINE_DEFAULTS[line] for line in mine])
        m.call('Settings_Set', LINE_COLOR, LINE_DOUBLE_JUMP, 1)  # And writing one writes only its nibble.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x01\xF0\xFF\x00')
        m.call('Settings_Set', LINE_COLOR, LINE_DROP, 3)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x01\xF0\x0F\x00')
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        # The hops' are Target Practice's Hop Peak Lines colors, both ways.
        m.call('Settings_Set', LINE_COLOR, LINE_SHORT_HOP, 2)
        m.call('Settings_Set', TARGETS, TARGETS_FH_COLOR, 12)
        self.assertEqual((m.call('Settings_Get', TARGETS, TARGETS_SH_COLOR), m.call('Settings_Get', LINE_COLOR, LINE_FULL_HOP)),
                         (2, 12))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x01\xF0\x0F\x00')
        # A version 27 record doesn't own the word: the defaults until it migrates.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual([m.call('TMExtension_Read', EXT, LINE_COLOR, line) for line in (LINE_WAVEDASH, LINE_DROP)],
                         [LINE_DEFAULTS[LINE_WAVEDASH], LINE_DEFAULTS[LINE_DROP]])

    def test_escape_ic_precision_takes_the_global_flags_byte_3_bits_0_and_1(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION), 0)  # The word's zeros read as Perfect.
        m.call('TestClearDirty')
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 2)  # Human.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION)), (1, 2))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x00\x00\x02')
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 1)  # Its neighbors in the word are their own.
        m.call('Settings_Set', LINE_COLOR, LINE_DROP, 9)  # Purple: 6 past Blue.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x04\x00\x60\x02')
        for value in range(ESCAPE_IC_PRECISIONS):
            m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, value)
            self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION), value)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x04\x00\x60\x03')
        m.call('TestClearDirty')
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 3)  # No change, no save.
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, ESCAPE_IC_PRECISIONS)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION)), (0, 3))
        # Byte 3's other bits are free: reading ignores them and writing keeps them.
        m.cpu.mem_write(flags + 3, b'\xFC')
        self.assertEqual(m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION), 0)
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\xFD')
        # The event's other rows stay in the record, and the record never holds this one.
        m.call('Settings_Set', ESCAPE_IC, 0, 13)
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 1)
        self.assertEqual([m.call('Settings_Get', ESCAPE_IC, i) for i in range(3)], [13, 1, 1])
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\xFD')
        m.call('Settings_Set', ESCAPE_IC, 0, 0)
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_HANDOFF, 0)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)
        # A version 27 record doesn't own the word: Perfect until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, ESCAPE_IC, ESCAPE_IC_PRECISION), 0)

    def test_powershield_cpu_lines_take_the_second_global_words_byte_0_bits_0_to_3(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        m.call('Settings_Set', 11, THREAT_LINES, 1)  # The global flags, right above it.
        word = EXT - BELOW
        record, core = bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()
        flags = bytes(m.cpu.mem_read(word + GLOBALS2, GLOBALS))
        self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 0)  # The word's zeros read as Off.
        self.assertEqual(bytes(m.cpu.mem_read(word - 4, 4 + GLOBALS2)), b'\xA5' * 4 + bytes(GLOBALS2))
        for value in list(range(1, PS_CPU_LINES_COUNT)) + [0]:  # Every value is a choice, stored as itself.
            m.call('TestClearDirty')
            m.call('Settings_Set', 31, PS_CPU_LINES, value)
            self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_CPU_LINES)), (1, value))
            self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), bytes((value,)) + bytes(GLOBALS2 - 1))
        m.call('Settings_Set', 31, PS_CPU_LINES, 9)
        m.call('TestClearDirty')
        m.call('Settings_Set', 31, PS_CPU_LINES, 9)  # No change, no save.
        for value in (PS_CPU_LINES_COUNT, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', 31, PS_CPU_LINES, value)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_CPU_LINES)), (0, 9))
        # Nothing else moves: the record, the global flags, slot 17 or the core record.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(m.cpu.mem_read(word + GLOBALS2, GLOBALS))),
                         (record, flags))
        self.assertEqual((bytes(m.cpu.mem_read(word - 4, 4)), m.record()), (b'\xA5' * 4, core))
        # Powershield's other rows stay in the record, and the record never holds this one.
        for index, count in enumerate(PS_COUNTS):
            m.call('Settings_Set', 31, index, count - 1)
        self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 9)
        self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), b'\x09' + bytes(GLOBALS2 - 1))
        # The word's other bits are free: reading ignores them and writing keeps them.
        m.cpu.mem_write(word, b'\xF0\xFF\xFF\xFF')
        self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 0)
        m.call('Settings_Set', 31, PS_CPU_LINES, 6)
        self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), b'\xF6\xFF\xFF\xFF')
        # A version 28 record doesn't own the word: Off until it migrates.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4] = 28
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_CPU_LINES), 0)
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, THREAT_LINES), 1)  # Its global flags are its own.

    def test_powershield_cpu_vulnerability_takes_the_second_global_words_byte_0_bits_4_and_5(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        m.call('Settings_Set', 31, PS_CPU_LINES, 9)  # Its neighbor in the word.
        word = EXT - BELOW
        record, core = bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()
        self.assertEqual(m.call('Settings_Get', 31, PS_CPU_VULN), 0)  # The word's zeros read as Off.
        for value in list(range(1, PS_CPU_VULN_COUNT)) + [0]:  # Every value is a choice, stored as itself.
            m.call('TestClearDirty')
            m.call('Settings_Set', 31, PS_CPU_VULN, value)
            self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_CPU_VULN)), (1, value))
            self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), bytes((9 | value << 4,)) + bytes(GLOBALS2 - 1))
            self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 9)
        m.call('Settings_Set', 31, PS_CPU_VULN, 2)
        m.call('TestClearDirty')
        m.call('Settings_Set', 31, PS_CPU_VULN, 2)  # No change, no save.
        for value in (PS_CPU_VULN_COUNT, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', 31, PS_CPU_VULN, value)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_CPU_VULN)), (0, 2))
        m.call('Settings_Set', 31, PS_CPU_LINES, 15)  # The lines keep it, and it keeps them.
        self.assertEqual(bytes(m.cpu.mem_read(word, 1)), b'\x2F')
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()), (record, core))
        # The word's other bits are free: reading ignores them and writing keeps them.
        m.cpu.mem_write(word, b'\xCF\xFF\xFF\xFF')
        self.assertEqual(m.call('Settings_Get', 31, PS_CPU_VULN), 0)
        m.call('Settings_Set', 31, PS_CPU_VULN, 3)
        self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), b'\xFF\xFF\xFF\xFF')
        # A version 28 record doesn't own the word: Off until it migrates.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4] = 28
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_CPU_VULN), 0)

    def test_powershield_bubble_takes_the_second_global_words_byte_1_bits_0_to_3(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        m.call('Settings_Set', 31, PS_CPU_LINES, 9)  # Its neighbors in the word.
        m.call('Settings_Set', 31, PS_CPU_VULN, 2)
        word = EXT - BELOW
        record, core = bytes(m.cpu.mem_read(EXT, REGION_SIZE)), m.record()
        flags = bytes(m.cpu.mem_read(word + GLOBALS2, GLOBALS))
        # The word's zeros read as Gray, the default. Every value is a choice, stored as its
        # distance from Gray mod 16: Off is 3, White 4, ... Lavender 2, Gray 0.
        self.assertEqual(m.call('Settings_Get', 31, PS_BUBBLE), PS_BUBBLE_DEFAULT)
        stored = lambda value: (value + PS_BUBBLE_COUNT - PS_BUBBLE_DEFAULT) % PS_BUBBLE_COUNT
        self.assertEqual((stored(0), stored(1), stored(15), stored(PS_BUBBLE_DEFAULT)), (3, 4, 2, 0))
        for value in [v for v in range(PS_BUBBLE_COUNT) if v != PS_BUBBLE_DEFAULT] + [PS_BUBBLE_DEFAULT]:
            m.call('TestClearDirty')
            m.call('Settings_Set', 31, PS_BUBBLE, value)
            self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_BUBBLE)), (1, value))
            self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), bytes((0x29, stored(value), 0, 0)))
            self.assertEqual((m.call('Settings_Get', 31, PS_CPU_LINES), m.call('Settings_Get', 31, PS_CPU_VULN)), (9, 2))
        m.call('Settings_Set', 31, PS_BUBBLE, 7)
        m.call('TestClearDirty')
        m.call('Settings_Set', 31, PS_BUBBLE, 7)  # No change, no save.
        for value in (PS_BUBBLE_COUNT, 0xFFFFFFFF):  # Out of range is ignored.
            m.call('Settings_Set', 31, PS_BUBBLE, value)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 31, PS_BUBBLE)), (0, 7))
        m.call('Settings_Set', 31, PS_CPU_LINES, 15)  # Byte 0's settings keep it, and it keeps them.
        m.call('Settings_Set', 31, PS_CPU_VULN, 3)
        self.assertEqual(bytes(m.cpu.mem_read(word, 2)), b'\x3F\x0A')
        # Nothing else moves: the record, the global flags, slot 17 or the core record.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(m.cpu.mem_read(word + GLOBALS2, GLOBALS))),
                         (record, flags))
        self.assertEqual((bytes(m.cpu.mem_read(word - 4, 4)), m.record()), (b'\xA5' * 4, core))
        # The word's other bits are free: reading ignores them and writing keeps them.
        m.cpu.mem_write(word, b'\xFF\xF0\xFF\xFF')
        self.assertEqual(m.call('Settings_Get', 31, PS_BUBBLE), PS_BUBBLE_DEFAULT)
        m.call('Settings_Set', 31, PS_BUBBLE, 5)
        self.assertEqual(bytes(m.cpu.mem_read(word, GLOBALS2)), b'\xFF\xF8\xFF\xFF')
        # A version 28 record doesn't own the word: Gray until it migrates, which zeroes it.
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4] = 28
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_BUBBLE), PS_BUBBLE_DEFAULT)

    def test_target_sizes_take_the_global_flags_byte_3_bits_3_to_6(self):
        m = self.m
        EventColorTests.card_ready(m)
        sizes = lambda: tuple(m.call('Settings_Get', TARGETS, i) for i in (TARGETS_SIZE, TARGETS_COMBO_SIZE))
        self.assertEqual(sizes(), TARGETS_SIZE_DEFAULTS)  # No record: Tiny and Small.
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(sizes(), TARGETS_SIZE_DEFAULTS)  # The word's zeros read as the defaults.
        m.call('TestClearDirty')
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, 2)  # Actual Size: 2 past Tiny.
        self.assertEqual((m.call('TestDirty'), sizes()), (1, (2, 1)))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x00\x00\x10')
        m.call('Settings_Set', TARGETS, TARGETS_COMBO_SIZE, 0)  # Tiny: 2 past Small, mod 3.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x00\x00\x50')
        m.call('Settings_Set', TARGETS, TARGETS_COMBO_SIZE, 1)  # Back to Small: 0.
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x00\x00\x00\x10')
        for size in range(TARGETS_SIZES):
            for combo in range(TARGETS_SIZES):
                m.call('Settings_Set', TARGETS, TARGETS_SIZE, size)
                m.call('Settings_Set', TARGETS, TARGETS_COMBO_SIZE, combo)
                self.assertEqual(sizes(), (size, combo))
        # Handoff Precision and Edgeguard's Camera's top bit, below them in byte 3, and the
        # word's other bytes are their own.
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 3)
        m.call('Settings_Set', 11, ESCAPE_IC_DI, 1)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_HALF)
        self.assertEqual(sizes(), (2, 2))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x04\x00\x00\x37')  # 2 and 1 stored, camera, precision 3.
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, 0); m.call('Settings_Set', TARGETS, TARGETS_COMBO_SIZE, 1)
        self.assertEqual((m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION), m.call('Settings_Get', 11, ESCAPE_IC_DI),
                          m.call('Settings_Get', EDGEGUARD, EG_CAMERA)), (3, 1, EG_CAMERA_HALF))
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\x07')
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 0)
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))  # Normal is the record's word 56 again.
        m.call('TestClearDirty')
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, 0)  # No change, no save.
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, TARGETS_SIZES)  # Out of range is ignored.
        m.call('Settings_Set', TARGETS, TARGETS_COMBO_SIZE, TARGETS_SIZES)
        self.assertEqual((m.call('TestDirty'), sizes()), (0, TARGETS_SIZE_DEFAULTS))
        # A stored 3 isn't a size: it reads as the default. Bit 7 is free and bit 2 is
        # Edgeguard's: reading ignores them and writing keeps them.
        m.cpu.mem_write(flags + 3, b'\xFF')
        self.assertEqual(sizes(), TARGETS_SIZE_DEFAULTS)
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags + 3, 1)), b'\xEF')
        self.assertEqual((sizes(), m.call('Settings_Get', ESCAPE_IC, ESCAPE_IC_PRECISION)), ((1, 1), 3))
        # The record never holds them, and Target Practice's record rows keep their values.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)
        self.assertEqual(tuple(m.call('Settings_Get', TARGETS, i) for i in range(TARGETS_COUNT)), TARGETS_DEFAULTS)
        # A version 27 record doesn't own the word: the defaults until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(tuple(m.call('TMExtension_Read', EXT, TARGETS, i) for i in (TARGETS_SIZE, TARGETS_COMBO_SIZE)),
                         TARGETS_SIZE_DEFAULTS)

    def test_strict_powershield_osd_takes_the_global_flags_byte_0_bit_3(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(m.call('Settings_Get', 11, STRICT_POWERSHIELD_OSD), 0)  # Default Off.
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, STRICT_POWERSHIELD_OSD, 1)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, STRICT_POWERSHIELD_OSD)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x08' + bytes(GLOBALS - 1))
        for other in (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI):  # Each its own bit.
            self.assertEqual(m.call('Settings_Get', 11, other), 0)
        for other in (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI):
            m.call('Settings_Set', 11, other, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x0f' + bytes(GLOBALS - 1))
        m.call('Settings_Set', 11, STRICT_POWERSHIELD_OSD, 0)
        self.assertEqual([m.call('Settings_Get', 11, flag) for flag in
                          (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI, STRICT_POWERSHIELD_OSD)], [1, 1, 1, 0])
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x07' + bytes(GLOBALS - 1))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, STRICT_POWERSHIELD_OSD, 0)  # No change, no save.
        m.call('Settings_Set', 11, STRICT_POWERSHIELD_OSD, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, STRICT_POWERSHIELD_OSD)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        m.call('Settings_Set', 11, STRICT_POWERSHIELD_OSD, 1)
        # A version 27 record doesn't own it: it reads Off until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, STRICT_POWERSHIELD_OSD), 0)

    def test_hitbox_trails_behind_takes_the_global_flags_byte_0_bit_4(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        others = (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI, STRICT_POWERSHIELD_OSD)
        self.assertEqual(m.call('Settings_Get', 11, TRAILS_BEHIND), 0)  # Default Off.
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, TRAILS_BEHIND, 1)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, TRAILS_BEHIND)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x10' + bytes(GLOBALS - 1))
        for other in others:  # Each its own bit.
            self.assertEqual(m.call('Settings_Get', 11, other), 0)
        for other in others:
            m.call('Settings_Set', 11, other, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x1f' + bytes(GLOBALS - 1))
        m.call('Settings_Set', 11, TRAILS_BEHIND, 0)
        self.assertEqual([m.call('Settings_Get', 11, flag) for flag in others + (TRAILS_BEHIND,)], [1, 1, 1, 1, 0])
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), b'\x0f' + bytes(GLOBALS - 1))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, TRAILS_BEHIND, 0)  # No change, no save.
        m.call('Settings_Set', 11, TRAILS_BEHIND, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, TRAILS_BEHIND)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        m.call('Settings_Set', 11, TRAILS_BEHIND, 1)
        # A version 27 record doesn't own it: it reads Off until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, TRAILS_BEHIND), 0)

    def test_full_charge_takes_the_global_flags_byte_0_bit_5(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        others = (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI, STRICT_POWERSHIELD_OSD, TRAILS_BEHIND)
        self.assertEqual(m.call('Settings_Get', 11, FULL_CHARGE), 0)  # Default Off.
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, FULL_CHARGE, 1)
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, FULL_CHARGE)), (1, 1))
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((0x20,)) + bytes(GLOBALS - 1))
        for other in others + (HOP_LINES_YOU, UPB_OVERLAY_YOU):  # Each its own bit.
            self.assertEqual(m.call('Settings_Get', 11, other), 0)
        for other in others:
            m.call('Settings_Set', 11, other, 1)
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((0x3F,)) + bytes(GLOBALS - 1))
        m.call('Settings_Set', 11, FULL_CHARGE, 0)
        self.assertEqual([m.call('Settings_Get', 11, flag) for flag in others + (FULL_CHARGE,)], [1, 1, 1, 1, 1, 0])
        self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((0x1F,)) + bytes(GLOBALS - 1))
        m.call('TestClearDirty')
        m.call('Settings_Set', 11, FULL_CHARGE, 0)  # No change, no save.
        m.call('Settings_Set', 11, FULL_CHARGE, 2)  # Out of range is ignored.
        self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, FULL_CHARGE)), (0, 0))
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
        m.call('Settings_Set', 11, FULL_CHARGE, 1)
        # A version 27 record doesn't own it: it reads Off until it migrates.
        old = bytearray(record); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, FULL_CHARGE), 0)

    def test_hop_lines_and_up_b_overlay_you_take_the_global_flags_byte_0_bits_6_and_7(self):
        m = self.m
        EventColorTests.card_ready(m)
        m.call('Settings_Set', 11, BLAST_ZONES, 1)  # Makes the record.
        flags = EXT - COLORS - GLOBALS
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        older = (THREAT_LINES, THREAT_LINES_YOU, ESCAPE_IC_DI, STRICT_POWERSHIELD_OSD, TRAILS_BEHIND, FULL_CHARGE)
        for flag, bit, row in ((HOP_LINES_YOU, 0x40, HOP_LINES_YOU_ROW), (UPB_OVERLAY_YOU, 0x80, UPB_OVERLAY_YOU_ROW)):
            with self.subTest(flag=flag):
                m.cpu.mem_write(flags, bytes(GLOBALS))
                self.assertEqual(m.call('Settings_Get', 11, flag), 0)  # Default Off.
                m.call('TestClearDirty')
                m.call('Settings_Set', 11, flag, 1)
                self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, flag)), (1, 1))
                self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((bit,)) + bytes(GLOBALS - 1))
                for other in older + (HOP_LINES_YOU + UPB_OVERLAY_YOU - flag,):  # Each its own bit.
                    self.assertEqual(m.call('Settings_Get', 11, other), 0)
                for other in older:
                    m.call('Settings_Set', 11, other, 1)
                self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((bit | 0x3F,)) + bytes(GLOBALS - 1))
                m.call('Settings_Set', 11, flag, 0)
                self.assertEqual([m.call('Settings_Get', 11, f) for f in older + (flag,)], [1, 1, 1, 1, 1, 1, 0])
                self.assertEqual(bytes(m.cpu.mem_read(flags, GLOBALS)), bytes((0x3F,)) + bytes(GLOBALS - 1))
                m.call('TestClearDirty')
                m.call('Settings_Set', 11, flag, 0)  # No change, no save.
                m.call('Settings_Set', 11, flag, 2)  # Out of range is ignored.
                self.assertEqual((m.call('TestDirty'), m.call('Settings_Get', 11, flag)), (0, 0))
                m.call('Settings_Set', 16, row, 1)  # Its logical editor row.
                self.assertEqual((m.call('Settings_Get', 16, row), m.call('Settings_Get', 11, flag)), (1, 1))
                self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # Never the record itself.
                # A version 27 record doesn't own it: it reads Off until it migrates.
                old = bytearray(record); old[4] = 27
                m.cpu.mem_write(EXT, bytes(old))
                self.assertEqual(m.call('TMExtension_Read', EXT, 11, flag), 0)
                m.cpu.mem_write(EXT, record)

    def test_version_22_records_never_read_the_randall_timer_bit_and_migration_clears_it(self):
        m = self.m
        m.call('Settings_Set',11,RANDALL_TIMER,1)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((22,72)); old[82] = 0xFF  # Valid-looking spare score bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,11,RANDALL_TIMER), 0)
        m.call('Settings_Set',11,BLAST_ZONES,1)  # Any edit migrates and claims word 80.
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.call('Settings_Get',11,RANDALL_TIMER), 0)
        m.cpu.mem_write(EXT, bytes(old))
        m.call('Settings_Set',11,RANDALL_TIMER,1)  # A write to an old record migrates it first.
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[82], 0x10)
        self.assertEqual(m.call('Settings_Get',11,RANDALL_TIMER), 1)

    def test_version_22_records_never_read_the_debug_menu_bit_and_migration_clears_it(self):
        m = self.m
        m.call('Settings_Set',11,DEBUG_OFF,1)
        old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
        old[4:6] = bytes((22,72)); old[81] = 0xFF  # Valid-looking spare score bytes.
        m.cpu.mem_write(EXT, bytes(old))
        self.assertEqual(m.call('TMExtension_Read',EXT,11,DEBUG_OFF), 0)
        m.call('Settings_Set',11,BLAST_ZONES,1)  # Any edit migrates and claims word 80.
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.call('Settings_Get',11,DEBUG_OFF), 0)
        m.cpu.mem_write(EXT, bytes(old))
        m.call('Settings_Set',11,DEBUG_OFF,1)  # A write to an old record migrates it first.
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
        self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[81], 0x02)
        self.assertEqual(m.call('Settings_Get',11,DEBUG_OFF), 1)

    def test_records_before_version_11_never_read_the_blast_zone_overlay_bit(self):
        for version, payload in ((10,12), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',29,0,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload)); old[22] = 0xFF  # Valid-looking spare score bytes.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual(m.call('TMExtension_Read',EXT,11,BLAST_ZONES), 0)
            m.call('Settings_Set',29,0,0)  # Any edit migrates and claims word 20.
            self.assertEqual(m.cpu.mem_read(EXT, REGION_SIZE)[4], CURRENT)
            self.assertEqual(m.call('Settings_Get',11,BLAST_ZONES), 0)

    def test_older_records_never_read_byte_35_and_migration_claims_it_as_defaults(self):
        for version, payload in ((14,16), (10,12), (6,8)):
            m = Machine(); m.init()
            m.cpu.mem_write(EXT - 4, b'\xA5' * 100)
            m.call('Settings_Set',30,1,1)
            old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE))
            old[4:6] = bytes((version,payload)); old[35] = 0x23  # Valid-looking spare score bytes.
            m.cpu.mem_write(EXT, bytes(old))
            self.assertEqual((m.call('TMExtension_Read',EXT,30,2), m.call('TMExtension_Read',EXT,30,3)), (0,0))
            self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), bytes(old))
            m.call('Settings_Set',30,2,5)
            after = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
            self.assertEqual((after[4], after[35]), (CURRENT, 0x05))
            self.assertEqual(after[OWNED_SIZE:], bytes(old[OWNED_SIZE:]))
            self.assertEqual((m.call('Settings_Get',30,2), m.call('Settings_Get',30,3)), (5,0))

class RelocatedExtensionTests(unittest.TestCase):
    dat_path = fixtures.RelocatedDATSettingsTests.dat_path
    def setUp(self): fixtures.RelocatedDATSettingsTests.setUp(self)
    def test_extension_roundtrip_in_optimized_production_dat(self):
        m = self.m
        m.init()
        core = m.record()
        for field, counts, _ in FIELDS + SHIELD_FIELDS:
            for index, count in enumerate(counts): m.call('DAT_Set', field, index, count - 1)
        for color in range(8):
            m.call('DAT_Set', 14, 30, color)
            self.assertEqual(m.call('DAT_Get', 14, 30), color)
        m.call('DAT_Set', 17, 16, 1)
        self.assertEqual(m.call('DAT_Get', 14, 30), 7)
        self.assertEqual(m.record(), core)
        saved = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        fixture = fixtures.RelocatedDATSettingsTests(); fixture.setUp()
        fixture.m.put(core); fixture.m.cpu.mem_write(EXT, saved)
        for field, counts, _ in FIELDS + SHIELD_FIELDS:
            self.assertEqual(tuple(fixture.m.call('DAT_Get', field, i) for i in range(len(counts))),
                             tuple(count - 1 for count in counts))
        self.assertEqual(fixture.m.call('DAT_Get', 14, 30), 7)

    def test_low_laser_position_and_height_roundtrip_in_optimized_production_dat(self):
        m = self.m
        m.init()
        m.call('DAT_Set', 30, 2, 9); m.call('DAT_Set', 30, 3, 4)
        saved = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(saved[35], 9 | 4 << 4)
        fixture = fixtures.RelocatedDATSettingsTests(); fixture.setUp()
        fixture.m.put(m.record()); fixture.m.cpu.mem_write(EXT, saved)
        self.assertEqual((fixture.m.call('DAT_Get', 30, 2), fixture.m.call('DAT_Get', 30, 3)), (9, 4))

    def test_egg_counter_position_roundtrip_in_optimized_production_dat(self):
        m = self.m
        m.init()
        m.call('DAT_Set', COSTUME, 1, 3); m.call('DAT_Set', EGGS_COUNTER, 0, 4)
        saved = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        self.assertEqual(saved[51], 3 | 4 << 5)
        fixture = fixtures.RelocatedDATSettingsTests(); fixture.setUp()
        fixture.m.put(m.record()); fixture.m.cpu.mem_write(EXT, saved)
        self.assertEqual((fixture.m.call('DAT_Get', EGGS_COUNTER, 0), fixture.m.call('DAT_Get', COSTUME, 1)), (4, 3))

    def test_v1_migration_uses_real_production_dat_relocations(self):
        m = self.m; m.init()
        legacy = b'TYEX\x01\x04\xA5\x5A\x06\x98\x7A\xA0'
        m.cpu.mem_write(EXT, legacy + b'\xE5' * (REGION_SIZE - len(legacy)))
        core = m.record()
        self.assertEqual(m.call('DAT_Get',14,30), 6)
        self.assertEqual(tuple(m.call('DAT_Get',27,i) for i in range(len(COUNTS))),
                         (8,1,0,2,2,2,3,1,7,0,0,0))
        self.assertEqual(tuple(m.call('DAT_Get',28,i) for i in range(len(LEDGE_COUNTS))), LEDGE_DEFAULTS)
        self.assertEqual(bytes(m.cpu.mem_read(EXT,8)), HEADER)
        self.assertEqual(bytes(m.cpu.mem_read(EXT+OWNED_SIZE,REGION_SIZE-OWNED_SIZE)),
                         b'\xE5'*(REGION_SIZE-OWNED_SIZE))
        self.assertEqual(m.record(),core)


class EventColorTests(unittest.TestCase):
    """The event name colors (T11): version 27 claims the 32 bytes below the
    record, score slots 20..27, a nibble per color slot. The test image's
    Events_ColorSlot gives each of the first four pages' events 16 slots in turn."""

    def setUp(self):
        self.m = Machine()
        self.m.init()
        self.m.cpu.mem_write(EXT - BELOW - 4, b'\xA5' * (BELOW + 100))
        self.card_ready(self.m)

    @staticmethod
    def card_ready(m):
        m.cpu.mem_write(0x80433330, struct.pack('>I', 1))
        m.cpu.mem_write(0x80433374, struct.pack('>I', 0x80407000))
        m.cpu.mem_write(0x80432A68, struct.pack('>2I', 0x80409000, 0x8040A000))

    def colors(self, m=None):
        return bytes((m or self.m).cpu.mem_read(EXT - COLORS, COLORS))

    def below(self, m=None):
        """Score slots 17, 18 and 19: a canary, the second global word and the global flags."""
        return bytes((m or self.m).cpu.mem_read(EXT - BELOW - 4, GLOBALS2 + GLOBALS + 4))

    def slots(self, m=None):
        m = m or self.m
        return [m.call('Settings_Get', EVENT_COLOR_SLOT, slot) for slot in range(COLOR_SLOTS)]

    def test_each_slot_is_its_own_nibble_and_every_value_is_a_choice(self):
        m = self.m
        m.call('Settings_Set', 27, 0, 8)  # Makes the record: every name Default.
        self.assertEqual(self.colors(), bytes(COLORS))
        record = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        chosen = [(slot * 7 + 3) % 16 for slot in range(COLOR_SLOTS)]
        for slot, value in enumerate(chosen):
            m.call('TestClearDirty')
            m.call('Settings_Set', EVENT_COLOR_SLOT, slot, value)
            self.assertEqual(m.call('TestDirty'), int(value != 0), slot)  # Only a change saves.
        self.assertEqual(self.colors(), bytes(chosen[i * 2] | chosen[i * 2 + 1] << 4 for i in range(COLORS)))
        self.assertEqual(self.slots(), chosen)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), record)  # The record itself never changes,
        self.assertEqual(self.below(), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))  # nor the global words or slot 17.
        before = self.colors()
        m.call('TestClearDirty')
        for slot, value in ((0, 16), (COLOR_SLOTS, 1), (0xFFFFFFFF, 1)):
            m.call('Settings_Set', EVENT_COLOR_SLOT, slot, value)  # Not a choice, or not a slot: ignored.
        self.assertEqual((self.colors(), m.call('TestDirty')), (before, 0))
        self.assertEqual(m.call('Settings_Get', EVENT_COLOR_SLOT, COLOR_SLOTS), 0)
        m.call('Settings_Set', EVENT_NAME_COLOR, 0, 5)  # Read-only.
        self.assertEqual(self.colors(), before)

    def test_a_first_color_makes_the_record_with_every_other_name_default(self):
        m = self.m
        m.call('Settings_Set', EVENT_COLOR_SLOT, 5, 9)
        self.assertEqual(bytes(m.cpu.mem_read(EXT, 8)), HEADER)
        self.assertEqual(self.colors(), bytes(2) + bytes((9 << 4,)) + bytes(COLORS - 3))
        self.assertEqual(self.below(), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))
        for field, counts, defaults in FIELDS:
            self.assertEqual(tuple(m.call('Settings_Get', field, i) for i in range(len(counts))), defaults)

    def test_the_event_shown_finds_its_slot(self):
        m = self.m
        m.call('Settings_Set', EVENT_PAGE, 0, 1)
        m.call('Settings_Set', EVENT_COLOR, 3, 7)
        self.assertEqual((m.call('Settings_Get', EVENT_COLOR, 3), m.call('Settings_Get', EVENT_COLOR_SLOT, 19)), (7, 7))
        m.call('Settings_Set', EVENT_PAGE, 0, 2)
        self.assertEqual(m.call('Settings_Get', EVENT_COLOR, 3), 0)  # Slot 35.
        m.call('Settings_Set', EVENT_COLOR, 16, 5)  # No slot: ignored.
        self.assertEqual(m.call('Settings_Get', EVENT_COLOR, 16), 0)
        self.assertEqual(self.slots(), [7 if slot == 19 else 0 for slot in range(COLOR_SLOTS)])

    def saved_everywhere(self, m):
        """A record with something other than its default in each word."""
        for field in (27, 28, 29, 30, 31, 33, 34, 39, 41, 42, 43, 44, 45, 46, 48, 49, 50, 51, 53, 56):
            for index in range(40):
                m.call('Settings_Set', field, index, 1)
        # Not the record's, so back to their defaults: the global flags word's, which only
        # version 28 and later own, and the second global word's, which only version 29 owns.
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 0)
        m.call('Settings_Set', 31, PS_CPU_LINES, 0)
        m.call('Settings_Set', 31, PS_CPU_VULN, 0)
        m.call('Settings_Set', 31, PS_BUBBLE, PS_BUBBLE_DEFAULT)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, EG_CAMERA_ZOOMED_OUT)  # Half Zoomed Out's 1 is too.
        m.call('Settings_Set', GRABS, 18, 37)  # CPU Percent Min, in word 88.
        m.call('Settings_Set', 11, 12, 1)  # Invincibility Stoplight, word 80.
        m.call('Settings_Set', 14, 27, 3)  # Act OoAttack's palette, byte 8.
        m.call('Settings_Set', 36, 4, 6)  # An extra OSD color.
        m.call('Settings_Set', 37, 2, 17)  # A Fixed Grid cell.
        m.call('Settings_Set', 38, 1, 4)  # The CPU's costume.

    def test_version_26_becomes_29_keeping_every_byte_and_claiming_the_colors_and_the_global_words(self):
        m = self.m
        self.saved_everywhere(m)
        fields = (11, 14, 27, 28, 29, 30, 31, 33, 34, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 48, 49, 50, 51, 53, 54, 56)
        values = {(f, i): m.call('TMExtension_Read', EXT, f, i) for f in fields for i in range(40)
                  if (f, i) not in GLOBAL_TARGET_SIZES}
        current = bytes(m.cpu.mem_read(EXT, REGION_SIZE))
        old = bytearray(current); old[4] = 26
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - COLORS, bytes(range(0x40, 0x40 + COLORS)))  # Whatever slots 20..27 held.
        # As it is, a version 26 record reads every setting as version 29 does,
        # and no name color or global setting, since it doesn't own them.
        self.assertEqual({key: m.call('TMExtension_Read', EXT, *key) for key in values}, values)
        self.assertEqual([m.call('TMExtension_Read', EXT, EVENT_COLOR_SLOT, s) for s in range(COLOR_SLOTS)], [0] * COLOR_SLOTS)
        self.assertEqual(tuple(m.call('TMExtension_Read', EXT, *key) for key in GLOBAL_TARGET_SIZES), TARGETS_SIZE_DEFAULTS)
        m.call('TestClearDirty')
        self.assertEqual(m.call('Settings_Get', 27, 0), values[27, 0])  # Reading migrates it,
        self.assertEqual(m.call('TestDirty'), 1)  # and saves.
        self.assertEqual(bytes(m.cpu.mem_read(EXT, REGION_SIZE)), current)  # Only the version changes,
        self.assertEqual(self.colors(), bytes(COLORS))  # and the colors start Default
        self.assertEqual(self.below(), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))  # and the global words.
        self.assertEqual({key: m.call('TMExtension_Read', EXT, *key) for key in values}, values)
        # A write migrates the same way.
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - COLORS, b'\x5A' * COLORS)
        m.call('TMExtension_Write', EXT, EVENT_COLOR_SLOT, 1, 4)
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors()), (current, bytes((4 << 4,)) + bytes(COLORS - 1)))

    def test_version_27_becomes_29_keeping_every_byte_and_the_colors_and_claiming_the_global_words(self):
        m = self.m
        self.saved_everywhere(m)
        for slot in range(COLOR_SLOTS):
            m.call('Settings_Set', EVENT_COLOR_SLOT, slot, (slot * 5 + 1) % 16)
        fields = (11, 14, 27, 28, 29, 30, 31, 33, 34, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 48, 49, 50, 51, 53, 54, 56)
        values = {(f, i): m.call('TMExtension_Read', EXT, f, i) for f in fields for i in range(40)
                  if (f, i) not in ((11, THREAT_LINES), (11, THREAT_LINES_YOU)) + GLOBAL_TARGET_SIZES}
        current, colors = bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors()
        old = bytearray(current); old[4] = 27
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - BELOW, b'\x5B' * (GLOBALS2 + GLOBALS))  # Whatever slots 18 and 19 held.
        # As it is, a version 27 record reads every setting and color as version
        # 29 does, and no global setting, since it doesn't own them.
        self.assertEqual({key: m.call('TMExtension_Read', EXT, *key) for key in values}, values)
        self.assertEqual(m.call('TMExtension_Read', EXT, 11, THREAT_LINES), 0)
        self.assertEqual(tuple(m.call('TMExtension_Read', EXT, *key) for key in GLOBAL_TARGET_SIZES), TARGETS_SIZE_DEFAULTS)
        m.call('TestClearDirty')
        self.assertEqual(m.call('Settings_Get', 27, 0), values[27, 0])  # Reading migrates it,
        self.assertEqual(m.call('TestDirty'), 1)  # and saves.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors()), (current, colors))  # Only the version,
        self.assertEqual(self.below(), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))  # and the global words start clear.
        self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)
        # A write migrates the same way.
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - BELOW, b'\x5A' * (GLOBALS2 + GLOBALS))
        m.call('TMExtension_Write', EXT, 11, THREAT_LINES, 1)
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors(), self.below()),
                         (current, colors, b'\xA5' * 4 + bytes(GLOBALS2) + b'\x01' + bytes(GLOBALS - 1)))

    def test_version_28_becomes_29_keeping_every_byte_the_colors_and_the_flags_and_claiming_the_second_word(self):
        m = self.m
        self.saved_everywhere(m)
        for slot in range(COLOR_SLOTS):
            m.call('Settings_Set', EVENT_COLOR_SLOT, slot, (slot * 3 + 2) % 16)
        for flag in (THREAT_LINES, ESCAPE_IC_DI, HOP_LINES_YOU):
            m.call('Settings_Set', 11, flag, 1)
        m.call('Settings_Set', ESCAPE_IC, ESCAPE_IC_PRECISION, 2)
        m.call('Settings_Set', LINE_COLOR, LINE_DASH, 4)
        m.call('Settings_Set', TARGETS, TARGETS_SIZE, 2)
        m.call('Settings_Set', EDGEGUARD, EG_CAMERA, 1)  # Half Zoomed Out, its top bit in the flags.
        fields = (11, 14, 27, 28, 29, 30, 31, 33, 34, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 48, 49, 50, 51,
                  53, 54, 56, LINE_COLOR)
        values = {(f, i): m.call('TMExtension_Read', EXT, f, i) for f in fields for i in range(40)}
        self.assertEqual((values[11, THREAT_LINES], values[EDGEGUARD, EG_CAMERA], values[31, PS_CPU_LINES],
                          values[31, PS_CPU_VULN], values[31, PS_BUBBLE]), (1, 1, 0, 0, PS_BUBBLE_DEFAULT))
        current, colors = bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors()
        flags = bytes(m.cpu.mem_read(EXT - COLORS - GLOBALS, GLOBALS))
        old = bytearray(current); old[4] = 28
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - BELOW, b'\x5B' * GLOBALS2)  # Whatever slot 18 held.
        # As it is, a version 28 record reads every setting, color and global flag as
        # version 29 does, and the second word's settings as their defaults, since it
        # doesn't own them.
        self.assertEqual({key: m.call('TMExtension_Read', EXT, *key) for key in values}, values)
        m.call('TestClearDirty')
        self.assertEqual(m.call('Settings_Get', 27, 0), values[27, 0])  # Reading migrates it,
        self.assertEqual(m.call('TestDirty'), 1)  # and saves.
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors()), (current, colors))  # Only the version,
        self.assertEqual(self.below(), b'\xA5' * 4 + bytes(GLOBALS2) + flags)  # and the second word starts clear.
        self.assertEqual({key: m.call('TMExtension_Read', EXT, *key) for key in values}, values)
        # A write migrates the same way.
        m.cpu.mem_write(EXT, bytes(old))
        m.cpu.mem_write(EXT - BELOW, b'\x5A' * GLOBALS2)
        m.call('TMExtension_Write', EXT, 31, PS_CPU_LINES, 7)
        self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors(), self.below()),
                         (current, colors, b'\xA5' * 4 + b'\x07' + bytes(GLOBALS2 - 1) + flags))

    def test_every_older_version_claims_the_colors_and_the_global_words_when_it_migrates(self):
        for version, payload in ((25, 80), (24, 76), (23, 76), (22, 72), (21, 68), (20, 64), (18, 56), (17, 44),
                                 (16, 42), (15, 28), (12, 16), (11, 16), (10, 12), (8, 12), (6, 8), (2, 8), (1, 4)):
            with self.subTest(version=version):
                m = Machine(); m.init()
                m.call('Settings_Set', 27, 0, 8)
                old = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); old[4:6] = bytes((version, payload))
                m.cpu.mem_write(EXT, bytes(old))
                m.cpu.mem_write(EXT - BELOW - 4, b'\xA5' * 4 + b'\x5A' * BELOW)
                self.assertEqual(m.call('TMExtension_Read', EXT, EVENT_COLOR_SLOT, 0), 0)  # Not its yet.
                self.assertEqual(m.call('TMExtension_Read', EXT, 11, THREAT_LINES), 0)
                self.assertEqual(m.call('TMExtension_Read', EXT, 31, PS_CPU_LINES), 0)
                m.call('Settings_Get', 27, 0)  # Reading migrates.
                self.assertEqual(bytes(m.cpu.mem_read(EXT, 8)), HEADER)
                self.assertEqual(self.colors(m), bytes(COLORS))
                self.assertEqual(self.below(m), b'\xA5' * 4 + bytes(GLOBALS2 + GLOBALS))

    def test_a_record_this_build_cant_read_keeps_the_card_s_colors(self):
        for version, payload in ((30, 84), (29, 88), (0x7F, 84)):
            with self.subTest(version=version):
                m = Machine(); m.init(); self.card_ready(m)
                m.call('Settings_Set', 27, 0, 8)
                unknown = bytearray(m.cpu.mem_read(EXT, REGION_SIZE)); unknown[4:6] = bytes((version, payload))
                m.cpu.mem_write(EXT, bytes(unknown))
                m.cpu.mem_write(EXT - BELOW, b'\x5A' * BELOW)
                self.assertEqual(m.call('Settings_Get', EVENT_COLOR_SLOT, 3), 0)  # Default, privately,
                self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 0)  # and Off,
                self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 0)
                m.call('Settings_Set', EVENT_COLOR_SLOT, 3, 7)
                m.call('Settings_Set', 11, THREAT_LINES, 1)
                m.call('Settings_Set', 31, PS_CPU_LINES, 4)
                self.assertEqual(m.call('Settings_Get', EVENT_COLOR_SLOT, 3), 7)  # for this session.
                self.assertEqual(m.call('Settings_Get', 11, THREAT_LINES), 1)
                self.assertEqual(m.call('Settings_Get', 31, PS_CPU_LINES), 4)
                self.assertEqual((bytes(m.cpu.mem_read(EXT, REGION_SIZE)), self.colors(m), self.below(m)[4:]),
                                 (bytes(unknown), b'\x5A' * COLORS, b'\x5A' * (GLOBALS2 + GLOBALS)))

if __name__ == '__main__': unittest.main()
