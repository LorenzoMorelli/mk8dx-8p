# Step 1 – catalog "max 4 local players": MENU / FLOW, CHARACTER SELECTION, PLAYER→KART

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main; IPS = +0x100. Raw data in `step1_data/menu_*.txt`.
No change to the game.

## 1. Flow from the "N players" button to the race [VERIFIED]

Mode page 0x4d7ba4 (strings `L_Single_00/L_Multi_00/L_Online_00/L_LocalCom_00`, `L_SubBtn_00..06`) creates
4 "number of players" sub-pages (class ctor 0x437e24, alloc 0x418 at 0x5902d0) with parameter 0/1/2/3
(0x4d7c74/0x4d7cd8/0x4d7d38/0x4d7d9c → `str w8,[x20,#0x3cc]` at 0x437e6c). Page 0x4383c4 switches on
[this+0x3cc] (table 0xf27094):

```
state 0 -> 0x438860 : 1 button (L_Btn_00)                 [Single]
state 1 -> 0x43891c : 7 buttons L_Btn_00..06 + T_Num_00   [Multi: 2..8 players, 5-8 are always created]
state 2,3 -> 0x438410 : 2 buttons (L_Btn_00, 01)          [Online 1-2]
state 4,5 -> 0x438578 : 4 buttons (L_Btn_00..03)          [LocalCom 1-4]
state 6,7 -> 0x43882c : 1 button
```
Buttons 5-8 do not depend on flags: the page was extended in 4.0.1 (+1076 B, step3) and that is all.

Event handler 0x4d92e8 (this, ev): ev+0x8 = id, ev+0x28 = type. Table 0xf295e8 (id-0x14) → cases:
- id 0x15..0x16 → 0x4d9774: `w21` = count (2 or 3/4), `w22` = mode; at 0x4d99a8 **`str w21,[cfg+0x1fa4]`**,
  then `0x869180(raceCfg=0x8ace28(), count, 1, 0)` and 0x13d56c(mode).
- id 0x17..0x1a (5p-8p) → 0x4d9460: dialog, count NOT stored (0x4d9894 `cmp w21,#4; b.gt 0x4d9928`
  sets w22=0 for the generic branch; the 5-8 branch does not get there).
- Config singleton (0x12fae70/e78/e80 → +0x30): +0x1fa4 = number of local players (int, ctor 0x3fd32c);
  writers: 0x4d99a8 (direct), and 11 sites via `add x0,cfg,#0x1fa4; bl 0x3fd5a4` (0x469340, 0x490de4,
  0x4b72d4, 0x4b7384, 0x4bb898, 0x4bbc14, 0x4bbc88, 0x4c0864, 0x4c3c14, 0x4c9318, 0x5324f4, 0x5353fc:
  `step1_data/menu_1fa4_readers.txt`). 0x3fd5a4(field*, src, count) calls 0x8bf158(count) and 0x8be068.

### 1.1 Readers of cfg+0x1fa4 (25 sites, `menu_1fa4_readers.txt`, `menu_1fa4_reader_strings.txt`)
| function | use | subsystem | limit |
|---|---|---|---|
| 0x44433c | loop i<count: 0x425888(i) (`T_Text_00`) | menu: per-player text | none |
| 0x492204 (0x4922dc/0x49235c), 0x492380 | loop i<count: 0x8bf158(i)/0x8be248 → if controller missing → **0x49ea60(count,count,1,0)** applet | controller lobby | 0x8bf158 clamp 5 |
| 0x4925bc | same (`mn_Page_Dialog_Shop`, `L_WinBtn_*`) | shop/races dialog | – |
| 0x4b1654 | `ldrb [x19,#0x208]` (`SE_SYS_FLAG_OPEN_WAIT`) | character selection: opening | – |
| 0x4b7218, 0x4b7de8, 0x4b94d8 (×2), 0x4ba950, 0x4bac00, 0x4bb6a0 | loop i<count over the slots | character selection | array +0x904 (4) |
| 0x4c0898 (`L_KartPartsOKWin_00`, `L_Glider_00`), 0x4c1710 (`Parts`), 0x4c3634 | kart/parts selection; 0x4c1710 calls **0x422efc(count,0)** | kart selection | 0x422efc = 4 controllers |
| 0x4d3f58 (`PlayerNum`, `L_NumTeamMember_01`) | teams | rules menu | – |
| 0x4dc2e4, 0x4dc8a4 (`mn_WifiTop_00`) | online | wifi menu | – |
| 0x4df29c (`mn_Page_WiFi_Matching`, `mn_L_CountDown_00`) | matching | online | – |
| 0x4fb290, 0x4fc2c0, 0x4fccf8, 0x4fd2d8 | `bl 0x869760(raceCfg, count)` (loop over the entries ≤12, +0x44 type) | [HYPOTHESIS] results/standings | entry 12 |
| 0x53e3e0 (`SE_RC_PAUSE_OFF`) | pause in race | HUD/pause | – |

The field is an integer: no reader compares it with 4; the limits are in the arrays indexed with it.

## 2. Race-config (object of 0x8ace28 = [0x8aba80()+0x800]) [VERIFIED]

| offset | type | meaning | evidence |
|---|---|---|---|
| +0x00.. | 12 descriptors stride 0x1c (fields +0x30,+0x34,+0x38,+0x3c = -1 if empty, +0x44 type: 4 = empty, bit1 = human) | kart slots | 0x86edb4..0x86ee88 (`madd x12,x13,#0x1c,x19`) |
| +0x50 / +0x58 | u32 count / ptr → 16 pointers to entries (entry: +0x22c kart index, +0x230 flag -1, +0x44 type, +0x60/+0x64/+0x68) | kart entries | 0x869040 (loop 16), 0x869180 |
| +0x180 | u32 total valid slots | | 0x86ee4c |
| +0x184 | u32 human slots (type&2) | | 0x86ee70 |
| +0x188[5] | u32 players per console 0..4 (index clamp 5) | **0x86f154 returns [+0x188] (local console) or [+0x19c] if mode==4** | 0x86ee74..0x86ee84, 0x86f154 |
| +0x1cc[12] | u32 kart position → entry index | 0x86e8e4(i), i ≤ 11 | 0x869138..0x86916c, 0x869be8 |
| +0x1f4..+0x1cc | init -1 | | 0x869104 |

0x869180(cfg, count, flag, flag2): if count<0 → 0x868f00(); creates/updates `count` entries (0x8650e4, 0x864b58)
in the array +0x58. No comparison with 4: the race-config holds 8 locals by construction (12 slots, 16 entries,
integer per-console counter). The real limit downstream: 0x7e76b8 (viewport 5) and input (0x422efc).

## 3. Character selection class [VERIFIED]

Hierarchy: base ctor 0x4bc844 (vtable 0x1278c28, GOT 0x1309338); derived: **Single** 0x4bc80c (vtable
0x1278340, `+0x8c0 = 1`), **WiFi** 0x4bcad8 (0x1278638, `+0x8c0 = 2`), **Multi** 0x4bcc4c (0x1278930,
`+0x8c0 = 4` at 0x4bcc70). Allocation: factory 0x4091d0/0x4091fc/0x409228, **size 0xa28** (`mov w0,#0xa28`),
align 4, allocator 0x5902d0. Layout page: 0x4be854 picks `mn_Page_Lyt_CharaParts_{Single,WiFi,Multi}`
from 0x12797f0 (3 entries, `state-0x14 > 2 → NULL`; class 0x4be890, vtable 0x1279030).

Object layout (`menu_charasel_arrays.txt`, offset histogram in `step1_data`):
| offset | size | meaning | accesses |
|---|---|---|---|
| +0x1a8 | u32 bitmask | ready players (bit i) | 0x4b81b4 |
| +0x398 | ptr | kart window object (0x4bdb94) | 4 |
| +0x8c0 | s32 | number of slots (1/2/4) | 34 reads, 3 writes (ctor) |
| +0x8c4/+0x8c5/+0x8c8 | u8/u8/u32 | page state | 14/12/14 |
| **+0x904[4]** | stride 8: +0 slot state (-1 empty, 1 … 3 confirmed), +4 value | **per-player array** | 20 indexed accesses + 17 clamps `cmp x,#4; csel ..,xzr,lo` |
| +0x928..+0x9c8 | various fields | after the array | ~25 sites |
| +0x9cc | s32 | current slot index | 0x4b94d8 |
| +0x9e0,+0x9e8,+0x9f0,+0x9f8,+0xa00,+0xa08,+0xa10,+0xa18,+0xa20 | s32[2] | [HYPOTHESIS] parts chosen for the 2 online players (index clamp 2 at 0x4b7894; reads cfg+0x1fb4) | 0x4b7830 |
| 0xa28 | end of object | | alloc |

The 17 clamps patched by `ips_A` (`menu_ipsA_sites.txt`) are all `cmp xIdx,#0x4; csel xIdx,xIdx,xzr,lo;
add x8,x19,xIdx,lsl #3; ldr/str [x8,#0x904]`: the limit is the **size of the array +0x904 (4×8 = 0x20 B)**,
not a logic constant. The 95 `cmp #4/#5` of the class (0x4b1000-0x4bf800, `menu_charasel_cmp4_funcs.txt`)
group into 30 functions; the densest: 0x4b9a5c (4), 0x4b80c4 (4: initialises the slots at 0x4b80e4/
0x4b80f4 with `csinc` on the next one), 0x4ba77c (0x4ba860 clamp + 0x4ba874 `cmp w8,#5` state), 0x4b7590,
0x4b7830, 0x4ba3bc, 0x4ba574, 0x4b99c8, 0x4bbe70, 0x4bc1a4, 0x4be760/0x4be794 (CharaParts layout class).
Functions 0x4b11cc/0x4b19a4 use array +0x218 (stride 8) and +0x2a8 (stride 16) of another object
(selection window) [HYPOTHESIS]: to be verified in step 5.

Why ips_B crashes (0x4bd9dc, animation window `In_Win/Out_Win/…`): with `+0x8c0=8` and 4 slots in the array,
or with the 8pl layout in place of Multi, the search for the panes `L_KartSlot_0i`/`L_CameraPlay_0i` (0x4bee60,
null-safe) and for the per-slot windows returns NULL for i ≥ 4 → deref at 0x4bd9dc [HYPOTHESIS with data].

## 4. Local player → controller/kart assignment [VERIFIED]
- Controller: 0x422efc(count, x): for i = 0..3 `0x8bf158(i)` + `0x8be478(ctrl, count > i)`: **4 fixed
  iterations** (cset `hi` on 0/1/2/3); called by 0x4c1710 (kart selection) with cfg+0x1fa4.
- Lobby: 0x492380 requests the applet with `(count, count, 1, 0)` → 0x49ea60 (reads cfg+0x1fa8 at 0x49eb4c,
  `cmp #7`); with count 5-8 the applet cannot be satisfied because 0x7c53ec registers 5 NPad ids.
- Kart: 0x869180 creates `count` entries; 0x869040 rebuilds +0x1cc[12] (position → entry); 0x7e76b8 uses
  0x86f154 (= cfg+0x188[0]) and 0x86e8e4(i) for the viewports.

## 5. Summary table

| address | function | what it limits | type | alloc/ctor | proposed change | risk | dependencies |
|---|---|---|---|---|---|---|---|
| 0x4d9460..0x4d9490 | 0x4d92e8 | 5p-8p → dialog | logic | – | hook: for id 0x17..0x1a run branch 0x4d9774 with w21 = id-0x13 (5..8) and w22 = multi mode (2) | low | step 4 |
| 0x4d9894 | 0x4d92e8 | `cmp w21,#4; b.gt` | constant | – | remove/raise to 8 | low | – |
| 0x4d99a8 | 0x4d92e8 | `str count,[cfg+0x1fa4]` | – | ctor 0x3fd32c | none (int) | – | – |
| 0x869180 / 0x869040 | race-config | 16 entries, 12 slots, 5 consoles | fixed arrays, already ≥8 | 0x8aba80()+0x800 | none | – | – |
| 0x422efc (0x422f28..0x422f80) | enables controllers | 4 iterations | logic/constant | – | hook: loop 0..7 (depends on extended 0x8bf158) | medium | step 3 |
| 0x492380 → 0x49ea60 | lobby applet | (count,count) | logic | – | OK if NPad extended | low | step 3 |
| 0x4bcc70 | ctor Multi 0x4bcc4c | `+0x8c0 = 4` | constant | factory 0x4091d0/1fc/228 size 0xa28 | 4 → count (5-8) | low | – |
| 0x4091d0/0x4091fc/0x409228 | page factories | size 0xa28 | alloc | 0x5902d0 | 0xa28 → 0xa68 (+4 slots ×8) | low | – |
| +0x904 (17 clamps: 0x4b1d20 0x4b563c 0x4b80e4 0x4b80f4 0x4b81bc 0x4b8330 0x4b87d4 0x4b901c 0x4b94dc 0x4b9b78 0x4ba404 0x4ba5a4 0x4ba860 0x4bb108 0x4bb470 0x4bc018 0x4bc630) | selection class | array 4×8 | fixed array | base ctor 0x4bc844 | relocate the array to the tail (+0xa28, 8 entries): patch imm `#0x904→#0xa28` and clamp `#4→#8` at the 17 sites + 20 indexed accesses; or hook the 30 functions | medium (many sites, but mechanical) | alloc size |
| 0x4b81b4 (+0x1a8) | ready bitmask | bits 0..3 | logic | – | none (u32) | – | – |
| 0x4be854 / 0x12797f0 | CharaParts layout page | 3 entries | table | – | hook: Multi state with count>4 → `mn_Page_Lyt_CharaParts_6pl/8pl` (names not in the main: supply them from the module) | medium | step 5, L_CameraPlay absent |
| 0x4bee60 (0x4bedf4) | search `L_CameraPlay_00..03` | 4 names | logic | – | leave null-safe; do not search in the 6pl/8pl layouts | low | – |
| 0x4bd9dc | per-slot window animations | pane NULL for slot ≥4 | logic | – | windows for 8 slots are needed in the 8pl layout (present: `N_Window_00..07`) | medium | layout |
| 0x4b7830 (+0x9e0..+0xa20) | online parts | array of 2 | fixed array | – | none (not local) [HYPOTHESIS] | – | – |
| 0x4383c4 state 1 | number-of-players page | 7 buttons already present | – | ctor 0x437e24 | none | – | – |

### Estimate for this subsystem
Constants: 3 (0x4d9894, 0x4bcc70, size 0xa28). Array relocation: 1 (+0x904, ~37 mechanical sites). New
logic: 3 hooks (5-8 branch in the event handler, 0x422efc to 8, choice of 6pl/8pl page). No race-config
structure to extend. Main risk: step 5 (8pl layout without `L_CameraPlay`, per-slot windows).
