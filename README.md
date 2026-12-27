# Insular, v0.1-dev

A map sequencer for the M-VAVE FM-1.

Part of **[the Tessera family](https://rastapopolix.github.io/)**, free instruments for the M-VAVE FM-1. Not sure which one? [Pick by what you want to do](https://rastapopolix.github.io/#pick).

**Inspired by** [arcologies](https://norns.community/arcologies/) for monome norns and grid, by Tyler Etters / Northern
Information (GPL-3.0): the map of cells and signals, and the order of a beat, come from it.

GPL-3.0-only. On Tessera's platform (Theo Dainis), itself from Melodee (keremimo) and Felucca (Leo Kuroshita, Hügelton
Instruments).

**Status: a first test build, not yet confirmed on an FM-1.** It compiles with JieLi's toolchain (GitHub Actions, every
push) and the whole firmware runs on a PC (`./test.sh`). Maps are not saved on the FM-1: nothing is written to flash.

- [Project page](https://rastapopolix.github.io/insular/), [install](https://rastapopolix.github.io/insular/install/),
  [editor](https://rastapopolix.github.io/insular/editor/), [try it](https://rastapopolix.github.io/insular/sim/),
  [manual](https://rastapopolix.github.io/insular/manual/)

    ./test.sh         the tests
    ./build.sh        the package, tessera/build/insular*.fwsc (toolchain and SDK as for Tessera)
    web/build.sh      the site, build/site (clang, wasm-ld)
    tools/screens.py  its pictures, drawn by the firmware's own code

Or push it to GitHub: `.github/workflows/build.yml` builds the package and keeps it as an artifact.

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

OCT+ held is help (`src/help.c`): the page or cell, then whatever is touched, which does nothing meanwhile. Tapped, it is the octave.

GLO twice, SETUP: HOST (the USB-C port as host, for crow; off at every power-on), MCLK (MIDI clock out), CCLK (a pulse a
step on a crow output), IN 1 (CLK: each rise at crow's input 1 is a step). MIDI clock in (USB, TRS) is always followed.
The first use of crow sends `crow.reset()`, which stops the script on it until its next power-on.

GLO three times, SHORE: the same city from the water, to watch. The map's upper half is the far shore, its lower half the
near one; a signal walks along its shore and crosses between them by boat. Tessera's moon crosses the
sky in 32 bars, on paper its sun; PLAY starts it again. The pine grows where nothing is built. After 30 seconds without a note, a fish jumps.

## Files
`src/engine.c` the map; `src/out.c` the outputs; `src/run.c` PLAY and the clock; `src/ui.c` panel and screen; `src/shore.c` the
cells as Tessera's landmarks, and SHORE;
`src/synth.c` the voice and echo; `app/app.c` the FM-1; `src/link.c` the map over SysEx, for the editor;
`src/web.c` the browser; `docs/` the site, `web/sim.html` the simulator.

Identity `FM-1_467` ("INS" on a phone's keys): not checked against every other firmware's.
Unlike arcologies, a closed port is a wall for every cell but the GATE.
