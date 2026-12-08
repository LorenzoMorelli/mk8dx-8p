# Step 5 – criterion not reached: 8 simultaneous cursors (6pl/8pl layout with 6/8 active slots)

Date: 2 Nov 2026. Reached as an alternative: **two-round** selection with 4 cursors (step5_charsel.md), which brings 8
locals with independently chosen character and kart up to the race init.

## Reference: official Switch 2 interface (user's screenshots, step5_data/ref_switch2_*.jpg, not in git)
- Character selection: **8 simultaneous panels**, 4 per side in a column (left: yellow, red, orange, magenta;
  right: cyan, green, blue, orange), each with a **3D kart preview** and a coloured name tag; **8 cursors**
  on the same character grid (coloured frames). It matches `mn_CharaKartSlct_8pl` (N_Player_00..07 at ±340 x,
  y 344/186/28/-130, L_KartSlot scale 0.3): the layout already loaded with `MK8DX_LYT8=8` is the official one.
- Kart selection: **8 slots**, two columns of three-part selectors (body/tyres/glider) with a frame in the player's colour,
  3D preview and kart name at the sides, `-/+` and magnifier for each slot.
This is the goal of the step: the two-round selection is an intermediate step.

## What is missing for 8 simultaneous cursors (catalogue verified on the disassembly, step5_plan_A1 §3.4, A2 §2.2-2.5, §3.3)
| component | limit at 4 | sites | estimate |
|---|---|---|---|
| UI framework cursor selector | object 0xb8 B (0x8bafcc) with 4 states of 0x20; per-frame input p=0..3 unrolled (0x8b0084-0x8b00d0); cursor update 0x8b01f8-0x8b0224; 19 `cmp #4` clamps in 0x8ae1e4..0x8b16b4 | relocation of the object + rewrite of 2 loops + 19 patches | high |
| per-player focus | PageMgr+0xc68 ptr[4] (0x8bd5f8, 0x8bd6d8 `cmp x20,#4`), immediately followed by +0xc88 | cannot be extended in place: REPLACE hook of 2 functions | medium |
| cursor memory / graphic objects | `[[0x1306e70]]+0x60` int[0x88][4]; `0x8bf228()+0x1d0` ptr[4]; page 0xe +0x1d0 ptr[4] (3D preview panels, 0x49ae1c) | new tables + remapping; 4 more 3D panels in the layout of page 0xe (the layout has 4) | high |
| CharaWin pages per slot | id 0x28..0x2b (factory 0x40918c); 17 sites `0x28+i`; link +0x660 ×4; mask +0x1a8 with unrolled if 0..3 | 4 extra pages on free ids (0x64..0x67 [HYPOTHESIS]) + trampoline 0x8bf0ec with remapping by return address + ctor 0x4b28a4 | high |
| selection class | +0x904 [4] (72 accesses / 39 clamps in 3 classes: a1_904_reloc.txt), +0x928 code [4], +0x660 link [4], unrolled init 0x4b80a0-0x4b8294, factories 0xa28 | relocation to the tail of the object (114 words) + ctor hook | medium (mechanical) |
| CharaParts page | w20 panels (done, A1-M1); colours/animations for 8 | – | low |
| kart page | +0x39c, +0x460 [4] (0x4c2948, 0x4c154c…), unrolled zeroing 0x4c157c, selectors for slots 4..7 (L_KartSlot_04..07), `cmp w11,#4` 0x4c16d4, 0x49ae1c panels [4] | relocation + onEnter hook | medium |
| per-player config | 13 contiguous `int[4]` arrays cfg+0x1fb4..+0x2074 with ~50 clamps | shadow arrays in the module + hook on setters/readers | medium |
| 3D previews | 4 fixed positions of the Multi (screenshot 5c) | layout of page 0xe / cameras | unknown |
| bit 4 of +0x1a8 | touch pad (step5_plan_C) collides with slot 4 | move the touch to bit 8 in 4 sites (`C-bis`) | low |

## Why we stopped
Dozens of sites in five subsystems of the UI framework with partly unknown semantics (page 0xe, graphic cursors,
PageMgr): high risk of 1-4P regression and of weeks of work, against a working alternative (two rounds).
The 8pl layout can still be loaded with `MK8DX_LYT8=8` but, without this work, it shows static panels.

## If we want to proceed
Recommended order: A1-M2 (relocation of +0x904, testable in isolation in 1-4P) → extra CharaWin pages + H-A2-4 → selector and
PageMgr → +0x8c0 = N → kart page → shadow config → 8pl layout + page 0xe. Prerequisite: race with 8 locals stable (step 6),
otherwise the end of the flow cannot be verified.
