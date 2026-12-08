# Step 1 – Race object, local players, items, audio, replay (main 4.0.1)

Raw data: `step1_data/core_writers.txt` (broad heuristic), `core_writers2.txt` (register tracing),
`core_86e8e4_callers.txt`, `core_8bf158_callers.txt`. Offset = decompressed main.

## 1. Access chain [VERIFIED]

*(extract of the game's disassembly removed)*
0x86f7bc has 1398 callers, 0x8ace28 319: they are the two central objects of the race.

## 2. Race settings (settingsA/B) – reset 0x86ec8c [VERIFIED]

Layout from the reset (`stp/stur` at 0x86ec9c–0x86eda4) and from the accesses:

| offset | type | meaning | proof |
|---|---|---|---|
| +0x00 | u32 | 0 (race type; ==1 at 0x54ff10) | 86eca0 |
| +0x04 | u32 | 5 | 86eca0 |
| +0x08 | u32 | mode (==4 at 0x86f158/0x7e77f8/0x869e0c; 3 = ?, 5/7 = online at 0x139c98) | 86eca0, 3df7d0 |
| +0x10..+0x1c | u32×4 | 2,2,2,0 (class/rules) | 86ecb4 |
| +0x24 | u16 | flag (bit4 read by 0x7e7708) computed by 0x86ef2c from the mode | 86ef3c–86ef58 |
| +0x28..+0x43 | | 0x2b=3, 0x28/0x40 u16, 0x30..0x3f = -1 | 86ecbc–86ecdc |
| **+0x44 + i·0x1c, i<12** | kart entry | {+0 u32 4 (type: 4=empty), +4 u32 2, +8..+0x17 s32 -1×4 (character/kart/tyres/wing), +0x18 u16 0}; cbnz on +0 = slot occupied (0x86f64c), `madd ×0x1c` with clamp 12 (0x7e7824) | 86ece0–86ed90, 7e7824–7e7838 |
| **+0x180** | s32 | number of human local players (limit of the loops 0x7e7794, 0x8722f0) | 7e7794, 8722f0 |
| **+0x188** | u32[5] | players per "view set": 0x86f154 returns [+0x188+clamp5(0)·4] = [+0x188], or [+0x19c] (index 4) if mode==4 | 86f154–86f190 |
| +0x19c | u32 | as above for mode 4; written by the menu (0x4fb020, from settingsB) | 4fb00c–4fb020 |
| +0x1a0 | u32 | course id (cmp 0x3f/0x5a/0x5e/0x65 at 0x1730e8/0x7e8400..); written by 0x41ff38, 0x4f9e54, 0x4fb274, 0x501c64/0x501cf0 (B), 0x3df7bc (=0x10) | core_writers2 |
| +0x1d8 | u8 | flag (0x173118) | |
| +0x1f8 | u32/u16 | (0x1c5638, 0x1e0754, 0x256684) | |

Note [VERIFIED]: the last entry (i=11, 0x178..0x193) overlaps +0x180/+0x188: the reset writes it
differently from the others (`stp x8,xzr,[0x178]`, `stp xzr,xzr,[0x188]`). [HYPOTHESIS] the useful table is 11
entries + count fields, with a generic clamp to 12 in the code; to be confirmed in Eden by reading settingsA
during a race (watchpoint on +0x180).

Writers of +0x180/+0x188 [NOT FOUND via accessor]: the tracing (core_writers2) shows only
writes to +0x1a0/+0x19c/+0x8/+0x44/+0x178 through settingsB; +0x180/+0x188 are written through
a pointer kept elsewhere or by a structure copy (no `memcpy` seen with base 0x240/0x248).
[HYPOTHESIS] the player/character selection page writes settingsB through a member; the site is
found with a hardware watchpoint in Eden on settingsB+0x180 (step 4). The functions that write
+0x180/+0x188/+0x19c/+0x1cc at the same time on other objects (0x64a00, 0x3f96b0, 0x8be478, ...) do NOT
call the accessor (verified: `accessor_calls=0` for all 16) and belong to other classes.

Copy A←B: not identified statically; the direct callers of 0x7e7404/0x7e741c outside the accessors
are 22 (0x1082e4, 0x3a1f48, 0x3d5efc.., 0x3df754/78, 0x4db2b8/3ec/464, 0x4fb00c, 0x7e5340): they read +0x8
or pass the object to virtual callbacks (0x3df768 `blr [vt+0x38]`, 0x3df78c `[vt+0x48]`). [HYPOTHESIS] the
copy happens in the vtable called at 0x3df768/0x3df78c; to be confirmed with the debugger.

## 3. Race manager (raceMgr = 0x8ace28) [VERIFIED]

| offset | type | meaning | proof |
|---|---|---|---|
| +0x50 | s32 | number of karts in the race (compared with indices in 0x52d32c, 0x541c44) | 3fa00+8, 52d330 |
| +0x58 | ptr | array of 12 kart pointers (`ldr x9,[x8,w0,sxtw #3]`), kart+0x4c, +0x68 fields | 869d08, 872320 |
| **+0x1cc + i·4** | s32 | kart of local player i (0x86e8e4: i≤11 otherwise -1); initialised to -1 for 0x1cc..0x1f3 (10 entries) in the ctor 0x7eae0–0x7eb0c | 86e8e4, 7eafc |

So the "local player → kart" map already has 10–12 places [VERIFIED: clamp 12 and init 10×-1]:
it is NOT a limit at 4. The 39 callers of 0x86e8e4 (core_86e8e4_callers.txt) pass a computed index or
iterate over the count (+0x180, 0x7e77ac, 0x8722f0) or over 12 (0x872334 `cmp x21,#0xc`, 0x3fa00, 0x3bc2ac,
0x5233ac...). The 12 consecutive functions 0x54fea8…0x5500a4 (one per index 0..11: `mov w0,#i; bl 0x86e8e4;
tbnz w0,#31; bl 0x852d1c(i)`, flag byte at page+0x70+i) show that the race page (region
0x54fxxx) is already written for 12 possible local players. [HYPOTHESIS] leftover of the "12 locals" mode
of the Wii U/LAN version; useful anyway: it must not be extended.

Loops with a real limit (core subsystem):

| address | function | limit | type | change | risk |
|---|---|---|---|---|---|
| 0x7e7844 `cmp x26,#5` / 0x7e78d8 `cmp w11,#5` | 0x7e76b8 split | 5 viewports (0x18 B at scene+0x3c) | fixed array in the scene object (ctor 0x7e7950: fields 0x3c..0xb0 initialised by hand) | relocate: larger scene object (+3×0x18) or external table; extend the 2 loops | medium (other fork: viewport) |
| 0x86f154 `cmp w8,#5` | n players | u32[5] at settings+0x188 | index always 0 or 4: no extension needed; the VALUE must be able to be 5..8 | low |
| 0x7e77c4/0x7e77a8 stack buffer sp+0xc (11 words) | 0x7e76b8 | 11 local players | local buffer | none (≥8) | – |
| 0x8722fc `cmp w8,#5` | 0x8722c8 | same u32[5] of +0x188 | as above | none | – |
| 0x86e8e4 `cmp w19,#0xb` | local→kart | 12 | none | – |
| 0x8bf158 `cmp w19,#5` | controller of player i | array 5 (other fork: input) | relocate to 8+1 | high (30 callers, core_8bf158_callers.txt: menu 0x4dc1a0–0x5034d4, race pages 0x51b8e8–0x54080c, framework 0x8b014c–0x8b4d68; they pass a computed w0 or 0) |

## 4. Items per player [PARTIAL]
The race page functions that start from the kart of local i (0x532b8c: `L_TVMap`, `L_CharaIcon_%02d`,
`L_ExploIcon_%02d`, `L_Prison_%02d`; 0x54cb44/0x53646c: `P_MapDummy_00`) iterate over the 12 karts and use
0x86e8e4 for the local: the map/TV is per race, not per view. The item slot per view was not
identified in this subsystem (expected in the HUD `rc_RaceView_*`, HUD fork). [HYPOTHESIS] items are
per kart (12) and the HUD shows them per view: no 4-array on the object side.

## 5. Audio [VERIFIED partial]
No `nn::atk`/`nn::audio` import of listener type in the main (`grep nn3atk main_imports.txt` = 0; the atk
strings found are symbols inside sdk.bin). The audio engine is integrated in the main (sead/aal):
no game "Listener" string. [HYPOTHESIS] the listeners are per viewport and follow the viewport
array (5): to be verified in step 2 by looking for who reads scene+0x3c for the audio.

## 6. Vibration [VERIFIED partial]
17 sites `nn::hid::VibrationTarget::VibrationTarget()` + 1 `VibrationPlayer`, 2 `SetVibrationDeviceHandle`,
9 `Stop`. [HYPOTHESIS] one target per controller (array parallel to the controllers, input fork); to be extended
with the controller array.

## 7. Replay/ghost/save [HYPOTHESIS]
Strings: `Race_Replay`, `ReplayCamera`, `rc_Page_RaceReplay`, `UIHeap_LoadGhost`, `L_GhostRace_00`.
No structure per local player identified; the MKTV replay records the 12 karts. Low risk;
to be verified only when an 8-player race reaches the end (highlight reel).

## 8. Network/LAN [VERIFIED]
`LocalPlayerNum` appears only in the telemetry (0x3860fc, 0x388d14: play report). The local count
in the LAN/Pia packets was not traced: high risk if LAN is used with >4 locals; out of scope
(goal: a single console).

## Summary table (core subsystem)

| address | function | what it limits | type | ctor/alloc | change | risk | dependencies |
|---|---|---|---|---|---|---|---|
| settings+0x180 | – | local count | value (written by the menu, site to be found) | reset 0x86ec8c | no structure; the menu must write 5..8 | low | step 4 |
| settings+0x188[5] (0x86f154, 0x8722fc) | n per view set | 5 sets | fixed array but index 0/4 | 0x86ec8c | none | low | – |
| raceMgr+0x1cc[12] (0x86e8e4) | local→kart | 12 | fixed array | 0x7eae0 | none | – | – |
| 0x54fea8…0x5500a4 | race page per local i | 12 stubs | logic already at 12 | – | none | – | – |
| scene+0x3c[5] (0x7e7844, 0x7e78d8) | viewport | 5 | fixed array in scene object | 0x7e7950 | relocate to 8 + extend modes | medium | viewport fork |
| 0x8bf158 | controller per player | 5 | fixed array | input fork | relocate | high | 30 callers |
| settings kart entry (+0x44, 12×0x1c) | karts in race | 12 | fixed array | 0x86ec8c | none | – | – |

Partial verdict (core): the race data core (karts, local→kart map, race page) is already
sized at 12; the real limits are outside this subsystem (viewport 5, controller 5, UI).
It remains to find in Eden who writes settings+0x180/+0x188 (watchpoint) and the B→A copy.
