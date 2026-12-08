# Step 7 – 8P HUD per column (problem A) and driving assists of players 5-8 (problem B)

Date: 3 Nov 2026. Static analysis of `../img/main.bin` (4.0.1, offset = address) and of the RomFS (`../romfs-tmp/v4/race.sarc`).
Extracts in `step7_data/u_*`. main.cpp NOT modified: only plan and sketches here.

---

## A. Side of the HUD per cell (left/right)

### A.1 Who decides the side [VERIFIED static]
- onCreate of the RaceView page **0x547d20**: `w20 = id - 0x65` (0x547d5c, where RaceViewSlotHook brings the ids 0x12/0x1d/0x43/0x5b to
  0x65+4..7), creates the layout (name from vt13 = RaceViewNameHook) and at **0x547ec0/0x547ec4** calls `0x50efa8(lyt, w1 = slot)`.
  `0x50efa8` has **a single caller** (0x547ec4; no other `bl/b`).
- onCreate of the layout **0x50ee80**: binds animation 0 = `0x519db8(0)` = static string **"PlayerPos"** (0xee9c14) to lyt+0x70[0].
- **0x50efa8(lyt, slot)** sets the PlayerPos frame with `0x8ad3c4(lyt+0x70[0], frame, 0)`:
  - lyt+0xb4 (= mode Scene+0xcc == 0, 1P): frame = 0x86f7bc()+0x2a ? 1 : 0;
  - otherwise `frame = (slot & 1) + 2`; only if 0x86f7bc()+0x8 == 3 and +0xc == 3: `frame = slot & 1`.
  The side therefore depends **only on the parity of the slot**. No other read of viewport/slot for the side.
  Extract: `step7_data/u_raceview_playerpos.asm`.

### A.2 What rc_RaceView_8P_Ml offers [VERIFIED data] — `step7_data/u_raceview_layouts.txt`
- 640x720 layout (320x360 cell with camera x2), single FLAN **PlayerPos** on the group `G_PlayerPos_00`, 4 frames (0..3), same
  convention as 4P_Ml/2P_Ml/6P_Ml: **even frame = left, odd = right**:

| panel (8P_Ml) | frame 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| N_ItemBoxPos_00 X (Y) | -213 | +213 (273) | -190 (260) | +190 |
| L_Rank_00 X | -224 | +214 | -224 | +214 |
| L_LapCoin_00 X | -182 | +182 | -182 | +182 |
| L_BtCoinCount / BtKeidoroCoin / BtScore | left | right | left | right |

  No additional ViewKind/LR/column group: the 8P layout has only the two sides, the per-column choice must be made by the code.
- With the 8 cells: slots 0..3 = cells 1-4 (columns 0..3), slots 4..7 = cells 5-8. Today: slot 1 (col. 1) and slot 5 → frame 3 (right,
  towards the center); slot 2 and 6 (col. 2) → frame 2 (left, towards the center). This is exactly the observed defect.

### A.3 Minimal hook
Trampoline on **0x50efa8** (original word `fc1e0fe8` = `str d8,[sp,#-0x20]!`, no PC-relative references: relocatable).
It is enough to change the parity: column `c = s % 4`, left if `c < 2` → parity 0, right → parity 1. The 1P branch (lyt+0xb4) and the case
`+0x8 == 3 && +0xc == 3` (frame 0/1 instead of 2/3) stay the game's, because only `w1` is changed.

```cpp
HOOK_DEFINE_TRAMPOLINE(RaceViewSideHook) {               /* 0x50efa8(lyt, slot): PlayerPos frame = (slot&1)+2 */
    static void Callback(uint8_t* lyt, int32_t slot) {
        if (view8::split == 8 && slot >= 0 && slot < 8)
            slot = ((slot & 3) < 2) ? 0 : 1;              /* columns 1-2 on the left, 3-4 on the right (Switch 2 reference) */
        Orig(lyt, slot);
    }
};
/* installation, with word check: */
if (*reinterpret_cast<uint32_t*>(base + 0x50efa8) == 0xfc1e0fe8) RaceViewSideHook::InstallAtOffset(0x50efa8);
```
Equivalent alternative [VERIFIED static]: INLINE on **0x547ec0** (`2a1403e1` `mov w1,w20`) that rewrites `W[20]` before the
instruction (w20 is no longer read afterwards: 0x547edc overwrites it). The trampoline is preferable (a single caller, no
dependence on registers).
- The frame is set only once at onCreate [VERIFIED: single caller]; if in the future pages 4..7 were recreated,
  the hook still applies.
- 6P (`split == 6`, 3x2 grid) [HYPOTHESIS]: 6P_Ml has the same 2-sided PlayerPos; proposed rule `c = s % 3`: c==0 left,
  c==2 right, c==1 free choice (e.g. left). There is no Switch 2 reference for 6P.
- Verification in Eden: cells 2,3,6,7 with item box towards the outside; log `0x50efa8 slot s -> parity`.

---

## B. Driving assists of players 5-8: where they go, why P6-P8 get lost, out-of-bounds write

### B.1 The toggle in pause writes only into the GamePlayer [VERIFIED static] — `step7_data/u_aids_toggle_51cd34.asm`
L_SwitchBtn (ctor 0x51c088: +0xc8 player, +0xcc type). Toggle **0x51cd34**: `gp = 0x8be068(0x8bf158(+0xc8))` (with the C1 patches
0x8be078 and B1i 0x86ec08 players 4..7 get their own GamePlayer), then by type (table 0xf2a6e4):

| type | key (ctor 0x51c274, tab. 0xf2a670) | icon group (w24) | writes | message |
|---|---|---|---|---|
| 0 | L (0x4c, mask 0x800) | 3 = SwitchHandleAssist | `gp+0x20c` (s32) | 0x2432/33 |
| 1 | Y (0x59, 0x400) | 0 | `gp+0x208` (u8) and `kart(gp+0x200)+0x394` via 0x7ce99c | 0x2430/31 |
| 2 | R (0x52, 0x1000) | 4 = SwitchAutoAccelerator | `gp+0x209` (u8) | 0x2434/35 |
| 3 | X (0x58, 0x200) | 0 | `cfg+0x230c` (u8, **global**) | 0x242a/2b |

Group names from step7_plan.md §1.1 (0x51bb04). Hence [strong HYPOTHESIS]: L = assisted steering (gp+0x20c, default 1),
R = **automatic acceleration** (gp+0x209), Y = third assist (probably motion controls: it also touches the kart).
The toggle does **not** write into the config nor into the 13 arrays cfg+0x1fb4..+0x2074 (those are character/parts, step 5): no
index is used to write into the toggle, so in pause there is no out-of-bounds write. The visual state (0x51c440, 0x51ca6c)
reads only the GamePlayer (and 0x425888(i), which returns 0 for i > 3).

### B.2 Persistence: 0x3fe040 (save) and 0x3fdd70 (load) [VERIFIED static]
Both receive `x19 = cfg + 0x1fa4` (sites 0x4c3c14, 0x535400, 0x5324f4, 0x4b72d4: `mov w9,#0x1fa4; add x0,x8,x9`) and loop over
`i < [cfg+0x1fa4]` = **number of locals (8 with the mod)**, with `gp = 0x8be068(0x8bf158(i))`.
- Encoding: 0 = never set (default), 1 = on, 2 = off (`cmp #0; cinc w, 1, eq`, 0x3fe0f4..0x3fe110).
- i == 0: bitfield in the account's save word (save+0x13618: bit 26-27 Y, 28-29 L, 30-31 R) → persistent.
- i > 0 with account (`gp+0x29c` != 0): word of that user's account.
- i > 0 **guest** (`gp+0x29c` == 0): three contiguous `int[4]` arrays (NOT among the 13 of step 5):

| array | address | assist | save | load |
|---|---|---|---|---|
| A | cfg+0x2310 (= x19+0x36c) | Y (gp+0x208, kart+0x394) | 0x3fe16c | 0x3fde54 |
| B | cfg+0x2320 (= x19+0x37c) | L (gp+0x20c) | 0x3fe170 | 0x3fde58 |
| C | cfg+0x2330 (= x19+0x38c) | R (gp+0x209) | 0x3fe174 | 0x3fde5c |

  Address = `x19 + i*4 + off` (0x3fe168 `add x8,x19,x20,lsl #2`): **no clamp**.

### B.3 Out-of-bounds writes with i = 4..7 (guests) [VERIFIED static; execution at runtime strong HYPOTHESIS]
Every call of 0x3fe040 with 8 locals (end of kart selection 0x4c3c1c, race page 0x535404) writes:

| i (player) | A[i] ends up in | B[i] ends up in | C[i] ends up in |
|---|---|---|---|
| 4 (P5) | B[0] cfg+0x2320 | C[0] cfg+0x2330 | **cfg+0x2340** (s32 index) |
| 5 (P6) | B[1] (L of P2) | C[1] (R of P2) | **cfg+0x2344** (u8 flag, u8 flag, 2 B) |
| 6 (P7) | B[2] (L of P3) | C[2] (R of P3) | **cfg+0x2348** (low half of a pointer) |
| 7 (P8) | B[3] (L of P4) | C[3] (R of P4) | **cfg+0x234c** (high half of the same pointer) |

The structure at **cfg+0x2340** (16 B) [VERIFIED static] — `step7_data/u_cfg2340_users.txt`:
- init `0x3fe96c` = {s32 -1, u8 0, u8 1, u64 0} (at cfg ctor 0x402ec8, at 0x53371c in the race page, 0x54a484, 0x54af80);
- `+0x2340` index into a table of 0x308 B records (0x54b280: only `cmp #5/#0xb; b.gt`);
- `+0x2344` byte that changes the end-of-race flow (0x539b34: 0x538088 vs 0x537fe0; also 0x51e5c4, 0x53a6fc, 0x54ca04);
- `+0x2348` **pointer** (written at 0x54afa4/0x54bb38), dereferenced at 0x50cd7c (`ldr x9,[x21,#0x2348]; cbz x9; ldr w10,[x9,#0x60]`),
  0x50d89c, 0x50db3c, 0x50dfcc, 0x520954.

Consequences:
1. **Crash risk [strong HYPOTHESIS]**: guest P7/P8 write 1/2 into the two halves of the pointer → non-null value like
   0x0000000200000001 → data abort at the first reader that does not go through 0x3fe96c first. Reachability of the readers in 8-player VS
   not verified (they seem tied to ghosts/records).
2. **Altered end-of-race flow [HYPOTHESIS]**: the code of P6 (1/2) in the byte cfg+0x2344.
3. **Assists of P2-P4 overwritten [VERIFIED static]**: B[1..3] ← Y of P6-P8, C[1..3] ← L of P6-P8. At load time the
  **automatic acceleration of P2-P4 is actually the assisted steering of P6-P8** (which by default is 1 = on).
4. Load 0x3fdd70 for i = 4..7 (when ProfileToEntriesHook does not limit to 4, i.e. with `sel8::slotsReady`): same
   out-of-bounds reads; R of P5..P8 = cfg+0x2340/0x2344/0x2348/0x234c decoded as codes (≠ 1 → off, 0 → default).

### B.4 Why P5 stays and P6-P8 do not [HYPOTHESIS, consistent with B.3]
- R (auto-acc) of P5 is saved in cfg+0x2340 (whole, aligned s32): if nobody calls 0x3fe96c between save and load
  the value 1 survives → P5 on.
- R of P6 ends up in the two flag bytes (0x2344/0x2345), R of P7/P8 in the pointer: these fields are rewritten by the game
  (0x3fe96c: +4 = 0, +5 = 1 → int 0x100; +8 = 0; 0x54afa4 puts a real pointer there) → read as ≠ 1 or 0 → off.
- P2-P4 on because they read C[1..3] = assisted steering of P6-P8 (see B.3.3), not their own value.
- The A/B/C arrays are not zeroed by the init 0x3fd32c (which zeroes x19+0x2e4..0x35c and 0x360..0x36a); whether the cfg is written into the
  save file is not verified: persistence between sessions of P2-P8 is [HYPOTHESIS].
Recommended confirmation (GDB, an 8-player race): watchpoint on cfg+0x2340 and cfg+0x2348 (`watch *(long*)(cfg+0x2348)`) and dump
`x/16wx cfg+0x2310` before/after 0x3fe040 and after 0x3fdd70.

### B.5 Proposed fix
**Urgent (minimal)**: prevent 0x3fe040 from exceeding 4, as ProfileToEntriesHook already does for 0x3fdd70 (but always, not only with
`!slotsReady`). Original word at 0x3fe040: `d10283ff` (`sub sp,sp,#0xa0`), relocatable.

**Complete**: shadow array in the module for players 4..7, same 0/1/2 encoding.
```cpp
namespace aid8 { static uint8_t code[3][4]; /* [0]=Y(+0x208) [1]=L(+0x20c) [2]=R(+0x209), players 4..7, RAM only */ }
static uint8_t* GpOf(int i) { return mk8dx::Fn<uint8_t* (*)(uint8_t*)>(0x8be068)(mk8dx::Fn<uint8_t* (*)(int)>(0x8bf158)(i)); }

HOOK_DEFINE_TRAMPOLINE(AidsSaveHook) {                   /* 0x3fe040(cfg+0x1fa4) */
    static void Callback(int32_t* field) {
        int32_t n = *field;
        if (n <= 4) { Orig(field); return; }
        *field = 4; Orig(field); *field = n;              /* no writes to cfg+0x2320..0x234c */
        if (!padui::active8) return;                      /* without extra pads 0x8bf158(4..7) would give pad 0 */
        for (int i = 4; i < n && i < 8; i++) {
            uint8_t* gp = GpOf(i); if (!gp) continue;
            uint8_t* kart = *(uint8_t**)(gp + 0x200);
            aid8::code[0][i - 4] = (kart && kart[0x394]) ? 1 : 2;   /* like 0x3fe0ec (the game does not check for a null kart) */
            aid8::code[1][i - 4] = *(int32_t*)(gp + 0x20c) ? 1 : 2;
            aid8::code[2][i - 4] = gp[0x209] ? 1 : 2;
        }
    }
};
/* ProfileToEntriesHook (0x3fdd70): ALWAYS limit to 4, then apply the shadow with the same decoding as the game */
static void ApplyAids(uint8_t* cfg, int i) {
    uint8_t* gp = GpOf(i); if (!gp) return;
    uint8_t* kart = *(uint8_t**)(gp + 0x200);
    auto ctl3 = [&] { return kart && *(int32_t*)(kart + 0x73c) == 3; };            /* default of Y and R */
    int a = aid8::code[0][i - 4], b = aid8::code[1][i - 4], c = aid8::code[2][i - 4];
    bool y = a ? a == 1 : ctl3();
    gp[0x208] = y; if (kart) mk8dx::Fn<void (*)(uint8_t*, bool)>(0x7ce99c)(kart, y);
    bool off = *(int32_t*)(cfg + 0x1fb0) == 1 || mk8dx::Fn<bool (*)()>(0x4247dc)();     /* 0x3fdf20/0x3fdf34 */
    *(int32_t*)(gp + 0x20c) = off ? 0 : (b ? b == 1 : 1);
    gp[0x209] = (off || mk8dx::Fn<bool (*)()>(0x422548)()) ? 0 : (c ? c == 1 : ctl3());
}
```
- In ProfileToEntriesHook: `*field = min(n,4); Orig(field); *field = n; if (slotsReady) for i in 4..n-1: ApplyAids(cfg, i)`.
  `cfg = (uint8_t*)field - 0x1fa4`.
- Persistence between sessions: the shadow lives in RAM (lasts as long as the game stays open). To survive a restart a
  file on SD written by the module would be needed (nn::fs) [not necessary for now].
- Residual risks: no game write with index ≥ 4 remains in the three arrays; the toggle in pause stays unchanged.

### B.6 Cleanup of the already touched save [HYPOTHESIS]
After installation: the R/L values of P2-P4 (C[1..3]/B[1..3]) may contain the codes of P6-P8: it is enough to turn the
assists of P2-P4 on/off once. The structure cfg+0x2340 is reinitialized by the game (0x3fe96c at cfg ctor and at 0x53371c).

---

## Offset summary

| what | offset | original word | action |
|---|---|---|---|
| PlayerPos frame per slot | 0x50efa8 | fc1e0fe8 | TRAMPOLINE, slot → parity per column (split 8) |
| (alternative) slot argument | 0x547ec0 | 2a1403e1 | INLINE, W[20] |
| assists save | 0x3fe040 | d10283ff | TRAMPOLINE, limit 4 + shadow 4..7 (**urgent**) |
| assists load | 0x3fdd70 | (existing hook) | limit 4 always + ApplyAids 4..7 |
