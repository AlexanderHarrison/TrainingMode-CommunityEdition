# Powershield Training

General Tech **#10** has its own laser recovery cue and two retained OSDs,
arranged as the same centered pair used in Under Fire. The pause menu's **Help**
submenu explains shielding, the reflection window, geometry and both readouts.

Since T11 the CPU is **Falco** or **Samus**, picked on the event's character
select (it starts on Falco) or with **Change Characters**, and the stage is any
of the six legal stages, from the stage select or **Change Stage**. See
[Characters, stages and Samus](#characters-stages-and-samus).

| Saved option | Default |
| --- | --- |
| Fire Speed | Random |
| Min / Max Fire Delay | 0 / 20, inclusive |
| Min / Max Laser Height (Missile Height for Samus) | Very Low / High, inclusive |
| Laser Pattern | Short Hop; available only for Falco |
| Samus Pattern | Short Hop; available only for Samus |
| Direction | Right |
| Falco Location | Ground; available only for Falco |
| Falco Position | Right; available only for Falco |
| Movement | In-Place; available only for Falco |
| CPU Vulnerability | Off; or On 0f, 4f or 8f, so the CPU's own reflected shots hit it ([below](#cpu-vulnerability)) |
| Nana | On; available only for Ice Climbers |
| Event OSDs | On; controls both event readouts |
| Strict Powershield OSD | Off; shared with Powershield Powershielded Laser |
| Suppress Global OSDs | Off |
| Laser Recovery Cue | On |
| CPU Hop Peak Lines | Off; or a line color for the CPU's hop lines and lowest shot ([below](#cpu-hop-peak-lines)) |
| Powershield Bubble | Off; or a line color for a dotted circle around your reflector ([below](#powershield-bubble)) |

Direction shortcuts also save the selected direction. Changing one random-delay
bound, or one height bound, adjusts the other when necessary and saves both.
Equal bounds are valid; the generator never calls `HSD_Randi(0)`. Falco's rows
are in [Falco's lasers](#falcos-lasers). Exit queues the existing native save
path. Global suppression leaves saved global preferences intact and does not
hide the event readouts. Event OSDs and Laser Recovery Cue are independent.
Strict Powershield OSD isn't one of the event's own preferences: it's a bit of
the save's global flags word (`TM_FLAG_STRICT_POWERSHIELD_OSD`), which Powershield
Powershielded Laser's row of the same name reads and writes too.

## Act out of Laser

The first readout shows **1f** when an input-driven action begins on the first
unfrozen opportunity after the latest laser interaction. Its source line is
**Laser hit**, **Shield hit**, or **Powershield**. Ordinary damage hitstun and
shieldstun block the clock. A powershield starts counting after any native freeze
ends. Shielding, walking and waiting continue the count until another action
changes the fighter's state during the native input/IASA pass. Shield startup,
hold, release and reflection, all walking speeds, walking turns and stops are
excluded, including Yoshi's egg-shield states.

Frame 1 is cyan, frame 2 green, frame 3 yellow, and frame 4 onward red.

After a powershield it reads **#f (#f)** over **Powershield (s)**. You can act
the frame after a reflection, but you can't count on getting the powershield, so
the number in parentheses counts the same action from when a regular shield hit
by that shot would have let you act: **(1f)** is the regular shield's frame 1,
and **(-1f)** the frame before it. There's no **(0f)**, since you act on frame 1,
not frame 0, so earlier frames count down from -1f. The Event OSDs row's
description says so. For Falco's 3% laser on a hard shield, the regular hit has
4 frames of hitlag and 3 of shieldstun, so a powershield's **7f** reads **(1f)**,
its **6f** **(-1f)** and its **1f** **(-6f)**.

**Strict Powershield OSD** (Off by default) picks which number colors the
readout after a powershield:

- **Off:** the color follows **(#f)**, so it's graded against regular
  shieldstun: **(1f)** cyan, **(2f)** green, **(3f)** yellow, **(4f)** on red,
  and Lavender (the OSD palette's) for **(-1f)** or earlier, acting before a
  regular shield hit would have let you.
- **On:** the color follows the first number, counted from the powershield, as
  it did before this row: you have to act out of the powershield itself.

The text is the same either way, and a Laser hit or Shield hit, which has no
parentheses, is colored by its frame either way. Help's **Read Powershield (s)**
page explains it.

The regular hit is worked out from the shot that was reflected:

- The reflection hook (`0x8007758C`) passes the hit's integer damage, the value
  its damage-cap test compared and the one a shield hit would log.
- Hitlag is the game's own `Fighter_CalcHitlagFrames` (`floor(d / 3 + 3)`, at
  most PlCo's 20). The frame it runs out unfreezes you before that frame's
  animation.
- GuardSetOff plays the 20-frame GuardDamage animation (every character's; the
  test reads them from the ISO) at `ftCo_80092F2C`'s rate,
  `(0.1 + 20) / (1.5d(0.95 - 0.65 light) + 2)`, from PlCo and your live
  light-shield amount (1 for a hard press). The frame it reaches 20 goes back
  to Guard in time for that frame's input, the regular shield's 1f. For a hard
  shield that's the usual `floor((0.45d + 2) * 200 / 201)` frames of shieldstun.
- Yoshi's egg shield has no GuardDamage animation (`PlYs.dat` leaves action 40
  empty), so it leaves on its first frame: only the hitlag counts.

A regular shield hit's 1f is hitlag + shieldstun frames after the hit, and a
powershield's the frame after it, so the parentheses are the act frame less
hitlag + shieldstun - 1. A roll or spotdodge still reads **ROLL** or **DODGE**
without a number, and a Laser hit or Shield hit has no parentheses.

Hitlag, pause, duplicate callbacks, automatic
recovery transitions and CPU/subfighter actions do not advance or complete the
measurement. State-preserving inputs such as shield tilt are not completed
actions. A new laser replaces an unfinished attempt. Reset, restore, death,
spawn changes and clock rewind clear the episode and retained results.

**Laser Recovery Cue** (**Missile Recovery Cue** for Samus) turns the human
yellow for the final two unfrozen frames of the CPU's laser or missile damage
hitstun or shieldstun, then green for two unfrozen
frames after it ends, including immediate next actions. Shieldstun uses the
native animation length and playback rate; green waits for the actual exit
from GuardSetOff (or Yoshi's GuardDamage). An accepted reflection has no
shieldstun, so it goes directly green on the first unfrozen update and stays
green for **four unfrozen frames** to make the confirmation easier to see. A new
contact replaces the previous cue. It works with global Actionable Yellow>Green
Off and takes precedence over ordinary global body tints. Rendering restores
all three native color structures. The same cue also colors the player's
shield, including the white reflection flash: a draw wrapper on the owning
fighter's four native shield effects temporarily colors their texture TEV
registers, preserving animated alpha and restoring every changed register
after drawing. Opponent shields and unrelated effects keep their native
colors. Cue Off, restore, death and respawn discard the tint; scene changes
detach the shield draw wrappers. Damage, stun and action timing remain native.

## What can I do after a powershield?

Green means the laser's stun has ended. While you are still shielding, the
normal restrictions on shield actions apply; it does not promise an immediate
dash or grounded attack.

| Interaction | Recovery and follow-ups |
| --- | --- |
| Reflected laser | No shieldstun from the reflection. Use normal out-of-shield options. Releasing shield still has normal shield-drop recovery before a dash or ordinary grounded attack. |
| Ordinary laser shield hit | Wait through hitlag and shieldstun, then use normal out-of-shield options. |
| Physical attack powershield | Still has shieldstun. Afterward, a separate cancel window allows attacks during shield release; it does not add a shield-release dash cancel. |

For most characters, jump into an aerial, wavedash to reposition, grab, roll,
spotdodge, or jump-cancel into up-smash/up-B. A wavedash bypasses shield-drop
recovery, but still costs jumpsquat and airdodge landing recovery, so the best
follow-up depends on character, spacing and your goal. It is a useful movement
option after reflecting a laser, rather than expecting an instant shield-drop
dash. Character-specific shield rules still apply.

The [native shield routines](https://github.com/doldecomp/melee/blob/master/src/melee/ft/kinds/ftCommon/ftCo_Guard.c)
keep these mechanics separate: GuardSetOff has no IASA actions, GuardReflect
uses the normal shield input checks, and GuardOff only checks the expanded
attack list when `guard.x1C` is nonzero. The physical powershield collision path
calls `ftCo_80094138` to grant that timer; the accepted projectile-reflection
path in [ftcoll.c](https://github.com/doldecomp/melee/blob/master/src/melee/ft/ftcoll.c)
does not. Neither GuardOff input list includes a dash check.

## Powershield OSD investigation and repair

The former hook at `0x800776A0` ran only inside the normal projectile/shield
collision path. It never observed accepted projectile reflection, so it could
not report success. It labeled an active reflector **Early**, although a laser
can intersect the normal shield while missing the reflector. Its number came
from shield startup variable `+0x2340`, with different arbitrary offsets in its
failure branches. That variable can retain analog startup before a digital
click opens reflection. The old late branch also wrote through an unrelated
live register.

New native hooks observe:

- **Accepted reflection**, `0x8007758C`: after the reflector's damage-cap test.
  GuardReflect, including Yoshi's matching egg state, identifies a powershield;
  Shine and other reflectors are excluded.
- **Normal shield contact**, `0x800776A0`: a shield hit, never inferred to be a
  reflected projectile from the action-state name alone.
- **Accepted body hit**, `0x800780E0`: after native hit logging; phantoms bypass
  this point.

The native [shield implementation](https://github.com/doldecomp/melee/blob/master/src/melee/ft/kinds/ftCommon/ftCo_Guard.c)
and [projectile collision implementation](https://github.com/doldecomp/melee/blob/master/src/melee/ft/ftcoll.c)
distinguish the projectile reflector from the physical powershield flag. The
local unmodified NTSC 1.02 `PlCo.dat` initializes the reflector timer
(`ftCommon + 0x2A4`) to 1. Startup has timer 1, the next frame timer 0, and native
animation disables it only after it becomes negative: **frames 1 and 2 both
reflect**. The separate physical flag alone does not prove laser reflection.

The repaired global and event OSDs report **Success: 1f / 2f** for accepted
reflection. Both are green successes. The number counts from eligible digital
shield startup, excluding frozen frames, rather than from Falco firing.
Failed event contacts report:

- **Reflect active**: the normal shield took the hit during the reflection
  window. Check spacing, posture and laser height; early input is not proven.
- **Reflect ended**: contact after the tracked reflector window. The shield
  frame continues counting beyond frame 2.
- **No hard press**: no tracked eligible digital startup; no frame is invented.
- **No shield**: the laser hit the player's body; no shield frame is shown.

Click L/R fully just before impact. Analog light shield alone does not create
the reflector, and a slow squeeze can miss the eligible click. The reflector is
smaller than the shield ([where it is](#where-the-reflector-is-and-angling-the-shield)),
so a shield hit during the window can require a spacing or height adjustment.
The Help submenu repeats these points in game.

The global Powershield category retains its identity and works outside this
event. Event callbacks receive only Falco-laser and Samus-missile contacts
(`ITEM_FALCOLASER`, `ITEM_SAMUSMISSILE`, which both of her missiles share) on the main human,
independent of global OSD settings. Shared export 49 dispatches timing phases
0..4 and contact phases 5..7; the **50-slot function table does not grow**.
Scene cleanup detaches event callbacks before its module unloads.

## Where the reflector is, and angling the shield

The reflector follows the shield, not the body. `ftCo_8009370C` puts it on the
shield's own bone (`ft_data->x8->x11`, the one the shield bubble uses), with no
offset, at PlCo `0x2A8` (0.75) to the shield bubble's 1. Both radii are in
that bone's space (`lbColl_80006E58` measures them through its matrix), and
`ftCo_80091E78` scales the bone to the shield's size every frame. So the
reflector is a sphere 3/4 of the shield's radius at the shield's center, and it
shrinks as the shield does (Yoshi's keeps its size). A shot that touches only
the shield's outer quarter on a reflect frame is a shield hit, the OSD's
**Reflect active**.

Tilting the stick moves that bone through the Guard animation (common action
38, posed at the stick's angle). A full tilt straight up raises it about 3 to 7
units, depending on the character (Falco 6.6, Fox 5.8, Marth 3.3, Sheik 2.8),
against a hard-shield reflector radius of 5 to 9 (Falco 5.9). It doesn't help a
powershield, because the reflector lasts only the shield's first two frames,
while the shield is still coming up:

- A powershield plays no animation. GuardOn, Guard and GuardReflect are all
  entered with `Ft_MF_SkipAnim`, so the body holds the pose it was in when you
  pressed, and the shield's start zeroes the shield bone's translation
  (`ftCo_800921DC`), so the reflector starts at that bone's parent, on your body
  in that pose (crouching lowers it). `ftCo_80091E78` then blends the held
  shield pose, tilt included, in by GuardOn's progress, `x0 / fp->x2E8`
  (GuardOn's length: 8 frames, or 7 for Donkey Kong, Kirby, Pikachu, Pichu and
  Yoshi). Shield startup calls it with 0, so reflect frame 1 has none of the
  shield pose or the tilt and frame 2 an eighth. Yoshi's GuardOn does play its
  animation, but his shield's start zeroes the bone after posing its first
  frame too.
- The tilt eases in too. Each update moves its strength and angle halfway (PlCo
  `0x44C`, 0.5) toward the stick, starting from none, straight forward, so
  frame 2's tilt is at 3/4 strength and 3/4 of the angle.

That's about 9% of the full tilt on frame 2: Falco's straight-up tilt raises
his reflector about 0.6, a tenth of its radius. An analog start clicked within
GuardOn's 2-frame powershield window (PlCo `0x2A0`) gets at most about 22%, and
a physical powershield's fourth frame about a third. On frame 1 the reflector is
on your body, in the pose you pressed in, which is where
[Powershield Bubble](#powershield-bubble) draws it. Angling works as usual once
the shield is up. `tests/test_powershield.py` checks
PlCo's 0.75 and every character's GuardOn length from the ISO. The bone
heights came from posing each skeleton in the ISO's Guard animation, the way
`scripts/fighter_ecb_pose.py` poses one: they're the held shield pose's tilt,
the most the blend could move the reflector toward.

## Characters, stages and Samus

The event uses the training character select. The CPU door offers only Falco
and Samus, and starts on Falco unless your saved CPU is one of them
(`EventDesc.cpuDefault`). The stage select follows. In the pause menu,
**Change Characters** has **Player Character** and **CPU Character** (Falco or
Samus; Left/Right picks, X/Y the costume, A restarts), and **Change Stage** the
six legal stages, the current one greyed out. Both restart the match straight
into the event with your saved settings.

Any other stage, which the stage select's Random can pick, restarts on Final
Destination on the first frame, the event's original stage. The other
stage-select events restart on Battlefield.

### Where everyone stands

Direction **Right** is the savestate: you on the left at FD's −60, facing left
as before, and the CPU on the right at +60, facing you. On another stage each
is scaled by that side's edge over FD's (85.5657), so FD's spots are exact.
Direction **Left** mirrors it. Both stand on the live floor. The CPU's spot moves
off any platform its short hop could land on: one within 29 of Samus's floor
(her 22.75 apex plus her airborne ECB's bottom) or 18 of Falco's, with
Fountain's side platforms taken at their lowest, 12.375. Falco's ±70 limits on
his approach and retreat scale the same way. Samus's Platform and Random
patterns stand her under the right side platform instead.

| Stage | You | Falco | Samus: Short Hop | Samus: Platform / Random |
| --- | --- | --- | --- | --- |
| Final Destination | −60 | 60 | 60 | 60 (no platform) |
| Battlefield | −48 | 48 | 12 | 38.8 |
| Dream Land | −54.2 | 54.2 | 54.2 (its platforms are out of reach) | 47.4 |
| Yoshi's Story | −39.3 | 39.3 | 20 | 43.75 |
| Pokémon Stadium | −61.5 | 61.5 | 63 | 40 |
| Fountain of Dreams | −44.4 | 13 | 13 | 35.25 |

### Samus's numbers

From `PlSs.dat` and `PlCo.dat` in the ISO (and the [decomp's side-B](https://github.com/doldecomp/melee/blob/master/src/melee/ft/kinds/ftSamus/ftsamusspecials.c)):

- A 3-frame jumpsquat into a 1.7 short hop (22.75 high) or 2.1 full hop
  (34.46), gravity 0.066 to a terminal 1.4, and a 2.3 fastfall. Entering the
  aerial missile clears a fastfall and caps her fall at terminal speed. She
  only fastfalls on Battlefield's and Dream Land's platform drops.
- Side-B is B with the stick at least 0.6 sideways and less than 0.55 up or
  down. It's a **super missile** if the stick crossed the smash threshold (0.8)
  fewer than 3 frames before (special attribute 0x28), so every press comes
  after a frame with the stick neutral. Otherwise it's a **homing missile**:
  the Platform pattern's rise on Battlefield and Dream Land tilts the stick to
  89 (0.70: the CPU stick reads raw/127), past 0.6 and under 0.8.
- The aerial super missile (motion state 352) lasts 50 frames. The missile
  spawns on its animation frame 15 (its 16th frame) at joint 56, her cannon,
  9.92 above her feet, and flies flat: 0.6 a frame, speeding up to 2.2, for 75
  frames, about 130 units. The aerial homing missile (motion state 351) lasts
  60 and spawns on its frame 24. Landing during either move goes to Landing
  (4 frames), and before the spawn it cancels the missile, unless she's
  falling slower than 1.0 a frame: then it's a no-impact landing straight into
  Wait (see [The platform cancel](#the-platform-cancel)).
- Dropping through a platform is a smash down (0.66 within 6 frames) from
  Wait: Squat, then Pass 2 frames later at −0.5. Pass marks the stick's down
  as old (`active_timer.lstick.y = 0xFE`), so a fastfall needs a fresh flick
  (0.6625 within 4 frames).

### Missile Height

**Very Low**, **Low**, **Mid** and **High** are 10, 13, 16.5 and 20.5 above
the floor below her. Each missile picks one from **Min Missile Height** to
**Max Missile Height**, both included (the rows are Falco's height rows,
renamed: see [Laser Height](#laser-height)). Every missile but
Platform's rising one comes on the way down, on the frame that comes closest:
the event predicts where she'll be 16 frames after a press (it's read the next
frame, then the move's 15) under gravity to terminal speed, plus the cannon.
Each comes out within half a frame's fall, 0.7. Very Low spawns with her feet
within that of the floor, while her ECB's bottom is 3.25 over them, so she
can't land first.

A missile after dropping from a platform can't be higher than one pressed on
the drop's first frame, about 7 under the platform: Yoshi's Story 17.3 (its
platforms are 24.4 over the floor under them), Pokémon Stadium 17.9, and
Fountain 5 to 20 as its platforms move. On Battlefield and Dream Land the drop
fastfalls, flicked down the think after Pass's first, so the highest missile is
pressed the think after that, about 15.35 under the platform: Battlefield 11.85
and Dream Land 14.8. Each fastfall frame moves her 2.3, so those missiles come
out within 1.15 of the height. There, a higher Missile Height is as high as the
drop allows. From Fountain's lowest platforms she lands before the missile
comes out.

### Samus Pattern

- **Short Hop** (the default): a short hop from the ground with a missile on
  the way down.
- **Platform**: from under the side platform she platform cancels up to it:
  she hops straight up with a rising missile and lands on the platform after
  the missile is out, with no lag (see [The platform cancel](#the-platform-cancel)).
  On Pokémon Stadium and Yoshi's Story that's a short hop with a super missile,
  on Battlefield a short hop with a homing missile and on Dream Land a full hop
  with a homing missile. After the Fire Speed delay she drops through it and
  fires a super missile on the way down, at the Missile Height, fastfalling
  into it on Battlefield and Dream Land, then lands and goes again. A rising
  super missile flies over you on the ground, but 6 to 7 over the other side
  platform on Stadium and Yoshi's: stand there to shield it. A rising homing
  missile turns toward you. Where no cancel works (a Fountain platform too
  high or too low), she full hops with a super missile on its first airborne frame and
  lands on the platform with Landing's lag, as the pattern did before. If the
  platform isn't there (one of Fountain's sinks), the hop just lands back on
  the ground.
- **Random**: each time she can act on the ground, Short Hop or Platform.

Final Destination has no platforms: Platform and Random show **(N/A)** and play
short hops. Fire Speed and the delay bounds set her wait on the ground and on a
platform, and Direction mirrors her. **Movement** is Falco's only. With Samus,
the rows and readouts say **Missile Height**, **Missile Recovery Cue**, **Act
out of Missile**, **Missile hit** and **Reflected missile**.

### The platform cancel

Research notes (T11). Samus players fire faster from under a platform with the
**platform cancel**: they hop with a missile on the way up and land on the
platform during the move, after the missile is out. That landing has no lag, so
they can drop through and fire again right away, where a hop that lands on the
platform out of the move takes Landing's lag first. Sources:
[HugS' missile guide](https://dignitas.gg/articles/smash-melee-hugs-missile-guide)
and [Hitbox Arcade's platform missiles](https://www.hitboxarcade.com/blogs/smash-box/ssbm-samus-platform-missiles),
which fastfalls the drop. They agree with the walk below: Battlefield takes a
weak (homing) missile and its window is tiny, Dream Land a full hop and a weak
missile, and Stadium, Yoshi's and Fountain a short hop with either.

**Why there's no lag** (the [decomp](https://github.com/doldecomp/melee)): both
aerial side-B collision callbacks land through `ft_80082B1C`, which goes
straight to Wait (`ft_8008A2BC`) if she's falling slower than PlCo's 0x310
(1.0 a frame, `ftCo_800D0EC8`), and to Landing (`ftCo_Landing_Enter_Basic`)
otherwise. That's a no-impact landing. The missile's physics are gravity to
terminal speed (`ftCommon_FallBasic`), so it covers the move's first 15 frames
of falling.

**Why the missile reaches higher**: she lands where her ECB's bottom crosses
the platform going down, even while she's rising (her pose can lower it). The
ECB is the box around six of her joints (ftData+0x44's list: 42, 48, 26, 14, 7
and 4) with no smoothing (`mpColl_LoadECB_JObj`), and for her first 9 airborne
frames its bottom stays at her feet (`ftCommon_8007D5D4` sets `ecb_lock` to 10
on Jump and Pass). After that it's 1.2 to 1.7 over her feet in JumpF (4.1 near
its end), but about 2 to 5.8 in either missile's pose. So the missile raises it, and
a short hop (22.75) reaches Stadium's platforms (25 over the floor) and
Yoshi's (24.4). `scripts/samus_missile.py` prints her ECB's bottom on each
animation frame of JumpF and the two aerial missiles from the ISO:
`samus_ecb_jump`, `samus_ecb_homing` and `samus_ecb_super` in
`src/powershield.c`.

**The windows**: the thinks a press can start the move on (think k is airborne
frame k) and still cancel, walked from those tables and her jump (the jump's
first airborne frame skips gravity unless the move starts on it):

| Stage | Platform | Short hop super | Short hop homing | Full hop homing | Full hop super | The CPU |
| --- | --- | --- | --- | --- | --- | --- |
| Battlefield | 27.2 | none | 2 | none | none | short hop homing, think 2 |
| Dream Land | 30.13 | none | none | 1–11 | 1–6 | full hop homing, think 6 |
| Yoshi's Story | 24.4 | 1–9, 11–19 | 1–10 | none | none | short hop super, think 5 |
| Pokémon Stadium | 25 | 1–9, 13–17 | 1–9 | none | none | short hop super, think 5 |

Fountain's side platforms move from 12.4 to 27.4, and the CPU plans with the
one over her as it is, and how fast it's moving, when she jumps: a short hop
homing missile from 15.9 to 18.9, a short hop super missile from 19.1 to 26.9
and a homing one again at 27.1. Below 15.9 she reaches the platform before
the missile is out, and at 27.4 nothing reaches it.

**The plan** (`PlanRise`): of a short hop's super missile, its homing missile,
a full hop's homing missile and its super missile, the first whose window is 5
thinks long, or else the longest, pressed on its middle think so a frame or
two off still lands. Yoshi's homing window is a think longer than its super
one, but players use the super missile there. A homing missile is the stick
tilted to 89 (0.70), past side-B's 0.6 but under the smash 0.8. Battlefield's
window is one think, so a frame off in game lands her back on the ground (the
missile still fires): the Dolphin log says "Powershield: Samus's platform
cancel landed on the ground", and the next rise is the full hop with a super
missile, then she tries the cancel again.

**How much faster**: on Stadium the cancel lands on airborne frame 33 with no
lag. The full hop it replaced landed on frame 53 into Landing's lag. Rise to
rise, with Fast fire speed, that's 70 frames to about 95. On Fountain, with
the platform where it starts (22.1) against 27.4 (no cancel), it's 73 to 90.

**The drops**: on Battlefield and Dream Land she fastfalls the drop into a
low super missile. Pass marks the drop's down as old, so the stick goes
neutral for a think and flicks down again once she's falling. That caps those
missiles at Battlefield 11.85 and Dream Land 14.8 (see
[Missile Height](#missile-height)).

### Tests and what Dolphin has to show

`tests/test_powershield.py`'s `SamusTests` run the production event against a
frame model of Samus in the probe, built from the numbers above, on each legal
stage's native collision lines from the ISO and a Fountain with moving and
disappearing platforms. They cover every stage's start spots for both CPUs (FD's
exactly −60 and 60) and Direction Left's mirror, each Missile Height's short hop
missiles on every stage, Random's four heights, the Platform pattern's
alternating rising and falling missiles on every stage with platforms, Random's
mix, FD's N/A patterns, Fountain, the restart on FD from another stage, the rows
each CPU greys out and names, Change Characters' Falco and Samus and Change
Stage's six, and Samus Pattern saving and moving her. Each run checks for no
wrong move (a bomb or up-B, B on the ground) and no fastfall but Battlefield's
and Dream Land's drops. The model has her ECB from the ISO and the no-impact
landing, so the Platform tests check each stage's rise against the walk: every
rise lands on the platform with no lag, each rising missile is the planned kind
at the planned height, and the drops fastfall on Battlefield and Dream Land to
their capped heights. They also check that the cancel's cycle is shorter than
the full hop's on Fountain, that a cancel that misses (the model's pose 0.3
lower than the walk's) makes the next rise the full hop, that the event's ECB
tables and its plans for every Fountain height, still and moving, are the
ISO's walk, and that it reads the platform over her and how fast it's moving.
The model isn't Dolphin. Still to check in game:

- Falco starts on the right on FD with you on the left, as before. The stage's
  spawns (slot 0 at −60, slot 1 at +60) say so; the code used to keep them.
- The falling missiles are super missiles and their heights look like the table. If the
  CPU's raw input is read the same frame instead of the next, each comes a frame
  earlier: up to 1.4 higher.
- The platform cancel on each stage: the rise lands on the platform straight
  into Wait, with no Landing. Battlefield's one-think window is the closest
  call: if the log says the cancel landed on the ground, the walk's timing or
  ECB is off. The homing tilt (89) gives homing missiles.
- The drop through each platform, the fastfall into a low super missile on
  Battlefield and Dream Land, and Fountain's moving platforms.
- The character select's CPU door shows only Falco and Samus and starts on
  Falco; a Random stage restarts on FD.
- Reflected missiles read **Success**, and the readouts' labels.

## Falco's lasers

### Laser Height

**Min Laser Height** and **Max Laser Height** (T11) replace the single Laser
Height row: each short hop laser picks a height from Min to Max, both
included, so setting both the same gives one height. They keep their order
the way the fire delay bounds do. A saved Laser Height carries over: Random
reads as Very Low to High, and one height as Min and Max both.

The heights are the short hops' timings, unchanged: B on airborne frame 12, 6,
5 or 3 (the think counts from the first think that finds him in the air, which
comes before airborne frame 1's physics, and the game reads the press that
frame; see [Planned hops](#planned-hops)), with a fastfall on the first falling frame for Low, Mid
and High and the eighth for Very Low. In the probe's model of Falco (raw input
read the next frame) they come out 4.52, 6.76, 10.26 and 17.26 over the floor.
Random used to pick B on frame 3 to 6 with that fastfall, so it never shot Very
Low and once in four shot 13.76, between Mid and High; now each of the four is
as likely as the others. `PickHeight` draws `HSD_Randi` only when Min and Max
differ.

### Laser Pattern

**Laser Pattern** (T11, saved, Falco only) picks what each laser cycle is:

- **Short Hop** (the default): the short hop laser above, as before.
- **Hi-Hi-Low**, **High-MedHigh**, **High-Medium**, **High-Low**: Target
  Practice's [full hop combos](TARGET-PRACTICE.md#fh-multi-laser-combos), from
  the same code (`FullHopCombos` in `src/laser_jumps.h`), walked from Falco's
  live attributes when the match starts: B on airborne frame 6 with a fastfall
  on 37 for three shots at 55.90, 54.86 and 4.32; 13 for 60.80 and 40.72; 13
  with a fastfall on 30 for 60.80 and 20.70; and 14 with a fastfall on 27 for
  60.82 and 8.17, over the floor. High-MedHigh's second shot (T11) is halfway
  between his full hop's and short hop's peak lasers, and High-Medium's at his
  short hop's, so the four go high, medium high, medium and low. The high ones fly over someone standing on the ground, so it's
  practice for shielding the low one after them (and the high ones from a
  platform). Hi-Hi-Low's fastfall (T11) comes after its second shot, the
  earliest that still gets the third out before he lands, so the low one comes
  out near the ground: with no fastfall it flew at 13.51, too high.
- **All Combos**: any of the four, at random. **Random**: half short hops,
  half combos.

B again while a laser plays loops it, so a combo presses B every other frame
until its last shot's loop starts (Start is 5 frames, each loop 16, and a loop
decides at its end). With Approaching or Retreating, a combo drifts toward you
or away, stopping 15 short of you (`COMBO_GAP`) and 8 inside the stage's ends.
On the ground, a full hop that comes down over a platform lands on it and loses
its last laser, so Falco drifts out from under it during the hop, the nearest
way that works, or short hops that cycle when nothing does. On Battlefield's
main floor that's usually toward the ends.

### Falco Location and Falco Position

**Falco Location** (Ground or Platforms) and **Falco Position** (T11, saved,
Falco only) pick where Falco starts. On the ground: **Far Right**, **Right**
(the old start, FD's 60), **Center Right**, **Center** and **Center Left**, FD's
75, 60, 30, 0 and -30 scaled to that side of the stage and kept off any
platform his short hop reaches, as the old start was. On Platforms: **Right
Plat**, **Top Plat** and **Left Plat**, each platform's middle. They're named
for Direction Right and mirror with Direction, which renames them (Direction
Left lists Far Left first and Left Plat first). Pokémon Stadium has no top
platform: **Top Plat (N/A)** is skipped, and a saved Top Plat starts Falco on
his own side's. Final Destination has none: **Platforms (N/A)** plays Ground's
Right and keeps the saved spot for other stages. A platform that isn't there
(one of Fountain's, sunk) gives way to his side's, then the top, then the
other.

A new location or position moves you both to the new start and keeps it as the
event's savestate. **A on Falco Position puts Falco back at his spot**, with
you left where you are, facing you; it's the menu's row hook (`PositionInput`),
since A does nothing else on a value row.

In Platforms mode you start on the side platform away from Falco, or on yours
when he's on the top one, since his lasers fly flat and pass over the ground.
Each cycle **Movement** picks staying, coming toward you or going away, at the
short hops' odds (their full and slight moves together):

- **Staying** short hops in place on his platform (or does the Laser Pattern's
  combo there, landing back on it). Each in-place short hop drifts about 0.1
  with the laser's turn, so near an end he hops back to the middle.
- **Approaching** hops to the platform nearest you (sideways, plus half the
  height between), landing 6 short of you if it's yours (`PLAYER_GAP`).
  **Retreating** hops to the farthest. A platform one hop can't reach is
  reached by the top platform, or on Stadium by the ground: a hop along it as
  far toward the platform as one reaches, then up.
- Off the platforms (a sunk Fountain platform), he hops back onto one.

Every move has one laser, aimed at the height you picked over the floor it
lands on, as near as the hop allows (within about 1.5 in the tests).

### Planned hops

Combos and platform moves are planned when the cycle starts (`StartPlannedHop`):
the hop is walked frame by frame from Falco's live attributes over the live
floors (`SimulateHop`), and only one that lands where it should, with every
shot out first, is used. It's the game's physics, from the decomp:

- Jumpsquat (`jump_startup_time`, 5) slides on the ground's friction, doubled
  above walk speed (`ft_80084F3C`), and the jump keeps that speed plus the
  stick's share of `jump_h_initial_velocity`, capped at `jump_h_max_velocity`
  (`ftCo_800CB110`). The jump's first frame has no physics (`ftCo_Jump_Phys`).
- Every airborne frame after drifts (`ftCommon_CalcSelfAccel_DriftFrom`: stick
  times `aerial_drift_stick_mult` plus `aerial_drift_base`, toward stick times
  `aerial_drift_max`; let go, `aerial_friction` slows him), in the laser too:
  its physics, `ft_80084DB0`, is the jump's, and so is its fastfall check.
- Up and down is Target Practice's walk (`Jump`); he lands when his ECB bottom,
  5.22 over TopN in the laser, crosses a floor on the way down, and a platform
  counts 3 wider each way in the walk (`PLATFORM_MARGIN`), so a hop that only
  just misses one isn't used.

Each airborne think writes that airborne frame's inputs (`RunHop`, T11). The
event's think runs at priority 3, the fighters' input proc's, but first, since
procs of one priority run in `p_link` order and the event's GObj is 7, fighters
8: the game reads the raw input the same frame. The think also runs after the
animation proc (priority 1), where jumpsquat's last frame takes off
(`ftCo_KneeBend_Anim` into `ftCo_Jump_Enter`), so the first think that finds
Falco in the air comes before airborne frame 1's physics. The planned hops used
to count that think as the frame before airborne frame 2, so every combo's
inputs came a frame early. Nothing showed it but High-Low: its flick down came
on frame 26, when Falco was still rising (0.02), so it never fastfalled, and
the stick was neutral again on 27. A fastfall now holds the stick down for 4
frames from the planned one (`FASTFALL_HOLD`): `ftCommon_CheckFallFast` takes
it while the tilt timer is under PlCo 0x8C (4), and once it has, the held
stick does nothing. Only the aerial laser's loop input reads B
(`ftFox_SpecialN_CheckLoopInput`), so the stick down doesn't change the laser.
The short hops don't change: they count from the first think that finds him in
Jump, and their fastfall waits for a think that sees him falling.

Falco steers toward his landing spot every frame, the same way in the walk and
the game (`HopStick`): all the way while he needs more speed to get there, let
go once he doesn't. The laser's turn takes three frames, as the short hops'
does: the stick neutral, tilted 80 toward you (aerial neutral B turns to a
fresh tilt, `ftCo_SpecialAir_CheckInput`), then B with it neutral. A move tries
a short hop and a full hop, scores each by how far its laser misses the height
plus half how far it lands from the spot, and takes the short hop unless the
full hop is 2 better. The worst planning frame in the tests runs about 300,000
instructions in the probe, under a millisecond.

### Tests and what Dolphin has to show

`FalcoTests` run the event against a frame model of Falco in the probe, written
apart from the event's walk from the same rules and PlFc.dat's attributes: the
jumpsquat and both hops, dash, turn, drift, fastfall, the aerial laser's Start,
loops and End with B to loop and the tilt to turn, landings that cut off a shot
still to come, ground friction and floors that carry on into each other (only a
dash runs off an end). Each tick reads the think's inputs that frame, then runs
the physics and the landing, then the next frame's animation proc, where
jumpsquat takes off and a new state counts its first frame, before the next
think, as the game does (T11; it used to take off after the think, which is
how the frame early inputs passed). They check each height and each range's
heights, Min and Max keeping their order and every saved range, each combo's
shots at Target Practice's heights (with all but High-MedHigh fastfalling
once a hop, so a fastfall a frame off misses the low shot's height), All
Combos and Random's
mixes, combos coming toward you without passing you, combos on every platform
stage's ground never landing on a platform, every ground spot on every stage,
every platform spot for both Directions with you on the other side platform,
FD's (N/A) rows, staying on a platform with short hops and combos, Approaching
across to your platform by the top (and by the ground on Stadium), Retreating,
a Fountain platform sinking under him, the Position rows' names, mirroring and
skipping, and A putting Falco back without moving you. None of it is Dolphin.
Still to check in game:

- The short hop heights in game against these numbers, and that the combos
  loop: the CPU's B every other frame through a loop should keep it going, and
  stopping should end it after the last shot.
- The combos' fastfalls (T11): High-Low's right after its first laser, its
  second near the floor (8.17), and Hi-Hi-Low's after its second, its third
  laser still coming out before he lands (4.32, with his ECB only 0.22 off the
  floor the frame before), High-Medium's between its lasers (on 30, its second
  at 20.70), and each combo's heights now that its inputs come a frame later
  than before.
- That the turn toward you works after a drift away (a retreating hop).
- That platform hops land where they aim, and the lasers' heights over the
  platform. Falco's ECB in Jump and Fall isn't the laser's, so a landing after
  the laser can come a frame off; the lasers come before it.
- Fountain's moving platforms under Falco, and the start spots on each stage.

## CPU Hop Peak Lines

**CPU Hop Peak Lines** (T11, saved), under Laser Recovery Cue, is Off (the
default) or one of the 15 line colors, White to Lavender. Picking a color draws
the CPU's short hop and full hop lines over the main floor and each platform:
for Falco the highest laser each hop can shoot, and for Samus where a super
missile fired at the hop's peak flies (32.67 and 44.38 over the floor). They're
[Hop Peak Lines'](JUMP-LINES.md) hop lines, measured the same way from the CPU's
live attributes and drawn the same way, the full hop's dashes longer and
sparser than the short hop's and both darker over the main floor and lighter
over the top platform, but both in the one color you pick, so they stand apart
from your own Hop Peak Lines (You). There's no double jump line. They draw
behind the fighters, and while paused, and a change shows on the next frame.
The row's description names the CPU's shot.

The same color draws a third line over each floor (T11), at the CPU's lowest
shot, dash-dotted (an 8-unit dash every 14 with a dot in the gap, `LowDashDots`
in `src/laser_lines.h`) so it reads apart from the hops' dashes, the solid
Threat Range Lines on the floors and the double jumps' dots. It's
[Target Practice's Lowest Laser Lines](TARGET-PRACTICE.md#lowest-laser-lines)
for the CPU (`DrawLowestLines`, `CPULowestShot`):

- **Falco:** his lowest laser, 4.10 over the floor: his aerial laser over TopN
  (9.32) less his laser loop's ECB bottom (5.22), the most TopN can go under the
  floor without landing him before the laser comes out.
- **Samus:** her lowest super missile, 6.72 over the floor: her cannon over TopN
  (9.92) less her ECB's bottom on the super missile's animation frame 14 (3.20,
  `samus_ecb_super`), the last frame whose landing would cancel the missile,
  which spawns on frame 15 (`SamusCancels`' rule). `scripts/samus_missile.py`
  prints it. The event's own Very Low missile is 10.

The lowest line draws in its own batch after the hop lines'.

`CPULinesTests` check the row's values and saving, that the lines draw behind
the fighters (GX link 4, pass 0), and every vertex of Falco's and Samus's lines,
the lowest line's dash-dots included, on Battlefield and Final Destination
against `scripts/laser_heights.py` and `scripts/samus_missile.py`, with both
lowest heights by hand. Still to check in game: the lines' heights and colors
for both CPUs on each legal stage, that Falco's lasers and Samus's missiles from
a hop's peak fly along them, that a laser or missile timed to come out just
before landing flies along the lowest line, how the dash-dots read against the
other lines, and the color saving.

## CPU Vulnerability

**CPU Vulnerability** (T11, saved), under Movement, is Off (the default), On 0f,
On 4f or On 8f. Off, the CPU takes every hit without reacting, as before. On,
the CPU's own shots that you reflect back hit it, so if you powershield one back
into it you can see how much hitstun it gives before the CPU can shoot again.
Only its own reflected shots do: your attacks still never make it react. The
CPU stays at 0% while it's on, so every hit is the same.

- **Falco.** His laser has set knockback, about 9 frames of hitstun at any
  percent. Once he can act he waits On 0f's, 4f's or 8f's frames, so On 0f's
  shine marks exactly when he could act, then shines and jumps out of it on the
  shine's first jump-cancel frame (its 4th, the Loop's first). On the ground the
  jump starts whatever comes next, a short hop laser, a combo's full hop or a
  move to his next spot. A laser that hits him in the air knocks him up and
  away, and his air shine's Loop takes a double jump (`ftCo_800CB870`), so he
  double jumps straight up out of it and lasers on the jump's first frame
  (turning first with the short hops' tilt if he faces away from you). Once
  he's falling he fastfalls (on his first falling frame: the check,
  `ftCommon_CheckFallFast`, runs before gravity), and he goes back to his
  pattern when he lands. A hit that lifts him off the ground leaves him his
  double jump (`ftCommon_8007D5D4`), but one in the air leaves his jumps as they
  were, so if he's already used it the air shine falls until it lands in the
  ground shine, which he jumps out of on its first frame. The shine reflects a
  laser back the way it always does; one that gets through and hits him starts
  it over.
- **Samus.** Her reflected super missile knocks her back (its knockback grows
  with percent, which is why it's held at 0%). Once she can act she waits On
  0f's, 4f's or 8f's frames and goes back to her missiles, firing nothing more
  in the airtime she was hit in. Nothing marks her first actionable frame.

The row's description names the CPU's shot and says what it does.
`VulnerabilityTests` run the event against the probe's Falco and Samus models,
which take hits and shine: that only the CPU's own reflected shots make it
react, that it stays at 0%, each delay before the shine and the jump on its
first frame, an air hit's double jump, laser (with a turnaround) and fastfall,
an air shine with no double jump landing first, a hit during the shine, a combo
out of the shine, and Samus's wait. The probe's double jump is
`ftCo_JumpAerial_Enter_Basic`'s, with PlFc's 0.94 multipliers and 2 jumps.
Still to check in game: that reflected lasers and missiles hit the CPU and your
attacks don't, Falco's hitstun and shine timing for each delay, a hit in the
air (the double jump out of the air shine, the laser's direction and the
fastfall), Samus's knockback and return to her pattern, the percent staying at
0, and the setting saving.

## Powershield Bubble

**Powershield Bubble** (T11, saved), under CPU Hop Peak Lines, is Off (the
default) or one of the 15 line colors, White to Lavender. Picking a color draws
a dotted circle around your powershield's reflector, behind your character and
your shield, so you can see what a shot has to touch and know when to press.
It's the same saved setting as Powershield Powershielded Laser's row, and the
[Powershield Bubble Gecko code](../slippi-gecko-codes/powershield-bubble/README.md)
draws it in gray in any match. All three use
[src/powershield_bubble.h](../src/powershield_bubble.h).
The reflector is a sphere on the shield's bone, 3/4 of the shield's size
([above](#where-the-reflector-is-and-angling-the-shield)), and the circle is
that sphere seen from the camera:

- **Before you press**, on the ground and out of shield, it's where the
  reflector would be on its first frame if you pressed now: at the shield
  bone's parent, on your body in the pose you're in, since a powershield plays
  no animation and its start zeroes the bone's translation. Its radius is PlCo's
  0.75 times the parent's scale (the model's) times the shield's scale, your
  shield size attribute times `(1 - 0.15) * health / 60 * 0.5 + 0.15`
  (`inlineB0`, PlCo `0x264`, `0x260` and `0x2D8`). The 0.5 is a hard shield's:
  a held digital L or R reads as a full press, and a light shield never
  powershields, so every reflector is a hard shield's size. A smaller shield
  has a smaller reflector, so the circle shrinks as your shield takes damage:
  0.575 of the size attribute at full health, 0.3625 at half (63% of full) and
  0.15 as it empties (26%). Yoshi's shield doesn't change size, so neither does
  his circle.
- **On the two reflect frames** it's the live reflector, from your fighter's
  reflect bubble (its bone, offset and size), so you can see where the shot
  had to be. Frame 2's has moved an eighth of the way toward the held shield.
- **Hidden** in the air (L or R there is an airdodge), in the shield's other
  states (GuardOn, Guard, GuardOff and GuardSetOff, where a press doesn't
  powershield), while you're dead or respawning, and when your reflector is on
  another bone (Fox's or Falco's shine).

Like the event's lines, the circle draws behind the fighters, so it never
covers your character: from GX link 4 (`MATCHGX_4`, `PS_BUBBLE_GX_LINK`) on
pass 0 only, with no depth test, which the match camera draws before the
fighters (link 5) and items (6) on each pass. The shield is an effect (link 7),
so it draws over the circle too, translucent, and the circle shows through it.
(It first drew over both, from the effects link's pass 2.) The dots are Double
Jump Height's, 0.5 long and one every 1.5 around (8 at least), 2 pixels wide in
the color's base shade.

`BubbleTests` check the row's values and saving, the link, pass and priority,
every vertex of the predicted circle at full, half, low and empty health
against PlCo's constants from the ISO, Yoshi's, the live reflector's circle
(which ignores the air), and that it hides in the air, in each shield state,
out of the match, for another reflector and with no model. Still to check in
game: that the circle sits on your character where lasers and missiles get
reflected (one that just touches it on a reflect frame reflects, one just
outside it hits the shield), that it shrinks with shield damage, that it moves
when you crouch, that it draws behind your character and shows through your
shield, the live circle on the reflect frames, and the color saving.

## Persistence and verification

Since T11 Laser Height's range keeps word 16's bits 14-16 for its old values
and takes word 88's bit 31 for the rest (`TMPowershieldHeight`), Laser Pattern
is word 88's bits 28-30 and Falco Position word 80's bits 0-2 (Falco Location is
whether the position is a platform), each with no version bump: their defaults
are stored as 0, and only a version 26 or later record owns them. CPU Hop Peak
Lines had no room in the record, so `TYEX` version 29 claimed score slot 18
(`0x1AB8`) as a second global word, and it's that word's bits 0-3, Off as 0.
CPU Vulnerability is its bits 4-5 and Powershield Bubble its byte 1's bits 0-3,
each Off as 0, with no version bump. See the [save map](../notes/SAVE-DATA-MEMORY-MAP.md#second-global-word-0x1ab80x1abb).

Append-only settings field 31 owns ten preferences in four new extension bytes.
`TYEX` **version 8** owns 20 bytes (`0x1AE0..0x1AF3`), up from 16. It stays within
the audited 88-byte preference area, leaving **68 bytes unallocated**. The
44-byte core, original scores and Ledgechase's slot 50 remain unchanged.
Versions 1..7 retain their preferences through migration; new bytes initialize
to Powershield defaults. Missing records read defaults without writing until an
edit. Foreign identities and unknown formats preserve persisted bytes.

Tests execute the production event, optimized relocated DAT, shared service and
all three emitted collision hooks. They check real native reflection acceptance
and rejection, both successful frames, source filtering, IASA action counts,
two-yellow/two-green hitstun and shieldstun cues at multiple animation rates,
four-frame reflection recovery, physical versus projectile shield-release cancels,
immediate actions, hitlag/pause/duplicate callbacks,
cleanup, saved settings and delay bounds. Render tests check tint priority and
native color restoration. Shield tests cover the native setup paths for all
four effects, white-flash replacement, multipart and shared materials,
alpha preservation, owner filtering and cleanup. Wider regressions cover migration, record reset and
native checksum/serialization. Real Dolphin layout and physical memory-card
save/reload remain manual checks.
