# Step 1 – Catalog of the "maximum 4 local players" assumptions (main 4.0.1)

Static analysis, no changes to the game. Offset = decompressed main; IPS = +0x100.
Details and disassemblies: `step1_input.md`, `step1_menu.md`, `step1_race_view.md`, `step1_race_core.md`,
raw data in `step1_data/`. Reconstructed structures: `../STRUCTS.md`.

## 1. Key objects (access chain) [VERIFIED]
- `system = (*(*0x12fb388))->[0x28]`; subsystem table at `system+0x190`.
- **settingsA** = `system+0x240` (accessor 0x86f7bc, 1398 callers = current settings);
  **settingsB** = `system+0x248` (0x86f7d4, being edited by the menu). Layout (reset 0x86ec8c): +0x8 mode,
  +0x24 flag, +0x44 12 kart entries × 0x1c, +0x180 n locals, +0x184 humans, +0x188 u32[5] locals per
  console (0x86f154 reads [0] or +0x19c if mode==4), +0x1a0 path.
- **raceMgr** = `system->[0x190]->[0x800]` (0x8ace28, 319 callers): +0x50 n karts, +0x58 12 kart ptrs,
  +0x17c s32[4] local→player (0x86ebf8), +0x1cc s32[12] local→kart (0x86e8e4, clamp 12),
  per-device tables +0x98/+0xa0/+0xa8 (7 entries).
- **Scene** = `system->[0x7f8]` (0x8ace60): +0x3c viewport 5 × 0x18, +0xb0 s32[4] slot→viewport,
  +0xcc split mode (0/1/2), +0xd4 scene type (table 0xf732dc, 7 cases).
- **InputSystem** (ctor 0x7e4554 → 0x7c53ec): device list +0x190/+0x188/+0x18c; NpadDevice
  (0x7128 B, ctor 0x5fbce0) **already at 9 slots** {0..7,0x20}; 4 Controllers (0x298 B, idx 0..3) + handheld (8).
- **Menu config** (singleton 0x12fae70 → +0x30): +0x1fa4 count (int, never compared with 4),
  +0x1fa8 mode.
- **Character selection**: base class ctor 0x4bc844, Multi 0x4bcc4c (+0x8c0 = 4), alloc 0xa28
  (factory 0x4091d0/0x4091fc/0x409228); only per-player array +0x904 stride 8 × 4.

## 2. Already ready for 8 (no changes) [VERIFIED]
| what | evidence |
|---|---|
| nn::hid wrapper: 9 npad ids, 9 slots of 0xc40, setter `cmp #8`, join/merge/disconnect id ≤ 7 | 0x5fbdc8, 0x5fbde4.., 0x5fc290 |
| Vibration: 18 VibrationTargets (9 pads × 2), clamp 9 | 0x7ca0c0, 0x7cae18 |
| raceMgr local→kart 12, race pages per local 0..11 | 0x86e8e4, 0x54fea8..0x5500a4 |
| settings: 12 kart entries, 16 entries, 5 consoles | 0x869180/0x869040 |
| Player count page: 7 buttons `L_Btn_00..06` (2–8) always created | 0x4383c4 state 1 |
| Menu config +0x1fa4: int, 25 readers none with `cmp #4` | fieldmap_401.txt |
| Results `L_Result_%02d` × 12, victory logos for 12 karts | 0x54fea8 |
| Eden: `Player7/Player8` in hid_types.h, `player_0..7_*` in qt-config.ini | eden-repository |

## 3. Consolidated table of the changes
Type: C = constant, A = fixed array to be relocated, L = new logic (hook). Risk L/M/H (low/medium/high).

### Input / controller (step 3)
| address | function | what limits | type | where | change | risk | dep. |
|---|---|---|---|---|---|---|---|
| 0x7c54a4-ac | 0x7c53ec | `SetSupportedNpadIdType(0xf72e48,5)` | C | – | call again with 0xf554ac, 9 (post-ctor hook or IPS) | L | – |
| 0x7c54b0 | 0x7c53ec | `orr w1,wzr,#4` → 0x5fc290 queried pads | C | – | 8 (IPS 1 instr.) | L | – |
| 0x7c54e4-0x7c55bc | 0x7c53ec | loop 4 Controllers (0x298 B, ctor 0xa7f1a0) + handheld | L | alloc 0x5faba8 | post-ctor hook: create idx 4..7, register them in `[sys+0x190]` (capacity `[sys+0x18c]` to be read at runtime) | M | – |
| 0x8bf158 | accessor | `cmp w19,#5`, array 5 ptr `[[0x1306e70]]+0x58` | A 5×8 | filler not found statically | relocate to 9 or REPLACE hook; 185 callers with idx ≤ 4 today | M | step 3 (GDB) |
| 0x8be248 / 0x86ebf8 | accessors | `cmp #3`; raceMgr+0x17c s32[4] | C + A 4 | race-system ctor | REPLACE hook of the 2 functions on a table relocated to 8 | M | raceMgr layout |
| 0x7c5794 / 0x7c5740 | raceMgr | tables +0x98/+0xa0/+0xa8 (7), loop unrolled 4 towards 0x7ce168 | A 7 + L | raceMgr ctor | tables ≥10, generalised loop | M | device index = position in the list |
| 0x7caf0 / 0x7ce88 | accessors | global table `[0x12fb230]` clamp 5 | A 6 | lazy init 0x7cb44 | extend to 10 after checking the use | L | – |
| 0x49ea60 | applet | 4 identification colours | data | – | 8 colours (optional) | L | – |
| 0x422efc (0x422f28-80) | kart selection | enables exactly 4 controllers (4 `cset hi`) | L | – | hook: loop 0..count | M | 0x8bf158 extended |

### Menu / flow / character selection (step 4–5)
| address | function | what limits | type | where | change | risk | dep. |
|---|---|---|---|---|---|---|---|
| 0x4d9460-90 | 0x4d92e8 | id 0x17..0x1a → dialog | L | – | hook: for 0x17..0x1a run the branch 0x4d9774 with count = id-0x13 and multi mode | L | – |
| 0x4d9894 | 0x4d92e8 | `cmp w21,#4; b.gt` | C | – | 8 | L | – |
| 0x4d99a8 | 0x4d92e8 | `str count,[cfg+0x1fa4]` + 0x869180(raceCfg,count,1,0) | – | – | none | – | – |
| 0x4bcc70 | ctor Multi 0x4bcc4c | `+0x8c0 = 4` slots | C | factory size 0xa28 | 4 → count (5..8) | L | – |
| 0x4091d0/1fc/228 | page factories | alloc 0xa28 | A | 0x5902d0 | 0xa28 → 0xa68 (+4 slots × 8) with array at the tail | L | – |
| +0x904 (17 clamps + 20 accesses, 30 functions) | selection class | array 4 × 8 | A | ctor 0x4bc844 | relocate to the object tail (8 entries): ~37 mechanical sites (IPS patch of the offsets/clamps or hook) | M | 95 `cmp #4/#5` to be reviewed one by one |
| 0x4be854 / 0x12797f0 | CharaParts layout page | 3 entries (Single/WiFi/Multi) | L | – | hook: Multi with count>4 → `mn_Page_Lyt_CharaParts_6pl/8pl` (strings supplied by the module) | M | RomFS |
| 0x4bee60 | `L_CameraPlay_00..03` | 4 names, null-safe | – | – | none (absent in the 6pl/8pl layouts) | L | – |
| 0x4bd9dc (0x4bd9a4) | per-slot window animations | NULL pane for slot ≥ 4 in the Multi layout | L | – | with the 8pl layout the windows `N_Window_00..07` exist; verify the names searched | M | step 5 |
| 0x4b11cc / 0x4b19a4 | selection window | array +0x218 (stride 8) and +0x2a8 (stride 16) of another object | A? | – | to be verified at step 5 | M | – |

### Race: viewport / cameras / HUD / pause (step 2, 6, 7)
| address | function | what limits | type | where | change | risk | dep. |
|---|---|---|---|---|---|---|---|
| 0x7e7760-6c | 0x7e76b8 | max mode 2, max slot 4 | L | Scene | hook: n 5-6 → mode 3 (6 slots), 7-8 → mode 4 (8 slots) | L | all |
| 0x7e7844, 0x7e78e0 | 0x7e76b8 | 5 viewports (`cmp #5`) | A Scene+0x3c 5×0x18 | Scene ctor (to be found: writes manager+0x7f8) | relocate the Scene (allocate it bigger) and move the array; **98 sites** use stride 0x18 / `cmn #-1; cmp #5` | **A** | 1 |
| 0x7e7b14 (×5) | 0x7e7af8 | 4 slots (`cmp #4; csel`) | A Scene+0xb0 s32[4] | same | table at 8 (relocated) | M | 2 |
| 0x86eb2c, 0x86eb94, 0x86ebf8 | local slot accessors | `slot<=3` | C | – | `cmp #7` (IPS) | L | 3 |
| 31 readers of +0xcc | various | comparison with 0/1/2 | L | – | for modes 3/4 almost all fall in the 4P branch (ok); 0x54798c/0x548d20 → replace hook with 6P/8P names | L | RomFS |
| 0x7e9c0c | Lakitu loop 0x7e9b04 | 4 viewports | C | – | `cmp #8` | L | 2 |
| 0x536a64/8c, 0x531c58 | common HUD / pause | partitions per mode (`cmp mode,#1`) | L | – | hook: use `P_Partition_y3*/y4*` | L | layout |
| 0x7e8bd0 (+4 fn) | camera presets | 2 FOV sets (0x1358e40, init 0x7e98a8) | table | – | +2 sets for 6/8 views (aesthetic) | M | 1 |
| page enum 103-106 / 108-111 | page factories | 4 RaceView + 4 RaceViewFront fixed | table | factory | +4+4 pages (or reuse) | **A** (framework) | 1,3 |
| 0x53c838 | 0x53c818 | 2 pause layouts | L | – | third name `rc_Page_RacePause_SgOunce` + 8 buttons | M | step 7 |
| 0x582c94 | nvn viewport/scissor wrapper | geometry not in rodata | – | – | log hook at step 2 to obtain the rectangles | – | – |

### Race core (no structural changes)
| address | what | state |
|---|---|---|
| settings+0x180/+0x188 | writer not reached via accessor (member pointer or vfunc 0x3df768/0x3df78c) | to be verified with a watchpoint in Eden (step 4) |
| item | per kart (12) in the map/TV; slot per view in the HUD | step 6 |
| audio | no listener import: internal engine; [HYPOTHESIS] listener per viewport in the 98 sites with stride 0x18 | step 6 |
| replay/ghost | only UI strings, no array 4 found | low risk |
| LAN | local count in the packets not traced | out of scope, high risk if used |

## 4. Count and estimate
| type | no. of sites | notes |
|---|---|---|
| constants (IPS or 1-instr. hook) | 9 | 0x7c54b0, 0x4d9894, 0x4bcc70, 0x86eb2c/94/f8, 0x7e9c0c, npad table, 0x8be248 |
| arrays to be relocated | 6 structures | Scene viewport (5→9) + slot (4→8); controller ptr (5→9); raceMgr +0x17c (4→8) and +0x98/a0/a8 (7→10); selection +0x904 (4→8); global 0x12fb230 (6→10) |
| mechanical sites that follow the arrays | ~98 (Scene) + ~37 (selection) + ~185 (0x8bf158, already ok if the accessor is replaced) | the bulk of the work and of the risk |
| new logic (hook) | ~12 | modes 3/4, names of race/pause/selection layouts, HUD partitions, controllers 4..7, loop 0x422efc, 5-8 menu branch, ghost cameras, +RaceView pages |
| not determinable statically | 4 | Scene ctor, filler of the controller array +0x58, writer of settings+0x180, viewport geometry (0x582c94) → GDB/log hook |

## 5. Go/no-go verdict
**GO, with two conditions.** The "extend, don't rewrite" model holds: the hid level is already at 8+1, the
race tables are at 12, the player count page already has the buttons, the count is an int. The limits
are constants and six fixed arrays; the new logic is limited to maps (mode→layout, mode→partitions).
Conditions:
1. **Scene**: relocating the viewport array (5→9) means touching ~98 sites that iterate with stride 0x18 and
   `cmp #5`. Alternative to try in step 2: keep the 5 viewports and add 4 "extra
   viewports" in a parallel array managed by the module, intercepting only the per-view loop (0x7e9b04) and
   the renderer; if the per-view renderer is too intertwined, step 2 shows it immediately.
2. **Fixed HUD pages** (4 RaceView + 4 Front): the page framework has an enum and a factory; adding
   8 pages is an intervention on the framework. Alternative: instantiate the extra pages from the module reusing
   the RaceView class (same ctor) without going through the enum.
Residual risks: performance (8 views on Switch 1), LAN not supported, `L_CameraPlay` absent in the
6pl/8pl layouts (already null-safe), writer of settings+0x180 to be found at runtime.

Recommended order: step 2 (view prototype with CPU cameras: solves the two conditions) → step 3
(input: all local to the game level) → step 4 → step 5 → step 6 → step 7.
