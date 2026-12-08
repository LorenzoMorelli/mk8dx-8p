# Step 7c – empty cell as in the original 3P: spectator camera and no HUD (static analysis, main 4.0.1)

Offsets = decompressed main 4.0.1 (`img/main.bin`, `img/main.ann.asm`). Disassembly only, no execution.
[V] = read in the disassembly; [H] = hypothesis/deduction.

## Summary
- The fourth cell of the 3P comes from **loop 2 of SceneInitRace** (0x7e7898..0x7e7904): if the split slots (4) are
  more than the filled viewports (3), it adds a viewport `{slot 3, active 1, type 2, kart 0}` [V].
- **Type 2 is read by the "camera controller" manager** (`sys+0x248`, vtable 0x11b8da0, 0xb8 B, ctor 0xcef7c):
  it has **4 controllers** (class vtable 0x11b8d40, 0x190 B, ctor 0xcc834(obj, vp), `obj+8 = vp`). The method 0xcf224
  (vt+0xd8) puts into **mode 1** (sub-camera `obj+0x118`, the spectator "TV" camera) every controller whose viewport
  has type 2. The controller computes its own camera and **pushes it into the director** (0xce29c → 0xc9074, type 2 node,
  prio 20, vp = obj+8) and **itself writes `RLM slot[vp]+0x1b = 1`** [V].
- **HUD**: 0x406870 registers RaceView/RaceViewFront only for **type 1** viewports (`0x406ce8 ldr w8,[x22,#8]; cmp #1;
  b.ne skip`): the spectator cell has the 2D layer Sub3 active but no page [V]. The Lakitu is also created only
  for type 1 (0x7e9d84) [V].
- **Recommendation**: (a) fifth controller for vp4 + type 2 vp4 in the Scene (like loop 2) + blocking the push into the
  director for vp ≥ 4. The mod copies the camera computed by controller 4 into the empty cell. The HUD is avoided
  as the game does: no borrowed page for the empty cell. Patch: 1 word (0xcf040), 2 trampolines (0xce29c,
  0xce35c), 1 optional trampoline on the ctor (0xcc834) to get the pointer. On top of this come three changes
  to main.cpp (Scene, PerFrame, RacePagesSetupHook).

## 1. How the type 2 viewport comes about (SceneInitRace 0x7e76b8)
- Loop 1 (0x7e77e4..0x7e7878) fills one viewport per local. In the 3P vp0..2 = locals 0..2, type 1
  (`type = settings[0x44+d*0x1c] != 0 ? 2 : 1`, 0x7e7838/0x7e7840) [V].
- `w28` = split slots: 4 with n' > 2 (0x7e7760..0x7e776c). After loop 1, `cmp w28, w26; b.gt 0x7e7898`
  (0x7e7880): if the slots are more than the filled viewports, **loop 2** starts [V]:
*(game disassembly excerpt removed)*
  In the 3P: j = 0 → vp3 = {slot 3, active 1, type 2, loc buf[0]=0, kart 0}, exactly the dump [V]. With mode
  (settings+8) == 2 the extra viewport would be **type 1**, i.e. a normal view of kart 0 [V]. What mode 2 is
  is not known [H]: in a VS race it is 4 (log), in battle 3.
- 0x7e7af8: `+0xb0[clamp4(slot)] = vp` → in the 3P `+0xb0[3] = 3` (0x7e7b88..0x7e7b98); then `+0xc0[kart] |= 1<<vp` for
  active|2 == 3 → `+0xc0[0] |= 8` [V].
- **Who writes slot[3]+0x1b in the RLM.** There are two writers [V]:
  1. **RLM sync 0x3cbd94**. For i = 0..3 (0x3cbea4..0x3cbf90) it does `slot[i]+0 = Scene+0xb0[i]` (0x3cbeac), then
     from the viewport's active it derives +0x18/+0x19/+0x1a (0x3cbf4c..0x3cbf58: active 1 → 1,1,0; 2 → 0,1,0; 3 → 1,1,1) and
     **`+0x1b = (vp.type == 2)`** (0x3cbf3c `ldr w15,[vp,#0x44]; cmp #2; cset` → 0x3cbf5c `strb w15,[x14,#0x9d7]`).
  2. **Camera controller**: 0xce340 `strb 1,[rlm + clamp4(obj+8)*0x20 + 0x9d7]` on attach, 0xce3d0 `strb 0`
     on detach.
- The only reader of `+0x1b` is 0x3ce490 (in 0x3ce258, also called after attach/detach): for an auxiliary layer
  (`mgr+0x1b8`, cell `mgr+0xbec % 4`) it chooses the rect table `mgr+0xa38` if +0x1b, otherwise `mgr+0xb08`
  [V mechanics, H meaning: cosmetic]. The 3D layer of the cell takes the camera from the director, not from +0x1b.

## 2. Who reads the type and what changes
### 2.1 Camera [V unless indicated]
- **Manager** (`CamCtrlMgr`): 0xb8 B, created in 0x398ee0..0x398ee8 and saved in `sys+0x248`, next to the Lakitu
  manager (`sys+0x240`). The init 0xcefb4 (vt+0x20) does:
  - `0x5fb2a4(mgr+0x38, 4, 0, 8)`, i.e. an **array of 4 pointers** created at **0xcf040 `orr w1, wzr, #0x4`
    (0x321e03e1)**;
  - then a loop `i < mgr+0x3c` (capacity) with `0xcc834(alloc 0x190, i)` (0xcf060..0xcf0a4).
  - State: +0x38 count, +0x3c cap, +0x40 ptr; +0x88 array of per-kart objects (settings+0x180); +0xac forced mode
    (-1 = none; 0xcf8f4 sets it to 3); +0xb0/+0xb4 flags.
- **Per-viewport controller** (vtable 0x11b8d40; vt[0] at 0x11b8d50): ctor 0xcc834 → base 0x7d24ec, `obj+8 = vp`.
  - `obj+0x10` is the **camera descriptor** pushed into the director: +0x8 type 0 = "external camera",
    +0x10 → `obj+0x20` = LookAt camera (`obj+0x30`), +0x18 → `obj+0x28` = projection (0xc0 B, 0x61bd1c).
  - `obj+0xe0` contains 9 sub-cameras (index = mode): [0] 0x70 B (0x7d01bc), **[1] `obj+0x118` 0x140 B (0x7d9950) =
    spectator**, [2] `obj+0x120` (0x7d50bc), [3] `obj+0x130`, [4] `obj+0x128`, [5] `obj+0x138`, [6] `obj+0x140`,
    [7] `obj+0x148`, [8] `obj+0x150`.
  - Fields: +0xe8 mode, +0xf0 followed kart, +0xf5 valid kart, +0xf7 attached to the director.
  - vt+0x20 = 0xcce64 per frame (exits immediately if `+0xe8 == 0`, 0xcce84); vt+0x28 = **0xce29c attach**;
    vt+0x30 = **0xce35c detach**; vt+0x48 = 0xcdff4 kart choice.
- **Reading the type: 0xcf224** (vt+0xd8 of the manager, called from 0xcf0b8 = vt+0x28 after the restart). For each
  controller c (`i < mgr+0x38`):
  ```
  e = Scene+0x38 + clamp5(c+8)*0x18                       (0xcf274..0xcf284 / 0xcf348..0xcf358)
  c+0xf0 = (e.active|2)==3 ? e.kart : -1 ; c+0xf5 = kart>=0 (0xcf2b4/0xcf2b8)
  if active and kart>=0:
     forced mode (mgr+0xac >= 0): 0xcd4c0(c, type==2 ? &1 : &mgr+0xac, 0, 0, 1)      (0xcf2dc..0xcf30c)
     otherwise: type==2 and c+0xe8==0 -> 0xcd4c0(c,&1,0,0,1), mgr+0xb4=1               (0xcf3b8..0xcf3dc)
                type!=2 and c+0xe8!=0 -> 0xcd4c0(c,&0,0,0,1), mgr+0xb4=0               (0xcf3e4..0xcf400)
  ```
- **Mode change 0xcd4c0**. Detaches the old sub-camera (vt+0x18). If the new mode is 0 it calls 0x7d3164, which
  detaches from the director if +0xf7 (vt+0x30). Then `+0xe8 = mode` and activates the new sub-camera (0x7d022c, vt+0x10).
- **Attach**. Per frame 0xcce64 → ... → 0xcd4a4 → 0x7d2764. This copies the output of the sub-camera into the controller's
  camera: 0x7d2928 writes `obj+0x68..0x97` (= camera+0x38: pos/at/up) and 0x7d2944 `setFovy(obj+0x28, ...)`. Then
  **0x7d2958: if !+0xf7 → +0xf7 = 1 and vt+0x28**.
- **0xce29c (attach)**:
  - `0xc9074(director, vp=obj+8, desc=obj+0x10, &type 2, prio 0x14)` at 0xce318; 0xc9074 clamps `vp>=4 → 0`
    (0xc9090);
  - `strb 1, [rlm + clamp4(vp)*0x20 + 0x9d7]` (0xce340);
  - `0x3ce258(rlm)`.
- **0xce35c (detach)**: `0xc8e68(director, vp, desc)` (REMOVE, clamp at 0xc8e98), `str xzr,[obj,#0xe8]`,
  `strb 0, slot+0x1b`, 0x3ce258, then `0x19d3e8(x, 0, vp)` for every element of the list +0x170/+0x178.
- **Followed kart / framing change**. In 0xcce64, if `+0xf4` and the timer `[obj+0x98]+0xd0 >= 1.0`, it calls
  vt+0x48 = 0xcdff4(c, 1). This chooses the kart to follow: first kart k < settings+0x180 with
  `[[sys4+0x218]+0x68][k]+0x40 == 0`, comparison with `+0xf0`, distance threshold at 0xed599c; then `+0xf0` and `+0xf5`
  (0xce26c/0xce270). Mechanics [V], meaning of the fields (standings/finished) [H]. The initial kart is
  `vp.kart` = 0 [V].
- **From the director to the layer**:
  - the director, for the head of desc type 0, sets `dir+0x60[vp] = desc+0x10` (camera) and
    `dir+0x68[vp] = desc+0x18` (projection) (0xc8d58..0xc8d7c, clamp 4);
  - the RLM 0x3cc284 does `sub[i]+0x68 = mgr+0x958[vp clamp4]` (or `mgr+0x1d8`);
  - that `mgr+0x958` is the array pointed to by `dir+0x60` is [H].
- **No type check in the director**. The bind 0xc89cc still binds to vp3 the descriptor of kart 0 (type 1,
  prio 10), but the controller node (prio 20) sits on top [V priority; stack order strong H, consistent with the intro].

### 2.2 HUD [V]
- 0x406870, loop over the 5 viewports from 0x406cb8:
  - `0x406cbc +0x10 locSlot < 0 → skip`;
  - `0x406cc4 active|2 != 3 → skip`;
  - `0x406cdc slot > 3 → skip`;
  - **`0x406ce8 ldr w8,[x22,#0x8]` (type) `0x406cec cmp w8,#1; 0x406cf0 b.ne 0x406dd0` → skip**.
- For type 2 therefore **neither RaceView (0x65+slot) nor RaceViewFront (0x6a+slot) are registered**. The 2D layer Sub3 stays
  on from the RLM (active 1 → +0x18 = 1) but without a page, hence empty.
- The Race page creates the 5 per-viewport objects anyway (0x5326dc, 0x53284c..0x53294c, without a type check):
  there is no need to avoid them.

### 2.3 Other
- Lakitu: created only for vp 0..3 with type 1 (0x7e9d84 `ldr w8,[x0,#0x44]; cmp #1`) → no Lakitu in the spectator
  cell [V].
- RLM: +0x1b (above); +0x18..+0x1a like an active player viewport [V].
- Audio/listeners: no reader of the type found outside the sites above; not verified in depth [H].

## 3. From the viewport camera to the 3D layer; options for a 5th-8th cell
Chain: controller(vp) `obj+0x10` → 0xc9074 stack `dir+0x70+vp*0xd0` → 0xc8b60/0xc8d1c head → `dir+0x60/0x68[vp]` →
RLM 0x3cc218 `sub[slot]+0x68/+0x70`. All with clamp 4 (0xc9090, 0xc8e98, 0xc8d64, 0x3cc284, 0xce338, 0xce3c4) [V].
The director has 4 stacks (`dir+0x70..+0x3af`, then `+0x3b0` nodes and `+0x3d0` kart descriptors), so it has no room for
a vp4. But **the spectator camera is computed by the controller itself** (0x7d2928/0x7d2944, before the attach), not by the
director. A fifth controller therefore produces the camera without touching the director.

### (a) Fifth controller for vp4, type 2 vp4 in the Scene (recommended, maximum fidelity)
- **P1 (word)** 0xcf040: `0x321e03e1` (`orr w1, wzr, #4`) → **`0x528000a1`** (`mov w1, #5`).
  - The loop 0xcf064 creates 5 controllers (`obj+8` = 0..4). cf224, 0x7d4b84 (update: vt+0x20 on all) and
    0xcf9c8/0xcf9f8/0xcfa2c use `count`/`cap` → no other limit [V].
  - With 1-4 players vp4 is inactive: c4 stays in mode 0 and 0xcce64 exits immediately [V]. It is the same case as the controllers
    1..3 in the original 1P.
- **P2 (trampoline)** 0xce29c (first word `0xf81c0ff7`): `if (*(int32_t*)(o+8) >= 4) return;` (no push into vp0,
  no `slot[0]+0x1b`). +0xf7 is already 1 (0x7d2964), so it is not called again every frame.
- **P3 (trampoline)** 0xce35c (first word `0xf81d0ff5`): for `vp >= 4` replicate without director/RLM:
  `*(uint64_t*)(o+0xe8) = 0;` then for i < `*(int32_t*)(o+0x170)`: `0x19d3e8((*(void***)(o+0x178))[i], 0, vp)`; finally
  `*(int32_t*)(o+0x170) = 0; return;`. Alternatively just call Orig: 0xc8e68 with vp clamped to 0 looks for the node of c4
  in the stack of vp0 and does not find it [H], but it zeroes `slot[0]+0x1b` (cosmetic, 0x3ce258).
- **P4 (Scene)** in `SceneInitRaceHook`, `split` branch, before `0x7e7af8`, with odd n (5 or 7):
  `vp[4] = { 4, -1, 1, *(int32_t*)(st+8) == 2 ? 1 : 2, Fn<int(*)(int)>(0x86e8e4)(0), 0 };`
  These are the values of loop 2 (kart min(0, n karts) = 0, locSlot buf[0], type from settings+8), with a single
  difference: **slot = -1**. With slot 4, 0x7e7af8 would do `+0xb0[clamp4(4)=0] = 4` and steal from P1 the
  slot→vp map. With slot -1 it skips it (0x7e7ba4..0x7e7bac) [V]. Side effects [V]:
  - `+0xc0[0] |= 0x10` ("visible kart" mask, analogous to `|= 8` of the 3P);
  - 0x406870: no page (type 2, and anyway slot > 3);
  - Lakitu: excluded (type 1 / vp 0..3);
  - RLM: does not see it (it only goes through +0xb0[0..3]).
- **Pointer to c4**: trampoline on 0xcc834 (first word `0xf81c0ff7`), after Orig `if (idx == 4) spect::ctrl = obj;`.
  Alternatively `(*(uint8_t***)(mgr+0x40))[4]` with `mgr = sys+0x248` [H: `sys` = `0x7e7434()+0x190[4]`]. Before
  use check vtable `== base+0x11b8d50` and `*(int32_t*)(o+8) == 4`.
- **Empty cell in PerFrame** (in place of RelCam/DescCam/KartCam for the cell with `4+j >= nLocal`):
  ```cpp
  static bool SpectCam(uint8_t* c, uint8_t* pj) {           /* camera computed by 0x7d2764 for controller 4 */
      uint8_t* o = spect::ctrl;
      if (!o || *(uintptr_t*)o != mk8dx::Base() + 0x11b8d50 || *(int32_t*)(o + 8) != 4 || *(int32_t*)(o + 0xe8) != 1) return false;
      uint8_t* c4 = *(uint8_t**)(o + 0x20); uint8_t* p4 = *(uint8_t**)(o + 0x28);   /* = o+0x30, projection 0x61bd1c */
      if (!c4 || !p4) return false;
      memcpy(c + 0x38, c4 + 0x38, 36);                       /* pos/at/up (0x7d2928 writes o+0x68 = c4+0x38) */
      mk8dx::Fn<void (*)(void*, float)>(0x61bdd0)(pj, *(float*)(p4 + 0xa0));
      mk8dx::Fn<UpdMtxFn>(0x619a08)(c, c + 8);                /* the director does not apply it: matrix recomputed here */
      return true;
  }
  ```
  If SpectCam fails (mode != 1, for example with settings+8 == 2), the current fallback DescCam(kart 0) coincides with
  what the game would do with an extra type 1 viewport.
- Risks:
  - an active vp4 never appears in retail [H]. The readers by index (b_vp_readers_class.txt: 0xc900c, 0x86e894,
    0x1093e4, ...) are "vp → kart" getters with clamp 5 and are called with indices ≤ 3 [H].
  - Controller 4 in the per-frame reads `rlm slot[clamp4(4)=0]+0x9c8` (0xcdae4..0xcdafc), i.e. the aspect of
    cell 0: with split 6/8 all the cells have the same size [V reading, H effect].
  - 0x76770 and 0x1088c8 (from 0xcec00 = vt+0x38) are limited by a count [V].
  - The intro case: c0 is pushed with prio 20 for the intro only through the methods that touch `ctrl[0]` (0xcf440, 0xcf640,
    0xcf710, 0xcf850, 0xcf948), so c4 is not involved [V].

### (a2) Like (a) but without vp4 in the Scene
P4 is replaced by a trampoline on 0xcf224 (first word `0xd10183ff`). After Orig, with odd n, the writes of cf224 for type 2
are replicated: `o+0xf0 = 0; o[0xf5] = 1; if (*(int32_t*)(o+0xe8) != 1) { int m = 1;
Fn(0xcd4c0)(o, &m, 0, 0, 1); }` (same arguments as 0xcf3c4..0xcf3d8). The Scene stays intact (no +0xc0 bit,
no unknown readers). It is less "original flow" (type 2 does not go through the Scene). To be used if an active vp4 causes
problems.

### (b) Extend the director to 5 stacks
Not worthwhile. The object has a fixed layout (stacks at +0x70 for 4 × 0xd0, right before +0x3b0/+0x3d0), with clamp 4 in
0xc89cc/0xc8b2c/0xc8d64/0xc8e98/0xc9090 and `mgr+0x958[4]` in the RLM. Moreover the mod does not need the director for the
extra cells: the layers are its own.

### (c) Spectator on vp3 (Sub3 moved into the empty cell) and local 3 on an extra cell
It is the literal copy of the 3P (vp3 type 2, slot 3, `+0xb0[3] = 3`), but **not recommended**:
- `+0xb0[3] = 3` makes local 3 (P4) point to the spectator viewport. The 43 readers via +0xb0 (0x86eb1c/0x86eb84,
  fade, `N_ItemCount_All_00`, ...) would attribute the effects of P4 to kart 0.
- P4 would lose RaceView3 (0x406cec), Lakitu and the director bind.
- A fifth borrowed page would be needed.
- Setting the slot of vp3 to -1 would turn off slot[3] in the RLM, so Sub3 without a camera.

### (d) Spectator computed by the mod (follows the first in the standings)
Not faithful: discarded.

## 4. HUD of the empty cell: the original mechanism
The game **does not create the page**: 0x406cec skips the type 2 viewport and the 2D layer of the cell stays on but empty.
In the mod:
- `RacePagesSetupHook`: register the borrowed pages only for the real locals,
  `for (j = 0; j < view8::nLocal - 4 && j < 4; j++)` instead of `split - 4`. It is the equivalent of the `cmp #1` of
  0x406cec for the extra type 2 entry.
- PerFrame, H2 opening (`for j < Used()` with `kIds[j]` and `0x8b21dc`): same limit `j < nLocal - 4`.
- `AddVpObjects` can stay at `split - 4`: the game creates the 5 objects anyway. For consistency
  `hud8::extraVp[nLocal-4] = { 5+j, -1, 1, 2, 0x86e8e4(0), 0 }` (today it is zero / `kartOf[7] = 0`).
- `hud8::layer2d[j]` of the empty cell can stay on (like 2D Sub3 in the 3P) without a page, or be turned off:
  no visible difference [H].

## Recommended plan (option a)
| # | site | type | original word | change |
|---|---|---|---|---|
| P1 | 0xcf040 | patch | 0x321e03e1 `orr w1,wzr,#4` | 0x528000a1 `mov w1,#5` (5 controllers) |
| P2 | 0xce29c | trampoline | 0xf81c0ff7 | vp ≥ 4 → return (no 0xc9074 / +0x1b) |
| P3 | 0xce35c | trampoline | 0xf81d0ff5 | vp ≥ 4 → only `+0xe8 = 0` and list +0x170 (no 0xc8e68 / +0x1b) |
| P4 | SceneInitRaceHook (0x7e76b8, 0xd10283ff already hooked) | mod code | – | odd n: `vp[4] = {4,-1,1,type,0x86e8e4(0),0}` before 0x7e7af8 |
| P5 | 0xcc834 | trampoline | 0xf81c0ff7 | saves `obj` if `idx == 4` (pointer to c4) |
| P6 | proto::PerFrame | mod code | – | cell `4+j >= nLocal`: `SpectCam` (fallback DescCam(0)), no RelCam |
| P7 | RacePagesSetupHook + H2 opening | mod code | – | pages only for `j < nLocal-4` |

Verification in Eden:
- log `+0xe8` of c4 = 1 and `+0xf0` after cf224;
- watchpoint on `rlm+0x9d7` (must stay 0 for slot 0);
- director stack vp0 (`dir+0x80` count unchanged compared with 6P/8P);
- empty cell without coins/position.

## Uncertain points
- Order SceneInitRace → 0xcf224 at the start of the race: taken as good because the original 3P depends on it [H].
- RLM `mgr+0x958` = array `dir+0x60` [H]; not needed by the plan (the mod copies from the controller).
- Layout of the controller camera: pos/at/up at camera+0x38/+0x44/+0x50 as for the other LookAtCameras. 0x7d2928
  writes 0x30 bytes from camera+0x38 and the last 12 are not identified [strong H].
- Meaning of settings+8 == 2 (type 1 for the extra viewport) and of the fields read by 0xcdff4 [H].
- An active vp4 is never used in retail: any readers by index with clamp 4 → 0 not yet examined one by
  one (list in step6_data/b_vp_readers_class.txt). In case of problems switch to (a2).
- 0x3ce258 / tables `mgr+0xa38` and `mgr+0xb08` for +0x1b: meaning of the layer `mgr+0x1b8` not identified
  (cosmetic) [H].

## Plan to implement (presented to the user on 4 Nov 2026 evening, to be resumed in the next session)
Coordinator's check on the binary: 0xcf040 `321e03e1` = capacity (4) of the PtrArray of the controllers at manager+0x38; the loop
0xcf05c..0xcf0a4 creates `[+0x3c]` controllers (0x190 B, ctor 0xcc834(obj, i)); first words 0xce29c `f81c0ff7`, 0xce35c `f81d0ff5`,
0xcc834 `f81c0ff7`, 0xcf224 `d10183ff`; 0x406cec `cmp w8,#1` (viewport type) before the registration of the HUD pages. [V]

| # | where | what |
|---|---|---|
| P1 | 0xcf040 | `321e03e1` (orr w1,wzr,#4) -> `528000a1` (mov w1,#5): 5 camera controllers; with 1-4P the fifth stays in mode 0 |
| P2 | trampoline 0xce29c | controller with vp >= 4: no push into the director (clamp 4 -> 0 would put it on the vp0 stack) |
| P3 | trampoline 0xce35c | vp >= 4: only `+0xe8 = 0` and cleaning of the list +0x170, without director/RLM |
| P4 | SceneInitRaceHook | with 5 or 7 locals: `vp[4] = {4, -1, 1, type, 0x86e8e4(0), 0}` before 0x7e7af8 (slot -1: with 4 it would write +0xb0[0] = 4 taking the viewport away from P1); type as loop 2 (2, or 1 if settings+8 == 2) |
| P5 | ctor trampoline 0xcc834 | saves the pointer to the controller with index 4 |
| P6 | proto::PerFrame | empty cell (index nLocal..split-1): camera copied from controller 4 (`*(c4+0x20)+0x38` pos/at/up, `*(c4+0x28)+0xa0` fovy, then 0x619a08); fallback DescCam(kart 0) |
| P7 | RacePagesSetupHook and openings of the borrowed pages | `j < nLocal-4` instead of `split-4` (equivalent of 0x406cec): no HUD/small box in the empty cell; same criterion for the extra Lakitus (today in the 7P the Lakitu of P1 appears in cell 8 and is missing in cell 1) |

Verification in Eden: log of the mode of controller 4 (+0xe8 = 1), RLM slot[0]+0x1b always 0 (watchpoint on rlm+0x9d7 if needed), stack of vp0
unchanged; 7 and 5 player race (empty cell = panoramic camera, no HUD, Lakitu 1-7 correct), then 3P/4P unchanged (regression).
More cautious alternative if an active vp4 caused problems: (a2) trampoline on 0xcf224 that repeats for controller 4 the writes
of type 2 without touching the Scene.

## Result in Eden (4 Nov 2026 evening, Ryzen Z2 Extreme PC) [VERIFIED]
P1-P7 implemented (src/program/main.cpp: namespace `spect`, CamCtrlCtorHook 0xcc834, CamCtrlAttachHook 0xce29c, CamCtrlDetachHook
0xce35c, patch 0xcf040, P4 in SceneInitRaceHook, SpectCam in proto::PerFrame, `hud8::Pages()` in RacePagesSetupHook / H2 opening /
LakituAssignHook). In addition: `kartOf[i >= n] = -1` and 0x86eb84/0x86eb1c return -1 for the non-existent local slots (like the
original for slot > 3): before, `kartOf[7]` stayed 0 and LakituAssignHook moved the Lakitu of P1 into cell 8.
- **Correction of the plan (measured)**: obj+0x68..0x97 is NOT pos/at/up but the **3x4 view matrix** (rows R|t) written by
  0x7d2928..0x7d2938 after 0xc9e54; measured in all controllers, also controller 3 of the original 3P (row 0 = (-1,0,0,tx)).
  `*(obj+0x20) = obj+0x30`. SpectCam derives eye = -R^T t, at = eye - row 2, up = row 1 (like RelCam) + fovy from
  `*(obj+0x28)+0xa0`. With the reading as pos/at/up the cell looked at the sky from near the origin.
- The camera controllers are recreated at every race (and at startup): the pointer is updated from the ctor.
- Measurements (diag on 0xcce64, then removed): original 3P c3 mode 1, followed kart 11/10 (changes); 7P c4 mode 1, matrix that changes.
- Verified on video: 7P cell 8 and 5P cell 6 with TV framing that follows the karts, no HUD, no Lakitu; Lakitu 1-7 / 1-5
  in their own cells. Regression 3P (fourth cell like the original), 4P, 1P without errors; 2P does not appear in the log.
- Green tint on all 3D views (and black fragments once in the 3P) with `use_asynchronous_shaders=true` (not the default):
  with the default (false) they disappear with the same build. **But according to the user without the mod the green does not appear even with
  asynchronous shaders: it is a regression of the mod (visible only with asynchronous shaders), OPEN.** Appeared with the first build in which the empty
  cell really drew the scene from the TV camera (SpectCam correct); the static analysis of the controller (subagent) finds no per-view
  writes in the light/exposure parameters: suspect on the render side (per-view data >= 4) or new pipelines of the TV camera.
- Open: in the 5P and 6P (3x2 grid) all the views shake (not dependent on the empty cell: also in the 6P).

## Bisection of the green with asynchronous shaders (5 Nov 2026) [VERIFIED in Eden: not reproducible]
All tests with `use_asynchronous_shaders=true`, race at Mario Kart Stadium: 6P and 8P (no empty cell), 7P with SpectCam off
(`MK8DX_SPECTOFF=1`, fallback to kart 0), 7P with SpectCam and per-frame measurement of the c4 matrix (0 anomalous frames: orthonormal rows,
finite values, valid fovy), 7P with an empty shader cache (old cache in `user/shader/0100152000022000.bak-20261105`), 7P without
ScreenFxFlagHook (`MK8DX_NO7CFIX=1`), 7P with the exact build of 4 Nov in which it had been seen (6d11dc6, worktree): **never green**.
Conclusion: it is not a reproducible regression of the mod; almost certainly a transient artefact of Eden's asynchronous compilation
in the first session on this PC (cache just created, new pipelines of the TV camera). The test switches
`MK8DX_SPECTOFF` and `MK8DX_NO7CFIX` stay in scripts/build.sh (default 0 = identical binary). Asynchronous shaders set back to false.

## Later corrections (4 Nov 2026 night) [VERIFIED in Eden]
- **Automatic kart choice**: 0x86ca80..0x86ca8c reads settings+0x184 (= number of locals; 8 in the menu) and with 3 calls
  `0x7d4c94(sys+0x228, 3)` (0x86cbc8 `orr w1,wzr,#3`) -> `ctrl[3]+0xf4 = 1` + vt+0x48: the spectator changes the followed kart.
  Inline hook 0x86ca88 (`cmp w8,#3`): with 5/7 the same call with index 4. Before, the empty cell always followed P1.
  The controller manager is `sys+0x228` (sys = 0x7e7434()+0x190[4]), not +0x248 as written above.
- **0xcdd18** (camera sphere: 0x19d3e8(actor, 1/0, vp) hides the nearby objects in the view vp): for controller 4 the view
  is that of the empty cell (nLocal), not 4 (= P5); same in the detach P3. **0x1088c8** (on-screen effects flag per view, csel
  on entry 0 = P1 with vp >= count): skipped for vp >= 4, only the count 0x108388 redone. From static analysis (subagent).
- **5P/6P shaking**: measured that the camera is stable (offset in the kart system continuous); it was the column edges at
  1280/3 = 426.67/853.33. Now the edges are rounded to even (426/854) in proto::Cell; 8P unchanged. Verified: shaking gone.
