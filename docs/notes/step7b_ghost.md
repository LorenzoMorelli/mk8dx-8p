# Step 7b – "Ghosts" in menu views 4..7: static analysis of the per-view drawing path

Date: 4 Nov 2026. Static analysis only (`../img/main.bin`, `../img/main.ann.asm`, `src/program/main.cpp`); Eden and GDB not used.
Verification: `step7b_data/ghost_verify.py` → `step7b_data/ghost_verify.txt`, **64 OK, 0 FAIL**.
Labels: **[VERIFIED]** = instructions cited and checked by the script; **[HYPOTHESIS]** = to be measured (§5).

Symptom (from Eden, given by the caller): in the cell of view k (k = 4..7) the right model of view k appears **and** the content of
view k−1 (KartUnit k−1 + pedestal + coin), with the projection shift of view k−1 (mirrored).
If the layer of view 4 is turned off, the ghost in cell 4 disappears. The per-shape view masks are already correct.

---

## 0. Verdict

1. **There is no "v−1" index in the code [VERIFIED, negative result].** In the whole path Layer3D → renderer R →
   per-view lists → ModelObj, every per-view access uses the index of the view itself (`layer+0x1088`, then `V+0x8`).
   Out of bounds has a single behaviour: `cmp count,v; csel entry_v, entry_0` → **entry 0**, never v−1.
   All per-view arrays seen are sized with `R+0xf0` (= 8 with `RenderSceneCreateHook`).
2. **The symptom rules out an error in the lists or the masks [VERIFIED, reasoning on the data].**
   - All menu models are in the same point of the world (step7b_plan §1.3).
   - If KartUnit k−1 entered the list of view k, it would be drawn with the camera and the shift of view k.
     So it would end up **exactly on top** of the model of P(k+1), not mirrored.
   - The shift of view k−1 means that in that cell **the image of view k−1** arrives, with its camera and projection uniform buffer.
     Its objects do not arrive inside view k.
3. **"k−1" coincides with the view drawn right before on the GPU, not with an index.**
   - The GPU segments are ordered by increasing id [step6b].
   - With `order8::Rank`, the 3D layer Sub4 (slot 14) has rank 6, right after 3D Sub3 (slot 5, rank 5); Sub5..7 follow in a row.
   - The GPU predecessor of view 4 is therefore view 3, that of 5 is 4, etc.
   - It also explains the race: there every view is an opaque full-screen image (sky + terrain) and covers any residue.
   - In the menu instead the 3D view is transparent above the 2D, so the residue stays visible.
4. **Cause: [strong HYPOTHESIS]** residual content, in the drawing path of view k, of the image of the view drawn before.
   There are two possible ways:
   - **H1**: a render target or a shared texture not cleaned for the extra views;
   - **H2**: a composition or post-effect pass that, for views 4..7, reads the region or the buffer of the previous view.
   - [VERIFIED] All views use the **same two global textures** `[*GOT 0x12fbe60]+0x38` / `+0xd0` (§3, 0x6f7e5c..0x6f7e6c).
   - I did not find *where* the cleaning or the region differ between views 0..3 and 4..7.
   - What static analysis does not distinguish between Sub and extra is listed in §2.4. The measurements of §5 settle the question in one session.

---

## 1. The drawing path of a view [VERIFIED]

- Layer job **0x683ecc**(display, ctx, layer, id), already hooked by `LayerDrawJobHook`:
  - opens a segment with the base id;
  - calls Layer::calc (vt+0x40 = 0x68c9ac);
  - then `0x683c5c(..., id+1)` (0x684014): one segment per step, with id = id+1+step (0x683d6c).
  - The segments are allocated with an atomic counter (0x685000 `ldxr`). The id serves **only** as a sort key
    (segment+0x160, 0x6850c4): two layers never share a segment.
- Layer3D: **11 steps** (vt+0x20 = 0x68d6f8 `mov w0,#0xb`). The names are in the table 0x12b5070, read vt+0x28 = 0x68d3dc:
  CalcView, CalcGPU, BG, Opa(Debug), Opa, Xlu, Xlu(Debug), PostEffect, DebugInfo, FinalImage, Text(Debug).
- Dispatch **0x68d1d8**: `cmp type,#9` (0x68d218), then a jump from a table. All steps pass `(s8)layer+0x1088` to the renderer R:

  | step | call | site |
  |---|---|---|
  | CalcView | 0x6ad7cc(R, ctx, v, camera/RT) | 0x68d268 / 0x68d27c |
  | CalcGPU | 0x6ad91c(R, v) | 0x68d284 |
  | BG | 0x6ada00(R, ctx, v) | 0x68d2f8 |
  | Opa | 0x6adb80 | 0x68d314 |
  | Xlu | 0x6ae898 | 0x68d330 |
  | PostEffect | 0x6af458 | 0x68d2b0 |
  | FinalImage | 0x6af7f8 | 0x68d2c4 |

- In every step: `V = R+0xf8 + v*0x3e0` with clamp on view 0 (0x6ad7f4 `smaddl`, 0x6ad7f8 `cmp`, 0x6ad7fc `csel`).
  - The sub-calls use `V+0x8`, that is the view itself (e.g. BG 0x6ada50 `umaddl` with `V+0x8`).
  - `V+0x8 = i` is written only once at creation (0x6bca74).

## 2. What already scales to 8 (candidates ruled out) [VERIFIED]

### 2.1 Per-view structures of R
- `R+0xf0` = n views from `arg[0]` (0x6aa78c); each view is initialised by 0x6bc9d8 (call at 0x6aa7c0).
- The **26 drawing queues** are allocated *inside* the view (0x6a1a3c, alloc at 0x6a1a68). Camera and projection go into the queue
  of the view (0x6a1b94: viewMtx + `0xc9e54(queue+0x30, proj)` + frustum 0x677d48).
- Per-view calc **0x6ab60c**:
  - for each active view it calls 0x6bcd30 (0x6aba34), which reactivates the view only if `layer+0x82` is on (0x6bcdac);
  - camera and projection come from the **layer of the view** (`V+0x390`), through 0x665090 → `layer+0x68` and 0x6650cc → `layer+0x70`
    (0x6abc18..0x6abc70).
- **Main view** `R+0x5d1d`: the first active view. Another one is taken only with `layer+0x1089` bit0, which is 0 for all
  (0x6aba68 / 0x6aba7c / 0x6aba8c).
  - Only it receives `V+0x388 |= 4` (0x6abd68) and the extra BG steps (0x6adad0 `tbz #2`). It is view 0: it has nothing to do with k−1.

### 2.2 Draw lists (DLM)
- Per-frame reset 0x721504 (0x6ab9b4). Entry n is taken in 0x721524:
  - `entry+0 = V+0x8` (0x721580);
  - `entry+2 = 1<<V+0x8` (0x721588 / 0x72158c);
  - the queues of the entry point to the queues of V; `V+0x38a = n` (0x6abcd8).
- The per-model fill uses `model+0x60 + v*0x58` with v = `entry+0` (step2_crash8v §1): always the true view.

### 2.3 Subsystem `R+0x4218` (entries of 0x3d68 per view: G-buffer/view uniform)
- Created with `[arg]` = n views (0x6b3274 / 0x6b3278); `count = n` (0x6f7cbc). Out of bounds would go to entry 0.
- Uniform block `entry+0x3ce8`:
  - entries i>0 copy **only the layout** of entry 0 (0x6f7d3c → 0x635554, which copies +0x8/+0x1c/+0x20);
  - each entry allocates **its own** buffer (0x6f7db4 → 0x635598).
  - So no camera/projection uniform with 4 entries.
- **True sharing:** 0x6f7e24(obj, v) binds the render buffers of entry v (+0xd78, +0xf40, +0x1c90, +0x1e58, +0x2ba8, +0x2d70)
  to the **same two global textures** `[*0x12fbe60]+0x38` and `+0xd0` (0x6f7e5c..0x6f7e6c).
  - All views draw in sequence into the same colour and depth textures, each in its own viewport.
  - Viewport: layer rect `+0x50..+0x5c`, copied from `+0x30` in 0x665f20..0x665f3c, then into `entry+0x38..+0x44` at 0x6f7f74.
  - It is the point where a residue of the previous view can survive (H1), if cleaning or region do not cover the cell.

### 2.4 Layer 3D Sub0..3 versus extra layers
- The RLM creates the Subs like this (0x3ca4e8..0x3ca784):
  - `0x68d0e4` → registers (0x3ca504) → `layer+0x68` = shared camera `mgr+0x1d8`, `+0x70` = `mgr+0x238+i*0xc0` (0x3ca520) → disables.
  - **No other field.** The base ctor is identical for all: `+0xde4 = 0x120` (0x68c530), `+0x428 = 0` (0x68c4fc).
  - `+0x82` ("drawn on a display") is written per frame by the layerSystem (0x667180), both for the Subs and for the extras.
- Real differences: slot (2..5 versus 14..17), priority (142 versus 140), remapped job id, `+0x1088` (0..3 versus 4..7),
  own camera/projection objects (`proto::cam/proj`, copied every frame from those of Sub0 in `m3d8::MenuFrame`).
  - In the diag log (eden_log_7b6) `+0x1070..+0x108c` are equal except `+0x1088`.
- **[HYPOTHESIS]** I did not find in the binary a per-layer or per-view cleaning that depends on one of these fields. It must be measured (§5, D1).

### 2.5 Other per-view data checked
- Groups `R+0x4230` (0x410 B): clamp on entry 0 (0x6aba00..0x6aba18; also 0xafed58..0xafed64).
- FinalImage saves the "previous frame" matrix per view (0x6af8d4: `V+0x398 +0x88 → +0xb8`). It is per view, not shared.
- The temporary pool objects (0x64ae4c / 0x64b024) in the renderer are only in class 0x675xxx: entries `R+0x2258` of 0x17c8,
  allocated with a count passed by the constructor (0x6d4e08 / 0x6d53a4).
  - [HYPOTHESIS] The count is n views, like the other subsystems of R; I did not trace the caller.

## 3. Why exactly k−1: GPU order [VERIFIED for the order, HYPOTHESIS for the mechanism]
- `order8::Rank` (main.cpp): slots 2..5 → 2..5, **14..17 → 6..9**, 6..9 → 10..13, …
- The segments are executed by increasing id, so the GPU order is Sub0, Sub1, Sub2, Sub3, extra4, extra5, extra6, extra7.
- All use the same global textures (§2.3). The "k−1" of the symptom is the predecessor in this order.
- Views 1..3 do not show the ghost of 0..2: something (cleaning or region) works for the Subs and not for the extras.
  - Or (H2) the composition or post-effect step of the extra views reads the wrong region or buffer.

## 4. Proposed fix

There is no index or "4" limit to fix. The fix depends on a single measurement (§5, T1 + D1). Recommended order:

1. **T1 – order inversion** (no binary patch, 1 line in `order8::Rank`):
   - set `slot 14..17 → 9,8,7,6` (Sub4 last);
   - with H1 or H2, the ghost in cell 4 becomes view 5 and the one in cell 7 becomes view 3;
   - if it stays k−1 by index, the order hypothesis falls and the problem is in the view data (then D2).
2. **D1 – per-view state diff** (diagnostic trampoline, log only):
   - **0x6f7f2c** (per-view entry setup in CalcView), original word **`d10343ff`** (`sub sp,sp,#0xd0`), signature
     `(obj=R+0x4218, v, rect*, rt*, w4, w5, x6)`;
   - after `Orig`, for v = 3 and 4 once every 300 frames, log:
     - of the entry `[obj+0x10] + v*0x3d68`: `+0x0`, `+0x4`, `+0x8`, `+0x18..+0x28`, `+0x30..+0x4c`, `+0x5b0/+0x5b4`, `+0x3cd8/+0x3cdc`;
     - the arguments w4/w5 and `[x3+0x20]` (render target);
     - of V (`R+0xf8+v*0x3e0`): `+0x388..+0x38a`, `+0x3c8..+0x3d8`.
   - Together, a dump of `sub[3]` and `proto::layer[0]` (0x1090 B, non-pointer fields): `+0x78..+0x9c`, `+0x1f0`, `+0x208`,
     `+0x428`, `+0xde4`, `+0xc10`.
3. **Fix, depending on the outcome:**
   - **D1 finds a different flag or field between v = 3 and v = 4** (cleaning, `entry+0x0` bit0/bit6 from 0x6f8178..0x6f81b0, region):
     copy it for views 4..7.
     - If it is a layer field: in `proto::Create` / `m3d8::MenuFrame` copy the field of `sub[0]` onto `proto::layer[j]`, as is already done for
       the 2D layers (`+0xde4`, `+0x83`).
     - If it is a field of the entry or of V: trampoline above (`d10343ff`) that sets it after `Orig`.
     - Low risk: no new jumps in the binary, only data.
   - **D1 finds no CPU differences** (H2 GPU side): move on to the D2/D3 measurements on BG (**0x6ada00**, `a9bd57f6`) and FinalImage
     (**0x6af7f8**, `a9bd57f6`).

**Possible provisional mitigation [HYPOTHESIS]**: check that `m3d8::Cell` does not produce extra cells that *touch* those of the Subs.
With 640×160 cells at step 160 the rows are adjacent (y1 of row r = y0 of row r−1). If a composition or post-effect step
samples beyond the edge (filters, bloom), the row above is seen. Quick test: reduce the height of cells 4..7 by 2 px. This, however, would
only explain the colour of the edge, not a whole model: keep it only if D1 shows overlapping rects.

## 5. Runtime measurements (log; GDB only for D3)

| # | measurement | outcome H1/H2 (GPU order) | outcome "per-view data" |
|---|---|---|---|
| T1 | `Rank(14..17) = 9,8,7,6` | ghost in P5's cell (view 4) = P6, in P8's cell = P4 | unchanged (P5's cell = ghost P4, etc.) |
| T2 | turn off **only Sub3** (0x6651a8(sub[3], 0), extras on) | cell 4: ghost = P3 (view 2, now the predecessor) | the ghost in cell 4 disappears |
| T3 | view 3 without KartUnit3 (bit 3 off) | the ghost in cell 4 loses the kart, pedestal and coin remain | same (confirmation test, does not discriminate) |
| D1 | diff entry/V/layer v = 3 versus v = 4 (§4.2) | the different field is the fix | — |
| D2 | log in BG/FinalImage (0x6ada00 / 0x6af7f8): v, `V+0x388`, `[V+0x18]+0x264`, rect | which step still sees the data of v−1 | — |
| D3 | GDB: write watchpoint on `entry(4)+0x30..+0x4c` and on `[*0x12fbe60]+0x38` during a frame | who rewrites the region | — |

T1 and T2 are enough to choose between "GPU order" and "index". D1 gives the field to copy.

## 6. Files
- `step7b_data/ghost_verify.py` / `.txt`: 64 checks, including the words of the 3 diagnostic hook points
  (0x6f7f2c `d10343ff`, 0x6ada00 `a9bd57f6`, 0x6af7f8 `a9bd57f6`) and the table of the Layer3D step names.
