# Powershield Powershielded Laser

Select **Character-specific Tech → Powershield Powershielded Laser** (the twelfth event), or find it in All Events. You play Falco, and the CPU powershields every laser you shoot, which sends it back at you. Powershield it, and it goes back to the CPU, which powershields it again. Source: [src/psrally.c](../src/psrally.c).

The character select is the training one, with Falco the only choice for you and Marth locked in as the CPU. There's no stage select: the match is on Final Destination, with you at x = −60 facing right and the CPU at +60 facing left, where FD's spawns put you. Hazards, stocks and the score are off, as in Powershield Training.

The pause menu contains:

- **Change Characters:** your costume (Falco only) and the CPU, anyone but Ice Climbers (Nana would act on her own) and Yoshi (his shield and its reflector are his own). A restarts the match with them, skipping the character select, as the shared fighter swap does ([notes/MID-EVENT-CHARACTER-STAGE-SWAP.md](../notes/MID-EVENT-CHARACTER-STAGE-SWAP.md)).
- **Your Side:** Left (default) or Right. The CPU takes the other side, and both go back to their spots facing each other. D-pad left or right (out of the pause menu) picks that side the same way, and pressing the side you're already on puts you both back on your spots.
- **Event OSDs**, **Strict Powershield OSD**, **Suppress Global OSDs** and **Laser Recovery Cue:** Powershield Training's, below. On, Off, Off and On.
- **Help:** how the rally works and what the CPU can't do.
- **Exit:** back to the event select. The exit combo does the same.

Only Strict Powershield OSD is saved, and it's the same setting as Powershield Training's: changing it in either event changes it in both. The other rows start at their defaults each time the event loads, a character change included.

## The OSDs

Powershield Training's two readouts and its recovery cue, from the same code ([src/powershield_readouts.h](../src/powershield_readouts.h)), fed by the same shared powershield observer ([src/powershield_osd_game.c](../src/powershield_osd_game.c)). See [POWERSHIELD-TRAINING.md](POWERSHIELD-TRAINING.md) for how each reads. They follow you, never the CPU:

- **Act out of Laser:** the first frame you act after the CPU's laser hits you, your shield, or your powershield, or ROLL or DODGE. After a powershield it reads **#f (#f)** over **Powershield (s)**: the number in parentheses counts from when a regular shield hit by that laser would have let you act, with no 0f (-1f is the frame before its 1f). With **Strict Powershield OSD** Off, the default, the color follows that number, Lavender if you acted before it; On, it follows the first number, from the powershield.
- **Powershield:** the frame your shield came up and whether the laser was reflected ("Reflected laser", "Reflect active", "Reflect ended", "No hard press", "No shield").
- **Laser Recovery Cue:** you flash yellow for the last two frames of laser stun or shieldstun, then green.

## How the CPU powershields

The CPU stands in Wait with its AI off, unpushable, ungrabbable and with no hit reactions, and both shields are kept full. Each think (priority 3, before the frame's item physics and hit checks), it looks at every item hitbox that can be reflected and isn't its own: a laser it reflected is its own until you reflect it back.

- **Where its reflector would be.** Melee's powershield reflector sits on the shield bone (ftData's common bone 0x11), with radius 0.75 (PlCo's `x2A8`) times that bone's world scale. Standing, the shield bone is down at the feet (its rest translation, about −9.85 for Marth), but the shield zeroes its translation when it comes up, so the reflector sits on the bone's parent, the body (YRotN for every character checked). Its scale is the shield's full size, `initial_shield_size`, times the parent's scale, the model's: a digital press with no analog leaves the light-shield amount at 0, and the shield's health is full. For Marth that's 0.75 × 11.75 × 1.15 = 10.13, plus the laser's hitbox.
- **When the laser meets it.** The think runs after the laser's animation proc, which sets its velocity, and before its physics, hitbox update and hit check, even on the frame Falco fires it: Falco's animation proc fires it, and a new item's procs run that same frame. A placed hitbox is where last frame left it, and this frame's hit check sweeps it one velocity on, from `pos_prev` to `pos`. So frame k from now covers t in [k, k+1] of its path, and solving its path against the sphere gives t, the first touch. A laser fired this frame has no hitbox placed yet (state 1, still holding an old shot's spots), and this frame's check is the lone spot one velocity past the muzzle: the CPU presses now if that spot touches, and otherwise counts its path on from there. So it powershields a laser fired point blank, or from on top of it, on the frame it's fired, before it can hit. A laser in hitlag doesn't move, and is skipped. The laser's hitbox is on its root joint, offset only in depth (`PlFc.dat`'s article script: bone 0, x −0.78 in the joint's frame, which its Y rotation turns into z), so in 2D it's where the laser is.
- **When it presses.** On the first frame t is under 0.5: that frame's sweep reaches the reflector, so Melee reflects it on the press frame, the first of the reflector's two. Pressing then matters because the shield bubble around the reflector (its full radius, 13.5 for Marth) is checked after it and would take a laser that reached it first. Half a frame either side of the prediction still reflects. The press is a fresh digital R, raw for the next frame's decode and processed for this one, with the trigger timers the powershield check reads (under PlCo's 2-frame window) reset, then Wait's own IASA enters GuardReflect. R stays held through both reflect frames, then it lets go.
- **The shield's pose.** The shield moves the body a little from where it stands (Marth's Guard pose lowers it 3.45). Each press reads where its reflector really was (the reflector's position, which the hit check sets that frame) and aims the next by that, an offset toward the CPU's facing. An offset over 6 is taken as a bad sample. Until the first press, high lasers that only graze the reflector can be shielded instead.

It presses only from Wait, so a laser that arrives while it's still letting go of its last shield (GuardOff) gets through. Space lasers out to keep a rally going. Each powershield reflection halves the laser's damage and multiplies its speed by 0.7 (PlCo's `x2AC` and `x2B0`), so a rally slows down until the laser's lifetime runs out.

## Tests

[tests/test_psrally.py](../tests/test_psrally.py) runs the event as PowerPC code against [tests/psrally_probe.c](../tests/psrally_probe.c)'s model of the laser's frame, the CPU's Wait IASA and the hit check's reflector and shield. It shoots lasers at Falco's speed and three reflections' speeds, at heights from near the floor to over Marth's head and at every phase, and checks each is reflected on the press frame. Lasers fired this frame, from 50 out to a muzzle past Marth's middle, and a laser you just reflected back from close by are too, and a laser in hitlag gets no press until it moves. It also checks the learned pose offset, both sides, the D-pad's side shortcut, the inputs, the readouts, Change Characters and Exit. They don't replace Dolphin: the real shield pose, the reflector's position and how a reflected laser comes back are only modeled.
