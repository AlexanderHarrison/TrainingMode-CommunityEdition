    # To be inserted at 80171ad8
    # Double Jump Height for vanilla NTSC 1.02 Melee / Slippi, for the whole cast.
    # While your fighter can jump in the air, a dotted red line from blast
    # zone to blast zone where its next jump in the air peaks from where it
    # is now; once it jumps, that line holds there in dark red until it
    # lands, grabs the ledge or dies. Kirby's and Jigglypuff's next jump's
    # line stays live beside the last one they used, sparser each jump.
    # Written by scripts/double_jump_height.py from the ISO; the code is
    # double-jump-height.inc.

    # The line over the feet, by internal kind: the top of the character at its
    # double jump's peak, or for Fox and Falco a laser shot there and for Samus a
    # super missile; then Kirby's and Jigglypuff's for each of their five jumps in
    # the air.
    .macro height_data
    .float 38.920337                # Mario
    .float 49.751145                # Fox: rise 40.2040, laser 9.5471 over TopN
    .float 42.408294                # Captain Falcon
    .float 48.742302                # Donkey Kong
    .float 36.526152                # Kirby: its first jump in the air
    .float 49.557779                # Bowser
    .float 37.746979                # Link
    .float 50.824869                # Sheik
    .float 58.295263                # Ness
    .float 45.041935                # Peach
    .float 43.127005                # Popo
    .float 43.127005                # Nana: Popo's
    .float 41.365643                # Pikachu
    .float 36.042599                # Samus: rise 26.1240, missile 9.9186 over TopN
    .float 73.257109                # Yoshi
    .float 35.232992                # Jigglypuff: its first jump in the air
    .float 75.078069                # Mewtwo
    .float 47.199832                # Luigi
    .float 41.669896                # Marth
    .float 34.010997                # Zelda
    .float 36.382789                # Young Link
    .float 38.920368                # Dr. Mario
    .float 51.098107                # Falco: rise 41.7780, laser 9.3201 over TopN
    .float 43.263889                # Pichu
    .float 37.011486                # Mr. Game & Watch
    .float 37.393875                # Ganondorf
    .float 34.689393                # Roy
    .float 36.526152, 35.997548, 29.319036, 25.380262, 20.807837  # Kirby
    .float 35.232992, 33.093483, 29.648508, 26.617796, 23.793097  # Jigglypuff
    .endm

    .macro original_instruction
    lis r3, 0x8047
    .endm

    .include "double-jump-height.inc"
