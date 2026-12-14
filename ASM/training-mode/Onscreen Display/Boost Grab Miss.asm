    # To be inserted at 800d8b6c
    # Interrupt_Grab_FromDashAttack's path when it doesn't boost grab: dash attack's
    # IASA runs it every frame, and it boost grabs while shield (the LR bit, which Z
    # sets too) is held and the window timer at 0x2340 (3 when dash attack starts)
    # hasn't run out. A grab or shield press after that does nothing, so report it
    # as a missed boost grab: FAIL and the frame, in red.

    .include "../../Globals.s"
    .include "../../m-ex/Header.s"

    .set playerdata, 31

    backupall

    # CHECK FOR A PRESS AFTER THE WINDOW CLOSED
    lwz r0, 0x668(playerdata)       # Buttons pressed this frame
    rlwinm. r0, r0, 0, 0, 0         # LR
    beq Exit
    lwz r0, 0x2340(playerdata)
    cmpwi r0, 0
    bne Exit

    # CHECK IF ENABLED
    li r0, OSD.BoostGrab
    lwz r4, MemcardData(r13)
    SettingsRead SettingsField_OSDMask, 4
    li r3, 1
    slw r0, r3, r0
    and. r0, r0, r4
    beq Exit

    # CHECK FOR FOLLOWER
    mr r3, playerdata
    branchl r12, 0x80005510
    cmpwi r3, 0x1
    beq Exit

    # DISPLAY OSD
    li r3, OSD.BoostGrab
    lbz r4, 0xC(playerdata)
    load r5, MSGCOLOR_WHITE
    bl Text
    mflr r6
    lhz r7, TM_FramesinCurrentAS(playerdata)
    Message_DisplayOSD 14, 1, 1, 0, 1, 1

    b Exit

Text:
    blrl
    .string "Boost Grab\n%df"
    .align 2

Exit:
    restoreall
    lwz r3, 0x2340(r31)
