# Automated tests in Eden (virtual keyboard)

Lets the assistant drive the game without the maintainer (authorised on 30 Dec 2026, on condition that Eden is put back as it was).
Screenshots, logs and saves stay outside the repo (scratchpad).

## Procedure
1. Eden closed: `tools/debug/eden-state.sh backup` (settings, MK8D saves, sd:/mk8dx-8p, list of screenshots).
2. `tools/debug/eden-testkeys.py`: gives each player their own keys (table in the script header).
3. `MK8DX_LOG=1 scripts/build.sh`, `scripts/deploy.sh`, `RENDERDOC=0 setsid scripts/run-eden.sh` (about 30 s to the title), startup checks of
   CLAUDE.md. The deploy overwrites the mod build in Eden's folder and the backup does NOT include it.
4. `tools/debug/vkbd.py "steps"` (syntax in its header). It types only while Eden is the active window: the PC must be left alone.
   `grab:FILE` is the quickest way to see the screen. `ctrl+u` toggles the speed limit (off: 100-200 FPS, tests take half the time).
5. Close Eden (kill command of CLAUDE.md), `tools/debug/eden-state.sh restore`: must print "restored and verified". Remove only the
   screenshots taken by the test (it lists them).

All commands need `EDEN_DIR`.

## Menu sequences (A = `c`, B = `x`)
| step | keys |
|---|---|
| title -> main menu | `q+e:0.8 w:4` (L+R must be held) |
| main menu: "Multiplayer", then number of players | `s:0.04 w:0.6`, then one `d:0.04` per step to the right (starts at 2) |
| confirm; Controller Applet (opens for N >= 5 and the first time) | `c:0.1 applet w:2` |
| mode (the cursor remembers the last one) | up `hold:w:0.04`, down `s:0.04` |
| first 8P character selection: spread the cursors | `b:0.1 f*2:0.2 g*3:0.2 h*4:0.2 o*5:0.2 [:0.1 ]:0.1 y:0.1` (remembered later) |
| VS: characters, variants, kart (x3), rules, items, cup, course, OK | `c` each, about 2 s apart; stop and look before the course |
| loading + intro | about 16-25 s, then hold `c` |
| end of a Baby Park race at 200cc | about 95-110 s holding `c` with the limit off |
| results -> next course | `c*9:1.6`, `w:5`, then `c` (course) and `c` (OK) |
| pause -> quit -> main menu | `m:0.1 w:1.5 s:0.05 w:0.5 c:0.1 w:1.5 c:0.1 w:13` (earlier key presses are lost or pick a wrong N) |
| battle | arena, OK, loading; 3 minutes of game = about 110 s with the limit off |

- Sanitizer run: set `use_gdbstub=true` (and `use_gdbstub\default=false`) after the backup, start Eden, after 14 s `tools/debug/start.sh`, then
  `recloop.sh` in background; the title comes after about 60 s. One `Unmapped ReadBlock` at pc-4 when gdb connects is normal.
- If the title is left alone the demo starts: `c`, wait about 10 s, then L+R.
- With the limit off a 0.15 s press moves the cursor twice: use 0.04 s in the menus.
- `w:` is always "wait": hold the key W with `hold:w:SECONDS`.
- Control check of one player: X = rear view (`5` = P5 ... `8` = P8): only that cell turns round.
- Log checks: `aud8: listener count A -> B (split S nLocal N ...)` for every race (nLocal = locals really in the race), 0 `Unmapped`.
