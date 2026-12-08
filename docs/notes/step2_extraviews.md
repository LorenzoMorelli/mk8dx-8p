# Step 2D – Why the "3D Sub4..7" layers do not draw the world + camera of the CPU karts (main 4.0.1)

Static analysis (decompressed main, offset = main addresses; IPS = offset + 0x100). No changes to the game.
Raw data: `step2_data/ev_layer3d_drawmethod.asm`, `ev_renderer_views.asm`, `ev_kartcam.asm`.

## 0. Short answer
- **Cause [VERIFIED]**: a `gsys::Layer3D` draws the world only through its DrawMethod "rndr_3D"
  (layer+0x1028), which calls the **scene renderer** pointed to by `layer+0x1020` with a **view index**
  `(s8)layer+0x1088`. The extra layers have `+0x1020 = NULL` (ctor 0x68d104), so the DrawMethod exits immediately
  (0x68d20c `ldr x8,[x0,#0x1020]; cbz x8,ret`) and only the layer's clear/background remains. For the 4 original Subs the
  link is made by 0x3cce58 (called from 0x3c6e2c at every scene change): `0x68d4f4(layer, R)` for the 4 layers
  indexed by mgr+0x9c0/+0x9e0/+0xa00/+0xa20.
- **The renderer R ("RenderEngine Main ModelScene", 0x5ec8 B) has a number of views fixed at creation = 4**
  (`orr w8,wzr,#0x4` at 0x3c4b84 and 0x3c4c34). All the per-view arrays of R are allocated dynamically from that
  number (0x3e0 B per view at R+0xf0/+0xf8, plus subsystems 0x6d3a28/0x6d1e40/0x6c9650/0x6b322c/0x6b5b54/
  0x644304 that receive the same count). So the fix is **small**: create R with 8 views and link the 4 extra
  layers with `0x68d4f4`. The view's camera is then read by R directly from the layer (layer+0x68/+0x70).
- **CPU karts [strong HYPOTHESIS]**: for CPU karts the KartCamUnit is created with `unit+0xc8 = 0` (0x117fc8: flag
  `[KartUnit+8]+0xd2` = kart type ==1, or +0xe7), and 0x119524 exits immediately if `unit+0xc8==0` (0x11953c): the
  descriptor stays the one from the ctor (pos 0,0,10, type 1). In addition 0x16cd14 skips everything if a global flag +0xe9 is
  active and `KartUnit+0x4c==0`. Solution: call the game's chase-cam (0x119524) ourselves with `+0xc8` forced to 1,
  or build the look-at from the vehicle matrix (offsets in §3).

## 1. Drawing chain of a 3D layer [VERIFIED]
```
job 0x683ecc(renderer, ctx, layer, idx)
  0x667d10(&info, ...)  info: +0x0 renderStep, +0x8 u8, +0x10 render buffer, +0x18 layer, +0x20 layer+0x84,
                               +0x28 camera = 0x665090(layer) (layer+0x68), +0x30 proj = 0x6650cc(layer) (layer+0x70),
                               +0x38 layer+0x48 (viewport), +0x48 ctx
  0x61e104(layer+0x48, ...)            NVN viewport
  blr layer.vtbl[0x40] = 0x68c9ac      Layer::draw base (clear, pause texture, etc.) -> vtbl[0xa8] (empty ret)
  0x683c5c(...)                        for each renderStep s < vtbl[0x20]() (0x68d6f8): 0x6660c4(layer,&info)
0x6660c4 Layer::drawRenderStep: step = layer->[0xa8] + s*0x820 (count layer+0xa0); if step+0x818 bit0:
         for each DrawMethod dm in step{+0x8 count, +0x10 ptr[]}: if dm+0x38 bit0 -> delegate dm+0x3c (blr)
```
- Layer3D render steps (name table 0x12b5070, vtbl[0x28] 0x68d3dc): 0 CalcView, 1 CalcGPU, 2 BG, 3 Opa(Debug),
  4 Opa, 5 Xlu, 6 Xlu(Debug), 7 PostEffect, 8 DebugInfo, 9 FinalImage, 10 Text(Debug).
- Class `gsys::Layer3D` (string 0xefe36d), ctor 0x68d0e4 (size 0x1090), vtable `[0x130cc90]+0x10` = 0x12b4fb8:
  [0x20]=0x68d6f8 numSteps, [0x30]=0x68c730 init, [0x40]=0x68c9ac draw, [0x88]=0x68d70c "attached?" (+0x1088 != 0xff),
  [0x90]=0x68d474 priority (+0x88), [0x98]=0x68d3fc.
- Registration of the DrawMethod "rndr_3D": 0x667a94 → 0x667bac `bl 0x664634` (Layer::initialize: allocates the 0x820
  steps) → 0x664718 `blr vtbl[0x30]`=0x68c730 → 0x68c7c4 `blr vtbl[0x98]`=0x68d3fc → 0x68d424
  `bl 0x664f80(layer, layer+0x1028)` (adds the DrawMethod to all the steps, 0x667e84 = pushBack).
  **So the extra layers created by the module also have the DrawMethod**: only the renderer is missing.
- DrawMethod delegate: obj = layer (+0x106c), function `[0x130cc98]` = **0x68d1d8**:
  ```
  0x68d20c ldr x8,[x0,#0x1020] ; cbz x8 -> ret      <-- the extra layers exit here
  0x68d214 w9 = info.renderStep ; cmp #9 ; jump table 0xf6f5c8:
     0 CalcView  -> 0x6ad7cc(R, ctx, (s8)layer+0x1088, buffer, flag)
     1 CalcGPU   -> 0x6ad91c(R, view)      2 BG -> 0x6ada00     4 Opa -> 0x6adb80     5 Xlu -> 0x6ae898
     7 PostEffect-> 0x6af458               9 FinalImage -> 0x6af7f8 (+ 0x667dc8)      3/6/8 -> nothing
  ```

## 2. The scene renderer R and its views [VERIFIED except where indicated]
### 2.1 Creation (per scene)
- `0x3c43e8(engine, &sceneType, heap)` (from 0x3c42ac) creates the rendering scene: `0x3c4b54` → main R in
  `engine+0x298`; `0x3c4cbc` (only for some types) → secondary R in `engine+0x2a0`.
- 0x3c4b54: `0x6a8ee0(&arg)` (arg+0 = 1, arg+8 name, arg+0x10 ...), then **`orr w8,wzr,#0x4; str w8,[sp,#0x10]`
  at 0x3c4b84** (arg.numViews = 4), scene name "TurboTheaterMenu"(8)/"TurboAward"(6)/"TurboMenu"(3)/otherwise
  "Turbo" with **again `orr w8,wzr,#0x4` at 0x3c4c34**; heap "RenderEngine::MainModelSceneHeap" (0x605128, then
  adjust via vtbl+0x28); `0x6a8f10("Main", &arg, heap)` → `str x0,[engine,#0x298]` (0x3c4c90).
  Secondary R (0x3c4cbc): arg.numViews = 1 (`orr w25,wzr,#1` 0x3c4d00/0x3c4d50), name "Sub", heap "SubModelSceneHeap".
- 0x6a8f10: alloc 0x5ec8 (ctor 0x6aac74), then 0x6a8fec(R, arg, heap, ...) → (0x6aa5xx-0x6aa804) uses `[arg]`
  (x26) as the view count for: 0x6d3a28, 0x6d1e40, 0x6c9650, 0x6b322c (allocates per view 0xb80 B at +0xd10, etc.),
  0x6b5b54 (for each element of a list), **R+0xf0 = numViews, R+0xf8 = new View[numViews] (0x3e0 B, ctor
  0x6bc8b4, init 0x6bc9d8(view, idx, ..) which writes `view+0x8 = idx` and allocates 0x1450 B per view)**, and a
  0x360 B object at R+0x5d40 with +0x238 = numViews. All the consumers found read the count (`ldr w,[R,#0xf0]`),
  no `cmp #4` on the views in the code of R (0x6a8000-0x6bcfff: the 12 `cmp #4/#5` are something else).
- R is destroyed/recreated at every scene; the view dtor (0x6bc928/0x6bc978) does `0x68d4f4(view+0x390, NULL)`
  → **it unlinks the layers by itself** (including the module's).

### 2.2 Layer ↔ view link
- `0x68d4f4(layer3D, R)` (setter): if `layer+0x1020` ≠ 0 → `0x6ab2d0(oldR, layer)` (frees the slot) and +0x1088=0xff;
  if R ≠ 0 → `+0x1088 = 0x6ab220(R, layer)`; `layer+0x1020 = R`; returns the index (s8).
- `0x6ab220(R, layer)` (under lock R+0x5e68): searches in `R->[0xf8]` (stride 0x3e0, `R+0xf0` entries) the view with
  `+0x390 == layer`, otherwise the first with `+0x390 == 0` and writes the layer there; **no free one → -1**.
  With numViews = 4 the 4 original Subs occupy 0..3: a 5th layer would get -1 (0xff = "not attached", 0x68d70c).
- Callers: **0x3cce58(mgr, R)** (4 Sub 3D via mgr+0x9c0/+0x9e0/+0xa00/+0xa20 → index in mgr+0x120/+0x128),
  0x3ccf14 (list mgr+0x158, secondary R if scene 3), 0x3ccf88 (list mgr+0x178, scenes 7/8); all from
  **0x3c6da8** (scene change: `0x3cbd94(mgr)` then `0x3cce58(mgr, engine+0x298)` at 0x3c6e2c).
- The per-view camera is taken from the layer: the per-frame calc of R **0x6ab60c** loops `x21 < R+0xf0` (0x6ab9b8..0x6abd3c);
  for an active view (`view+0x388` bit0, updated by 0x6bcd30 which reads layer+0x82, +0x50..+0x60) it does
  `cam = 0x665090(view+0x390)`, `proj = 0x6650cc(view+0x390)` (0x6abc18-0x6abc28) → view matrix `cam+8`.
  So the LookAtCamera/projection that the module puts in layer+0x68/+0x70 are used without further work.
- "Groups" array R+0x4228 (count) / +0x4230 (0x410 B), indexed with `view+0x8` (= view idx): 0x6aba00-0x6aba18
  with clamp `cmp count,idx; csel → entry 0` (out-of-range index falls back to entry 0: harmless). 0x3cd5c8 writes
  `+0x409` for entries 0..3 (4P: 0,0,1,1; otherwise 0xff) and R+0x4239. [HYPOTHESIS] count = numViews (allocation
  not located); if it stays 4, views 4..7 use entry 0.

### 2.3 What to do (recommended)
1. **R with 8 views** (only when needed): trampoline hook on `0x6a8f10(SafeString* name, Arg* arg, Heap* heap)`:
   if `strcmp(name->cstr,"Main")==0 && arg->numViews==4` → `arg->numViews = Views` (6 or 8), then Orig.
   IPS/patch alternative: 0x3c4b84 and 0x3c4c34 `0x321e03e8` (orr w8,wzr,#4) → `0x321d03e8` (orr w8,wzr,#8)
   (applies to all scenes, menus too: always more memory).
2. **Link the extra layers**: trampoline hook on `0x3cce58(mgr, R)`: after Orig, for j=0..Extra-1
   `int8_t v = 0x68d4f4(layer[j], R)`; log v (expected 4..7; -1 = R still at 4 views). No need to unlink them:
   the view dtor does it. If R is NULL (0x3c6da8 passes engine+0x298 even outside the race) Orig passes NULL to the Subs:
   do the same (0x68d4f4(layer,NULL) unlinks).
3. Leave layer+0x68 (own LookAtCamera) and +0x70 (own projection) as `proto` already does.
4. Runtime checks: `R+0xf0` (=8), `layer+0x1088` of the extra layers, `view(4..7)+0x388` bit0 after 1 frame,
   FPS, free memory of the scene heap (log of the return value of 0x6a8f10 ≠ 0).
- Feasibility: **high** for basic rendering (2 hooks, no relocation). Risks [HYPOTHESIS]: (a) memory:
  each view allocates CPU objects (0x3e0 + 0x1450 + 0xb80 ...) and maybe GPU buffers (0x6ef2e8) in the scene heap
  created with automatic size: if it is not enough, 0x6a8f10/the ctors fail (abort); (b) CPU/GPU cost: calc
  and culling double (8 views) → possible drop below 60 FPS; (c) shadows/postfx shared per "group" (+0x409)
  designed for 4 views: possible artefacts in cells 5-8 (e.g. shadows of group 0).
- **Discarded**: redrawing the 4 Subs twice per frame with different cameras (R's per-view data – culling,
  per-view uniform buffer – are computed in the CalcView step and consumed by the command buffer later:
  overwriting them in the same frame corrupts the first pass [strong HYPOTHESIS]); relocating per-view arrays from 4 to
  8 (not needed: they are already dynamic).

## 3. Camera of the CPU karts
### 3.1 Structures [VERIFIED]
```
KartUnit (base ctor 0x16c968(this, idx), derived 0x16e3dc; per-frame calc 0x16cd14 via delegate GOT 0x12fc5f8)
  +0x08 Vehicle*        +0x10 (driver/model)   +0x20 KartCamUnit* (0x2b0 B, ctor 0x117de8(unit, KartUnit))
  +0x38 ptr  +0x40 s32 kart index  +0x44/+0x45/+0x46/+0x4c u8 flag (=1 in the ctor)
  +0x50 Matrix34f "pose" (identity in the ctor, passed to 0x1748a4/0xd9e44/0x119524)   +0x80 Matrix34f
KartCamUnit: +0x8 desc0, +0x40 desc1, +0x78 desc2 (desc layout in step2_viewmatrix §3), +0xb0 KartUnit*,
  +0xc8 u8 "compute camera", +0xc9, +0xca uses desc1, +0x170 smoothed up, +0x288 dir
raceMgr+0x58 ptr[12] = player info (NOT KartUnit): +0x4c s32 local slot (-1 = not local) (0x119780, 0x872328)
Vehicle = [KartUnit+8] = [unit+0xb0]+8: +0xd0 (type==0), +0xd2/+0xd3 (type==1) with type = [x20+0xd54] (0x16fae8-
  0x16fb30), +0xe7, +0xe9 flag; **+0x2a8/+0x2ac/+0x2b0 = base point of the chase-cam target** (0x11a138:
  copied as is into at); +0x28 = P (physics/pose).
P = [Vehicle+0x28]: P+0x8 = 0x30 B (memcpy 0x30 at 0x118a48; 0x24 B at 0x119fe8)
```
- Orientation [strong HYPOTHESIS, from 0x119fa4/0x119cf0]: P+0x8 is a matrix of 4 vectors×3 (columns): **P+0x8 X axis
  (side), P+0x14 Y axis (up: it is the vector interpolated towards the world up and normalised in 0x11a03c-0x11a0b0),
  P+0x20 Z axis (forward: 0x119cf0 uses |P+0x24| = slope), P+0x2c translation (position)**. To be confirmed at
  runtime by comparing P+0x2c with Vehicle+0x2a8.

### 3.2 Why the CPU descriptor is not updated
- 0x119524(unit, pose): `ldrb w8,[unit,#0xc8]; cbz → strb wzr,[unit,#0xca]; ret` (0x119538/0x11953c): without
  +0xc8 it does not call 0x1197f8 (desc0 write) nor 0x11908c (desc1).
- KartCamUnit ctor 0x117fb4-0x117fe0: `if (veh+0xd2 || veh+0xe7) unit+0xc8 = 0; if (veh+0xe9) unit+0xc8 = 1`.
  [strong HYPOTHESIS] type ==1 (+0xd2) = CPU kart → +0xc8 = 0 → desc0 stays the one from the ctor (+0x14..: 0,0,10 =
  `str w10(10.0),[x20,#0x1c]` at 0x117e60; type +0x10 = 1 at 0x117e0c) = exactly what was observed in Eden.
- Second gate in 0x16cd14 (0x16cd64-0x16cd74): if `[sys->sub[4]]+0x238 → +0xe9` ≠ 0 and `KartUnit+0x4c == 0`
  → immediate return (it also skips the vehicle 0x1748a4 and the driver 0xd9e44). Who zeroes KartUnit+0x4c has not been
  found statically (only writes of 1: 0x16c9b8, 0x16eadc, 0x16eafc).

### 3.3 Options
A. **Reuse the game's chase-cam** (recommended, a few lines):
   ```
   e = dir+0x3d0+k*0x28;  unit = (uint8_t*)e[0] - 8;  ku = *(uint8_t**)(unit+0xb0);
   uint8_t old = unit[0xc8]; unit[0xc8] = 1;  0x119524(unit, ku+0x50);  unit[0xc8] = old;
   ```
   to be called once per frame for k = karts shown in views 5-8 (e.g. in the hook 0xc8b60 before Orig,
   or in the RlmFrameHook before reading KartDesc). Then `KartDesc(k)` works as today. Risks [HYPOTHESIS]:
   chase-cam state never initialised for CPUs (first call: use 0x11864c(unit, pose) = reset/teleport,
   as 0x16d94c/0x1732cc do), side effects of 0x12209c (only if `veh+0xe3`), delegate `[unit+0xd0]`.
   More radical: hook on 0x117de8 to leave `+0xc8 = 1` for karts 4..7 (but the gate of 0x16cd14 remains).
B. **Own look-at** from the vehicle (no side effects):
   `pos_k = Vehicle+0x2a8` (or P+0x2c), `fwd = normalize(P+0x20)`, `up = normalize(P+0x14)`;
   `eye = pos_k - fwd*D + up*H` (D≈8..10, H≈3..4 game units [HYPOTHESIS: scale to be tuned]), `at = pos_k + up*h`,
   `up = (0,1,0)` or the kart's `up`; write into cam+0x38/+0x44/+0x50 and call 0x619a08(cam, cam+8).
   Access: `ku = *(uint8_t**)(((uint8_t*)e[0]-8)+0xb0)`, `veh = *(uint8_t**)(ku+8)`, `P = *(uint8_t**)(veh+0x28)`.

## 4. Recommended actions in order
1. Hook 0x6a8f10: numViews 4→Views only for "Main" (log name, numViews, returned R).
2. Hook 0x3cce58: after Orig `0x68d4f4(layer[j], R)` for the extra layers; log index (expected 4..7).
3. Test in Eden 4P: cells 5-8 must show the world with the current fixed camera (0,0,10 → view from the centre of the
   track): confirmation of points 1-2 independent of the camera. Measure FPS and verify there is no heap abort.
4. Camera: option A (0x119524 with +0xc8 forced, initial reset 0x11864c); if unstable, option B (look-at from
   Vehicle+0x2a8 / P). Check: log of desc0 pos for k=4..7 that changes every frame.
5. If shadow/postfx artefacts appear in cells 5-8: investigate R+0x4228 (groups, 0x3cd5c8) and the subsystems
   created with numViews (0x6b322c, 0x6d1e40).
6. At the end of the prototype: verify menu/replay (scenes 3/6/7/8) with numViews=8 only in the race.

## 5. Not determined statically
- Allocation/count of R+0x4228 (0x410 B groups) and memory budget of the scene heap with 8 views.
- Value of `[KartUnit+8]+0xd54` for CPUs (1?) and who zeroes KartUnit+0x4c; meaning of the global flag +0xe9.
- Exact semantics of the P+0x8 matrix (columns vs rows): check at runtime.
