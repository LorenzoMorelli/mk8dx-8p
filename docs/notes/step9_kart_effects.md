# Step 9 – Kart effects of P5-P8 (drift, slipstream, Bullet Bill fire)

Static analysis of the 4.0.1 main (offset = decompressed main; IPS = offset + 0x100). No code changes.
Bug (console, 5- and 6-player races): the karts of P5/P6 lack drift sparks/mini-turbo, slipstream lines and the Bullet Bill fire;
P1-P4 normal. Original words read from `main.bin`.

## 0. Short answer
The kart effects go through three limits at 4, all in the effects system (ELink + nn::vfx), none in the kart:

| # | limit | where | consequence with 5-8 locals |
|---|---|---|---|
| L1 | view index of the effect owner (`user+0x224`) assigned only for local slots 0..3 | 0x126308, 4 unrolled blocks on Scene+0xb0..+0xbc | the karts of P5-P8 stay at -1 = "CPU kart" |
| L2 | view mask of the "own view only"/"except own view" emitters from 5-entry tables (-1..3), 4-bit masks | 0x104a40 (`cmp w9,#4` 0x104adc, `cmp w8,#4` 0x104af4) | P5-P8: the "own view only" emitters have mask 0 (never drawn); for P1-P4 the "for the other views" emitters lack bits 4..7 |
| L3 | effect groups enabled per view of the "Main" renderer only for views 0..3 (kart groups 0xa+k, per view 0x16+i, 2D 0x34+i / 0x1e / 0x1f+k) and per-view visibility `[4][12]` | 0x108a2c (loop `cmp x27,#4` 0x108c5c + unrolled sequences 0x108fd4-0x10916c and 0x109244-0x1092c0), 0x1093e4 (`cmp x22,#4` 0x109520, unrolled 0x109550-0x1095fc) | in views 4..7 of the renderer only group 0 is on (0x10563c at scene change): no kart effect (of any kart) in cells 5-8; moreover the effects of a kart not seen by any view 0..3 are marked hidden (bit 0x40) |

Most likely cause of the 3 bugs [strong HYPOTHESIS, mechanism VERIFIED]: L3 (no kart group in cells 5-8) plus L1/L2 (the "own view only"
emitters of P5/P6's kart have mask 0 everywhere, and its effects are hidden when no P1-P4 camera sees it).
Verifiable prediction: in cells 5-8 the sparks of the OTHER karts (P1, CPU) and the kart-group smoke/dust are also missing; in
cells 1-4 P5's kart shows only the "for the other views" variants and only when it is close to/framed by one of cameras 1-4.

The groups for views 4..7 **do not exist as objects to create**: a group is just an id 0..63 (`cmp w1,#0x3f` at 0x6ef3c4) assigned to the
emitter and enabled in a per-view list of the renderer. The ids 0x1a..0x1d (3D, = 0x16+4..7) and 0x38..0x3b (2D, = 0x34+4..7)
appear to be free [strong HYPOTHESIS: no writer of `+0xfa` with these values among the 34 `strb …,#0xfa` sites].

## 1. Kart effects chain [VERIFIED except where indicated]

### 1.1 Objects
| object | ctor / site | fields used |
|---|---|---|
| ELink "user" (0x278 B) | ctor 0x8ca144 | `+0x120` ptr to the handle; **`+0x224` view index of the owner, -1 in the ctor (0x8ca230 `str w8,[x19,#0x224]`, w8 = -1)** |
| handle (class 0x77ff54, vtable `[0x130e430]`) | 0x77ff54 | `+0xd0` bit 0x40 = hidden; `+0xf8` u16 view mask (default 0xffff, 0x77ff88); `+0xfa` u8 **group** (default 0, getter 0x780d6c) |
| per-kart parts: `+0x8` kart (kart `+0xa8` = index 0..11, `+0xd0` = human kart), `+0x18` user | KartKiller 0x1264b4 (strings "KartKiller", "KillerSmoke", "KillerVernier"), KartWing/WindLine 0x1269ec ("WindLine0%d"), KartFloor 0x126d88, big part 0x128e28 (BackFire, DriftSmoke2, Spin…), Drift 0x1664b0, Battle 0x132994/0x132dfc | created from 0x125bf8.. (aggregate per kart, obtained with 0x1426a0(unit)) |
| race effects director (sys+0x268) | ctor 0x108234 | `+0x88+k*0x10` user list of kart k; `+0x148` byte `[4][12]` kart visibility per view; `+0x178` `[4][12]` "own view" effects; `+0x1a8` number of karts; `+0x1bc` quality mode (0x108388: = split mode 0/1/2, 3 with 2P flag) |
| "Main" renderer R = `[0x3c46d4()+0x298]` | 0x6a8f10 | `+0xf0` views (8 with the mod), `+0xf8` views 0x3e0 B; view `+0x398` = effects drawer (ctor 0x6eedfc called from 0x6bc9d8 with the view index → `+0x154`) with **group list `+0x564` (32 x s32), count `+0x5e4`** |
| 2D layer (0x1678 B) | 0x3c8734 | `+0x1080..+0x109c` 8 2D effect groups (-1 = free): 0x3c8b1c clears, 0x3c8b34 adds |

### 1.2 Creation: group and view index
- Each part creates its user (0x8ca144), then calls **0x126308(part, user)**: for local slot i = 0..3 (unrolled:
  Scene+0xb0/+0xb4/+0xb8/+0xbc → viewport, clamp `cmp #5`, active `(+0x40|2)==3`) if `viewport.kart (+0x4c) == kart+0xa8` and
  `user+0x224 < 0` → `user+0x224 = i` (0x126378, 0x1263dc, 0x126440, 0x1264a4). Callers: 0x12657c (Killer), 0x126b70 (WindLine),
  0x1270bc (Floor), 0x1293f4, 0x132994, 0x132dfc, 0x166cdc (Drift).
- Group: kart → `0xa + kart` (0x126b90 WindLine, 0x166d14 Drift, 0x12f8d4, 0x1307d4…; groups 0x0a..0x15); KartKiller uses group 0
  (0x126588 `strb wzr,[x8,#0xfa]`).
- "Own view only" group: 0x13069c (from 0x12cdd4, vtable 0x11ba058) with `+0x1bc != 0` (2P/4P, hence also the mod's race)
  and human kart: `+0xfa = 0x16 + user+0x224` (0x1307a4), emits, then puts back `0xa+kart`. 0x125abc and 0x1331f4 do the same only with
  `+0x1bc == 3`. **With `+0x224 = -1` (P5-P8) the group becomes 0x15 = group of kart 11.** [HYPOTHESIS: 0x13069c is the slipstream effect]
- High-speed "own view" group: 0x12f8ac `+0xfa = 0x1f + kart` (if `+0xce8 > 30`), 0x14e558 `0x1f + …`.

### 1.3 Emitter view mask (L2)
0x104a40 (ELink callback, vtable 0x11b92b8) for each emitter of the set: resource flag `[[em+0x1e0]+0x318]`:
- bit0 ("own view only"): `em+0x3c = tab_A[idx+1]` with tab_A 0xf23820 = {0, 1, 2, 4, 8}; idx+1 > 4 → 0 (0x104b04);
- bit1 ("except the own view"): `em+0x3c = tab_B[idx+1]` with tab_B 0xf23840 = {-1, 14, 13, 11, 7}; idx+1 > 4 → -1;
- single write at 0x104b08 `str w8,[x0,#0x3c]` (`b9003c08`). The tables are read only here (xref).
- The view drawer puts `1 << view+0x154` in the draw context (0x6f1ba8) [VERIFIED]; that nn::vfx compares this bit with
  `em+0x3c` is a [strong HYPOTHESIS] (same semantics as the tables).

### 1.4 Groups enabled per view (L3)
0x108a2c(dir) (per frame from 0x108484, also 0x10815c), then 0x1093e4(dir):
1. Loop `x27 = 0..3` (`cmp x27,#4` 0x108c5c): local slot → viewport (Scene+0xb0), own kart `x24`, camera of the 3D layer
   `ls->[0x48][x27+2]` (`add x8,x27,#2` 0x108b94) +0x68/+0x70, frustum 0x67702c, then for each kart k < `dir+0x1a8`: flag = active
   (0x1426a0(unit)+0x40) && `0x1427b4(unit) & (1<<x27)` && (k == own || (0x109630 frustum, radius 10.0) && distance < 1000.0
   (constant 0xed5a2c)); at most `limit` non-own karts are kept, the closest ones (limit: mode 2 → 1, mode 1 → 1 or 2, mode 0 → 3 or 1).
   Result in `dir+0x148 + x27*0xc + k`.
2. Unrolled sequence 0x108fd4-0x10916c: for R views 0..3 `0x3ce558` (clears the list: 0x6af9f8), groups 0 and 5 (0x3ce528 →
   0x6af940(R, group, view)), 2D: 0x3ce668 (clear) and 0x3ce580(0x1e); then `0x16+i` in 3D and `0x34+i` in 2D for i = 0..3.
3. For kart k (0x109240): `0xa+k` in view i if `dir+0x148+i*0xc+k` (unrolled: +0x148, +0x154, +0x160, +0x16c). If in no view
   (w26 = 0): bit 0x40 (hidden) on all users of the list `dir+0x88+k*0x10` and 0x125ffc/0x126058(aggregate, 1); otherwise bit 0x40
   removed and (…, 0).
4. 0x1093e4: for i = 0..3 (`cmp x22,#4`), if the view director's stack (0xc7a48()+0x1f8, stride 0xd0, `cmp w27,#4` clamp) has on
   top a type 1 node and `0x142378(unit)` is false → `dir+0x178+i*0xc+kart = 1`; then group `0x1f+k` in 3D and 2D of view i.
- 0x3ce528(_, g, v) uses R and the index v directly (clamp to view 0 if `v >= R+0xf0`): **it works for v = 4..7 with R at 8 views**.
  0x3ce580/0x3ce668 go through the 2D layer `rlm->slot[v].+8` with clamp `cmp #4` → 0: for views 4..7 the mod's 2D layers must be used.
- Only writers of the lists: 0x6af940 from 0x3ce528, 0x10563c (at scene change 0x3c6ee0: clears all views and adds group 0 to
  all, view -1) and 0x3c5edc (secondary renderer). **So R views 4..7 have only group 0.** [VERIFIED]

### 1.5 Effect on the three bugs
| bug | part / group | P5/P6 in their own cell (R view 4/5) | P5/P6 seen from cells 1-4 |
|---|---|---|---|
| drift | Drift 0x1664b0, group 0xa+k; part 0x128e28 | group never enabled (L3); "own view" emitters with mask 0 (L2) | only "other views" variants, only if the kart is the closest in the frustum of a camera 1-4; otherwise hidden (bit 0x40) |
| slipstream | WindLine (0x1269ec, group 0xa+k) and/or 0x13069c (group 0x16+idx → 0x15) [HYPOTHESIS on the part] | as above; with idx -1 the group is that of kart 11 | same |
| Bullet fire | KartKiller, group 0 (always on) | L2 remains ("own view" emitters with mask 0) and bit 0x40 of the aggregate (0x125ffc/0x126058 touch the parts +0x8/+0x18/+0x20) | visible only if a camera 1-4 sees the kart |

## 2. Proposed patches (extend the same flow to 8)
Common condition: `view8::split` (5-8 locals), view v = 4..nLocal-1 = local slot 4+j = layer `proto::layer[j]` = R view 4+j (hook
order 0x68d4f4, already logged in step 2) = 2D layer `hud8::layer2d[j]`; kart `view8::kartOf[v]`. With 1-4 players everything is inert.

| id | site | type | original word | change | risk |
|---|---|---|---|---|---|
| E1 | 0x1264a8 `ldp x29,x30,[sp,#0x10]` (convergence of the 4 blocks of 0x126308) | inline | `a9417bfd` | X19 = user, X20 = part: if `*(s32*)(X19+0x224) < 0`, kart = `*(s32*)(*(u8**)(X20+8)+0xa8)`; for v = 4..nLocal-1 if `kartOf[v] == kart` → `+0x224 = v` | low; prerequisite of E2/E3 (idx 4..7 in 0x13069c → groups 0x1a..0x1d) |
| E2 | 0x104b08 `str w8,[x0,#0x3c]` in 0x104a40 | inline | `b9003c08` | with split recompute W8: idx = `*(s32*)(X22+0x224)`, fl = `**(u32**)(*(u8**)(X0+0x1e0)+0x318)`; bit0 → `idx<0 ? 0 : 1u<<idx`; bit1 → `idx<0 ? ~0u : ~(1u<<idx)` (same values as the game for idx -1..3 on bits 0..3, plus bits 4..7) | low (only at set creation) |
| E3a | 0x108fb4 `bl 0x3c46d4` (first instruction after the `x27<4` loop) | inline | `940aedc8` | for v = 4..nLocal-1 compute `vis8[v][k]` with the same algorithm as §1.4 point 1 (game helpers 0x619698, 0x67702c, 0x109630, 0x1426a0, 0x1427b4, radius 10.0, distance `*(float*)(main+0xed5a2c)`, same limit per mode) on mod array `[4][12]`; self = X19 | medium: the frustum buffer initialisation must be replicated (sp+0x78, 0x108c6c-0x108d4c); see note 1 |
| E3b | 0x109170 `ldr w8,[x19,#0x1a8]` (right after the unrolled sequence 0..3) | inline | `b941aa68` | for v: 0x3ce558(X20, v), 0x3ce528(X20, 0, v), 0x3ce528(X20, 5, v), 0x3ce528(X20, 0x16+v, v); 2D: 0x3c8b1c(layer2d), 0x3c8b34(layer2d, 0x1e), 0x3c8b34(layer2d, 0x34+v) | low (groups 0x1a..0x1d / 0x38..0x3b to be confirmed free) |
| E3c | 0x1092ac `ldrb w8,[x25,#0x16c]` (check of view 3 in the per-kart loop) | inline | `3945b328` | k = X22: for v with `vis8[v][k]`: 0x3ce528(X20, 0xa+k, v) and `W26 = 1` → the game itself follows the "visible" branch (removes bit 0x40, 0x125ffc/0x126058(…,0)) | low; W26 is read only afterwards (0x1092e8) |
| E3d | 0x109610 `ldp x29,x30,[sp,#0x60]` (exit of 0x1093e4 after the 0..3 loop) | inline | `a9467bfd` | for v: if the "own view" condition holds → 0x3ce528(X20, 0x1f+kartOf[v], v) and 0x3c8b34(layer2d, 0x1f+kartOf[v]); condition: vp0 director stack (extra cells follow vp0 in the intro, RelCam) with type 1 node on top and `!0x142378(unit)` | medium-low [HYPOTHESIS on the choice of vp0] |
| E4 (opt.) | 0x10f184 `strb w9,[x10,#0xfa]` (Lakitu, H6b-L4) | inline | `3903e949` | with split and W21 in 4..7: `W9 = 0x16+W21`, `W8 = 1<<W21` (W8 is written to +0xf8 by 0x10f190): extra Lakitu effects only in their own cell | low, only after E3b |

Notes:
1. **E3a alternatively** (simpler, less faithful): for view v only the own kart + the closest non-own kart within
   1000.0 of the cell camera's eye (without frustum). To be chosen with the maintainer (rule: ask before a workaround).
2. `0x1427b4(unit)` = view mask of the kart (`[[unit+0x48]+8]+0x48`, if `+0x45`): the game requires it also for the own kart.
   If bits 4..7 are never written for the extra views [HYPOTHESIS: it depends on who computes it, not identified], E3a must consider the own
   kart always visible and for the others use the bit of P1's view or the frustum alone. To be measured first (GDB, see §4).
3. The arrays `dir+0x148`/`+0x178` cannot be enlarged in place (`+0x178` follows `+0x148`, `+0x1a8` immediately after): mod array.
4. Capacity: drawer group list 32 entries (+0x564..+0x5e3, no check in 0x6ef3b0): per view 0, 5, 0x16+v, ≤ 1-3 karts,
   0x1f+k → well below. 2D layer: 8 groups.
5. Sites NOT involved in these bugs: 0x3d230 (`slot+2`, camera of a layer for an object with masks +0x114/+0x388, 0x3c270/0x3dc34):
   for slots 4..7 it would take the 2D layers (slots 6..9) [HYPOTHESIS: on-screen effects, maybe the Blooper (bug 4)]; the ~20 `cmn #-1; cmp #5`
   sites iterate the Scene viewports (P5-P8 are not there) and here appear only inside 0x126308/0x108a2c/0x1093e4. ViewManualEffect (0x105b20,
   groups 0x16..0x19) exists only with `settings+8` = 4 or 7.

## 3. Risks
- Order: 0x126308 runs at part creation; `view8::kartOf` is written in SceneInitRaceHook (0x7e76b8). That the parts are born afterwards is a
  [strong HYPOTHESIS] (like the Lakitus, step6b): E1 must log `kart → v` the first few times.
- Groups 0x1a..0x1d / 0x38..0x3b: if a game effect already uses them (direct group assignment outside the handle), it would appear in
  cells 5-8. Check: log of the distinct groups seen at 0x780d6c for a few seconds of race [proposal].
- Cost: E3a doubles the visibility loop (≤ 4 views x 12 karts, negligible).
- 5P/7P: the empty cell (spectator, `spect::View()`) has no own kart; with E3b/E3c it can be treated as a view without an own kart
  (only groups 0/5 and nearby karts) or left with only group 0 as today [to be decided].

## 4. Verification
Static already done: original words of the §2 table read from `main.bin`.
In Eden/GDB before the implementation (measurements, no patch):
1. 6-player race: for R (`*(u64*)(0x3c46d4()+0x298)`) and v = 0..5: `d = *(u64*)(*(u64*)(R+0xf8) + v*0x3e0 + 0x398)`, count `*(s32*)(d+0x5e4)` and
   the groups `d+0x564..` → expected: views 0-3 with 0, 5, 0x16+v, 0xa+k…; views 4-5 only 0.
2. `user+0x224` of the users of the list `dir+0x88+k*0x10` for the karts of P5/P6 → expected -1.
3. `0x1427b4(unit)` for the karts of P5/P6 → bits 4/5 present or not (note 2).
On-screen test (maintainer, before and after): 5-player race, P1 and P5 close, both drifting: look at cell 1 (P5's sparks?) and cell 5
(P1's and P5's sparks?).

## 5. Measurements in Eden (4 Dec 2026, 5-player race, temporary measurement-only hooks on 0x126308 and 0x1093e4) [VERIFIED]
- Group lists of the "Main" renderer (6 samples): R views 0..3 = `0 5 0x16+v` + `0xa+k` of the visible karts + `0x1f+k` of the own kart
  (e.g. view 0: `0 5 16 a b 1f`); **R views 4..7 = only `0`** in all samples. Drawer view index (+0x154) = v for v = 0..7.
- `user+0x224`: 8 users per local kart; P1-P4 = 0..3, **P5 (kart 4) = -1** on all 8. The parts are born after SceneInitRaceHook
  (kartOf already written when 0x126308 runs): E1 can use kartOf.
- `0x1427b4(unit)` = **0xf for all karts, also P5**: bits 4..7 do not exist. E3a cannot use the mask as it is: the writer of the mask
  must be found and extended to 8 bits (original flow) before replicating the test.
- Visibility `dir+0x148` (views 0..3): P5's kart is visible in view 3 when P4 is close to it (`0 0 0 1`).
- Groups 0x1a..0x1d and 0x38..0x3b: never present in the 3D lists of views 0..3 in the samples (2D lists not measured).
- User: in 5P no drift sparks nor slipstream for P5 (screenshots not available).
