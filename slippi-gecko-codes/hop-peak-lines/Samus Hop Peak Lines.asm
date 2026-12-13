    # To be inserted at 801a1164
    # Samus Hop Peak Lines for vanilla NTSC 1.02 Melee / Slippi. While
    # Samus is in the match on a legal stage, draws a sky blue line in
    # short dashes where the highest super missile of Samus's short hop
    # flies, from its apex, and a gray one in long dashes for a full
    # hop, over the main floor and each platform, then a light red
    # dotted one where the highest double jump's super missile flies,
    # from a full hop's apex off the highest floor. Written by
    # scripts/hop_peak_lines.py from the ISO; the drawing is shared in
    # hop-peak-lines.inc.

    .set FIGHTER_KIND, 13
    .set HIGHESTS, 1

    .macro character_data
    .float 32.668604                # short hop: a super missile from its 22.7500 apex, 9.9186 over TopN
    .float 44.382600                # full hop: from its 34.4640 apex
    .float 70.506596                # highest double jump: from the full hop's apex, rises 26.1240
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
    addi r3, r13, -29816
    .endm

    .include "hop-peak-lines.inc"
