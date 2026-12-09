# Stack memory

How much stack the game leaves our code during a match, and how to measure it. The numbers come from `build/Start.dol` (NTSC 1.02) and `GTME01.map`; each game function's frame is the `stwu r1,-N(r1)` in its prologue.

## The main stack

- **One thread runs everything.** The scene loop, every GObj think and draw, Training Mode's events and the Slippi Gecko codes' draws all run on the main thread. The only other thread the game starts (`OSCreateThread` from 0x80397DA4) is for crashes: its callers are `Exception_ReportReadWriteCrash` and 0x80228AB4 next to it.
- **It's exactly 64 KB:** 0x804DEC00 to 0x804EEC00, growing down. `__init_registers` (0x80005340) loads r1 = 0x804EEC00, and `__OSThreadInit` (0x8034AC04) records that top and the bottom, 0x804DEC00, for the default thread.
- **Below it are the game's constants.** 0x804D79E0 to 0x804DEC00 is `.sdata2`, the r2-relative constants (r2 = 0x804DF9E0), mostly floats. An overflow overwrites them.
- **Overflow detection:** `__OSThreadInit` writes 0xDEADBABE at the bottom (0x804DEC00).
  - At debug level 3 or higher (`stc_dblevel`, `DB_DEBUG_ROM` or `DB_DEVELOP`), the scene loop calls `OSCheckActiveThreads` each frame (0x801A5000). That compares the marker and calls `OSPanic` if it's gone.
  - At the normal level (0, `DB_MASTER`) nothing checks it, so an overflow shows up later as wrong physics or a crash.
  - To catch one in Dolphin, set a write memory breakpoint on 0x804DEC00.

## How deep the game is when our code runs

The game's frames from `__start` to a GObj's think or draw in a match:

| Function | Frame (bytes) |
|---|---|
| `__start` | 8 |
| `main` | 40 |
| `Scene_Main` | 32 |
| `Scene_ProcessMajor` | 48 |
| `Scene_ProcessMinor` | 56 |
| the per-frame loop (0x801A4D34, `updateFunction` in the map) | 80 |
| **Think:** `GObjProc` (0x80390CFC), which calls each GObj's think | 48 |
| **Draw:** `CameraTaskScheduler` (0x80390FC0), which calls each camera's render | 16 |
| **Draw:** the match camera's render (0x800301D0) | 96 |
| **Draw:** `GObjGXLink` (0x80390ED0), which calls each GObj's draw | 48 |

A think starts about 312 bytes down and a draw about 424, so the game itself uses under 0.5 KB of the 64 at that point.

## Interrupts

Interrupts run on whatever stack is active, so one that arrives during our code is added on top of it. `__OSDispatchInterrupt` is 40 bytes. Each handler's own frame is about 740–760 bytes, since most copy an `OSContext`:

| Handler | Frame (bytes) |
|---|---|
| `__VIRetraceHandler` | 760 |
| `EXIIntrruptHandler`, `TCIntrruptHandler` | 760 |
| `DecrementerExceptionCallback` (alarms) | 752 |
| `__DSPHandler`, `__DVDInterruptHandler` | 744 |
| `__AIDHandler`, `__AISHandler`, `__ARHandler` | 736 |
| The GX handlers | 736 |

The callbacks they run (audio, retrace, pads) aren't measured, so budget a few KB for interrupts.

## What our code uses

- **Threat Range Lines Gecko codes:** 3,848 bytes at the deepest (Opponents; You 3,840, All 3,832). The path is the draw (8), its body (3,328), `ThreatLines_PlanHop` (480) and `ThreatLines_FlyLaunch` (32). It was 4,912 through `ThreatLines_DoubleJump` (1,304) until the run's double jump line was commented out (T11). The plan lives on the stack because a Gecko code's `.bss` would be part of the code.
- **Training Mode's Threat Lines** keep the plan in static memory (`threat_plan`) instead.
- **Infinite Shields' draw** copies 384 bytes of colors onto the stack.

## Leeway

That leaves about 60 KB for any one think or draw: 64 KB, less the game's 0.5 KB and a few KB for interrupts. The biggest user so far takes 3.8 KB. A few KB of locals is fine. Something in the tens of KB belongs in static memory or the heap, which also keeps room for whatever Slippi's codes add to the same path.

## Measuring

- **Our C:** compile with the build's flags plus `-fstack-usage -fcallgraph-info=su`. The `.su` file lists each function's frame, and the `.ci` file is the call graph, which gives the deepest path. The Gecko codes' flags are in `build_code` in `scripts/build_invincibility_gecko.py`. For example:

      powerpc-eabi-gcc -O2 -ffreestanding -fno-builtin -msdata=none -mcpu=750 -fPIC -fvisibility=hidden \
          -ffunction-sections -fdata-sections -fno-jump-tables -fno-unwind-tables \
          -fno-asynchronous-unwind-tables -fno-stack-protector -w -fstack-usage -fcallgraph-info=su \
          -c slippi-gecko-codes/threat-range-lines/overlay.c -o overlay.o

- **The game:** look up the function in `GTME01.map`, disassemble `build/Start.dol` there with `powerpc-eabi-objdump`, and read the `stwu r1,-N(r1)` near the start.
