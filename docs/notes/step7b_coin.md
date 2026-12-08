# Step 7b – The 3D "coin" in the P6-P8 cells of the 8-player selection: static analysis

Date: 4 Nov 2026. Static analysis only (`../img/main.ann.asm`, `../img/main.bin`, `src/program/main.cpp`, logs and screenshots
already in `step7b_data/`). Eden and GDB not used, `src/` and `switch_env/` not modified. From the 4.0.1 RomFS I extracted read-only,
into the scratchpad, only `/UI3D/BaseTable/BaseTable.bfres` and `/RaceCommon/BattleCoin/BattleCoin.bfres`, with `tools/bktr.py`.
Verification: `step7b_data/coin_verify.py` → `step7b_data/coin_verify.txt`, **294 OK, 0 FAIL**. The script checks 4-byte words,
targets of `b/bl`, vtable qwords, floats, strings, the 18 readers of X+0xac and the names inside the two bfres.
Labels: **[V]** = verified in the disassembly or in the data, **[I]** = hypothesis, **[D]** = measured data (log/screenshot).

---

> **Update (Measurement 1, below §7):** the kart body coins in the menu **do not exist** (body+0x430/+0x438 = NULL for the 8
> units, [D] coindiag probe) and the code confirms it: 0x11cd6c skips the creation in modes 5/7 (0x11cd90..0x11cd98). Sections
> 1.1/2/3 remain valid as a description of X+0xac, but the ItemCoin/BattleCoin hypothesis and the fix F1/F1′ **lapse**.
> Updated hypotheses and decisive measurement in §7.

## 0. Summary

1. **3D coins in the menu.** In the binary and in the menu assets there are only three coin-shaped models [V]:
   - the **"Ticket"** of the `BaseTable` pedestal;
   - two coin models attached to the **body of each kart**, i.e. to the KartUnit:
     - **BattleCoin**, in body+0x430: it is the coin counter;
     - **ItemCoin**, in body+0x438: they are the collected coins (`/Item/ItemCoin/ItemCoin.bfres`, created only for karts with
       a type 0 descriptor).

   In the menu room (LocalRoom, Earth, SpaceToad, Sun, VRNetwork) there is no coin. No code replaces a
   missing model with a coin: the "loading placeholder" hypothesis has no support in the code.
2. **The Ticket is excluded [V + reasoning].** It is a token with a different texture for 6 DLC characters (Tanuki Mario, Cat
   Peach, Link, Villager, Isabelle, Dry Bowser). It is shown only if P1-P4 have chosen one of those 7 ids (0x1e..0x24). Its
   visibility applies to the whole model: if it were the Ticket, it would also be seen in the P2-P4 cells, because in variant A they show
   the same pedestals 1..3. Moreover `m3d8::MenuFrame` hides it every frame.
3. **Most likely object: the kart body coins of units 4..7** [I, ~60 %]. The remainder is Ticket (~10 %) and an object not
   yet identified (~30 %).
4. **4-entry table [V].** The game computes the view mask of the two body coins **whole**:
   - functions 0x11e91c (body reset) and 0x121b18 (per-frame visibility);
   - formula: `1 << X+0xac`, where X+0xac is the kart's **view slot**;
   - if X+0xac < 0 the mask becomes **0xffff, i.e. all the views**.

   X+0xac is assigned only in the ctor of X (0x16fdb0..0x16ff30). The loop goes over the **4 slots** of the scene (scene+0xb0..+0xbc,
   with viewport index limited to 5: `cmp #5`). Units 4..7 have no slot, so they stay at **-1**.

   Consequences:
   - the coins of units 4..7 are enabled in all views, including 4..7;
   - this write cancels the clearing of bits 4..7 that `ModelCreateHook` does at creation;
   - `UnitViewBit` does not fix it: it only touches the nodes of the KartUnit list, whereas the coins are "bare" models pushed
     directly by 0x121ab8.

   The coins of units 0..3 instead have `1 << slot`: only their own view, never views 4..7.
5. **P5 versus P6-P8.** The mask explains why the coins appear only in the extra views and only for units 4..7. **It does not
   explain by itself why view 4 (P5) remains without any**: unit 4 also has -1.
   - **H-A [I], preferred:** the per-view state of the coin is processed only for the first 5 views. The "4+1" is that of the 5 scene
     viewports (`0x16e184` bits 0..4, clamp `cmp #5`). In views 5..7 a default "visible" state remains. The exact
     site has not been found.
   - **H-B [I]:** the runtime masks are different from those expected.

   The measurements in §4 decide between the two in one session, with logs only.
6. **Plan.**
   - **0 new hooks for the measurements:** a log block in `m3d8::MenuFrame` and 4 one-shot tests behind the option
     `MK8DX_P7_COINTEST`.
   - **Flow-faithful fix, F1:** 1 inline hook at **0x16ff34** (`bd40f660`). It extends the kart's view-slot table to 8:
     unit k = 4..7 → X+0xac = k, with the same rule as 0..3. So the game computes the `1<<k` masks by itself.
     - Prerequisite: audit of the 18 readers of X+0xac. At least one is at risk: 0x147f34, menu camera, where the camera slot
       index is limited to 4.
     - If H-A is confirmed, F1 is not enough: the per-view processing limited to 5 must be extended to 8 (F2, site to be found with M3).

---

## 1. Q1 – What the object is

### 1.1 Inventory of the 3D coins [V]
| object | resource | where it is created | who pushes it into the draw list | view mask |
|---|---|---|---|---|
| **Ticket** of the pedestal | part of `UI3D/BaseTable/BaseTable.bfres` (0xee8b47) | 4 entries of the viewer `v+0x568+i*0x138`, ctor 0x42fc84 (`cmp x24,#0x3a8`) | the pedestal model | that of the pedestal (0x430cc4 → 0x68fa38, per view) |
| **BattleCoin** | `/BattleCoin/BattleCoin.bfres` (0xedbff0; RomFS `/RaceCommon/BattleCoin/`), shape `BattleCoin__m_Coin`, `__m_Coin_Side` | kart body, 0x11d508: `bl 0x8807a8` at 0x11d69c, `str [x19,#0x430]` at 0x11d6a4, **always** | 0x121ab8: only if body+0x48c ≥ 1 (0x121adc..0x121ae8) | whole: 0x11e91c (0x11e9bc..0x11ea1c), 0x121b18 |
| **ItemCoin** | `"ItemCoin"` (0xed6b08) + `"/Item/%s/%s.bfres"` (0xedc030), or `TS_ItemGesoCoin` in mode 3 | kart body, 0x11d508: only if **X+0xd0** (0x11d6b0/0x11d6b4), `str [x19,#0x438]` at 0x11d884 | 0x121ab8: **at every call**, unconditionally (0x121aec → `b 0x691dd0`) | whole: 0x11e91c (0x11ea20..), same formula |

- **X+0xd0 = (descriptor.type == 0)** [V]: 0x16faf0 `ldr w8,[L,#0xd54]`, 0x16fafc `cset eq`, 0x16fb00 `strb [X,#0xd0]`. L+0xd54 is the
  field +0x14 of the descriptor, i.e. the "type" (`LogDesc` q[5]).
  - In the 8-player selection the descriptors 0..7 are all **type 0** [D: `eden_log_rec_s3_stress8.txt` / `flow8_*`, lines
    `slotN ... type=0`].
  - So all 8 units have the ItemCoin.
- **Body** = X+0x50 [V: 0x16d810, 0x174e30]. X is the kart's model group (ctor 0x16fa58). It sits in entry+0x18, with entry =
  `unit+0x248 + sel*0x78` [V: 0x16ee14..0x16ee20, 0x16dfe4]. X+0xa8 is the kart index, i.e. unit+0x40 [V: 0x16ee24 → 0x16df1c →
  0x16dfd0 → 0x16fab4].
- **Per-frame push** (0x691dd0) [V]:
  - the model goes into the renderer's model list: `R+0x55c8` (= DLM+0x110), counter `R+0x55c0`;
  - the chain is 0x16cd14 → `0x174e18(X)` (only if unit+0x44 and unit+0x45; in the menu unit+0x4c is also needed) → `0x121ab8(body)`.
  - [strong I] A model that is not pushed is not drawn: the draw job goes through the DLM lists (step2_crash8v §1).
- **The BattleCoin count** (body+0x48c) is `min(entry[X+0xa8]+0x50, distance term)` (0x120d84..0x120edc).
  - `entry` are the entries of the manager `dg+0x218`. In the menu there are 8 [D: `diag218 +60 = 0x800000008`].
  - The ctor 0x86fabc zeroes +0x50 (0x86fb40).
  - In the menu the count is therefore 0 and the BattleCoin is not pushed [strong I]. That is why **ItemCoin is the best
    candidate**: it is pushed every frame, and it is the standard coin with the slot, as in the screenshots.
- **Position [I].** The ItemCoin bones are positioned only when coins arrive (0x1211a4 → `bl 0x122578` at 0x121240 → … → `b 0x122670` at 0x12261c). Without
  coins the model stays in the bind pose on the world origin. In the menu the origin coincides with the centre of the pedestal: all the
  menu models are there (`pos=0,0,0` in the logs [D]). This explains the coin standing "behind the kart, above the pedestal",
  the same in P6, P7 and P8 and independent of the character.

### 1.2 Why it is not the pedestal's Ticket [V + reasoning]
- What the Ticket is:
  - the BaseTable reset (0x42d04c) looks for "Ticket" (0x42d090 → 0x68f8fc), saves the index in entry+0xc8 and hides it
    (0x42d0e8, w2 = 0);
  - it is shown only by 0x42cf6c, called from the character change 0x148038 → 0x430e24, for ids 0x1e..0x24 (`sub #0x1e`,
    `cmp #6`); the frames of `Ticket_Change_ftp` are {0,2,3,4,1,5,3} (0xf26f10);
  - in the bfres the textures are `Ticket_{TanukiMario,CatPeach,Link,AnimalBoy,Shizue,HoneKoopa}_Alb` [V, RomFS]. It is a token
    with the image of one of the 7 DLC characters, not a plain coin.
- The Ticket's visibility is a flag of the whole model (vt+0x88 on the object `[model+0x38][idx]`), not per view. In variant A:
  - view 4+j shows pedestal j;
  - the same pedestal j is also seen in view j (P1..P4).

  A Ticket visible in P6-P8 would therefore also appear in P2-P4. In the screenshots this does not happen [D: eden_7b8/7b10].
- `m3d8::MenuFrame` calls `VwVisHook::Orig(v, j, false, b)` for 3 views out of 4 every frame, and 0x430cc4 with on = 0 also hides the
  Ticket (0x430cf8 → 0x430d44). The game shows it again (0x42d4e0..0x42d594) only if entry+0x130 = 1, i.e. after a DLC
  character of P1-P4. In the screenshots P2-P4 have none.

### 1.3 Requested links
- **Viewer slot (0..3 / 4..7):** no. The body coins do not go through the viewer, and the Ticket is excluded (§1.2).
- **KartUnit:** yes, body of the unit's X group. It does not depend on the **loading state** (+0x358) nor on the "model not
  ready": BattleCoin is always created, ItemCoin for type 0, both in the body ctor [V].
- **Room element seen by the extra cameras:** no. No coin in the room models (strings 0x429ffc..0x431d6c [V]).

## 2. Q2 – Why P6-P8 and not P5

### 2.1 The 4-entry table: the view slot X+0xac [V]
Ctor X (0x16fa58): `X+0xa8 = kart index`, `X+0xac = -1` (0x16fab0/0x16fab4). Then, only if X+0xd0:
```
for s in 0..3:                                  // 4 scene slots, unrolled: 0x16fdbc / 0x16fe18 / 0x16fe78 / 0x16fed8
    vp = scene[+0xb0 + 4*s]; if vp == -1: continue
    vp = (vp < 5) ? vp : 0                      // cmp #5 + csel (5 scene viewports)
    if (scene.vp[vp].state | 2) == 3 && scene.vp[vp].kart == X+0xa8 && X+0xac < 0:
        X+0xac = s                              // 0x16fe10 / 0x16fe70 / 0x16fed0 / 0x16ff30
// 0x16ff34: no other slot
```
- In the menu: slot→vp = {0,1,2,3}, kart of the vps = 0..3 [D: `kart masks 01 02 04 08 00 00 00 00`]. Units 0..3 → X+0xac = 0..3;
  **units 4..7 → -1**.
- **Whole mask of the coins** (0x11e91c reset; 0x121b18 per frame, BattleCoin only):
  - `(body+0x508 && [+0x508]+8 == 2) ? 0xffff : (X+0xac < 0 ? 0xffffffff : 1 << X+0xac)`;
  - it is written with 0x68fb7c, which does `strh` on every shape (0x68fbb0);
  - [V] 0x11ea0c..0x11ea1c, 0x121b2c..0x121b64.
- **The mod does not reach these masks:**
  - `ModelCreateHook` (0x69bb0c) zeroes bits 4..7 at **creation**, but the body reset rewrites them afterwards (0x172760 →
    0x11e91c);
  - `UnitViewBit` only goes through the list nodes (`0x113c88` → node+0x40). The body enters there as node body+0x60 (0x121ac8),
    the two coins do not (pushed directly by 0x121ae8 / 0x121afc);
  - the game touches only views 0..3 of the nodes (0x16e2cc..0x16e3bc) and of the body mesh (0x173020 → 0x121b0c: body+0x10,
    not the coins).

**Result [V in the logic, to be measured]:**
| unit | X+0xac | coin mask | views in which the coin can appear |
|---|---|---|---|
| 0..3 | 0..3 | `1 << slot` | only its own (0..3); in the original 4P nothing is seen, so there the coin is hidden by something else (§2.2) |
| 4..7 | -1 | 0xffff | **all**, including 4..7 |

### 2.2 Why not P5 (view 4) [I]
The table above explains why P1-P4 never show the coins of units 4..7 in the extra views. It does not explain why view 4
does not show them and views 5..7 do: unit 4 has the same -1. In the original 4-player game the coin of each unit (mask of its own
view, pushed every frame) is not seen. So there is a state that makes it invisible in the views processed "well".
- **H-A (preferred).**
  - The per-view state of the coin is computed only for the first **5** views: 4 players + 1, like the 5 scene viewports
    (0x16e184 reads bits 0..4, the X ctor limits the vp with `cmp #5`). Examples of per-view state: culling, LOD, visibility or
    per-view pose.
  - In views 5..7 the initial value would remain, "visible". The coins of units 4..7 (mask 0xffff) would therefore be seen
    **only in 5..7**, overlapped on the origin. This is what is observed.
  - The coins 0..3 (mask 0..3) and views 0..4 (processed state) stay clean.
  - The site with the limit at 5 **has not been found**: there are 30 `cmp #5` in the renderer 0x660000..0x740000, not analysed one
    by one.
- **H-B.** The runtime masks are not those expected (another writer not found), for example `{5}`, `{6}`, `{7}` on the
  coins of units 5..7 and `{4}` plus "not visible" on unit 4.
- **Excluded by the code [V]:**
  - per-kart arrays of 5 entries read out of bounds: `dg+0x218` has 8 entries [D];
  - viewer slot: the Ticket is excluded;
  - ViewCount of the coin models: 0x8807a8 creates with 4 (0x8807d4), `ModelCreateHook` raises to 8.

## 3. Q3 – Flow-faithful fix (after the measurements of §4)

### F1 – Kart view-slot table at 8 (1 inline hook) [V sites, I effect]
Same principle as the flow with N = 8. In the 8-player selection the slot of unit k is view k: cells 0..3 are Sub0..3, 4..7
the extra views. It is enough to extend the loop of the 4 slots. From there the game derives the `1<<k` masks both at reset (0x11e91c) and
per frame (0x121b18), with the same instructions used for 0..3.
```cpp
HOOK_DEFINE_INLINE(KartSlot8Hook) {      /* 0x16ff34 bd40f660 ldr s0,[x19,#0xf4]: after the 4 slots of the X ctor 0x16fa58 (also target of the cbz 0x16fdb4) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint8_t* X = (uint8_t*)ctx->X[19];
        int32_t k = *(int32_t*)(X + 0xa8), &slot = *(int32_t*)(X + 0xac);
        if (!X[0xd0] || slot >= 0 || k < 4 || k >= 8) return;
        if (!m3d8::N8() || menu8::LocalCount() <= 4) return;       /* 8-player menu only (KartDirector n = 8, 5-8 locals) */
        slot = k;                                                  /* like 0x16fe10..0x16ff30 for s = k */
    }
};
// installation inside the MK8DX_P7_MENU3D8 block: KartSlot8Hook::InstallAtOffset(0x16ff34);
```
- **Prerequisite: audit of the X+0xac readers** (18 sites verified in coin_verify: 0x113280, 0x11e9e8, 0x11ea2c, 0x121b2c,
  0x147f34, 0x16d51c, 0x16fe08/64/c4, 0x16ff24, 0x1708b4, 0x172a58/aa0/af8/b50, 0x175c28, 0x177c94, 0x17a90c).
  - **0x147f34 (high risk).** The kart menu compares X+0xac with obj+0xc0 and, if they match, assigns the camera in
    `0xc9074(CameraDirector+0x1f8, k, ...)`. The manager has 4 slots (`cmp w22,#4; csel` at 0xc8e98). With 4..7 it might overwrite
    the camera of slot 0. Today this branch does not fire (the search at 0x147f48 does not find a vp).
  - 0x16d51c (0x16d500, per-view visibility 0..3: with k ≥ 4 no `k == slot`, harmless).
  - 0x1708b4 (copied into body+0x214).
  - 0x175c28 / 0x177c94 (passed to 0x4217dc and to a function with `cmn #-1`: probably sound or voice per player).
  - If the audit finds limits at 4, F1 must be narrowed to the two mask formulas (F1′, below).
- **F1′ (narrowed variant, 2 trampolines, less faithful):** after `0x11e91c` (prologue `d101c3ff`) and after `0x121b18` (first word
  `aa0003e8`, `b` from 0x16d828 → trampoline on the target):
  - condition: 8-player menu and `X+0xac < 0` and `4 ≤ X+0xa8 < 8`;
  - action: reapply `0x68fb7c(coin, 1 << X+0xa8)` to body+0x430/+0x438. For 0x121b18 only with on = 1, otherwise 0;
  - it is the same formula with the extended slot, but only in those two points.
- **Expected effect:**
  - with H-B or "mask only": coins 4..7 limited to their own view and invisible as in P1-P4, i.e. no coin;
  - **with H-A**: coin k stays visible in view k (5..7), because there the per-view state is not computed. F2 is needed.

### F2 – (only if H-A) extend to 8 the per-view processing limited to 5
The site is searched for with measurement M3, then a targeted static analysis. The candidate is the model's "per-view calc" path,
restricted to the `cmp #5` of 0x6a5204..0x6a53b0, 0x6b1590..0x6b1928, 0x6ad740, 0x6aff34. It is not part of this report.

### Count
| phase | patches/hooks |
|---|---|
| measurements (§4) | 0 new hooks: log in `m3d8::MenuFrame` + option `MK8DX_P7_COINTEST` (tests T1..T4, one-shot mask writes) |
| F1 | 1 inline hook (0x16ff34) + audit of the 18 readers |
| F1′ (alternative) | 2 trampolines (0x11e91c, 0x121b18) |
| F2 (if H-A) | to be defined (1-2 sites expected) |

## 4. Measurements before the fix (logs only, no GDB, no hooks in hot paths)
All in `m3d8::MenuFrame` (already per frame), every 120 frames while `On8()`. For k = 0..7: `u = Unit(d,k)`. For sel = 0,1:
`X = *(u + 0x248 + sel*0x78 + 0x18)`, `body = *(X+0x50)`.

- **M1 – per-unit state.** Log:
  - `u+0x348`, `u+0x34c` (active sel/rebuild), `u+0x44/0x45/0x4c`;
  - `X+0xa8`, `X+0xac`, `X+0xd0`, `X+0x1ce`;
  - `body+0x48c`.
- **M2 – coin models.** For m in {body+0x430, body+0x438} log:
  - `m`, `m+0xe0` (ViewCount), `m+0x99` (bit 2 = in list this frame), `m+0x20`/`m+0x9c` (shape);
  - the OR and the AND of the masks `[[m+0x28]+i*0x38]+0xc` for i < min(+0x20, +0x9c), like 0x68fb20.

  Expected with H-A: units 0..3 → `1<<k`; units 4..7 → `ffff`; ItemCoin with `+0x99` bit 2 at every frame.
- **M3 – per-view state (discriminates H-A/H-B).** For the ItemCoin of unit 5 and of unit 4 log for v = 0..7 the first 16 bytes of
  `[m+0x60 + v*0x58]` (per-view entry) and `m+0x58 + (v*0xc)`. The same for the model body+0x10 as a reference. If the entries
  5..7 systematically differ from 0..4 (initial values versus computed), H-A is confirmed and we have the starting point
  for F2.
- **One-shot tests** (`MK8DX_P7_COINTEST`, one write at the first 8-player frame and then every frame, menu only):
  - **T1:** `0x68fb7c(m, 0)` for both coins of units 4..7. The coins disappear → object identified.
  - **T2:** ItemCoin only. **T3:** BattleCoin only. They say which of the two.
  - **T4:** `0x68fb7c(m, 1<<k)` for units 4..7, i.e. the effect of F1′/F1. If everything disappears → F1 is enough. If the coin stays
    in P6-P8 (from its own unit) → H-A, F2 is needed.
  - **Ticket check:** for i = 0..3 log `v+0x568+i*0x138+0x130`. Also log the Ticket's visibility
    (`[[mdl+0x38][+0xc8]]->vt+0x90(+0xca)`, like 0x42d544..0x42d560). Expected: 0, false.
- **Acceptance of the fix:**
  - no coin in P1-P8 with 8 cursors moving;
  - 4P unchanged;
  - M2 masks of units 4..7 = `1<<k`;
  - no camera regression in the 8-player menu (check of 0x147f34).

## 5. Uncertain points
1. **Which coin.** ItemCoin (preferred: pushed every frame, plain coin) or BattleCoin (pushed only with count ≥ 1, which
   in the menu is 0). T2/T3 tell.
2. **P5.** The mechanism that separates view 4 from 5..7 has not been found in the code (H-A). It is the least solid part:
   confidence ~50 % on H-A, ~30 % H-B, ~20 % other.
3. **Original visibility.** In the original it is not known why the coin of units 0..3, pushed and masked on its own view,
   is not seen (bones hidden by default? per-view state?). M2/M3 show it.
4. **F1 risk.** X+0xac readers with limits at 4, in particular 0x147f34 / CameraDirector with 4 slots. The static audit
   must be done before installing it.
5. The "behind the kart, above the pedestal" is deduced from the position at the origin (`pos=0,0,0` of all the menu models) and
   from the screenshots; the pose of the ItemCoin bones without coins has not been read from the bfres.

## 6. Data
- `step7b_data/coin_verify.py` / `.txt`: 294 OK, 0 FAIL. The RomFS names are checked with
  `--romfs <dir with BaseTable.bfres and BattleCoin.bfres>`, extracted with
  `tools/bktr.py keys <xci>@0x17018600 <nsp>@0x1a23d0 5ac982f853e174d8bb8b1f67e022af02 get <path> <out>`.
- Reference screenshots: `eden_7b8_sel8.png` (coins in P6, P7, P8; P5 without), `eden_7b10_sel8.png`, `eden_7b6_sel8.png`.
  In `eden_7b3_sel8.png` the coins are not seen because the 180 cells cut off the upper part of the model.

---

## 7. Measurement 1 (4 Nov, coindiag probe in Eden) and re-analysis

### 7.1 Data [D]
- For k = 0..7, active sel: X = entry+0x18 valid, X+0xa8 = k, **X+0xac = 0..3 for 0..3 and -1 for 4..7** (as foreseen in §2.1),
  X+0xd0 = 1, X+0x1ce = 0, body valid, body+0x48c = 0; **body+0x430 = body+0x438 = NULL for all units**.
  u+0x348 = 0/1, u+0x34c = -1, u+0x44 = u+0x45 = u+0x4c = 1. T1 (0x68fb7c(m,0)) therefore without effect.
- The user: plain coin with a slot, standing behind the kart above the pedestal, in P6/P7/P8 (never P5), both in the characters
  page and in the kart page.

### 7.2 Why the body coins are not there [V]
0x11cd6c, before the `bl 0x11d508` (BattleCoin/ItemCoin creation):
*(game disassembly excerpt removed)*
In the menu (A+8 = 5) the two coins are never created: my mistake in §1 (I had seen the creation but not the caller's guard).

### 7.3 Other coin models checked
- **Menu RomFS**: `LocalRoom.szs` (40.9 MB decompressed) and `Earth.szs` contain no names with coin/ticket/medal/gold: LocalRoom
  has only scene kart pieces (Body/Wing/Arm/Tire `_Std`), shutter, signs [V, strings on the files decompressed with yaz0.py].
- **BaseTable**: the only coin model of the menu remains the **Ticket** (DLC token, §1.2).
- Kart/driver models: the search by names in the main finds no "coin" parts outside objects/race; the kart parts loaded by
  name at runtime cannot be enumerated statically [not verified].

### 7.4 Updated hypotheses
Constraint from the data: the object is visible in views 5, 6, 7 and **not** in 0..4, for both pages; so either it has mask
bits 5..7 without 0..4, or it has wider bits but a per-view state that discards it in 0..4.
| # | hypothesis | prob. | for | against |
|---|---|---|---|---|
| H-C | **menu model born with ViewCount ≠ 4** (containers of R or others, ViewCount = views of R = 8 in the menu): `ModelCreateHook` clears bits 4..7 **only if `before == 4`** (main.cpp, condition `before == 4 && model[0xe0] >= 8`), so its mask stays the default one in 4..7; the game hides it only in the views it knows (0..3, + 4 if it handles 5 scene viewports) | 40 % | explains P6-P8 on both pages and the independence from the character; the mod never touched these models | the cleared bit 4 still has to be explained (5-viewport handling) |
| H-T | **Ticket** of pedestal 1..3 (visible in 4+j) with the Ticket shape outside the loop of 0x68fa38 (`n = min(+0x20, +0x9c)`, 0x68fa44): its mask is never updated either by the game or by the mod | 15 % | it is found exactly "above the pedestal" | the textures are DLC tokens (not a plain coin); pedestal 0 (P5) should have it equally |
| H-K | hidden part of the kart/driver/glass models of units 5..7 (node not visited by `UnitViewBit`, which only goes through the list of the active sel; nodes of the inactive sel keep the bits of the previous session) | 15 % | units 5..7 = cells 6..8 | unit 4 would be equal; "coin" shape not expected |
| H-? | other (UI3D model created by a path not seen) | 30 % | — | — |

### 7.5 Proposed decisive measurement (log + an already existing inline/trampoline, no GDB)
Two pieces, both in the menu and outside the per-frame paths of the renderer.

**A. Creation registry** – inside the existing `ModelCreateHook` (trampoline at 0x69bb0c, first word `a9ba6ffc`,
`(model, arg, heap)`): after `Orig`, in the menu (`MK8DX_P7_MENU3D8 && rlm::sceneType != 3`) note the model, `before`
(= original arg+8), ViewCount, and 6 return addresses from the x29 chain (creation is not a hot path).
```cpp
namespace coinreg {
    struct Rec { uint8_t* m; int8_t before; uint8_t vc; uint32_t lr[6]; };
    static Rec tab[2048]; static int n;
    static void Note(uint8_t* m, int before) {
        if (!m || n >= 2048) return;
        Rec& r = tab[n++]; r.m = m; r.before = (int8_t)before; r.vc = m[0xe0];
        uintptr_t base = mk8dx::Base();
        r.lr[0] = (uint32_t)((uintptr_t)__builtin_return_address(0) - base);
        uintptr_t* fp = (uintptr_t*)__builtin_frame_address(0);
        for (int i = 1; i < 6; i++) {                       /* x29 chain: [fp] = previous fp, [fp+8] = lr */
            if (!fp || ((uintptr_t)fp & 0xf)) break;
            fp = (uintptr_t*)fp[0]; if (!fp || ((uintptr_t)fp & 0xf)) break;
            r.lr[i] = (uint32_t)(fp[1] - base);
        }
    }
}
// in ModelCreateHook::Callback, after `uint64_t r = Orig(...)`:
//   if (MK8DX_P7_MENU3D8 && rlm::sceneType != 3) coinreg::Note(model, before);
```
**B. Mask scan** – in `m3d8::MenuFrame` (already per frame), when `on`, at frame 60 and then every 600: for each
record compute OR and AND of the shape masks like 0x68fa38/0x68fb20 (shape i = `*(uint8_t**)(*(uint8_t**)(m+0x28) + i*0x38)`,
`u16` mask at shape+0xc, `n = min(u32 m+0x20, u16 m+0x9c)`, skip if n = 0 or n > 512 or m+0x28 null) and exclude the
known models (pedestals `*(v+0x570+i*0x138)`, i = 0..3; models of the nodes `*(w+0x40)` of the lists `u+0x248+sel*0x78`, sel = 0,1, for the 8
units). Log the remaining ones with `(or & 0xe0) != 0`:
```
[mk8dx-8p] coinreg #idx m=%p before=%d vc=%u n=%u or=%04x and=%04x q99=%02x R=%d lr=%x<%x<%x<%x<%x<%x
```
(`q99` = m+0x99, bit 2 = pushed into the frame's list by 0x691dd0; `R` = `*(uint8_t**)(m+0xf0) == proto::R`).
- **One-shot confirmation test** (`MK8DX_P7_COINTEST2=1`): on the logged candidates apply once
  `0x68fb7c(m, or & ~0xe0)` (restorable, the previous value is logged) and ask the user whether the coin disappears.
- **Reading**: the lr chain identifies the creator (e.g. 0x429a34 = generic UI3D loader 0x4298f8 → `bl 0x8806c4` at 0x429a30,
  used by BaseTable/Earth/...; 0x11d6a0-like = kart body; 0x6aa8xx = containers of R). `before` ≠ 4 confirms H-C; a pedestal
  model with or ⊇ 0xe0 and the Ticket shape outside the loop confirms H-T (for this reason add to the log, for the 4 pedestals,
  `u16 m+0x9c`, `u32 m+0x20` and the masks of **all** the `m+0x20` shapes, not only of the first n).
- **Ticket (in parallel, for i = 0..3)**: `e = v+0x568+i*0x138`; log `e[0x130]`, `int16 e+0xc8 / e+0xca` and the visibility like
  0x42d544..0x42d560: `o = *(void**)(*(uint8_t***)(mdl+0x38))[lo]`; `vt+0x90(o, hi)`.

### 7.6 Fix (after the measurement)
- If **H-C**: extend the mod's rule at the point where it already operates – in `ModelCreateHook` apply the clearing of bits 4..7
  to all the menu models with ViewCount ≥ 8 (today only `before == 4`), if the logged creator is a model that the game hides
  per view (not R-internal). 0 new hooks, 1 condition changed. To be verified that the internal models of R do not depend on it.
- If **H-T**: extend the pedestal's per-shape loop (last shape excluded by `min(+0x20,+0x9c)`) applying bits 4..7
  to all the `+0x20` shapes in variant A (in `MenuFrame`, where the guards are already called). 0 new hooks.
- If **H-K**: `UnitViewBit` also on the list of the inactive sel (turn off 4..7). 0 new hooks.
- F1/F1′ (§3) **must not be installed**.

---

## 8. Measurement 2 – per-view draw decision

### 8.1 Data of Measurement 1 [D]
685 models created by 0x69bb0c outside the race; at f=60 and f=600 with the 8-player previews none has bits 0xe0 in the OR of the masks
`[*(m+0x28)+i*0x38]+0xc`; the coins stay in P6-P8. So the object drawn in 5..7 is not a sub-object of those models
as read by 0x68fa38 (or it is not born from 0x69bb0c). The drawing must be looked at.

### 8.2 Where it is decided whether an object goes into a view [V]
*(game disassembly excerpt removed)*
- **View index** [V]: the entries are created per frame by 0x721524 only for the active views (called from 0x6abcac):
  `entry+0 = V+8`, `entry+2 = 1 << V+8` (0x721580/0x72158c); `V+8 = i` is written only once at view creation
  (0x6bca74). For the mod's extra layers V is chosen from `layer+0x1088` = 4..7 with clamp on view 0 only if outside R+0xf0
  (= 8). So in the extra views the index used **is 4..7**, not another: an object appears in view k if and only if
  `obj+0xc & R+0x5d14` has bit k. A coin in 5..7 and not in 4 therefore has, at draw time, bits 5..7 (or some of them) and not
  bit 4 in the mask **of the object passed to 0x6e2430**.
- **Node list**: the nodes that reach the job are those of the DLM built from the objects pushed per frame (0x691dd0 puts the
  model in `R+0x55c8` = DLM+0x110, counter DLM+0x108) [strong I on the list→nodes link]. The objects with the mask
  are those the nodes point to; Measurement 1 read another structure (the elements of `m+0x28` of the registered models),
  so a different (or unregistered) object could have escaped.

### 8.3 Measurement hook (a single frame, trampoline at 0x6e2430)
Site: **0x6e2430**, first word `fc190fe8` (`str d8,[sp,#-0x70]!`, not PC-relative). Function called for every object and
per frame by the 3 workers: the callback must cost one comparison when not armed.
```cpp
namespace drawreg {
    static volatile int armed;                       /* 0 off, 1 = record this frame, 2 = to be dumped */
    struct Hit { uint8_t* o; uint16_t vs, mask; };
    static Hit hits[1024]; static int nh;
}
HOOK_DEFINE_TRAMPOLINE(DrawObjHook) {                /* 0x6e2430 fc190fe8: (obj, passes, entries, n entries, R, node+0x20, ctx, core) */
    static void Callback(uint8_t* o, uint32_t pass, uint8_t* ent, uint32_t cnt, uint8_t* R, void* l, void* c, uint32_t core) {
        if (drawreg::armed == 1 && R == proto::R && o) {
            uint16_t m = *(uint16_t*)(o + 0xc) & (uint16_t)*(uint32_t*)(R + 0x5d14), vs = 0;
            for (uint32_t i = 0; i < (cnt & 0xffff) && i < 16; i++) {
                uint8_t* e = ent + i * 0x3b8;
                if (m & *(uint16_t*)(e + 2)) vs |= (uint16_t)(1u << (*(uint16_t*)e & 15));
            }
            if (vs & 0xf0) { int k = __atomic_fetch_add(&drawreg::nh, 1, __ATOMIC_RELAXED);
                             if (k < 1024) drawreg::hits[k] = { o, vs, *(uint16_t*)(o + 0xc) }; }
        }
        Orig(o, pass, ent, cnt, R, l, c, core);
    }
};
/* installation in the MK8DX_P7_MENU3D8 block (only with MK8DX_P7_COINTEST): DrawObjHook::InstallAtOffset(0x6e2430); */
```
Arming and dumping in `m3d8::MenuFrame` (after `if (!on) return;`):
```cpp
static unsigned long onF; onF++;
if (onF == 300) { drawreg::nh = 0; drawreg::armed = 1; }
else if (onF == 302 && drawreg::armed == 1) {               /* two frames: the job of the armed frame is finished */
    drawreg::armed = 2;
    /* known objects: sub-objects of the pedestals and of the node models of the KartUnits, as read by 0x68fa38 */
    auto known = [&](uint8_t* o) -> int {
        auto in = [&](uint8_t* m) { if (!m) return false; uint32_t n = *(uint32_t*)(m + 0x20); uint16_t n2 = *(uint16_t*)(m + 0x9c);
            if (n2 < n) n = n2; uint8_t* a = *(uint8_t**)(m + 0x28); if (!a || n > 512) return false;
            for (uint32_t i = 0; i < n; i++) if (*(uint8_t**)(a + i * 0x38) == o) return true; return m == o; };
        if (uint8_t* v = Viewer()) for (int i = 0; i < 4; i++) if (in(*(uint8_t**)(v + 0x570 + i * 0x138))) return 1;
        for (int k = 0; k < 8; k++) if (uint8_t* u = Unit(d, k)) for (int s = 0; s < 2; s++) {
            uint8_t* lst = u + 0x248 + s * 0x78; int g = 0;
            for (uint8_t* nd = *(uint8_t**)(lst + 8); nd && nd != lst && g < 64; nd = *(uint8_t**)(nd + 8), g++)
                if (uint8_t* w = *(uint8_t**)(nd + 0x10)) if (in(*(uint8_t**)(w + 0x40))) return 2 + k; }
        return 0; };
    int n = drawreg::nh < 1024 ? drawreg::nh : 1024;
    for (int i = 0; i < n; i++) { drawreg::Hit& h = drawreg::hits[i]; bool dup = false;
        for (int j = 0; j < i; j++) if (drawreg::hits[j].o == h.o) { dup = true; break; } if (dup) continue;
        int kn = known(h.o); uint64_t* q = (uint64_t*)h.o; uintptr_t b = mk8dx::Base();
        auto rel = [&](uint64_t x) -> uint64_t { return (x >= b && x < b + 0x2000000) ? x - b : x; };
        Logging.Log("[mk8dx-8p] drawreg %s%d o=%p views=%04x mask=%04x vt=%lx +8=%02x +12=%04x +1e=%02x q10=%lx q18=%lx q20=%lx q28=%lx q30=%lx",
            kn == 0 ? "?" : kn == 1 ? "piedistallo" : "unit", kn >= 2 ? kn - 2 : 0, h.o, h.vs, h.mask, rel(q[0]), h.o[8],
            *(uint16_t*)(h.o + 0x12), h.o[0x1e], rel(q[2]), rel(q[3]), rel(q[4]), rel(q[5]), rel(q[6]));
    }
    Logging.Log("[mk8dx-8p] drawreg: %d objects with views 4..7 (frame %lu)", n, frames);
}
```
Confirmation test (optional, same dump): for the `?` objects with `views & 0xe0` and without `0x10`, once
`*(uint16_t*)(o + 0xc) &= ~0xe0` (logging the previous value) and ask the user whether the coin disappears.

### 8.4 How to read the result
- Expected for the known ones: `unit k` with views = `1<<k` (k = 4..7, also 0..3 without filter), `piedistallo` with `1<<(4+j)`.
- The coin: one or more rows with views ⊇ 0x20/0x40/0x80 and without 0x10.
  - `?` → object outside the known models: `vt` (relative to the main) gives the class, `q10..q30` parent pointers to follow
    statically (e.g. vt of the gsys sub-objects, ModelObj in +0xc8 of the parent model); then look for who creates it.
  - `piedistallo` with views 0x20..0x80 and bits 1..3 absent → BaseTable sub-object (Ticket) with its own mask (H-T).
  - `unit k` with views that are not `1<<k` → node of the other list or wrong mask (H-K).
  - if the `mask` masks have bits 5..7 but there is no `?` row: the sub-objects read by 0x68fa38 are not the objects of the draw
    nodes; Measurement 1 should be redone with the `o` of this measurement.
- Cost: outside the armed frame one load and one comparison per object; in the armed frame ≤ 16 iterations and one atomic.

### 8.5 Risks
- Signature: the registers x0..x7 are those of 0x72144c [V]; `w7` is passed as `uint32_t`. The trampoline preserves everything.
- Objects of other renderers (`R != proto::R`) are ignored; if the coin were in another renderer it would not appear:
  in that case remove the filter on R and also log `R`.
- [I] the resource name is not available at draw time: it is derived from `vt`/parent in a second static analysis.

## 9. Result in Eden and fix (4 Nov 2026)
- Measurement 1 (creation registry + shape masks): 685 models, none with bits 5..7 in the shape masks -> negative.
- Measurement 2 (DrawObjHook 0x6e2430, one frame): candidates = only KartUnit nodes (own view) and pedestals; 4 objects + R with
  draw mask (+0xc) **0xffff** (all views).
- Per-cell bisection (COINTEST=7: 0xffff objects turned off by group +0x1e) -> the coin disappears in the cell of group +0x1e = 0x0c.
- Identification: that object is a **model** (vtable 0x12b53f0 = model class, ctor 0x69b8e0, init 0x69bb0c), registered as #4,
  created **at startup** (before = 4, ViewCount raised to 8 by ModelCreateHook), chain 0x68eb98 < 0x68e9d0 < 0x880794 < 0x7f8aac
  (loader `%s/%s.bfres`) < 0x7f866c < 0x2744b8. Mask +0xc = 0xffff never narrowed: in the 8-player menu it is drawn also in the extra
  views; in views 0..4 it stays out of frame. The clearing of ModelCreateHook acted on the shapes, not on the model's mask.
- **Fix** (`DrawObjHook`, always installed with MK8DX_P7_MENU3D8): in the menu with 8-player previews (`drawreg::menu8`), for the objects
  of the Main renderer with mask 0xffff the mask is reduced to 0xff0f only during drawing (extra views 4..7 excluded), then
  restored. Not active in the race (scene type 3). Verified by the user: no coin in any cell, KartUnit and pedestals
  present in all 8 cells. The measurements remain with `MK8DX_P7_COINTEST` (registry, coindiag, drawreg).
