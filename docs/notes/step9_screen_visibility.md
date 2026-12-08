# Step 9 – Blooper without ink and invisible kart for P5-P8 (static analysis, 4 Dec 2026)

Bugs reported on console (races with 5 and 6 players, only P5/P6): A. the Blooper does not stain the cell of P5/P6; B. the kart of P5/P6
sometimes disappears. Static analysis only on main 4.0.1 (offset = decompressed main; IPS = offset + 0x100). No code change.
Legend: [V] verified at the cited address, [H] hypothesis.

## 0. Short answer
- **ScreenFxFlagHook (0x1088c8) is NOT the cause of bug A** [V]. 0x1088c8 has a single caller (0xcec5c, camera controller
  vt+0x38) and writes a flag (+0x12) in a per-view table of a sub-object of sys+0x268 (`+0x70`) created ONLY with settings+8 = 4
  or 7 (0x1082ec/0x1082f4) and with 4 entries of 20 B (0x108304 `orr w1,wzr,#4` -> 0x105b20, count at +0xd8, array at +0xe0). For P5..P8
  there is no camera controller, so the function is never called with their views. The hook remains correct for the empty cell
  of the spectator.
- **Cause of bug A [V]**: the on-screen effects of kart k (ScreenInk, ScreenInk_2D_Lv1..3, ScreenBlur, ScreenRocketStart,
  ScreenWindLine, ScreenWater*, ScreenDigitalPin, ScreenSnow) are particles of ptcl group **0x1f + k**. The game makes them visible
  only in the view whose kart is k, looking up the view in Scene+0xb0[0..3] (4 slots):
  1. **0x1093e4** (per frame, right after 0x108a2c) marks `flag[v][k]` for v = 0..3 (`cmp x22,#4` at 0x109520) and then (0x109538..)
     adds group 0x1f+k to 3D view v (0x3ce528 -> 0x6af940 R) and to the **2D Sub v** layer (0x3ce580 -> 0x3c8b34);
  2. **0x14fc28** (placement in front of the camera, called 9 times from 0x14fad8, including ScreenInk) looks for the local slot of the kart
     among 0..3 (`cmp x22,#3` at 0x14fcd0) and if it does not find it exits without updating the emitter matrix; then it uses the layer
     `layerSystem[slot + 2]` (0x14fcf8).
  For P5..P8 the slot does not exist (the mod's Scene is a 4P): the ink is created (0x284dc -> 0x109828 -> 0x14f7c8, no
  view check) but is never positioned nor drawn in any view.
- **Mechanism shared with the kart effects (drift, slipstream, fire)** [V, to be passed to the other agent]: 0x108a2c handles for the
  views 0..3 only (`cmp x27,#4` at 0x108c5c) also the ptcl group **10 + k** (effects of kart k: 0x125b1c, 0x126b90, 0x129424,
  0x12ddc4, 0x13325c write `group = kart + 0xa` in emitterSet+0xfa) and the "stopped" bit 0x40 (emitterSet+0xd0) on the emitters of the
  kart that is not near/visible in any of the views 0..3 (0x1091b8..0x1091c4, 0x125ffc/0x126058). The 3D views 4..7 keep only
  group 0 set by the reset 0x10563c. Therefore: in cells 5-8 no ptcl effect of the karts is seen; and the effects of P5..P8
  stop when P5..P8 are not near P1..P4.
- **Bug B (invisible kart)**: no certain cause. The most suspicious site is the per-view visibility of the kart **0x16d500**, unrolled
  for the views 0..3 and driven by **Vehicle+0xac** (own view), which the game assigns with a loop unrolled over Scene+0xb0[0..3]
  (0x16fdb8..0x16ff30): for P5..P8 it stays **-1** [V]. See §4.

## 1. Structures involved
| object | field | meaning | evidence |
|---|---|---|---|
| sys+0x268 (getter 0x398898) | +0x148 u8[4][12] | kart k "near" in view v (12 B per view) | 0x108f80, 0x109244 [V] |
| | +0x178 u8[4][12] | kart k is the kart of view v (on-screen effects) | 0x109408..0x109514 [V] |
| | +0x88/+0x90 (16 B per kart) | list of the emitters of kart k (filled by 0x10850c with 0x1426b0) | 0x108528, 0x1085c4 [V] |
| | +0x1a8 | number of karts (settings+0x180) | 0x108a64 [V] |
| | +0x1b0 | number of active viewports (Scene vp+8 == 1) | 0x108388 [V] |
| | +0x70 | per-view object with 4 entries (only settings+8 = 4/7; course effects [H]) | 0x108304 [V] |
| R ("Main" renderer) view v | +0x398 -> +0x564 int[], +0x5e4 count | list of the ptcl groups drawn in 3D view v (append without limit) | 0x6ef3b0 [V] |
| 2D layer (0x1678 B) | +0x1080..+0x109c int[8] | ptcl groups of the layer (-1 = free) | 0x3c8b34 adds, 0x3c8b1c clears [V] |
| RLM | +0x9c4 + slot*0x20 | index of the slot's 2D Sub in the list +0xb8/+0xc0 | 0x3caea0 [V] |
| on-screen effects object (0x420 B, ctor 0x14e388) | +0x3a4 | kart index | 0x14e4c4 [V] |
| | +0x10 + id*0x48 | emitters: 0 Blur, 1 RocketStart, 2 WindLine, 3 Ink, 4 Ink_2D, 5 Water2a, 6 Water2b, 7 DigitalPin, 8 Water4, 9 Snow | 0x14e568.., name table 0x150020 [V] |
| | +0x2e0.. +0x370 | resources "ScreenInk", "ScreenInk_2D_Lv1..3", DigitalPin/Gre, Snow | 0x14e6a0.. [V] |
| | emitterSet(+0x8)+0x120 -> +0xfa | ptcl group = 0x1f + kart | 0x14e54c..0x14e558 [V] |
| KartUnit | +0x48 | mask "kart visible in view v" (bit 0..3) | 0x16d570.., reader 0x1427b4 [V] |
| Vehicle | +0xa8 kart, **+0xac own view (-1 = none)** | assigned by 0x16fdb8..0x16ff30 | [V] |

APIs used by the game (all [V]): 0x3ce528(rlm, group, view) = 0x6af940(R, group, view) without clamp (view < R+0xf0, otherwise
entry 0); 0x3ce558(rlm, view) = empties the list of the 3D view; 0x3ce580(rlm, group, slot) = 0x3c8b34(2D Sub of the slot, group) with
**clamp slot >= 4 -> 0**; 0x3ce668(rlm, slot) = 0x3c8b1c (empties the groups of the 2D Sub, same clamp).

## 2. Bug A in detail
### 2.1 Drawing per view (0x108a2c + 0x1093e4)
- 0x108fb4..0x109170 (end of 0x108a2c), for v = 0..3 unrolled: empties 3D view v (0x3ce558), adds groups 0 and 5, empties 2D Sub v
  (0x3ce668) and adds group 0x1e to it; then groups 0x16+v (3D view) and 0x34+v (2D Sub) [V]. Then for kart k: group 10+k
  in the views where k is near (§0).
- 0x1093e4: clears +0x178..+0x1a7; for slot v < 4: vp = Scene+0xb0[v], vp active, kart = vp.kart, top of the director stack for
  vp of type 1 (0xc7a48, dir+0x1f8 + clamp4(vp)*0xd0, +0x80 count, +0x78 node, type +0xc == 1), and `!0x142378(kart)` (bit 2 of
  [kart+0x48]+0x171) -> `flag[v][k] = 1`. Then (0x109538..0x10960c) for each kart and each v with flag: 0x3ce528(rlm, 0x1f+k, v) and
  0x3ce580(rlm, 0x1f+k, v) [V].
- The 3D views 4..7 (3D Sub4..7 layers of the mod, linked to R with 0x68d4f4 in RlmAttachHook) and the 2D Sub4..7 layers of the mod
  never receive either the clearing or the groups [V: no reference in the mod to 0x3ce528/0x6af940/0x3c8b34].

### 2.2 Placement (0x14e7d4 per frame, 0x14fad8 at drawing)
Five "find the local slot of my kart" loops (slot 0..3 on Scene+0xb0, comparison with +0x3a4), all equal [V]:
| site (`cmn` after the loop) | word | slot register | use of the slot |
|---|---|---|---|
| 0x14ecc4 | 0x310006bf | w21 | 0x108968(sys+0x268, slot) on paths 0x25/0x78, then ScreenWindLine (+0xa0) [V] |
| 0x14f000 | 0x3100079f | w28 | only trigger of +0x250 (ScreenWater4) [V] |
| 0x14f094 | 0x310006df | w22 | `layerSystem[slot+2]` at 0x14f0b0 (camera of the view, path with +0x234 == 0xd) [V] |
| 0x14f534 | 0x310006ff | w23 | creates ScreenSnow (+0x298) on path 0x65 [V] |
| 0x14fcdc | 0x310006ff | w23 | **0x14fc28**: `layerSystem[slot+2]` at 0x14fcf8, matrix in front of the camera -> emitterSet+0xc0..+0xe0, +0x180 |= 8 [V] |

`layerSystem[slot+2]` = 3D Sub slot (slot 2..5). For the 3D Sub4..7 of the mod the layerSystem slots are 14..17 (proto::FirstSlot),
so the local slot 4+j must become index 14+j, not 6+j (which is 2D Sub0).

## 3. Proposed fixes for A (original flow with N = 8)
| # | site | original word | type | what it does | risk |
|---|---|---|---|---|---|
| A1 | 0x14ecc4, 0x14f000, 0x14f094, 0x14f534, 0x14fcdc | see table §2.2 | inline (before the `cmn`) | if the slot register == -1, `view8::split` and `[x19+0x3a4] == kartOf[4+j]` (j < nLocal-4) -> slot = 4+j. The hooks sit before a `cmn`, no flag in play | low; x19 = effects object in all 5 sites [V] |
| A2 | 0x14f0b4, 0x14fcfc | 0x8b29cd0b (`add x11,x8,w9,sxtw #3`) | inline | w9 = slot+2: if w9 >= 6 (slot >= 4) -> w9 = 14 + (slot-4) (3D Sub4..7). The following `cmp w10,w9` remains valid (capacity 32) | low |
| A3 | 0x108968 from site 0x14ecfc | – | none (or inline 0x14ecfc) | with slot >= 4 the 4-entry table of sys+0x268+0x70 falls back on entry 0 (P1): only paths 0x25/0x78 and only if the object exists | to be decided; [H] minimal effect |
| A4 | 0x1093e4 | 0xd101c3ff (`sub sp,sp,#0x70`) | trampoline, after Orig | for j < Used(): (a) as 0x108fd4..0x1090ec for view 4+j: 0x3ce558(rlm, 4+j); 0x3ce528(rlm, 0, 4+j); 0x3ce528(rlm, 5, 4+j); 0x3c8b1c(layer2d[j]); 0x3c8b34(layer2d[j], 0x1e); (b) as 0x109434..0x109514 + 0x109538..: k = kartOf[4+j]; if the extra viewport is active, k >= 0 and `!0x142378(obj kart k)` -> 0x3ce528(rlm, 0x1f+k, 4+j) and 0x3c8b34(layer2d[j], 0x1f+k). rlm = [0x3c46d4()+0x420] | medium: the R view index of the 3D Sub4..7 must be 4+j (log "proto: collega ... -> indice"); the director condition (kart-type camera) does not exist for the extra cells: proposed equivalent = cell showing KartCam (not intro/RelCam) [H] |
- Groups per view 0x16+v / 0x34+v: for v = 4..7 the game has no ids (0x16..0x19 and 0x34..0x37 are 4). Used by the Lakitu (0x10f16c
  `add w9,w20,#0x16`) and by 0x1307a8 [V]; for cells 5-8 free ids would be needed (0x1a..0x1d are free between 0x16..0x19 and 0x1e) [H]:
  outside the scope of the ink, to be decided together with the kart effects.
- The clearing (A4 a) is mandatory: 0x6ef3b0 appends to the view list without a capacity check [V].
- Verification: Blooper with P5 hit in 5P and 6P -> 3D ink and 2D stains in cell 5; no stain in the other cells; 1P-4P
  unchanged (the hooks do nothing without split).

## 4. Bug B: invisible kart of P5/P6
### 4.1 Per-view visibility of the kart [V]
- 0x16d500(KartUnit, a, b, c) is called from 0x16cd14 (calc of the KartUnit) at 0x16ce00 / 0x16ce4c and from 0x16cfc0. w23 = Vehicle+0xac.
  For v = 0..3 unrolled: 0x173020(Vehicle, vis, v) (bit v in the u16 masks of the models: 0x121b0c, 0x141330, 0x116d68),
  0xe0c14(driver, vis, ..., v) and KartUnit+0x48 bit v. Three branches:
  - a = 1: visible in all the views 0..3 (single call when Vehicle+0x1cc & 0x400001 == 0, flag KartUnit+0x46);
  - a = 0, c = 1: hidden in all the views 0..3;
  - a = 0, c = 0: **visible only in the own view (v == Vehicle+0xac)**.
  With Vehicle+0x1cc bit 0 the choice uses +0x1f0 (< 1.0 -> visible everywhere) and +0xe9: Boo-like behaviour (disappears for the others after
  the fade) [H]; bit 0x400000 always leads to a = 0 [V], meaning [H].
- The views 4..7 are never touched: they stay in the creation state (ModelCreateHook: models with 8 views, visible everywhere in
  race) [V]. Vehicle+0xac of P5..P8 = -1 [V], so in the "own view only" branch the kart of P5 is hidden in 0..3 (correct) and stays
  visible in all the cells 5-8 (also for P6..P8: error, but not invisibility).
- Conclusion: this mechanism alone explains "P5 visible when it should not be" in cells 5-8 and "P5..P8 not hidden/semi-transparent
  in their own cell", not a kart that disappears. [H]

### 4.2 Other suspects checked
| suspect | outcome |
|---|---|
| 0xcdd18 camera sphere (0x19d3e8 -> 0x19c180 -> 0x690ccc/0x690d2c) | only callers: camera controller (0xcdd5c, 0xcdefc, 0xcdf94, 0xce3f4) [V]; P5..P8 have no controller; controller 4 is already remapped. Excluded, except with 5/7 locals (spectator view). |
| whole masks 0x68fb7c(model, mask) | in the kart only the battle coin models (+0x430 "BattleCoin", +0x438 item coin) with mask from Vehicle+0xac (0x11ea08, 0x121b18) [V]; they do not touch the kart. |
| ptcl group 10+k / bit 0x40 | they are particle effects, not the kart model [V]. |
| Vehicle+0xac = -1 | 908 reads of `+0xac` in the main (not all of Vehicle); the reads of the kart have not been surveyed [H]. |

### 4.3 Proposal for B (before any patch)
1. Test on console or in Eden with 5P: note **in which cells** P5 disappears and with which item (Blooper thrown by P5, hit,
   Bullet Bill, Boo).
2. Diagnostic log (build MK8DX_LOG=1) in the calc 0x16cd14 for the karts of P5..P8: Vehicle+0x1cc, +0xac, +0x1f0, +0xe9, KartUnit+0x48,
   arguments of 0x16d500. If the invisibility coincides with a = 0 / c = 1 the cause is here.
3. Candidate "N = 8" fix [H]: (a) extend the assignment of Vehicle+0xac (loop 0x16fdb8..0x16ff30, first word 0x941cf42a
   `bl 0x8ace60` at 0x16fdb8; end at 0x16ff34) with an inline at 0x16ff34 (`ldr s0,[x19,#0xf4]`) that, with `Vehicle+0xd0` and +0xac == -1,
   writes 4+j if `Vehicle+0xa8 == kartOf[4+j]`; (b) trampoline on 0x16d500 (first word 0xa9bc5ff8) that after Orig repeats the three
   branches for v = 4..Used()+3 with 0x173020/0xe0c14 and KartUnit+0x48 bits 4..7. High risk for (a): the readers of Vehicle+0xac that
   index 4-entry arrays must be surveyed first (clamp to 0 = P1, or reads outside the array).

## 5. Summary of the sites
| site | word | function | state |
|---|---|---|---|
| 0x1088c8 | 0xf9403808 | per-view flag (sys+0x268)+0x70, 4 entries, only from 0xcec5c | ScreenFxFlagHook correct, not tied to the ink [V] |
| 0x108c5c | 0xf100137f `cmp x27,#4` | 0x108a2c: near karts per view, groups 10+k, bit 0x40 | to be extended for the kart effects (other agent) |
| 0x109520 | 0xf10012df `cmp x22,#4` | 0x1093e4: own kart per view, groups 0x1f+k | A4 |
| 0x14ecc4 / 0x14f000 / 0x14f094 / 0x14f534 / 0x14fcdc | §2.2 | search of the own slot 0..3 | A1 |
| 0x14f0b4 / 0x14fcfc | 0x8b29cd0b | `layerSystem[slot+2]` | A2 |
| 0x16fdb8..0x16ff30 | 0x941cf42a (start) | Vehicle+0xac on Scene+0xb0[0..3] | B, after the test |
| 0x16d500 | 0xa9bc5ff8 | visibility of the kart for the views 0..3 | B, after the test |
