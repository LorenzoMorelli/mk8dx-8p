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

Console (diagnostic build 18b8c60): OK [reported by the user, 30 Dec]. Not tested: 7P, other courses with route arrows.

## 4. Corrupted graphics in some Tokyo races: emulator, not the mod (30 Dec 2026)
Symptom: for a whole race the lighting is wrong (dark karts, purple road, white glow around the lights), sometimes with stretched geometry. HUD and
gameplay are normal, the log has no error and no unmapped access. The next load is usually clean.

VS races on Tokyo loaded one after the other, speed limit off, one or more frames checked per race:

| game | asynchronous shaders | races | corrupted |
|---|---|---|---|
| **without the mod, 4P** | on | 21 | **3** (one with stretched geometry) |
| code of v0.4.0, 5P | on | 12 | 1 |
| with step 14, 5P | on | 15 | 3 (one with stretched geometry) |
| with step 14, 5P | off | 15 | 0 |

- Known emulator defect, documented only to recognise it if it comes back: not an issue and not a goal of the mod.
- Both forms happen without the mod [VERIFIED]: the mod is not needed to trigger them.
- Asynchronous shaders as the trigger: likely but not proven (7 of 48 against 0 of 15, Fisher p = 0.13) [HYPOTHESIS]. Use the default (off) for visual
  tests.
- The "intermittent green tint" of 5 Nov (STATE.md) looks similar but was seen with asynchronous shaders off: link not verified.

## 5. Issues #7 and #5: objects of the other laps visible to P5-P8 (30 Dec 2026)
Report (#7, v0.4.0, 6P, Switch): on the Tour courses P5/P6 see the item boxes, coins, ramps and boost pads of all the laps; they cannot collect those of
the other laps. The author says that this is also the cause of #5 (Sydney, also a Tour course).

Same cause as the arrows, first two rows of the table in section 2: the reset at 0x1994dc..0x199544 applies to every map object with routes
(+0x1d0 != 0), not only to the arrows, and hid them in views 0..3 only. The classes read among those that override vt+0x218 (0x2bd18c, 0x1c4d10) only pass
the view on to their child objects, without a limit of 4.

6P VS race on Promenade di Parigi, asynchronous shaders off [VERIFIED in Eden]:
| code | row of item boxes before the first glide ramp, laps 1 and 2 |
|---|---|
| v0.4.0 | P5 and P6 see it, P1-P4 do not |
| step 14 (b9bc0d8) | nobody sees it, as P1-P4 |

With step 14, complete race of P5/P6: routes 1 -> 3 -> 2 -> 4 in the log, on lap 3 the same red arrows as P1-P4, finish text, 0 unmapped accesses.
[HYPOTHESIS] #5 is entirely explained by this: "collected without the animation" was not reproduced. Console: OK [reported by the user, 30 Dec].
