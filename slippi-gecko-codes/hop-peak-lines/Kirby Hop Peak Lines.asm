    # To be inserted at 801a1144
    # Kirby Hop Peak Lines for vanilla NTSC 1.02 Melee / Slippi. While
    # Kirby is in the match on a legal stage, draws a sky blue line in
    # short dashes at the top of Kirby at a short hop's peak, and a gray
    # one in long dashes at a full hop's, over the main floor and each
    # platform, then five light red dotted ones at the top of Kirby at
    # the peak of each jump in the air, the first from a full hop's apex
    # off the highest floor and each next from the last one's, sparser
    # each time. Written by scripts/hop_peak_lines.py from the ISO; the
    # drawing is shared in hop-peak-lines.inc.

    .set FIGHTER_KIND, 4
    .set HIGHESTS, 5

    .macro character_data
    .float 25.359091                # short hop: the top of the character at its peak
    .float 38.859091                # full hop
    .float 62.526153                # jump 1 in the air: from the full hop's apex
    .float 85.997550                # jump 2: from jump 1's apex
    .float 103.319037               # jump 3: from jump 2's apex
    .float 117.230265               # jump 4: from jump 3's apex
    .float 127.097839               # jump 5: from jump 4's apex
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
    lis r3, -32696
    .endm

    .include "hop-peak-lines.inc"
