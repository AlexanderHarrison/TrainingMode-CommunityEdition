<p align="center"><img src="Logos/Training-Mode-banner.png"  alt=""  width="300"/></p>

# Training Mode - Tyro Edition

Training Mode - Tyro Edition is an augmented version of Aitch's Training Mode - Community Edition, which is an extension of UnclePunch's training modpack for Super Smash Bros. Melee. It corrects what I feel are shortcomings to the program, making improvements based solely on my personal experiences as a frequent user and what I think would be useful for my own practice. I have developed these features with the use of AI and have no plans to recreate any of my work without the use of AI, so for that reason they will not be eligible for merging into the Community Edition and should remain exclusive to this version of the program. Please do not use any work from this repository in part or whole as a contribution to Aitch's TM-CE.

I don't have my own community and I don't intend to spread this mod in a way to compete with community edition, I'm just going to continue making features that I think will be useful for myself.
So if you would like to access Aitch's original repo and discord you can go here. It is a great community and Aitch is an incredible dev:
* To download the regular Community Edition ISO, click [here](https://github.com/AlexanderHarrison/TrainingMode-CommunityEdition/releases/latest).
* Join the Community Edition [discord](https://discord.gg/2Khb8CVP7A) to discuss changes, new features, or ask for assistance.

## Development
Please read [DEVELOPMENT.md](DEVELOPMENT.md).

The Tyro version and stable game/save identity live in [version.h](version.h). Update `TM_VERSION` for a new release; keep `TM_GAME_ID` stable. Run `./build.sh --version` to see the version, game ID, and output filename.

## My Settings

<img width="740" height="606" alt="tm-te settings fixed order rearranged" src="https://github.com/user-attachments/assets/ea6c4031-5125-4923-9773-09ea5a0e6329" />

So here's what I have turned on as an aspiring fox player:

<img width="747" height="587" alt="tm-te settings pg 1" src="https://github.com/user-attachments/assets/93f3f656-36ba-43ca-abdb-62522e2b907e" /> 

- OSD Display is set to Fixed Grid, which is a display that I came up with where all of the OSDs are permanently in a fixed position at the top so you don't have to figure out which is which when they're popping up, and you can always look to the same place to see the one you're currently working on.
- Page 1, OSDs:
    - **Wavedash - Teal -** still trying to make sure that I'm getting short hops when I wavedash instead of full hops.
    - **Fastfall Timing - Blue -** as a newbie fox this is integral in my shffl practice, just trying to get my short hop nairs to fastfall, especially in eggsercise to see how well I'm fastfalling after hitlag
    - **Fighter Specific Tech - Cyan -** cyan for shine, I split it into two visible OSDs, and then a third for the spaceys (side b shorten) doesn't come up as much so I don't mind that one sharing the shine one as much. But acting out of shine is a must of course
    - **A-Smash Release - Yellow -** There are sometimes where I like JC Upsmash with the cstick and sometimes I like it with A. But I've noticed glowey frames when I put out my upsmashes so I needed to make this OSD to be sure. Going into slow-mo I saw that glow starts on frame 3, but once I made this it turned out I was really doing it more often at frame 5 or frame 4, which was a real eye opener. This is a new change but I think it's going to be a permanent mainstay for me for my run up upsmash practice.
    - **Act OoWait - Magenta -** The Act Out of Wait is crucial because it pairs with the Actionable Yellow -> Green Overlay. The overlay tells you when to go and then the act out of wait tells you how well you did at that. I'm always trying to act faster out of landing (with and without aerials) and out of wavedash back in particular.
    - **Act OoAttack - Red -** I created this one to be similar to Act OoWait, but for attacks. It'll let you see how quickly you start moving again after a smash attack, but the real reason I made it is to see how quickly you start jumping after you upthrow a character. Gotta get that tight, and it pairs extremely well with the overlay to see how well you're doing.
    - **Act OoJump - White -** This one will tell you how quickly you're putting out your aerials, trying to hit those F1 nairs, but this one is a more recent addition for me tbh. I'm not a zumper so I haven't been trying to force the f1 upair tech.
    - **OVERRIDE CPU OSDS OFF -** I don't really care about seeing when the CPUs do their actions, I don't see the use in it and it clutters the screen. So I created this override so that you only see your own actions.

<img width="903" height="742" alt="tm-te settings pg 2" src="https://github.com/user-attachments/assets/e813e7b2-9e2e-433c-8ba0-ef99eb418e0a" />

- Page 2, Overlays:
    - **Hitbox Trails Very Fast -** I think this might be the most useful setting for a new player of anything. Being able to see where moves are hitting at all times gives you a much better idea of spacing, of placing where you're hitting, and visibility into how you're making mistakes. You also notice little quirks of the game better, like when you're running around on FD upsmashing eggs in eggsercise, seeing how much narrower the running upsmash hitbox is compared to standing hitbox, and where it actually hits on the ground is so important. I could not recommend this setting more highly. I made it a global so that you can play friends locally in vs mode and every player slot has their own hitbox trail color.
    - **Missed L Cancel -** tried to make this work like the stock slippi overlay. just a classic.
    - **Run Turnaround -** this one blinks you red when you go into turnaround, I think it's just good to have the negative reinforcement similar to the missed L Cancel to remind yourself that you messed up that dashdance/whatever.
    - **Actionable Yellow>Green -** This was one of my favorite ideas, and I'm really glad I got it working. There's even slippi code in here to add it to netplay if you end up liking it. At the end of any time that you are inactionable the last two frames will be yellow, and then the first two frames you are actionable you turn green. Kind of like a drag race go signal: it's time to MOVE. And it's just a blink so you don't have to deal with the constant green overlay when your character is standing around, I feel like that didn't really help me much. This one helps you get an idea of when you need to start pushing your stick again after wavedashing and L canceling. It doesn't do hitstun though, I feel like that's a slightly different thing that shouldn't be bundled together with this, but I'll probably do that eventually too.
    - **Invincibility Overlay -** I think the biggest problem smash players have is that they can't count to 3. Internalizing how long invincibility lasts when your opponent comes off the angel platform is crucial, knowing how long before they're damageable from roll, from spotdodge, from the ledge, it's important stuff. I'm also trying to learn how yoshi's power armor works so that's baked in here, and it also covers some moves like marth+roy's counter, and ofc it covers actual invincible moves like the startup of Bowser UpB.
    - **Invincibility Stoplight -** I've been working on techchasing a lot lately, and the hardest part is figuring out what frame you need to start your attack/grab to punish the tech option, esp tech in place. There's only a narrow window to punish the vulnerable frames before they are actionable again. So This stoplight gives 4 frames of red and 4 frames of yellow so you can gauge when to start your moves.
    -  **Infinite Shields -** I suck at shield drops and I'm working on them now. Recently a friend was trying to help me out showing me in vs mode, but I'm so slow that it was driving me crazy trying to wait for my shield to regenerate so we could keep practicing. So this fixes that.
    - **Blast Zone Overlay -** Gives a nice clear line where your character is going to blow up. I think it could be useful if the camera ever tilts far enough in that direction for some reason. 
    -  **Randall Overlay -** I created this to mark where Randall is when he's behind the stage on yoshi's. I'm quite bad at knowing the timing so I want to start paying attention to it more. This setting will not work in training mode if you leave the Hazards Off setting in character select (and the timer counts up instead of down in training lab anyway so it's less useful), but it works great in vs mode so that's why I made it a global.
    -  **Randall Timer Minimap -** A friend suggested that instead of just the randall overlay I color the timer to show when randall was visible. Instead I came up with this whole minimap so I can see all the time. Works when there's no randall too so you can always be internalizing where randall is and how they're moving around the map.
    -  **Don't Reset Timers -** When a savestate loads it resets the timer back to whatever time it was on when the savestate was made. That could be helpful if you're trying to time a sequence out, so I wanted it to still be accessible. But I prefer to see how long I have been playing so that I can keep track of how long I'm practicing things, and makes it easy to know when to switch sides so my practice is balanced.
    -  **Disable Dev Debug Menu -** I have noticed there are some really important times where you need to shield before grabbing, like full-run -> crouch -> shield -> grab. Trying to grab with shield and grab more often, but it annoyingly opens that little blue menu over the game. That doesn't need to be there all the time so I made this setting to turn it off so it would stop pulsing on and off while I was practicing in grabs-ercise.

<img width="745" height="611" alt="tm-te settings pg 3" src="https://github.com/user-attachments/assets/6f6c1bb3-7118-4c61-8ace-60afbc2a2920" />

- Page 3, OSD Positions
    - I like a little gap on row 2 in the middle so that event-specific OSDs can go there.
    - I like the wavedash underneath because I can check it easier when I'm scooting around.

So hopefully that gives you a better idea of how I practice! 
Right now my favorite events are infinite mode Eggsercise and the Ledgedash training events. But I've done a ton of ledgedashing without much refresh practice, so I put a ton of effort into making the Under Fire event more fun so I could practice ledge refreshes instead of my fake double jump ones and help my edge play.

## BUGS/FEATURES TO INVESTIGATE WORKING IN T12
- I want to try a hop lines overlay that only shows the height for the drift distance from the platform level. so for example the top platform should only display the highest full hop lines to the left and right above the top platform where it is possible to drift with your jump. Additionally we can make the base of the stage more specific when there are lips and ramps so we can do more custom fitting lines for FoD, Pokemon, and the transformations.
- replace actual size targets in target practice event with game assets? can you do that with the smaller one too?
- make samus be able to do target practice with fully charged shots
- v-cancel practice event and overlay
- make powershield dotted line a global setting for you and for opponents? not sure if it's necessary
- make powershield event have a better menu to select the different types of lasers, missiles, etc.
- expand powershield event to include peach turnips, fox laser, link bombs+boomerangs+arrows, young link bombs boomerangs arrows, SAMUS CHARGE SHOT, dr mario pills, sheik single needle, yoshi eggs?, ICs ice cube, luigi fireball, pikachu thundershock (aerial and grounded), pk fire, game and watch food, mewtwo charge shot, would it be crazy to do like puff side b?
- A new shield setting that isn't Infinite, but not normal either - it should be called something like "Instant Refresh." The shield should still degrade as they normally would both from being attacked and from time held up. (include in the help section for attack on shield whether the shields deteriorate due to time while in hitlag.) And the setting should be a global setting but should let you select a few frame settings for a number of frames Without Being Hit (after being hit by the player, the number of frames after hitlag ends) before the shield recharges back to full. Settings should be like Off, 0f, 15f, 30f, 60f, 90f, 120f, 150f, 180f
- an event that teaches you how to crouch cancel better. like similar to how the grab escape event tells you all about how you can mash out, this one should give you some info about when you Can cc, what it does, how long it's effective and what makes it stop working. overlay shows you the hit trajectory better so you can see how it gets reduced/why it stops working.
- watched a "where are the 5 gods now" video on youtube where PPMD was talking about unclepunch and how sometimes there aren't the events you want to play. So on stream I asked him what kind of events he'd want. He was signing off for the day so it was a quick thought but they were the following (https://www.twitch.tv/ppmd/clip/StrangeScaryLegTakeNRG-SzxECPd1sGiPar_X):
    - make one for edgetrapping, where someone does like a conventional option from the ledge and you punish it. and then you could have a harder variation where they do a mixup, and you could have it be like a toggle, or you could have it toggle between options
        - this seems like it's covered by my ledgechase training, but maybe I could improve the variations on it.
    - make one where you juggle. and people get down on different stages in different ways.
    - make one where you have to start a combo and then follow up with one to two moves. 
- for powershielding event make it so the falco mixed in dair approaches when they get close range laser shots confirms
- expand Powershield Training's CPU Vulnerability so that you can punish the CPU after a successful powershield
- Powershield Powershielded Laser, past the simple version:
    - movement settings: the CPU walking, dashing or hopping around between lasers instead of standing still, and spacing presets for you
    - saved settings, so Your Side and the other OSD rows stick (Strict Powershield OSD already does)
    - skip the character select and boot straight into the match (needs new scene flow code)
    - let the CPU powershield lasers that come in while it's still letting go of its last shield (a double laser's second shot gets through now)
    - a rally counter: how many times in a row the laser came back, with a session best
    - Change Stage, and Fox as an option for you
- a training event where you sdi up out of jab reset
- some kind of pivot fsmash OSD or training event
- cpu that attacks you on ledgedash practice. it should always default to off/whatever your previously used was, and only be able to change from the menu.
- grabsercise setting to change the leniency for resetting (currently at 30 frames after they become active, maybe let user go all the way down to 0 or up to more)
- need info in the escape ics handoff event about whether you can escape while they have the nana sidetilt and if so how to do it. Maybe add a wobbling mode where they perfectly just pummel side tilt and you can practice mashing and it will show you when you've reached enough inputs to break free
- "smart" DI??
- More Escape ICs Grab handoffs: the back throw regrab ("pitching"), the down air and forward air regrabs, Popo alone, and ledge handoffs. The down throw handoff and every handoff's escape hint are in since T11. See [what the rest would take](notes/ESCAPE-EVENTS-RESEARCH.md#what-the-other-handoffs-would-take)
- add an edgeguarding distance for edgeguarding event where the cpu gets knocked from the edge of the stage as if they just got fox shined. practicing punishing that distance in particular would be extremely helpful. and seeing the hitstun
- add the 2/3 ring and level tick to the rest of the up-b overlay gecko codes. Fox's and Falco's have them, but Sheik, Zelda, Mewtwo, Pikachu and Pichu still draw the offstage half in both the event and their codes. Add them to `UNDER_STAGE` in scripts/upb_overlay_numbers.py. Before giving the rest the 2/3 ring: Sheik's travel only checks for the ledge in the direction she faces, and aiming up and out from under the stage turns her to face away from it
- punish roll event?
- MORE DOUBLES!! WHAT CAN I DO TO PRACTICE DOUBLES
- a teammates option for Threat Range Lines, for doubles: Threat Lines (You) and (Opps) can't tell your teammate from an opponent. Considered replacing You and Opponents with Allies and Opponents, but decided it would be a bad idea: it would save a single bit of memory, but would make it worse when you only want to see your own.
- Gecko codes that match your line colors: the Threat Range Lines, Hop Peak Lines and Double Jump Height Gecko codes run in vanilla Melee, without Training Mode's settings, so they always draw the default colors. A color option for each line in their build scripts, or their color table on its own code line so you can edit its hex, would let them match the colors you picked in Global Settings.
- a doubles event where you try to shoot or get hit by a falco laser to recover
- teams shield pressure practice event?
- edge cancelling moves event, with overlays on platforms where you need to hit, different overlays for every character with gecko codes
- expand up b sweetspot event to include differences for wallriding
- sdi practice where you're trying to get out of like falcon nair
- double jump sweet spot event (really good for luigi where you have to do like a reverse double jump in a specific spot)
- new objects in eggsercise. practice hitting in other spots other than on the floor
- expand the edgeguarding event, i want at least doc and game and watch if I didn't already do doc. get some more in there like dk and all the mid tiers
- test pikachu's recovery in both the up b sweet spot event and the recovery event. It might be too much for me to try to build out as a non-pika player, but would be nice to expand
- set up the Training Lab settings to save now that we have the memory available to use. XX Actually, there are about 100 settings in Training Lab, and so that would take 100 bytes, but we only have 52 remaining. We can either start cannibalizing the event high scores or leave as is. (T11: the high-score audit freed 21 unused slots, 84 bytes, the event name colors took 32 of them and the global flags word 4, leaving 48. See [the save map](notes/SAVE-DATA-MEMORY-MAP.md#free-score-slots).)
- Similar Actionable X>Green for hitstun ending?
- change name of low laser puff practice to frozen puff (low laser?) practice
- Under Fire split high score between left and right side?? Idt you can have 2 ko high scores though. 
- Edgeguard Training Beta Changes:
    - Luigi feels like they reset a little early

- hints section of grabs-ercise where you talk about different ways you can grab like how you can shield grab (L+A) out of crouch instead of waiting out the standup animation to push Z. 
- Favorited events: a new page on the Event Select Screen that lists only the events you've favorited, and favorited events fill in the little circle icon next to each event in the list, which is always empty now. Maybe Z + down favorites or unfavorites the highlighted event (Z + left/right already pick its name color, and up/down still scroll while Z is held), shown next to the R = Help (Z + D-pad = Event Color) tip or in the description box while Z is held. It'd fit in the save: one bit per event, 64 bits for all 64 event color slots, is 2 of the 12 free score slots (8 of the 48 bytes) ([the save map](notes/SAVE-DATA-MEMORY-MAP.md#free-score-slots)).

## Tyro branch changelog

This section summarizes implemented Tyro-specific changes, newest version first. Keep one concise bullet per major feature within each version, updating that bullet for related adjustments. Changes to an earlier feature may receive a new bullet in a later version. Proposed changes stay in the relevant [OSD investigation](notes/OSD-GLOBAL-SETTINGS-INVESTIGATION.md) or [Training Lab menu investigation](notes/TRAINING-LAB-MENU-INVESTIGATION.md) until implemented.

### T11 (V1.4.1T11) - *2026-11-23 - 2026-12-14*

- **New events**
    - **Passing Practice Co-op (Beta)** (Doubles): you and a second player on one team pass the enemy CPU back and forth. It hangs in the air until one of you hits it. It's for practicing passes with a real teammate instead of a CPU.
        - Its VS team select keeps both humans on one team and the CPU on the other, and shares the Doubles events' saved teams.
        - Under the match timer: the team's **Passes** this volley (each hit by the player who didn't touch it last). At the bottom of the screen, on one row in white, so it doesn't look like a controller port's color: a session best for each percent mode and **Team Kills** (a KO before the volley ends is a kill for whoever touched the enemy last). Each player's passes and kills are just under the stock icons, the lower port's on the left and the higher port's on the right, like the controller ports, so the scores don't take over the middle of the screen.
        - Pick the enemy's percent (**Frozen %** or **Rising %**), **Reset If Hitstun Ends** and the distance (all Passing Practice CPU Partner's saved settings), which side the lower port starts on, each player's facing, where the enemy hangs (**Enemy Spot**, **Enemy Height**) and **Friendly Fire** (on by default, as in doubles). Either player's D-pad sets their own side (left/right) and facing (down).
    - **Powershield Powershielded Laser** (Character-specific Tech, Falco only): shoot a laser and the CPU powershields it back at you, so you can practice powershielding your own laser coming back. Gotta do something for the falcbros to get into 20XX.
        - It's on Final Destination with you and Marth across from each other. The character select only has Falco for you and Marth locked in as the CPU, and **Change Characters** in the pause menu changes your costume or the CPU (anyone but Ice Climbers and Yoshi).
        - **Your Side** switches which side you and the CPU start on, and D-pad left or right picks it without the pause menu, as in Powershield Training.
        - Powershield Training's **Act out of Laser** and **Powershield** OSDs and its **Laser Recovery Cue**, for you, and its **Strict Powershield OSD** and **Powershield Bubble** (Gray by default) settings, each the same saved setting in both events, so the bubble's color you pick in one shows up in the other. Nothing else is saved yet.
        - The CPU powershields a laser from any range, even one you fire point blank or from on top of it, since it reacts on the frame the laser comes out. It only powershields from standing, so a laser that gets there while it's still letting go of its last shield gets through (not tested in Dolphin yet).
- **Globals and all events**
    - **Event name colors** (saved): on the Event Select Screen, hold Z and press left or right on the D-pad or stick to change the highlighted event's name color, so you can recognize events in the list at a glance. There are 16 choices: Default (the screen's usual colors) and the OSD colors, White to Lavender. While Z is held, the description box names the highlighted event's color. A tip above R = Help (Z + D-pad = Event Color) shows how. Each event keeps its color on its own page and on All Events.
    - **C-stick pages the Event Select Screen**, since it only tilted the screen there before: left and right turn the page like the D-pad and stick, and up and down move the event list a whole screen (nine events), so the next nine come into view with the cursor on the same row. At either end of a list it stops on the first or last screen, and the cursor moves nine events or to the first or last one. Holding it repeats like the stick, and the screen no longer tilts there.
    - **Gray** replaces **Gold** in the OSD colors, because Gold was nearly halfway between Yellow and Orange. It's in every list of them: the Global OSDs page, Training Lab, the event name colors and Target Practice's line colors. Anything saved as Gold is now Gray, and older Tyro builds show Gray as Gold.
    - **C-stick and D-pad in event menus:** C-stick and D-pad left and right change a number setting by 10, so a percent like Grabs-ercise's CPU Percent Max doesn't take dozens of presses; the D-pad does it too because it felt more intuitive than the C-stick alone. The control stick still changes it by 1, and settings with named choices or on/off still change one at a time. It stops at the setting's lowest and highest values, and holding it repeats the same way the stick does. Training Lab's menu has it too.
    - **Fixed Grid**'s bottom row (row 6) moved down below the stage, level with the percent display, because it covered characters standing on zoomed-out stages like Battlefield and Dream Land. It can overlap a percent a little, but it fits between them when there are two players. Rows 1–5 didn't move.
    - **Fixed Grid OSD Positions** shows cells as `r1 c1` instead of `R1 C1`, so the row and column letters don't stand out more than the numbers, which made them confusing to read.
    - **Fixed Grid OSD Positions:** OSDs on Auto fill the earliest free cells in the top two rows, around the ones you placed, instead of starting after your last placed OSD, which sent an Auto OSD to page 2 even with empty cells left on page 1. A cell placed for an OSD that's off stays blank, so turning one on or off still doesn't move the others.
    - **Hitbox Trails See-Thru** (saved): a new row on the Global Overlays & Gameplay page, under Hitbox Trails Very Fast and Instant, that draws whichever of them is on a little under half as opaque, so you can still see the characters clearly through a pile of hitboxes like Fox's drill. It's a modifier you leave on or off: it doesn't change which trail is on, and it stays on while both trails are off. In Training Lab, the global trail rows moved to their own **Hitbox Trails** menu inside Global Visuals & Shields. Older Tyro builds show the trails as opaque.
    - **Hitbox Trails Behind** (saved): a new row under Hitbox Trails See-Thru that draws whichever global trail is on behind the fighters and items instead of over them, so you can see the move itself with its trail around it. Like See-Thru, it doesn't change which trail is on and stays on while both trails are off, it works with or without See-Thru, and an event's own trails still draw over the characters. Training Lab has it in its Hitbox Trails menu too, and [Slippi Gecko codes](slippi-gecko-codes/hitbox-trails/README.md) draw Very Fast or Instant behind them in any match, see-through or not (not tested in Dolphin yet).
    - **Line colors** (saved): a legend in the bottom-right corner of the Global Overlays & Gameplay page picks the color of the **Double Jump**, **Full Hop**, **Short Hop**, **Dash**, **Wavedash** and **Drop-Through Lines**, each row written in its color (A and B step through the 15 OSD colors). Each is that line's color everywhere: the Threat Range Lines on the floors and Target Practice's and Grabs-ercise's Hop Peak Lines and Double Jump Height in the air, so a hop's range on the floor and its peak read as one. Full Hop and Short Hop are the same settings as the events' hop line colors, so changing one in either place changes both. How they're drawn tells them apart in one color: solid on the floors, dashed at a hop's peak and dotted at a double jump's. By default the full hop is gray, the short hop sky blue, the dash teal, the wavedash lavender, the platform drop blue and the double jump red: gray doesn't grab much attention and sky blue goes well with it, blue for the drop goes with the short hop's sky blue, and teal and lavender are easy to see without pulling your eye. Training Lab's Global Settings doesn't have them, and the Gecko codes always draw the defaults (not tested in Dolphin yet).
    - **Global Overlays & Gameplay** keeps each section in one column, with the column break counting as the gap between sections, so no section is split between the columns. The character overlays (now with Hitbox Trails See-Thru and Behind, both Threat Lines rows, Hop Peak Lines (You) and Up-B Overlay (You)), Infinite Shields and Full Charge B Moves fill the left column, and the stage overlays, Don't Reset Timers and Disable Dev Debug Menu moved to the right column.
    - **Hitbox Trails:** new [Slippi Gecko codes](slippi-gecko-codes/hitbox-trails/README.md) draw Very Fast or Instant trails (just the hitboxes that are out, no trail), each also translucent like Hitbox Trails See-Thru, behind the fighters and items like Hitbox Trails Behind, or both, one code for every combination of those settings, in any match, netplay and replays included, so you can keep seeing where moves hit outside Training Mode. They use the same port colors, gray CPUs and damage shades, and Slippi's rollbacks don't double up the trail. Enable only one of the eight. Each file name starts with the trail's speed, then `-behind` for the ones behind the fighters, then `-translucent` for the translucent ones, in case more speeds are added (not tested in Dolphin yet).
    - **Air Dodge Ledge Lines:** a new [Slippi Gecko code](slippi-gecko-codes/airdodge-ledge-lines/README.md) for every character, so you can see whether it's too late to air dodge back to the ledge. Off both ledges of each legal stage, a red dotted line marks how high your feet have to be when you air dodge to still grab the ledge, and a green one how high to also fast fall as soon as you can. They're your character's lines (online, only yours), worked out from its live attributes, and its README lists every character's. It isn't in an event yet (not tested in Dolphin yet).
    - **Powershield Bubble:** a new [Slippi Gecko code](slippi-gecko-codes/powershield-bubble/README.md) that draws Powershield Training's Powershield Bubble in gray in any match, netplay and replays included, so you can keep seeing where a powershield would reflect outside Training Mode: a dotted circle behind your character, 3/4 of your shield's size, shrinking as your shield takes damage, then around the real reflector on its two frames. Online it's only yours; offline, every human's (not tested in Dolphin yet).
    - **Threat Range Lines** (saved): two new global settings, on the Global Overlays & Gameplay page under Invincibility Stoplight and in Training Lab's Global Settings, that draw lines on the floors around a fighter for how far it can move in one burst, so you can see the space each character threatens. **Threat Lines (You)** draws them for human players and **Threat Lines (Opps)** for everyone else, since lines for several fighters are hard to tell apart where they cross: seeing just yours shows how you want to approach, and seeing your opponent's is for footsies. [Slippi Gecko codes](slippi-gecko-codes/threat-range-lines/README.md) for yours, your opponents' and everyone's draw the same lines in any match, netplay and replays included (online, yours is only the local player's). Teal is a dash, sky blue a short hop and gray a full hop out of a dash (on its earliest frame with the most speed: dash frame 2, or 4 for Captain Falcon and 3 for Ganondorf), and blue a drop through the platform you're standing on, each reaching that far in front and behind. Each hop's line runs from its shortest landing (fast falling right away and holding back) to its farthest, with a short tick down where it starts and a taller one up where it ends, so you can see where overlapping ranges start and stop. Every floor in reach gets its own lines, read live from the stage: the dash on yours, the hops on every floor they can land on, and the drop on the floors below your platform. A hop can't fall through a platform, so the floor under one shows its lines only past the platform's edges. That replaced one set of lines that moved to whatever floor was under you, which flickered as you moved over and under the platforms. The lines stay put while you're in the air, and after you land they wait until you can act again, so you can see how far across them a wavedash slides. In a dash the teal line stays where the dash started and eats its front half as you go, but keeps the back half, since you can still dash back, and it's drawn over the other lines so you can always see it. The short hop, full hop and a lavender wavedash follow you in front instead, at the dash's speed, since held at the dash's start they got eaten too, and a jump late in the dash landed way past them. Once you're in a full run they switch to what you can do out of the run at the speed you have, and follow you, in front only, since the dash's lines only got erased behind you as you ran: sky blue a short hop and lavender a wavedash at the shallowest angle (on your own floor), each from as far back as it can land to as far forward. A run doesn't show a double jump line, since it wasn't needed there. Getting hit or teching hides them until you're on the ground again. Every line has a black outline, so it stands out whatever its color, on bright stages like Dream Land and dark ones like Battlefield. Every color is one of the new line colors, so the hops match the Hop Peak Lines. [The doc](docs/THREAT-RANGE-LINES.md) lists every character's ranges (not tested in Dolphin yet).
    - **Hop Peak Lines (You)** and **Up-B Overlay (You)** (saved): two new global settings, on the Global Overlays & Gameplay page under the Threat Lines rows and in Training Lab's Global Settings, that draw Target Practice's and Grabs-ercise's Hop Peak Lines and Edgeguard's Player Up-B Overlay for your character in any match on the legal stages, VS mode and the Lab included, so you can see your hop heights and up-B sweetspots outside those events. With more than one human player, each gets their own, the way each gets their own OSDs. Both draw behind the fighters and items. In Target Practice, Grabs-ercise and Edgeguard, turning one on shows the event's own, as its row does.
    - **Full Charge B Moves** (saved): a new global setting under Infinite Shields, on the Global Overlays & Gameplay page and in Training Lab's Global Visuals & Shields, that makes every charge move come out fully charged for everyone, you and the CPUs, so you can use them over and over without charging them first. Samus's Charge Shot, Donkey Kong's Giant Punch, Mewtwo's Shadow Ball and Sheik's Needles are always full. Marth's Shield Breaker, Roy's Flare Blade, Luigi's Green Missile, Pikachu's and Pichu's Skull Bash, Jigglypuff's Rollout and Link's and Young Link's arrows come out full even if you just tap B. Ness's PK Flash and Zelda's Din's Fire still travel while you hold B, but they explode full size wherever they go off. Kirby gets the full charge on the moves he copies too (not tested in Dolphin yet).
    - **Act OoAttack** now reports after a missed grab, labeled `Grab`, `Running grab` or `Boost grab`, so you can see how quickly you act out of one. A boost grab is a running grab out of a dash attack, so it's timed the same way. Like a throw, it only counts as Act OoAttack, not Act OoWait, and a grab that catches someone reports nothing.
    - **Actionable Yellow>Green** now covers missed grabs, since you can't act out of one until its animation ends: a standing grab (shield and jump-cancel grabs too), running grab or boost grab goes yellow for its last two frames and green when you're back in Wait. Its [Slippi Gecko code](slippi-gecko-codes/actionable/README.md) (v2) does too, and now covers grab releases like the Training Mode overlay has since T10.
    - **Boost Grab OSD** now reports a missed boost grab too, since before a grab that came too late showed nothing: pressing grab (or shield) during a dash attack after the boost grab window has closed shows `FAIL` and the frame you pressed it on in red, like Jump Out Of Shine's `FAIL`. Its colors follow which frame boost grabs best, from testing with several characters: 3f is cyan, 2f green and 1f yellow, and from 4f on the window has closed (not tested in Dolphin yet).
- **Event changes**
    - **Escape ICs Grab**
        - Renamed Escape ICs Grab (Beta), from Escape IC Grab (Beta). It has handoffs now, but it's still in beta: they don't feel right yet.
        - New **Handoff** setting (saved). **Down Throw** has the Ice Climbers hand you off: Popo down throws as soon as he has you, and Nana, standing on top of him, regrabs you the frame you're released. Then she holds you the way her CPU AI does: she pummels first about half the time, then throws you up, down, forward or back at random, or toward the ledge if she's close to it. Her down throw hands you back to Popo, and the chain goes on. **None** is the old hold.
        - New **Handoff Precision** setting (saved, under Handoff), so the Ice Climbers can hand you off like a player instead of frame perfectly every time. **Perfect** (the default) is the old timing. **Tight**, **Human** and **Sloppy** have Popo down throw up to 2, 4 or 8 frames late and each regrab come up to 1, 3 or 5 frames late, at random. A regrab that comes after your regrab window misses, and DI changes how long that window is, so DIing the way Escape DI points makes more of them miss.
        - The Handoff row describes how to escape the chosen handoff. **Help** has new rows on handoffs, DI, Handoff Precision, Nana's grab, and how to get out of each of the Ice Climbers' regrabs: the down air and forward air regrabs, the back throw regrab, Popo alone, the ledge, and wobbling.
        - With a handoff on, the HUD shows how many times you were regrabbed and how you got out: by mashing, a missed regrab, or Nana's throw. **Session Bests** only count None. Once you've mashed enough during a pummel, the Mash count turns green and stops counting, since you get out as the pummel's flinch ends and mashing after that doesn't help.
        - New **Escape DI** setting (saved, Off by default): while you're thrown, an arrow on you shows which way to hold the control stick for the DI that gets you away, so you can learn each throw's DI. It points straight across the throw, away from the Ice Climbers, except on a down throw for Marth, Luigi, Mewtwo, Captain Falcon, Ganondorf and Bowser, which Nicki's data sheet finds harder to regrab DI'd in. It's yellow, green while you hold it, and after the throw lets go it stays green or red for whether you got the DI. There's no C-stick arrow: the C-stick does nothing on a throw, since it only adds ASDI as hitlag ends and a throw has none, and **Help** says so.
        - **Help** has two new rows on which release gets you acting sooner, next to the rows on how to get each one. Popo can't act for 30 frames after you're out either way, so a ground release is even, and you act on your feet with every option. An air release acts on that same frame, but only in the air, so the ground release is better for almost everyone. Fox and Falco fall fast enough to land first: Fox can act about 10 frames before Popo, and Falco a few.
    - **Grab Punish Practice**
        - New **Mash Out Release** setting (saved, under CPU Mashing), so you can practice punishing an enemy that pops out into the air, not just one sliding back on the ground. **Ground** is the old release. **Air** has the enemy mash X and Y instead of A and B (or hold up as it gets out, with No Mash), so it pops up and back. **Random** picks one each attempt. The hold times don't change, and the release countdown follows the air release, including a Fox or Falco that lands before it can act.
        - The next attempt comes the way Grabs-ercise's **Success Criteria: Hit** brings its CPU back, so it feels snappier: once the enemy can act after your punish (or after it gets out), it pulses red, and half a second later the next attempt starts. Your hit or grab stops that, so a combo can go on, and a knockdown waits until the enemy is lying there, where it could get up. A KO, a launch off the top, or the enemy 40 units past the stage's sides or below it starts the next attempt at once. It used to wait for the enemy to be out of hitstun for three quarters of a second, never less than a second after the result, or a second after a KO.
    - **Grabs-ercise**
        - New **Spotdodge** choice for **Standing CPU**: a CPU that doesn't move spotdodges over and over, starting each one the frame the last ends, so you can practice timing a grab for the end of a spotdodge. The menu now lists **Random**, **Stand**, **Spotdodge**, **Shield**, and Random (which timed runs always use) picks one of the three. Your saved choice carries over.
        - New DI settings (saved) for **Success Criteria: Hit**, the Training Lab's. **CPU DI** sets how the CPU DIs your throw and every hit: **Inwards** or **Outwards** holds the stick at right angles to the launch, toward or away from you; **Random** picks one of those or none each time; **Natural** holds the stick all the way in one of the 8 directions, but never down the first time after the CPU appears; **Ambiguous Only** DIs just enough to land nearly on top of you, barely behind you (or as close as DI can get it), and **Ambiguous Mixup** does that or no DI half the time each, landing in front of you, so you can practice reading which side the CPU comes down on; **None** is the old no-DI CPU. **Smash DI Amount** (0 to 7) and **Smash DI Direction** have it Smash DI each hit (Auto follows CPU DI), and **ASDI** sets its C-stick ASDI.
        - New **CPU Mashing** setting for **Success Criteria: Hit**, Grab Punish's: the CPU mashes out of your grab at Grab Punish's rates (Light 10 to Inhuman 50 inputs a second, or No Mash) and hold times, so you have to throw before it breaks free. It's the same saved setting as Grab Punish's **CPU Mashing**, so changing it in one event changes it in both. A CPU that breaks free, or that your grab runs out on, is no longer juggled, because hits after the release counted without a throw. It comes back somewhere else when the release ends, unless you regrab it first.
        - In **Success Criteria: Hit**, once the CPU can act again after your throw, a hit, or its tech or getup, it pulses red like the Missed L Cancel overlay and comes back somewhere else half a second later. CPUs were sometimes hanging in the air too long, because the juggle waited for them to land. New **Late Frames OSD** (saved, On by default) shows how many frames late you are under the match timer.
        - In **Success Criteria: Hit**, a thrown CPU can go 40 units past the stage's sides or below it before it comes back, like a smaller blast zone, instead of 10. Throws that send it past the ledge couldn't be followed up off the stage, because it came back almost as soon as it left.
        - **CPU Percent** is now a range: **CPU Percent Min** and **CPU Percent Max** (saved, 0% to 256%, default 0% to 120%). Each time the CPU appears it's at a random percent between them, both included, so setting both the same gives one percent. Moving one past the other moves the other with it. Your old setting carries over: Random becomes 0% to 120%, and a fixed percent becomes Min and Max both.
        - New **Jump Lines** submenu with Target Practice's **Hop Peak Lines**, line colors and **Double Jump Height**, for every character, so you can see how high your short hop, full hop and double jump take you. The lines mark the top of your character at each jump's peak (Fox and Falco keep their laser lines, and Samus's mark where her super missile flies if she fires it at the peak, the highest it can go), with a faded dotted line on top for the highest your double jump can take you, from a full hop off the highest floor. Kirby and Jigglypuff get five of those, one for each jump in the air, each from the last one's peak, and each sparser than the last: dots, then pairs, threes, fours and fives, so you can tell which jump a line is for. Fighters and items draw over the lines, so they don't cover the characters. The double jump line follows you while you have the jump and, once you use it, stays at its peak in a darker red until you land, so you can see how high you placed your jump. Kirby and Jigglypuff keep their last jump used held dark, in that jump's dots, with their next jump's line still following you beside it, so theirs show where they placed each jump too. They're the same saved settings as Target Practice's, so changing them in one event changes them in both. See [Jump Lines](docs/JUMP-LINES.md). Slippi Gecko codes draw the [hop lines](slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) (on the legal stages, in the default colors) and the [double jump line](slippi-gecko-codes/double-jump-height/README.md) for the whole cast in any match, netplay included, so you can keep checking your jumps' heights outside Training Mode. They're only drawn for human players, and online only for you (not tested in Dolphin yet). There's also a [Hop Peak Lines code for each character](slippi-gecko-codes/hop-peak-lines/README.md), like Fox's and Falco's: each draws its character's lines whenever it's in the match, a CPU or your opponent included, so you can add just the characters you want, or see an opponent's hops.
    - **Edgeguard Training**
        - The **Player** and **CPU Up-B Overlays** draw Up-B Sweetspot's knockback ring for Fox and Falco too, with the regular ring faded to a faint line under it. During a launched CPU's hitstun, it shows where it can still sweetspot from. Fox's and Falco's rings also get Up-B Sweetspot's faint red gap fill.
        - New **Half Zoomed Out** choice for **Camera**, between **Normal** and **Zoomed Out**, for seeing farther offstage without zooming all the way out to the blast zone. It widens the view half as much as Zoomed Out and always shows halfway down to the bottom blast zone. A saved Zoomed Out stays Zoomed Out.
    - **Eggs-ercise:** your percent is now the egg's health, so you can see how much damage is left before it breaks and the next egg appears. It counts down as you hit the egg and follows Free Practice's **Egg Damage Threshold**.
    - **Ledgegrab Speedrun:** a clock in the bottom left shows how long you've been practicing, not counting the pause menu, like Techchase's. It keeps running through Change Stage.
    - **Low Laser Puff Practice:** **Lowest Laser Lines** draw behind Puff and you now, still over the stage, so the lines don't cover the characters.
    - **Passing Practice CPU Partner**
        - Renamed from Passing Practice, so it sits next to Passing Practice Co-op in **All Events (Alphabetized)**.
        - Your teammate goes for more of your passes, because it sometimes stood still when the enemy came into its area. Whose pass it is gets decided when you hit the enemy, so following your pass no longer calls your teammate off. A weak pass that comes down short of halfway is your teammate's too if your hit sent it their way and it lands in their area, while an up tilt into your own back air stays yours. After a plain landing, your teammate can move again as soon as its landing lag ends, instead of waiting out the whole landing. It keeps running toward a pass that's far off, instead of stopping after every dash (not tested in Dolphin yet).
        - Your teammate uses its aerial off the stage too, because it couldn't before: it jumps off for a pass that falls past the ledge, even under the stage, and turns around to chase one going past it. It swings at passes falling to the corner of the stage, because it walked toward the ledge and sometimes jumped off without swinging: it runs until it's just far enough from the ledge to stop at the edge, and in the air it goes for a hit past the ledge, and swings at a pass going by or one it can only nearly reach. After an aerial off the stage it tries to get back on the way Edgeguard's CPU recovers, even if that means it dies, drifting out from under the stage first (not tested in Dolphin yet).
        - **Session Best** and **Previous** moved to one row at the bottom of the screen, like Passing Practice Co-op's team row, and are white instead of yellow, so they don't look like a controller port's color. **Hits** stays under the match timer.
    - **Powershield Training** ([details](docs/POWERSHIELD-TRAINING.md))
        - The CPU can be **Samus** as well as Falco, so you can practice powershielding super missiles too. She short hops and fires a super missile on the way down, at a **Missile Height** between the Min and Max you pick (Very Low to High). New **Samus Pattern** setting (saved): **Platform** has her platform cancel up to a side platform, drop through it and fire another on the way down, at that height; **Random** mixes it with short hops. The platform cancel is how Samus players fire faster from under a platform: she hops with a rising missile and lands on the platform after it's out, with no landing lag (a short hop super missile on Stadium and Yoshi's, a short hop homing missile on Battlefield and a full hop homing missile on Dream Land). On Battlefield and Dream Land she fastfalls the drop into a low super missile. The research is in [the event's doc](docs/POWERSHIELD-TRAINING.md#the-platform-cancel) and the in-game Help. Final Destination has no platforms, so there it's short hops only.
        - It now has a character select for the CPU (Falco or Samus, starting on Falco) and a stage select for the six legal stages. **Change Characters** and **Change Stage** in the pause menu restart without going back through them. Any other stage, which the stage select's Random can pick, restarts on Final Destination, the event's old stage, instead of Battlefield like the other events.
        - **Laser Height** is now a range: **Min Laser Height** and **Max Laser Height** (saved; Missile Height for Samus). Each laser picks a height between them, both included, so setting both the same gives one height. Moving one past the other moves the other with it. Your old setting carries over: Random becomes Very Low to High, and one height becomes Min and Max both. Random used to never shoot Very Low.
        - New **Laser Pattern** setting (saved, Falco only): **Short Hop** is the old single laser, and **Hi-Hi-Low**, **High-MedHigh**, **High-Medium** and **High-Low** are Target Practice's full hop combos, so you can practice shielding the low laser after the high ones fly over. Falco fastfalls after Hi-Hi-Low's second laser and after High-Medium's and High-Low's first, so the low ones come in low. **All Combos** mixes the four, and **Random** mixes them with short hops. A full hop under a platform would land on it and lose its last laser, so Falco drifts out from under the platform first, or short hops when he can't.
        - **Act out of Laser** (Act out of Missile for Samus) shows a second number after a powershield, **#f (#f)** over **Powershield (s)**: the same action counted from when a regular shield hit by that shot would have let you act, after its hitlag and shieldstun. You can act right away after a powershield, but you can't count on always getting one, so you should aim to act out of the regular shieldstun's timing. For Falco's laser on a hard shield, a powershield's 7f is (1f). There's no (0f), since you act on frame 1, not frame 0: the frame before (1f) is (-1f). The readout's color follows the (s) number too, Lavender if you acted before the regular shieldstun would have let you. New **Strict Powershield OSD** setting (saved, Off by default, shared with Powershield Powershielded Laser): turn it on to color it by the frame from the powershield instead, if you want to be held to acting out of the powershield itself. The Event OSDs row's description explains the parentheses.
        - New **Falco Location** (Ground or Platforms) and **Falco Position** settings (saved) pick where Falco starts: Far Right, Right (the old spot), Center Right, Center or Center Left on the ground, or the Right, Top or Left platform. They mirror with Direction. Press A on Falco Position to put Falco back at his spot without moving you. On Platforms, you start on the side platform away from him, since his lasers fly flat over the ground. Approaching and Retreating hop him toward you or away from platform to platform, through the top platform (or the ground on Pokémon Stadium), with a laser each hop at your Laser Height over the platform he lands on. Final Destination has no platforms, so there he stays on the ground.
        - New **CPU Hop Peak Lines** setting (saved, Off by default): pick a color and it draws the CPU's short hop and full hop lines over each floor, where Falco's lasers or Samus's super missiles fly when shot at each hop's peak, and a dash-dotted line at the lowest laser or missile it can shoot, so you can see the heights the CPU's shots come in at. They're in the one color you pick, so they stand apart from your own Hop Peak Lines (You), and they draw behind the fighters (not tested in Dolphin yet).
        - New **CPU Vulnerability** setting (saved, Off by default): **On 0f**, **On 4f** and **On 8f** let the CPU's own shots hit it when you reflect them back, so you can see how much hitstun a powershielded shot gives before it can shoot again. It stays at 0%, and your attacks still don't make it flinch. Once Falco can act he waits that many frames, then shines (so On 0f shows exactly when he can act) and jumps out of the shine into his next laser as soon as he can. Hit in the air, he fastfalls instead once he's waited, and shines as soon as he's landed, instead of shining in the air and falling slowly until he lands. Samus is knocked back by her missile, waits that many frames once she can act, and goes back to her missiles.
        - New **Angling the Shield** page in the Help, since it's tempting to tilt your shield up at a high laser: the reflector is on your shield, not your body, a bubble 3/4 its size at its center. Tilting moves it, but the game blends the tilt in as the shield comes up, so on the two reflect frames it has barely moved and angling doesn't make a powershield easier. The research is in [the event's doc](docs/POWERSHIELD-TRAINING.md#where-the-reflector-is-and-angling-the-shield).
        - New **Powershield Bubble** setting (saved, shared with Powershield Powershielded Laser): on in Gray by default, or pick another color or Off. It draws a dotted circle around where a powershield would reflect if you pressed now, then around the real reflector on its two frames, so you can see what a shot has to touch and know when to press. It draws behind you, so it never covers your character, and shows through your shield. It's 3/4 of your shield's size, centered on your body, where your shield starts, and since a smaller shield has a smaller reflector, it shrinks as your shield takes damage (63% of full at half health). A powershield is always a hard shield, so the circle is a hard shield's size (not tested in Dolphin yet).
    - **Target Practice**
        - **Hop Peak Lines**, the line colors and **Double Jump Height** are shared with Grabs-ercise's new Jump Lines, so changing them in one event changes them in both, and Reset Event Settings resets them in both.
        - **Hop Peak Lines** are now dashed, in Grabs-ercise's Jump Lines and the [Hop Peak Lines](slippi-gecko-codes/hop-peak-lines/README.md) and [Whole Cast](slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) Gecko codes too, so these heights in the air don't look like the Threat Range Lines' solid lines on the floors, which are the same colors. The full hop's dashes are longer and farther apart than the short hop's, so the two read apart even in one color.
        - The Fox and Falco [Hop Peak Lines Gecko codes](slippi-gecko-codes/hop-peak-lines/README.md) shade their lines like the event and the Whole Cast code, darker over the main floor and lighter over the top platform, since in one color over every floor you couldn't tell which floor a line was for (not tested in Dolphin yet).
        - **Hop Peak Lines** get a dotted line on top at the highest double jump laser: a full hop off the stage's highest floor (the top platform, Pokémon Stadium's side platforms or Final Destination's floor) and a double jump at its peak. It's the Double Jump Lines color faded like the top platform's lines, and it's as high as the targets go, so you can see the most you can reach. Grabs-ercise's Jump Lines and the [Hop Peak Lines](slippi-gecko-codes/hop-peak-lines/README.md) and [Whole Cast](slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) Gecko codes (in light red) draw it too.
        - **Hop Peak Lines** and their dotted top line, **Lowest Laser Lines** and **Double Jump Height** now draw behind the fighters and items, still over the stage, so the lines never cover a character. Grabs-ercise's Jump Lines draw behind them the same way, and the [Hop Peak Lines](slippi-gecko-codes/hop-peak-lines/README.md) and [Whole Cast](slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) Gecko codes put the fighters and items over theirs (not tested in Dolphin yet).
        - **Double Jump Height** is now densely dotted, in Grabs-ercise's Jump Lines and the [Gecko code](slippi-gecko-codes/double-jump-height/README.md) too, so it reads apart from the dashed hop lines and the solid lines on the floors. Its color is the global Double Jump Lines color, red by default, now the OSD palette's slightly lighter red. Once you double jump, the line it holds is that color darkened, so the jump you used reads apart from a live line and from the light red highest double jump line.
        - **Lowest Laser Lines** are now dash-dotted, a long dash and a dot, in Low Laser Puff Practice and Powershield Training's CPU Hop Peak Lines too, so the lowest laser reads apart from the solid lines on the floors, the dashed hop lines and the dotted double jump lines, even in one color.
        - **FH Multi Lasers**' **Hi-Hi-Low** now fastfalls after the second laser, so the low target sits where the third laser comes out near the ground (Fox 6.78, Falco 4.32 up). Without the fastfall the low laser came out too high. Powershield Training's Falco does the same Hi-Hi-Low.
        - **FH Multi Lasers**' **High-MedHigh** and **High-Medium** were still mostly high, so now each shoots its first laser at the full hop's peak and its second halfway between the full hop and short hop lines (High-MedHigh) or on the short hop line (High-Medium, with a fastfall). With High-Low's lowest laser, the combos' second lasers go high, medium high, medium and low. Powershield Training's Falco does the same combos.
        - **Short Hop Line Color** and **Full Hop Line Color** default to **Sky Blue** and **Gray** instead of Orange and Teal, the new line colors' defaults, in Grabs-ercise's Jump Lines and the [Hop Peak Lines](slippi-gecko-codes/hop-peak-lines/README.md) and [Whole Cast](slippi-gecko-codes/whole-cast-hop-peak-lines/README.md) Gecko codes too, since the gray full hop doesn't grab as much attention and sky blue goes well with it. A color you picked before shows as a different one until you pick it again.
        - New **Target Size (Single)** and **Target Size (Combo)** settings (saved), side by side in the menu under Free Practice: **Tiny** (the size targets have been), **Small** (three times as wide, so a laser a frame early or late still hits) or **Actual Size** (Break the Targets' targets' size). Small and Actual Size targets have three red rings like Break the Targets' targets, and Tiny ones keep their two, since thinner rings wouldn't show at that size. Single targets are Tiny by default and SH Double Lasers' pairs and FH Multi Lasers' combos Small, since a combo's lasers all come from one timing, so being a frame off moves every one of them. Target Size (Combo) is Free Practice only; timed runs use Target Size (Single), with one best for every size. Targets close in height sit side by side when they're big enough to overlap. See [Target sizes](docs/TARGET-PRACTICE.md#target-sizes).
    - **Training Lab:** new **Ambiguous Only** and **Ambiguous Mixup** choices for **Trajectory DI**, like Grabs-ercise's: Ambiguous Only DIs your throw or hit just enough for the CPU to land nearly on top of you, barely past you on the other side from where it would land with no DI (or as close as DI can get it), and Ambiguous Mixup does that or no DI half the time each, so you can practice reading which side the CPU comes down on. They account for its ASDI, and Smash DI's Auto follows them.
    - **Up-B Sweetspot**
        - While you have knockback left, Fox's and Falco's whole ring shows again, moved back by how far the knockback will still carry you, and the regular ring fades to a faint line, so you can tell which one to use and still see where it normally is. Knocked down, you couldn't sweetspot from as far away as the ring said: knockback keeps carrying you through the up-B (about 9 units at 1 a frame, 38 at 2), so the ring moves without changing size. The top half moves too, since the knockback carries you during the charge whichever way you aim, so after a forward smash sends you up and away you can see how far you can still recover. It follows the knockback exactly as it runs out, down to the last of it. Where the stage is in the way, a spot inside it or one the knockback would carry you into it from, the ring fades out, since you can't up-B from there. In hitstun it's where the ring will be when you can act. In a meteor smash's hitstun it isn't drawn, because an up-B then cancels the knockback. The live lines during the charge count the knockback too. See [the research notes](notes/UPB-SWEETSPOT-RESEARCH.md#knockback-t11).
        - New **Knockback** and **Knockback Angle** settings, so you can see how much the ring moves for different knockback: you leave the platform with 50 to 200 knockback left, as if its hitstun just ended, sent down, down and away, away, up and away or up. While you're still on the platform the ring already shows where it moves to. New **Start** setting: **Midair** skips the platform, so you practice recovering the moment hitstun ends after getting spiked. Each attempt starts in the air where the platform would be, already moving with that knockback: tumbling from 100 up, and falling as fast as the hitstun would leave you. They aren't saved, since the save is nearly full, but Change Stage keeps them.
        - Fox's and Falco's ring fills its gaps with a faint translucent red band along the ring, as wide as the ticks are long, with each straight direction left clear, so you can see which parts of the ring you can't angle into the X (or the bar, above level) from: no stick aims at it from there, only straight, at the tick. It sits behind fighters and items (Shy Guys, lasers) instead of over them, so it doesn't cover who you're edgeguarding, but in front of the background. The Fox and Falco Up-B Overlay Gecko codes draw it too.
        - Fox's and Falco's ring goes on past straight up over the stage, to just short of the 45 degree diagonal, so the gap after straight up shows too. It stops there, about where coming down and back onto the ledge would start to clip the stage's corner. The B0XX dots and Gecko codes follow it.
        - New **Fox** and **Falco Up-B Overlay All-in-One** [Gecko codes](slippi-gecko-codes/up-b-overlay/README.md): each character's regular Up-B Overlay code and Landing Line in one, plus the knockback ring, faint line and fade-out included, so there's one code to replace when they change. Only your knockback moves the ring, not a CPU's, or online your opponent's, so hitting the other Fox in a ditto doesn't move yours. Use them instead of those separate codes; the B0XX codes go on separately, alongside them (not tested in Dolphin yet).
- **Program changes**
    - Event high scores: the save was full, so every high-score slot was checked for anything that writes it ([the audit](notes/SCORE-STORAGE-AUDIT.md#t11-which-score-slots-are-written)). Only seven events ever save one: Eggs-ercise, Slalom, Shined Blind, Under Fire, Combo Training, SDI Training and Ledgetech Training. They keep their scores. The other 22 slots were always empty, and they now belong to no event, which frees 88 bytes for settings. Nothing changes on the Event Select Screen.
    - The save record is now version 29 (92 bytes), and older saves update on their own. The Handoff uses 3 of word 84's spare bits, Grabs-ercise's DI settings and Late Frames OSD 13, and Powershield's Samus Pattern 2. Grabs-ercise's CPU Percent Min and Max take 18 bits in slot 50, Ledgechase's unused high-score slot, and free CPU Percent's old 4. Passing Practice Co-op's settings take 10 more there. Powershield's Laser Pattern and the top bit of its Laser Height range take the last 4, and Falco Position 3 of CPU Percent's old 4. Grab Punish's Mash Out Release takes word 84's last spare bit and one in word 80, and the Hitbox Trails See-Thru word 80's last. The event name colors take 4 bits per event in the 8 unused high-score slots right below the record (32 bytes), enough for 64 events, so events added later already have room. Threat Range Lines' two settings take 2 bits of a new word of global flags in the unused slot below those (4 bytes), Escape ICs Grab's Escape DI a third, the dash, double jump, wavedash and drop-through line colors 16 more, Escape ICs Grab's Handoff Precision 2, the Strict Powershield OSD 1, Edgeguard's Camera 1, Hitbox Trails Behind 1, Full Charge B Moves, Hop Peak Lines (You) and Up-B Overlay (You) 3, and Target Practice's Target Size (Single) and Target Size (Combo) 4, which leaves 1 bit for other settings. Powershield Training's CPU Hop Peak Lines had no room left, so it takes 4 bits of a second global word in the unused slot below that (4 bytes), its CPU Vulnerability 2 and its Powershield Bubble 4, which leaves 22 bits there for later settings. That leaves no spare bits in the record, but 11 free high-score slots (44 bytes) ([the save map](notes/SAVE-DATA-MEMORY-MAP.md#free-score-slots)). Grabs-ercise's CPU Mashing takes none, since it's Grab Punish's saved setting, and both events share its code ([src/grab_mash.h](src/grab_mash.h)).
    - Every [Slippi Gecko code](slippi-gecko-codes)'s name now has a version after it, like **Fox Up-B Overlay All-in-One v1**, so you can tell whether a code you pasted is the latest one, or compare it with an older copy. Each code's version goes up only when that code changes, and they all start at v1. The build scripts bump it ([scripts/gecko_versions.py](scripts/gecko_versions.py)), and [a test](tests/test_gecko_versions.py) catches a code that changed without it.
    - After every successful build, Claude copies the ISO to your Dolphin games folder with [scripts/copy-to-dolphin.sh](scripts/copy-to-dolphin.sh), so each change is ready to test without copying it by hand. Worktree builds are copied too. The folder's path goes in `dolphin_games_folder` (gitignored) in the repo root. If that file is missing, Claude asks for the path, and `none` turns the copy off so it stops asking. A read-only copy in the folder is still replaced. A game running in Dolphin keeps the old ISO in place until you stop it.

Whew this one was a doozy. Worked with Claude Opus 5.5 on Extra High thought. I wanted to play with worktrees more in this branch, and it pushed me to make more concurrent changes, especially when they kept turning out successful. I grew the features faster than I could validate they were working correctly and created a tremendous amount of work for myself checking everything at the end. Incredibly successful at rapid iteration, but for sure needed to be fine tuned with passovers. I think the amount of features I was able to produce in this section was amazing though. Probably will be sure to keep updates more narrow from now on though. Other notes - I think having a ton of worktrees open at the same time caused more merge conflicts to work through or something, and seemed to consume tokens way faster. Got much better mileage only working one to three features at a time.

### T10 (V1.4.1T10) - *2026-11-08 to 2026-11-23*

- **New events**
    - **Passing Practice** (Doubles): your CPU teammate passes the enemy CPU to you with an aerial, you hit it back, and your teammate jumps up and passes it again. It's for keeping a pass going with a teammate in doubles.
        - Shares Grab Punish Practice's VS team select and saved teams and characters.
        - **Hits** under the match timer counts your hits in a row until the enemy lands or grabs the ledge, with a session best for each percent mode.
        - Pick your teammate's aerial, the enemy's percent (**Frozen %** or **Rising %**), the distance, and your side and facing (D-pad left/right and down). **Reset If Hitstun Ends** ends the volley when the enemy gets out of hitstun, so every hit has to combo.
        - Your teammate reads where the enemy will fly to pick when to jump, how high, when to aerial and which way to drift, then fast-falls, L-cancels and walks back to its spot.
    - **Escape Samus Up-B** (Character-specific Tech): Samus Screw Attacks you on Battlefield, and you SDI out before her last hit launches you.
        - Start on the ground or in the air (D-pad down), anywhere from on top of her to the edge of her hitbox, at any percent, on either side (D-pad left/right).
        - A big SDI count under the match timer turns green when you escape and red when you're launched. The HUD tracks escapes, hits taken and average SDI inputs. **Goal: Punish** also needs you to hit or grab Samus before she can act after landing.
        - **Help** in the menu explains SDI, ASDI, which way to SDI, and why the C-stick can't SDI.
    - **Escape IC Grab (Beta)** (Character-specific Tech): the Ice Climbers grab you on Final Destination and you mash out. No handoffs yet, so Popo just holds you.
        - Your percent (D-pad up/down) sets how long the grab lasts if you don't mash.
        - A big **Mash** count under the match timer shows the inputs the game counted. The HUD shows how long you were held, your best at that percent and your mash speed, and **Session Bests** lists your fastest escape at every percent.
        - **Actionable Flash** (On by default) flashes you yellow, then green as you get out, like Actionable Yellow>Green.
        - **Help** covers what counts as a mash, how to mash faster, and what gets an air release instead of a ground one. [The research notes](notes/ESCAPE-EVENTS-RESEARCH.md#ice-climbers-handoffs-research-for-a-later-version) cover the handoffs for later.
    - **Grabs-ercise** (Minigames): Eggs-ercise with a CPU to grab. Grab and throw it, and it shows up somewhere else; knock it off the top and the next one shows up at once. Hit it and it holds still for half a second, so a follow-up grab (like nair or shine into grab) counts.
        - The CPU stands or shields, or moves across its floor with real controller inputs: walking, running, traveling dash dance, rolling, or a full or half dash dance in place.
        - A timed minute counts your grabs and saves your best. **Free Practice** takes the clock away and adds movement picks, **Fighter Collision** and **CPU Movement** (**Random**, **Still Only** or **Moving Only**).
        - **Success Criteria: Hit** (Free Practice) counts a grab only once you hit the CPU after the throw, for follow-ups like up throw up air. **Hits** counts the juggle, and when it knocks the CPU down it techs or misses with Techchase's **Tyro setting** chances so you can chase it. **CPU Percent** sets its percent, or a random one from 0% to 120%.
        - **Change Stage** and **Change Characters** in the pause menu restart without the character and stage select.
    - **Target Practice** (Minigames, Fox and Falco): shoot small bullseye targets over the stage with your blaster; the next appears as soon as you hit one. See [the doc](docs/TARGET-PRACTICE.md).
        - Targets range from the lowest laser you can shoot off the floor below up to a full hop double jump laser off the highest platform, small enough that a standing laser passes over the lowest ones.
        - A timed minute counts your targets and saves your best, like Eggs-ercise. **Free Practice** takes the clock away.
        - **SH Double Lasers** (Free Practice, Fox only) makes about half the targets high-low pairs over the floor or a platform, for one short hop double laser with B on any of your first three airborne frames.
        - **FH Multi Lasers** (Free Practice) stacks targets for one full hop: **Hi-Hi-Low**, **High-MedHigh**, **High-Medium**, or **High-Low** (shoot at the peak, keep shooting, and fastfall for the lowest second laser). Pick one combo to drill it, or **All Combos** to mix them into about half the targets. See [the combos](docs/TARGET-PRACTICE.md#fh-multi-laser-combos).
        - **Hop Peak Lines** marks where the highest short hop and full hop lasers fly, off the main floor and each platform. The highest laser takes B on your second airborne frame or later, since B on the first lowers the hop. **Short Hop Line Color** and **Full Hop Line Color** pick from the 15 OSD colors (Orange and Teal by default), darker over the main floor and lighter over the top platform. [Slippi Gecko codes](slippi-gecko-codes/hop-peak-lines/README.md) for Fox and Falco draw the same lines in any match (not tested in Dolphin yet).
        - **Lowest Laser Lines** (Off by default) marks where your lowest laser flies off the main floor and each platform, in any of the 15 OSD colors, shaded like the Hop Peak Lines.
        - **Double Jump Height** draws a red line across the stage where a laser at your double jump's peak would fly. It follows you in the air, then holds once you double jump until you land, and hides while you can't double jump.
        - **Target Pointers** (On by default) draws four short lines around each target so it's easy to spot zoomed out.
        - Six legal stages only. **Change Stage** and **Change Character** restart without the character and stage select, and **Counter Position** is shared with Eggs-ercise and Grabs-ercise.
- **Globals and all events**
    - **Actionable Yellow>Green** now covers grab releases, on the ground and in the air.
    - New **Invincibility Stoplight** (Global Overlays page, under Invincibility Overlay, and the Training Lab's Global Visuals): a fighter's last eight invincible frames are four red, then four yellow, and then they're hittable. It covers ledge, respawn and starman invincibility, and dodges, techs and moves that end their own. It skips counters, Yoshi's armor, invincibility that ends with its action (like a waveland's landing) or that an event keeps renewing, and a move's invincibility during hitlag. It works with or without the Invincibility Overlay, and Actionable Yellow>Green still shows over it. A [Slippi Gecko code](slippi-gecko-codes/invincibility-stoplight/README.md) does the same in any match, alongside the Invincibility Overlay and Actionable Yellow-Green codes (not tested in Dolphin yet).
    - New **Disable Dev Debug Menu** (Global Overlays page, development builds only) stops L/R + Z from opening the debug console, and closes it if it's open.
    - New **Randall Timer Minimap** (Global Overlays page, under Randall Overlay, and the Training Lab's Stage Options): on Yoshi's Story, a red arrow rides a dotted track around the match timer, showing where Randall is and which way it's moving. The timer stands for the stage: the arrow goes behind the numbers while Randall is behind the stage, and out past them while it's out on that side (about 5 seconds behind, then 5 out, every 20-second lap). It follows the real Randall, or where it would be with hazards off, on a timer counting up or down, except in a timed match's last 5 seconds. Don't Reset Timers moves down a row. A [Slippi Gecko code](slippi-gecko-codes/randall-timer-minimap/README.md) draws it in any match (not tested in Dolphin yet). See [the doc](docs/RANDALL-TIMER-MINIMAP.md).
- **Event changes**
    - New **Doubles** page of events, after Character-specific Tech. **Grab Punish Practice** (was 2v1 Grab Punish Practice) moved there.
    - New **All Events (Alphabetized)** page, left of Minigames: every event A to Z, with the same high scores and settings. Pages now wrap around (L on Minigames goes to it, R on Doubles comes back), and each list keeps its own place, with the event select opening on the one you used last.
    - **Grab Punish Practice:** grabbing the enemy yourself during the release counts like a hit there: the countdown stops and shows **Regrab** (an Enemy Hit with Release Hit = Success). A grab after they can act shows **Late Regrab**, and the event waits for your throw before it resets.
    - **Techchase**
        - **Player Distance** has a new **Random** choice, anywhere from Right Next To through Medium.
        - New **Player Side** setting (**Left**, **Right** or **Random**, or D-pad left/right) picks which side of the CPU you start on.
        - New **Getup Attack Only** preset: the CPU always misses the tech and getup attacks.
        - **Spotdodge Punish** is now **CPU Followup Action**: right after its tech the CPU can **Spotdodge**, **Roll Away** or **Roll In** (from stage center), **Shine** (Fox and Falco: it jumps out and wavelands), or pick one at **Random**, then it's intangible again like after a tech.
        - A clock in the bottom left shows how long you've been practicing, not counting the pause menu.
    - **Training Lab**
        - On Fountain of Dreams, **Left/Right Platform Height** (Stage Options) holds a platform at any height the game can stop it at, 12.375 to 27.375 in steps of 0.375, replacing the old presets. **Random** stays, **Hidden** now sinks the platform the way the game does, and the platform and its water column move as soon as you change the row. See [the doc](docs/FOUNTAIN-PLATFORMS.md).
        - On Yoshi's Story, Randall now stays with Hazards Off (the Shy Guys still go). A new **Randall** row at the top of Stage Options (On by default) hides it and its platform without stopping it, so the minimap keeps following it, and it stays in step with the timer through savestates.
        - New **Timer 8m Inf Loop** (Session, Off by default) shows the timer as an 8 minute countdown that starts over at 0:00. Both timers show the same moment, so you can switch any time, and Randall is where an 8 minute match has it. See [the doc](docs/RANDALL-TIMER-MINIMAP.md#in-the-training-lab).
    - **Edgeguard Training**
        - D-pad left/right picks the **Side** ledge and restarts.
        - New **Player Up-B Overlay** and **CPU Up-B Overlay** settings (Off by default) draw your character's and the CPU's up-B sweetspots at both ledges, as Up-B Sweetspot and the Up-B Gecko codes do: the ring or dot to up-B from, and the X where you grab. The CPU's is orange. Each is greyed out for a character with no guide.
    - **Low Laser Puff Practice:** new **Lowest Laser Lines** setting (Off by default): for Fox and Falco, red lines where your lowest laser flies off the main floor and each platform, like Target Practice's.
    - **Side-B Sweetspot:** new **Marth** setting turns off his down tilt, so you can practice shortens onto the stage.
    - **Up-B Sweetspot**
        - The rings for aimed up-Bs leave out the angles no stick can aim (Melee reads anything near straight as exactly straight), with a white tick where holding straight sweetspots. The teleports' and Quick Attack's inner ring follows the least tilt that aims each way.
        - New **B0XX Angles** setting: a dot where each of the B0XX's up-B angles sweetspots, instead of the ring.
        - Each character starts from their own spot, so Donkey Kong and Bowser can sweetspot. [The research notes](notes/UPB-SWEETSPOT-RESEARCH.md#start-spots-t10) list the spots.
        - Aimed up-Bs coming down aim at a white bar where the ledge snaps (4.5 above the X for Fox and Falco), since the game grabs as soon as you're falling with the ledge in reach. The ring, B0XX dots, Held / Need and the live line's color follow it. [The research notes](notes/UPB-SWEETSPOT-RESEARCH.md#coming-down-where-the-ledge-snaps-t10) have the numbers.
        - New **Landing Line** setting (Fox and Falco): a pink line for the lowest you can up-B from and still land on the stage. From above it, aim just over the ledge and you land without touching the stage's side. See [the research notes](notes/UPB-SWEETSPOT-RESEARCH.md#the-landing-line-t10).
        - The [Up-B Gecko codes](slippi-gecko-codes/up-b-overlay/README.md) leave out the same gaps and draw the bar, and Falco's gets his 2/3 ring and ticks. Seven new B0XX codes draw B0XX Angles in any match, and two add-ons draw Fox's and Falco's Landing Line.
- **Program changes**
    - The save record is now version 25 (88 bytes), and older saves update on their own. T10's settings use words 72 to 84 and the last spare bits elsewhere, including the core record's last free bit, and version 24 reuses bits Ledgechase dropped in T4. The 88-byte region is now full, with 20 spare bits inside it. Grabs-ercise's and Target Practice's bests aren't in score slots, so Reset Records doesn't clear them. See [the save map](notes/SAVE-DATA-MEMORY-MAP.md).
    - The settings service checks the save extension only when its bytes change, cutting the Blast Zone and Randall overlays' per-frame reads from about 23,000 instructions to 2,400.
    - Events can ask the global actionable cue how far a fighter is from acting (`event_vars->cue_remaining`).
    - New tests for [Passing Practice](tests/test_passing.py), [Grabs-ercise](tests/test_grabercise.py), [Target Practice](tests/test_targets.py), the escape events ([Samus](tests/test_escapesamus.py), [IC](tests/test_escapeic.py)), [All Events](tests/test_all_events.py), the Lab's [Fountain platforms](tests/test_fountain.py) (against the game's own platform code), its [Randall row and Timer 8m Inf Loop](tests/test_lab_session.py) (against the game's own countdown), and [Edgeguard's Up-B Overlays](tests/test_edgeguard.py) (against the Up-B Gecko codes' shapes). Up-B Sweetspot's guides are in [src/upb_guides.h](src/upb_guides.h), shared with Edgeguard. [scripts/laser_heights.py](scripts/laser_heights.py) measures Fox's and Falco's laser heights from the ISO.
    - New [escape events research notes](notes/ESCAPE-EVENTS-RESEARCH.md), and the [up-B research notes](notes/UPB-SWEETSPOT-RESEARCH.md#the-sticks-dead-zones-and-b0xx-angles-t10) now cover the stick's dead zones and the B0XX's angles.

For T10 I'm working with Claude Opus 5.5 Max and Extra High

### T9 (V1.4.1T9) - 2026-11-02

- **New events**
    - **Ledgegrab Speedrun** (Minigames): reach a ledge from a set starting spot in as few frames as possible. It's for finding and drilling your fastest route to the ledge from anywhere on the stage.
        - Pick the goal ledge, one of eight starts (either ledge, center stage, on or under a platform) and which way you face. The D-pad changes them and restarts right away.
        - A big frame counter, with the time beside it, starts on your first input and stops when you grab the goal ledge. Results are colored by how close they are to your Session Best, kept separately for each start, facing and ledge.
        - Markers show the goal and wrong ledges, the camera frames you and the goal ledge, and **Reset Speed** sets how long a result stays up.
        - Any character, on the six legal stages, with Change Stage in the menu.
    - **2v1 Grab Punish Practice** (General Tech): your CPU teammate grabs the enemy CPU, and you punish the enemy (like with a JC up-smash) before they mash out, without hitting your teammate. It's for learning how much time a teammate's grab gives you in doubles.
        - Uses the VS character select in Teams mode, which remembers your last teams and characters.
        - The HUD counts down the frames left in the grab and then the release, shows each result (**Grab Hit**, **Release Hit**, **Escaped** or **Late Hit**) and tracks how often you hit the enemy and your teammate. The count also shows big under the match timer, and the enemy flashes red once they can act.
        - Set where the grab and you start, the enemy's and teammate's percent (0-200%), how fast the CPU mashes (No Mash to Inhuman), which way your teammate faces, and whether a hit during the release counts. **Mashing Info** in the menu explains how long a grab lasts.
    - **Up-B Sweetspot** (Character-specific Tech, under Side-B Sweetspot): start on an angel platform off the ledge and recover with your up-B, while a frozen Marth tipper waits to punish an overshoot. It's for learning the spacing and angle of your character's up-B sweetspot.
        - Every character with a recovery up-B (not Yoshi or Jigglypuff), on the six legal stages.
        - **Line Guides** mark where you grab the ledge, plus a guide for most up-Bs: a ring at its range for aimed ones like Fox's, with a live line for the angle you're holding, or the best spot to start fixed ones like Marth's.
        - The HUD shows your last attempt, your success rate and, for aimed up-Bs, the angle you're holding next to the angle you need.
        - Marth can hold a forward smash or down-tilt tipper, or be turned off. The camera can zoom out like Edgeguard's.
        - New [Slippi Gecko codes](slippi-gecko-codes/up-b-overlay/README.md) draw the same guides for 17 characters in any match (not tested in Dolphin yet).
- **Globals and all events**
    - **Zelda/Sheik toggle** on every event's character select: the Zelda icon now picks Sheik, and **Z** swaps it to Zelda, for CPUs too. A small hint under the name shows what Z will do, and your choice is remembered.
    - **Fixed Zelda and Sheik:** savestates and event resets (including Under Fire's) now keep each form's own data and the form you're in, and transforming no longer turns them invisible while an overlay that tints fighters is on.
    - **Fixed:** quitting with L+R+A+Start could also run the selected pause menu row or flip a setting.
    - **Invincibility Overlay** gives each teammate their own shade of the team color, so an invincible teammate no longer looks like the other team. Lavender is a little darker. A new [Slippi Gecko code](slippi-gecko-codes/invincibility-overlay/README.md) matches it (not tested in Dolphin yet).
    - **Act Oo OSDs** show `--` when you don't act within 20 frames, instead of leaving an old result up.
- **Event changes**
    - **Side-B Sweetspot:** a new HUD panel shows your last attempt and success rate. New **Success Criteria** can require a ledgedash after the sweetspot, and **Knockback** presets choose where hitstun ends (above, level with or below the ledge, close or far).
    - **Edgeguard Training**
        - Fox and Falco CPUs get six side-B recoveries to practice against one at a time (Instant, Ledge Sweetspot, To Ledge, To Main Stage, To Side Plat, Shortest Shorten), plus Firefox / Firebird To Ledge. See [the spacie side-B notes](notes/EDGEGUARD-SPACIE-SIDE-B.md).
        - Luigi recovers on a plan each attempt, can actually use the Cyclone now, and gets Up B Sweetspot and Backflip Jump Sweetspot options.
        - **Knockback Height** and **Knockback Distance** replace Hit Strength, so you choose where the CPU ends up instead of how hard it's hit. Old settings carry over. See [the knockback notes](notes/EDGEGUARD-KNOCKBACK.md).
    - **Low Laser Puff Practice:** a clock in the bottom left shows how long you've been practicing. Characters other than Fox and Falco now time any aerial B (**B Press Start**), like Samus's missiles.
    - **Eggs-ercise:** **Egg Counter Position** moves the egg count to any corner or under the timer. Free Practice can also spawn **Eggs Under Platforms** and **Eggs In The Air**.
    - **Powershield Training:** rolling or spotdodging out of laser stun now counts as a fail.
    - **Under Fire:** new **Remove Fleshy Pillars** setting clears the two pillars beside the ledges, so your moves pass through them.
- **Program changes**
    - The save record is now version 21 (76 bytes, 12 spare). Saves from older Tyro builds update on their own; an older Tyro build can't read the new record and uses defaults until you're back on T9.
    - Events can now use the VS character select.
    - New scripts for the [Up-B](scripts/build_upb_overlay_gecko.py) and [Invincibility](scripts/build_invincibility_gecko.py) Gecko codes, [Side-B knockback presets](scripts/sweetspot_knockback_presets.py) and [fighter ECBs](scripts/fighter_ecb_pose.py), plus an [Edgeguard recovery simulator](tests/recovery_sim.py) and tests for the Gecko codes, the Zelda/Sheik toggle, savestates and Up-B Sweetspot.
    - New [up-B sweetspot research notes](notes/UPB-SWEETSPOT-RESEARCH.md) for every character.
    - Working copies use LF line endings, `build.sh` no longer fails building Ledgedash and Sweetspot at once, `GFX_Start` has a `no_depth` option, and stage ground lookups moved to [src/stage_points.h](src/stage_points.h).

For T9 I was working with Claude Opus 5.5 Extra High

### T8 (V1.4.1T8) - 2026-10-28

- **Program changes**
    - New [scripts/sweetspot_dj_platforms.py](scripts/sweetspot_dj_platforms.py) reads Fox's and Falco's double jump, side-B and ledge-grab numbers and the legal stages' ledges from a vanilla ISO, and prints where the Double-Jump Height Indicator draws on each legal stage. [scripts/build_dj_height_gecko.py](scripts/build_dj_height_gecko.py) rebuilds its Gecko codes.
    - New [scripts/build_blast_zone_gecko.py](scripts/build_blast_zone_gecko.py) rebuilds the Blast Zone Overlay Gecko code, and [tests/test_blast_zone_gecko.py](tests/test_blast_zone_gecko.py) runs it in an emulator.
- **Globals and all events**
    - New **Don't Reset Timers** setting on the Global Overlays & Gameplay page, below Randall Overlay after a blank row (Off by default, saved). Normally, loading a savestate puts the match timer back to where it was when you saved, and events that reset to a savestate, like Edgeguard Training, restart their timer every attempt. With it On, the timer keeps counting through loads and resets, so you can see how long you've been practicing (and, say, switch sides after a few minutes). Off keeps the old behavior for timing something from a savestate. Everything else still rewinds: event logic and Lab recordings follow the savestate as before. It uses the spare bit 7 of `TYEX` byte 8, so the save format doesn't change.
    - New **Blast Zone Overlay** setting on the Global Overlays & Gameplay page, the first stage overlay, above Randall Overlay (Off by default, saved). Randall Overlay and Don't Reset Timers each move down a row. On every stage, it draws a crisp red line exactly on the blast zones, with red fading out for a short distance past them. It reads the blast zones every frame, the same numbers the game checks for KOs. It uses a spare bit of the save record (`TYEX` word 20 bit 23), so the save format doesn't change.
        - New [Slippi Gecko code](slippi-gecko-codes/blast-zone-overlay/README.md) that draws the same line and glow on every stage in any match. It passes emulator tests but hasn't been tested in Dolphin yet.
- **Event-specific changes**
    - **Side-B Sweetspot**
        - New **Double-Jump Height Indicator** setting (Off by default, saved). Under each ledge it draws a short line and an X at ledge height above the line's middle. Double jump before your feet fall below the line, drift to the X, and side-B at the peak to sweetspot. Orange for Fox, sky blue for Falco.
            - **The line** is the lowest your feet can be when you double jump and still sweetspot: the double jump's rise (40.2 for Fox, 41.8 for Falco) plus the top of your ledge-grab box (17.5), so 57.5 under the ledge for Fox and 59.3 for Falco. Double jump from it and the blue guide line peaks level with the white one; from below it you can't make it. Fox's line is 1/6 higher because he drops that much during side-B startup.
            - It's two thirds as wide as the double jump can drift either way by its peak: ±10.6 for Fox (the most is 15.9, in 19 frames) and ±12.3 for Falco (18.5, in 22 frames).
            - **The X** is where a full side-B (the range guide's white **0** dot) just reaches the ledge. It draws on top of the white ledge line.
            - It works with the Line Guides on or off, and works out its numbers from your character's live data. It uses a spare bit of the save record, so the save format doesn't change.
        - New **Change Stage** menu: restart on any of the six tournament-legal stages without going back through the character and stage select, like Eggs-ercise, Low Laser and Training Lab. The current stage is greyed out. All of the event's settings are saved, so they carry over.
        - New [Slippi Gecko codes](slippi-gecko-codes/dj-height-indicator/README.md), one for Fox and one for Falco, that draw the same line and X on the six legal stages in any match. They don't check who is playing, and both can be on at once. Their README lists where the marks land on each stage. They pass emulator tests but haven't been tested in Dolphin yet.
    - **Edgeguard Training**
        - New **Side** setting (saved), second in the menu under Recovery Options: **Random** (the default, as before), **Left** or **Right**. On Left or Right, every attempt starts at that ledge, and the CPU is always launched off that side. It takes effect on the next reset. It uses 2 spare bits of the save record (`TYEX` word 20 bits 24-25), so the save format doesn't change.
        - New **Change Stage** menu, under Change Characters: restart on any of the six tournament-legal stages without going back through the character and stage select. Your characters and saved settings carry over, including the CPU's recovery options.
        - New **Blast Zone Overlay** toggle, under Customize Hit Strength. It's the same setting as the global one, so turning it on here turns it on everywhere.
        - New **Camera** setting, under Blast Zone Overlay: **Normal** (the default) or **Zoomed Out**, the same zoom as Side-B Sweetspot's Camera setting, to see farther offstage. Here, Zoomed Out also always keeps the bottom blast zone in view, 20 units below the line, so you can see how close both characters are to it (turn on Blast Zone Overlay to see the line). The camera still follows the fighters side to side. Normally the camera only goes down as far as the lowest fighter, so the blast zone stays off-screen until someone is about to die. It's saved separately from Side-B Sweetspot's, in a spare bit of the Edgeguard save word, so the save format doesn't change.

For T8 I was working with Claude Opus 5.5 Extra High
<img width="460" height="365" alt="tm-te t8 example" src="https://github.com/user-attachments/assets/3ea9e6be-db4d-411d-ab7b-06e4c6668c42" />

### T7 (V1.4.1T7) - 2026-10-21

- **Globals and all events**
    - **Wavedash OSD** angle now uses the same colors as the timing OSDs: cyan up to 20.0° (nearly perfect; the shallowest angle you can get is about 16.8°), green from 20.1° to 25.0°, yellow from 25.1° to 30.0°, and white from 30.1° up. Before, it was green from 16.8° to 23.6°, yellow up to 30.5°, and white otherwise. A 1f wavedash no longer turns the whole first row green, so the `Wavedash` title keeps the color you picked for the OSD; the frame count is still colored like the other timing OSDs.
    - **Actionable Yellow>Green** now works on all four ledge options, at both under and over 100%: ledge getup, ledge roll and ledge attack go yellow for the last two frames and green when you're back in Wait. Ledge jump goes yellow at the end of its second (airborne) stage and green on your first actionable frame in the air.
        - The [Slippi Gecko code](slippi-gecko-codes/actionable/README.md) for this overlay is updated to match, so the ledge options also work in Slippi.
    - **Act OoWait** now reports after a ledge getup or a ledge roll, labeled `Ledge getup` or `Ledge roll`.
    - **Act OoAttack** now reports after a ledge attack, labeled `Ledge attack`. Like throws, a ledge attack only counts as Act OoAttack, not Act OoWait.
    - **Invincibility Overlay** now tints CPUs lavender instead of gray, which was hard to see. In Techchase and Ledgechase, the **CPU Invincibility Overlay** choice **Gray** is now **Lavender** (still the default; saved choices carry over). CPU hitbox trails stay gray.
- **Event-specific changes**
    - **Edgeguard Training**
        - New **Player Position** setting (saved) for where you start each attempt: **At Ledge** (5 units in), **Close** (15 units in, the original spot and the default), **Halfway** (halfway from the ledge to the middle of the stage) or **Mid Stage** (the middle). Halfway and Mid Stage scale with the stage's size. The CPU is still launched from its usual spot, except on At Ledge, where it's launched from your spot so your bair still sends it out in front of you. It uses 2 spare bits of the Edgeguard save word, so the save format doesn't change.
        - **Samus** now reels in after her grapple connects. Before, she never pressed A again, so she hung on the wall until she dropped into tumble. She also misses it less: she only grapples when her hand will be just under the ledge and outside the stage wall. Before, she could fire with her hand above the ledge (the grapple flew over the stage) or from so close that the game cancelled it. Aimed this way, the reel should end with her on the ledge. The details are in [the Edgeguard character notes](notes/EDGEGUARD-NEW-CHARACTERS.md#samus).

For T7 I was working with Claude Opus 5.5 Extra High

### T6 (V1.4.1T6) - 2026-10-19

- **Program changes**
    - New reusable character selector module ([src/fighter_swap.h](src/fighter_swap.h)) and menu support for custom rows (extra buttons, colored values, stock icons), so other events can get the same Player/CPU Character rows later. Details are in [the mid-event swap notes](notes/MID-EVENT-CHARACTER-STAGE-SWAP.md#implemented-in-t6-player-and-cpu-character).
    - Global Settings saves version 19 of its extension record. Fixed Grid positions use 14 of the 52 spare bytes, the saved Player/CPU costumes use 2 more and the Edgeguard settings use 16, leaving 20. Older saves update automatically with every OSD on Auto, default costumes and default Edgeguard settings.
    - Reading a saved setting no longer re-checks the fields that can't hold a bad value (like the recovery toggles), so every settings read does less work.
    - The character selector can now limit one slot to a list of characters, for events that only support some CPUs.
    - **BETA, relatively untested -** New CPU recoveries for Yoshi, Peach, Luigi, Dr. Mario, the Ice Climbers, Jigglypuff and Samus ([src/recovery.c](src/recovery.c)). They press buttons the way a person does: fresh presses, and mashing at about 10 presses a second (15 with Fast Mashing). The research, the numbers behind each one and a Dolphin test list are in [the Edgeguard character notes](notes/EDGEGUARD-NEW-CHARACTERS.md); [scripts/fighter_move_data.py](scripts/fighter_move_data.py) reads the move heights and timings from the ISO.
    - New [save data memory map](notes/SAVE-DATA-MEMORY-MAP.md): tables showing every saved byte Tyro uses, what owns it, and what's still free.
    - Global Settings pages now go forward with R and back with L. Previously both went forward.
- **Globals and all events**
    - **Change Stage** (Eggs-ercise, Low Laser Puff Practice, Training Lab) now reloads every file for the new match, like the character change does. The load takes a little longer, but changing the stage after changing characters can't crash.
    - **Fastfall Timing OSD** now has three rows: `Fastfall`, then `input #f` (white), the jump frame where your down input started, then `Nf (Mf)`. N is which frame of the fastfall window you acted on, where 1 is the first frame your y velocity is below 0, so a frame-1 aerial that changes your gravity is already counted. M is the jump frame the fastfall took effect on. `(Mf)` also shows in the Practice Panel layout and stays when a hitlag prefix is added. Fastfalls that don't come from a jump, like walking off a ledge or Kirby/Puff multi-jumps, keep the old two-row display.
    - New **Fixed Grid OSD Positions** page in Global Settings (the third page: R twice or L once from Global OSDs). It lists the same OSDs as Global OSDs and lets you put each one in any cell of a 6-row × 5-column grid, shown as `R1 C1` (row 1, column 1).
        - A steps to the next free cell and B to the previous one, through `Auto`. Two OSDs can never share a cell.
        - A placed OSD always uses its cell, even when other OSDs are turned off, and cells you leave empty stay blank, so you can group OSDs with gaps between them.
        - **JC Shine (Fox/Falco)** has its own row. Its cell stays empty when you're not playing Fox or Falco.
        - **Reset All to Auto** puts every OSD back on Auto. Press A twice; B or moving off the row cancels.
    - **Fixed Grid** now fits six rows: the grid moved up a little and the rows are slightly closer. OSDs on Auto still fill only the top two rows, ten per page, so if you don't place anything the grid looks the same as before, just higher. With cells placed, Auto OSDs start after your last placed OSD in the top two rows, and CPU OSDs start on their own page, labeled **CPU OSDs** instead of tagging every cell. The page label moved between rows 2 and 3.
    - The character select now remembers the Player and CPU **costume colors** across restarts, along with the characters it already remembered. A saved color comes back only with the character it was picked for; restricted events that force a different character still use its default color.
    - Empty `--` Fixed Grid cells use a smaller placeholder that's freed once the OSD shows a result, so the bigger grid doesn't use more of Melee's text memory.
- **Event-specific changes**
    - **Training Lab**
        - New **Player Character** and **CPU Character** rows at the top of the **Session** tab can let you hot swap characters in the middle of a training lab session. Left/Right picks a character in its default color, in my tier list order (Fox, Marth, Jigglypuff, Falco, Peach, Sheik, ...). X/Y cycles that character's costume colors. The name is drawn in the costume's color, with its stock icon next to it. Press A to restart the match with both picks without going back through the character select.
        - Your Lab settings carry over like they do for Change Stage, except the CPU's recovery options (kept only if the CPU stays the same) and Character RNG (kept only if both characters stay the same). Recordings and saved positions are cleared.
        - The two characters can't end up in the same costume: picking the other slot's character skips its color.
        - Picking Zelda as the CPU now gives you Zelda. (The character select still turns a Zelda CPU into Sheik.)
        - A recovering CPU playing Yoshi, Peach, Luigi, Dr. Mario, the Ice Climbers, Jigglypuff or Samus now uses the new Edgeguard recoveries instead of the game's own CPU, and the **Recovery Options** menu works for them.
    - **Edgeguard Training**
        - The event name is now cyan on the event select screen.
        - Settings are saved: Player Percent, Hit Strength, all six Custom Hit Strength values, and the Recovery Options of each CPU (every CPU keeps its own).
        - New **Change Characters** menu with the same Player Character and CPU Character rows as the Training Lab. The player can be anyone; the CPU list only has the characters the event supports.
        - **BETA, very unrefined and mostly untested -** Seven new CPUs: **Yoshi** (double jump high or low, air dodge to the ledge or stage, egg toss), **Peach** (float to the stage or low by the ledge, Parasol, Bomber, float aerials), **Luigi** (mashed Cyclone, Green Missile with the game's own misfires, up B), **Dr. Mario** (mashed Dr. Tornado, Cape stall, up B), the **Ice Climbers** (Belay when Nana is close, mashed Squall Hammer otherwise), **Jigglypuff** (jumps to stay high or low, Pound, aerials at you) and **Samus** (bomb jumps, grapple, Screw Attack). Each has its own Recovery Options. These haven't been tested in Dolphin yet; see [the notes](notes/EDGEGUARD-NEW-CHARACTERS.md#testing-in-dolphin).
        - Ice Climbers: resets no longer switch off Nana's AI, and she now follows Popo instead of you after a reset.
    - **Under Fire - Ledgestall Training**
        - New **Lava Overlay** setting (Off by default, saved). It hides the lava's model and draws a see-through orange overlay at the same height on top of the stage and your character, so you can still see the hand grab through it on the ledge after the lava rises. The lava still rises and hurts exactly as before. It uses a spare bit of the save record, so the save format doesn't change.

For T6 I was working with Claude Opus 5.5 (mostly on Medium, with Extra High use for the character swapping and OSD layout, and Max for attempting to add new characters to Edgeguarding)

### T5 (V1.4.1T5) - 2026-10-18

- **Program changes**
    - Moved the investigation, audit and guide notes from the repo root into [notes/](notes/), and added [a deferred design for custom OSD ordering](notes/ORDERING-GLOBAL-OSDS.md).
    - Added [an investigation of swapping characters or stages mid-event](notes/MID-EVENT-CHARACTER-STAGE-SWAP.md): a quick restart straight back into the event works for any character or stage; an instant in-match swap is only practical for one pair (e.g. Fox↔Falco) using Melee's Zelda/Sheik transform.
- **Globals and all events**
    - Fixed Grid and Practice Panel OSD cells that belong to a CPU now have a small grey **CPU** tag, so a CPU's block of cells (which never updates if the CPU doesn't wavedash, shine, etc.) can't be mistaken for frozen duplicates of your own OSDs. Turning on **Override CPU OSDs Off** still hides them entirely.
    - Every match now starts on OSD page 1. Previously the page chosen in the global OSD menu (or left over from the last match) carried into the next match, which could hide your Wavedash/character-specific cells on a page you weren't looking at.
    - Split the Global Settings menu into two pages, **Global OSDs** and **Global Overlays & Gameplay**, switched with L/R. The OSD page is regrouped (movement/tech, Act Oo*, shield/escape, punish, ledge/items) with the two OVERRIDE rows in the bottom-right corner below a blank line.
    - New Global Settings controls: **A** steps a setting forward, **B** steps it backward, **Start** saves and exits, X/Y still change the OSD display. (Previously Start stepped backward and B exited, and R didn't actually turn the page.)
    - Renamed the **Act OoLag** and **Act OoAirborne** menu entries to **Act OoWait** and **Act OoJump**, matching how they show up in game.
    - Added a **Randall Overlay** (Global Overlays & Gameplay page, and Training Lab > Stage Options on Yoshi's Story). It draws Randall's platform and a cloud outline on top of everything, so you can always see where he is on his track, even while he's behind the stage. The platform line comes from Randall's live collision, so it matches exactly where you can land. It will not work with stage hazards off.
    - Randall Overlay is also available as a standalone **Slippi Gecko code** for netplay/vanilla Melee: see [slippi-gecko-codes/randall-overlay](slippi-gecko-codes/randall-overlay/README.md). It's visual only, so it can't desync.
    - Fixed Global Settings checkboxes keeping the other page's ON/OFF state after an L/R page switch (for example Randall Overlay showing ON next to "Off" until first pressed). Every checkbox is now set from its own setting whenever the page is drawn.
    - The Global Overlays & Gameplay page is grouped into **character overlays**, **character gameplay** (Infinite Shields) and **stage overlays** (Randall Overlay), separated by blank rows.
    - The yellow/green actionable overlay now also covers throws: after your forward/back/up/down throw, you get the yellow warning and green flash at the exact frame the throw animation ends and you can move again (weight-dependent throw speeds included). Character-special throws like DK's cargo carry and Kirby's swallow aren't covered. The Actionable Slippi Gecko code got the same change.
    - New **Act OoAttack** OSD (Global OSDs page next to Act OoWait, and Training Lab > Action Timing OSDs). After a grounded attack (jab, tilts, smashes, dash attack) or a throw, it shows the attack and how many frames after becoming actionable you started your next action: **1f** cyan, **2f** green, **3f** yellow, **4f+** red, with the attack's hitlag in front when it hit (e.g. `4hl->2f`). It counts acting out of IASA and out of the Wait/crouch after the animation ends, including a buffered frame of walk/turn/crouch like Act OoWait does. Every throw is covered, including ones like Fox's up-throw that end in Wait; throws were removed from Act OoWait so they only show up here. Starts Off; its color is saved in the extension save block.
    - OSD colors went from 7 to 15: added **Orange, Pink, Purple, Teal, Lime, Gold, Sky Blue and Lavender** after Magenta, in the Global OSDs page and Training Lab. Existing color choices are unchanged. If you open the save in an older Tyro build, a new color shows as the closest original one (e.g. Teal as Cyan).
    - The angle diagram in the Wavedash OSD and the Wavedash/Ledgedash HUDs is now the bottom half of the octagon, drawn bigger, since a wavedash always points down and the top half never got used.
- **Event-specific changes**
    - **Eggs-ercise**
        - Free Practice's count-up timer now always starts at 0:00, whether you start the event in Free Practice or switch to it from the menu. Switching mid-challenge restarts the match, which also fixes the timer getting stuck on a big **5** if you switched during the final countdown.
        - New **Change Stage** menu (under Retry): restart on any of the six tournament-legal stages without going back through the character and stage select. A timed run starts over; Free Practice stays on with its saved egg settings.
    - **Under Fire - Ledgestall Training**
        - Renamed the **Under Fire** event to **Under Fire - Ledgestall Training** on the event select screen and in its pause menu, so it's clear the event is about refreshing ledge invincibility.
    - **Low Laser Puff Practice** ([details](docs/LOW-LASER-PUFF.md))
        - Every character can play it now, not just Fox and Falco. For characters other than Fox/Falco, the timing readout is named **Neutral-B Start** and times your first aerial neutral-B.
        - It opens the stage select instead of always using FD. Positions are worked out from each stage's own floor and platforms, and they're built for the six legal stages (FD, Battlefield, Dream Land, Yoshi's Story, Fountain of Dreams, Pokémon Stadium).
        - **Puff Position** adds **On Left/Top/Right Plat** and **Under Left/Right Plat**. Platforms a stage doesn't have show as (N/A) and get skipped. Far/Center Left/Right scale to the stage's width (FD keeps its exact old spots), and on Fountain, Puff rides the moving platform.
        - New **Puff Height** setting: **Grounded** (default), **Short Hop**, **Full Hop**, **Short Hop + Double Jump**, **Full Hop + Double Jump**. It lifts Puff above whichever position you picked, using heights worked out from Puff's own jump values.
        - Puff Position and Puff Height are both saved to the memory card.
        - Saved the on/under-platform coordinates for each legal stage as a reference in [notes/LEGAL-STAGE-PLATFORMS.md](notes/LEGAL-STAGE-PLATFORMS.md), with a script to regenerate them from the ISO.
        - New **Change Stage** menu: restart on any of the six legal stages without going back through the character and stage select. Puff Position, Puff Height and the OSD toggles carry over (a platform position the new stage doesn't have uses Center for that match); Puff's percent resets.
    - **Training Lab**
        - New **Change Stage** row in the **Stage/RNG** tab: restart on any of the six legal stages without going back through the character and stage select. Your Lab settings come with you: CPU behavior, DI/SDI, tech and getup chances, counters (including Advanced Counter), shields, percents and locks, camera/HUD/model/collision displays, game speed, Info Display, Hitbox Trails, Custom TDI, Custom OSDs, Action Log, Character RNG and recovery options. Recordings and saved positions are cleared because they belong to the old stage, and the old stage's own options (Stadium transformation, Fountain platform heights) don't carry.
        - New **Reset to Default Settings** in the **Session** and **Exit** tabs: puts every unsaved Lab setting back to how a fresh Lab starts, without leaving the match. Recordings, saved positions and saved preferences (Controls, overlays, OSD colors, Input Display) are kept.

For T5 I was working with Claude Opus 5.5 (mostly on Medium, with Extra High use for some research on character and stage swapping)

### T4 (V1.4.1T4) - 2026-10-15

- **Program changes**
    - Change the game/save ID from `TYRE01` to `TMTE01`, for Training Mode Tyro Edition :3
    - Made use of some unutilized event-storage available on the memory card slot to expand preference storage for events, without cannibalizing any pre-existing memory or event-score slots.
    - Highlighted events with Tyro-specific changes in cyan on the event select screen. The dark cyan ones I haven't put quite as much effort into making improvements.
- **Globals and all events**
    - Added **L + R + A + Start** shortcut to exit any event during gameplay or from menus, with normal cleanup and score saving; analog triggers are supported.
    - Added a global **A-Smash Release** OSD so that you can get timing feedback for how quickly you're able to let go of A when doing a smash attack.
    - Added an octagonal stick-direction diagram beside the angle in the global Wavedash OSD and Wavedash/Ledgedash HUDs. The display makes it much easier to understand what the degree means at a glance.
    - Set up logic so that in-event OSD overrides and overlays can disable the global settings you have so you don't have to exit and go back to the global menu to turn helpful/conflicting osds/overlays on/off. 
    - Made every event that I worked on (except Training Lab) remember settings that you use via the memory card.
    - Fixed the Powershield OSD, which wasn't accurately reading what frame you shielded on and wouldn't tell you if you got a successful powershield.
- **Event-specific changes**
    - **Training Lab** ([details](docs/STADIUM-TRANSFORMATIONS.md))
        - Got the Pokémon Stadium transformation selection working without having to turn Hazards On. Selected stages will go through the transitions to get to them and then stay frozen until you change settings.
    - **Attack on Shield / Reversal** ([details](docs/SHIELD-TRAINING.md))
        - Created an updated menu, adding Techchase distance presets.
        - Attack on Shield: Add a 1–5 shield-hit reaction count, Infinite Shields override, Shield DI In/Out, all five short-hop aerials and Spotdodge Shine.
        - Reversal: Remember the selected attack; add Grab, Run Up JC Grab that tracks the player, and Spotdodge Shine.
    - **Ledgedash** ([mechanics notes](docs/LEDGEDASH-MECHANICS.md))
        - Rename GALINT to **Any GALINT**; added **4 / 7 / 10 GALINT** minimums as alternate success criteria in case you want to be more strict on yourself.
        - Improved the HELP descriptions, detailing input, hand-circle timing and GALINT.
        - Add local Hitbox Trails and replaced my invincibility highlighting with **Highlight Dropped Invincibility** overlay, a red pulse that shows you when you take too long and become tangible again.
    - **Techchase**
        - Creates a new list of nine saved chance presets so you can easily swap around without having to fine tune every single percentage every time.
        - Added a new mode where you can have the CPU drop onto a side or top platform instead of on the ground with you, so you can practice platform techchasing too. Gave a drop height setting too so hopefully any character can take advantage of it.
        - Added a Spotdodge Punish setting that makes the CPU do an instant spotdodge after their tech option so you can practice punishing the spot dodge instead of the actual tech.
        - Add a local CPU Invincibility Overlay color to make it easier to see when they are invincible; overrides the global CPU invincibility overlay.
        - Saves preexisting settings like OSD, reset, invisibility and camera-mode choices, but manual percentages and camera coordinates remain session-only.
    - **Ledgechase** ([mechanics notes](docs/LEDGEDASH-MECHANICS.md))
        - An all new event that lets you choose a cpu opponent to try to fight their options from ledge.
        - Randomizes the CPU between regular get up from ledge, roll up from ledge, ledge jump, ledge attack, and even included experimental ledge hop and LedgeDash options.
        - Has a CPU 100% option so that you can see the slower animations, too
        - Tried to make flexible options for what the CPU does after their ledge option so they'll do hopefully anything you want to do. Doing attacks from ledge and trying to do falco ledgehop double laser are experimental and not finely tuned, especially not across the entire roster. There are separate settings for aerial and grounded actions, so you can have something like a falco mixing you up between ledge hop dair and ledgedash shine.
        - Added a local CPU Invincibility Overlay color so you can see what frame to punish a little easier; overrides the global CPU invincibility overlay.
    - **Powershield** ([details](docs/POWERSHIELD-TRAINING.md))
        - Added Yellow>Green overlay that shows the first frame you are actionable after laser hitstun/shieldstun/powershield.
        - Added OSD to see exactly what frame you Act out of Laser (ignoring shielding late or walking out of laser), as well as the newly corrected Powershield OSD. Also works for shieldstun so you can see how quickly you're wavedashing out of blocking the laser too.
    - **Side-B Sweetspot**
        - Semi-bugfix qol change - Reset the event after landing on stage or platforms following Side-B, instead of you needing to realize the event wasn't going to reset and jump off stage to kill yourself.
        - Created a camera zoom setting so that you can see yourself off the sides of the stage more easily on small stages like Yoshi's, instead of having to gauge where you were through the spyglass.
    - **Low Laser Puff Practice** ([details](docs/LOW-LASER-PUFF.md))
        - An all new Character-specific Tech event for Fox/Falco. Just plants a fixed startup-crouch Puff to practice shooting the lowest of low lasers without the fake-gratification of hitting the puff-crouch-idle (which is a little taller and has an easier timing)
        - Includes neutral laser/fastfall OSDs so you can see what timing you're hitting for the lasers
        - Might end up adding more characters/flavors to this event, but with these OSDs I think it sets up the best kind of groundwork to practice any laser heights.
    - **Under Fire**
        - low key totally overhauled this event to make it actually useful and worth playing and actually do something unique to practice over just ledgedash event.
        - Event now restarts automatically after hits/deaths instead of spitting you back to the event menu.
        - Changed high score from being timer-based to being count-based for how many perfect ledge refreshes you can do, so the "startup" of the event doesn't feel like wasted time.
        - Retains Session Best score that displays on screen through resets and updates/saves your high score when you exit the event.
        - Gave the event a proper menu, with options to turn off local Hitbox Trails so they're not in the way of seeing your model, and a custom overlay to highlight Dropped Invincibility which will override the global character invincibility overlay to make your mistakes more clear.
        - Created a setting to hide move animations, so that when you're trying to refresh with Fox/Falco you can see your character model more clearly instead of the flames.
        - You can now switch from the left side ledge to the right side ledge! It wasn't possible to practice refreshing on both sides in this event before. Works like ledgedash event where you can either change the setting manually or use the Dpad left-right. Also works as a nice shortcut to reset the event faster.
        - Added two event-specific OSDs to show what frame you drop off ledge (telling you if you hit the frame-perfect you need), and show you how close you were to getting a perfect refresh.

For T4 I was working with ChatGPT Sol 6.1 (mostly on High, some Medium and Ultra use)

### T3 (V1.4.1T3) - 2026-10-09

- Remember the selected event and page across sessions, restoring the cursor and scroll position on boot.
- Add numbered Fox/Falco Side-B Sweetspot distance guides that include drift, with a saved Enable Line Guides toggle defaulting to On.
- Extend the Invincibility Overlay to Marth and Roy's active grounded and aerial counter windows.
- Rework the Training Lab menu with eight category tabs, clearer option rows, descriptions and submenu previews, and apply/cancel value pickers; retain parent selections, shortcuts and existing saves.

### T2 (V1.4.1T2) - 2026-10-07

- Add saved Fixed Grid and Practice Panel OSD layouts with reserved feature positions, retained results and manual paging; Fixed Grid shows ten OSDs per page, while Practice Panel includes three previous timing results.
- Add saved OSD title colors and previews in both editors, plus separate CPU and all-OSD overrides in reorganized Global Settings menus.
- Simplify timing OSDs with compact frame counts, smaller arrows, colored hitlag/turnaround context and best-frame-relative colors; extend Act OoWait to landing and direct recovery exits.
- Replace Fox/Falco Act OoShine predictions with confirmed Jump Out Of Shine results, turnaround context and failure detection; give Jump Out Of Shine and JC Shine separate layout slots and histories, with corrected hitlag handling.
- Clarify Wavedash feedback with explicit hop types and duration-based colors, and add explicit L-cancel Success/Missed feedback.
- Fix corrupted, duplicated and overlapping OSD text by correcting native color encoding, row replacement and text sizing, with regression coverage.
- Add global Very Fast and Instant hitbox trails with player/team colors, translucent history, subfighter/projectile support and reliable cleanup across resets, restores and scene changes.
- Add a player-colored Invincibility Overlay for ledge, respawn, dodges, moves and Yoshi's double-jump armor, with reliable protection detection and rendering across respawns.
- Add Actionable Yellow>Green recovery cues and red Missed L Cancel / Run Turnaround diagnostics, with corrected detection and cue priority.
- Add full-health Infinite Shields for main fighters and subfighters.
- Expand Ledgedash with Attack/Dash goals, ledge selection, Protection Highlight, four success criteria and criterion-aware statistics; add configurable ground/platform egg targets and preserve reset behavior and randomized targets through regrabs.
- Save Ledgedash and Eggs-ercise event settings and add Reset Event Settings to both events; also correct Ledgedash's frame-advance button lookup.
- Remember human and CPU character choices across unrestricted events and saved sessions, using local fallbacks for events with required fighters.
- Consolidate saved settings into the existing 44-byte record, preserving scores, OSD choices and colors while saving every Lab overlay condition and migrating earlier Tyro settings.
- Fix memory-card crashes during settings saves and save creation by deferring saves to the initialized card service, guarding native save handling and correcting game-ID relocation.
- Centralize version metadata and give Tyro a separate disc/save identity, save caption, versioned release filenames, cross-platform patchers and matching banner/symbol-map names.
- Make partial builds rebuild modules after version/identity changes and stop ISO updates when a C module fails to compile.

### T1 (v1.4.1 T1) - 2026-09-25

- Add Eggs-ercise hitbox trails and Very Fast / Instant decay options in Eggs-ercise and Training Lab.
- Add Tyro Edition names, version labels and banners, with corrected in-game banner colors.
- Remove the restriction on AI-assisted contributions from the development guidelines.

## Changes From the Original
- New Training Lab Features:
    - Recording:
        - Reworked recording UI. Allows re-saveing existing recordings with different percents or positioning.
        - Savestates now require holding DPad right, preventing accidental savestates.
        - Set chances for slots during random playback.
        - Option to auto-restore state when the CPU performs a counter action.
        - Takeover HMN or CPU playback at any point.
        - Press DPad left/right when browsing savestates to quickly change pages.
        - Savestates can now always be saved. (May cause crashes if you save during special moves).
        - Option for the CPU to counter on hit or recording end during playback.
        - Play a recording slot as a counter action.
        - Resave Positions option will start the recording from a new position, without removing inputs.
        - Prune Positions option will start the recording from a new position, truncating inputs.
        - Re-Record mode will allow your to record over a previously recorded slot using playback takeover.
        - Start Paused option will only start the replay on your first input.
        - Add random additional percent when loading a state.
        - Slot Management menu - delete, copy, and edit slots.
    - CPU Options:
        - Random custom DI option. The CPU will pick a random option from your custom TDI.
        - CPU Shield angling options.
        - Added Wavedash counter actions.
        - Tech animations can be set invisible after they are distinguishable.
        - Added usmash OoS and all specials moves as counter actions.
        - All special moves can be used as counter actions.
        - Neutral jump action, set as the default.
        - SDI and ASDI options.
        - SDI is now set by number of inputs rather than by chance.
        - SDI and mashing are set to none by default.
        - Move CPU option.
        - Choose a port to control the CPU option.
        - CPU will use random TDI after custom TDI ends.
        - Option to reverse Custom TDI if on the other side of the player.
        - Tech lockout option. This prevents the CPU from teching in quick succession.
        - Tech trap option. This prevents the CPU from teching for a short window after being hit.
        - Added dash through and dash back counter actions.
        - Option to force shielded projectiles to always be powershielded.
    - Other Changes:
        - Alter set OSDs with the OSD menu in the lab.
        - Alter character RNG - choose misfire, nana throws, peach pulls and fsmash, and GnW hammer.
        - Added advanced counter actions - manually choose counter actions for each specific hit.
        - Added "Freeze CPU" option to freeze a CPU's hitboxes in place.
        - Set a chance to wait in miss tech.
        - Added shield health option.
        - Added new shortcut system, currently only supporting frame advance (Press Y then A in the menu).
        - Hitboxes are colored by ID and sorted by priority.
        - Game speed option.
        - Color overlays.
        - Lock percents.
        - Hazard toggle.
        - Hide stage model.
        - Item grab range display.
        - Show input and info displays for both HMN and CPU.
        - Mirror recordings.
        - The overlay, taunt, and input display options are saved to the memcard.
        - R can be used as a frame advance button.
        - Stage options to control stadium transformations and FOD platform heights.
        - Custom action state OSDs.
    - Import Menu Changes:
        - Fixed glitches when importing using a port other than port 1.
        - Fixed Sheik/Zelda transformations when loading.
        - Recordings are now filtered by the selected HMN character.
        - Cursor can now wrap.
        - Deleting replays too fast will no longer crash.
- Ledgedash Event Changes:
    - Colours have been updated to be colourblind friendly.
    - The airdodge angle is now consistent with other events.
    - Invincible grab hitboxes show like other hitboxes.
    - Added reset delay option.
    - Camera is now consistent across reset options.
    - HUD now updates and displays every frame.
    - Game speed option.
    - Swap sides on auto reset option.
    - Option to always maintain full ledge invincibility while on the ledge.
    - The GALINT frame is now correct if ledgedashing without refreshing.
    - Will no longer immediately reset on aerial.
    - Option to show current state as an overlay.
    - Sopo is used instead of both climbers.
- New Edgeguard Event:
    - Replaces Armada Shine event.
    - Learn the basics of edgeguarding Fox, Falco, Marth, Sheik, and Falcon!
    - Adjust the options the opponent uses to change the difficulty or practice specific situations.
    - Choose between preset values or manually adjust hit angle, knockback, and damage.
- OSD Changes:
    - Act OoWait OSD will trigger even with intermediate buffered actions such as a frame of walk.
    - Removed Max OSDs and Recommended OSDs options, replacing with a new OSD Position option.
    - Wavedash OSD now shows if it was a short hop or full hop.
    - Removed broken OSDs, rewriting the most important ones.
    - Added new glide toss, aerial out of double jump, special out of jump, and double jump out of jump OSDs.
    - Added new lockout timer OSDs.
    - Added new Fighter-Specific Tech OSDs with:
        - Spacies: Act OoShine and Shorten Frame.
        - Peach: Act OoFloat.
        - Yoshi: Egg Toss angle and strength.
- Bugfixes/Small Changes:
    - **Fixed cpu acting too late out of sakurai angle and other non-knockdown hits (such as fox drill).**
    - Updated to UCF 0.84 (Allows practicing with dashback out of crouch).
    - All trigger-based functionality can now be performed with analog-only triggers.
    - Nametags will now show up in C events.
    - Slow down advanced camera with R.
    - DIDraw will now show for sheik and after throws.
    - System inputs in info display will now work for ports other than port 1.
    - The lab now saves a minor savestate on boot.
    - Act OoHitstun now works after being hit by falco laser.
    - The powershield event has been rewritten and given a new laser height option.
    - Adjustable timing in Amsah tech event.
    - Jump actions no longer make the CPU self-destruct.
    - Various OSDs have been fixed.
    - Lightshield now works in recordings.
    - Added successful counters to the LCancel and Wavedash events.
    - Fix CPU DI on back throws and moves that send backwards.
    - Can now use lightshield L with DPad to adjust percents.
    - CPUs now DI DK cargo throw.
    - Samus homing missiles will target the CPU.
    - Nana will not drop shield when Popo's shield is hit.
    - Added the polling drift fix.
    - Deleting replays too fast will no longer crash.
    - Every character can be used in Amsah Tech training.
    - Removed the maximum distance in Reversal training.
    - Added getup attacks and dash attack to Reversal training.
    - Added option to move to the platform in Reversal training.
    - Infinite shields now applies to nana.
- Work in progress:
    - Reaction Tech Chase Event
    - Improving the savestate format
- Developer Features:
    - Simple and easily reproducible builds on Windows and Linux.
    - Simple to add new events - no need to touch ASM.
    - Fast recompilation on Linux using make.
    - Simplified and performant [tool](https://github.com/AlexanderHarrison/gc_fst) to extract and rebuild ISOs.
 
Shouts out to Lambardi for this gem clowning on my insane amount of settings <3
<img width="1279" height="1071" alt="tm-te hud ui" src="https://github.com/user-attachments/assets/d0ca98b1-ae42-4713-bc4c-1fc6efc2286d" />


