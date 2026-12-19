# lego-movie-tweaks

> **Made with AI.** All the technical work in this repository was done by Claude, Anthropic's AI assistant: the
> reverse engineering, the code and the documentation. We worked on the live game together: I tested every step and
> decided how it had to turn out, and the result is what I was after. I did not review the code in detail; I am a
> programmer, but not a specialist in low-level/x86 or game modding. That is why I left everything needed to check,
> rebuild or improve the work here, in case someone with that experience wants to review it or take it further. See
> [docs/RESEARCH.md](docs/RESEARCH.md).

**English** · [Español](README.es.md)

**lego-movie-tweaks** is a mod for **The LEGO Movie Videogame** (PC, Steam version, `LEGOEMMET.exe`). For now it
removes the **hitches when a build device rises out of the ground or hides** and the **hitches when moving from one
area to the next within a level**.

This is where the mod starts: more improvements will follow, such as a fix for wide screens.

## What it fixes

### Stuttering

> [!NOTE]
> **The hitches have nothing to do with the frame rate itself**, but with how the game works inside: it does too much
> work in one go, and its frame limiter lowers its target while something loads. That is what the mod fixes. Whether
> you play at 60, 200 or 400 fps, they happen just the same; only that the higher the rate, the more you notice them.
>
> Tested between 60 and 120 fps. At higher rates it should work just the same, as long as the game supports them: we
> know of no documented limit, and if some very high rate causes problems, that will depend on the game and not on
> this fix.

#### Hitches with build devices

When you get close to a build spot, the device rises out of the ground so you can step in and build, and it hides
again when you walk away. Right at that moment the game hitched hard. There were two causes, and the mod fixes both:

1. **The device's animation was fast-forwarded all at once.** When the device changes state, the game advances its
   animation 2 frames at a time, all within a single frame, and recalculates the whole scene at every step. That is
   100-200 ms of CPU in one go. The mod skips those in-between steps: right after them the game itself already puts
   the animation in its end state, so the device looks and works the same.
2. **The frame limiter dropped to 30 while loading.** While something is loading, the game's limiter switches its
   target to 60 fps, and in practice to 30. Content loads when the device appears, so the game suddenly fell to 30.
   The higher your frame rate, the more you notice that drop. The mod makes the limiter keep its target while loading.
   Loading works just the same; the game simply no longer slows down meanwhile.

Tested at 120 fps: no hitches, completely smooth, and the device rises, hides and can be used as normal.

#### Hitches when changing areas within a level

When you move from one section of a level to the next, the game loads the new area in the background and, because of
the same limiter rule, dropped to 30 fps while loading. The second fix above removes these hitches too.

This was also tested at 120 fps: the transitions between areas are smooth.

## Known issues (not fixed)

### Softlock after a dialogue in the first level

In the first level, at the top of the building, when you go for the second part of the wrecking-ball plans, a
character asks you to get the workers off their coffee break. Sometimes, when that dialogue ends, the game locks up:
the camera stays on the character, nothing can be done and the game has to be closed. It is described in
[this Steam thread](https://steamcommunity.com/app/267530/discussions/0/3386168507499972175/), and it also happens on console (Xbox 360).

We tried to reproduce it in order to fix it, with and without the mod, at 120 Hz, but it did not happen again, so
what causes it is still unknown (it may depend on the resolution, the frame rate or just timing). This mod does
**not** fix it.

If it happens to you, the workaround from the thread is: right before that dialogue, pause the game, set Video and
Effects to their lowest and turn off the Extras; after the dialogue you can raise them again.

## Coming later

- A fix for wide screens.
- A **camera field-of-view (FOV)** setting. On very wide screens the game can feel zoomed in; the FOV setting
  pulls the camera back a little so you see more around you.

## Store versions

The goal is for it to work with both the **Steam** and the **GOG** versions. For now it has only been tested with the
Steam one. The GOG version usually ships the same game without Steam's protection, but its executable is not
necessarily identical, so that is still to be checked.

So that this is not a problem, the mod **does not use fixed positions in the executable**: at start-up it looks for
the code it has to fix by its shape (its byte "fingerprint") and patches it wherever it is. If the fingerprint is not
found, it changes nothing and the log says so.

For any other version, the code is open: the addresses and how each one was found are in
[docs/RESEARCH.md](docs/RESEARCH.md), so it can be adapted, by hand or with the help of an AI.

## Installation

There are no releases to download yet, so for now you have to build it from source (see
[Building from source](#building-from-source)). Ready-to-use releases are planned.

Requirements:
- The **Steam** version of The LEGO Movie Videogame.
- An ASI loader: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), Win32 build, renamed to
  **`dinput8.dll`** (the game loads DirectInput 8).

Steps:
1. Copy `dinput8.dll`, `LegoMovieTweaks.asi` and `LegoMovieTweaks.ini` into the game folder, next to `LEGOEMMET.exe`.
2. **Linux / Steam Deck (Proton):** Wine only uses a native `dinput8.dll` if you tell it to. Add this to the game's
   launch options in Steam:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Start the game. `LegoMovieTweaks.log` appears next to the `.asi`, for example:
   ```
   LegoMovieTweaks 0.1
   Stutter fix, frame limiter: on (found at 0x005BF522)
   Stutter fix, build-device animation: on (found at 0x00780255)
   ```

To uninstall, delete `LegoMovieTweaks.asi`.

## Settings (`LegoMovieTweaks.ini`)

```ini
[LegoMovieTweaks]
FixStutter = on
```

| Key | Meaning |
|---|---|
| `FixStutter` | `on` (default): no hitches with build devices or when changing areas, because the game no longer drops to 30 fps while it loads. `off`: as the original game. |

## Building from source

On Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # builds LegoMovieTweaks.asi
```

Any i686 MinGW-w64 toolchain (`i686-w64-mingw32-gcc`) works on other systems.

## How it works (short version)

- `.asi` files are ordinary Windows DLLs with another extension. The game loads the ASI loader (`dinput8.dll`) as if
  it were DirectInput, and the loader loads every `.asi` in the folder.
- The Steam executable is protected by SteamStub, which decrypts the code at start-up. The mod looks for the
  fingerprints for up to 60 seconds, until the code is decrypted.
- Each fix changes a single byte: a conditional jump becomes unconditional (`EB`). In the Steam exe they are at
  `0x5BF52F` (limiter) and `0x78027E` (device animation).

The full story is in [docs/RESEARCH.md](docs/RESEARCH.md).

## Bugs and contributing

If you find a bug, something that does not work well or a new problem in the game, for example at high frame rates, open
an [issue](https://github.com/MathiusSolis/lego-movie-tweaks/issues) in this repository. It helps a lot to say:
- in which level it happens, and when;
- your frame rate, and whether you play on Windows or Linux;
- whether it also happens without the mod;
- the mod's log file (`LegoMovieTweaks.log`).

If you want to fix it yourself, pull requests are welcome. The idea is to gather the improvements here, so that they
are useful to everyone.

## Related

The same kind of fixes for other LEGO games:
- LEGO Batman 2: DC Super Heroes: [lego-batman2-tweaks](https://github.com/MathiusSolis/lego-batman2-tweaks).
- LEGO Indiana Jones 2: The Adventure Continues: [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).
- LEGO Indiana Jones: The Original Adventures: [indy-tweaks](https://github.com/MathiusSolis/indy-tweaks).
- LEGO Pirates of the Caribbean: [pirates-tweaks](https://github.com/MathiusSolis/pirates-tweaks).
- LEGO Star Wars: The Complete Saga: [complete-tweaks](https://github.com/MathiusSolis/complete-tweaks).
- LEGO Star Wars II: [trilogy-tweaks](https://github.com/MathiusSolis/trilogy-tweaks).
- LEGO Star Wars (2005): [lsw-tweaks](https://github.com/MathiusSolis/lsw-tweaks).
- LEGO Jurassic World: [lego-jurassic-world-tweaks](https://github.com/MathiusSolis/lego-jurassic-world-tweaks).
- LEGO Marvel's Avengers: [lego-marvel-avengers-tweaks](https://github.com/MathiusSolis/lego-marvel-avengers-tweaks).
- LEGO Marvel Super Heroes: [lego-marvel-super-heroes-tweaks](https://github.com/MathiusSolis/lego-marvel-super-heroes-tweaks).
- LEGO Harry Potter: Years 5-7: [lego-harry-potter-years-5-7-tweaks](https://github.com/MathiusSolis/lego-harry-potter-years-5-7-tweaks).
- LEGO Harry Potter Collection: [lego-harry-potter-collection-tweaks](https://github.com/MathiusSolis/lego-harry-potter-collection-tweaks).

## Credits

- [PCGamingWiki](https://www.pcgamingwiki.com/wiki/The_LEGO_Movie_Videogame): the hint that the game puts most of
  its work on one core and hitches when entering new areas.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG.
- Tools: Linux `perf`, GNU binutils / MinGW-w64.

## License

GPL-3.0-only, see [LICENSE](LICENSE). LEGO, The LEGO Movie and the game belong to their respective owners. This
repository contains no game files.
