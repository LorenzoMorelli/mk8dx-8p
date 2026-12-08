# Step 6c – Flashes/white cells in the 8-player race (static analysis, main 4.0.1)

Sources: `../img/main.ann.asm`, `../img/main.bin`, existing logs (step2/6b), `src/program/main.cpp` (read only).
Verification: `step6c_data (unpublished data)/flash_verify.py` -> `flash_verify.txt`: **130 OK, 0 FAIL** (after §6).
asm extracts: `step6c_data/fn_6d1e40.asm` (post-processing), `fn_6ab60c.asm` (per-frame calc of R),
`fn_6a8fec_init.asm` (init of R), `fn_6b322c.asm` (subsystem with the groups).
Labels: [V] verified (static or log), [H] hypothesis/inference, [D] data from the user.

## 0. Summary
- [V] The starting hypothesis ("per-view post-processing data sized for 4/5") is **refuted for the renderer R**:
  every per-view structure of R that holds exposure, HDR, bloom/glare, groups and views is allocated with
  `[arg] = numViews`, which with `RenderSceneCreateHook` is 8 (log: `R+0xf0=8`, `R groups: count=8`).
  The indices are `view+0x8` (0..7) with a clamp to entry 0: no entry 4..7 ends up on top of entries 2..3.
- [V] There is, however, a per-view mechanism that distinguishes **only views 2 and 3**: the *time-slicing* of the 4P mode.
  In layout mode 2 (`mgr+0xbd8 == 2`) `0x3cd5c8` assigns to groups 0..3 the phase `+0x409 = 0,0,1,1` and sets
  `R+0x4239 = 2`. Every frame `0xafecc8` computes the state of the group: view drawn if `counter % 2 == phase`,
  otherwise the view is **not drawn** and a cached image (a "copy" texture taken from a global pool) is copied
  into its cell. The code is unrolled over 4 groups: groups 4..7 stay at `0xff` (drawn every frame).
  Log [V]: `g[0..7].408/409 = 00/00 00/00 00/01 00/01 | 00/ff 00/ff 00/ff 00/ff R+0x4239=02`.
- [H] The most likely cause (**medium** certainty, ~60%) is this "phase 1 + cache" path with 8 views: views 2,3
  are the only ones with phase 1. In the original 4P the phase matches the screen row (0,1 on top, 2,3 below); in the
  4x2 grid views 2,3 are in the top row but have the phase of the bottom row, while 4..7 (bottom row) are
  never skipped. It is a half-way configuration, not the original flow with N=8.
- What the static analysis still does NOT explain: the precise mechanism of the wrong content (cache overwritten in the
  pool, buffer per phase shared, exposure) and why views 0,1 (phase 0) stay correct. It must be measured (§4).

## 1. Per-view post-processing and lighting data (question 1)

### 1.1 Who allocates (everything in `0x6a8fec`, init of R, `[x26] = arg.numViews`)
| structure | where | capacity | evidence |
|---|---|---|---|
| R (0x5ec8 B) | `0x6a8f10` | – | `0x6a8f60 mov w0,#0x5ec8` [V] |
| views (0x3e0 B) | R+0xf8, count R+0xf0 | numViews | `0x6aa724`, `0x6aa78c` [V] |
| post-processing subsystem | R+0x39c8, init `0x6d1e40(obj, &numViews, heap, ..)` | – | `0x6aa1e0`, `0x6aa68c` [V] |
| ⤷ object +0x280 (0x9e0 B, init 0xabedb0) | | numViews | `0x6d1e90` [V] |
| ⤷ +0x290 (0x1518 B, 0xac3cbc), +0x2b0 (0x450, 0x6ec6d4), +0x2a0 (0x1a30, 0x640078), +0x2a8 (0xbb0, 0x70e0b8) | | numViews | `0x6d1ed8/0x6d1f4c/0x6d1f98/0x6d1ff0` [V] |
| ⤷ HDRCompose +0x2e0 (0x268 B, init 0x643c30, string "HDRCompose") | | numViews | `0x6d20c8/0x6d20d4` [V] |
| ⤷ **AutoExposure** +0x298 (0x978 B, init 0xabc784, string "AutoExposure"): entries of **0x1a20** at +0x1d8, count +0x1d0; per entry 2 textures 1x1 (ping-pong), 128x1 and 128x128 (luminance reduction) | | numViews | `0x6d2114/0x6d2120`, `0xabc7b8`, `0xabc824` [V] |
| ⤷ +0x2c8 (0x8fe0 B, 0xaaec78) | | numViews+1 | `0x6d2160` [V] |
| ⤷ +0x2d0 (0x7b0, 0xacb034), +0x2d8 (0x750, 0xac8a80) | | numViews | `0x6d21a8/0x6d21f4` [V] |
| ⤷ +0x2c0 array of pointers | | **global count** `[0x12b03b0]` (initial 1), not views | `0x6d2038` [V]; meaning [H] (display/core) |
| subsystem R+0x3fd0, init `0x6b322c` | | | `0x6aa208/0x6aa6d8` [V] |
| ⤷ [R+0x4218] entries 0x3d68 (0x6f7c14) | | numViews | `0x6b3278` [V] |
| ⤷ **groups** R+0x4220: count R+0x4228, entries 0x410 at R+0x4230, counter R+0x4238, phases R+0x4239 | | numViews | `0x6b32d8/0x6b34b4/0x6b34bc`, `0xafebcc`, `0xafec44` [V] |
| ⤷ entries 0xb80 at +0xd10 (R+0x4ce0) | | numViews | `0x6b3584/0x6b35ec` [V] |
| DLM (R+0x54b8, entries 0x3b8) | | numViews | step2_crash8v §3 [V] |

Strings found: `AutoExposure` (0xf0211b), `HDRCompose`, `cExposureTexture`, `cHDRImage`, `cBloom`, `Bloom`, `BloomObj`,
`GlareFilter`, `cLuminanceWeight/Param`, `gsys_areaenv_ExtConfExposure(Enable)`, `ExposureMid`, `PostEffect`. None
leads to an array with 4/5/6 seats: the post-processing agl/gsys classes receive `n` at init.

### 1.2 Who indexes
- AutoExposure: `0x6d2728 ldrb w10,[view,#0x8]` -> `entry = (n > idx) ? base + idx*0x1a20 : base` (clamp, `0x6d273c/0x6d2740`);
  same scheme in the functions 0xabcb50, 0xabcc00, 0xabcf0c, 0xabd32c, 0xabd770, 0xabd940 (index in w2) [V].
  The ping-pong flip (0xabc990) happens only for the entries processed in the frame (`+0x1a18`) [V].
- Groups: `0x6aba00-0x6aba18`, `0x6b3a54-0x6b3a6c`, `0x87e538`, `0xafed50`, `0xafee6c`: all `idx = view+0x8`, clamp [V].
- [V] With R at 8 views none of these structures has a capacity < 8. Views 4..7 have their own entries: they do **not** write
  onto entries 2..3 and views 2..3 do not read data of other views. The starting hypothesis is refuted for R.
- Outside R remain (already known, not related to colour): mgr+0x9c0.. 4 Sub, Scene 5 viewport, 0x108a2c `cmp #4`,
  0x3d230 `slot+2` (audio/effects, step2_renderlayers). None touches exposure/HDR.

## 2. Why exactly views 2 and 3 (question 2)

### 2.1 The 4P time-slicing [V static + log]
```
0x3cbf30 -> 0x3cd5c8(mgr, ...)            // only caller 0x3cbfc8
  R = [0x3c46d4()+0x298]
  if (!mgr[0xbe8] && mgr[0xbd8] == 2) {   // 4P mode
      g[0].409 = 0; g[1].409 = 0; g[2].409 = 1; g[3].409 = 1;   // unrolled, only 4 groups
      R[0x4239] = 2;                                            // 2 phases
  } else { g[0..3].409 = 0xff; R[0x4239] = 1; }
// groups 4..7: 0xff from init (0xafec6c strh 0xff00 on +0x408)

every frame, calc of R 0x6ab60c -> 0x6ab8dc -> 0xafecc8(R+0x4220):
  cnt = ++R[0x4238]
  for each group g:
     if (R[0x4239] < 2 || g.409 == -1) g.408 = 0            // always drawn
     else if (cnt % R[0x4239] == g.409) g.408 = 2           // draw and capture
     else if (g.cache) g.408 = 1                            // SKIPPED: show the cache
     else g.408 = 2
view loop 0x6aba18: view enabled = (g.408 != 1) -> 0x6bcd30 (view+0x388)
view draw 0x6b3a04 -> 0xafed3c: state 1 -> 0x64b868 copies g+0x8 (cache) into the cell;
                                    otherwise releases g.cache to the pool (0x64b024)
view end 0x6b57f8 -> 0xafee4c: state 2 -> g.cache = 0x64ae4c(pool [0x1306018], "copy", w, h of the view)
                                    and copies the view image into the cache
game: 0x87e538(engine, view) = (g.408 != 1) used by 0x522bf8 (updates skipped if view not drawn)
```
In the original 4P (MK8D 3-4 players at 30 fps per view): even frames views 0,1 (top row), odd frames views 2,3
(bottom row); the phase is the **screen half** (`+0x409` = row index in the 2x2 grid).

### 2.2 With 8 views (current build) [V log + H]
- The mode stays 2 (log `mode=2`), therefore: views 0,1 phase 0; **views 2,3 phase 1**; views 4..7 `0xff` (every frame).
  Even frame draws 0,1,4,5,6,7 and shows 2,3 from the cache; odd frame draws 2,3,4..7 and shows 0,1 from the cache.
- [H] Views 2,3 are the only ones with phase 1 and the only ones whose phase does not match their row (they sit in the top
  row with the phase of the bottom row). Views 4..7, in the bottom row, are the only ones never skipped. Any
  resource shared per phase/half (intermediate buffer of the half, pool textures acquired in the frame, per-frame data
  indexed with `R+0x5d1c`, which alternates every frame: `0x6ab640-0x6ab650`) is used in the odd frame by views
  2,3 **together with views 4..7 of the bottom row**, which never happens in the original game.
- [H] The content shown (white "overexposed" with cyan/pink silhouettes) is compatible with an invalid cache or HDR
  intermediate buffer (HDR/luminance data read as colour) or with an exposure computed on an empty luminance
  (adaptation towards RangeMax). With asynchronous shaders Eden skips the draws of the pipelines not ready: even a
  capture made in that frame stays wrong and the cell shows the cache one frame out of two (full magenta).
- [V] The variant "slot = 2 + k" on the structures of R is refuted: no view index is shifted; slots 2..5 of the
  layerSystem (Sub0..3) do not index data of R.
- Not explained: why views 0,1 (also skipped on alternate frames) stay correct. This is the reason for the medium
  certainty; the measurements of §4 separate it.

## 3. Fix faithful to the original flow (question 3)

### 3.1 Principle
The original game with N views in a grid assigns to each group the phase = row of the cell and `R+0x4239` = number of rows.
`0x3cd5c8` is unrolled over 4 groups: it must be extended to the 8 groups that already exist (count 8, no new memory).
Extension by row in the 4x2 grid: **phases 0,0,0,0,1,1,1,1**, `R+0x4239 = 2` (every frame 4 views drawn and
4 from the cache, like the 4P: same GPU load per frame as the original 4P, less than today, which draws 6).
Alternative for diagnosis only: all `0xff` and `R+0x4239 = 1` (no cache, 8 views every frame).

### 3.2 Hook (1 trampoline hook, no word patch)
`0x3cd5c8` first instruction `d10143ff` (`sub sp,sp,#0x50`), signature `void(mgr*, bool w1, bool w2, int32_t* x3)`.
The code is unrolled: it cannot be extended with word patches, the hook is needed.
```cpp
HOOK_DEFINE_TRAMPOLINE(HalfPhase8Hook) {                 /* 0x3cd5c8 d10143ff */
    static void Callback(uint8_t* mgr, bool a, bool b, int32_t* c) {
        Orig(mgr, a, b, c);
        uint8_t* eng = mk8dx::Fn<uint8_t* (*)()>(0x3c46d4)();
        uint8_t* R = eng ? *(uint8_t**)(eng + 0x298) : nullptr;      /* as 0x3cd5f0/0x3cd5f4 */
        if (!R || mgr != proto::mgr || !view8::split) return;
        if (mgr[0xbe8] || *(int32_t*)(mgr + 0xbd8) != 2) return;     /* only the 4P branch of 0x3cd5c8 */
        int n = *(int32_t*)(R + 0x4228); uint8_t* g = *(uint8_t**)(R + 0x4230);
        int used = 4 + proto::Used(); int cols = proto::Cols();
        if (!g || n < used) return;
        for (int i = 0; i < n; i++)
            g[i * 0x410 + 0x409] = (i < used) ? (uint8_t)(i / cols) : 0xff;   /* phase = row of the cell */
        R[0x4239] = 2;                                                /* 2 rows */
        Logging.Log("[mk8dx-8p] 6c: group phases %d views, rows 2", used);
    }
};
HalfPhase8Hook::InstallAtOffset(0x3cd5c8);
```
- `0x3cd5c8` is called only by `0x3cbf30` (mode/scene change). If R is recreated afterwards (RenderSceneCreateHook) the
  groups go back to `0xff` (init `0xafec6c`) until `0x3cd5c8` runs again: verify with the log of §4 M1 that the phases
  stay applied in the race; if not, reapply the same write in `proto::PerFrame` (idempotent, no cost).
- Memory: zero new allocations (groups already 8). Cache from the pool: 8 x 480x540 = 4 x 960x540, that is **the same budget
  as the original 4P** [H: 4 bytes/pixel, format 0x1a not decoded]; today 4 caches + 2 more views drawn per frame.
- Side effects [H]: `0x87e538` will make locals 4..7 skip the updates of the undrawn frames too,
  like locals 2,3 of the original 4P (game behaviour, not a workaround). Views 4..7 go to 30 fps per view
  like 0..3.
- `MK8DX_GROUPFIX` (step 6, today 0) wrote `.408` of groups 4..7 every frame: it conflicts with `0xafecc8`
  (which rewrites `.408` in the calc of R) and must be left at 0.

## 4. Measurements before the fix (log only, no GDB)
M1. Log in `proto::PerFrame` (runs after 0x3cc218, outside the calc of R) for the first 8 frames after activation and then
    every 600: `R+0x4238` (counter), `R+0x4239`, for i=0..7 `g.408`, `g.409`, `g+0` (cache) and `g+0x1d8/+0x1dc`
    (captured width/height, float, written at `0xafef8c/0xafefbc`). Expected today: 0,1 and 2,3 in state 2/1 alternating,
    4..7 state 0, caches non-null only for 0..3.
M2. Bisection with a build constant per test (same race, synchronous shaders, then asynchronous):
    - S0: current build (control: cells 3-4 white).
    - S1: all phases `0xff`, `R+0x4239=1` (no time-slicing). Cells 3-4 correct -> cause in the phase/cache path.
    - S2: phases by row 0,0,0,0,1,1,1,1 (proposed fix).
    - S3: phases by index 0,0,1,1,0,0,1,1 ("in pairs" extension): if S2 and S3 differ, the phase/row coherence matters.
    - S4: `MK8DX_ENABLE_EXTRA=0` with 8 locals (extra views off, R at 8): if cells 3-4 stay white, the extra
      views are not involved and only the phase matters.
M3. Exposure (only if S1 is not enough): every 60 frames for i=0..7 the AutoExposure entries
    `[[R+0x39c8+0x298]+0x1d8] + i*0x1a20`: `+0x1a10`, `+0x1a14`, `+0x1a18`; entries 2,3 with stuck indices or different from the
    others indicate a stale exposure.
M4. Confirm that original 1P and 4P (MK8DX_VIEWS=8 but 4 locals) do not show the glitch and log `R+0x4239=2`,
    phases 0,0,1,1 (4P) / `R+0x4239=1` (1P).

## 5. Uncertain points
- Exact mechanism of the wrong content (pool `[0x1306018]` and its capacity, possible per-half buffer, role of
  `R+0x5d1c`) not reconstructed; asymmetry 0,1 vs 2,3 not proven statically.
- Format/size of the cache (`0x64ae4c` -> `0x64a680`, format 0x1a) not decoded.
- Meaning of the global count `[0x12b03b0]` used at `0x6d2038` (initial value 1; also used by the layerSystem):
  not related to the views [H].
- Alternative cause to keep open (STATE, 4 Nov): race inline hook between a `cmp` and its `b.cond` with the old stub
  that did not save NZCV; the stub has been fixed, so a flash that persists with the new stub rules it out.
- The Switch 2 may not use time-slicing at 8; the assignment by row is the extension of the 4P criterion, not a
  datum of the Switch 2 game.

## 6. M2 results and new lead (4 Nov)

### 6.1 Results [D, coordinator/user; synchronous shaders, Mario Kart Stadium, MK8DX_HALF8 block in PerFrame]
| test | views drawn per frame | result |
|---|---|---|
| S0 current build (0,0,1,1 + 4..7 at 0xff) | 6 | P3/P4 white/washed out during the intro |
| S1 all 0xff, R+0x4239=1 | 8 | 7 cells out of 8 magenta/pink, stable; only view 7 correct |
| S2 phases by row 0,0,0,0,1,1,1,1 | 4 | almost all correct; intermittent purple flashes (e.g. 4,5,7 wrong, 6 correct) |
| original 4P | 2 | never glitches |

- **[V] The hypothesis of §2-3 is refuted** (time-slicing as the cause): without time-slicing (S1) the glitch gets worse. The fix
  of §3 stays valid only as a load reduction; it is not the fix of the glitch.
- The glitch grows with the number of views drawn in the same frame. In S1 only the last drawn view is saved:
  it is the "last writer wins" signature on a single resource written while the views are being recorded and read
  by the GPU afterwards. In S2 the glitch is intermittent and changes view from one frame to the next, so the order of the writes
  varies: compatible with the recording of the layer jobs in parallel on 2 cores (`0x667358`: priority > 10 in queue
  0 on 2 cores; the Subs and the extras have priority 600-602) [H].

### 6.2 Per-frame resources of the post-processing of R (coordinator's question 1) [V static]
I rechecked the inits of the effects created by `0x6d1e40`:
- AutoExposure (`[R+0x3c60]`), HDRCompose (`[R+0x3ca8]`, entries of 0x200 per view) and the objects `+0x2a0/+0x2a8/+0x2b0/+0x2c8`
  allocate arrays of **n = numViews** entries; they are indexed with the view index and a clamp.
- Bloom (`[R+0x3c48]`, init 0xabedb0) and the other effects `0xac3cbc`, `0xacb034`, `0xac8a80` do **not** use n for arrays:
  n ends up only in `0x644450`, which is a `ret`. They therefore have a single state per object (shader program, parameters),
  shared by all the views.
- AutoExposure also has two **single** GPU buffers of fixed size (`0x6000` and `2*0x800`, `0xabc8f8`/`0xabc944`) and at
  every per-view draw it calls `0xabc9dc(AE)` on the object, not on the entry. For the init they are static data (`0xabbe1c`,
  0x800 points) and global parameters, therefore in principle equal for all the views.
- Per-frame counters of R+0x4d00 (`+0x758/+0x768`, zeroed at `0x6ce7f8`): capacity 0x400, not related to the views.
  Per-frame index `R+0x5d1c` (`0x6ab640`) → `0x6ce7cc` / `0x71fa1c`: double buffer per frame, not per view.
- **Conclusion [V/H]:** there is no fixed 2/4 capacity tied to the "views per frame" in the objects of R. The only
  resources shared among the views in the same frame are:
  1. the single state of the effects without an array (Bloom/Glare/…);
  2. the global texture pool `[0x1306018]` (post-processing temporaries and "copy" caches), which is **not**
     recreated with R and whose memory is decided at startup.

  Neither of the two is proven guilty statically.

### 6.3 "Regression from the menu" lead (step 5b / step 7 B) [H, priority]
The user's datum (clean 8-player race at step 6b, 3 Nov) moves the priority to the **persistent** effects of the menu
hooks. Static state of each:
| hook / option | persists in the race? | possible effect on colour |
|---|---|---|
| **HeapCreateHook** `0x605130` with `MK8DX_P7_REC16` (= MENU3D8): startup TaskHeap (scene type -1, lr 0x603290) `0x15b00000 -> 0x19500000` (+58 MiB) | **yes**, for the whole session: the heap is born at startup | less memory for everything allocated afterwards: scene heap of R (automatic size, `RenderEngine::MainModelSceneHeap`), texture pool `[0x1306018]`, GPU buffers. With 8 views more temporaries per frame are needed: an exhausted or fragmented pool returns reused/aliased textures → random colours (magenta), worse with more views. **Main candidate** |
| HeapCreateHook menu scene `0xd200000 -> MK8DX_P7_MENUHEAP` | no (heap of the menu task, freed) | fragmentation of the parent heap [H] |
| **ModelCreateHook** `0x69bb0c` with MENU3D8: `rlm::sceneType != 3` includes -1 (startup): turns off bits 4..7 (`0x68fa38`) of all the resident models created at startup | **yes** (resident models) | only visibility in views 4..7 (global coin, possible environment models/shared probes). It does not explain the tint of views 0..3 in S1, but it must be excluded: an environment model invisible in views 4..7 changes light and reflections only there |
| RenderSceneCreateHook at 8 views in the menu (MENU3D8 && MENUR8) | no: R destroyed and recreated at every scene | fragmentation of heap and pool [H] |
| DrawObjHook `0x6e2430` | no: in the race it only calls Orig (branch `drawreg::menu8 && sceneType != 3`) [V code] | none |
| rec16 lists (records 12..15) | yes (loader) | memory [H] |
| order8 E1 in the menu (`m3d8::shown`) | no: in the race rank as at step 6b | none |
| layer+0xde4 (COPY_DE4) | only bit 0x2/0x4, in the race as at step 6b | none |

State that R and the post-processing share between menu and race: **only the pool `[0x1306018]` and the memory of the
parent heaps** (R, effects and groups are recreated per scene with `0x6a8f10`). For this reason the heap/pool lead is consistent with
"regression from the menu" and with "gets worse with the number of views per frame".

### 6.4 Decisive measurements (light logs, no GDB in the hot paths)
- **M5, bisection on the builds (first of all):** MENU3D8=0 (already in progress). If the glitch disappears:
  - a) MENU3D8=1 with `-DMK8DX_P7_REC16=0`: isolates the widening of the startup TaskHeap;
  - b) MENU3D8=1 with the ModelCreateHook part (loop `0x68fa38` b=4..7) limited to `rlm::sceneType == 1`: isolates the
    masks of the startup models.
- **M6, memory (already almost ready):** HeapCreateHook logs the heaps ≥ 1 MiB with "allocatable before". Compare between
  MENU3D8=0 and 1:
  - the line of `RenderEngine::MainModelSceneHeap` of the race (size and allocatable);
  - the line "measure: ... mem used" of PerFrame.

  Add a log-only trampoline on `0x64ae4c` (pool acquire, first instruction `d10143ff`) that counts, per race
  frame, the acquisitions and the null returns. Alternatively, to avoid touching a hot path: an atomic counter
  and a log every 600 frames.
- **M7, guilty effect:** in `proto::PerFrame` (after 0x3cc218) write every frame
  `uint8_t* ae = *(uint8_t**)(R + 0x3c60); if (ae) ae[0x840] = 0;`.
  `+0x840` is the IsEnable flag read at 0xabcb68/0xabcc28/0xabcf30/0xabd78c/0xabd964 and by 0x6d270c (HDRCompose). If the
  tint disappears, the cause is in the exposure; otherwise repeat on the Bloom (`[R+0x3c48]`, enable flag
  `+0x798` written to 1 at init 0xabee30 [H]).
- **M8, parallelism:** in LayerDrawJobHook save into a static array (slot, core = `svcGetCurrentProcessorNumber`,
  tick) for the 3D layers in the first 4 frames after activation, and log once. Two views recorded together on different
  cores plus a single shared state would explain the intermittency of S2.

### 6.5 Fix (conditional on the measurements)
- If M5a confirms it (startup TaskHeap): move records 12..15 of rec16 into a heap allocated only in the menu and
  freed before the race, or subtract the same space from BackgroundLoad instead of widening the startup
  TaskHeap. Goal: free memory on entering the race identical to step 6b. No word patch on the post-processing.
- If M5b confirms it: limit the loop `0x68fa38(model, false, 4..7)` of ModelCreateHook to `rlm::sceneType == 1`
  (menu models), as the comment of step 7 B foresaw, and not to the resident startup models.
- If M7 confirms it (exposure, independent of the menu): the M3 measurements on the AE entries are needed before proposing a
  patch; statically the entries are already 8.

### 6.6 Certainty
- Time-slicing as the cause: refuted [D].
- Fixed capacity for "views per frame" in the objects of R: not found [V static]; not excluded in the pool `[0x1306018]` [H].
- Most likely cause: memory reduced by the heaps widened at startup by MENU3D8/REC16 → texture pool/scene heap
  insufficient with 8 views. **Low-medium** certainty (~40%), to be decided with M5/M6.

## 7. Runtime bisection (4 Nov 2026, afternoon) [D, eyeball assessment by the user, 8-player race at Mario Kart Stadium]
| build | flashes |
|---|---|
| MENU3D8=1 complete (REC16+RING9) | frequent (white/purple cells), worse with asynchronous shaders |
| HALF8=1 (8 views per frame) | 7 cells out of 8 magenta, only view 7 correct |
| HALF8=2 (phases by row, 4 views per frame) | almost clean, scattered purple flashes |
| MENU3D8=0 | clean (one mini flash) |
| MENU3D8=1, REC16=0 | clean; check repeated: 3 flashes in a long race, and flash in at least one view when opening the pause menu |
| REC16=1, REC16GATE=1 (records 12..15 only in the menu) | more frequent flashes |
| REC16=1, RECMEM=0 (no widened heap) | flashes, less frequent |
| REC16=1, RECHOOKS=0 (no list hooks, widened heaps) | frequent flashes |
| REC16=1, RECHOOKS=0, RECMEM=0 (only sys 0x9a50 -> 0xb4f0, +6.8 KB) | frequent flashes |
Conclusion [strong H]: latent glitch sensitive to the memory layout (or to timing), already present before (STATE 3 Nov: flashes "since
some build"), made more visible by small shifts of the startup allocations; it grows with the views drawn per frame. Build options
for the bisection: MK8DX_HALF8, MK8DX_P7_REC16GATE, MK8DX_P7_RECMEM, MK8DX_P7_RECHOOKS (default = normal behaviour).
