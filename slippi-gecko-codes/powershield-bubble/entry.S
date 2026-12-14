/* One relocatable C2 body at Stage_RunOnLoadFunction_Prefunction's first
 * instruction (0x80225298). Only StartMelee calls it (0x8016E884), once per
 * match, right after the players load. It runs the whole native function,
 * then creates the bubble's GObj, and returns to StartMelee, which doesn't
 * use its return value. Only GOT/data pointers need relocating. */
.section .entry,"ax"
.global blob_start, reloc_done, reloc_offset, reloc_count
blob_start:
    b start_entry
reloc_done: .long 0
reloc_offset: .long 0
reloc_count: .long 0

start_entry:
    mflr r0
    stw r0,4(r1)
    stwu r1,-16(r1)
    bl native_stage_on_load /* r3 passes straight through */
    bl relocate
    bl gecko_match_start
    lwz r0,20(r1)
    addi r1,r1,16
    mtlr r0
    blr

relocate:
    mflr r12
    bl 1f
1:  mflr r11
    addi r11,r11,-(1b-blob_start)
    lwz r10,reloc_done-blob_start(r11)
    cmpwi r10,0
    bne 3f
    lwz r10,reloc_offset-blob_start(r11)
    add r10,r10,r11
    lwz r9,reloc_count-blob_start(r11)
    cmpwi r9,0
    beq 2f
    mtctr r9
0:  lwz r9,0(r10)
    add r9,r9,r11
    lwz r8,0(r9)
    add r8,r8,r11
    stw r8,0(r9)
    addi r10,r10,4
    bdnz 0b
2:  li r10,1
    stw r10,reloc_done-blob_start(r11)
3:  mtlr r12
    blr

/* The displaced mflr, then the unmodified Stage_RunOnLoadFunction_Prefunction
 * from its second instruction. */
native_stage_on_load:
    mflr r0
    lis r12,0x8022
    ori r12,r12,0x529c
    mtctr r12
    bctr
