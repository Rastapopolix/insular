# Insular, v0.1-dev

A map sequencer for the M-VAVE FM-1.

Part of **[the Tessera family](https://rastapopolix.github.io/)**, free instruments for the M-VAVE FM-1. Not sure which one? [Pick by what you want to do](https://rastapopolix.github.io/#pick).

**Inspired by** [arcologies](https://norns.community/arcologies/) for monome norns and grid, by Tyler Etters / Northern
Information (GPL-3.0): the map of cells and signals, and the order of a beat, come from it.

By Theo Dainis. Coded by Claude; designed with love and an obsessive attention to detail.

GPL-3.0-only. On Tessera's platform (Theo Dainis), itself from Melodee (keremimo) and Felucca (Leo Kuroshita, Hügelton
Instruments).

**Status: a test build.** It compiles with JieLi's toolchain (GitHub Actions, every
push) and the whole firmware runs on a PC (`./test.sh`). Eight maps
are saved on the FM-1, in one flash sector.

- [Project page](https://rastapopolix.github.io/insular/), [install](https://rastapopolix.github.io/insular/install/),
  [editor](https://rastapopolix.github.io/insular/editor/), [try it](https://rastapopolix.github.io/insular/sim/),
  [manual](https://rastapopolix.github.io/insular/manual/)

    ./test.sh         the tests
    ./build.sh        the package, tessera/build/insular*.fwsc (toolchain and SDK as for Tessera)
    web/build.sh      the site, build/site (clang, wasm-ld)
    tools/screens.py  its pictures, drawn by the firmware's own code

Or push it to GitHub: `.github/workflows/build.yml` builds the package and keeps it as an artifact.

## Doors
A FOUNTAIN on DOOR (its sixth MODE) waits until it is opened, then sends once, on the next of its RATE steps. KEY is what opens it: ANY, a note C to B, or
crow's IN 1 or IN 2 (that input on DOOR in the settings). On SHORE the keys open doors; MIDI notes and crow do on every page, while it plays.

## Outputs
ENV on a LANTERN or COURT: where it plays.

| OUT | second knob | sends |
| --- | --- | --- |
| FM-1 | | the built-in voice |
| MIDI | CH 1-16 | notes over USB, held LEN steps |
| CROW | 1/2, 3/4 | 1 V/oct (0 V = C3) on the first output, a 10 ms pulse on the second |
| CROW | 1/2E, 3/4E | the same, with an envelope LEN steps long, VEL high, in place of the pulse |
| CROW | TR1-TR4 | a pulse on one output |
| JF | ANY, 1-6 | `ii.jf.play_voice`, synth mode; let go after LEN |
| W/ | ANY, 1-4 | `ii.wsyn.play_voice`, AR mode |

ENV again on a LANTERN is CARGO (off): it plays the note the signal carries, and empties it. A COURT loads each signal with the note it played (`sig_t.load`,
a scale degree). Saved in the lantern's `net`, 8 over its device.

OCT+ held is help (`src/help.c`): the page or cell, then whatever is touched, which does nothing meanwhile. Tapped, it is the octave.

HOME held, the settings (`src/menu.c`): COLOR and DAY OR NIGHT (`src/look.c`), USB HOST (the USB-C port as host, for crow; off at every
power-on), knob acceleration, lights, screen off, idle, battery (`app/device.c`), MIDI + CROW (the clocks, the key, glide, the note at 0 V, crow's
inputs), MONITOR, ABOUT. The list is `src/setup.c`, the same file as Carpincho's and Ferric's; `src/menu.c` has Insular's own rows.
SAVE keeps them. They are the FM-1's, not a map's. MIDI clock in (USB, TRS) is always followed.
The first use of crow sends `crow.reset()`, which stops the script on it until its next power-on.

## Saved maps
GLO, then SAVE: the map goes into the place it is in, or the first empty one of eight. SELECT on CITY goes on past the
starter maps to them. While PLAY runs, the write waits until 1.5 s after a stop. The map saved last comes back at power-on.

They are at `0xF9000`, with room for 3,808 bytes in all: a usual map takes 60 to 400, a full one of courts 2,186.
**Other firmwares keep things in that sector too:** Reel its presets 5-7 and settings, Tessera MIDI one of project 4's two
copies (it can be the newest). So do Achuma, Carpincho and Ferric. Each overwrites the others'. Insular asks before it writes over data it doesn't know.
The whole sector goes out and back over SysEx, for the install page (`src/link.c`, commands 04 to 06; the editor's are 01 to 03). There is no second copy, so a power cut during a save can lose all eight. Format: `src/save.c`.

## Chain
GLO five times: the saved maps in an order, 16 rows, each a map and its bars (1 to 64); LOOP, ONCE or OFF. White keys 1 to 8 fill the rows, REC adds
one, SAVE + REC takes one out, PRESETS jumps a row on the bar. Each map starts fresh, with its own tempo and key. A map changed while the chain plays keeps the
change in RAM until it is saved. The main loop makes the next map ready (`src/chain.c`); the audio only swaps it in on the bar (`src/run.c`). The chain is 13 bytes
beside the settings, so it takes no room from the maps. An older Insular still reads the maps; if it saves, the chain is gone.

## SHORE
GLO four times: the same city from the water, to watch. The map's upper half is the far shore, its lower half the
near one; a signal walks along its shore and crosses between them by boat. Tessera's moon crosses the
sky in 32 bars, on paper its sun; PLAY starts it again. KNOB 1, TIDE: the sea comes in over the map's edges and goes out again in 16 or 32 bars, KNOB 2 how DEEP (`eng_tide`,
by the step count alone). The pine grows where nothing is built. After 30 seconds without a note, a fish jumps.

## Files
`src/engine.c` the map; `src/out.c` the outputs; `src/run.c` PLAY and the clock; `src/save.c` the saved maps and settings; `src/ui.c` panel and screen; `src/chain.c` the chain; `src/shore.c` the
cells as Tessera's landmarks, and SHORE;
`src/synth.c` the voices, echo and reverb; `app/app.c` the FM-1; `src/link.c` the map over SysEx, for the editor;
`src/web.c` the browser; `docs/` the site, `web/sim.html` the simulator.

Identity `FM-1_467` ("INS" on a phone's keys): not checked against every other firmware's.
Unlike arcologies, a closed port is a wall for every cell but the GATE.
