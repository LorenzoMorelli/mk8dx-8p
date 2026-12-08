# Step 5b step 8 – 8-colour palette in the race and in the results (static plan, main 4.0.1)

Static analysis only: `src/` not modified, no build, Eden not started.
Sources: `../img/main.bin` / `../img/main.ann.asm`; RomFS 4.0.1 `../romfs-tmp/v4/race.sarc`, `../romfs-tmp/chg4/_UI_cmn_ending.sarc`,
`/UI/USen/race.sarc` (contains `rc_L_Rank_00`), extracted anew from the XCI + NSP 4.0.1 with `tools/bktr.py`
(base `secure/2f13e39e….nca@0x17018600`, update `9b5ca186….nca@0x1a23d0`, titlekey from the NSP's `.tik`; only this file).
Comparison with 3.0.5: `../romfs-tmp/v3/`, `chg3/`.
Data: `step5b_data (unpublished data)/p8_verify.py` (+ `.txt`, **0 errors**), `p8_romfs_frames.txt` (colour tables per frame),
`p8_anims.py` (list of animations/frames of a sarc), `p8_colortab.py` (value per frame of a colour animation).
Labels: [VERIFIED] = read in the asm or in the layouts; [HYPOTHESIS] = to be confirmed in Eden.

## 0. Short answer

- **The 4.0.1 RomFS already contains the P5-P8 colours for all race/results elements** [VERIFIED]: compared with 3.0.5
  six colour animations grew by exactly 4 frames (+8 for the Rank) and the new frames are red, blue, purple, orange,
  the same as the menu (ColorChange 7..10).
- The 4.0.1 main however uses **two encodings** of the player colour and neither knows P5-P8:
  - **HUD code** (`0x420d18`, race cells): 0 = 1 player, 1..4 = P1..P4, 5/6 = red/blue team, **CPU impossible here**;
    the new frames are **7..10** (ItemBox, LapCoin, BtScore, Alarm: frame = code) and **16..19/20..23** for the Rank (textures
    `tc_RC_Metal5P..8P` / `tc_RC_5P..8P`);
  - **rows code** (`0x420da0`, standings, minimap icons, final GP standings): 0 = 1 player, 1..4 = P1..P4,
    5 = CPU, 6/7 = teams, 8/9 = team CPUs; the new frames are **10..13** (Result, TotalResult; map = code-1 = 9..12).
- Both go through a single point: `0x86a708(entry+0x4c)` (table {0,1,2,3}, index ≥ 4 → 4). Today `PlayerColorIdxHook`
  (0x86a720) remaps 4..7 → 0..3.
- **Plan**: 5 inline hooks (one replaces `PlayerColorIdxHook`), all active only for local index 4..7 (the CPUs have
  `entry+0x4c = -1`): P1-P4 and CPU stay bit-for-bit identical, and no value goes beyond the frame count of the 4.0.1 layout.
  No table in the main is indexed with the colour (all consumers use it only as an animation frame) [VERIFIED].

## 1. P5-P8 colours from the Switch 2 screenshots (user's rule)

`step7_data (unpublished data)/ref_switch2_gara8.png` (8-player race, P1-P4 on top, P5-P8 below; characters Mario, Yoshi, Luigi, Roy / Bowser,
King Boo, Piranha Plant, Wiggler) and `ref_switch2_classifica8.png` (12-player standings) [VERIFIED by eye]:

| player | race: item ring (ItemBox) | race: position number (Rank) | standings: row | colour |
|---|---|---|---|---|
| P1 Mario | yellow | gold "1st" (P1 metal texture) | yellow | yellow |
| P2 Yoshi | cyan | cyan "6th" | cyan | cyan |
| P3 Luigi | pink | pink "9th" | light pink | pink |
| P4 Roy | green | green "12th" | green | green |
| **P5 Bowser** | (no item) | **red "4th"** | **red** (Bowser, 8th) | **red** (255,50,30) |
| **P6 King Boo** | **blue** | blue/lavender glyph | **blue** (King Boo, 7th) | **blue** (10,80,250) |
| **P7 Piranha Plant** | **purple** | **purple/magenta "10th"** | **purple** (Piranha Plant, 10th) | **purple** (140,20,255) |
| **P8 Wiggler** | **orange** | (covered) | **orange** (Wiggler, 9th) | **orange** (240,65,0) |
| CPU (Kamek, Peach, Wendy, Villager) | – | – | dark (black a=180) | CPU frame unchanged |

Coin/lap bases (LapCoin): black for everyone, P5-P8 included. It matches the menu colours (P5 red, P6 blue, P7 purple,
P8 orange) and the 4.0.1 frames below.

## 2. Consumers of the player colour: complete list [VERIFIED]

Single chain [VERIFIED, `p8_verify.py` §0]: `0x86593c` (`ldr w0,[x0,#0x4c]`) → `b 0x86a708`. `0x86a708` has a single
caller (0x865940), `0x86593c` two (0x420d88 in `0x420d18`, 0x420dec in `0x420da0`). No u64 pointer to
0x86593c/0x86a708/0x420d18/0x420da0 in the binary (vtable pointers such as 0x513914 do exist): no indirect calls.
Search for other "local index → colour" conversions (`ldr wN,[x,#0x4c]` followed by `+1`/`csinc`): only 0x52082c (pause, §2.3).

### 2.1 HUD code: `0x420d18(entryId)` → c = idx+1
`settings+0x27` (teams) → 5/6 without going through 0x86a708; `raceMgr+0x178 < 2` → 0; otherwise `0x86a708(+0x4c) + 1`.
Callers: **0x5489e4** (RaceView 0x547f78, once per cell), 0x52432c and 0x524d04 (**teams only**: `cbz` on
`settings+0x27` at 0x524324/0x524cfc → always 5/6, not touched).

| # | consumer (site) | layout / animation | use of c | frames 3.0.5 → 4.0.1 | new frames P5..P8 | c for P5-P8 today | needed |
|---|---|---|---|---|---|---|---|
| H1 | ItemBox `0x512720` (0x5489f8) | `rc_L_ItemBox_00` `G_Color_00` (ring, number base) | frame = c | 6 → **10** | 7 red (255,50,30), 8 blue (10,80,250), 9 purple (140,20,255), 10 orange (240,65,0) | 5 → team red | c = 7..10 |
| H2 | Rank `+0x1dc` (0x548a04) → `0x513b20` (bind 0x5139c8, per frame 0x513f78, 0x51413c) | `rc_L_Rank_00` (USen/race.sarc) `G_Rank_00` FLTP `P_Rank_Mpg_00` | c=0: min(pos,3); c 1..4: c-1+8 (pos<3, metal) / +12; **c>4: c∓1** (team variants) | 15 → **23** (textures 16 → 24) | **16..19 = Metal5P..8P, 20..23 = 5P..8P** | 5 → MetalRed/Red | dedicated hook (H8-C) |
| H3 | LapCoin `0x512fa4` (0x548a14) | `rc_L_LapCoin_00` `G_ColorPtn_00` | frame = c | 6 → **10** | 7..10 black (like 1..4) | 5 → **red** bases | c = 7..10 |
| H4 | BtScore `0x514ecc` (0x548a24) | `rc_L_BtScore_00` `G_ColorPtn_00` (battle) | frame = c | 6 → **10** | 7..10 black | 5 → red | c = 7..10 |
| H5 | Alarm_00/01 `0x526048` (0x548a3c, 0x548a60) | `rc_L_BackAlarm_00` `G_Alarm_00` (#8, item alarm light) | frame = c | 6 → **10** | 7 (255,10,0), 8 (10,80,250), 9 (120,0,255), 10 (240,65,0) | 5 → red | c = 7..10 |

Pane names [VERIFIED]: strings loaded in the same function 0x547f78 (`L_ItemBox_00` 0x548004, `L_Rank_00`
0x548068, `L_LapCoin_00` 0x548184, `L_BtScore_00` 0x5482fc, `L_Alarm_00/01` 0x548468/0x54850c). All the functions set
`frame = (float)(c & 0xff)` (ucvtf at 0x512744, 0x512fcc, 0x514f08, 0x52606c) with no tables or limits.

### 2.2 Rows code: `0x420da0(entryId)` → c = idx+1, CPU = 5
`raw = 0x86a708(+0x4c)`; `c = raw+1`; if `cfg+0x1a40` (teams): `c = 6/7 + (c==5 ? 2 : 0)`; otherwise if c==1 and
`raceMgr+0x178 == 1` → 0.

| # | consumer (site) | layout / animation | use of c | frames 3.0.5 → 4.0.1 | new frames P5..P8 | c for P5-P8 today | needed |
|---|---|---|---|---|---|---|---|
| R1 | results row `0x5205cc` (0x520600; Race_Result pages, Award and standings in the pause) | `rc_L_Result_00` `G_PlayerColorChange_00` (W_BG_00/01, texts) | frame = c (0x520880) | 9 → **13** | **10 (255,50,30), 11 (10,80,250), 12 (140,20,255), 13 (240,65,0)** | 5 → black CPU | c = 10..13 |
| R2 | minimap icon `0x50ad24` (0x50b008; the branch 0x420edc is the online one) | `rc_L_DRC_MapIconChara_00` `G_EdgeColorChange_00` (group 1 slot 0, registered at 0x50a420) | c==5/8/9 → `+0x114 = 1` (non-human); if c≠5 frame = c - (c>5) | 8 → **12** | **9 (220,0,0), 10 (10,10,200), 11 (120,0,255), 12 (240,65,0)** | 5 → no frame, treated as CPU | c = 10..13 |
| R3 | final GP standings `0x50541c` (0x505460) | `ed_L_TotalResult_00` (ending.sarc) `G_ColorPtn_00` slot 0 + `Loop` slot 1 | +0xd0 = c; frame = c (0x50577c); `Loop` (bar light) only if c≠5 and **c≤7** (0x5057a8) | 9 → **13** | **10 (255,20,30), 11 (10,50,250), 12 (140,0,255), 13 (240,35,0)** (W_BarBase) | 5 → black bar, no Loop | c = 10..13 and Loop also for 10..13 |

Membership of 0x50ad24 in the MapIconChara class: [strong HYPOTHESIS] (same group 1 / slot 0 = `EdgeColorChange` of the ctor
0x50a3d0, formula c-(c>5) consistent with the 12-frame table: teams 6/7 → 5/6, team CPUs 8/9 → 7/8).

### 2.3 Colour directly from the local index (without 0x86a708)
| # | site | use | P5-P8 today | needed |
|---|---|---|---|---|
| P1 | `0x5205cc` with arg4 = 1 (only variable caller 0x53fdbc, standings in the pause): 0x52082c `ldr w8,[x8,#0x4c]`, 0x520830 `cmp w8,#0`, 0x520834 `csinc w20,w20,w8,lt` | frame = l+1 (overwrites the colour of R1) | l=4..7 → frame 5..8 (black/team red/team blue/semi-transparent team red) | frame 10..13 |

### 2.4 Excluded (no action) [VERIFIED unless indicated]
- 0x52432c / 0x524d04: teams only (c = 5/6).
- `0x50efa8` (frame `(slot&1)+2`), the loops `cmp w8,#3` on `+0x4c` at 0x868fc0/0x86901c/0x86b970 (they call 0x8653cc, not colour).
- `rc_L_DRC_MapIconPrison_00` (8 frames, unchanged, Cops and Robbers battle), `G_TeamColor_*` (2 frames, teams),
  `rc_L_RivalName_00` (2 frames), `cm_L_CameraPlay_00` `G_Color_00` (14 frames, new, GameChat/camera: never active on Switch 1
  [HYPOTHESIS]; no call to 0x420d18/0x420da0 in its path).
- Menu (`ColorChange` cursors 7..10, `KPSlotCursor` 5..8) and SgOunce pause: already handled in steps 5b/7.

## 3. Map local index → code → frame (goal)

| local (entry+0x4c) | raw 0x86a708 | HUD code 0x420d18 | frame ItemBox/LapCoin/BtScore/Alarm | Rank frame pos<3 / pos≥3 | rows code 0x420da0 = Result/TotalResult frame | map frame |
|---|---|---|---|---|---|---|
| 0..3 (P1-P4) | 0..3 | 1..4 | 1..4 | 8..11 / 12..15 | 1..4 | 1..4 |
| -1 (CPU) | 4 | (5, but the HUD exists only for locals) | – | – | 5 | none (CPU) |
| **4..7 (P5-P8)** | **6..9** (H8-A) | **7..10** | **7..10** | **16..19 / 20..23** (H8-C) | **10..13** (H8-B) | **9..12** |

All the maxima match the 4.0.1 frame count (frame N with N = frameSize is valid: 3.0.5 already uses frame 6 of
`G_ColorPtn_00` with frameSize 6 for the blue team) [VERIFIED]. On a 3.0.5 layout the frames beyond the maximum would be
clamped by the ui2d runtime (no out-of-bounds access, only a wrong colour) [HYPOTHESIS].

## 4. Exact plan (hooks, words verified with `p8_verify.py`, 0 errors)

Common condition: only local index 4..7 **and** more than 4 locals (`raceMgr+0x178 > 4`; in vanilla a local always has
`+0x4c` 0..3 and the CPUs -1, so even without the second condition nothing would change; we keep it as a safety belt,
and we do not use `view8::split` because on Race_Result/Award it is not guaranteed [HYPOTHESIS step 7]).

| id | type | site (first word) | register | action | effect |
|---|---|---|---|---|---|
| **H8-A** | INLINE | **0x86a770** `str w8,[x19]` (**0xb9000268**), in 0x86a708; also the target of the `b` at 0x86a72c | W20 = local index (0x86a718 `mov w20,w0`), W8 = raw | `if (W20 ∈ [4,8) && Local8()) W8 = W20 + 2` | raw 6..9 → HUD 7..10, rows (with H8-B) 10..13. **Replaces `PlayerColorIdxHook` at 0x86a720 (0x7100129f), no longer to be installed** |
| **H8-B** | INLINE | **0x420df4** `orr w8,wzr,#3` (**0x320007e8**), in 0x420da0, right after 0x420df0 `ldr w20,[sp,#8]` | W20 = raw | `if (W20 ∈ [6,9]) W20 += 3` | 0x420e60 `add w20,w20,#1` → 10..13; teams: c≠5 → 6/7 (human) like P1-P4 |
| **H8-C** | INLINE | **0x513ca8** `ucvtf s0,w8` (**0x1e230100**), branch `c > 4` of 0x513b20 (target of 0x513c50) | W8 = c, X19 = Rank | `if (W8 ∈ [7,10]) W8 += (*(int16_t*)(X19+0x1d4) < 3) ? 10 : 12` | then `±1` (0x513cb0..0x513cc0): c+9 = 16..19 (Metal5P..8P) if pos<3, c+13 = 20..23 (5P..8P) |
| **H8-D** | INLINE | **0x520830** `cmp w8,#0` (**0x7100011f**), 0x5205cc pause branch | W8 = entry+0x4c | `if (W8 ∈ [4,8) && Local8()) W8 += 5` | `csinc` → frame l+6 = 10..13 (standings rows in the pause) |
| **H8-E** | INLINE | **0x5057a8** `cmp w8,#7` (**0x71001d1f**), 0x50541c final standings | W8 = c (+0xd0) | `if (W8 ∈ [10,13]) W8 = 1` | bar `Loop` also for P5-P8 (w8 is re-read at 0x5057b0: no other use) |

No intervention is needed on H1, H3, H4, H5, R1, R2 (frame = c or c-1 already right with the new codes) nor on R3 beyond H8-E.

### 4.1 C++ sketch (to be integrated in `main.cpp`, group H6b)
```cpp
namespace pal8 {   /* step5b step 8: 8-colour palette (step5b_plan_p8.md) */
    static bool Local8() { uint8_t* rm = race8::RaceMgr(); return rm && *(int32_t*)(rm + 0x178) > 4; }
}
/* H8-A: 0x86a770 `str w8,[x19]` (0xb9000268) in 0x86a708(local index) -> raw colour. Locals 4..7 -> 6..9
 * (HUD code 0x420d18 = 7..10: P5-P8 frames of ItemBox/LapCoin/BtScore/Alarm 4.0.1). Replaces the old 0x86a720. */
HOOK_DEFINE_INLINE(PlayerColorIdxHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t l = ctx->W[20];
        if (l >= 4 && l < 8 && pal8::Local8()) ctx->W[8] = l + 2;
    }
};
/* H8-B: 0x420df4 `orr w8,wzr,#3` (0x320007e8) in 0x420da0: raw 6..9 -> 9..12 (rows code 10..13 after the +1) */
HOOK_DEFINE_INLINE(RowColorP8Hook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t r = ctx->W[20];
        if (r >= 6 && r <= 9) ctx->W[20] = r + 3;
    }
};
/* H8-C: 0x513ca8 `ucvtf s0,w8` (0x1e230100) in 0x513b20 (Rank, branch c > 4): c 7..10 -> Metal5P..8P (16..19) / 5P..8P (20..23) */
HOOK_DEFINE_INLINE(RankColorP8Hook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t c = ctx->W[8];
        if (c >= 7 && c <= 10) ctx->W[8] = c + ((*(int16_t*)((uint8_t*)ctx->X[19] + 0x1d4) < 3) ? 10 : 12);
    }
};
/* H8-D: 0x520830 `cmp w8,#0` (0x7100011f) in 0x5205cc (standings in the pause): frame = l+1 -> l+6 for locals 4..7 */
HOOK_DEFINE_INLINE(PauseRowColorP8Hook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t l = ctx->W[8];
        if (l >= 4 && l < 8 && pal8::Local8()) ctx->W[8] = l + 5;
    }
};
/* H8-E: 0x5057a8 `cmp w8,#7` (0x71001d1f) in 0x50541c (ed_L_TotalResult): bar Loop also for 10..13 */
HOOK_DEFINE_INLINE(TotalResultLoopP8Hook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t c = ctx->W[8];
        if (c >= 10 && c <= 13) ctx->W[8] = 1;
    }
};
```
Installation: in the `h6[]` table (main.cpp ~3523) replace `{0x86a720, 0x7100129f}` with `{0x86a770, 0xb9000268}` and
`PlayerColorIdxHook::InstallAtOffset(0x86a720)` with `InstallAtOffset(0x86a770)`. The other four as a separate
"all or nothing" group, with word verification:
```cpp
static const W p8[] = {{0x420df4, 0x320007e8}, {0x420df0, 0xb9400bf4}, {0x420e60, 0x11000694},
                       {0x513ca8, 0x1e230100}, {0x513c48, 0x7100111f}, {0x513cac, 0x79c3aa68},
                       {0x520830, 0x7100011f}, {0x520834, 0x1a88b694},
                       {0x5057a8, 0x71001d1f}, {0x5057b0, 0xf9403a68}};
/* if all ok: RowColorP8Hook(0x420df4), RankColorP8Hook(0x513ca8), PauseRowColorP8Hook(0x520830), TotalResultLoopP8Hook(0x5057a8) */
```
If the p8 group is not installed, H8-A alone would give: correct HUD except the Rank (code 7..10 → frame 6..9/8..11 =
Red/Blue/Metal1P..), rows and map with frame 7..10 (team colours) → **H8-A and the p8 group must be installed together**
(or, in case of an unexpected word, fall back to the old 0x86a720 = P1-P4 colours).

### 4.2 Guarantees
- **P1-P4 identical** [VERIFIED]: H8-A acts only with W20 ∈ [4,8); H8-B only on raw 6..9, H8-C on c 7..10, H8-E on c 10..13,
  values that the vanilla code never produces (raw ≤ 4; HUD code ≤ 6; rows code ≤ 9); H8-D only with l ∈ [4,8).
- **CPU identical** [VERIFIED]: `entry+0x4c = -1` (STRUCTS: "+0x4c local index (-1)") → as u32 outside [4,8) → raw 4 → 5.
- **Teams identical** [VERIFIED]: 0x420d18 exits earlier (5/6); 0x420da0 compares only c==5 (CPU) → human P5-P8 like P1-P4;
  0x52432c/0x524d04 teams only.
- **No out-of-bounds index** [VERIFIED]: no consumer uses the colour as an array index (only `ucvtf` → frame,
  comparisons with 5/7/8/9); the maximum frames (10, 13, 12, 23) are ≤ the frameSize of the 4.0.1 layouts. The only table on the path: the
  lazy one of 0x86a708 (`0x135b354`, 4 entries) read only in the `b.lo` branch (index < 4): H8-A writes W8 **after** the branch.
- `0x420d18` with `raceMgr+0x178 < 2` gives 0 before 0x86a708: with 1 player nothing changes.

### 4.3 To be verified in Eden [HYPOTHESIS]
1. 8-local race: item ring and alarm light of P6/P7/P8 blue/purple/orange, Rank of P5-P8 with the `tc_RC_5P..8P` textures
   (red/blue/purple/orange as in the screenshot), coin/lap bases black (no longer red).
2. Minimap: P5-P8 icon border coloured (frame 9..12) and icons no longer treated as CPU (`+0x114 = 0`).
3. Race_Result / pause / final GP standings: P5-P8 rows red/blue/purple/orange, CPU dark; bar Loop on P5-P8.
4. That `raceMgr+0x178` stays > 4 on Race_Result/Award (if not, remove `Local8()` from H8-A/H8-D: the condition on the index
   is enough by itself).
5. Colours of the `tc_RC_5P..8P` textures not decoded (BNTX): order inferred from the names and from the screenshot.

## 5. Data
- `step5b_data (unpublished data)/p8_verify.py` / `p8_verify.txt`: 65 words verified (chain, consumers, 5 sites), 0 errors.
- `step5b_data (unpublished data)/p8_romfs_frames.txt`: per-frame tables of `G_Color_00` (ItemBox), `G_ColorPtn_00` (LapCoin, BtScore,
  TotalResult), `G_Alarm_00`, `G_EdgeColorChange_00`, `G_PlayerColorChange_00`, `G_Rank_00` (texture per frame, base and 4.0.1)
  and diff of the frame count 3.0.5 → 4.0.1.
- `step5b_data (unpublished data)/p8_anims.py`, `p8_colortab.py`: scripts (they use `p7_lyt.py`/`p7_flan.py`).
