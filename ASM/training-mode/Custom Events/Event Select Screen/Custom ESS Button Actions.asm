    # To be inserted at 8024d92c
    .include "../../../Globals.s"

    backup

    # Remember the highlighted event, including the scroll offset. The shared
    # setter only dirties the card when the value changes.
    lwz r3, -0x4A40(r13)
    lwz r3, 0x2C(r3)
    lbz r4, 0(r3)
    lwz r3, 4(r3)
    add r3, r3, r4
    SettingsWrite SettingsField_EventSelection, 3

    # Match scenes can unload card resources. Requeue settings only after the
    # native ESS card archive/work state is initialized; its autosave polls next.
    SettingsBackup
    rtocbl r12, TM_SettingsCommitPending
    SettingsRestore

    # This checks and stores if triggers were pressed this frame in r27 (L), r28 (R)
    # We need to only process trigger events on press, not hold.
    # But a lot of people DONT have hard press on triggers, only analog press. And they complained a lot.
    # So we need to check analog input as well as hard input and combine the two.
    # And because analog triggers don't register the down field in HSD_Pad, we need to do the tracking ourselves.
    # And we need to process EVERY pad! Because the combined pad used for menus (0x80479C30) doesn't store analog triggers!
    # What a pain!

    li r27, 0 # triggerl was just pressed
    li r28, 0 # triggerr was just pressed

    # put maximum analog values in r27, r28
    li r25, 0
    load r26, 0x804c1fac # master pad array
    CheckAnalogTriggerLoop:
        lbz r3, 0x1C(r26)
        cmpw r3, r27
        blt EndNewMaxLTrigger
            mr r27, r3
    EndNewMaxLTrigger:
    
        lbz r3, 0x1D(r26)
        cmpw r3, r28
        blt EndNewMaxRTrigger
            mr r28, r3
    EndNewMaxRTrigger:
    
        addi r25, r25, 1
        addi r26, r26, 0x44
        cmpwi r25, 4
        bne CheckAnalogTriggerLoop
    
    bl EndStoreTriggers
    .byte 0 # prev analog L
    .byte 0 # prev analog R
    .align 2
EndStoreTriggers:
    mflr r3
    
    # r27 = new_l >= thresh && old_l < thresh
    lbz r4, 0x0(r3)
    stb r27, 0x0(r3)
    mr r5, r27
    li r27, 0
    cmpwi r4, AnalogTriggerThreshold
    bge EndTriggerL
    cmpwi r5, AnalogTriggerThreshold
    blt EndTriggerL
    li r27, 1
EndTriggerL:

    # r28 = new_r >= thresh && old_r < thresh
    lbz r4, 0x1(r3)
    stb r28, 0x1(r3)
    mr r5, r28
    li r28, 0
    cmpwi r4, AnalogTriggerThreshold
    bge EndTriggerR
    cmpwi r5, AnalogTriggerThreshold
    blt EndTriggerR
    li r28, 1
EndTriggerR:

    load r3, 0x80479cf0 # combined pad
    lwz r4, 0xC(r3) # down
    
    andi. r0, r4, 0x40
    beq EndTriggerLHard
    li r27, 1
EndTriggerLHard:
    
    andi. r0, r4, 0x20
    beq EndTriggerRHard
    li r28, 1
EndTriggerRHard:

    bl StoreHelpGObjPtr
    .long 0
    .long 0
    .long 0
StoreHelpGObjPtr:
    mflr r29
    lwz r4, 0x0(r29)
    cmpwi r4, 0
    beq NotInHelp

    lbz r4, 0x8(r29)
    cmpwi r4, 0
    beq CheckCloseHelp
    subi r4, r4, 1
    stb r4, 0x8(r29)
    lwz r4, 0xC(r3)
    andi. r4, r4, 0x20
    beq CheckCloseHelp
    li r28, 0

CheckCloseHelp:
    lwz r4, 0x8(r3) # down
    or r4, r4, r27
    or r4, r4, r28
    cmpwi r4, 0
    bne CloseHelp
    lwz r4, 0x18(r3) # stick/cstick x/y
    cmpwi r4, 0
    bne CloseHelp
    b exit
    
NotInHelp:
    cmpwi r27, 0
    bne OpenFDD

    cmpwi r28, 0
    bne OpenHelp

CheckToSwitchPage:
    # Holding Z, left and right on the D-pad or stick pick the highlighted
    # event's name color instead of turning the page, and the description box
    # names the color (Display Custom Event Descriptions.asm). The combined
    # pad's low words are its raw buttons (held at 0x4, so Z), and the high
    # word of the menu's repeat (0x20) has the menu's own left and right, the
    # D-pad's or the stick's, as Inputs_GetPlayerRapidInputs returns them for
    # the page switch. Holding either keeps stepping.
    load r3, 0x80479cf0         # combined pad
    lwz r23, 0x4(r3)            # held
    rlwinm r23, r23, 28, 31, 31 # Z
    # r22 is 1 when Z changed since this last looked, which redraws the
    # description. Help and the L/R menus skip this, so a change made while
    # they're open shows once they close.
    bl ColorHint_Z
    .long 0                     # Z, the last time this looked
ColorHint_Z:
    mflr r4
    lwz r22, 0(r4)
    stw r23, 0(r4)
    xor r22, r22, r23
    cmpwi r23, 0
    beq CheckToSwitchPage_Turn
    lwz r4, 0x20(r3)            # repeated menu directions
    li r25, -1
    andi. r0, r4, 0x40          # left
    bne RecolorEvent
    li r25, 1
    andi. r0, r4, 0x80          # right
    bne RecolorEvent
    b RedrawColorHint

CheckToSwitchPage_Turn:
    li r3, 4
    branchl r12, Inputs_GetPlayerRapidInputs
    # The menu's left and right (r3, the repeat's high word) are the D-pad's or
    # the stick's. The C-stick's are in the low word (r4), the raw buttons:
    # PAD_SUBSTICK_LEFT is 0x400000, _RIGHT 0x800000, _UP 0x100000 and _DOWN
    # 0x200000, so they repeat while held like the stick.
    # Check For Left
    li r5, -1
    rlwinm. r0, r3, 0, 25, 25
    bne SwitchPage
    andis. r0, r4, 0x0040
    bne SwitchPage
    # Check For Right
    li r5, 1
    rlwinm. r0, r3, 0, 24, 24
    bne SwitchPage
    andis. r0, r4, 0x0080
    bne SwitchPage
    # C-stick up and down turn a screen of the list (PageEvents).
    li r25, -9
    andis. r0, r4, 0x0010
    bne PageEvents
    li r25, 9
    andis. r0, r4, 0x0020
    bne PageEvents

RedrawColorHint:
    # Z went down or up: the box changes between the highlighted event's
    # description and its name color. A page switch or a recolor redraws it
    # on its own.
    cmpwi r22, 0
    beq exit
    lwz r3, -0x4A40(r13)
    lwz r4, 0x2C(r3)
    lbz r5, 0(r4)               # row
    lwz r4, 4(r4)               # scroll
    add r4, r4, r5
    branchl r12, 0x8024d7e0
    b exit

OpenFDD:
    # PLAY SFX
    li r3, 1
    branchl r4, SFX_MenuCommonSound

    # SET FLAG IN RULES STRUCT
    li r0, 3                    # 3 = frame data from event toggle
    load r3, 0x804a04f0
    stb r0, 0x0011(r3)

    # SET SOMETHING
    li r0, 5
    sth r0, -0x4AD8(r13)

    # BACKUP CURRENT EVENT ID
    lwz r3, -0x4A40(r13)
    lwz r5, 0x002C(r3)
    lbz r3, 0x0(r5)
    lwz r4, 0x4(r5)
    add r3, r3, r4
    lwz r4, MemcardData(r13)
    stb r3, 0x0535(r4)

    # LOAD RSS
    branchl r3, 0x80237410

    # REMOVE EVENT THINK FUNCTION
    lwz r3, -0x3E84(r13)
    branchl r12, GObj_Destroy

    b exit
    
CloseHelp:
    lwz r3, 0x0(r29)
    branchl r12, GObj_Destroy
    lwz r3, 0x4(r29)
    branchl r12, Text_RemoveText
    li r3, 0
    stw r3, 0x0(r29)
    stw r3, 0x4(r29)
    b exit
    
OpenHelp:
    lwz r4, 0xC(r3)
    andi. r4, r4, 0x20
    bne OpenHelp_Create
    li r4, 15
    stb r4, 0x8(r29)
OpenHelp_Create:
    li r3, 0
    li r4, 0
    li r5, 0
    branchl r12, GObj_Create
    stw r3, 0x0(r29)
    bl HelpGX_Ptr
    mflr r4
    li r5, 17
    li r6, 0
    branchl r12, GObj_AddGXLink

    li r3, 0
    li r4, 1
    branchl r12, Text_CreateTextStruct
    mr r23, r3
    stw r3, 0x4(r29)

    # use kerning
    li r4, 0x1
    stb r4, 0x49(r23)

    # black text
    lis r4, 0x1010
    ori r4, r4, 0x10FF
    stw r4, 0x30(r23)

    # white bg
    lis r4, 0xE0E0
    ori r4, r4, 0xE0FF
    stw r4, 0x2C(r23)

    bl EndHelpInfo
    .float 90 # text x pos
    .float 350 # text y pos
    .float 0.0306 # canvas x scale
    .float 0.0306 # canvas y scale
    .float -9.69 # canvas x pos
    .float -7 # canvas y pos
    .float 2 # text scale
    .float 1 # subtext scale
    .float 115 # subtext x pos
    .float 430 # subtext y pos
EndHelpInfo:
    mflr r24

    # scale canvas
    lfs f1, 0x8(r24)
    lfs f2, 0xC(r24)
    stfs f1, 0x24(r23)
    stfs f2, 0x28(r23)

    # move canvas
    lfs f1, 0x10(r24)
    lfs f2, 0x14(r24)
    stfs f1, 0x0(r23)
    stfs f2, 0x4(r23)

    bl EndHelpText
    .string "TM-CE Tips"
    .align 2
EndHelpText:
    mflr r4

    # init text
    lfs f1, 0x0(r24) # x offset
    lfs f2, 0x4(r24) # y offset
    branchl r12, Text_InitializeSubtext

    mr r4, r3
    mr r3, r23
    lfs f1, 0x18(r24) # x scale
    lfs f2, 0x18(r24) # y scale
    branchl r12, Text_UpdateSubtextSize

bl EndHelpSubText
    .string "Tutorial Video Series"
    .align 2
EndHelpSubText:
    mflr r4

    # init subtext
    mr r3, r23
    lfs f1, 0x20(r24) # x offset
    lfs f2, 0x24(r24) # y offset
    branchl r12, Text_InitializeSubtext

    mr r4, r3
    mr r3, r23
    lfs f1, 0x1C(r24) # x scale
    lfs f2, 0x1C(r24) # y scale
    branchl r12, Text_UpdateSubtextSize

    b exit

SwitchPage:
    # r5 is -1 for left, 1 for right. Pages wrap: left of Minigames is the
    # last page, All Events (Alphabetized), so it plays as the first.
    mr r25, r5
    rtocbl r12, TM_GetPageNum
    mr r26, r3                  # last page
    SettingsRead SettingsField_Page, 3
    add r3, r3, r25
    cmpw r3, r26
    ble SwitchPage_CheckLow
    li r3, 0
SwitchPage_CheckLow:
    cmpwi r3, 0
    bge SwitchPage_ChangePage
    mr r3, r26

SwitchPage_ChangePage:
    # The setter keeps each list's cursor: All Events' own, and that of the
    # categorized page it was entered from. Any other page starts at the top.
    SettingsWrite SettingsField_Page, 3
    # Get Page Name string
    SettingsRead SettingsField_Page, 3
    rtocbl r12, TM_GetPageName
    # Update Page Name
    mr r5, r3
    lwz r3, -0x4EB4(r13)
    li r4, 0
    branchl r12, Text_UpdateSubtextContents

    # Put the cursor on the page's saved event, as the screen does when it
    # opens (Remember Selected Event): in the top row unless that would scroll
    # past the last event, and no scroll for nine events or fewer.
    SettingsRead SettingsField_Page, 3
    rtocbl r12, TM_GetPageEventNum
    mr r24, r3                  # last event
    SettingsRead SettingsField_EventSelection, 3
    cmpw r3, r24
    ble SwitchPage_Place
    li r3, 0
    SettingsWrite SettingsField_EventSelection, 3
SwitchPage_Place:
    subi r4, r24, 8             # the last scroll
    li r25, 0                   # scroll
    cmpwi r4, 0
    ble SwitchPage_SetCursor
    mr r25, r3
    cmpw r3, r4
    blt SwitchPage_SetCursor
    mr r25, r4
SwitchPage_SetCursor:
    sub r26, r3, r25            # row
    lwz r5, -0x4A40(r13)
    lwz r5, 0x002C(r5)
    stw r25, 0x0004(r5)         # Scroll
    stb r26, 0(r5)              # Row

# Redraw Event Text
SwitchPage_DrawEventTextInit:
    li r29, 0                   # row

SwitchPage_DrawEventTextLoop:
    mr r3, r29
    add r4, r29, r25            # its event
    branchl r12, 0x8024d15c
    addi r29, r29, 1
    cmpwi r29, 9
    blt SwitchPage_DrawEventTextLoop

    # Redraw Event Description
    lwz r3, -0x4A40(r13)
    add r4, r25, r26
    branchl r12, 0x8024d7e0

    # Update High Score, the selected event's, as the native redraws pass
    lwz r3, -0x4A40(r13)
    add r4, r25, r26
    branchl r12, 0x8024d5b0

    # Update cursor position
    # Get Texture Data
    lwz r3, -0x4A40(r13)
    lwz r3, 0x0028(r3)
    addi r4, sp, 0x40
    li r5, 11
    li r6, -1
    crclr 6
    branchl r12, 0x80011e24
    # Its Y offset is the row times -1.32, as the X and Y jumps set it.
    lis r0, 0x4330
    stw r0, 0xA8(sp)
    stw r26, 0xAC(sp)
    lfd f1, 0xA8(sp)
    lfd f2, -0x3888(rtoc)
    fsubs f1, f1, f2
    bl SwitchPage_RowHeight
    .float -1.32
SwitchPage_RowHeight:
    mflr r3
    lfs f2, 0(r3)
    fmuls f1, f1, f2
    lwz r3, 0x40(sp)
    stfs f1, 0x3C(r3)
    # DirtySub
    branchl r12, HSD_JObjSetMtxDirtySub

    # Play SFX
    li r3, 2
    branchl r12, SFX_MenuCommonSound

    b exit

PageEvents:
    # r25 is -9 for up, 9 for down: the nine rows the screen shows. The list
    # scrolls a whole screen and the cursor keeps its row, so the next nine
    # events come into view, unless that would scroll past either end of the
    # list: then it stops at the first or last screen, and the cursor moves
    # nine events or to the first or last event, whichever is nearer.
    lwz r24, -0x4A40(r13)
    lwz r24, 0x2C(r24)
    lbz r26, 0(r24)             # row
    lwz r27, 4(r24)             # scroll
    SettingsRead SettingsField_Page, 3
    rtocbl r12, TM_GetPageEventNum
    mr r23, r3                  # last event
    add r22, r27, r26           # the highlighted event
    add r3, r22, r25
    cmpwi r3, 0
    bge PageEvents_CheckLast
    li r3, 0
PageEvents_CheckLast:
    cmpw r3, r23
    ble PageEvents_Moved
    mr r3, r23
PageEvents_Moved:
    # Already on the first or last event: let the native screen have the frame.
    cmpw r3, r22
    beq exit
    mr r22, r3                  # the event to highlight
    add r4, r27, r25            # scroll
    subi r5, r23, 8             # the last scroll, below 0 for nine events or fewer
    cmpw r4, r5
    ble PageEvents_CheckTop
    mr r4, r5
PageEvents_CheckTop:
    cmpwi r4, 0
    bge PageEvents_Place
    li r4, 0
PageEvents_Place:
    sub r5, r22, r4             # row
    stw r4, 4(r24)
    stb r5, 0(r24)
    li r3, 2
    branchl r12, SFX_MenuCommonSound
    # Draw it as the X jump does after it moves the cursor (Jump Down.asm):
    # the native redraw of the rows, description, high score and character,
    # with the cursor's height from Jump Down - Update Cursor.asm. It expects
    # r28 to point at the row and scroll.
    restore
    lwz r28, -0x4A40(r13)
    lwz r28, 0x2C(r28)
    branch r12, 0x8024d9dc

RecolorEvent:
    # r25 is -1 for left, 1 for right. The 16 choices, Default then the OSD
    # palette's White to Lavender, wrap both ways. The color is saved by the
    # event's color slot, so it's the same on its own page and All Events.
    lwz r3, -0x4A40(r13)
    lwz r3, 0x2C(r3)
    lbz r26, 0(r3)              # row
    lwz r24, 4(r3)              # scroll
    add r24, r24, r26           # the event on the page shown
    SettingsReadIndexed SettingsField_EventColor, 24, 3
    add r3, r3, r25
    andi. r3, r3, 15
    SettingsToggle 24, 3, SettingsField_EventColor
    # Redraw the row, which takes the new color, and the description box,
    # which names it.
    mr r3, r26
    mr r4, r24
    branchl r12, 0x8024d15c
    lwz r3, -0x4A40(r13)
    mr r4, r24
    branchl r12, 0x8024d7e0
    li r3, 2
    branchl r12, SFX_MenuCommonSound
    b exit

#######################################

HelpGX_Ptr:
    blrl
    
HelpGX:
    backup
    
    bl QRData
    # 37 squares on each side
    .long 0x18AE33C, 0x3EBF3BA, 0xAF9142D6, 0xDD448A26
    .long 0x655A245A, 0xE02D513E, 0xCC5ADAF8, 0x5555550
    .long 0x1FE8309A, 0xFF7D156E, 0x898EF548, 0xDFE14117
    .long 0x127251C4, 0x7BCC9765, 0xDCA7E6DB, 0x5F3E3731
    .long 0x5E26316F, 0x9885FAAF, 0xBD51D980, 0xD095D3D4
    .long 0xDBFF1461, 0x2C521334, 0x5454FBF5, 0xED023351
    .long 0x95BF1517, 0x65AB0082, 0xD7809260, 0xA19B07D5
    .long 0x55A771F2, 0x139E8795, 0xD4301AD0, 0x289F2A9C
    .long 0xE72686A8, 0x4201FF87, 0xB173B006, 0xF023D5CF
    .long 0xB13FCCEF, 0x45DAC900, 0x4A2FAD85, 0xEC916FFE
    .long 0x65E0FB84, 0xCFEA6017, 0x3A672F7F
QRData:
    .set qr, r31
    mflr qr

    cmpwi r4, 2
    bne HelpGX_Exit

    bl Attrs
    .float 210 # start x
    .float 50 # start y
    .float 6 # square size
    .long 0x101010ff # black
    .long 0xe0e0e0ff # white
    .float 3
    .float 40
Attrs:
    .set attrs, r30
    mflr attrs

    li r3, 0x80 # GX_QUADS
    li r4, 0
    li r5, 2728
    branchl r12, GXBegin

    .set x, f1
    .set y, f2
    .set x_min, f3
    .set y_min, f4
    .set square_size, f5
    .set x_end, f6
    .set y_end, f7
    .set x_i, r3
    .set y_i, r4
    .set bit, r5
    .set bit_i, r6
    .set gxpipe, r7
    .set color, r8
    
    lfs x_min, 0x0(attrs)
    lfs y_min, 0x4(attrs)
    lfs square_size, 0x8(attrs)
    load gxpipe, GXPipe
    
    # draw background and border
    fmr x, x_min
    fmr y, y_min
    lfs f8, 0x14(attrs) # 3
    fmuls f8, f8, square_size
    fsubs x, x_min, f8
    fsubs y, y_min, f8
    lfs f8, 0x18(attrs) # 40
    fmuls f8, f8, square_size
    fadds x_end, x_min, f8
    fadds y_end, y_min, f8
    lwz color, 0x10(attrs)
    stfs x, 0(gxpipe)
    stfs y, 0(gxpipe)
    stw color, 0(gxpipe)
    stfs x_end, 0(gxpipe)
    stfs y, 0(gxpipe)
    stw color, 0(gxpipe)
    stfs x_end, 0(gxpipe)
    stfs y_end, 0(gxpipe)
    stw color, 0(gxpipe)
    stfs x, 0(gxpipe)
    stfs y_end, 0(gxpipe)
    stw color, 0(gxpipe)

    lwz color, 0xC(attrs)
    li bit_i, 31

    fmr y, y_min
    li y_i, 0
HelpGX_NextRow:
    fmr x, x_min
    li x_i, 0
    
    HelpGX_NextCol:
        # find vtx colour from bit
        cmpwi bit_i, 0
        bge HelpGX_EndIncWord
            addi qr, qr, 4
            li bit_i, 31
        HelpGX_EndIncWord:

        # check if bit is set
        lwz bit, 0x0(qr)
        srw bit, bit, bit_i
        andi. bit, bit, 1
        bne HelpGX_EndDraw

        fadds x_end, x, square_size
        fadds y_end, y, square_size

        # write black to pipe
        stfs x, 0(gxpipe)
        stfs y, 0(gxpipe)
        stw color, 0(gxpipe)
        stfs x_end, 0(gxpipe)
        stfs y, 0(gxpipe)
        stw color, 0(gxpipe)
        stfs x_end, 0(gxpipe)
        stfs y_end, 0(gxpipe)
        stw color, 0(gxpipe)
        stfs x, 0(gxpipe)
        stfs y_end, 0(gxpipe)
        stw color, 0(gxpipe)

        HelpGX_EndDraw:

        addi bit_i, bit_i, -1
        addi x_i, x_i, 1
        fadds x, x, square_size
        cmpwi x_i, 37
        bne HelpGX_NextCol

    addi y_i, y_i, 1
    fadds y, y, square_size
    cmpwi y_i, 37
    bne HelpGX_NextRow

HelpGX_Exit:
    restore
    blr

#######################################

exit:
    restore
    li r0, 16
