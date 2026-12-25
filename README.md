# Insular, v0.1-dev

A map sequencer for the M-VAVE FM-1, after arcologies by Tyler Etters / Northern Information (GPL-3.0, monome norns).
GPL-3.0-only. On Tessera's platform (Theo Dainis), itself from Melodee (keremimo) and Felucca (Leo Kuroshita, Hügelton
Instruments).

**Status: a first test build, not yet confirmed on an FM-1.** It compiles with JieLi's toolchain (GitHub Actions, every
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

## Outputs
ENV on a BELL or COURT: where it plays.

| OUT | second knob | sends |
| --- | --- | --- |
| FM-1 | | the built-in voice |
| MIDI | CH 1-16 | notes over USB, held LEN steps |
| CROW | 1/2, 3/4 | 1 V/oct (0 V = C3) on the first output, a 10 ms pulse on the second |
| CROW | 1/2E, 3/4E | the same, with an envelope LEN steps long, VEL high, in place of the pulse |
| CROW | TR1-TR4 | a pulse on one output |
| JF | ANY, 1-6 | `ii.jf.play_voice`, synth mode; let go after LEN |
| W/ | ANY, 1-4 | `ii.wsyn.play_voice`, AR mode |

GLO twice, SETUP: HOST (the USB-C port as host, for crow; off at every power-on), MCLK (MIDI clock out), CCLK (a pulse a
step on a crow output), IN 1 (CLK: each rise at crow's input 1 is a step). MIDI clock in (USB, TRS) is always followed.
The first use of crow sends `crow.reset()`, which stops the script on it until its next power-on.

## Saved maps
GLO, then SAVE: the map goes into the place it is in, or the first empty one of eight. ALGORITHM on CITY goes on past the
starter maps to them. While PLAY runs, the write waits until 1.5 s after a stop. The map saved last comes back at power-on.

They are at `0xF9000`, with room for 3,808 bytes in all: a usual map takes 60 to 400, a full one of courts 2,186.
**Other firmwares keep things in that sector too:** Reel its presets 5-7 and settings, Tessera MIDI one of project 4's two
copies (it can be the newest). Each overwrites the other's. Insular asks before it writes over data it doesn't know.
There is no second copy, so a power cut during a save can lose all eight. Format: `src/save.c`.

## Files
`src/engine.c` the map; `src/out.c` the outputs; `src/run.c` PLAY and the clock; `src/save.c` the saved maps; `src/ui.c` panel and screen;
`src/synth.c` the voice and echo; `app/app.c` the FM-1; `src/link.c` the map over SysEx, for the editor;
`src/web.c` the browser; `docs/` the site, `web/sim.html` the simulator.

Identity `FM-1_467` ("INS" on a phone's keys): not checked against every other firmware's.
Unlike arcologies, a closed port is a wall for every cell but the GATE.
