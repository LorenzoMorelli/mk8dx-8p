# Step 2 – RenderLayerManager (main 4.0.1): layer per view, rectangles, limits of 4

Static analysis, no game modification. Offsets = decompressed main. Raw data in `step2_data/`
(`rlm_ctor_head.asm`, `rlm_ctor_rest.asm`, `rlm_layers.txt`, `rlm_update.asm`, `fn_3cd008.asm`,
`fn_3cd194.asm`, `fn_3cd5c8.asm`, `fn_108a2c.asm`, `fn_3d230.asm`).

## 0. Overview [VERIFIED]
```
layerSystem = *[0x12fa5e0]                 (global; 0x667a94 registers the layers per slot)
  +0x40 slot count/capacity, +0x48 ptr[slot] -> layer   (lookup: ldr x8,[ls+0x48]; cmp [ls+0x40],slot; csel)
  +0x38 ptr[display] -> target (+0xc78..+0xc88 display rect/orientation)
  +0x50/+0x58 array 0x38 per slot (0x680e30), +0x60/+0x68 ...
RenderLayerManager (mgr; ctor part 1 0x3c96ac, part 2 0x3ca44c "RenderLayerManager::LayerHeap")
  +0x38/+0x3c/+0x40  list of all layers (count/cap/ptr[])
  +0x120/+0x124/+0x128 list of "Sub" 3D layers (count/cap/ptr[])         (0x3cd104: enable loop)
  +0x158/+0x160 list of "Sub" 2D layers; +0x178/+0x180 third list (2D Main/Front?)  (0x3cd008, 0x3cdb0c)
  +0x1d8  shared camera/matrix (vtable [0x12fbc88], identity matrix at +0x1e0)
  +0x238  5 x 0xc0 camera/projection objects per 3D view (ctor 0x61bd1c; +0x8 flag, +0x98.. near/far,
          +0xa0.. fov, +0xb0 aspect) : 0x238, 0x2f8, 0x3b8, 0x478, 0x538; +0x5f8/+0x6b8 (2D), +0x778, +0x838
  +0x9bc  4 x 0x20 "view slots" (local slot 0..3): +0x00 Scene viewport index, +0x04 3D layer index
          (+0x9c0), +0x14 rect index (+0x9d0), +0x18..+0x1b flags (+0x9d4 active, +0x9d5, +0x9d6, +0x9d7 type==2)
  +0xa38  13 x 16 B rectangle table {x0,y0,x1,y1} in pixels (0x3c9e30: full, half, quarters from (w,h))
  +0xb08.. other rects (0x3ca008); +0xbd8 split mode copied from the Scene (0/1/2/3), +0xbdc scale
  +0xbe4 counter, +0xbe8/+0xbe9/+0xbea flags, +0xbf4/+0xbf8/+0xbfc transition (0x3ce87c, capture)
Layer (base ctor 0x68c458; 3D 0x68d0e4 size 0x1090; 2D 0x3c8734 size 0x1678/0x1080)
  +0x20 layerSystem, +0x30..+0x3c normalised rect {x0,y0,x1,y1}, +0x40 orientation (copied from the
  display in 0x667a94; rewritten by 0x3cd194/0x3cd008/0x3cdb0c), +0x68 ptr shared camera (mgr+0x1d8),
  +0x70 ptr camera/projection of the view (mgr+0x238+i*0xc0 for the 3D ones; own 0xc0 object for the 2D ones),
  +0x78 flags (bit 0x40 set on registration; bit1 = enabled: 0x102dfc), +0x84 slot, +0xde4 2D flag
Global table 0x133ea90 (bss): +0x3c.. int [mode][slot] (16 B per mode, 4 slots) -> rect index (0..12)
```

## 1. The 15 layers (ctor 0x3ca44c) [VERIFIED: `rlm_layers.txt`]
Each layer: `0x5faba8(size, heap, 8)` → ctor → `0x667a94(layerSystem, layer, slot, &{heap,name}, 0, heap)`
→ `stp mgr+0x1d8, mgr+0x238+i*0xc0, [layer+0x68]` (3D) → added to the lists → `0x6651a8`/`0x665144`.

| name | size | ctor | layerSystem slot | camera (+0x70) |
|---|---|---|---|---|
| 3D Main \| Sub0 | 0x1090 | 0x68d0e4 | 2 | mgr+0x238 |
| 3D Sub1 | 0x1090 | 0x68d0e4 | 3 | mgr+0x2f8 |
| 3D Sub2 | 0x1090 | 0x68d0e4 | 4 | mgr+0x3b8 |
| 3D Sub3 | 0x1090 | 0x68d0e4 | 5 (`mov w23,#5` 0x3ca740) | mgr+0x478 |
| 3D Back | 0x1090 | 0x68d0e4 | 0 (0x3ca81c) | mgr+0x538 (idx 4) |
| 3D Extra | 0x1090 | 0x68d0e4 | 11 | – |
| 2D Back | 0x1678 | 0x3c8734 | 1 | own (0xc0, ctor 0x61bd1c) |
| 2D Sub0..Sub3 | 0x1678 | 0x3c8734 | 6, 7, 8, 9 (0x3cb384) | own |
| 2D Main | 0x1678 | 0x3c8734 | 10 | own |
| 2D Front | 0x1678 | 0x3c8734 | 12 | own |
| 2D Overlay | 0x1080 | 0x3c8734 | 13 | own |
The 3D layer "slot i+2" = local view i: 0x3d230 uses `ls->[0x48][w2+2]` (`add w9,w2,#2` at 0x3d26c);
0x108a2c loops `x27 < 4` with layer `[x27+2]` (0x108b94). "All layers" iteration: `cmp x22,#0xe` (14) in 0x3c6a20.

## 2. View → rectangle chain [VERIFIED]
1. **0x3cbd94(mgr)** "synchronise from the Scene": reads Scene (0x8ace60) +0xb0..+0xbc (slot→viewport, 4),
   +0xcc mode → `mgr+0xbd8` (0/1; 2 → 2 or 3 if there is an active slot), +0xd8; for slot `i` in 0..3
   (loop `x10 += 0x20`, `cmp x10,#0x80` at 0x3cbf8c): `mgr+0x9bc+i*0x20 = vpIndex`, flags from viewport+0x40
   (1/2/3) and +0x44, **rect index = table[0x133eacc + mode*16 + i*4]** (0x3cbf60-0x3cbf74) in
   `+0x9d0`. Then it calls 0x3cd194 (rects to the 3D/2D Sub layers), 0x3cd5c8 (HUD/pause per mode), 0x3cd008,
   0x3cdb0c (full rect to the other lists), 0x3ce258.
2. **0x3cd194(mgr)**: for slot i: layer = `mgr->[0x128][mgr+0x9c0+i*0x20]`; if active (+0x9d4):
   rect = `mgr+0xa38 + rectIdx*16` (`cmp #0xd` → 13 rects) × scale `mgr+0xbdc` → `stp [layer+0x30/+0x38]`,
   aspect = (x1−x0)/(y1−y0) → `[layer+0x70]+0xb0`, flag `[layer+0x70]+0x8 = 1`; then
   `0x6651a8(layer, active)`. Same for the 2D Sub (+0x9d5). (0x3cd1d0-0x3cd344)
3. **0x3c9e30(mgr, size)**: builds the 13 rects at +0xa38 from (w,h) = `[0x12fab00]` and `size`:
   full, half width (×0.5), half height, quarters … (0x3c9e6c-0x3c9fa0); 0x3ca008 adds HUD rects
   (+0xb08.., with 0.625 and constants from 0x133ea9c).
4. Rendering job: 0x680f94 (command switch) → 0x683ecc → **0x61e104(rect, ctx, target)** with
   `x0 = obj+0x48` where the Viewport {+0x8..+0x14 float, +0x18 orientation} comes from the layer (copied
   from layer+0x30 via 0x61e004-style; the job receives `[cmd+0x20]`) → pixels = norm × target size →
   `nvnCommandBufferSetViewport` (slot 0x1346008). Runtime confirmation: 2P 960×1080 ×2, 4P 960×540 ×4.

## 3. Limits of 4 in the manager [VERIFIED]
| site | limit | notes |
|---|---|---|
| 0x3cbd94 loop `cmp x10,#0x80`; Scene +0xb0..+0xbc | 4 view slots | array mgr+0x9bc 4×0x20, immediately followed by other fields (+0xa38 rect table) → **cannot be extended in place** |
| table 0x133eacc `[mode][4]` | 4 slots × modes 0..3 | bss, values to be read at runtime (no static writer found among the 8 xrefs: they are all readers/`add`) |
| 0x3cd194/0x3cd5c8 `+0x9d0..+0x9d7` per slot | 4 | same array |
| 13 rects at mgr+0xa38 (`cmp #0xd`) | no 3×2 / 4×2 rect | add 6+8 rects (own table) |
| 3D layers Sub0..3 (slots 2..5), 2D Sub0..3 (slots 6..9) | 4+4 layers | 4+4 new layers with slot ≥14 needed; capacity `[ls+0x40]` to be read at runtime (bounds-check in 0x667a94 and in all lookups) |
| per-view cameras mgr+0x238 5×0xc0 (ctor 0x61bd1c), 0x3ccb1c fov for 5 | 5 | for views 5-8: 4 own 0xc0 objects (ctor 0x61bd1c + 0x61bf00) |
| 0x108a2c `cmp x27,#4`, 0x3d230 `slot+2` | 4 | per-view consumers (audio/effects), must be extended or left at 4 in the prototype |

## 4. Per-frame enabling and camera [partly VERIFIED]
- `0x6651a8(layer, bool)` / `0x665144(layer, bool)` = enable/disable (called from 0x3cd194,
  0x3cd008, 0x3cdb0c, 0x3cd104 with the flag `+0x9d4/+0x9d5` or 0/1); `0x102dfc` reads `layer+0x78`
  bit1 to know whether slot 4 (3D Sub2) is active.
- The camera of view i enters the layer through `layer+0x70` (mgr+0x238+i*0xc0): 0x3ccb1c writes
  fov/projection into the 5 objects (`cmp #5`, tanf(fov·0.5)); 0x7e9b04 (Lakitu loop) and 0x7e8b9c.. choose
  the presets. [HYPOTHESIS] the per-layer view matrix comes from `layer+0x68` (shared mgr+0x1d8) updated
  per view in the job; to be confirmed with a hook on 0x61e104 (x1 ctx) and a dump of `[cmd+0x20]`.

## 5. Proposal (6P/8P prototype in the module)
1. **Extra layers**: after the ctor 0x3ca44c (trampoline hook on its caller or on 0x667a94 of the last
   layer) allocate 4 3D layers (0x5faba8(0x1090,heap,8) + 0x68d0e4) and 4 2D layers (0x1678 + 0x3c8734),
   register them with 0x667a94(ls, layer, slot 14..21, &{heap,"3D Sub4".."2D Sub7"}, 0, heap), copy
   `+0x68` (mgr+0x1d8) and assign to `+0x70` 4 own 0xc0 objects (ctor 0x61bd1c, then 0x61bf00 with
   the same arguments used at 0x3c9d00..). Prerequisite: `[ls+0x40]` ≥ 22, otherwise relocate
   the `[ls+0x48]` array (REPLACE hook of the lookups: they all use the pattern `cmp [ls+0x40], idx; csel`).
2. **View slots 0..7**: replace 0x3cbd94 and 0x3cd194 with module versions that use an own array
   of 8 slots (same 0x20 layout) and an own rect table (13 originals + 6 3×2 rects +
   8 4×2 rects in pixels from (w,h) = 1920×1080 / 1280×720: 640×540 and 480×540), map `[mode 3|4][slot]`.
   Scene: modes 3/4 in 0x7e76b8 (hook: n 5-6 → mode 3 with 6 slots, 7-8 → mode 4 with 8 slots) and
   slot→viewport table at 8 (Scene+0xb0 is 4×s32: use the module's table, REPLACE hook on 0x86eb1c/
   0x86eb84/0x86ebf8 and on the loop 0x7e7af8).
3. **Cameras 5-8**: in the prototype (ghost players) use the extra camera objects with the same
   projection as the Sub ones and the view matrix of a CPU kart (Lakitu: ctor 0x7e80ec, loop 0x7e9b04 `cmp x25,#4`
   → 8).
4. **HUD**: 0x3cd5c8 positions the RaceView pages per mode (`cmp mgr+0xbd8, #1/#2/#3`): for modes
   3/4 leave the 4P branch and handle the 6P/8P layouts in the HUD step of step 6.
5. Verification hook at step 2: trampoline on 0x3cbd94 (log of mode, slot, rectIdx, table
   0x133eacc), on 0x3cd194 (rects written per layer) and reading `[ls+0x40]`, `mgr+0xa38..` (13 rects),
   `0x133eacc` (4 modes × 4) at runtime: the bss values cannot be derived statically.

## 6. Not determined statically
- Values of the `[mode][slot]` table 0x133eacc and of the 13 rects (they depend on runtime (w,h)).
- Capacity `[ls+0x40]` of the layerSystem (ctor not identified: no `str` to `[0x12fa5e0]` found
  with the adrp+str pattern; probably written through a register).
- How the job copies `layer+0x30` into the Viewport used by 0x61e104 (`[cmd+0x20]+0x48`): to be confirmed
  with the backtrace already available (0x683fc4 ← 0x680f98) and a hook on 0x61e104 that logs x0−0x48.
