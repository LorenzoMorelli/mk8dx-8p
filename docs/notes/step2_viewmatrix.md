# Step 2b – Where the view matrix of the "3D Sub i" layers comes from (main 4.0.1)

Static analysis, no changes to the game. Raw data in `step2_data/vm_*.txt`. The sead class names are
inferred from layout and code (LookAtCamera, PerspectiveProjection).

## 0. Chain in brief [VERIFIED]
```
kart k (0..11)  --calc per frame-->  KartCamUnit = [kart+0x20] (0x2b0 B, ctor 0x117de8)
   0x119524(unit) -> 0x1197f8(unit, unit+0x8): writes the descriptor desc0 (pos/at/up/fovy)
   registration: 0x1184e4 -> 0xc8f24(dir, idx=kart+0x40, {unit+0x8, unit+0x40, unit+0x78, &unit+0xca})
CameraDirector dir = [[0x7e7434()+0x190+6*8]+0x1f8] (0xb00 B, ctor 0xc7b74/0xc8328, vtable 0x11b88e0)
   +0x3d0 12 x 0x28 sources (one per kart)   +0x70 4 x 0xd0 request queues per viewport
   +0x5b0 4 x 0x60 LookAtCamera (one per viewport)  +0x730 4 x 0xc0 projection (ctor 0x61bd1c)
   vfunc 0xc89cc: vp -> source (0xc8f48) -> queued request;  vfunc 0xc8b60: for vp 0..3
   0xc8d1c(dir, vp, desc) -> LookAtCamera[vp] <- desc;  cams[vp]->doUpdateMatrix(cams[vp]+8)
RenderLayerManager mgr: +0x958 cams[4] (sead::Camera*), +0x978 projs[4]  (pointed to by dir+0x60/+0x68)
   0x3cc218 (from 0x3c4918): layer3D[slot i]+0x68 = mgr.cams[vp(i)] ?: mgr+0x1d8; copies fovy/near/far
   from projs[vp] into the layer's projection (mgr+0x238+i*0xc0)
Draw job 0x683ecc -> 0x667d10: RenderInfo+0x28 = camera = layer+0x68 (0x665090), +0x30 = proj
   = layer+0x70 (0x6650cc), +0x38 = layer+0x48 viewport -> layer->vfunc[0x40](layer, &info)
VIEW MATRIX OF VIEW i = *(Matrix34f*)([layer3D_i+0x68] + 0x8)  (0x30 B, updated every frame)
```

## 1. mgr+0x1d8: default camera, not per view [VERIFIED]
- RLM ctor 0x3c9770-0x3c97d8: `str vtable,[mgr+0x1d8]` (GOT 0x12fbc88 -> vtable 0x12afd40), memcpy 0x30 B
  identity (`[0x12fa188]`) into +0x1e0, pos.z = 10.0 (+0x218), up.y = 1.0. Second identical instance at mgr+0x8f8.
- Class = sead::LookAtCamera (0x60 B): +0x0 vtable, **+0x8 Matrix34f view**, +0x38 pos, +0x44 at, +0x50 up.
  Vtable 0x12afd40: +0x00 0x619dd8, +0x08 0x619ea4 (dtor), +0x10 0x61957c, +0x18 0x619a04,
  **+0x20 0x619a08 = doUpdateMatrix(cam, Matrix34f* dst)** (reads +0x38/+0x44/+0x50, normalises, cross).
- It contains no per-view array and is not rewritten per layer: it is only the **fallback** used by 0x3cc218
  when `mgr.cams[vp]` is null or the slot has no viewport (`str x23,[layer+0x68]` at 0x3cc298/0x3cc390).
- Per-view array in the manager: `mgr+0x958` cams[4], `mgr+0x978` projs[4] (zeroed 0x3c9df0-0x3c9e04;
  memset 0xd8 from +0x958 at 0x3c9928). Right after it come +0x998.. (other fields): **cannot be extended in place**.

## 2. Job 0x683ecc / 0x667d10: source of view and projection [VERIFIED]
- 0x683ecc(renderer x0, ctx x1, **layer x2**, idx w3): 0x683fac `bl 0x667d10(&info, ctx, ..., layer)`.
- 0x667d10: info+0x18 = layer, +0x20 = layer+0x84 (slot), **+0x28 = 0x665090(layer)**,
  **+0x30 = 0x6650cc(layer)**, +0x38 = layer+0x48 (viewport). Then 0x683fd4 `blr [layer.vtbl+0x40]`
  (layer draw with info) and 0x666050; 0x61e104(layer+0x48,…) sets the viewport.
- 0x665090: if `layer+0x7a` bit1 and (bit0|bit5) and `[layer+0x1e8]`≠0 → camera = `[layer+0x1e8]+0x8`
  (override, e.g. render-to-texture); otherwise **`layer+0x68`** (null → default `[0x12fa5e8]`).
- 0x6650cc: if `layer+0x7c` bit1 → `[[layer+0x1e8]+0x100]`; otherwise **`layer+0x70`** (default `[0x1307360]`).

| layer | +0x68 (view) written by 0x3cc218 | +0x70 (proj) |
|---|---|---|
| 3D Sub i (i=0..3, slot i+2) | `mgr.cams[vp_i]` (mgr+0x958+vp_i*8), vp_i = mgr+0x9bc+i*0x20; fallback mgr+0x1d8 | mgr+0x238+i*0xc0 (parameters copied from `mgr.projs[vp_i]`) |
| 3D Back/Extra | mgr+0x1d8 (ctor) | mgr+0x538 / – |

0x3cc218 copies from the source projection: vfunc+0x30 (fovy) → 0x61bdd0 setFovy, +0xb4/+0xb8, vfunc+0x28
(far, +0x9c) and vfunc+0x20 (near, +0x98), with dirty flag +0x8 (0x3cc2b8-0x3cc4c0). Loop `cmp x22,#0x80` (4 slots).

## 3. Write path [VERIFIED except where indicated]
1. **Per-kart source**: KartCamUnit (ctor 0x117de8, alloc 0x2b0 in 0x16ca84, saved in `kart+0x20`;
   `unit+0xb0` = kart; `kart+0x40` = kart index, read by 0x16dc98). Three 0x38 B descriptors at
   unit+0x8, +0x40, +0x78 (vtable GOT 0x12fc118). Descriptor layout d: **+0x8 type** (1 = look-at),
   **+0xc pos, +0x18 at, +0x24 up, +0x30 fovy (rad)**, +0x34/+0x38 extra (type 2); type 0: +0x10
   sead::Camera*, +0x18 projection* (external cameras, e.g. replay/cutscene).
   Absolute for desc0: pos = unit+0x14, at = unit+0x20, up = unit+0x2c, fovy = unit+0x38.
2. **Per-frame calculation**: 0x16cd14(kart) → 0x16cd9c `bl 0x119524(unit, kart+0x50)`: if `unit+0xc8`
   (=1 from the ctor) → 0x1197f8(unit, unit+0x8) (writes desc0, 0x11991c-0x119964), then desc1 (+0x40).
   0x11864c(unit, pose) = reset/teleport (called from 0x16d94c, 0x1732cc): writes pos/at/fovy
   (0x118900-0x118980). [HYPOTHESIS] gating in 0x16cd14: skipped if `[dir4+0x238]+0xe9` and `kart+0x4c`==0.
3. **Registration**: 0x1184e4 (from 0x16cfa0, kart race init) → 0xc8f24 = memcpy 0x28 B into
   `dir+0x3d0+idx*0x28` (idx<12): {desc0*, desc1*, desc2*, flag*}. In 0xc89cc desc1 is used if `*flag`
   (unit+0xca), otherwise desc0.
4. **vp → kart choice**: 0xc8f48(dir, vp): Scene(0x8ace60)+0x40+vp*0x18: if flag|2==3 → kart =
   `+0x4c` (same table used by the Lakitu loop); otherwise 0x7d4cf0(dir4+0x228, vp)+0x40 (replay).
5. **Director** 0xc89cc (vtable +0x80 via 0xc8830): for vp 0..3 (`cmp x21,#4` at 0xc8b2c) queues the
   request (priority 10) in the list dir+0x70+vp*0xd0. 0xc8b60 (vtable +0x90): for vp 0..3 takes the
   head and calls **0xc8d1c(dir, vp, desc)**: type 0 → `mgr.cams[vp]=desc+0x10`, `projs[vp]=desc+0x18`;
   type 1 → **0xc9568**: copies pos/at/up (normalises up) into `dir+0x5e8+vp*0x60`, setFovy(desc+0x30) on
   `dir+0x730+vp*0xc0`, then `mgr.cams[vp] = dir+0x5b0+vp*0x60`, `projs[vp] = dir+0x730+vp*0xc0`
   (0xc9670-0xc9684); type 2 → 0xc9698 (same + 2 floats in proj+0xb4/+0xb8). Empty queue → cams[vp]=0.
   Finally (0xc8c70-0xc8d0c) for cams[0..3]: **`blr [cam.vtbl+0x20](cam, cam+8)`** = view matrix.
   All vp indices go through `cmp #4; csel ...,xzr` → vp≥4 falls back to view 0.
6. **Layer sync**: 0x3c4918 → 0x3cc218(mgr) (see §2). Per-view arrays in the director: list 4×0xd0 @+0x70,
   LookAtCamera 4×0x60 @+0x5b0, projection 4×0xc0 @+0x730 (ctor 0x61bd1c ×4 at 0xc8590-0xc85a8), flags
   4×4 @+0xaf0; sources 12×0x28 @+0x3d0. 0xb00 B object: **no array of 5/8, cannot be extended**.
7. **"Lakitu" (0x3d0, ctor 0x7e80ec)**: vfunc+0xb8 = 0x7e8868 `strb w1,[x0,#0x168]` (saves only the vp);
   the presets 0x7e8b9c.. write offsets into `[obj+0x160]+0x138..` chosen by Scene+0xcc (split mode).
   [Strong HYPOTHESIS] they are the Lakitu actors visible per view, they do **not** produce the view matrix.

## 4. Operational conclusion for views 5-8
What must be filled in every frame for a "3D Sub4..7" layer (registered as in step2 §5):
- `layer+0x68` = pointer to an **own LookAtCamera** (0x60 B, vtable = `[0x12fbc88]+0x10`; init as
  0xc84b0-0xc84e8: identity matrix, up (0,1,0)). Assigning it once is enough: 0x3cc218 only touches the 4
  layers indexed by mgr+0x9c0. **The view matrix is `cam+0x8`**, recomputed every frame with
  `0x619a08(cam, cam+8)` after copying pos/at/up.
- `layer+0x70` = own 0xc0 projection (ctor 0x61bd1c): fovy with **0x61bdd0(proj, fovy)**; near/far
  in +0x98/+0x9c, aspect +0xb0, dirty flag +0x8 = 1 (as 0x3cd194 / 0xc8d1c).
- Source for a CPU kart k, without redoing the maths (the game already computes the chase-cam of all
  12 karts): `dir = [[0x7e7434()+0x190+0x30]+0x1f8]`; `e = dir+0x3d0+k*0x28`;
  `d = (*(u8*)e[3]) ? e[1] : e[0]`; if `d+0x8`==1/2: pos=d+0xc, at=d+0x18, up=d+0x24 (normalise),
  fovy=d+0x30; if 0: camera = `*(d+0x10)` (use it directly as layer+0x68), proj = `*(d+0x18)`.
  Equivalent to re-running 0xc9568 for a vp ≥4, which the game cannot do (clamp to 4).
- "Watch/replay" alternative: director type 0 (external cameras) or 0x7d4cf0 → same path (desc type 0).

Offsets to hook:
| where | why |
|---|---|
| return of 0xc8b60 (0xc8d10) or after `bl 0x3cc218` (0x3c4960) | fill the extra LookAtCameras from `dir+0x3d0+k*0x28` and call 0x619a08; set the extra layer+0x68/+0x70 |
| 0xc8f48 (REPLACE, vp≥4) | only if the Scene vp→kart logic is to be reused with an own vp table at 8 |
| 0x3cc218 (REPLACE) | only if mgr.cams/projs is extended to 8 with module arrays (today 4, +0x958/+0x978) |
| 0x16cd14 / 0x119524 | runtime check that desc0 of the CPU karts is updated every frame (gating `kart+0x4c`) |

## 5. To be verified at runtime
- `mgr+0x958..+0x990` in 1P/2P/4P (expected: dir+0x5b0+vp*0x60 / dir+0x730+vp*0xc0) and `layer+0x68` of the 4 Subs.
- `dir+0x3d0` 12 non-null entries in a race with 12 karts; desc0 (unit+0x14..+0x38) changing per frame
  also for the CPUs (watchpoint on `[kart+0x20]+0x14`).
- Override `layer+0x1e8` (0x665090) never active for the Subs in a race.
