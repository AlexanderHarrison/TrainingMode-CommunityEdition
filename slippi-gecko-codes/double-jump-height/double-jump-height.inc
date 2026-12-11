    # Body of the Double Jump Height code. Double Jump Height.asm defines
    # height_data (each kind's line over its feet) and original_instruction
    # (the instruction its hook replaces), then includes this file.
    # scripts/double_jump_height.py writes the .asm from the ISO.
    #
    # Match start creates one GObj with HSD_MemAlloc'd userdata (each port's
    # tracking, freed with the match), a proc after the fighters move (Track)
    # and a GX link 5 callback (Draw). For each of your fighters (a human's, or
    # online only the local player's), Draw shows a dotted red line from blast
    # zone to blast zone, at most D_REACH out from the middle: while it's in
    # the air and can jump (Ready), at its height plus its kind's line, and
    # once it has jumped, held at the height it showed the frame before the
    # jump (Track) until it lands, grabs the ledge or dies. Its dots are its
    # next jump's (Dots: groups of D_DOT long dots D_DOT_EVERY apart from
    # every multiple of the pattern's every in x, as src/peak_dashes.h's
    # PeakDots): densely dotted, but for Kirby's and Jigglypuff's later jumps
    # in the air, sparser and in groups of 2 to 5. Their line is for the jump
    # they're on next, so it shows live again after each, and once they've
    # used the last it goes. Depth testing is off (HSD_StateSetZMode keeps
    # HSD's state cache in sync). Visual only: it never writes game state, so
    # it cannot desync. The same rules and drawing as Double Jump Height in
    # src/jump_lines.h (JumpLines_Ready, JumpLines_AirJump, JumpLines_Track,
    # JumpLines_DrawDoubleJump).

    .macro branchl reg, address
    lis \reg, \address @h
    ori \reg, \reg, \address @l
    mtctr \reg
    bctrl
    .endm

    .set GObj_Create, 0x803901F0
    .set GObj_AddUserData, 0x80390B68
    .set GObj_AddProc, 0x8038FD54
    .set GObj_AddGXLink, 0x8039069C
    .set HSD_MemAlloc, 0x8037F1E4
    .set HSD_Free, 0x8037F1B0
    .set Player_GetEntity, 0x80034110  # the slot's active fighter GObj, or 0
    .set PlayerBlock_LoadSlotType, 0x8003241C  # the slot's type: 0 human, 1 CPU
    .set Stage_GetBlastzoneLeft, 0x80224B50
    .set Stage_GetBlastzoneRight, 0x80224B38
    .set HSD_ClearVtxDesc, 0x8036C244
    .set GXSetCurrentMtx, 0x80341510
    .set COBJ_GetCurrent, 0x8036A288
    .set COBJ_GetViewingMtx, 0x803695F0
    .set GXLoadPosMtxImm, 0x80341494
    .set HSD_StateSetLineWidth, 0x80361A74
    .set HSD_SetupRenderMode, 0x8036199C
    .set HSD_StateSetZMode, 0x80361BB8
    .set GXSetVtxAttrFmt, 0x8033C414
    .set GXSetVtxDesc, 0x8033BF00
    .set HSD_StateSetCullMode, 0x80361AD8
    .set GXBegin, 0x8033D0DC

    .set PLAYER_COUNT, 6
    .set TRACK_PRIORITY, 15          # after the fighters move, as Grabs-ercise's TrackLines
    .set GX_LINES, 0xA8
    .set LINE_WIDTH, 12              # 2 pixels, in sixths: PEAK_LINE_WIDTH

    # FighterData
    .set FT_KIND, 0x4
    .set FT_STATE, 0x10
    .set FT_Y, 0xB4                  # phys.pos.Y, TopN
    .set FT_AIR, 0xE0                # phys.air_state
    .set FT_MAX_JUMPS, 0x168         # attr.max_jumps
    .set FT_JUMPS_USED, 0x1968       # jump.jumps_used, a byte
    .set FT_ATK_KIND, 0x2068         # atk_kind, from the state's move ID

    .set ASID_REBIRTHWAIT, 13        # it and every state before it: dead or reviving
    .set ASID_JUMPAERIALF, 27
    .set ASID_JUMPAERIALB, 28
    .set ASID_FALLSPECIAL, 35        # to ASID_FALLSPECIALB: helpless
    .set ASID_FALLSPECIALB, 37
    .set ASID_ESCAPEAIR, 236
    .set ASID_CLIFFCATCH, 252        # to ASID_CLIFFESCAPEQUICK: on the ledge
    .set ASID_CLIFFESCAPEQUICK, 259
    .set ATKKIND_SPECIALS, 19
    .set ATKKIND_SPECIALHI, 20

    .set KIND_KIRBY, 4
    .set KIND_JIGGLYPUFF, 15
    .set KIND_ROY, 26                # the last of the cast
    .set MULTI_JUMPS, 5
    # Side-Bs that leave the fighter helpless in the air: Fox, Captain Falcon,
    # the Ice Climbers, Yoshi, Zelda, Falco and Ganondorf (SideBHelpless).
    .set SIDE_B_HELPLESS, (1 << 1) | (1 << 2) | (1 << 10) | (1 << 11) | (1 << 14) | (1 << 19) | (1 << 22) | (1 << 25)
    # Up-Bs that keep the jump: Yoshi's and Jigglypuff's.
    .set UP_B_KEEPS, (1 << 14) | (1 << 15)

    # Each port's tracking, in the GObj's userdata.
    .set S_READY, 0x0                # the jump could come last frame
    .set S_FROZEN, 0x4               # it came: the line holds at S_HELD
    .set S_HELD, 0x8
    .set S_SIZE, 0xC
    .set TRACKING_SIZE, PLAYER_COUNT * S_SIZE

    # Data table offsets
    .set D_ZERO, 0x00
    .set D_COLOR, 0x04
    .set D_REACH, 0x08               # how far out from the middle the dots go at most (JUMP_LINES_DOTS_REACH)
    .set D_SKIP, 0x0C                # a multiple of every pattern's every to step by to the first dots
    .set D_DOT, 0x10                 # each dot's length (PEAK_DOT)
    .set D_DOT_EVERY, 0x14           # and how far apart a group's start (PEAK_DOT_EVERY)
    .set D_PATTERNS, 0x18            # PeakDots: each jump in the air's dots,
    .set P_EVERY, 0x0                # how far apart its groups start
    .set P_GROUP, 0x4                # and how many dots in each,
    .set P_SIZE, 0x8
    .set D_HEIGHTS, D_PATTERNS + MULTI_JUMPS * P_SIZE  # height_data: Mario to Roy,
    .set D_MULTI, D_HEIGHTS + (KIND_ROY + 1) * 4  # then Kirby's five and Jigglypuff's five.

    # Draw's frame
    .set LINES, 0x10                 # up to PLAYER_COUNT heights,
    .set PATTERNS, 0x28              # and each one's dots (D_PATTERNS and on)
    .set LEFT, 0x40
    .set RIGHT, 0x44

#############################
## Match start: create GObj
#############################
    stwu r1, -0x90(r1)
    stw r0, 0x8(r1)                  # Keep every register for the native code,
    mflr r0                          # r0 (its return address) and LR included.
    stw r0, 0xC(r1)
    mfcr r0
    stw r0, 0x10(r1)
    stmw r3, 0x14(r1)

    li r3, 0
    li r4, 7
    li r5, 0
    branchl r12, GObj_Create
    mr. r31, r3
    beq StartExit
    li r3, TRACKING_SIZE
    branchl r12, HSD_MemAlloc
    mr. r30, r3
    beq StartExit
    li r4, 0                         # Nothing tracked yet.
    li r5, TRACKING_SIZE / 4
    mtctr r5
    addi r5, r30, -4
ClearTracking:
    stwu r4, 4(r5)
    bdnz ClearTracking
    mr r3, r31
    li r4, 4
    lis r5, HSD_Free @h
    ori r5, r5, HSD_Free @l
    mr r6, r30
    branchl r12, GObj_AddUserData
    bl Base
Base:
    mflr r29
    mr r3, r31
    addi r4, r29, Track - Base
    li r5, TRACK_PRIORITY
    branchl r12, GObj_AddProc
    mr r3, r31
    addi r4, r29, Draw - Base
    li r5, 5                         # GX link 5: world overlays
    li r6, 0
    branchl r12, GObj_AddGXLink
    b StartExit

########################################################
## Proc: void Track(GOBJ *). Each frame after the fighters
## move, for each port: while the jump can come, the line
## it would hold; the frame after, if the fighter is in a
## jump in the air, hold it; landing, the ledge or a KO
## lets it go (JumpLines_Track).
########################################################
Track:
    mflr r0
    stw r0, 0x4(r1)
    stwu r1, -0x30(r1)
    stmw r27, 0x1C(r1)
    lwz r28, 0x2C(r3)                # r28 = this port's tracking
    bl DataTable
    mflr r31
    li r30, 0                        # r30 = port
TrackPort:
    mr r3, r30
    branchl r12, Player_GetEntity
    cmpwi r3, 0
    beq TrackGone
    lwz r29, 0x2C(r3)                # r29 = FighterData
    cmpwi r29, 0
    beq TrackGone
    bl Height
    cmpwi r3, 0
    beq TrackGone
    lwz r27, S_READY(r28)            # r27 = ready last frame
    bl Ready
    stw r3, S_READY(r28)
    cmpwi r3, 0
    beq TrackNotReady
    lfs f0, FT_Y(r29)                # Ready: the line, live.
    fadds f0, f0, f1
    stfs f0, S_HELD(r28)
    li r0, 0
    stw r0, S_FROZEN(r28)
    b TrackNext
TrackNotReady:
    cmpwi r27, 0
    beq TrackLetGo
    bl AirJump
    cmpwi r3, 0
    beq TrackLetGo
    li r0, 1                         # It jumped: hold last frame's line.
    stw r0, S_FROZEN(r28)
    b TrackNext
TrackLetGo:
    lwz r0, FT_AIR(r29)
    cmpwi r0, 0
    beq TrackRelease                 # landed
    lwz r0, FT_STATE(r29)
    cmpwi r0, ASID_REBIRTHWAIT
    ble TrackRelease                 # dead
    cmpwi r0, ASID_CLIFFCATCH
    blt TrackNext
    cmpwi r0, ASID_CLIFFESCAPEQUICK
    bgt TrackNext
TrackRelease:                        # on the ledge
    li r0, 0
    stw r0, S_FROZEN(r28)
    b TrackNext
TrackGone:
    li r0, 0
    stw r0, S_READY(r28)
    stw r0, S_FROZEN(r28)
TrackNext:
    addi r28, r28, S_SIZE
    addi r30, r30, 1
    cmpwi r30, PLAYER_COUNT
    blt TrackPort
    lmw r27, 0x1C(r1)
    lwz r0, 0x34(r1)
    addi r1, r1, 0x30
    mtlr r0
    blr

#########################################
## GX callback: void Draw(GOBJ *, int pass)
#########################################
Draw:
    cmpwi r4, 2
    bnelr
    mflr r0
    stw r0, 0x4(r1)
    stwu r1, -0x70(r1)
    stmw r26, 0x58(r1)
    lwz r28, 0x2C(r3)                # r28 = this port's tracking
    bl DataTable
    mflr r31
    li r30, 0                        # r30 = port
    li r26, 0                        # r26 = lines
DrawPort:
    mr r3, r30
    branchl r12, Player_GetEntity
    cmpwi r3, 0
    beq DrawNext
    lwz r29, 0x2C(r3)                # r29 = FighterData
    cmpwi r29, 0
    beq DrawNext
    bl IsPlayer                      # only yours
    cmpwi r3, 0
    beq DrawNext
    bl Height                        # f1, and r6 its dots
    cmpwi r3, 0
    beq DrawNext
    bl Ready
    cmpwi r3, 0
    beq DrawHeld
    lfs f0, FT_Y(r29)                # Live, from where it is now.
    fadds f0, f0, f1
    b DrawLine
DrawHeld:
    lwz r0, S_FROZEN(r28)
    cmpwi r0, 0
    beq DrawNext
    lfs f0, S_HELD(r28)
    li r6, D_PATTERNS                # Held: a double jump's, the first jump's dots.
DrawLine:
    slwi r3, r26, 2
    addi r4, r1, LINES
    stfsx f0, r4, r3
    addi r4, r1, PATTERNS
    stwx r6, r4, r3
    addi r26, r26, 1
DrawNext:
    addi r28, r28, S_SIZE
    addi r30, r30, 1
    cmpwi r30, PLAYER_COUNT
    blt DrawPort
    cmpwi r26, 0
    beq DrawExit

    # The blast zones, no farther out than D_REACH either way.
    branchl r12, Stage_GetBlastzoneLeft
    lfs f0, D_REACH(r31)
    fneg f0, f0
    fcmpo cr0, f1, f0
    bge 0f
    fmr f1, f0
0:  stfs f1, LEFT(r1)
    branchl r12, Stage_GetBlastzoneRight
    lfs f0, D_REACH(r31)
    fcmpo cr0, f1, f0
    ble 0f
    fmr f1, f0
0:  stfs f1, RIGHT(r1)
    slwi r26, r26, 2                 # r26 = past the last line's slot
    li r28, 0                        # r28 = each line's slot,
    li r29, 0                        # r29 = all their vertices.
CountLines:
    lfs f1, LEFT(r1)
    lfs f2, RIGHT(r1)
    addi r4, r1, PATTERNS
    lwzx r7, r4, r28
    li r5, 0
    bl Dots
    add r29, r29, r3
    addi r28, r28, 4
    cmpw r28, r26
    blt CountLines
    cmpwi r29, 0
    beq DrawExit
    mr r4, r29
    li r3, GX_LINES
    li r5, LINE_WIDTH
    bl Begin
    lis r27, 0xCC00
    ori r27, r27, 0x8000             # GX FIFO
    li r28, 0
DrawLines:
    addi r4, r1, LINES
    lfsx f3, r4, r28
    addi r4, r1, PATTERNS
    lwzx r7, r4, r28
    lwz r4, D_COLOR(r31)
    lfs f1, LEFT(r1)
    lfs f2, RIGHT(r1)
    li r5, 1
    bl Dots
    addi r28, r28, 4
    cmpw r28, r26
    blt DrawLines

DrawExit:
    lmw r26, 0x58(r1)
    lwz r0, 0x74(r1)
    addi r1, r1, 0x70
    mtlr r0
    blr

########################################################
## Dots(f1 left, f2 right, f3 y, r4 color, r5 draw, r7
## pattern): src/peak_dashes.h's PeakDashes with one of
## PeakDots, at D_PATTERNS and on. The dots of the line
## from left to right at y: from every multiple of the
## pattern's every, its group of dots, each D_DOT long
## and D_DOT_EVERY after the last, cut to the line, to
## the GX FIFO (r27) unless r5 is 0. Left is no farther
## out than D_REACH. Returns r3, how many vertices. A
## leaf: it uses only r3, r6 to r8, f0 and f4 to f9.
########################################################
Dots:
    li r3, 0
    li r6, 0                         # z: 0.0's bits
    add r7, r7, r31                  # r7 = the pattern
    lfs f4, D_REACH(r31)             # f4 = each group's start: from -D_REACH,
    fneg f4, f4
    lfs f6, D_SKIP(r31)              # by D_SKIP up to the last start that many
SkipDots:                            # before left,
    fadds f0, f4, f6
    fcmpo cr0, f0, f1
    bgt FirstDot
    fmr f4, f0
    b SkipDots
FirstDot:
    lfs f5, D_DOT(r31)               # then by the pattern's every.
    lfs f6, P_EVERY(r7)
    lfs f9, D_DOT_EVERY(r31)
NextGroup:
    fcmpo cr0, f4, f2
    bge DotsDone                     # Past the line's right end.
    lwz r8, P_GROUP(r7)              # r8 = the group's dots to go,
    fmr f8, f4                       # f8 = the next one's start.
NextDot:
    fmr f7, f8                       # f7 = its start, no further left than the line's
    fcmpo cr0, f8, f1
    bge DotFrom
    fmr f7, f1
DotFrom:
    fadds f0, f8, f5                 # f0 = its end, no further right than the line's
    fcmpo cr0, f0, f2
    ble DotTo
    fmr f0, f2
DotTo:
    fcmpo cr0, f7, f0
    bge SkipDot                      # None of it is on the line.
    addi r3, r3, 2
    cmpwi r5, 0
    beq SkipDot
    stfs f7, 0(r27)
    stfs f3, 0(r27)
    stw r6, 0(r27)
    stw r4, 0(r27)
    stfs f0, 0(r27)
    stfs f3, 0(r27)
    stw r6, 0(r27)
    stw r4, 0(r27)
SkipDot:
    fadds f8, f8, f9
    subic. r8, r8, 1
    bgt NextDot
    fadds f4, f4, f6
    b NextGroup
DotsDone:
    blr

########################################################
## Height(r29 FighterData, r31 data): r3 = 0 if it isn't
## one of the cast, or 1 and f1 = its next jump in the
## air's line over its feet, and r6 = that jump's dots:
## Kirby's and Jigglypuff's for the jump they're on
## (their first in the air comes with one jump used),
## everyone else's the first jump's (JumpLines_NextJump).
## Leaf: r3-r6, f1.
########################################################
Height:
    li r6, D_PATTERNS
    lwz r4, FT_KIND(r29)
    cmplwi r4, KIND_ROY
    bgt NotCast
    cmpwi r4, KIND_KIRBY
    beq MultiHeight
    cmpwi r4, KIND_JIGGLYPUFF
    beq MultiHeight
    slwi r4, r4, 2
    addi r4, r4, D_HEIGHTS
    lfsx f1, r31, r4
    li r3, 1
    blr
MultiHeight:
    lbz r5, FT_JUMPS_USED(r29)
    subic. r5, r5, 1
    bge 0f
    li r5, 0
0:  cmpwi r5, MULTI_JUMPS - 1
    ble 1f
    li r5, MULTI_JUMPS - 1
1:  slwi r6, r5, 3                   # P_SIZE apart
    addi r6, r6, D_PATTERNS
    li r3, D_MULTI
    cmpwi r4, KIND_KIRBY
    beq 2f
    li r3, D_MULTI + MULTI_JUMPS * 4
2:  slwi r5, r5, 2
    add r5, r5, r3
    lfsx f1, r31, r5
    li r3, 1
    blr
NotCast:
    li r3, 0
    blr

########################################################
## Ready(r29 FighterData): r3 = 1 when it's in the air
## with a jump left and can use it: not helpless, air
## dodging, on the ledge, dead or reviving, or in an up-B
## or a side-B that ends helpless (JumpLines_Ready). Only
## for the cast (after Height). Leaf: r3-r5, not floats.
########################################################
Ready:
    lwz r3, FT_AIR(r29)
    cmpwi r3, 0
    beq NotReady
    lbz r3, FT_JUMPS_USED(r29)
    lwz r4, FT_MAX_JUMPS(r29)
    cmpw r3, r4
    bge NotReady
    lwz r3, FT_STATE(r29)
    cmpwi r3, ASID_REBIRTHWAIT
    ble NotReady
    cmpwi r3, ASID_FALLSPECIAL
    blt 0f
    cmpwi r3, ASID_FALLSPECIALB
    ble NotReady
0:  cmpwi r3, ASID_ESCAPEAIR
    beq NotReady
    cmpwi r3, ASID_CLIFFCATCH
    blt 1f
    cmpwi r3, ASID_CLIFFESCAPEQUICK
    ble NotReady
1:  lwz r3, FT_ATK_KIND(r29)
    lwz r4, FT_KIND(r29)
    cmpwi r3, ATKKIND_SPECIALHI
    bne 2f
    lis r5, UP_B_KEEPS @h            # Up-B: only Yoshi's and Jigglypuff's keep it.
    ori r5, r5, UP_B_KEEPS @l
    srw r5, r5, r4
    andi. r3, r5, 1
    blr
2:  cmpwi r3, ATKKIND_SPECIALS
    li r3, 1
    bnelr
    lis r5, SIDE_B_HELPLESS @h       # Side-B: unless it ends helpless.
    ori r5, r5, SIDE_B_HELPLESS @l
    srw r5, r5, r4
    andi. r5, r5, 1
    xori r3, r5, 1
    blr
NotReady:
    li r3, 0
    blr

########################################################
## AirJump(r29 FighterData): r3 = 1 in a double jump's
## first state, JumpAerialF or B (JumpLines_AirJump).
## Kirby's and Jigglypuff's jumps in the air are their
## own states, so theirs never holds: it's for their next
## jump, and goes once they've used the last. Leaf: r3.
########################################################
AirJump:
    lwz r3, FT_STATE(r29)
    cmpwi r3, ASID_JUMPAERIALF
    beq 0f
    cmpwi r3, ASID_JUMPAERIALB
    beq 0f
    li r3, 0
    blr
0:  li r3, 1
    blr

########################################################
## IsPlayer(r30 port): r3 = 1 when the port is yours: in a Slippi online
## match, the local player's (Slippi's online data buffer holds its
## port), and otherwise a human's, not a CPU's. Calls the game offline,
## so it leaves the volatile registers as the game does. The same as the
## Up-B Overlay All-in-One codes' (up-b-overlay.inc).
########################################################
    .set SCENE_ONLINE_IN_GAME, 0x0208  # Slippi's online match: major 8, minor 2
    .set OFST_R13_ODB_ADDR, -0x49E4  # Slippi's online data buffer, its first byte the local port
IsPlayer:
    lis r3, 0x8048
    lwz r3, -0x62D0(r3)              # the scene controller, 0x80479D30: major, pending, previous, minor
    rlwinm r3, r3, 8, 16, 31         # minor << 8 | major
    cmpwi r3, SCENE_ONLINE_IN_GAME
    bne IsPlayerOffline
    lwz r3, OFST_R13_ODB_ADDR(r13)
    cmpwi r3, 0
    beq IsPlayerOffline
    lbz r3, 0x0(r3)                  # the local player's port
    xor r3, r3, r30
    cntlzw r3, r3
    srwi r3, r3, 5                   # 1 when it's this one
    blr
IsPlayerOffline:
    mflr r0
    stw r0, 0x4(r1)
    stwu r1, -0x10(r1)
    mr r3, r30
    branchl r12, PlayerBlock_LoadSlotType
    cntlzw r3, r3
    srwi r3, r3, 5                   # 1 for a human (0)
    lwz r0, 0x14(r1)
    addi r1, r1, 0x10
    mtlr r0
    blr

########################################################
## Begin(r3 shape, r4 count, r5 line width): GFX_Start
## with depth testing off.
########################################################
Begin:
    mflr r0
    stw r0, 0x4(r1)
    stwu r1, -0x60(r1)
    stmw r29, 0x54(r1)
    mr r31, r3
    mr r30, r4
    mr r29, r5
    branchl r12, HSD_ClearVtxDesc
    li r3, 0
    branchl r12, GXSetCurrentMtx
    branchl r12, COBJ_GetCurrent
    addi r4, r1, 0x20
    branchl r12, COBJ_GetViewingMtx
    addi r3, r1, 0x20
    li r4, 0
    branchl r12, GXLoadPosMtxImm
    mr r3, r29
    li r4, 5
    branchl r12, HSD_StateSetLineWidth
    lis r3, 0x6800
    ori r3, r3, 0x0002
    branchl r12, HSD_SetupRenderMode
    li r3, 0                         # compare off
    li r4, 7                         # GX_ALWAYS
    li r5, 0                         # no depth update
    branchl r12, HSD_StateSetZMode
    li r3, 0
    li r4, 9                         # GX_VA_POS
    li r5, 1                         # GX_POS_XYZ
    li r6, 4                         # GX_F32
    li r7, 0
    branchl r12, GXSetVtxAttrFmt
    li r3, 0
    li r4, 11                        # GX_VA_CLR0
    li r5, 1                         # GX_CLR_RGBA
    li r6, 5                         # GX_RGBA8
    li r7, 0
    branchl r12, GXSetVtxAttrFmt
    li r3, 9
    li r4, 1                         # GX_DIRECT
    branchl r12, GXSetVtxDesc
    li r3, 11
    li r4, 1
    branchl r12, GXSetVtxDesc
    li r3, 0
    branchl r12, HSD_StateSetCullMode
    mr r3, r31
    li r4, 0                         # GX_VTXFMT0
    mr r5, r30
    branchl r12, GXBegin
    lmw r29, 0x54(r1)
    lwz r0, 0x64(r1)
    addi r1, r1, 0x60
    mtlr r0
    blr

DataTable:
    blrl
    .float 0.0
    .long 0xE63F3FE6                 # red: Training Mode's FF4646 at alpha 230, premultiplied (TM_LINE_DOUBLE_JUMP_DEFAULT)
    .float 1200.0                    # D_REACH: JUMP_LINES_DOTS_REACH in src/jump_lines.h
    .float 60.0                      # D_SKIP
    .float 0.5                       # PEAK_DOT in src/peak_dashes.h
    .float 1.5                       # PEAK_DOT_EVERY
    .float 1.5                       # D_PATTERNS: PeakDots, each jump in the air's every
    .long 1                          # and dots in a group
    .float 6.0
    .long 2
    .float 10.0
    .long 3
    .float 15.0
    .long 4
    .float 20.0
    .long 5
    height_data

StartExit:
    lmw r3, 0x14(r1)
    lwz r0, 0x10(r1)
    mtcr r0
    lwz r0, 0xC(r1)
    mtlr r0
    lwz r0, 0x8(r1)
    addi r1, r1, 0x90
    original_instruction
