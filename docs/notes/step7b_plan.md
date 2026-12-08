# Step 7b – 8 3D previews in the 8-player selection: verification of stages 0-2 and patch plan (static)

Date: 3 Nov 2026. Static analysis only: `src/` not modified, no build, Eden and GDB not used.

**Bases used**: `../img/main.bin`, `../img/main.ann.asm`; plans `step5b_plan_p7.md` §5 (staged plan), `p5`, `p4`; `STRUCTS.md`;
`src/program/main.cpp` (namespaces `proto`, `view8`, `p4`, `p5`); existing Eden logs (`report/step*_data/eden_log_*`) only for the scene types.

**Verification**: `step7b_data/p7b2_verify.py` → `step7b_data/p7b2_verify.txt`, **216 OK, 0 FAIL**. The script reads only `main.bin`:
- 4-byte words, recomputed `bl`/`b`, GOT pointers, strings;
- decoding of the 8 pose/camera presets: it emulates the instructions of 0x14a408 read from `main.bin`.

Labels: **[VERIFIED]** = instruction cited and checked by the script; **[HYPOTHESIS]** = to be measured in stage 0.

---

## 0. Verdict

**The 8 3D previews are feasible.** The blocker is not a per-model viewport that cannot be extended. The menu uses
**the same mechanism as the race split screen**, which the mod has already taken to 8 views in the race (steps 2/6):
- each preview is a **KartUnit** seen by its own **scene view** (3D Sub *k* layer) with its **own camera**;
- the previews are told apart by **per-view visibility masks**: each model has one bit per view (u16 in the shapes);
- **all karts and pedestals are in the same point of the world**, (−120, 0, −120);
- each view shows only its own kart, its own pedestal and its own camera, with a "projection shift" (lens shift) that moves the
  model into the quadrant.

**What is already there and also needed in the menu** (today it is active only with `rlm::sceneType == 3`):
- "Main" renderer with N views (0x6a8f10);
- g3d models with 8 views (0x69bb0c, already always active);
- 4 extra Layer3Ds with their own camera, projection and rect (`proto::layer[]`);
- link to the renderer (0x3cce58 → 0x68d4f4).

**What is missing: all local "4" limits, none structural.**

| limit | address | remedy |
|---|---|---|
| CameraDirector camera sources per view = 4 | 0xc8e98 `cmp w22,#4` | the mod computes the camera of views 4..7 from the menu-kart object's descriptor (+0x80), like `proto::DescCam` in the race |
| Scene viewports = 5; mask → view bit translation unrolled over 0..3 | 0x7e7bf8..0x7e7cc8, 0x16e2cc..0x16e3bc | the mod sets bits 4..7 directly with 0x113c88 |
| configuration of the menu-kart objects unrolled over 4 | 0x13e634..0x13e6f4 | trampoline 0x13e59c |
| preset table `{3,4,5,6}[slot]` | 0x14771c | inline 0x147738 |
| pedestal viewer with 4 entries, accessors without index check | 0x430ce0 | 6 trampolines |
| menu KartWork heap (**24.4 MiB**, not 36) | 0x13da10/0x13da24 | inline 0x13da28 |

**Cost/risk: 4-6 sessions, medium-high risk** (unchanged from p7 §5.4, but now the risks are identified):
- **R1 (high, blocks the start).** `0x8843a8(i)` waits **without limit** for the resources of descriptor *i* to be loaded. If
  8 KartUnits are forced with the `settings` descriptors 4..7 empty, the menu hangs. → T1 fills and then restores descriptors 4..7.
- **R2 (medium).** Memory: 8 KartUnits in the menu's KartWork heap, which today holds 4. → the heap is enlarged; to be measured.
- **R3 (medium).** Order and background of the extra views in the menu (colour clear, background 3D objects appearing in views 4..7) → stage 0.
- **R4 (low).** Viewer accessors called with slot 4..7: **memory corruption** (`smaddl` without a check). The T2 guards are mandatory
  from stage 1.

---

## 1. T0 – Reconnaissance

### 1.1 (a) KartDirector, init 0x13d778 [VERIFIED]
- **Count.**
  - `x20 = 0x86f7bc()` (settings A), 0x13d7ac/0x13d7b0.
  - `w8 = [x20+0x180]` (0x13d7b8 `b9418288`), then `str w8,[x19,#0xc0]` (0x13d7bc `b900c268`).
  - With `settings+8 == 5` the recalculation 0x86f074 counts **at most 4** descriptors: 0x86f078 `cmp w10,#5`, 0x86f098 `csel x10,x11(4),x10(12),eq`.
    This is why in the menu `+0xc0` = 4 even with 8 players.
  - Director flags, computed here: `+0xea = (mode == 5)` (0x13d878), `+0xe9 = ((mode|2) == 7)`, i.e. mode 5 or 7 (0x13d880..0x13d88c).
  - The KartUnit has the same formula in `+0x360` (0x16eca4..0x16ecb0), and it is the flag that makes the view masks apply (§1.2).
  - **[strong HYPOTHESIS]** menu = mode 5. To be confirmed with a log.
- **"KartWork" heap** (string 0xedcc30):
  - `w10 = 0x1864000` (0x13da10/14), `x11 = 0x2464000` (0x13da18);
  - `csel x0,x10,x11,ne` on `+0xe9` (0x13da24), then `0x605128` (0x13da50);
  - **in the menu (`+0xe9 = 1`) the heap is 0x1864000 = 24.4 MiB**. In the race it is 0x2464000 = 36.4 MiB for 12 karts. p7 §5.3 ("36 MB in the menu") must be corrected.
- **Array.**
  - `ldrsw x21,[x19,#0xc0]; lsl x9,x21,#3; bl 0x5fa9c0` (0x13da78..0x13da90); `str x0,[x19,#0xc8]` (0x13da98). The size depends on `+0xc0`.
- **Creation loop** (0x13dab4..0x13db5c, bounded by `+0xc0`):
  1. `0x8843a8(sys = 0x8ace44(), i)` **waits** for the bit `0xf73d14[i] = 1<<(i+2)` in `sys+0x5040`. It is a loop with sleep 0x618898 and `cbnz`
     0x884460, without timeout (exits only if `sys+0x5050 == 0`). The table has 12 entries.
  2. `new 0x368` (0x13daac `mov w22,#0x368`).
  3. `0x16e3dc(unit, i, +0xe9)`: KartUnit ctor, the same as in the race.
  4. `+0xc8[i] = unit`, then `0x16ca28(unit)`.
- **Use of *i*.**
  - It is the **descriptor index** of `settings` (+0x30 + i·0x1c, 12 entries).
  - `0x884bd8(sys, +0xe9, settings, +0xc0)` (0x13d98c), called before the loop, requests the resources **only** for the descriptors with
    `type [+0x44] == 0` (0x884c9c/0x884ca0 `cbnz`), with clamp 12 (0x884c90).
  - The wait 0x8843a8 uses the same *i*: an empty or non-local descriptor 4..7 **blocks** the init (R1).
  - [strong HYPOTHESIS] 0x16ca28 reads character and parts from descriptor *i*, as in the race (KartUnit+0x40 = kart index, STRUCTS).
- **Second loop** (0x13dbd8..0x13dc18): `unit+0x18 = obj1a0+0x60[i]` only if `i < obj1a0+0x58` (0x13dbe8/0x13dbf4 `b.ls → xzr`).
  It is safe with *i* = 4..7.
- **Readers of `+0xc0/+0xc8` with fixed indices** (scan of `ldr [x,#0xc8]` followed by a constant offset in 0x100000..0x180000, plus the
  accessors):
  - **only unrolled site: 0x13e59c** (configuration of the menu-kart objects, §1.1.1);
  - per-slot accessors 0x13d47c, 0x13d4ac, 0x13d4f8, 0x13d540: check `+0xc0` before the access;
  - 0x13d424 does not check it: the `Model3DSlotHook` guard is already there;
  - the calc loops (0x13ee94..) are bounded by `+0xc0`;
  - no `cmp #4` on the slots in the class (0x13d000..0x13f800).

#### 1.1.1 Menu-kart objects (= KartUnit+0x30, ctor 0x147678) [VERIFIED]
- `0x13d56c(dir, n, &arg)` (`str w1,[x0,#0xec]`, `strb #1,[x0,#0xeb]`) is called by the player-count choice 0x4d9a2c with
  `w22 = 4` (0x4d9914) for **every** multiplayer, so also with 5-8. At the following calc, 0x13ee7c calls `0x13e59c(dir, n, &arg)`.
- 0x13e59c:
  - `type = {0,1,2,2}[n-1]` (0x13e5d8..0x13e5e8, 0x13e618, no clamp);
  - then **4 unrolled calls** `0x147678(+0xc8[s]+0x30, &type, s, &arg)` for s = 0..3, each behind `cmp +0xc0,#s+1`
    (0x13e634/0x13e674/0x13e6b4/0x13e6f4).
  - With 8 KartUnits, **objects 4..7 are never configured**, so their `+0xc0` (slot) and `+0xc4` (type) stay those of the ctor
    [HYPOTHESIS: to be read].

### 1.2 (b) Menu 3D viewer (`[0x398898()+0x270]+0x70`) [VERIFIED]
- **Correction to p7.** The entries start at **+0x568**, with stride **0x138**: entry *i* = `v+0x568+i·0x138`, hence 0x568/0x6a0/0x7d8/0x910. After the
  4 entries, at +0xa48, there is **another object**.
  - ctor 0x42fc84 (only caller 0x425cf0), loop 0x42fde8..0x42feb4: `add x24,#0x138`, `cmp x24,#0x3a8`.
- **Each entry is an autonomous "ターンテーブル/BaseTable" actor.**
  - vtable `[GOT 0x1308350]+0x10 = 0x1267358`:
    - vt+0x10 = 0x42cdc0 init: loads the model with vt+0x48 = generic loader 0x4298f8, from `UI3D/BaseTable/BaseTable.bfres` (vt+0x30)
      with name "BaseTable" (vt+0x38); allocates a 0x278 animation (0x8ca144/0x8cab08);
    - vt+0x18 = 0x42d04c reset;
    - vt+0x20 = 0x42d2cc calc.
  - Entry fields (offsets from the entry):

    | offset | content | ctor init |
    |---|---|---|
    | +0x00 | vtable | — |
    | +0x08 | **model** (= v+0x570) | 0 |
    | +0x10..+0x3c | 3×4 matrix, translation at +0x34..+0x3c (= v+0x59c..0x5a4) | identity from GOT 0x12fa188 |
    | +0x40/+0x42 | u16 | 0xffff |
    | +0x44 | float (v+0x5ac, written by 0x430d7c) | — |
    | +0x48 | animation object (v+0x5b0) | — |
    | +0x50 | 0x30 B | memcpy |
    | +0x80 | object | 0x8c8704 |
    | +0xc8/+0xca | animation (v+0x630/0x632) | 0xffff |
    | +0x100 | 12 B | GOT 0x1308358 |
    | +0x10c | 0x24 B | GOT 0x12fcc58 |
    | +0x130 | byte | — |

- **Unrolled loops over the 4 entries** (no `cmp #4`):
  - init 0x430154 (vt+0x10 ×4, 0x4301a0..0x4301e0);
  - reset 0x430230 (vt+0x18 ×4);
  - **per-frame calc 0x430360** (vt+0x20 ×4, 0x430374..0x4303ac; only caller 0x4263b8).
  - The drawing is done by the scene renderer (g3d model with view mask), not by a viewer draw [strong HYPOTHESIS: no explicit draw
    in the class].
- **The 6 accessors.** Each has **a single caller**, the thunk 0x42764x (`ldr x0,[x0,#0x70]; b …`). None checks *i* (`smaddl x?,w1,#0x138,x0`).

  | target | thunk | effect | thunk callers (all in the menu-kart class, w1 = `obj+0xc0`) |
  |---|---|---|---|
  | 0x430cc4(v,i,on,view) | 0x427648 | `0x68fa38(model, on, view)` = bit *view* of the view mask | 0x14860c, 0x148648, 0x148684, 0x1486cc (views 0..3, bit from `KartUnit+0x362`) |
  | 0x430d5c(v,i,&pos) | 0x427654 | translation +0x59c..+0x5a4 | 16 sites: 0x147850, 0x148418, 0x1484a8, 0x148878, 0x148960, 0x148d58, 0x148ebc, 0x148f78, 0x149010, 0x1495e4, 0x1499f4, 0x149cd8, 0x149d94, 0x149e34, 0x149f90, 0x14a020 |
  | 0x430d7c(v,i,f) | 0x42765c | +0x5ac (= `obj+0xdc`, rotation) | 0x1483e8 |
  | 0x430d8c(v,i) | 0x427664 | animation state → `[+0x5b0]+0x120+0xf8` | 0x148d8c, 0x149a88 |
  | 0x430e24(v,i,&x) | 0x42766c (`bl`) | `0x42cf6c(entry, …)` | 0x148084 (from 0x148038 = character change) |
  | 0x430e58(v,i) | 0x427698 | animation +0x630/+0x632 | 0x148140 (from 0x148108) |

  With slot 4..7 it writes up to `v+0x568+7·0x138+0x5a4 = v+0xe24`, i.e. **outside the entries** (R4).
- **View masks** (key mechanism):
  - `0x68fa38(m, on, b)`: for each shape, `strh (mask | 1<<b)` at shape+0xc (0x68fa58 `lsl w9,w9,w2`, 0x68fa74). The mask is u16, so
    16 views fit.
  - **Kart.**
    - The Scene builds `Scene+0xc0[12]` (u8): `mask[vp.kart] |= 1<<vp` for the 5 viewports (0x7e7af8: 0x7e7bd4, 0x7e7bf8..0x7e7cc8).
    - `0x16f000` copies `mask[unit+0x40]` into `unit+0x362` (0x16f020/0x16f028). If `unit+0x360` (menu) it calls `0x16e184(list, mask)`,
      which translates bit vp → `1<<vp.slot` (0x16e1c8).
    - Then it applies **only views 0..3**: `0x113c88(node, on, 0..3)` unrolled (0x16e2cc..0x16e3bc), with `0x113c88 = 0x68fa38(node+0x40, …)`.
  - **Pedestal of slot s.** 0x1485d4 reads `KartUnit[s]+0x362` and calls `0x427648(v, s, bit_k, k)` for k = 0..3.
  - **Nobody touches bits 4..7.** The default value of the shapes (probably all 1) is [HYPOTHESIS] to be measured.

### 1.3 (c) Pose/camera presets and on-screen position [VERIFIED unless indicated]
- **ctor 0x147678(obj, &type, slot, &arg)**: `stp w2,w8,[x19,#0xc0]` (+0xc0 slot, +0xc4 type, 0x1476a4).
  - The table `{3,4,5,6}` is written **lazily** by this ctor in `0x131f478` (0x1476bc..0x1476d0).
  - Type 2: `preset = [0x131f450+0x28+slot·4]` (0x147714..0x14771c, **without clamp**).
  - Then `x8 = 0x131f450 + k·0x74` (0x147734); 0x74 B from `x8+0x38` copied into `obj+0x8..+0x78` (0x147738..0x147804).
  - **Position: single for all slots.** `obj+0xec..+0xf4 = 0x131f450+0x1c..+0x24` (0x147808..0x14781c).
    - It is **(−120, 0, −120)**: 0x14a79c/0x14a7a0, decoded.
    - It goes to the pedestal with `0x427654(v, slot, obj+0xec)` (0x147850) and to the kart pose (0x148338).
    - [strong HYPOTHESIS] No other writer of `obj+0xec`: all the menu models are in the same point.
- **Preset structure (decoded from 0x14a408).** A preset = 3 records of 7 floats (**A** `obj+0x8`, **B** `obj+0x24`, **C** `obj+0x40`)
  plus 8 floats (`obj+0x5c..+0x78`).
  - The active record is chosen by 0x147960 according to the state (+0x191, +0xd7): 0x147a14..0x147a2c.
  - Record fields: **{camera offset xyz, pitch (degrees), fovy (rad), projection shift x, y}**.
    - Shown by 0x147a50/0x147a60/0x147a78: `+0x140 = rec+0xc`, `+0x150 = rec+0x10`, `+0x160 = rec+0x14`.
    - From `+0x160` (rec+0x14) come the two floats saved in `obj+0xb4/+0xb8` (0x147d90).

  | preset (use) | record A | rest (8 floats, meaning [HYPOTHESIS]) |
  |---|---|---|
  | 0 (1P) | (0,15,−52.6) p −8.28 fov 0.75 sh (−0.27, 0) | −60 0 0 140 120 0 0 1 |
  | 1 / 2 (2P left/right) | (0,15.25,−77) p −8.28 fov 0.75 sh (±0.22, 0) | ±60 0 0 140 ±90 0 0 1 |
  | **3** (Multi slot 0, top-left) | (0,20,−79) p −8.46 fov 0.5 sh **(+0.22, +0.062)** | 40 0 0 140 60 0 0 1 |
  | **4** (slot 1, top-right) | same, sh **(−0.22, +0.062)** | −40 0 0 140 −60 0 0 1 |
  | **5** (slot 2, bottom-left) | same, sh **(+0.22, 0)** | 40 … 60 … |
  | **6** (slot 3, bottom-right) | same, sh **(−0.22, 0)** | −40 … −60 … |
  | 7 (type 3) | (0,40,−145) p 69.5 fov 0.3 sh (0,0) | 0 0 0 200 0 0 0 1 |

  B equals A in 3..6. C (zoom/variant) has (0,68,−92), p −32.5, same shift. The full dump is in `p7b2_verify.txt`.
- **Camera descriptor = `obj+0x80`** (0x147ab4), with the same scheme as the race descriptor read by `proto::DescCam`:

  | field | offset from `obj+0x80` | offset in `obj` | evidence |
  |---|---|---|---|
  | eye | +0xc | +0x8c..+0x94 | 0x147d8c/0x147d70 |
  | at | +0x18 | +0x98..+0xa0 | 0x147d74 |
  | up | +0x24 | +0xa4..+0xac, = (0, cos, −sin) | 0x147b64..0x147b7c |
  | fovy | +0x30 | +0xb0 | 0x147da8 |
  | **shift** | +0x34/+0x38 | +0xb4/+0xb8 | 0x147d90 |

- **One camera and one view per model.** 0x147dcc compares `obj+0xc0` with the `kart` of the 5 Scene viewports (`Scene+0x40+k·0x18` active
  1|3, `+0x4c+k·0x18` kart; 0x147e24..0x147f48). On the first equal *k* it calls
  `0xc9074(CameraDirector+0x1f8, k, obj+0x80, &3, 0x1e)` (0x147f58..0x147f90; CameraDirector = director 6, 0xc7a48).
  - The manager has **4 camera slots of 0xd0** (`cmp w22,#4; csel` at 0xc8e98).
  - For slot 4..7 it finds no viewport (0x147f48 `b.ne`), so no camera and no crash.
- **Menu scene rendering.**
  - [VERIFIED in the logs] The menu's "Main" renderer is created with **4 views** (`render scene "Main" views 4 -> 4 (scene type 1)`, step2 run5).
  - SceneInit with type 2 gives `mode=2, slot->vp={0,1,2,3}`, vp0..3 active with karts 0..3, and RLM `mode=3`: lines `proto diag … type=2 mode=3`
    in the selection sessions (step5 `eden_log_5a_racemgr8`, `5b_padui`).
  - [strong HYPOTHESIS] Multi selection = 4 scene viewports (3D Sub0..3 layers), one per model.
  - The mode 3 rect (bss table 0x133eacc) must be read at runtime. The "quadrants" hypothesis is consistent with the shift: 0.22 × 640 = 141 →
    model at x = ±461, against the Multi windows at ±460.

**Answer to the key question.** There is **one camera and one viewport per model**. They are not "non-extendable", though: they are exactly the
per-player views of the race. In the race the mod has already taken them to 8 (N-view renderer, 8-view models, 4 extra Layer3Ds with their own camera and
projection, rect per frame). In the menu it is enough to:
1. create the 8-view renderer also for the menu scene;
2. enable the 4 extra layers in the 8-player selection;
3. give them camera and rect;
4. turn on the view bits 4..7 on the right models.

---

## 2. T1 – 8 KartUnits in the menu

### 2.1 Hook
1. **T 0x13d778** (`d10303ff`), recommended over the inline 0x13d7bc because R1 must be handled.
   - With the option `MK8DX_P7_MENU3D8` and `settings+8 == 5`:
     - save descriptors 4..7 and `+0x180`;
     - for each invalid descriptor 4+j (type ≠ 0 or a field −1), copy descriptor j (0x1c B) with `type = 0`;
     - `+0x180 = 8`, then `Orig`, then restore.
   - In this way `0x884bd8` requests the resources 4..7 and `0x8843a8(4..7)` does not wait.
   - [HYPOTHESIS] After `Orig` the KartUnits do not re-read the descriptor: character changes go through 0x13d4ac(mgr, slot, &char), which receives the
     character as an argument.
   - The KartDirector is born **before** the player-count choice, so the option applies in all menu sessions. With 1-4 players the KartUnits
     4..7:
     - stay invisible, because `Scene+0xc0[4..7] = 0` (no viewport with kart 4..7) and the extra layers are off;
     - they are hidden anyway with `0x14a7ac(i,false)`.
2. **I 0x13da28** (`f9000be8`): `x0` = size of the KartWork heap, read after the `csel` 0x13da24. With point 1 active:
   `x0 = MK8DX_P7_KARTWORK`, proposed default `2 × 0x1864000 = 0x30c8000`.
   - [HYPOTHESIS] The real size must be taken from stage 0, with the heap's free memory after 4 KartUnits.
3. **T 0x13e59c** (`d10103ff`): after `Orig`, configures the menu-kart objects 4..7 as the unrolled scheme 0x13e604..0x13e6f4 does.
4. Guards already present that stay valid: `Model3DSlotHook` (0x13d424; with `+0xc0 = 8` it no longer fires for 4..7) and `Model3DModeHook`
   (0x14a038).

```cpp
#ifndef MK8DX_P7_MENU3D8
#define MK8DX_P7_MENU3D8 0                 /* 1 = 8 KartUnits in the menu (stages 1-3) */
#endif
#ifndef MK8DX_P7_KARTWORK
#define MK8DX_P7_KARTWORK 0x30c8000        /* menu KartWork heap with 8 KartUnits (vanilla 0x1864000) */
#endif
namespace m3d8 {
    static bool init8;                                         /* this KartDirector has 8 KartUnits */
    static uint8_t* Settings() { return mk8dx::Fn<uint8_t* (*)()>(0x86f7bc)(); }
    static uint8_t* Desc(uint8_t* s, int i) { return s + 0x30 + i * 0x1c; }
    static bool DescOk(uint8_t* d) { for (int k = 0; k < 4; k++) if (*(int32_t*)(d + 4 * k) == -1) return false;   /* +0x30..+0x3c */
                                     return *(int32_t*)(d + 0x14) == 0; }                                             /* +0x44 type */
}
HOOK_DEFINE_TRAMPOLINE(KartDirInitHook) {                  /* 0x13d778 d10303ff: KartDirector init */
    static void Callback(uint8_t* dir) {
        uint8_t* s = m3d8::Settings();
        m3d8::init8 = MK8DX_P7_MENU3D8 && s && *(int32_t*)(s + 8) == 5;
        if (!m3d8::init8) { Orig(dir); return; }
        uint8_t keep[4 * 0x1c]; int32_t n0 = *(int32_t*)(s + 0x180);
        memcpy(keep, m3d8::Desc(s, 4), sizeof keep);
        for (int j = 0; j < 4; j++) if (!m3d8::DescOk(m3d8::Desc(s, 4 + j))) {
            memcpy(m3d8::Desc(s, 4 + j), m3d8::Desc(s, j), 0x1c); *(int32_t*)(m3d8::Desc(s, 4 + j) + 0x14) = 0; }
        *(int32_t*)(s + 0x180) = 8;                            /* read at 0x13d7b8 -> +0xc0 = 8 */
        Orig(dir);
        memcpy(m3d8::Desc(s, 4), keep, sizeof keep); *(int32_t*)(s + 0x180) = n0;
        Logging.Log("[mk8dx-8p] m3d8: KartDirector %p models %d (before %d)", dir, *(int32_t*)(dir + 0xc0), n0);
    }
};
HOOK_DEFINE_INLINE(KartWorkSizeHook) {                     /* 0x13da28 f9000be8: x0 = KartWork heap size */
    static void Callback(exl::hook::InlineCtx* ctx) { if (m3d8::init8) ctx->X[0] = MK8DX_P7_KARTWORK; }
};
HOOK_DEFINE_TRAMPOLINE(MenuKartCfgHook) {                  /* 0x13e59c d10103ff: (dir, n seats, &arg) */
    static void Callback(uint8_t* dir, int32_t n, int32_t* arg) {
        Orig(dir, n, arg);
        int32_t cnt = *(int32_t*)(dir + 0xc0); uint8_t** u = *(uint8_t***)(dir + 0xc8);
        static constexpr int32_t kTipo[4] = { 0, 1, 2, 2 };   /* like 0x131f32c (0x13e5d8..0x13e5e8) */
        for (int i = 4; i < cnt && i < 8; i++) {
            uint8_t* obj = u && u[i] ? *(uint8_t**)(u[i] + 0x30) : nullptr; if (!obj) continue;
            int32_t t = (n >= 1 && n <= 4) ? kTipo[n - 1] : 2, a = *arg;
            mk8dx::Fn<void (*)(uint8_t*, int32_t*, int32_t, int32_t*)>(0x147678)(obj, &t, i, &a);
        }
    }
};
```
- **Installation**: together with `Model3DSlotHook` (p4 block), only if `MK8DX_P7_MENU3D8`.
- **Residual risks.**
  - Objects 4..7 configured as slot i ≥ 4 immediately call the viewer accessors with *i* ≥ 4 (0x147850): **T2 must be installed together with
    T1**.
  - Whoever assumes `+0xc0 <= 4` outside the class: in the UI there is only the old assumption "models = seats", covered by `p5::Hide3D`
    (0x14a7ac for i < 4). With 8 KartUnits, `Hide3D` must be extended to i < 8.
  - [HYPOTHESIS] Cost per KartUnit in the heap: 24.4 MiB / 4. The figure cannot be distinguished statically from the free space: it must be measured.

## 3. T2 – Pedestals (viewer with 4 entries)

### 3.1 Mandatory guards: 6 trampolines [VERIFIED: only caller = thunk; first words without PC-relative instructions]
| target | first word | with (uint)i ≥ 4 |
|---|---|---|
| 0x430cc4 (v,i,on,view) | a9bd57f6 | redirect (variant A: nothing; variant B: extra entry) |
| 0x430d5c (v,i,&pos) | 52802708 | same |
| 0x430d7c (v,i,f) | 52802708 | same |
| 0x430d8c (v,i) | f81d0ff5 | same |
| 0x430e24 (v,i,&x) | d10083ff | same |
| 0x430e58 (v,i) | f81d0ff5 | same |

### 3.2 Variant A (recommended first): shared pedestal, 0.5 session
All the pedestals are in the same point (−120,0,−120) and are told apart only by the view bit. It is therefore enough to show **pedestal j
also in view 4+j** (bit 4+j on its model). The game's calls with *i* = 4..7 are ignored.

Side effect: P(4+j) inherits the rotation and animation of P(j+1)'s pedestal: +0x5ac from `obj+0xdc`, +0x630.
```cpp
#define M3D8_GUARD(N, SIG, ARGS) HOOK_DEFINE_TRAMPOLINE(Vw##N##Hook) { static void Callback SIG { \
    if ((uint32_t)i >= 4) return; Orig ARGS; } };
M3D8_GUARD(Vis,  (uint8_t* v, int32_t i, bool on, int32_t vw), (v, i, on, vw))   /* 0x430cc4 */
M3D8_GUARD(Pos,  (uint8_t* v, int32_t i, float* p), (v, i, p))                   /* 0x430d5c */
M3D8_GUARD(Rot,  (uint8_t* v, int32_t i, float f), (v, i, f))                    /* 0x430d7c (s0) */
M3D8_GUARD(Anm,  (uint8_t* v, int32_t i), (v, i))                                /* 0x430d8c */
M3D8_GUARD(Set,  (uint8_t* v, int32_t i, int32_t* x), (v, i, x))                 /* 0x430e24 */
M3D8_GUARD(Anm2, (uint8_t* v, int32_t i), (v, i))                                /* 0x430e58 */
namespace m3d8 {
    static uint8_t* Viewer() { uint8_t* s = mk8dx::Fn<uint8_t* (*)()>(0x398898)(); uint8_t* o = s ? *(uint8_t**)(s + 0x270) : nullptr;
                               return o ? *(uint8_t**)(o + 0x70) : nullptr; }
    static uint8_t* Dir() { uint8_t* d = mk8dx::Fn<uint8_t* (*)()>(0x7e7434)(); d = d ? *(uint8_t**)(d + 0x190 + 4 * 8) : nullptr;
                            return d ? *(uint8_t**)(d + 0x238) : nullptr; }
    static void Pedestals(bool on8) {                           /* per frame, selection/kart at 8 */
        uint8_t* v = Viewer(); uint8_t* d = Dir(); if (!v || !d) return;
        for (int j = 0; j < 4; j++) for (int b = 4; b < 8; b++) {
            uint8_t* o = (b - 4 == j && *(int32_t*)(d + 0xc0) > b) ? mk8dx::Fn<uint8_t* (*)(uint8_t*, int)>(0x13d47c)(d, b) : nullptr;
            bool show = on8 && o && o[0xd4];                    /* +0xd4 = visible (0x14a7ac) [HYPOTHESIS: visibility intent] */
            VwVisHook::Orig(v, j, show, b);
        }
    }
}
```
### 3.3 Variant B: 4 real entries, 1.5 sessions, medium risk
4 entries are built in a mod buffer of 4×0x138 (16 alignment).
1. **Construction**, in the trampoline **0x430154** (viewer init, `f81e0ff3`) after `Orig`, so the loader uses the same current heap. For each entry
   the ctor 0x42fdf0..0x42feb0 is replicated:
   - `+0 = [GOT 0x1308350]+0x10`; `+0x8 = 0`;
   - `+0x10..+0x3c` = identity `[GOT 0x12fa188]` laid out as in the ctor (rows → columns);
   - `+0x40/+0x42 = 0xffff`; `+0x44 = 0`; `+0x48 = 0`; `memcpy(+0x50, [GOT 0x12fa188], 0x30)`; `0x8c8704(e+0x80)`;
   - `+0xc8/+0xca = 0xffff`; `+0xfc = 0`; `+0x100 = 12 B from [GOT 0x1308358]`; `memcpy(+0x10c, [GOT 0x12fcc58], 0x24)`; `+0x130 = 0`;
   - then `vt+0x10(e)` (0x42cdc0).
2. **Reset and calc**: trampolines **0x430230** (reset, `f81e0ff3`) and **0x430360** (calc, `fc1e0fe8`), which after `Orig` call vt+0x18 / vt+0x20
   of the extra entries.
3. **Accessors**: with i ≥ 4 one operates on the extra entry i−4. The target's body is replicated with `entry = extra + (i−4)·0x138 − 0x568 + v`: identical
   offsets, because the accessors use only `v + i·0x138 + off`.
4. **Destruction**: the viewer does not know the extra entries.
   - [HYPOTHESIS] A trampoline on the viewer's dtor is needed (to be found: vtable of 0x42fc84), which frees model and animation (`vt+0x08`?).
   - Otherwise there is a dangling model at every exit from the menu.
5. The extra entries' view masks: `0x430cc4(v, 4+j, on, 4+j)`, plus the bits 0..3 off.

## 4. T3 – Views, cameras and presets for the 8-player layout (guidelines)

### 4.1 Infrastructure (reuse of `proto`)
- **`RenderSceneCreateHook`**: today it extends "Main" only with `rlm::sceneType == 3`. It must be extended also to the menu scene: type 1 at creation
  [VERIFIED in the log `render scene "Main" views 4 -> 4 (scene type 1)`], with `MK8DX_P7_MENU3D8`.
  - `RlmAttachHook` already links the extra layers if `R+0xf0 > 4+j`.
- **`proto::PerFrame`**: new "menu 8" branch (scene type 1/2, `p4::one` or selection with +0x8c0 > 4). Every frame:
  1. turns on `layer[0..3]` (0x6651a8) when the selection or the 8-player kart page is open;
  2. sets the rects of the 8 cells on `sub[0..3]` (overriding RLM mode 3) and on `layer[j]`, with aspect `[proj]+0xb0` and flag
     `[proj]+0x8 = 1`;
  3. sets the camera of `layer[j]` from the descriptor `obj(4+j)+0x80`, like `DescCam`: `cam+0x38 = obj+0x8c`, `+0x44 = obj+0x98`,
     `+0x50 = obj+0xa4`, `0x61bdd0(proj, obj+0xb0)`, `0x619a08(cam, cam+8)`;
  4. adds the projection shift `obj+0xb4/+0xb8` → `[proj]+0xb4/+0xb8`.
     - [strong HYPOTHESIS] `sead::PerspectiveProjection` layout: +0xa0 fovy, +0xa4..+0xac sin/cos/tan, **+0xb0 aspect** (already used by the mod),
       **+0xb4/+0xb8 offset**.
     - To be confirmed in stage 0 by comparing `[sub[k]+0x70]+0xb4` with `obj(k)+0xb4`.
- **Kart masks (bits 4..7).** Per frame, for *u* = KartUnit 0..7:
  ```cpp
  int32_t sel = *(int32_t*)(u + 0x348); uint8_t* lst = u + 0x248 + ((uint32_t)sel < 2 ? sel : 0) * 0x78;   /* like 0x16f030..0x16f048 */
  for (uint8_t* nd = *(uint8_t**)(lst + 8); nd != lst; nd = *(uint8_t**)(nd + 8))
      for (int b = 4; b < 8; b++) mk8dx::Fn<void (*)(uint8_t*, bool, int)>(0x113c88)(*(uint8_t**)(nd + 0x10), on8 && i == b && obj(i)[0xd4], b);
  ```
  - For karts 0..3 bits 4..7 stay off.
  - **What the nodes are.** 0x16e184 iterates `node+0x8` (next) and passes `node+0x10` to 0x113c88 [VERIFIED 0x16e288..0x16e2b4]. The wrapper uses
    `+0x40` = model.
- **Cameras 0..3**: stay the game's (0x147dcc / CameraDirector). The new presets also apply to slots 0..3, so the 8 cells are consistent.

### 4.2 8-player presets: fields to change and how to derive them
- **Site.** Inline **0x147738** (`b9403909`, the first read of the preset after `madd` 0x147734). If `obj+0xc4 == 2` and the 8P mode is active:
  `X[8] = (uintptr)&preset8[slot] − 0x38`.
  - In this way the 29 words copied into `obj+0x8..+0x78` come from the mod's preset.
  - `x22` (0x131f450) stays unchanged for the position at 0x147808.
  - An index k ≥ 8 at 0x14771c **cannot** be used: after preset 7 (0x131f7b4) there is other data.
- **Cells.**
  - Proposal: a **2 × 4 grid covering the whole screen**, cells of 640×180 units, like the Multi quadrants cover the screen.
  - In this way, if the views clear the background, no borders appear (R3).
  - Cell of slot s: column `s&1` (0 = left), row `s>>1`. Centre (∓320, 270 / 90 / −90 / −270); in RLM units (y = 0 at the bottom):
    x0 = 0 or 640, y0 = 540 / 360 / 180 / 0.
- **Derivation from presets 3..6**:
  - left column (even slots) = **preset 3**; right column (odd slots) = **preset 4**.
  - The final 8 floats (±40 … ±60) give the orientation towards the centre and are kept.
  - The fields to change are **only the shift (rec+0x14/+0x18) in the 3 records**:
    - preset offset +0x14/+0x18 (A), +0x30/+0x34 (B), +0x4c/+0x50 (C);
    - same offset in the mod's preset, because the copy starts at +0x38 → `obj+0x8`.
  - **Shift computation.**
    - Goal: the model centred on N_Window_0i = (∓480, 294 / 136 / −22 / −180).
    - In Multi 0.22 ↔ 141 units on a cell 640 wide, so the unit is the width or height of the cell [strong HYPOTHESIS, x: 0.22·640 = 141 → ±461
      against ±460].
    - Offset from the cell centre: dx = ∓160, dy = +24 / +46 / +68 / +90.
    - Result: **sh = (±0.25, 0.13 / 0.26 / 0.38 / 0.50)**, sign + on the left as in preset 3. If the y unit were the full height of the Multi
      cell (360): sh_y = dy/180·0.5.
  - **Scale.** fovy (rec+0x10 = 0.5) unchanged: with cells 180 high instead of 360 the model comes out at **0.5×** of the Multi. rec+0x10 is adjusted
    (smaller fovy = larger model) and/or record C (zoom) by eye in Eden.
  - The pitch (−8.46°) and the camera offset (0,20,−79) stay unchanged.

## 5. Stage 0: what to measure at runtime (log or GDB) to close the hypotheses
1. **KartDirector init** (log trampoline on 0x13d778 and after `Orig`): `settings+8` (expected 5 in the menu), `+0xe9/+0xea`, `+0x180`;
   descriptors 0..7 (`+0x30+i·0x1c`: parts, character, type) at init and on entering the 5-8 selection.
2. **KartWork heap** (`dir+0xd0`, 0x13da58): free memory after 4 KartUnits (sead::Heap, vtable getFreeSize method, or
   `svcGetInfo` used before and after); process `used/total memory` in the menu.
3. **Scene in the Multi selection** (`DumpScene` when 0x2c..0x2e opens):
   - vp0..4 (expected 4 active, karts 0..3), `+0xcc`, `rlm::sceneType` (1 or 2?), `mgr+0xbd8` (expected 3);
   - **rect** `layer+0x30..+0x3c` of sub[0..3] (quadrants?), `[layer+0x70]+0xb0` (aspect) and **+0xb4/+0xb8** (offset), to be compared with
     `obj(k)+0xb4/+0xb8`.
4. **Masks**:
   - `Scene+0xc0[0..11]`, `KartUnit[i]+0x360/+0x362`;
   - u16 `shape+0xc` of a KartUnit's first model (`[[list+8]+0x10]+0x40` → `[+0x28]` → shape) and of the pedestal `v+0x570`;
   - **default value of bits 4..7** with `ModelCreateHook` at 8 views.
5. **Viewer**: the 4 entries `+0x59c..+0x5a4` (all expected −120,0,−120), `+0x5ac`, `+0x630/+0x632`; viewer vtable (for the dtor, variant B).
6. **Menu-kart objects**:
   - `obj+0xc0/+0xc4/+0xc8` (linked view) for slots 0..3, and for 4..7 after T1 before and after `MenuKartCfgHook`;
   - descriptor `obj+0x80` (eye/at/up/fovy/offset) per slot.
7. **CameraDirector** (`[0x7e7434()+0x190+6·8]+0x1f8`): the 4 sources (+0x70 + k·0xd0) and the effective camera of 3D Sub k (`[sub[k]+0x68]+0x8`),
   to verify that the mod's camera for the extra views matches the game's with the same descriptor.
8. **View background**: with an extra view turned on over a cell's rect, check whether it clears the colour (visible rectangle) and which other
   menu 3D models appear with the default bits 4..7.
9. **Pedestals right away**, without T1: `p5::Hide3D` + `VwVisHook::Orig(v, i, false, k)` for i, k = 0..3 in a single pass. It removes the 2 pedestals
   visible today (p7 §5.1).

## 6. Final table (words verified by `p7b2_verify.py`)
| stage | type | address | original word | action |
|---|---|---|---|---|
| 0 | log (T) | 0x13d778 | d10303ff | settings+8/+0x180, descriptors, `+0xe9` |
| 1 | T | 0x13d778 `KartDirInitHook` | d10303ff | valid descriptors 4..7 (type 0) + `+0x180 = 8` → Orig → restore |
| 1 | alt. I | 0x13d7bc | b900c268 | `w8 = 8` (only if descriptors 4..7 are already valid: R1) |
| 1 | I | 0x13da28 `KartWorkSizeHook` | f9000be8 | `x0 = MK8DX_P7_KARTWORK` (vanilla menu 0x1864000) |
| 1 | T | 0x13e59c `MenuKartCfgHook` | d10103ff | `0x147678(unit[i]+0x30, &type, i, &arg)` for i = 4..7 |
| 1 | existing | 0x13d424 / 0x14a038 | f9406409 / 91010008 | unchanged; `p5::Hide3D` → 8 KartUnits |
| 2 | T | 0x430cc4 | a9bd57f6 | i ≥ 4: ignore (A) / extra entry (B) |
| 2 | T | 0x430d5c | 52802708 | same |
| 2 | T | 0x430d7c | 52802708 | same |
| 2 | T | 0x430d8c | f81d0ff5 | same |
| 2 | T | 0x430e24 | d10083ff | same |
| 2 | T | 0x430e58 | f81d0ff5 | same |
| 2B | T | 0x430154 / 0x430230 / 0x430360 | f81e0ff3 / f81e0ff3 / fc1e0fe8 | init / reset / calc of the 4 extra entries |
| 3 | I | 0x147738 | b9403909 | `x8 = preset8[slot] − 0x38` (type 2, 8P mode) |
| 3 | existing | 0x6a8f10 / 0x3cce58 / 0x3cc218 | (`proto` hooks) | 8-view renderer also for the menu scene; "menu 8" branch in `PerFrame` |
| 3 | functions | 0x113c88, 0x13d47c, 0x147678, 0x61bdd0, 0x619a08, 0x6651a8 | — | view bit 4..7, menu-kart, camera |

**Corrections to `step5b_plan_p7.md` §5.2/5.3:**
- viewer entries from +0x568 with stride 0x138, not "from 0x138 to +0x568";
- menu KartWork heap of 24.4 MiB, not 36;
- the position `0x131f450+0x1c` is single for all slots, not per slot;
- the 2D positions come from the presets' projection shift, inside separate scene views;
- there is one more site unrolled to 4 (0x13e59c);
- R1: the unbounded wait in 0x8843a8.

**Estimate** (the stages are those of p7 §5.4):

| stage | sessions |
|---|---|
| 0 | 0.5 |
| 1 | 0.5-1 |
| 2 | 0.5 (A) / 1.5 (B) |
| 3 | 1.5-2 |
| 4 | 0.5-1 |

Total: **4-6 sessions**.

---

## 7. Outcome in Eden (3 Nov 2026, evening) – stages 0-3 with `MK8DX_P7_MENU3D8=1` [VERIFIED Eden unless indicated]
Logs in `step7b_data/eden_log_7b*.txt`, GDB captures in `step7b_data/gdb_7b1_*.txt`, screenshot `step7b_data/eden_7b3_sel8.png`.
GDB method: with Eden's debugger active every unmapped access stops the thread (CheckMemoryAccess → PrefetchAbort) and
`tools/debug/aloop.sh` logs `fpchain` and resumes: exact PC (at the end of the JIT block) and call chain.

**Stage 0 (Multi 4P, reference)** – menu = `settings+8 == 5`, `+0x180 = 4`, KartDirector `e9 = ea = 1`; 3D Sub0..3 rect 640×320
(0,400 / 640,400 / 0,80 / 640,80, y at the bottom), aspect 2.0, fovy 0.5; **projection shift = proj+0xb4/+0xb8 = obj+0xb4/+0xb8**
(0.22/0.062, confirmed); `unit+0x362 = 1<<slot`; descriptors 4..7 in the menu = `-1 -1 -1 -1 0 4 2`. Heap: parent (current heap) 0xa488410
allocatable before KartWork; after 4 KartUnits KartWork has **0x42ff8** free out of 0x1864000 → ~6 MiB per KartUnit.

**Stage 1 – problems found and fixed**
| # | symptom | cause (evidence) | fix |
|---|---|---|---|
| 1 | 176 reads `[NULL+0x230]` in the init | `0x89fc4c(kart)` → raceMgr+0x58[+0x1cc[kart]] = NULL for karts 4..7 (entry 4 in the menu), then 0x8659ec | `KartResHook` 0x89fc4c `f81e0ff3`: karts 4..7 without an entry → `Orig(kart-4)`. (With 0x884b50(sys, kart) the init hangs: `eden_log_7b1_res47_fail.txt`) |
| 2 | init hung / read @0 with KartWork 0x1864000 or 0x2464000 | heap exhausted | KartWork **0x30c8000** (free after 8 KartUnits 0x86138 = 2×0x42ff8; parent still 0x5f40dc8 free) |
| 3 | jump to PC = 0 in the viewer (0x42f454) and refcount `[NULL+0x180]` (0x6a8230 ← 0x68f2dc ← 0x42f3e8) | descriptors 4..7 with type 0 make 0x884bd8 load the resources into **slots 4..7, used by the menu for other actors** (anim `Shutter`/`LocalRoom_ftp`) | `ResReqHook` 0x884bd8 `fc1a0fe8`: n → 4 during the init at 8; `ResWaitHook` 0x8843a8 `f81b0ff9`: wait i → i-4 |
| 4 | per-frame null reads (0x150c7c ← 0x1837d8 ← 0x183158 ← 0x173f6c ← 0x16cd04: 0x58/0x9c/0x41…) with 8 views | KartUnits 4..7 created from descriptors with type ≠ 0 = without the driver's sub-objects | descriptors 4..7 = copies of 0..3 **with type 0** (complete KartUnits) + #3 |
Result: boot with 8 KartUnits, menu "Main" renderer at 8 views, 3D Sub4..7 layers linked to indices 4..7, **0 unmapped reads**.

**Stages 2-3** – variant A guards on the 6 accessors; 8-player preset with the inline 0x147738 (fovy ×0.69 on the tan, sh x ±0.25, sh y
−0.221 − 0.111·row); 640×180 cells for the 8 views (sub 0..3 = slots 0..3, extra Layer j = slot 4+j); extra camera from the descriptor
`obj(4+j)+0x80` (eye +0x8c, at +0x98, up +0xa4, fovy +0xb0, sh +0xb4/+0xb8); view bits 4..7 of the KartUnits and pedestals at every
frame (a character change recreates the model with the default mask); draw order E1 extended to the menu (`m3d8::shown`).
**On screen (screenshot 23:32):** P1-P4 with 3D preview above their own nameplate like the Switch 2 (correct position and scale), P5 with its
own character (Bowser Jr) in the right place; UI above the extra views.

**Open (next session)**
1. **P5-P8 character resources.** On a character change of a slot 4..7 (A2: entry 4..7 → 39/40/14) the KartUnit loads the resources
   into slot 4..7 of the loader (sys 0x8ace44, 12 slots, bit `sys+0x5040`), which in the menu belongs to the other actors or is empty: karts without a driver
   (P6/P7/P8) and ~417k null reads per frame (family 0x150c7c). A dedicated resource slot for P5-P8 is needed (slot 8..11 if free in the
   menu [HYPOTHESIS]) in the path 0x13d4ac → character loading, with the same redirection in KartResHook/ResWaitHook.
2. **"Ghosts"**: copies of the models at x = ±160 in rows 3-4 (behind the grid glass). To be understood whether they are drawn by the extra views
   (viewport/scissor wider than the rect) or by Sub0..3 with their Multi viewport; test: extra views off with the Subs' 8-player rects.
3. Kart page at 8 and variant windows with the previews (stage 4), then remove `Hide3D`/guards when the models are 8.
4. Fine tuning of position/scale (today from measurements on the screenshots, §4.2).
With `MK8DX_P7_MENU3D8=0` (default of `scripts/build.sh`) none of these hooks is installed: boot with 4 KartUnits, 0 unmapped reads.

### 7.1 Follow-up (3-4 Nov, night)
- **P5-P8 resources solved.** Probe of the resource slots (sys 0x8ace44 +i*0x20: +0x160/+0x168 two loaders, +0x170 active buffer,
  `[L+0xd38]` loaded resource; default sys+0xf8+i*8): in the menu slots 0..3 have both buffers loaded, slots **4..11 are free**
  (loaders exist but empty); with 8 players entry+0x230 = 4..7. The per-frame loading (0x882f2c..0x883134) uses sys+0x2d8[i]
  (request) and sys+0x4d1c+i*0x1c. 0x884bd8 prepares the loaders (0x891984(L, heap, 0, 0, s0 = 1.5), cost ~2.5 MiB per slot) only for
  the descriptors with type 0. Preparing them at menu init breaks the actors created afterwards (anim `Shutter`: resfile NULL, jump to 0) even
  without loading anything -> `m3d8::PrepareLoaders()` prepares them at the first frame of the 8-player selection with the heap saved at init.
  Result: slots 4..7 loaded with the characters of P5-P8, **0 unmapped reads** in the 8-player selection (eden_log_7b5_loaders.txt).
- **640x160 cells centred on the model** (rows with stride 160, centre y = 274 − 160 r): with 180 cells on a fixed grid the model of the lower rows
  was cut at the top (P7/P8 "without a driver" = cut). Scale 0.81 of the Multi (kFovyScale 0.6146), sh_y −0.224 for all rows.
- **Ghosts**: in the box of view k (4..7) the content of view k−1 also appears (KartUnit, pedestal, 3D menu coin)
  with the projection shift of view k−1 (mirrored). Turning off the layer of view 4 makes P5 and the ghost disappear: they are drawn
  by the job of view 4. It does not depend on the masks (also off at the creation of the models in the menu, ModelCreateHook: no effect),
  nor on R's groups (+0x409 = ff for all), nor on +0x1088 (0..7). Static analysis in progress: step7b_ghost.md.

### 7.2 Follow-up (4 Nov, 00:00-00:40)
- **Ghosts solved**: test T1 (GPU order of the extra views inverted) -> the ghost follows the draw order, not the index
  (step7b_ghost.md: no index v-1 in the code). Comparison of the Sub3/Sub4 fields: the only non-pointer difference is
  **layer+0xde4 bit 0x4** (0x124 against 0x120). Copied from Sub0 at every frame in the menu's extra views -> ghosts gone
  (screenshot 00:22, eden_log_7b8_de4.txt, 0 unmapped reads). The coins remain.
- **Open**
  1. **Coins** in the cells of P6-P8 (not P5). [HYPOTHESIS] "loading" placeholder of the preview: the models of P6-P8 often stay
     behind (P5 shows an old character, P6/P7 karts without a driver + coin). With the keys shared by all 8 players in Eden's current
     config every press starts 8 loads together (sys+0x5040 = 0 at the 00:36 probe).
  2. **P8 (slot 7)**: the cursor moves (key 8) but name and preview do not change; no A2 event for slot 7 during the
     movement; it also happens with MK8DX_P7_MENU3D8=0, while in the logs 5b7/5b8 slot 7 did change -> regression between cba7303 and today
     to be bisected (first test: build of cba7303). It is not the state saved in p58.bin (P8's array 10 = 1: zeroing it changes nothing,
     backup in step7b_data/p58_backup_0029.bin, restored).
  3. **Intermittent null reads** family 0x150c7c (KartUnits 4..7 without sub-objects) from boot in some sessions (0 in 7b5/7b8,
     282k in 7b10): to be captured with GDB, the first 10 cases with the registers.

### 7.3 Follow-up (4 Nov, morning)
- **P8 solved**: inline hook stub without NZCV (STATE "Open issues").
- **Intermittent null reads 0x150c7c solved**: the per-kart managers of the dg group (0x7e7434()+0x190[4]) size their arrays with
  settings+0x180 in their own init (4 in the menu): dg+0x218 vt 0x1260dd8 (init 0x86d918, PtrArray<4> +0x60/+0x68 read at 0x182cf0),
  dg+0x240 vt 0x11ad188 (init 0x2a9c, +0xe0/+0xe8 read at 0x150f04), dg+0x228 vt 0x11b8db0 (init 0xcefb4). Hooks that force 8 during
  those inits (menu only, option active): arrays 8/8 verified, 0 unmapped reads at startup. KartUnits 6/7 were reading past the end
  (random content -> intermittency).
- **Previews that freeze after a few changes**: the loading thread (0x618610) dies in the KartUnit's end-of-loading callback
  (0x8830d8 -> 0x16f100 -> 0x16ee54 -> 0x16e118 -> 0x1724e0 -> 0x122cd4: material m_Body / emission_intensity not found,
  0x68ff80 = 0xFFFF -> 0x68fffc jump to 0). Guards 0x68fffc (NULL if not found) and 0x11dc0c (NULL -> return: it is the Read64 @0x10
  of the 8-player race). After the guards it crashes further on (0x16e13c -> 0xd6318 -> 0x690ea8 -> 0x6dd30c): the KartUnit receives an
  inconsistent resource (coin = slot default?). Static analysis of the loader in progress: step7b_loader.md.

### 7.4 Original flow with N = 8 (4 Nov, morning) – step7b_menu8.md
- **Root cause of the previews' instability**: with 8 KartUnits the menu scene's heap (TaskHeap 0xd200000, task entry created at
  0x603290) ran out: HeapResident (100 MiB, 0x425c9c) did not fit (99.9 MiB allocatable), the resources ended up in the scene heap and
  after loading 0 bytes remained (eden_log_heap_exp0.txt). With 0x10000000 HeapResident is born with the same internal margin as the
  original (11.3 MiB).
- **The menu's 4** = default local players: 0x869180(rm, 4, 1, 0) at 0x4f9e6c (start) and 0x4fa260 (menu); entries 0..3 +0x44 = 0, 4..7 = 2;
  0x869a14 compiles the settings from the valid entries; 0x86f074 (and copies 0x86edb4/0x86f474) limits the menu mode to 4.
- **Flow patch at 8** (all-or-nothing, MK8DX_P7_MENU3D8): 0x4f9e60/0x4fa254 `321e03e1` -> `321d03e1`, 0x86edd4/0x86f080/0x86f4ec
  `321e03eb` -> `321d03eb`; menu scene heap 0x10000000 (HeapCreateHook); KartWork 0x30c8000. The game creates 8 KartUnits by itself,
  the per-kart managers at 8, 8 resource slots prepared and loaded at startup, scheduler at 8. Removed (not installed): KartResHook, ResReqHook,
  ResWaitHook, PrepareLoaders, forced/limited scheduler, Force8 x3, DirGroupInit, descriptor copy.
- **Verified in Eden**: 4P correct (also under stress); 8P with 8 small previews in the 8-player positions, one change at a time correct
  for all 8 (eden_log_flow8_rebuild.txt: each unit from its own slot/buffer, 0 unmapped reads).
- **Open**: with many simultaneous changes at 8 a rebuild finds a model without m_Body and the loading thread dies (also
  units 1/2); the original 4-player menu withstands the same stress. Probable cause: fixed list of 5 caches "ModelSmartCacheList(Menu)"
  (0x884f2c/0x8852b8, loop i < 5 at 0x885250) for 8 units. Analysis in progress: step7b_cache.md. Coins on P6-P8: to be rechecked
  after the cache fix.
- Note: 0x490828 clears the parts of slots 0..3 only at startup (it is not the selection's clearing): the extension tried was removed.

## 8. Scale and position of the previews like Switch 2 (4 Nov 2026, evening) [D measured]
Measurements on the references (step5_data (unpublished data)/ref_switch2_charsel_8p.jpg, ref_switch2_kart_8p.jpg) and on Eden screenshots, all at 1280x720:
Switch 2 pedestal 89-95 px wide, base at y = 132/290/449/607, centre x 160/1120. The mod was at ~175 px (kFovyScale 0.6146 = 0.81 of the
Multi). With the Multi presets' fovy unchanged (cells 160 high) 99-101 px; with zoom 0.925 (tan(fovy/2)/0.925) and sh_y = 0 (like the Multi
presets of the bottom row) 90-94 px, base 133/291/449/607, centre x 160/1120: matches within 1-2 px. Comparisons in step7c_data (unpublished data)/.
