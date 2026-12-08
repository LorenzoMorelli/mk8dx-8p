# Step 1 – race subsystem: viewport, render target, cameras, HUD, map, pause, results

Main 4.0.1 (BID 158C0C73…), offset = decompressed main. Static analysis; no changes to the game.
Raw data in `step1_data/view_*.txt` and `view_render_loop.asm`. New tools: `tools/sitectx.py`
(function + following instructions + strings for a list of sites).

## 0. Key objects [VERIFIED]

| object | how to obtain it | relevant fields |
|---|---|---|
| **Scene** ("split" object) | `0x8ace60()` = `0x8aba80()->+0x7f8` (global manager 0x12fb388→+0x28→slot) | +0x3c array **5 × 0x18** viewports {+0 local slot, +4 active, +8 type (1 = player, other = extra), +0xc ?, +0x10 kart}; **+0xb0 table 4 × s32** local slot → viewport index (−1 = none); +0xcc split mode 0/1/2; +0xd0 1/2; +0xd4 scene type |
| **RaceConfig** | `0x8ace28()` = `…+0x800`; also `0x7e7404()->+0x10` | +0x8 mode; +0x44.. 12 karts × 0x1c; +0x180 n locals; +0x188 array 5 × u32; +0x19c; +0x1cc array 12 (kart i → local slot, −1) |
| Camera preset | global 0x1358e40 (bss), init in `0x7e98a8` | +0x14..+0x1c and +0x24..+0x60: pairs of floats (40,60 / −10,… / 75,50 / 55,60 / 33,55 / 65,22 / 18,33 / 22,65 / 65,27 / 30,60): FOV/heights; **+0x38 (mode ≠1) vs +0x50 (mode 1 = 2P)** chosen in `0x7e8b9c/0x7e8c54/0x7e8dc0/0x7e8e60/0x7e925c` |

`0x7e7af8` (helper called after each viewport in `0x7e76b8`/`0x7e7950`): zeroes +0xb0[0..1], then for
each viewport i (0..4) with active flag and slot ≠ −1: `cmp slot,#4; csel` → `+0xb0[slot] = i` (0x7e7b14-
0x7e7b20, repeated for the 5 entries at 0x7e7b24.., 0x7e7b4c.., 0x7e7b74.., 0x7e7b9c..). **Two
independent limits: 5 viewports, 4 local slots.**

## 1. From the split mode to the screen rectangles

### 1a. Who reads the mode (+0xcc): 31 sites [VERIFIED] (`view_split_readers.txt`)
| function | use of the mode | subsystem |
|---|---|---|
| 0x54798c, 0x548d20 | mode 0/1/2 → `rc_RaceView_{1P_00,2P_Ml,4P_Ml}` / `_Front_*` (other → "" 0xed6b28); reached **only via vtable** (slot 13 of 0x1289240 and 0x1289538, classes RaceView/RaceViewFront, 93 entries) | HUD: layout name |
| 0x536a10, 0x536a88 | `rc_RaceView_Cmn_00`: chooses `P_Partition_x`/`P_Partition_y`, `L_TVMap`, `L_RaceNum_00`, `L_Timer_00`, `L_BtTimer_Ml` according to mode (==1 → partition x) | common HUD (separators, TV map) |
| 0x53198c | pause: `N_Pause_00`, `P_Partition_x/y`, `L_Timer_00` per mode | pause |
| 0x547d20, 0x5486c4, 0x548e2c, 0x550438, 0x547f78 | RaceView pages: HUD positioning per mode (`L_ItemBox_00`, `L_Rank_00`, `L_Coin_%02d`, `L_CameraPlay_00..03`, `L_Finish_00`, `L_BtScore_00`) | HUD per view |
| 0x7e8b9c, 0x7e8c54, 0x7e8dc0, 0x7e8e60, 0x7e925c | mode==1 → preset +0x50 otherwise +0x38 of the global 0x1358e40, written in `[obj+0x160]+0x138..0x14c` | camera (FOV per 2P aspect) |
| 0xe0d14, 0x118104, 0x119978, 0x7db7ec | mode==0 / ==1 → float constants (0xed599c: 10000, 90000, 1.2, 85, 0.85, 57.29, 110, 130; 0xed5dcc..) | camera/effects (distances, FOV, 1P/2P) |
| 0x884ec, 0xcf640, 0x1ee78c, 0x294b00, 0x534bb4, 0x534ccc, 0x5504f4, 0x108a2c, 0x328104, 0x39d4c0, 0x50f38c, 0x5198e0, 0x52759c | `cmp #1/#2` → 2P/4P branches (audio, effects, results `L_Result`, battle `TeamColor`) | various |

All the sites compare with 0, 1 or 2: **a mode 3/4 always falls into the "other" branch** (mostly the one
of 4P), except 0x54798c/0x548d20 which return an empty string.

### 1b. Where the rectangles are born [HYPOTHESIS with verified anchors]
- The NVN calls are indirect: `nvnCommandBufferSetViewport` / `SetViewports` / `SetScissor` are
  resolved in `0x5856cc..0x585730` and saved in `[[0x130b2b8]]`, `[[0x130b2c0]]`, `[[0x130b2c8]]`
  [VERIFIED]. The only reader of `[0x130b2b8]` outside the loader is `0x582c94` (viewport wrapper, 2
  callers: 0xa83d24, 0xa83eac = gfx/agl level), `[0x130b2c0]` also from `0x61e1c8` [VERIFIED].
- No constant 1280/720/640/360 as `mov` immediate (0x44a00000: 0; 0x44340000: 4; 0x44200000: 1;
  0x43b40000: 4) and no table of normalised rectangles found in rodata: [HYPOTHESIS] the rectangles
  per view are computed by the gfx layer from (mode, viewport index) with fractions ½/¼ built
  via `fmov` immediates, in the code 0xa83xxx. **Verification proposed for step 2**: log hook on
  `0x582c94` (x/y/w/h per view) and on the scissor wrapper, in a 2P and 4P race: it is faster and safer than
  continuing statically.
- Render target: not identified statically (allocations via agl, no string). [HYPOTHESIS] a
  single 1280×720 color/depth target with viewport+scissor per view (consistent with `P_Partition_*` in the
  common layout and with the fact that 2P uses different FOVs instead of different targets).

### 1c. Per-view rendering loop [VERIFIED]
`0x7e9b04` (called from 0x86cb5c): for each object of the list `[this+0x40]` (count `[this+0x38]`),
for each viewport `i` in **0..3** (`cmp x25,#4` at 0x7e9c0c) with type (+0x44)==1 and active flag: looks for
the object with `[obj+0x169] == viewport.kart (+0x4c)` and calls `vfunc+0xb8(slot)`. The objects are
created by `0x110298` (`Jugem`, alloc 0x3d0 at 0x1102a8, ctor `0x7e80ec` which copies index and kart into
+0x168/+0x169): they are the per-view Lakitus, keyed by kart. Another 97 sites iterate the viewports with stride
0x18 and read +0x40 (`view_vp_iter.txt`): 0x3cbd94 and 0x15e5e0 (4 each), effects/sounds
(0x3d01c.., 0x107238.., 0x14ee70 `HandleELink::fade`), item HUD (0x510460 `N_ItemCount_All_00`),
0x7d2610, 0x80d670, 0x7ac59c… all with the pattern `cmn #−1 / cmp #5` (clamp to 5 viewports).

## 2. Cameras
- Per view there is no explicit array in the main that I have identified: the camera is part
  of the view/player object (+0x160 → block with +0x12c..0x14c FOV/preset) [VERIFIED for the fields,
  HYPOTHESIS for the ownership].
- Named classes: `RecorderKartCamera`, `ReplayCamera`, `IntroCamera`, `CameraEngine` [VERIFIED,
  strings]. `ReplayCamera`/`Race_Watch` indicate that a camera can follow any kart:
  for the "ghost" views 5-8 of step 2 it is advisable to reuse the Watch/Replay path (camera on a
  CPU kart) [HYPOTHESIS].
- FOV presets 1P/2P: new 6P aspect (424×360 ≈ 1.18) and 8P (320×360 ≈ 0.89): a third/fourth set is needed
  in the global 0x1358e40 and a branch in 0x7e8b9c & co. (5 functions, same pattern `cmp w8,#1; csel`).

## 3. HUD
- The HUD views are **pages** of the pages enum: `RaceView0..3` (indices 103-106) and
  `RaceViewFront0..3` (108-111) [VERIFIED, `img/pages.txt`]: 4 fixed instances per type, with vtable
  0x1289240 (RaceView) and 0x1289538 (RaceViewFront), 93 entries each. The pages are created from the
  framework's page table (like `CharaParts`, 0x4be854): for 6/8 views **4 more enums and 4 more
  instances** are needed (or dynamic reuse), plus the allocation of the page object.
- Per view: `0x547f78` (ItemBox/Rank, loop `L_CameraPlay_00..03`), `0x5486c4` (Coin `L_Coin_%02d`,
  BtScore, Fade), `0x548e2c`/`0x549044` (Finish), `0x550438` (goal SE). Scale/position per mode via the
  partitions of the common layout (`P_Partition_x/y`, in 4.0.1 also `P_Partition_y3l/y3r/y4l/y4r`
  [VERIFIED in stepA3]), which the code 0x536a88 chooses with `cmp mode,#1` → the choice needs extending.
- Map: `L_TVMap` in the common layout (0x536a88); per-local-player icons not isolated (hypothesis:
  in the common RaceView, not per view).
- Result pages: `L_Result_%02d` (0x53f3b4, 0x541e1c, 0x542024, 0x542214; stride 0xe8, 12 rows =
  kart standings, not local players), `L_Screen_%02d` (0x528e14, stride 0x360) [VERIFIED xref;
  the loop bound is not an explicit `cmp #4`: to be verified at runtime].
- `WinLogo/FinishLogo` 0x54fea8: cycles **karts 0..11** calling `0x86e8e4(i)` (kart → local slot)
  and `0x852d1c(i)` → no limit 4 here [VERIFIED].

## 4. "Local slot" API (0x86e800–0x86fa00) [VERIFIED, `view_accessors.txt`, `view_localslot_callers.txt`]
| accessor | limit | callers | use |
|---|---|---|---|
| 0x86eb1c(slot) | `slot<=3`, `+0xb0[slot]<=4`, then viewport.kart | 34 | kart of local player `slot` (HUD 0x5198e0/0x519724/0x51fc04, menu 0x4f9ccc.., audio 0x3bc010 ×12, 0x869a14 ×12, effects 0x27418/0x27b34/0x283a4 ×4, 0x14d0c0 ×4) |
| 0x86eb84(slot) | `slot<=3` → `+0xb0[slot]` | 2 | viewport index of the local |
| 0x86ebf8(slot) | `slot<=3` | 12 | ? (same pattern) |
| 0x86e894(i) | `i<4`, reads viewport +0x3c/+0x40 | 1 | |
| 0x86e93c/970/9b8/a04/a50 | 5 "viewport k" functions (cmp #1/#3) | 0 (vtable) | |
| 0x86edb4 / 0x86f074 | `cmp #5, #0xc, #4` on RaceConfig (+0x180, +0x198, +0x44..) | 1 / 26 | kart ↔ local |
| 0x86ef2c | `cmp #4` ×3 | 15 | |
| 0x86f154 | n locals: `[cfg+0x8]==4 → +0x19c` otherwise `+0x188[clamp 5]` | 1 (0x7e76b8) | |
| 0x86f384/0x86f3e4 | `cmp #3/#2/#1/#0` → 4-case switch | 8 / 13 | |
| 0x86f624 | `cmp #8` | 7 | (8 = already existing: team/online?) |
| 0x86e8e4(i) | `i<=0xb` → `+0x1cc[i]` | 39 | kart i → local slot |

The per-player controllers (`0x8be03c..0x8be9d0`, 12 functions, all callers of 0x86eb1c) are in the
input subsystem (another fork).

## 5. Pause and results
- `0x53c818`: chooses `rc_Page_RacePause` / `_Sg` (`[obj+0x24]&0x10`, `[obj+0x8]==2`) [VERIFIED];
  `rc_Page_RacePause_SgOunce` (with `L_SwitchBtns8pl_00..07`) is not named: for 5-8 a third
  literal and the button logic for 8 are needed (in the Ounce layout the panes are `L_SwitchBtns8pl_00..07`).
- `0x53198c` pause: partitions per mode (`cmp mode`) → extend to 3/4.
- Results: `L_Result_%02d` = 12 rows per kart; local players are highlighted through
  `0x86e8e4(kart)` (returns slot ≥0) → no array at 4 identified here [partially VERIFIED].

## 6. Proposal for modes 3 (6P) and 4 (8P)
1. `0x7e76b8`: after `cmp w24,#2` add `n in 5..6 → mode 3, 6 slots` and `n in 7..8 → mode 4, 8
   slots`; extend the viewport array from 5 to 9 (5 + 4) by **relocating** the Scene (size unknown: it must be
   read from its allocator; hook on the ctor) or by moving the array into our own memory and redirecting the 98
   sites with stride 0x18 (too many: better to relocate the object with tail padding if the layout allows it;
   the fields after +0xb0 must be rechecked).
2. `+0xb0`: table 4 → 8 (0x7e7af8 ×5, 0x86eb1c, 0x86eb84, 0x86ebf8 and the ~20 `cmp #5` readers): all
   identical patterns `cmp #3`/`cmp #4; csel`: IPS patch of constants where the array is at the tail, otherwise
   hook.
3. `0x54798c`/`0x548d20`: replacement hook: mode 3 → `rc_RaceView_6P_Ml`/`_Front_6P_Ml`, mode 4 →
   `rc_RaceView_8P_Ml` (Front 8P does not exist in the RomFS: use `_Front_6P_Ml` or 4P [HYPOTHESIS]).
4. `0x536a88`/`0x53198c`: partitions `P_Partition_y3l/y3r` (6P) and `y4l/y4r` (8P) + x.
5. Pages: 4 enums `RaceView4..7` and `RaceViewFront4..7` in the pages table (hook on the factory) or
   cyclic reuse of the 4 pages with a different viewport (to be measured).
6. Cameras: preset 0x1358e40 +2 sets, branch in the 5 functions 0x7e8b9c..; for the views 5-8 of step 2
   Watch/Replay cameras on CPU karts.
7. Geometry: RootPane 424×360 (6P) and 640×720 (8P, authored at 2×) → 3×2 rectangles of 426.67×360 and 4×2
   of 320×360 [HYPOTHESIS: to be confirmed with the log of 0x582c94].

## 7. Summary table
| address | function | what it limits | type | allocation/ctor | proposed change | risk | dependencies |
|---|---|---|---|---|---|---|---|
| 0x7e7760-0x7e776c | 0x7e76b8 | max split mode 2, max slots 4 | logic | Scene (0x8ace60) | hook: modes 3/4 | low | everything else |
| 0x7e7844, 0x7e78e0 | 0x7e76b8 | 5 viewports (`cmp #5`) | fixed array Scene+0x3c ×5 ×0x18 | Scene ctor (to be found: writes +0x7f8 of the manager) | relocate Scene or array | high (98 sites) | 1 |
| 0x7e7b14.. (×5) | 0x7e7af8 | 4 slots (`cmp #4`) | fixed array Scene+0xb0 ×4 | same | table 8 | medium | 2 |
| 0x86eb2c, 0x86eb94, 0x86ebf8 | accessors | `slot<=3` | constant | – | IPS `cmp #7` | low | 3 |
| ~20 sites `cmn #-1; cmp #5` | effects/audio/HUD | 5 viewports | constant | – | IPS/hook | medium | 2 |
| 0x7e9c0c | 0x7e9b04 | 4 viewports in the Lakitu loop | constant | – | IPS `cmp #8` | low | 2 |
| 0x5479b4.., 0x548d48.. | 0x54798c/0x548d20 | 3 layout names | logic | vtable slot 13 | replace hook | low | RomFS 6P/8P |
| 0x536a64/0x536a8c, 0x531c58 | common HUD / pause | partitions per mode | logic | – | hook | low | layout `P_Partition_y3/y4` |
| 0x7e8bd0 (+4 fn) | camera preset | 2 FOV sets | table 0x1358e40 | 0x7e98a8 | +2 sets, branch | medium (aesthetic) | 1 |
| enum 103-111 | RaceView/Front pages | 4+4 instances | pages table | pages factory | +4+4 enums or reuse | high (framework) | 1,3 |
| 0x53c838.. | 0x53c818 | 2 pause layouts | logic | – | third name `_SgOunce` + 8 buttons | medium | step 7 |
| 0x582c94 | nvn viewport wrapper | – | – | – | **log hook (step 2)** | none | – |

## 8. Partial verdict (this subsystem only)
The "scene" side is tractable: two constants (5 viewports, 4 slots) replicated in uniform patterns and three
choice functions (mode, layout name, partitions). The unknowns that decide the cost are (a) the
size/allocation of the Scene object (array to be relocated) and (b) the HUD pages, which the framework
instantiates from a fixed enum. Both are clarified with two log hooks in step 2 (Scene ctor via
0x8aba80/+0x7f8, pages factory) before writing logic. Not found statically: the computation of the
rectangles and the render targets (gfx layer 0xa83xxx; verify with the hook on 0x582c94).
