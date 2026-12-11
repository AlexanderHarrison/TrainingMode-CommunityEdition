    # To be inserted at 8022bbe0
    .include "../../../Globals.s"

    # Menu_CameraRotateThink tilts the menus' camera by the C-stick: f31 turns
    # it left and right, f30 up and down. On the Event Select Screen (the main
    # menu's current menu, 0x804A04F0, is 7) the C-stick turns the page left
    # and right and a screen of the list up and down (Custom ESS Button
    # Actions.asm), so the camera doesn't tilt there. f30 and f31 are the
    # function's own, saved and restored by it.
    load r3, 0x804a04f0
    lbz r3, 0(r3)
    cmpwi r3, 7
    bne Original
    lfs f30, -0x3C38(rtoc)      # 0.0, as the function sets them for a C-stick at rest
    fmr f31, f30

Original:
    mr r3, r31
