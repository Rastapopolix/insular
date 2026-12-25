# Insula (working name), v0.1-dev

A map sequencer for the M-VAVE FM-1, after arcologies by Tyler Etters / Northern Information (GPL-3.0, monome norns).
GPL-3.0-only. On Tessera's platform (Theo Dainis), itself from Melodee (keremimo) and Felucca (Leo Kuroshita, Hügelton
Instruments).

**Status: never run on an FM-1.** The whole firmware runs on a PC (`./test.sh`); the package has not been compiled with
JieLi's toolchain yet. Maps are not saved: nothing is written to flash, and a map is gone at power-off.

    ./test.sh         the tests
    ./build.sh        the package, tessera/build/insula*.fwsc (toolchain and SDK as for Tessera)
    web/build.sh      the browser version (clang, wasm-ld)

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

## Files
`src/engine.c` the map; `src/out.c` the outputs; `src/run.c` PLAY and the clock; `src/ui.c` panel and screen;
`src/synth.c` the voice and echo; `app/app.c` the FM-1; `src/web.c`, `web/page.html` the browser.

Identity `FM-1_467` ("INS" on a phone's keys): not checked against every other firmware's.
Unlike arcologies, a closed port is a wall for every cell but the GATE.
