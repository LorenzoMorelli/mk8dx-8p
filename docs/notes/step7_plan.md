# Step 7 – pause at 8, results/standings at 8, DEBUG helper (static plan, main 4.0.1)

Static analysis: offset = decompressed main (`../img/main.bin`), disassembly `../img/main.ann.asm`; layouts from
`../romfs-tmp/v4/race.sarc` and `common.sarc` (4.0.1). Eden not run, `src/` not modified.
Extracts in `step7_data (unpublished data)/` (`p_*` pause, `r_*` results, `d_*` debug, `p_layouts_pause.txt` layouts/animations).
Labels: [VERIFIED] = read in the asm/in the layouts (words read from main.bin); [HYPOTHESIS] = to be confirmed in Eden.
Hook style as in `step6b_plan_hud.md` (`mk8dx::Fn<...>(offset)`, check of the original word before installing).

## 0. Short answer

| # | problem | cause | fix | certainty |
|---|---|---|---|---|
| D | 8-player race too long for tests (~15 min at 10 fps) | number of laps = byte `+0x64` of the lap controller (written once in 0x8730e8 from the course parameter) | **D1** INLINE 0x873120 (+ **D2** INLINE 0x512b74 for the HUD) under `#define MK8DX_DEBUG_LAPS 1` | site [VERIFIED]; effect [strong HYPOTHESIS] |
| P1 | pause in 4P layout | 0x53c818 (vt13 of the Race_Pause page 0x6f) returns only `rc_Page_RacePause` / `_Sg` | **REPLACE 0x53c818**: with `view8::split` → `"rc_Page_RacePause_SgOunce"` (the part `rc_Pause_SgOunce_00` is exposed as pane `rc_Pause_Sg_00`, name used by the code) | [VERIFIED] |
| P2 | the 4 "controller" panels (L_SwitchBtns_00..03) | onCreate 0x53c9ec: loop `i < 4` (0x53d68c) with name `"L_SwitchBtns_0"+i` and count settingsA+0x188[0] | imm patch **0x53d68c** `#4→#8` + INLINE **0x53d3a8** / **0x53d678** (x8 = `"L_SwitchBtns8pl_0"+i`) | [VERIFIED] |
| P3 | group N_Multi8pl_00 invisible, 4x2 positions | animation `G_SingleMultiChange_00` (group 5 of rc_Pause_Sg*): frame 0 Single, 1 Multi, **2 = 8pl 3x2, 3 = 8pl 4x2** (only in the Ounce file); the code sets 0/1 (0x51bc64) | **TRAMPOLINE 0x51bc10**: after Orig `0x8ad3c4(group5, split==8 ? 3 : 2, 0)` | [VERIFIED] |
| P4 | who paused = player 5-8 → pause without an owner (freeze) | vt75 0x53e0bc: assignment of buttons/masks/cursor only `i = 0..3` (0x53e3fc `cmp w20,#4`) | **INLINE 0x53e404**: same body for i = 4..n-1 | cause [VERIFIED], freeze [strong HYPOTHESIS] |
| P5 | players 6-8 cannot pause or navigate | key scanner 0x8b4038 (vt+0x20 of class 0x12d3d78) unrolled on pads **0..4** | **TRAMPOLINE 0x8b4038**: after Orig, pads 5..n-1 if `padui::active8` | [VERIFIED] |
| R | results/standings at 8 | see §2 | see §2 | see §2 |

Recommended order: **D1+D2** (right away: makes everything else testable) → **P5 + P4** (avoid the pause freeze and
enable pads 6-8) → **P1+P2+P3** (8pl pause on screen) → §2 results (first the sites that freeze/crash, then cosmetic).

## 1. Pause at 8

### 1.1 Page, layout and RomFS data [VERIFIED] — `p_pause_name_53c818.asm`, `p_layouts_pause.txt`
- Page **Race_Pause = id 0x6f**: factory 0x40b574 (alloc 0x520) → ctor **0x53c860**, vtable 0x1288638 (GOT 0x1309f48),
  registered in 0x406eb0 (`mov w8,#0x6f`). Own methods: vt13 0x53c818 (layout name), vt73 **0x53c9ec** (onCreate),
  vt75 **0x53e0bc** (entry/player assignment), vt90 **0x53ea20** (events), vt68 0x53e81c, 79/81/82/85/88.
- 0x53c818: `settingsA = 0x86f7bc(); if (st[0x24] & 0x10) → "rc_Page_RacePause"; else st[8]==2 ? "rc_Page_RacePause" :
  "rc_Page_RacePause_Sg"`. The same condition in onCreate at 0x53ce74 chooses the inner window: `rc_Pause_Cmn_00`
  (0x53ce98) or **`rc_Pause_Sg_00`** (0x53d2c0, object 0xb8 B ctor 0x51b880 saved in `pause+0x1e0`).
- RomFS (race.sarc 4.0.1): `rc_Page_RacePause_SgOunce` has the panes `rc_BG_Cmn_00`, **`rc_Pause_Sg_00`** (prt1 → file
  `rc_Pause_SgOunce_00`): the code that looks for `rc_Pause_Sg_00` finds it without changes. `rc_Pause_SgOunce_00` = `rc_Pause_Sg_00`
  + `N_Multi8pl_00` (invisible by default) with `L_SwitchBtns8pl_00..07` (part `cm_L_SwitchBtns_00`, the same as the 4P) + `N_null_01`.
- Animation **`G_SingleMultiChange_00`** (the only FLAN that touches the new panes):

| frame | N_Single_00 | N_Multi_00 | N_Multi8pl_00 | L_SwitchBtns8pl (x, y) | L_Btn_00/01 y |
|---|---|---|---|---|---|
| 0 | 1 | 0 | 0 | – | -173 / -273 |
| 1 | 0 | 1 | 0 | – | 50 / -50 |
| 2 | 0 | 0 | 1 | 3x2: x = -426/0/426, y ±317 (06/07 overlapped on 04/05) | 50 / -50 |
| 3 | 0 | 0 | 1 | **4x2**: 00..03 x = -480/-163/163/480 y=317; 04..07 same x, y=-317 | 50 / -50 |

  In the Sg file (Switch 1) the animation has only frames 0..1. Frame 2 = 6 players, frame 3 = 8 players [VERIFIED data;
  6P/8P interpretation strong HYPOTHESIS: positions 3x2 and 4x2].
- Who sets the frame: control `rc_Pause_Sg_00` (vtable [0x1309b50] = 0x1285428): vt8 0x51bb04 creates 7 groups
  (2 SwitchCtrl, 3 SwitchHandleAssist, 4 SwitchAutoAccelerator, **5 SingleMultiChange**, 6 CtrlChange); vt9 **0x51bc10**:
  `g = (+0x68 > 5) ? (+0x70)[5] : (+0x70)[0]; 0x8ad3c4(g, 0x40705c() ? 1.0f : 0.0f, 0)` (0x51bc2c..0x51bc64). No other
  writer of the frame of group 5. 0x40705c = "local multi mode" (`cfg+0x1fa8` ∈ {2,3,5,7}; with 8 players the mode is 3 → true).
  0x51be6c is a thunk `b 0x51bc10` (same code).

### 1.2 The per-player panels (L_SwitchBtns) [VERIFIED] — `p_pause_oncreate_53c9ec.asm`, `p_swbtn_pad_51c438.asm`
onCreate, Sg branch, if 0x40705c() (pause+0x51d = 1):
```
0x53d36c  w27 = settingsA+0x188[0]              (= 0x86f154() = locals: 8 with the mod)
0x53d35c  copy "L_SwitchBtns_00" (16 B, 0xeef65a) to sp+0x158
0x53d37c  loop w23 = 0..3:  sp+0x166 = '0'+i
  i <  w27: alloc 0xb8 (0x5902d0), 0x723cf4, vt [0x13083e0]; 0x8bc0c4(page, part, pause[0x1e0]+0x30, &{vt, sp+0x158}, &0)
            (x8 = sp+0x158 at 0x53d398, saved in sp+0xc0 by 0x53d3a8 `stp x28,x8,[sp,#0xb8]`)
            then children L_SwitchBtn_00/01/02 (+_03 only for i==0): desc 0x51c070(&d, &type, i, 0) → obj 0x158 B ctor 0x51c088
            (+0xc8 = i player, +0xcc = type) → 0x8bc0c4
  i >= w27: pane = 0x8ad8e8(root, &{vt, sp+0x158}) (x8 → sp+0xc0 at 0x53d678); 0x8ade74(pane, 0)  (null-safe)
0x53d68c  cmp w23,#0x4 (0x710012ff) ; b.ne 0x53d37c
```
- The L_SwitchBtn controls (vtable [0x1309b58] = 0x1285518) use `0x8bf158(+0xc8)` → `0x8be068` (entry) → GamePlayer
  (0x51c45c, 0x51ca88, 0x51cd54): with the mod GetPad(4..7) gives the extra pads → **already valid for players 5-8**.
  Only internal limit: type 3 (`L_SwitchBtn_03`, only player 0) reads `0x425888(i)` (raceMgr+0x214, `cmp #3; b.hi → 0`): inert.
- With 8 locals today: w27 = 8, the loop creates L_SwitchBtns_00..03 in N_Multi_00 (frame 1) → **4 panels** (what is seen).

### 1.3 Who pauses and who navigates [VERIFIED] — `p_race_pause_trigger.asm`, `p_scanner_8b4038.asm`, `p_pause_onenter_53e0bc.asm`, `p_pause_event_53ea20.asm`
- Race page: `race+0x2b8` = key scanner (ctor 0x8b4010, vtable [0x1310890] = 0x12d3d68, key mask +0x20 = 8, id
  +0x18 = 25, registered with 0x8bb2b8 at 0x53298c). Player mask of the page `race+0x1a8 |= 1<<i` for i <
  `race+0x3f1` (0x532990..0x532a08), `race+0x3f1 = 0x86f76c(settings, &0)` = descriptors of type 0 = **8** → bits 0..7.
- **Scanner 0x8b4038** (vt+0x20 = slot 4 of vtable 0x12d3d78): for i = **0..4 unrolled**: `if (+0x10 ? 0x8ba634(+0x10, i)
  : +0x18 && 0x8ae0d0(+0x18, i)) 0x8b4174(this, i)`; 0x8ba634(page, i) = bit i of page+0x1a8 && page state 4 && not
  blocked by [0x8bf09c()]+0x30; 0x8b4174 → `0x8bf158(i)` (UI pad) → event {+0x10 source, +0x28 type 0, +0x2c **pad i**,
  +0x30 keys} toward page vt+0x2d0 or control vt+0x58. Twin 0x8b4c0c/0x8b4d48 (touch/repeat, state s32[5] at +0x20,
  `cmp w20,#5` clamp): not needed for the controllers.
- Race vt (event) 0x535224: source == race+0x2b8, type 0, state +0x124 == 5 → 0x53529c(race, pad+1): opens the pause
  (0x8ba5fc(race, race+0x1d0)) and saves **race+0x3f3 = pad+1** (u8).
- Pause vt75 0x53e0bc: `pause+0x51c = race+0x3f3 - 1` (0x53e1fc); loop **w20 = 0..3** (0x53e3fc `cmp w20,#0x4`, 0x7100129f):
  - i == pauser: OR of bit i in every button `pause+0x1f0[k]+0x88` (k < pause+0x1e8), `pause+0x1a8 |= bit`,
    `0x8af3f4(pause+0x1b0, i, btn[0]+0x98, 0, 1, 0)` (cursor);
  - otherwise: AND NOT of the bit in the buttons, `pause+0x1a8` |= bit if pause+0x51d (multi: the players use their own
    panel) otherwise &= ~bit, `0x8afaf0(pause+0x1b0, i)`.
- Pause vt90 0x53ea20: accepts only events with `event+0x2c == pause+0x51c` (button choice → +0x518, cancel → link +0x220).
- Cursor 0x8af3f4: per-pad state at `+0x28 + clamp4(i)*0x20` (0x8af474/0x8af490 `cmp w21,#4; csel` → pad ≥ 4 uses the state of
  pad 0): no overflow.

**Consequences today with 8 locals:**
- players 6-8: the + is never read (scanner 0..4) → they can neither pause nor press anything in the pages [VERIFIED];
- player 5 (pad 4 → extra pad 0): can pause (bit 4 of the Race page on), but pause+0x51c = 4 is never
  handled by the 0..3 loop → no button is assigned to them, bit 4 of the pause page never on → **nobody can resume**
  [cause VERIFIED, freeze strong HYPOTHESIS — to be tested first in Eden];
- players 5-8 cannot use their switches (assisted steering etc.) in the pause (bits 4..7 never on).

### 1.4 Fixes

**P1 – REPLACE 0x53c818** (first word 0xa9bf7bfd; `const char* (void* page)`):
```cpp
HOOK_DEFINE_REPLACE(PauseLayoutNameHook) {                 /* 0x53c818: vt13 of Race_Pause (0x6f) */
    static const char* Callback(void*) {
        uint8_t* st = mk8dx::Fn<uint8_t* (*)()>(0x86f7bc)();
        if (st[0x24] & 0x10) return (const char*)(mk8dx::Base() + 0xeef5f6);          /* rc_Page_RacePause */
        if (*(int32_t*)(st + 8) == 2) return (const char*)(mk8dx::Base() + 0xeef5f6);
        if (view8::split) return "rc_Page_RacePause_SgOunce";                          /* RomFS 4.0.1 */
        return (const char*)(mk8dx::Base() + 0xeef608);                                /* rc_Page_RacePause_Sg */
    }
};
```
[strong HYPOTHESIS] the pause page loads the layout after SceneInitRace (same registration 0x406870 as the RaceViews, where the
REPLACE 0x54798c with `split` works). If in Eden the layout stays Sg: log the call and, alternatively, decide from
`menu8::LocalCount() > 4` (cfg+0x1fa4, already valid in the menu).

**P2 – 8pl panels** (three changes, all-or-nothing group):
```cpp
namespace pause8 { static char name8[] = "L_SwitchBtns8pl_00"; }      /* 18 characters + NUL, digit at [17] */
/* a) 0x53d68c `cmp w23,#4` 0x710012ff -> `cmp w23,#8` 0x710022ff (input::Patch). In 1-4P the iterations 4..7 go to the
      "hide" branch with non-existent names L_SwitchBtns_04..07: 0x8ad8e8 -> NULL, 0x8ade74(NULL) returns (null-safe, A3 §4). */
/* b) 0x53d3a8 `stp x28,x8,[sp,#0xb8]` 0xa90ba3fc: x8 = name of the part to create */
HOOK_DEFINE_INLINE(PauseBtnsNameCreateHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        pause8::name8[17] = '0' + (char)ctx->W[23];
        ctx->X[8] = (uint64_t)pause8::name8;
    }
};
/* c) 0x53d678 `str x8,[sp,#0xc0]` 0xf90063e8: x8 = name of the pane to hide (i >= n: 06/07 in 6P) */
HOOK_DEFINE_INLINE(PauseBtnsNameHideHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        pause8::name8[17] = '0' + (char)ctx->W[23];
        ctx->X[8] = (uint64_t)pause8::name8;
    }
};
```
x8 at 0x53d3a8 is used only as a pointer to the name (reloaded at 0x53d3cc); at 0x53d678 it is saved immediately. No jump enters
0x53d3a8/0x53d678 [VERIFIED]. With split the players 0..n-1 have L_SwitchBtns8pl_0i with the children L_SwitchBtn_00..02
(child names unchanged: the part is the same `cm_L_SwitchBtns_00`); L_SwitchBtns_00..03 (N_Multi_00, hidden by frame
2/3) stay without controls. The control's player i = i → GetPad(i) → GamePlayer of local i [VERIFIED chain].

**P3 – TRAMPOLINE 0x51bc10** (0xd10143ff; `void (uint8_t* ctl)`; ctl = object `rc_Pause_Sg_00`, groups at ctl+0x68/+0x70):
```cpp
HOOK_DEFINE_TRAMPOLINE(PauseSgBindHook) {                  /* vt9 of the control rc_Pause_Sg_00 */
    static void Callback(uint8_t* ctl) {
        Orig(ctl);
        if (!view8::split || *(int32_t*)(ctl + 0x68) <= 5) return;
        uint8_t* g = ((uint8_t**)*(uintptr_t*)(ctl + 0x70))[5];                     /* G_SingleMultiChange_00 */
        mk8dx::Fn<void (*)(uint8_t*, float, int)>(0x8ad3c4)(g, view8::split == 8 ? 3.0f : 2.0f, 0);
    }
};
```
The frame of group 5 is set only once (only `bl 0x8ad3c4` on group 5 in the class) [VERIFIED]. The group
is "static" (0x8ae888(…,5,1)) [HYPOTHESIS: fixed frame, not played].

**P4 – INLINE 0x53e404** (`orr w8,wzr,#0x3` 0x320007e8, first after the 0..3 loop, no incoming jump; x19 = pause page):
```cpp
HOOK_DEFINE_INLINE(PauseAssignExtraHook) {                 /* vt75 0x53e0bc: loop 0..3 extended to 4..n-1 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (!view8::split) return;
        uint8_t* p = (uint8_t*)ctx->X[19];
        int pauser = p[0x51c], nb = *(int32_t*)(p + 0x1e8);
        uint8_t** btn = (uint8_t**)*(uintptr_t*)(p + 0x1f0);
        uint8_t* cur = *(uint8_t**)(p + 0x1b0);
        for (int i = 4; i < view8::nLocal && i < 8; i++) {
            uint32_t bit = 1u << i;
            if (i == pauser) {
                for (int k = 0; k < nb; k++) *(uint32_t*)(btn[k] + 0x88) |= bit;
                *(uint32_t*)(p + 0x1a8) |= bit;
                mk8dx::Fn<void (*)(uint8_t*, int, int, int, int, int)>(0x8af3f4)(cur, i, *(int32_t*)(btn[0] + 0x98), 0, 1, 0);
            } else {
                for (int k = 0; k < nb; k++) *(uint32_t*)(btn[k] + 0x88) &= ~bit;
                if (p[0x51d]) *(uint32_t*)(p + 0x1a8) |= bit; else *(uint32_t*)(p + 0x1a8) &= ~bit;
                mk8dx::Fn<void (*)(uint8_t*, int)>(0x8afaf0)(cur, i);
            }
        }
    }
};
```
Order: the original loop has already called 0x8afaf0(cur, 0); for a pauser ≥ 4 0x8af3f4 writes the state of pad 0 (clamp):
the cursor works with that state [HYPOTHESIS]. Bit 4 of the mask: with the mod the touch pad is idx 8, bit 4 is player 5.

**P5 – TRAMPOLINE 0x8b4038** (0xf81e0ff3; `void (uint8_t* scanner)`):
```cpp
HOOK_DEFINE_TRAMPOLINE(BtnScanHook) {                       /* key scanner: pads 0..4 unrolled -> also 5..n-1 */
    static void Callback(uint8_t* s) {
        Orig(s);
        if (!padui::active8) return;
        uint8_t* page = *(uint8_t**)(s + 0x10); uint8_t* ctl = *(uint8_t**)(s + 0x18);
        for (int i = 5; i < 8; i++) {
            bool ok = page ? mk8dx::Fn<bool (*)(uint8_t*, int)>(0x8ba634)(page, i)
                           : (ctl && mk8dx::Fn<bool (*)(uint8_t*, int)>(0x8ae0d0)(ctl, i));
            if (ok) mk8dx::Fn<void (*)(uint8_t*, int)>(0x8b4174)(s, i);
        }
    }
};
```
Global effect (all pages with a scanner): a page receives events from pad i only if it has bit i in +0x1a8 (or in the
control +0x58): in 1-4P `active8` is false → identical. Risk [HYPOTHESIS]: menu pages with bits 5..7 on (two-turn selection:
mask per slot 0..3, so no) — log the pages that receive events from pads 5..7 at the first test.

### 1.5 Risks / to be verified in Eden
1. P1: layout found and pane `rc_Pause_Sg_00` resolved (log of the pause+0x1e0 pointer ≠ NULL); preview in 6P (split 6).
2. P2: 8 8pl panels visible and each with the right controller icon (L_SwitchBtn uses GetPad(i)); in 6P 06/07 hidden.
3. P4/P5: pause from P5..P8, continue/quit only by the pauser, switches of P5..P8 working; 1P/4P pause regression.
4. The "photo" of the race behind the pause is the layer capture (step 6C: bit 0x2 copied to the extras): already OK.

## 2. Results and standings at 8

Analysis delegated to a subagent (Opus); the words of the modification sites were rechecked on main.bin
(0x541c80 = 0x39000408, 0x540e88 = 0x39000402, 0x520830 = 0x7100011f, 0x86a720 = 0x7100129f, 0x52dc48 = 0x940e4544,
0x8ba444 = 0xb901aa68). Extracts: `step7_data/r_*.asm`.

### 2.0 Short answer
- **No crash or freeze found** in the pages Race_Result (0x70, ctor 0x540f5c), Race_Next (0x72), Award/TotalResult
  (0x78, ctor 0x52cad4) nor in the Award scene [VERIFIED]. The only reads of `raceMgr+0x17c[i]` up to 8 are loops counted
  on `raceMgr+0x178` (Race_Next 0x53b018, Award scene 0x501ecc): safe only thanks to the mod's `s32[8]` (B1, to keep).
- **Confirmation**: Race_Result, Race_Next and Award accept only **pad 0** (P1), as in vanilla (mask page+0x1a8 =
  0x80000001 from the base ctor 0x8ba444, never changed; Award 0x52dc48 `GetPad(0)`). At 8 nothing changes [VERIFIED]. The
  0x49c938 cited in step 6 is not the confirmation: it is the "pad ready → applet" check of the race page (step6_plan_B §4).
- **3D previews**: the Results/Race_Next/Award pages do not create kart models (2D icon `P_RankingIconChara_00`);
  the Award scene creates only JugemAward/Trophy/VRAward [VERIFIED]. The "4" of the previews is not in these pages
  [HYPOTHESIS: what is seen in Eden are the icons; to be looked at again live].
- **Cosmetic C1**: rows of locals 5-8 not highlighted (colour = frame 5 of ColorPtn = black CPU background).
- **Cosmetic C2**: tie-break at equal points `(4 - localIndex)*20` → P5 like a CPU, P6-P8 below the CPUs.
- **Correction to STRUCTS**: `settings+0x180` = number of **participants** (recomputed by 0x86f074), `+0x184` humans,
  `+0x188[type]` counts per type; locals = `0x86f154` = `+0x188[0]` [VERIFIED].

### 2.1 Sites
| # | site (word) | what it does | with 8 locals | fix | certainty |
|---|---|---|---|---|---|
| R1 | Race_Result: listener page+0x530 (0x5423f8, keys 0x605), event vt90 0x545370 → page+0x5a9 = 1; mask 0x80000001 (0x8ba444) | confirm/speed up | only P1, as vanilla; timer states advance by themselves | none | [VERIFIED] |
| R2 | Award/TotalResult vt84 0x52db24: 0x52dc48 `bl 0x8bf158` with w0 = 0 (0x940e4544) | exit from the GP standings | only pad 0 | none | [VERIFIED] |
| R3 | Race_Next 0x53b018 `ldrsw x20,[x0,#0x178]`, loop +0x17c[i] | best local → cfg+0x1a48 | within limits with B1 | none | [VERIFIED] |
| R4 | Award scene 0x501ef8/0x501f14 | best position among the locals → trophy | correct (counted loop) | none | [VERIFIED] |
| R5 | onCreate Race_Result 0x5411e4, rows 0x541c2c..0x541d34 (n = participants, entry 0x86e8e4(pos) clamp ≤ 0xb, capacity 12) | rows L_Result_00..11 | no overflow; row[1] = entry+0x4c (0..7) at 0x541c80 | see R7 | [VERIFIED] |
| R6 | row colour 0x520600 `bl 0x420da0` → 0x86593c → 0x86a708 (`cmp w20,#4` at 0x86a720) | highlight of the players' rows | index ≥4 → colour 5 = frame 5 of `rc_L_Result_00` ColorPtn = (0,0,0,a180) like CPU; no frame for P5-P8 | **C1** | [VERIFIED]; `split` during Award [HYPOTHESIS] |
| R7 | tie-break `(4 - row[1])*20`: 0x542ad0, 0x542b24, 0x544114/0x544118, 0x544190, 0x540ec4/0x540ed8; key = points*100 + bonus + (16 - entry) | order at equal points | l=4 → 0 (like CPU), l=5..7 → -20/-40/-60; never overtakes a point | **C2** | [VERIFIED] |
| R8 | 0x541b44..0x541c28 (teams only, page+0x5a5): +0x17c..+0x188 unrolled → page+0x5a6 | order of the team blocks | locals 4..7 ignored | leave (0x541c2c target of 5 jumps) | reading [VERIFIED], meaning [HYPOTHESIS] |
| R9 | 0x5205cc with arg4=1: 0x520830 `cmp w8,#0` (0x7100011f), frame = l+1 without clamp; only caller with variable arg4 0x53fdbc (standings in the pause `rc_Page_RacePause`/Cmn) | colour of the rows of the standings in the pause | l=4..7 → frames 5..8 (black/red/blue/red) | **C3** optional | [VERIFIED] |
| R10 | local 0 only: 0x543cc0/0x543f68 (online rating), 0x52d940 (team victory) | online/teams | inert offline | none | [VERIFIED] |
| R11 | the various `cmp #3/#4/#5/#8` (0x541198…0x544d58, Race_Next 0x5396f4…) | mode/page state | they are not limits on the number of players | none | [VERIFIED] |

Related (outside these pages): 0x551b28/0x551c58 (per-local state with 4 entries with clamp, aliasing on local 0 at the end of the race,
step6_plan_B §4: [TO BE VERIFIED] with watch on obj+0x10); 0x534e04..0x534f08 (Race page, zeroes entry+0x20c/+0x209 for the
locals 0..3 only in a special mode 0x7c7fc).

### 2.2 C++ sketches
**C1 – colour of rows 5-8** (change of the existing hook `PlayerColorIdxHook`, 0x86a720, main.cpp:1973):
```cpp
static bool Local8() { auto* rm = mk8dx::Fn<uint8_t* (*)()>(0x8ace28)(); return rm && *(int32_t*)(rm + 0x178) > 4; }
HOOK_DEFINE_INLINE(PlayerColorIdxHook) {                   /* 0x86a720 `cmp w20,#4` (0x7100129f) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t l = ctx->W[20];
        if ((view8::split || Local8()) && l >= 4 && l < 8) ctx->W[20] = l - 4;   /* colours P1..P4 */
    }
};
```
0x86a708 has a single caller (0x86593c ← 0x420d18 HUD, 0x420da0 rows/icons 0x505460/0x50b008/0x520600): the condition
`Local8()` covers the pages that run with `split` = 0 (Award) [HYPOTHESIS on the value of split there].

**C2 – tie-break** (the only two producers of row[1]; consumers 0x542ac8, 0x54410c, 0x540ed4; non-PC-relative sites, not targets):
```cpp
HOOK_DEFINE_INLINE(ResultRowLocalHook) {   /* 0x541c80 `strb w8,[x0,#1]` (0x39000408), onCreate Race_Result */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int32_t l = (int32_t)ctx->W[8];
        if (Local8() && l >= 0 && l < 8) ctx->W[8] = (uint32_t)(l >> 1);        /* bonus always >= 20 for the locals */
    }
};
HOOK_DEFINE_INLINE(AwardRowLocalHook) {    /* 0x540e88 `strb w2,[x0,#1]` (0x39000402), row init used by the Award */
    static void Callback(exl::hook::InlineCtx* ctx) {
        int32_t l = (int32_t)ctx->W[2];
        if (Local8() && l >= 0 && l < 8) ctx->W[2] = (uint32_t)(l >> 1);
    }
};
```
**C3 (optional, standings in the pause)** INLINE 0x520830 (0x7100011f): `if (Local8() && W8 >= 4 && W8 < 8) W8 -= 4;`.

### 2.3 Priorities and risks
1. Nothing blocking: keep B1 (`raceMgr+0x17c` s32[8]).
2. C1 (one line in an existing hook), then C2 (only at equal points), C3/R8 only if needed.
3. To see in Eden: value of `split`/`nLocal` during Race_Result and Award; names of rows 5-8 (entry+0x1a0 via
   0x520818 → 0x423a0c, table per entry); podium = karts of positions 1-3 [HYPOTHESIS]; aliasing 0x551b28.

## 3. DEBUG helper for the tests: 1-lap race / forced finish

### 3.1 Where the game reads the number of laps [VERIFIED] — `d_lapcount_8730e8.asm`, `d_lapcheck_873ee0.asm`, `d_lapcoin_init_512b00.asm`, `d_courseparam_80052c.asm`
- Course parameter: CourseParam (ctor 0x80052c, `+0x14 = 3` by default) read from BYAML `"LapNumber"` (0xf0badb) in
  0x8005b4 (0x800660). The value used in race is a byte copy:
- **Lap controller** (object `[[raceSys(0x7e7434)+0x190+4*8]+0x218]+0x58`, virtual method 0x8730e8, pointer in the vtable
  at 0x12cfeb0): `+0x38 = 0x7ff7b0()` (course/lap rail), `+0x64 = [+0x38]+0x32` (**total laps**, u8) at 0x87311c,
  `+0x65 = 1`. Written once; no other writer of that field in the class (the other `strb …#0x64]` of the main are
  other classes).
- Readers of `+0x64` (same object): 0x873ef8/0x873f44/0x873f64/0x873ffc (lap progress per kart: entry 0x78 B, `+0x28`
  lap s8; `lap == +0x64` → `+0x12 |= 0x100` = **finished**, `+0x66 = 1`), 0x874c50/0x874cc0/0x874ddc, 0x8708c0 (forced
  finish with estimated times), 0x871104, HUD LapCoin 0x512b64 (copy into LapCoin+0xd2, default 3), 0x7d2268 (items per lap),
  0x10fadc (Lakitu: `== 7`/`== 3`), TA 0x5461d8/0x546444. Only direct reader of `+0x32` of the course: 0x841e4 (audio,
  music tempo) — cosmetic.

### 3.2 D1/D2 – forced laps (recommended)
```cpp
#define MK8DX_DEBUG_LAPS 1          /* 0 = disabled; N = maximum laps in every race (test builds only) */
#if MK8DX_DEBUG_LAPS
/* D1: 0x873120 `orr w8,wzr,#0x1` (0x320003e8), right after `strb w8,[x19,#0x64]` in 0x8730e8; x19 = lap controller.
   No jump enters 0x873120. */
HOOK_DEFINE_INLINE(DebugLapsHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint8_t* lc = (uint8_t*)ctx->X[19];
        if (lc[0x64] > MK8DX_DEBUG_LAPS) {
            Logging.Log("[mk8dx-8p] DEBUG laps %d -> %d", lc[0x64], MK8DX_DEBUG_LAPS);
            lc[0x64] = MK8DX_DEBUG_LAPS;
        }
    }
};
/* D2: 0x512b74 `strb w8,[x19,#0xd2]` (0x39034a68) in the LapCoin init (HUD "lap x/N"): w8 = laps read from +0x64.
   Needed only if the HUD is initialised before 0x8730e8 (order to be verified); without D2 the HUD would say "1/3". */
HOOK_DEFINE_INLINE(DebugLapsHudHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (ctx->W[8] > MK8DX_DEBUG_LAPS) ctx->W[8] = MK8DX_DEBUG_LAPS;
    }
};
#endif
/* install (with word check as for the others):
   if (*(uint32_t*)(base + 0x873120) == 0x320003e8) DebugLapsHook::InstallAtOffset(0x873120);
   if (*(uint32_t*)(base + 0x512b74) == 0x39034a68) DebugLapsHudHook::InstallAtOffset(0x512b74); */
```
Expected effect [strong HYPOTHESIS]: 1-lap race in all modes (GP/VS) → ~5 minutes at 10 fps instead of ~15; the flow
"finish → results → GP standings → next race" stays the real one (same per-lap finish logic, FINISH logo,
end of race of the Race page 0x534848 which compares LapCoin `+0xd1 == +0xd2`). Sectioned courses (Wario Mountain, laps = 3
sections) and Baby Park (7) end after the first section/the first lap: acceptable for the tests. With `MK8DX_DEBUG_LAPS 0` the
code is not compiled.

### 3.3 D3 – forced finish of everybody (alternative, to skip the lap as well)
- **0x86c5ac()** = "finish of everybody": for every kart `i < settingsA+0x180` of `[sub4+0x218]+0x68[i]` without bit 2 of `+0x3c`
  calls **0x870800(info, 1)**: `+0x3c |= 2`, time = current race time, estimated missing laps (up to `+0x64`), then
  0x870adc / 0x870bcc (finish/standings registration). It is what the race sequence does at the end of the race for the karts that have not finished
  (callers 0x39b8c0, 0x39ba3c, 0x39bffc, 0x39c1d0, 0x39da80; `d_goalall_callers.txt`) [VERIFIED].
- Use: in `proto::PerFrame` (already per frame in race), with a combination on UI pad 0 (e.g. L+R+Minus held for 1 s) call
  `mk8dx::Fn<void (*)()>(0x86c5ac)()` once per race.
- Risk [HYPOTHESIS]: call outside the sequence: the players' karts result "finished" (standings/times) but the kart
  does not receive the physical finish event (camera/FINISH logo, auto-drive): the Race page closes the race when the
  viewport objects result finished (0x551294 / 0x5512c4), which depend on the HUD and not only on +0x3c → the race might
  not close. For this reason D1 is preferable; D3 only as an experiment.
