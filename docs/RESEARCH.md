# Reverse-engineering notes

All addresses are for the **Steam** `LEGOEMMET.exe` (PE time stamp `0x537A0B8E`, image base `0x400000`, no ASLR).
There are no symbols: meanings were inferred from code and live experiments. The code is in
`src/legomovietweaks.c`.

Work was done on Linux (CachyOS, Proton, DXVK) with the game running at 120 fps, and every change was checked in
game by a human player.

## 1. Getting the code

The exe is SteamStub-encrypted. `tools/dump_text.py PID EXE OUT` copies the decrypted `.text`/`.rdata`/`.data` of
the running game into a copy of the exe, which can then be disassembled (`objdump -d -M intel`). Under Wine most of
the exe's code (`0x401000`-`0x104A000`) is mapped as anonymous memory, so perf shows it as `perf-PID.map` instead of
the exe, but raw addresses are still right.

## 2. The symptom

The game hitches hard whenever a **build device** (the spot where you press a key to start building something) rises
out of the ground as the player gets close, and when it hides again as the player walks away. PCGamingWiki says the
game puts most of its work on the first core and stutters when entering new areas.

## 3. First cause: the device animation is fast-forwarded

A perf recording of the whole process (`perf record -p PID`, then samples binned per thread in 100 ms slots) showed,
on the main game thread, full-core bursts of **100-200 ms** at the rhythm of the player walking to and from the
device. A second recording with frame-pointer call chains (`--call-graph fp --user-callchains`; DWARF unwinding is
not allowed for a normal user here) placed the bursts:

- Most samples were inside `0x7FA630`, a recursive walk over a scene-node list (`next = [node+0x0C]`) that checks
  dirty bits in `[node+0xBC]` and updates the nodes that need it. A full walk is expensive because it visits every
  node.
- Its caller in the bursts was `0x780200` (called from `0x78D5A3`). That function:
  1. updates the whole hierarchy once: `0x7FA630(root, 1, 1, -1.0)` at `0x78024D`;
  2. then **loops from frame `[esi+0x98]` to frame `[esi+0x9C]` in steps of 2.0** (`fadd qword [0x1190C68]` = 2.0),
     and in every step sets the animation time (vtable `+0x48`), calls `0x7EADD0` and the recursive `0x780020`, which
     again walks the hierarchy (loop `0x78028A`-`0x7802CC`);
  3. finally sets the time to 1.0 (`fld1`) and updates once more (`0x7802D0`).

So when the device changes state, its whole animation is simulated step by step in a single frame. The loop is
entered through `jp 0x7802D0` at `0x78027E` (taken only when the start/end comparison is unordered). Making it
`jmp` (`7A` → `EB`) skips the loop and goes straight to step 3, which already leaves the animation at its end state.
The loop also ORs together the return values of `0x780020` into the function's result (`bl`); with the loop skipped
that result is 0. No visible or gameplay difference was found: the device rises and hides as before and can be used
normally.

Live test (one byte written through `/proc/PID/mem`): the bursts dropped to about 50 ms, so the hitch was smaller but
still there.

Pattern used by the mod (`k_fastfwd`), from `0x780255`:

```
D9 86 9C 00 00 00   fld  [esi+0x9C]
D9 5C 24 0C         fstp [esp+0xC]
D9 86 98 00 00 00   fld  [esi+0x98]
D9 5C 24 08         fstp [esp+8]
D9 44 24 0C  DD 54 24 0C  D9 44 24 08  D8 D1  DF E0  DD D9  F6 C4 41
7A 50               jp   <after the loop>          <- EB
```

plus checks: `fadd qword [2.0]` at `+0x5E`, and the jump target (`+0x7B`) holds `8B 16 DD D8 D9 E8` (`fld1`).

## 4. Second cause: the frame limiter drops to 30 fps while loading

perf could not place the remaining ~50 ms, so a temporary diagnostic `.asi` was used (`tools/frame_diag.c`, the same
tool as in lego-batman2-tweaks):
- it hooks `IDirect3DDevice9::Present` through the vtable and timestamps every frame;
- a watchdog thread, whenever the current frame is older than 25 ms, suspends the presenting thread, copies `eip` and
  the first game return addresses on its stack, resumes it, and only then resolves module names (calling the loader
  while the thread is suspended can deadlock the game);
- per long frame it logs the length and the most frequent locations.

Result: hundreds of long frames of **30-38 ms** (30 fps), with the main thread sleeping in `Sleep` called from
`0x5BF5FA`, inside the frame limiter `0x5BF450` (called once per frame from `0x5C021C`). The limiter picks its target
frame rate like this:

```
5BF4EA  fld [0x11C34F4]          ; 10000.0 (uncapped), or the user's limit [0x195AC98] when set
5BF522  mov ecx, [0x1953CE4]
5BF528  call 0x591310            ; returns ([ecx+0x74] == 0): "the streamer is idle"
5BF52D  test al, al
5BF52F  jne 0x5BF553             ; idle: keep the target          <- EB
5BF531  fld [0x1193454]          ; 60.0
5BF53B  cmp byte [0x195C222], 0
5BF541  je ...
5BF543  fld [0x118E5BC]          ; 30.0
```

and then sleeps until that frame time has passed. So whenever something is loading (for example the content of a
build device), the game is capped at 60 or 30 fps. This is the same rule found in LEGO Batman 2 and LEGO Pirates of
the Caribbean. Making the jump unconditional (`75` → `EB`) keeps the normal target while loading. Live test: no
hitches at all, "smooth as butter". The same fix also removed the hitches when moving from one area of a level to the
next, which load the new area in the background.

Pattern used by the mod (`k_limiter`), from `0x5BF522`:

```
8B 0D ?? ?? ?? ??   mov  ecx, [streamer]
E8 ?? ?? ?? ??      call idle
84 C0               test al, al
75 22               jne  <keep target>             <- EB
D9 05 <60.0f>       fld  [60.0]
D9 5C 24 08         fstp [esp+8]
38 1D ?? ?? ?? ??   cmp  [slow], bl
74 0A               je
D9 05 <30.0f>       fld  [30.0]
```

with both constants checked (60.0 and 30.0).

## 5. The mod

`LegoMovieTweaks.asi` scans the exe's `.text` every 100 ms for up to 60 s (the code is only there once SteamStub has
decrypted it), requires exactly one match of each pattern, and writes `EB` over the conditional jump. Each patch is
logged on its own. Both patches are controlled by `FixStutter` in `LegoMovieTweaks.ini`.

## 6. Leads not followed

In the 50 ms that were left after the first patch, part of the time was a message handler (`0x823E..0x824180`) that,
for one event type, walks the level's whole entity list (`[edi+0x5C]`, `next = +0x24`) comparing ids. It no longer
matters after the limiter fix, but it is a possible source of CPU spikes in busy levels.

## 7. Softlock after the coffee-break dialogue (not fixed)

[Steam thread](https://steamcommunity.com/app/267530/discussions/0/3386168507499972175/): in the first level, after the dialogue where a character asks the player to get the workers
off their coffee break, the camera stays on him and the game no longer responds (also reported on Xbox 360; the
workaround in the thread is to lower Video/Effects and turn off Extras right before the dialogue). It happened once
to the tester on Windows. On Linux at 120 Hz it could not be reproduced, neither with both patches nor with the
original game (no mod files, unmodified exe). The likely shape is a script waiting for an event that it misses
because of timing, but without a reproduction nothing was confirmed. If it can be reproduced, the game should be left
frozen so the main thread and the script state can be inspected.
