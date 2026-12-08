# Step 6 B – views, HUD and cameras for 6/8 real locals (static plan, main 4.0.1)

Offset = decompressed main 4.0.1 (../img/main.bin). Disassembly read only: no build, no emulator.
Extracts in `step6_data (unpublished data)/b_*.asm|.txt` (cited by name). Labels: [VERIFIED] = read in the disassembly,
[HYPOTHESIS] = deduced, [TO BE VERIFIED AT RUNTIME] = a log/watchpoint in Eden is needed.
The crash at the start of the 8-player race (per-local object with 4-entry array at +0xa0, 0xaa16c/0xac290/0x9d4a0) belongs to colleague A:
it is not analysed here, but §1.3 points out an effect of the current Scene that may interest them.

## 0. Short answer
- **Why mode 2 and slot→vp={4,1,2,3} come out** [VERIFIED]: 0x7e76b8 computes `n' = n - spectator`, mode = 0/1/2 for
  n'≤1 / ==2 / >2 and "slot" = 1/2/4, but **the viewport loop runs n' times (not "slot" times)** and the viewport index
  is limited with `cmp #5; csel ...,xzr` (0x7e7844): with n=8 the locals 5,6,7 rewrite **viewport 0** (the last one is
  local 7), local 4 ends up in viewport 4. 0x7e7af8 then does `+0xb0[clamp4(slot)] = vp`: vp0 (slot 7 → index 0)
  writes `+0xb0[0]=0`, vp4 (slot 4 → index 0) overwrites it with 4 → {4,1,2,3}.
- **The Scene cannot be widened in place** [VERIFIED]: it is an object of **0x128 B** (alloc 0x5faae0(0x128) in 0x8acc24,
  created only once by 0x8ac320 in system+0x7f8), the viewport array is **5 × 0x18 at +0x38** (not +0x3c: +0x38 is
  the index, +0x3c the slot) and after it come +0xb0 s32[4], **+0xc0 u8[12] mask "kart visible in the viewports"**, +0xc8,
  +0xcc mode, +0xd0, +0xd4, +0xd8, +0xe0..+0x11f sub-object, +0x120..+0x122. Enlarging the allocation does not help
  (the fixed offsets follow the array); an 8-entry table would require rewriting ~64 readers.
- **Cheapest way (recommended)**: leave the Scene a **consistent 4P** (locals 0..3 → viewports 0..3, +0xb0={0,1,2,3},
  mode 2) with a trampoline on 0x7e76b8, and keep the locals 4..7 in a **shadow table in the module** used only by the extra
  views of step 2 (real cameras from the descriptors of karts 4..7), by the HUD and by a few targeted hooks. The 6/8 split mode
  stays a module variable (`view8::split`), not a value of Scene+0xcc: the 31 readers of +0xcc (all
  `cmp #0/#1/#2`) keep seeing the 4P; only the layout name (0x54798c/0x548d20) and the partitions (0x536a10) are
  hooked.
- **HUD**: the RaceView/Front pages are registered by 0x406870 (branch at 0x406c94) **one per active viewport of type 1
  with slot ≤ 3**, id = 0x65+slot / 0x6a+slot, layer = 6+vp (2D Sub vp). The correct ids are **RaceView0..3 = 101..104
  (0x65..0x68), Race = 105 (0x69), RaceViewFront0..3 = 106..109 (0x6a..0x6d)** (STRUCTS reports the line numbers of
  img/pages.txt, off by 2). The page table has 0x88 entries (max id 0x87, 0x8bcc78) and **no dedicated free id**:
  for the pages of locals 4..7 "borrowed" ids + 3 hooks are needed (phase H2). Phase H1 (4 pages with
  8P/6P layout, partitions) is low cost.
- **Cameras**: with 8 humans the karts 4..7 have `KartCamUnit+0xc8 = 1` (the flag is zeroed only if `Vehicle+0xd2` = kart type
  1 = CPU, 0x117fb4) [strong HYPOTHESIS]: their descriptor desc0 is computed every frame by the game. It is enough for the extra
  views to copy the descriptor of the kart of local 4..7 as 0xc9568 does for viewports 0..3 (instead of the reconstruction
  from the pose of kart 0 of step 2). The "preset" 0x1358e40 is not the player camera: it is the Lakitu offset
  (object 0x3d0, [obj+0x160]+0x138..) → cosmetic.

## 1. SceneInitRace 0x7e76b8 in full (b_7e76b8_sceneinitrace.asm) [VERIFIED]

### 1.1 Algorithm (x19 = Scene, x20 = settingsA = 0x86f7bc())
```
n    = 0x86f154(settingsA)                       (w21; settings+8==4 -> +0x19c, otherwise +0x188[0] clamp 5)
d0   = *(int*)(0x7e7404()->[0x20])               (sp+0x3c)
spet = 0x86a430(raceMgr)                         (w22: "watched" entry or -1)
w9 (spectator flag): settings+0x24 bit4 || settings+4==1 -> 0, otherwise (d0==0) && (n<2 || spet>=0)   (0x7e7708-0x7e7948)
w25  = w9 ^ (w9 && n>1 && spet<0)                (1 = one viewport is skipped for the spectator)
n'   = max(n - w25, 0)                           (w26/w24, 0x7e7744 bic asr#31)
mode = n'<=1 ? 0 : (n'==2 ? 1 : 2);   slot = n'<=1 ? 1 : (n'==2 ? 2 : 4)       (0x7e774c-0x7e776c)
Scene+0xcc = mode;  Scene+0xd0 = (d0==2) ? 2 : 1                                   (0x7e7778 stp)
buf[12] (sp+0xc..sp+0x3b, 12 words: sp+0xc=-1, rest 0): for j < settings+0x180: buf[j] = 0x86e8e4(j)  (raceMgr+0x1cc[j])
loop 1 (0x7e77e4..0x7e7878), i = 0 .. n'-1   <-- limit n', NOT "slot"
   k = i + (w25 && k==spet)          (skips the spectator)
   d = settings+8==4 ? k : 0x86f64c(settings, k)      (d = index of the k-th descriptor with +0x44==0 = local human)
   type = settings[0x44 + clamp12(d)*0x1c] != 0 ? 2 : 1
   e = Scene + 0x38 + clamp5(i)*0x18      (0x7e7844 `cmp x26,#5; csel x9,x26,xzr,lo`)
   e{+4 slot=i, +8 active=1, +0xc type, +0x10 = buf[d], +0x14 kart=d};  0x7e7af8(Scene)
loop 2 (0x7e7898..0x7e7904), only if slot > final i: "extra" viewports (type 2, or 1 if settings+8==2) that follow
   the kart min(j, settings+0x180); slot = final i + j; clamp `cmp w11,#5` at 0x7e78d8.
```
Viewport entry (0x18 B, base Scene+0x38+i*0x18; ctor/init 0x8acc70.. / 0x7e7978..): **+0x0 index (constant i), +0x4
local slot (-1), +0x8 active, +0xc type (1 player, 2 extra), +0x10 local slot of the kart (raceMgr+0x1cc), +0x14
kart**. Entry 4 occupies +0x98..+0xaf; +0xb0 is the next table. (STRUCTS: "+0x3c 5×0x18 {+0 slot...}" = the same
thing seen from +0x3c.)

0x7e7af8 (called after each viewport and from 0x7e7950/0x7d4c6c): `stp -1,-1 -> +0xb0..+0xbf`; for i = 0..4 if
active and slot != -1: `+0xb0[slot<4 ? slot : 0] = i` (0x7e7b14, 0x7e7b38, 0x7e7b60, 0x7e7b88, 0x7e7bb0); then
`+0xc0..+0xcb = 0` and for i = 0..4 with `active|2 == 3` and kart != -1: `+0xc0[clamp12(kart)] |= 1<<i`
(0x7e7bc4..0x7e7ccc).

### 1.2 What happens with n = 8 [VERIFIED, consistent with the step 5 log]
n'=8 (no spectator), mode=2, slot=4; loop 1 i=0..7: vp0←local0, vp1..3←1..3, vp4←4, then i=5,6,7 → clamp →
vp0←5, vp0←6, vp0←7. Result: vp0 = {slot 7, kart of local 7}, vp1..3 = locals 1..3, vp4 = {slot 4, type 1, kart
of local 4}; +0xb0 = {4,1,2,3}; loop 2 skipped (8 > 4). No write outside the object (buf 12 words ≥ 8; indices
clamped).

### 1.3 Effects of the current Scene (before any fix) [VERIFIED statically; impact HYPOTHESIS]
- **RaceView0 and RaceViewFront0 are not created**: 0x406cdc `ldr w8,[x22]` (slot) `cmp #3; b.hi skip` → vp0 (slot 7)
  and vp4 (slot 4) are discarded, only RaceView1..3 / Front1..3 get registered (b_406870_race_pages.asm). Code that
  looks for page 0x65 (e.g. 0x53b528, 0x5470dc) would find it absent. **Useful for colleague A** as a lead if the crash
  involves a null page.
- Camera of slot 0: RLM 0x3cbea4 copies `+0xb0[0]=4` into mgr+0x9bc; 0x3cc284 limits `vp<4` → cams[0] = director camera
  for vp0 = **kart of local 7**. Director 0xc8f48/0xc900c: vp0 → kart of local 7.
- 0x86eb1c(0) → vp4 → kart of local 4 (34 callers: HUD/audio/effects of "player 1" on the kart of local 4).

### 1.4 Options
| option | cost | outcome |
|---|---|---|
| A. Enlarge the Scene (0x8acc3c `mov w0,#0x128`) | 1 patch + rewriting the readers | useless alone: +0xb0/+0xc0/+0xcc are fixed offsets after the array |
| B. Shadow table at 8/9 viewports + hook of all the readers | ~64 Scene readers (below), 34+12 callers of the accessors | too costly and risky |
| C. Modes 3/4 in Scene+0xcc | 31 readers `cmp #0/1/2` → "other" branch; 0x54798c/0x548d20 → "" (empty layout) | not needed: the geometry is already done by the mod (step 2) |
| **D. Consistent 4P Scene + shadow of locals 4..7 in the module (recommended)** | 1 trampoline + small tables | local i → viewport i (i<4) or extra view i (i≥4) → kart of local i |

### 1.5 Intervention N1: trampoline on 0x7e76b8 (first instruction 0xd10283ff, already verified in main.cpp)
```cpp
namespace view8 {
    struct Vp { int32_t idx, slot, active, type, locSlot, kart; };   /* = Scene+0x38+i*0x18 */
    static int nLocal, split;          /* split: 0 = vanilla (n<=4), 6 or 8 */
    static int kartOf[8];              /* local -> kart (= descriptor index) */
    static Vp extra[4];                /* locals 4..7: fictitious idx 5..8, used by HUD H2 */
}
HOOK_DEFINE_TRAMPOLINE(SceneInitRace8) { static void Callback(uint8_t* s) {
    Orig(s);
    uint8_t* st = Fn<uint8_t*(*)()>(0x86f7bc)();
    int n = Fn<int(*)(uint8_t*)>(0x86f154)(st);
    bool offline = !(st[0x24] & 0x10) && *(int32_t*)(st + 4) != 1;          /* like 0x7e7708/0x7e7718 */
    if (n <= 4 || n > 8 || !offline) { view8::split = 0; return; }        /* 1-4P: original behaviour */
    view8::nLocal = n; view8::split = n <= 6 ? 6 : 8;
    auto* vp = reinterpret_cast<view8::Vp*>(s + 0x38);
    for (int i = 0; i < 5; i++) vp[i] = { i, -1, 0, 0, -1, -1 };           /* like 0x7e7978..0x7e79c4 */
    for (int i = 0; i < n; i++) {
        int d = *(int32_t*)(st + 8) == 4 ? i : Fn<int(*)(uint8_t*,int)>(0x86f64c)(st, i);
        int t = *(int32_t*)(st + 0x44 + (d < 12 ? d : 0) * 0x1c) != 0 ? 2 : 1;
        int loc = Fn<int(*)(int)>(0x86e8e4)(d);
        view8::kartOf[i] = d;
        view8::Vp v = { i, i, 1, t, loc, d };
        if (i < 4) vp[i] = v; else { v.idx = 5 + (i - 4); view8::extra[i - 4] = v; }
    }
    *(int32_t*)(s + 0xcc) = 2;                                             /* 4P mode */
    Fn<void(*)(uint8_t*)>(0x7e7af8)(s);   /* +0xb0={0,1,2,3}, +0xc0 masks; 0x7e7950 calls it again anyway */
    Logging.Log("[mk8dx-8p] view8: n=%d split=%d kart=%d,%d,%d,%d,%d,%d,%d,%d", ...);
}};
```
No IPS patch at 0x7e7844/0x7e78d8/0x7e7af8: with n≤4 the game stays identical; with n>4 the result is replaced.
Risk 1-4P: none (branch `n <= 4` → only Orig). Verification: `DumpScene` already present in SceneInitRaceHook (expected
`mode=2 slot->vp={0,1,2,3}`, vp[i].slot=i, vp4 active=0) + kartOf log.

### 1.6 The viewport readers (b_vp_readers_class.txt, refinement of view_vp_iter.txt of step 1)
Of the 98 sites `cmn #-1; cmp #5`: **34 do not read the Scene** (stride 0xf0/0x790/0x78 of other structures: false positives
of step 1), **64 do** (49 certain + 15 probable). Of these **43 go through +0xb0[k]** (loops unrolled on the 4 locals:
"is kart X a local player's? which?", 0x3d01c..0x3d140, 0x126308..0x126420, 0x14eb64..0x14fc28 `HandleELink::fade`,
0x15e5e0, 0x16d0e0..0x16d38c, 0x16fa58..0x16feb4, 0x22e244, 0x3280e8, 0x510460..0x510944 `N_ItemCount_All_00`,
0x3cbd94 RLM, 0x86eb1c) and **21 by viewport index passed or in a loop** (director 0xc900c/0xc92b0/0xc9430, Lakitu
0x7e9b04/0x7e9c44, RLM 0x3cbe58, 0x86e894, 0x7d2610, 0x1d928, 0x772f0, 0xcf224/0xcf32c, 0x108388/0x108b60/0x1093e4,
0x16d270, 0x1b1e38, 0x1bc14c, 0x25ad80/0x25b2dc, 0x374d98).
- **None can go out of memory** (all limit to 5 viewports / 4 slots): with the consistent 4P Scene of N1 they see a
  normal 4P race.
- **Critical to make the race run**: only those that tie viewport → camera/rendering: RLM 0x3cbd94/0x3cc218
  (cameras and rects of the 4 3D Subs), director 0xc89cc/0xc8b60/0xc8f48 (4 queues, `cmp x21,#4` at 0xc8b2c), HUD
  registration 0x406870. All corrected by N1 for locals 0..3.
- **Cosmetic for locals 4..7** (they treat them as CPUs): per-view on-screen effects (`HandleELink::fade`, ink,
  etc.), per-view audio, HUD object count 0x510460, per-view Lakitu, mask +0xc0 (§3.4). To be extended only if
  glitches show up, with targeted hooks that consult `view8::kartOf[4..7]`.

## 2. HUD pages per view (b_406870_race_pages.asm, b_raceview_pages.asm, b_race_vp_objs.asm)

### 2.1 Creation and association [VERIFIED]
```
0x406870 (setup of the race scene pages, vtable 0x1266010; per-viewport branch 0x406c94-0x406dd8):
  for i = 0..4 (x22 = Scene+0x3c+i*0x18):
     if e.locSlot>=0 && (active|2)==3 && e.kart>=0 && active && e.slot<=3 && e.type==1:
        id = 0x65 + slot   -> table[id].factory = 0x40b498 (RaceView: 0x5fa960(0x258) + ctor 0x5479dc, vtable 0x1289240)
        0x8b3cb0(this, &id, layer = 6+i)            (2D Sub i = layerSystem slot 6..9; vp4 -> 10 = 2D Main)
        id = 0x6a + slot   -> factory 0x40b4c4 (RaceViewFront: 0x200 B, ctor 0x548d70, vtable 0x1289538)
        0x8b3cb0(this, &id, layer = 10 (2D Main) or 6+i according to 0x3fe658 / settings+0x24 bit4)
  table = 0x8bcc5c() = *([[0x1306e70]]+0x18): +0x8+id*8 factory, +0x448+id*8 owner, clamp `cmp #0x88`
  0x8b3cb0 -> 0x726330(+0x10, id, layer, 0, 0): creates the page from the id (vtable +0x18 of the registry = info per id).
RaceView onCreate 0x547d20:  slot = page+0xe8 (id) - 0x65   (0x547d5c `sub w20,w8,#0x65`, only reader of +0xe8 with 0x548e48)
  race = page 0x69 (or 0x75 Race_Watch if settings+8==4) via 0x8bf0ec
  vp = 0x86eb84(slot) (slot<=3 -> Scene+0xb0[slot]);  page+0x1d0 = race+0x358[vp] (PtrArray: +0x350 count, +0x354 cap)
  ... 0x50efa8(obj, slot), 0x547f78(this, obj, page+0x1d0) (parts L_ItemBox_00, L_Rank_00, L_LapCoin_00, ...)
Front onCreate 0x548e2c: slot = id - 0x6a (0x548e58), 0x86eb84 at 0x548ef0.
Race page (rc_RaceView_Cmn_00): 0x532818.. creates **5 objects per viewport** (0x118 B, ctor 0x54fcc4(obj, vp,
  &Scene.vp[vp] (Scene+0x38+vp*0x18), race)) in race+0x358 (cap 5 from 0x531924 `mov w1,#5`).
  obj+0 = vp, obj+8 = pointer to the viewport entry, obj+0x10 = Race page, +0xf4/+0x100 used by 0x53635c (slot<4 → id 0x65+slot).
Layout name = vtable slot 13: 0x54798c / 0x548d20 read Scene+0xcc: 0 → 1P_00, 1 → 2P_Ml, 2 → 4P_Ml, other → "" (0xed6b28).
```
Other uses of the id: 0x53635c (`cmp slot,#4; b.hs`, safe), 0x53b528/0x5470dc/0x53d048../0x53e02c (base id 0x65/0x6a
as a constant), 0x547218 (`cmp #0x65`) (b_raceview_id_users.asm). No loop found that does `0x65+i` with i up to
settings+0x180.

### 2.2 Phase H1 – 4 existing pages with 6P/8P layout (cheap)
1. **Layout name**: REPLACE 0x54798c and 0x548d20 (first instruction 0xa9bf7bfd, `const char* (void* page)`):
   `if (view8::split==8) return "rc_RaceView_8P_Ml"; if (==6) return "rc_RaceView_6P_Ml"; return orig;` and for Front
   `"rc_RaceView_Front_6P_Ml"` in both cases (there is no Front_8P in the RomFS) [HYPOTHESIS: the Front_6P is fine
   in 8P as well]. Same scheme as the CharaParts of step 5 (0x4be854). The strings must live in the module.
   Pane compatibility [VERIFIED statically]: all the parts the main looks for (0x547f78: L_ItemBox_00, L_Rank_00,
   L_LapCoin_00, L_BtKeidoroCoin_00, L_BtScore_00, L_BtCoinCount_00, L_ShinePosition_00, L_Alarm_00/01,
   L_RivalName_00; 0x5486c4: L_Fade_00, L_BtScore_00, L_Coin_%02d; N_Pause_00/01) exist in 6P/8P; L_CameraPlay_00..03 are
   missing but 0x5488d8.. looks for them only to hide them (0x8ade74 is null-safe: `cbz x0`); N_RivalName_00,
   N_RankPos_00, N_LapCoinPos_00 are not referenced by the main. [TO BE VERIFIED AT RUNTIME] L_Coin_%02d inside
   L_BtScore_00 and the absence of an abort at loading.
2. **Position**: the 4 pages sit on the 2D Sub0..3 layers (slots 6..9) with quadrant rects; their orthographic
   camera/projection is computed **once** from the rect in the RLM ctor (0x3cad20..0x3cae48, b_layer2d_create.asm). Two
   ways [TO BE VERIFIED AT RUNTIME]: (a) in the PerFrame of step 2 also set the rect of the 2D Sub i to cell i and
   recompute the projection as 0x3cad20 (0x61bf00 on the projection, camera at +0x38..); (b) leave the layers and
   move/scale the RootPane of the page (8P layout authored at 640×720 for a 320×360 cell [HYPOTHESIS step 6 romfs]).
3. **Partitions**: trampoline on **0x536a10** (onCreate of the common page, first instruction 0xd10143ff): the original
   hides P_Partition_x if mode==1, x and y if mode==0, nothing in mode 2 (b_536a88_partition.asm). After Orig, if
   `view8::split`: `root = *(this+0x320)+0x30; p = 0x8ad8e8(root, &SafeString{[0x12f9e28]+0x10, name})` and
   `0x8ade74(p, visible)`: 6P → y hidden, y3l/y3r visible, x visible; 8P → y, y4l, y4r, x visible. The strings
   P_Partition_y3l/y3r/y4l/y4r **do not exist in the main** [VERIFIED]: they go in the module. [TO BE VERIFIED] default
   visibility of y3*/y4* in the layout (if they were visible the vanilla 4P would show them: so presumably hidden).
4. **Pause** 0x53198c (0x531cd8..0x531d24: hides x,y and turns them on again for mode 1/2): leave the 4P (cosmetic; the dedicated
   layout `rc_Page_RacePause_SgOunce` is a separate step).

### 2.3 Phase H2 – pages for locals 4..7
Needed: 4 more RaceViews (+4 Fronts, optional: only "FINISH"), tied to fictitious viewports 5..8.
1. **Id**: the table has 136 ids all named (img/pages.txt) and none free by construction. Ids never registered via
   0x8b3cb0 in retail (b_page_ids.txt, heuristic): 0x00 DebugMenuSeq, 0x02 DebugViewer, 0x12, 0x13, 0x17..0x19,
   0x1d..0x1f, 0x43, 0x4d, 0x5b, 0x5e, 0x64 TrialTitle, ... [TO BE VERIFIED AT RUNTIME]: in race dump
   `0x8bcc5c()+0x8+id*8` for id 0..0x87 and choose 8 ids with null factory (or of menu pages, which the menu
   re-registers on entry: 0x4048b4).
2. **Registration**: trampoline on **0x406870** (first instruction 0xd101c3ff): after Orig, if `view8::split`, for j=0..split-5:
   `tab[idR_j].factory = 0x40b498; tab[idR_j].owner(+0x448) = this; 0x8b3cb0(this, &idR_j, layer2D_j)` (and the same
   with 0x40b4c4 for Front). `layer2D_j`: 4 new Layer2D (0x5faba8(0x1678, heap, 8) + ctor 0x3c8734 + 0x667a94 at
   slot 18..21 like 0x3cac64..0x3cae9c, rect = cell 4+j) or 10 (2D Main) with the RootPane moved.
3. **Slot of the page**: HOOK_DEFINE_INLINE at **0x547d5c** (`sub w20,w8,#0x65`, 0x51019514) and **0x548e58**
   (`sub w20,w8,#0x6a`, 0x5101a914): if `w8` is one of the borrowed ids → `x20 = 4+j`, otherwise `x20 = w8-base`.
4. **Viewport of the page**: REPLACE **0x86eb84** (`int (int slot)`, 2 callers: 0x547df4, 0x548ef0, first instruction
   0xf81e0ff3): slot ≤3 → original, 4..7 → `5+(slot-4)` if split; and **enlarge race+0x358**: in the trampoline 0x406870
   (or on 0x532818) copy the 5 pointers into a module buffer of 9, `+0x354 = 9`, and add 4 objects
   `0x5fa960(0x118)` + `0x54fcc4(obj, 5+j, &view8::extra[j], race)`. The Race page will process them in its loops
   `i < +0x350` [HYPOTHESIS: the loops do not index 5-entry arrays with obj+0; to be verified 0x530004/0x530c30/0x530d28].
5. Optional: REPLACE **0x86eb1c** (34 callers, `int (int slot)` → kart): slot 4..7 → `view8::kartOf[slot]` when
   split, so the HUD functions called with the page slot 4..7 find the right kart.
Risk: medium-high (page framework). Recommended order: H1 → test → H2 one local at a time (first 1 extra page).

## 3. Cameras

### 3.1 Player camera vs "preset" [VERIFIED]
- 0x1358e40 (+0x38 if mode≠1, +0x50 if mode==1) is read by 0x7e8b9c/0x7e8c54/0x7e8dc0/0x7e8e60/0x7e925c which write
  into `[obj+0x160]+0x138..+0x154` of the **Lakitu object** (class with +0x168 view slot, +0x169 kart; ctor 0x7e80ec,
  factory 0x110298 = 0x5fa960(0x3d0)): position of the Lakitu with respect to the camera, not the player camera. With mode 2
  fixed the 6P/8P views use the 4P preset: cosmetic.
- FOV/distances per mode in the chase cam: 0x118104 (only mode==1), 0x1199d8 (only mode==0) (b_cam_mode_fov.asm):
  in mode 2 the standard branch is used → no intervention.

### 3.2 Who has a "player" camera [VERIFIED unless indicated]
- KartCamUnit ctor 0x117de8: at 0x117fb4 `if (Vehicle+0xd2 || Vehicle+0xe7) unit+0xc8 = 0; if (Vehicle+0xe9) unit+0xc8 = 1`
  (b_kartcam_flag.asm). Vehicle+0xd0/+0xd2 are `type==0` / `type==1` with type = `[x20+0xd54]` (0x16faf0-0x16fb20).
  [strong HYPOTHESIS] type = entry type (0 human, 1 CPU) → with 8 humans the karts 4..7 have `+0xc8 = 1` and 0x119524 updates
  desc0 every frame (as for karts 0..3). The "player" camera therefore exists for all the human karts; only the
  **consumer** is missing: the director has 4 viewports (0xc8b2c `cmp x21,#4`, LookAtCamera dir+0x5b0+vp*0x60, projections
  dir+0x730+vp*0xc0, all with clamp `cmp #4`).
- [TO BE VERIFIED AT RUNTIME] log for k = kartOf[4..7]: `unit = e0-8` (e = dir+0x3d0+k*0x28), `unit+0xc8`, desc0 pos that
  changes every frame; `[x20+0xd54]` of karts 4..7 = 0.

### 3.3 Intervention N3: extra views with the real camera of the local (proto)
Replace in `proto::PerFrame` `KartCam(4+j, cam[j])` with the copy of the descriptor, identical to 0xc9568
(b_rlm_director_cam.asm):
```cpp
static void DescCam(int k, uint8_t* cam, uint8_t* proj, uint8_t* layer) {
    uint8_t* d = KartDesc(k);                       /* e[3] && *e[3] ? e[1] : e[0]  (desc1 if flag +0xca) */
    if (!d) return;
    int t = *(int32_t*)(d + 0x8);
    if (t == 1 || t == 2) {
        memcpy(cam + 0x38, d + 0xc, 12); memcpy(cam + 0x44, d + 0x18, 12); memcpy(cam + 0x50, d + 0x24, 12);
        normalize((float*)(cam + 0x50));                                     /* 0xc95c4..0xc964c */
        Fn<void(*)(void*, float)>(0x61bdd0)(proj, *(float*)(d + 0x30));     /* setFovy, 0xc9664 */
        if (t == 2) { /* 0xc9698: 2 extra floats in proj+0xb4/+0xb8 from d+0x34/+0x38 */ }
        Fn<void(*)(void*, void*)>(0x619a08)(cam, cam + 8);                  /* doUpdateMatrix */
    } else if (t == 0) {                                                     /* external camera */
        *(void**)(layer + 0x68) = *(void**)(d + 0x10); *(void**)(layer + 0x70) = *(void**)(d + 0x18);
    }
}
/* in PerFrame: int k = view8::split ? view8::kartOf[4 + j] : 4 + j;
   if (unit(k)+0xc8) DescCam(k, cam[j], proj[j], layer[j]); else KartCam(k, cam[j]);   (current fallback) */
```
Note: today `memcpy(proj[j], m+0x238, 0xc0)` every frame copies the projection of Sub0: do it **before** setFovy and
then reapply the aspect of the cell (SetRect). With t==0 restore layer+0x68/+0x70 to their own cam/proj when the
type goes back to 1. Kart 0 must no longer be assumed = player 1 (KartCam uses `Pose(0)`): with N1, kartOf[0] is the real kart.

### 3.4 Other kart↔view links (cosmetic) [VERIFIED]
- Scene+0xc0[kart] (viewport mask, 0x7e7bc4..) → KartUnit+0x362 (0x16effc, 0x16f178) → 0x16e184(mask) which converts it into a mask of
  **local slots** (`1 << entry.slot` for bits 0..4). For karts 4..7 it stays 0. [HYPOTHESIS] it serves to tell
  "one's own kart" apart in the views (detail/transparency). Possible fix: trampoline on 0x16e184 (first
  instruction 0xa9bd57f6) which, if the kart is kartOf[j≥4], adds bit j to the result (first verify where the return value
  is used).
- Per-view Lakitu 0x7e9b04: loops vp 0..3 (`cmp x25,#4` at 0x7e9c0c) and calls `vfunc+0xb8(slot)` (0x7e8868 saves the slot
  in +0x168, read at 0x7e8608/0x7e86a0/0x7e928c). For locals 4..7 no assignment: the Lakitu of their kart does not
  know in which view it is (traffic light/framing). Patching to `#5` would only add vp4 (inactive with N1): useless.
  Possible hook after 0x7e9b04 that for j≥4 calls vfunc+0xb8(obj with +0x169==kartOf[j], j) [HYPOTHESIS: the readers of +0x168
  might index 4-entry arrays → verify first].

## 4. Other limits at 4 in the race path
| site | what it does [VERIFIED] | with 8 locals | minimal fix |
|---|---|---|---|
| 0x49c938 (b_49c938_racepage.asm) + 0x49e960 | page with +0x1628 = n (s8), +0x162c u8[4] = `n > i` for i 0..3 (0x49e960, only filler); states 0x49c974 and 0x49cb50: for i 0..3 if present and `0x8be248(0x8bf158(i), flag)` false → applet 0x49ea60(n, n) | **inert**: no write outside; pads 4..7 are not checked (unplugging controller 5-8 does not open the applet); with pad 0..3 not ready the applet starts with (8,8), already handled by the step 4/5 hooks | optional: trampoline on 0x49c938 that, before Orig, for 4..n-1 checks `0x8be248(0x8bf158(i),1)` (GetPad already extended to 4..7 by step 5 C) and if negative forces the same path (call 0x49ea60(n,n)) |
| 0x551b28 / 0x551c58 (b_551b28.asm), caller 0x534178 | per-local object: +0x10+i*8 {state, +0x14}, **4 entries**, +0x30 = raceMgr+0x178 (=8), +0x34; the loop i < +0x30 reads raceMgr+0x17c[i] (s32[8] with the mod) and writes `+0x10 + clamp4(i)*8` (0x551bc4/0x551bec/0x551c0c); 0x551c58 rereads with the same clamp (0x551d60) | **no overflow**, but locals 4..7 **overwrite the state of local 0** (aliasing). Per-local logic tied to kart+0x29c / 0x8a1fc0 / 0x852d1c [HYPOTHESIS: end-of-race/wait state] → possible wrong behaviour of player 1 at the end of the race | [TO BE VERIFIED AT RUNTIME] watch on obj+0x10; if needed: trampoline that saves/restores entry 0 and limits +0x30 to 4 (locals 4..7 excluded) or REPLACE of both with state in a module array [8] |
| 0x13e59c / 0x13d56c (b_13d56c_audio.asm) | 0x13d56c(audio, w1, &x) saves w1 in +0xec (called by the menu 0x4d9a2c with w22); 0x13ee50 → 0x13e59c(this, +0xec): **index = w1-1 without limit** in the static table 0x131f32c {0,1,2,2} (lazy init 0x13e5d8: +0x1c=0,+0x20=1,+0x24=2,+0x28=2), then up to 4 audio objects (+0xc0 count) with 0x147678 | with P5b (0x4d9898 nop) the 5-8 follow the Multi branch: w22 = 4 (0x4d9914) → index 3 → 2 = as 3P/4P: **inert**. Without P5b w22 = 0 → index -1 → read outside the table (0x131f328) | none (keep P5b) |
| raceMgr +0x214 / +0x224 (b_rm214_224.asm) | s32[4] options per local: getter 0x425888 (`slot>3 → 0`), 0x8653cc(entry) copies +0x214[entry+0x4c] into gp+0x37c and gp+0x6e4 (`cmp #3; b.hi → 0`, 0x865444), setter +0x224 in 0x1197a8 (0x1197c0 `cmp #3; b.hi` skips) | **inert**: locals 4..7 receive 0 (default value) [HYPOTHESIS: driving assists]; no write outside (the 0x238 B object ends at +0x234) | optional: shadow array [8] in the module + trampoline after 0x8653cc (for entries with +0x4c 4..7 write gp+0x37c/+0x6e4) and on the +0x214 setters (to be listed: 1011 accesses `#0x214]/#0x224]` in the main, filter by raceMgr) |
| vibration | 18 VibrationTargets = 9 npad × 2 in the NpadDevice (clamp 9 at 0x7cae2c, `cmp #0x12` at 0x7cae0c) | already at 8+handheld; the kart vibrates on the controller of its GamePlayer (npad 4..7 after step 3/5) [HYPOTHESIS] | none; [TO BE VERIFIED AT RUNTIME] vibration on pads 5-8 |

## 5. Summary: ordered interventions
### 5.1 For a playable race (first of all: do not crash)
0. **Crash of colleague A** (4-entry per-local array at +0xa0): prerequisite, outside this plan. Keep §1.3 in mind
   (RaceView0/Front0 missing with the current Scene): apply N1 **before** bisecting the crash.
1. **N1** trampoline 0x7e76b8 (§1.5). Necessary: consistent 4P Scene, local i → vp i → kart of local i (i<4),
   pages RaceView0..3 all created, director cameras correct.
2. **N2** proto: activate the extra views when `view8::split` (besides the forced test), `Views = split` (or R always at 8
   in race, as today), cells: local i → cell i (Sub i for i<4, extra layer j = local 4+j).
3. **N3** real cameras of locals 4..7 (§3.3).
4. Verification logs (below). At this point: 8-player race with 8 correct views, HUD only for players 1-4.
### 5.2 HUD 6P/8P
5. **H1** (§2.2): REPLACE 0x54798c/0x548d20 (layout names), trampoline 0x536a10 (partitions), position 2D Sub0..3.
6. **H2** (§2.3): borrowed ids, trampoline 0x406870, inline 0x547d5c/0x548e58, REPLACE 0x86eb84 (+0x86eb1c),
   race+0x358 at 9 with 4 objects 0x54fcc4 tied to `view8::extra`, 4 Layer2D.
7. Cosmetics: 0x16e184 (kart mask), Lakitu, per-view effects (43 readers via +0xb0), pause, 0x49c938 pad 4..7,
   0x551b28 aliasing, options +0x214.

### 5.3 Hook/patch table
| # | offset | type | first instruction (orig) | signature | effect |
|---|---|---|---|---|---|
| N1 | 0x7e76b8 | TRAMPOLINE | 0xd10283ff | `void(uint8_t* scene)` | consistent 4P Scene + view8 (n>4) |
| N3 | (module) | – | – | `proto::PerFrame` | DescCam(kartOf[4+j]) |
| H1a | 0x54798c | REPLACE | 0xa9bf7bfd | `const char*(void* page)` | 6P/8P → rc_RaceView_6P_Ml/8P_Ml |
| H1b | 0x548d20 | REPLACE | 0xa9bf7bfd | `const char*(void* page)` | → rc_RaceView_Front_6P_Ml |
| H1c | 0x536a10 | TRAMPOLINE | 0xd10143ff | `void(uint8_t* cmnPage)` | partitions y3*/y4* |
| H2a | 0x406870 | TRAMPOLINE | 0xd101c3ff | `void(uint8_t* raceScenePages)` | registers extra pages, race+0x358 at 9 |
| H2b | 0x547d5c | INLINE | 0x51019514 | x8 = id → x20 = slot | slot 4..7 for borrowed ids |
| H2c | 0x548e58 | INLINE | 0x5101a914 | same for Front | |
| H2d | 0x86eb84 | REPLACE | 0xf81e0ff3 | `int(int slot)` | slot 4..7 → vp 5..8 |
| H2e | 0x86eb1c | REPLACE (opt.) | 0xf81e0ff3 | `int(int slot)` | slot 4..7 → kartOf |
| C1 | 0x16e184 | TRAMPOLINE (opt.) | 0xa9bd57f6 | `int(void*, uint8_t mask)` | local bit 4..7 |
No IPS patch of constants is needed in this plan (the constants 4/5 of the 64 readers stay: the Scene stays 4P).

### 5.4 Risks for 1-4P
- N1: none (only n>4). N3: only with split. H1: REPLACE with branch `split==0 → orig` (same code as the original, 3
  strings). H1c/H2: active only with split. The residual risk is the regression of step 2 (R at 8 views and models at 8
  views always active), already known.

### 5.5 Verification logs (Eden)
1. `SceneInitRace ->` (DumpScene): `mode=2 slot->vp={0,1,2,3}`, vp[0..3].slot = 0..3, vp4 active=0; `view8: n=8
   split=8 kart=...` (expected 0..7).
2. `render scene "Main" views 4 -> 8`, `link 3D Sub4..7 -> index 4..7` (as step 2).
3. Once per second for k = kartOf[0..7]: `unit+0xc8`, desc type, desc pos; for j: extra cam pos ≈ desc pos.
4. Page registration: log hook on 0x8b3cb0 (id, layer): expected 0x65..0x68 (layer 6..9) and 0x6a..0x6d.
5. Layout name returned by H1a/H1b for each page; no abort/assert at loading of the 8P layout.
6. Partitions: panes found (pointer ≠ 0) and visibility flag (+0x58 bit0) before/after.
7. Screenshot: cells 1-8 with their own cameras (players 5-8 steer and their view follows their own kart), HUD 1-4
   in the first 4 cells.

## 6. Not determined statically
- Real effect of the 0x551b28 aliasing on local 0 and meaning of the object (page 0x5340e0).
- Default visibility of P_Partition_y3*/y4* in rc_RaceView_Cmn_00; projection of the 2D Subs after a rect change.
- Safe page ids to borrow (dump of the 0x8bcc5c table in race).
- Readers of Lakitu+0x168 and of the output of 0x16e184 (indices up to 4?).
- Order between SceneInitRace (0x7e76b8) and the creation of the "Main" renderer (0x6a8f10) at every race entry.
