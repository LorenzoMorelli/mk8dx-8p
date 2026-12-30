# Step 14 – finish text and route arrows for P5–P8 (issue #6)

Offsets of the 4.0.1 main. Claims are [VERIFIED] (address, log or Eden screenshot, not published) unless marked otherwise.

## 1. Finish text
- The text is not in `RaceView` (the page with position, lap, coins) but in a second page per viewport, `RaceViewFront`. Retail registers it only
  for slots 0..3 (0x406d74..0x406dcc, ids 0x6a + slot); the show/hide function 0x5358d0 is unrolled over the same 4 + 4 pages.
- Its `onCreate` obtains the slot from the id (0x548e58, `sub w20,w8,#0x6a`).
- Patch: 4 free ids (0x73, 0x79, 0x7e, 0x87) registered with the same factory on the layers of views 4..7 (`RacePagesSetupHook`), slot mapping in
  `FrontSlotHook` (0x548e58), show/hide in `RacePagesShowHook` (0x5358d0). If one of the ids is in use, or the slot hook is missing, no page is
  registered and the log says `H2: no finish pages`.
- Lakitu with the flag was already present for P5–P8; it can be hidden by the position panel of the cell.

## 2. Route arrows (courses whose route changes with the lap, e.g. the Tour ones)
Three limits of 4 on the same path:

| where | retail | extension |
|---|---|---|
| 0x112f5c, per frame: shows the arrows of the route the kart is on | loop over views 0..3 (0x1131a4), 4 states in the object | `RouteArrowHook`: same computation for views 4..7, states in the module, reset in the ctor hook 0x112c14 |
| 0x1994dc..0x199544, reset of a map object with routes (+0x1d0 != 0): hides it everywhere | unrolled for views 0..3 | `RouteObjResetHook` (0x199548): views 4..7 |
| hologram arrows, vt 0x1233e80: a particle effect emitted once per view | 4 ELink users, 4 + 4 handles, 4 flags, 4 timers inside the object (+0x218..+0x48c), loops `cmp #4` | second block for views 4..7, the game's functions run again with the blocks swapped |

Arrows made of models (e.g. vt 0x1215aa8) only need the first two rows: their view masks are already u16.

Second block (`arrow8`):
- created in 0x2ff32c with the allocator the game uses for the first four users (0x5fa960, current heap). The destructor (0x19cba8) does not free the
  users in retail either: they go away with the heap of the scene. The object -> block table is a ring of 64 entries (Tokyo uses 6 per race); an entry
  is dropped when an object is created again at the same address.
- 0x2fe7bc (init), 0x2fe8b0 (per frame) and 0x2ff194 (stop) run a second time; init then sets the view masks to 1 << 4..7. 0x2fe0ac (reset) also places
  the object on the ground, so only its per-view part is repeated. The frame counter +0x204 is outside the block: it is restored between the two calc passes.
- the two places of 0x2fe8b0 that use the loop index as a view (0x2fea7c, 0x2fed8c) get `view = index | w1`, w1 = 4 in the second pass.

## 3. Tests in Eden (30 Dec 2026, diagnostic build)
| test | result |
|---|---|
| 8P Tokyo, two races in a row, with the sanitizer | P5–P8 see the same arrows as P1–P4 on every lap (first corner: none on lap 1, red arrows on laps 2 and 3); finish text in P5–P8 (seen in race 2; 8P Baby Park earlier); 0 stops |
| 5P Sunshine Airport (complete) and 5P Tokyo, same session | finish text of P5 seen in Tokyo; 0 stops. The Tokyo race had corrupted graphics, see below |
| 4P Tokyo, complete race | arrows and finish text as before, no `arrow8` object created, 0 unmapped accesses |
| startup | 395 / 655 trampolines, 34 `patch 7d`, no unexpected word |

Not tested: 6P/7P, other courses with route arrows, hardware.

## 4. Corrupted graphics in some 5P Tokyo races (open, not caused by these changes as far as the tests show)
Symptom: for a whole race the lighting is wrong (dark karts, purple road, white glow around the lights); once also stretched geometry. HUD and
gameplay are normal, the log has no error, no unmapped access and no full descriptor ring. The next load is usually clean.

| build | 5P Tokyo races | corrupted |
|---|---|---|
| with these changes | 5 | 2 (4th race of a session, severe, with stretched geometry; 3rd race of another one, lighting only) |
| before these changes (code of v0.4.0, log build) | 12 | 1 (9th race, lighting only) |

So the lighting form exists without these changes [VERIFIED]. The samples are too small to compare the frequencies, and the severe form was only
seen with the new build. No path from the new code to it was found: for a view without a player 0x86f64c returns -1 and the game skips it, as it does
for P3/P4 in a 2P race. Probably the same problem as the "intermittent green tint" of 5 Nov in STATE.md [HYPOTHESIS]. Conditions: Eden with
asynchronous shaders ON (the maintainer's current setting, not the default) and the speed limit off. Next: same loop with asynchronous shaders off,
then without the mod.
