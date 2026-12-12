    # To be inserted at 801a12b8
    # Mr. Game & Watch Hop Peak Lines for vanilla NTSC 1.02 Melee /
    # Slippi. While Mr. Game & Watch is in the match on a legal stage,
    # draws a sky blue line in short dashes at the top of Mr. Game &
    # Watch at a short hop's peak, and a gray one in long dashes at a
    # full hop's, over the main floor and each platform, then a light
    # red dotted one at the top of Mr. Game & Watch at the highest
    # double jump's peak, from a full hop's apex off the highest floor.
    # Written by scripts/hop_peak_lines.py from the ISO; the drawing is
    # shared in hop-peak-lines.inc.

    .set FIGHTER_KIND, 24
    .set HIGHESTS, 1

    .macro character_data
    .float 21.079012                # short hop: the top of the character at its peak
    .float 39.079011                # full hop
    .float 66.011486                # highest double jump: from the full hop's apex
    .endm

    # External stage ID, platform lines (NO_LINE: none), main floor y at x = 0.
    .macro stage_data
    stage 2, 0x00, 0x01, 0x02, 0.002775             # Fountain of Dreams
    stage 3, 0x23, 0x24, 0xFF, 0.000000             # Pokemon Stadium
    stage 8, 0x01, 0x04, 0x05, 0.000000             # Yoshi's Story
    stage 28, 0x00, 0x01, 0x02, 0.008800            # Dream Land
    stage 31, 0x02, 0x03, 0x04, 0.000000            # Battlefield
    stage 32, 0xFF, 0xFF, 0xFF, 0.000000            # Final Destination
    .endm

    .macro original_instruction
    addi r1, r1, 32
    .endm

    .include "hop-peak-lines.inc"
