# Step 13 – audio listeners for 5-8 players (issue #3): analysis and patch plan

Status: step 1, the W step (env8) and step 3 (8 listeners) implemented and verified in Eden (11 Dec 2026, B.9); listening test
by the maintainer and hardware load test still open.
Plan written 10 Dec 2026. Static analysis of main 4.0.1 by three Opus subagents plus Eden measurements with
temporary log hooks (MK8DX_LOG build, not committed). [V] = verified (address, word read from main.bin, or log), [H] = hypothesis.
Instruction mnemonics are omitted from the appendices on purpose (addresses, original and new words only).

## Summary
- **Cause** [V log]: the race audio has one listener per Scene viewport, at most 4 (count 4 at 0x8856c in mode 2). With the mod
  locals 4..7 have no listener: their K (per-kart sound object) has K+0x1628 = -1 and K+0x1641 = 0, the same as a CPU kart, so
  - the sound-link path refuses bit-21 sounds (slash wind, slipstream dash, …) and requests them again every frame;
  - the owner gate vt+0x110 (0xac978 -> 0xa5dd0, bit-24 distance cull over listeners 0..3) refuses their voices, coins and boosts
    when they are far from the P1-P4 cameras;
  - listener pan/volume come from fixed 4P tables, so listener 3 (P4, bottom-left cell in 3x2) is panned right (+0.75).
- **Fix**: 8 listeners following the game's own path: engine capacity 8, every per-listener [4] structure extended to [8]
  (AE listeners, kart manager M, every sound object, course sound manager X, BGM manager B), listener i >= 4 follows local i's
  kart and cell camera, pan/volume tables for 5..8 players, clamps #4 -> #8.

## Measurements (Eden, 6P race)
- SetListenerCount 0x768f0: n=4; listener pans = 4P tables (listener 3: +0xec 0.75, +0xf4 0.75).
- K of locals 0..3: K+0x1628 = 0..3, K+0x1641 = 1. Locals 4,5: K+0x1628 = -1, K+0x1641 = 0. K+0x1640 = 1 for all.
- Mixer mute site 0xbb5f8 (orr w8,w8,#4): never hit in any run.
- 0xa5810 (path B bit-21 gate in 0xa57cc): hit once per race.
- Per-name counts of requests (p = played, r = refused by bit 21 vs K+0x1641, v = refused by owner vt+0x110 / 0xac978 -> 0xa5dd0):
  - Path C (sound link 0xacd5c): P5 SE_KT_SLASH_WIND 0/137/0, SE_KT_SLIP_STREAM_DASH 0/61/0, SE_KT_START_HOVERZONE 0/1/0 (P1 plays each
    once: 1/0/0, then the hold continues; a refused one is requested again every frame -> large r counts). P5/P6 also refused by vt:
    GND_LAND_00, SE_KT_DASH_BOARD, SE_KT_DASH_COIN, SE_KT_DASH_KINOKO, SE_OBJ_COIN_GET_PL_*.
  - Path B (voices 0xa5634): P5/P6 VOICE_DASH_S_*, VOICE_SLIP_STREAM_*, VOICE_DASH_* refused by vt+0x110 (0/0/1..2); P1 plays them.
  - Path A (0xa5ab8): engine loops/idle/dash of all karts played (P5 LOOP_K_Btl 497/0/0 etc.), almost no refusals.
- Run-to-run: when P5/P6 were far from P1-P4 the bit-21 refusals reached 416/258 (slash wind / slipstream active longer); vt refusals
  grow with distance [H: bit-24 distance cull against listeners 0..3 in 0xa5dd0].
- Item box sounds did not appear among K-owned requests on paths A/B/C (HUD 2D or object-owned [H]).

## Maintainer decisions (10 Dec 2026)
- Volume +0xf0 per listener for 5/6/7/8 players: continue the game's step (1.0, 0.9, 0.85, 0.8): **0.75 / 0.70 / 0.65 / 0.60**,
  same value for every listener.
- Incomplete last row (5P, 7P): **strict column of the cell** for the 3D offset (the 3P rule centres one lone player; with 5P/7P the
  bottom row holds 2/3 players in real columns).

## Maintainer decisions (11 Dec 2026)
Rule: follow the original as closely as possible; where the game has no 5..8 values, extend the rule of its 4P tables.
- **Pan pair of owned voices +0xe4/+0xe8** (read at 0xbb878..0xbb89c, see "Final plan"): the 4P rule of the game: top row = centre
  of the column (as +0xf4), bottom row = column centre / 3 (4P: P3 -0.25, P4 +0.25 vs +0xf4 -0.75/+0.75); +0xe8 = +0xf8.
- **Width +0xf8 (and +0xe8) = 0.5 for 5..8**, the value the game uses in every mode (2P, 3P, 4P). This replaces the earlier
  [H rule] "column spacing / 3" (0.25 / 0.1667).
- **W (environment effects, water) gets capacity 8** (the game always creates the maximum, 4, also in 1P/2P), and the W step is
  implemented before the step 3 activation.

## Pan / volume tables (cells from proto::Cell: cols 3 for 5-6, 4 for 7-8; cell i = local i, column i % cols)
Own pan +0xec (0x758ec, also 0x7586c): column-major order spread evenly. The game's tables [V]: 2P ±0.5, 3P {-0.5, +0.5, 0}
(order P1,P3,P2 over -0.5..+0.5), 4P {-0.75, +0.25, -0.25, +0.75} (order P1,P3,P2,P4 over -0.75..+0.75). The column-major order is
the game's; the range ±0.75 for 5..8 (the 4P range) is a design choice, not derivable from the game.
3D offset +0xf4 (voices without an owner SO): centre of the cell's column, -0.75 + 1.5*(i%cols)/(cols-1).
Owned-voice offset +0xe4: +0xf4 in the top row, +0xf4 / 3 in the bottom row (row = i / cols), as the game's 4P table 0xf20ba0.
Width +0xf8 = +0xe8 = 0.5 (game value in every mode). Volume +0xf0: maintainer decision above.

| n | own pan +0xec P1..Pn | 3D offset +0xf4 P1..Pn | owned-voice offset +0xe4 P1..Pn | width +0xf8 / +0xe8 | volume +0xf0 |
|---|---|---|---|---|---|
| 5 | -0.75, 0, 0.75, -0.375, 0.375 | -0.75, 0, 0.75, -0.75, 0 | -0.75, 0, 0.75, -0.25, 0 | 0.5 | 0.75 |
| 6 | -0.75, -0.15, 0.45, -0.45, 0.15, 0.75 | -0.75, 0, 0.75, -0.75, 0, 0.75 | -0.75, 0, 0.75, -0.25, 0, 0.25 | 0.5 | 0.70 |
| 7 | -0.75, -0.25, 0.25, 0.75, -0.5, 0, 0.5 | -0.75, -0.25, 0.25, 0.75, -0.75, -0.25, 0.25 | -0.75, -0.25, 0.25, 0.75, -0.25, -0.0833, 0.0833 | 0.5 | 0.65 |
| 8 | -0.75, -0.321, 0.107, 0.536, -0.536, -0.107, 0.321, 0.75 | -0.75, -0.25, 0.25, 0.75 (both rows) | -0.75, -0.25, 0.25, 0.75, -0.25, -0.0833, 0.0833, 0.25 | 0.5 | 0.60 |

Rule check against the game [V]: own pan, +0xf4 and +0xe4 give the 4P tables exactly; 3P differs on purpose (the game spans ±0.5
and centres P3; 5P/7P use the strict column).

Own pan order (column-major): 5P P1,P4,P2,P5,P3; 6P P1,P4,P2,P5,P3,P6; 7P P1,P5,P2,P6,P3,P7,P4; 8P P1,P5,P2,P6,P3,P7,P4,P8.

# Part 1 – listeners, sound objects, kart manager (plan of the first analysis)
## 0. Where the game limits audio to 4

| Limit | Site | Word | Note |
|---|---|---|---|
| engine capacity default 4 | 0x73f634 `orr w8,wzr,#4` | 321e03e8 [V] | stored to cfg+0x20 (0x73f650) and cfg+0xbc (0x73f66c) |
| listener count passed to the manager | 0x8856c `orr w1,wzr,#4` | 321e03e1 [V] | 0x884ec: 3 if raceMgr+0x178==3, else 4 |
| AE layout: 4 listeners unrolled, tail at +0x590 | ctor 0x75d10, 0x75fe4 | [V] | AE size 0x620 at 0x77f84 |
| per-index clamps `cmp #4; csel ...,xzr` | 80 sites, appendix A4 | [V] | index >= 4 falls back to listener 0 |
| pan/volume tables for n = 1..4 | 0x758ec, 0x7586c | [V] | n outside 2..4 is treated as 1 player |
| kart -> listener lookup unrolled over 4 viewports | 0x76bf0 | [V] | |
| per-listener [4] arrays in M, SO, X, B | appendix | [V] | |

## 1. Per-listener data inventory

| Group | Data | Owner / allocation | Access sites | Patch kind |
|---|---|---|---|---|
| G1 engine listeners | n x 0x1b8 ("Window%d"), per-handle n x 0x98 outputs | engine, cap from cfg+0x20 | 0x73fdd8 -> 0x74ffec; 0x759c08 | 1 word (default 4 -> 8) |
| G2 AE listeners | 0x140 B each, [4] at AE+0x90 | AE (0x77f48, heap x20) | ~165 madd/stride sites | none for the array: tail moves instead (below) |
| G3 AE tail | AE+0x590..0x620 (flags 0x5f0, 0x598, 0x5a0, 0x608..0x60b, 0x610 ptr, 0x618 f32) | AE | 151 imm sites in 23 functions (A3) | 151 word patches (+0x500), all encodable [V] |
| G4 M+0xf0 s32[4] listener->kart | M (kart8 already 0x3080) | 0xaa06c/078/2c8/2fc/350/35c | 5 words + 1 inline (stp at 0xaa2c8 cannot encode 0x3060) |
| G5 SO per-listener f32[4] x4 (+0xcc dist, +0xdc prev, +0xec dist^2, +0xfc doppler) | every SO, contiguous to +0x10c | 13 indexed sites (A5) | inline hooks (no free room in SO) |
| G6 SO per-listener vec3 [4] at SO+0x9c stride 0xc | SO | only writer 0xa7008 (clamp 0xa7080); no reader found [H] | clamp only if readers stay absent; see risks |
| G7 X arrays (+0xb8, +0xf0, +0x1e8, +0x1f8, +0x304, +0x460, +0x4b0) | X 0x590 B (0x9c320) | ~25 sites (A6) | own step (enlarge X, relocate) |
| G8 B +0x1cc [4]x0xc | B 0x1080 B (0x9c370) | ~45 sites in 0x7eaa4..0x84760 | own step |
| G9 count-keyed tables | 0xf21e40 voice limits, 0xf22d14 (M+0x110) | | decision items (section 4) |

### G3 decision: move the AE tail, not the listener array
Listener[8] = AE+0x90..0xa90; tail 0x590..0x620 -> 0xa90..0xb20; AE size 0xb20.
- 0x77f84 `mov w0,#0x620` 5280c400 -> `mov w0,#0xb20` 52816400.
- 0x75d6c memset `mov w2,#0x500` 5280a002 -> `mov w2,#0xa00` 52814002.
- 0x75fe4 (listener ctor, unrolled x4, only caller 0x75d80): trampoline `Orig(p); Orig(p+0x500);`.
- 151 tail sites +0x500 (A3). All madd-based listener accesses stay unchanged.
- 0xac118 `add x8,x8,#0x5c8` 91172108 -> `#0xac8` 912b2108: the K ctor stores the address of a tail curve-param block (AE+0x5c8)
  into K+0x58, read by 0xa6ed4 / 0xa6f60 and passed as x2 to 0x76b38 (default when null: AE+0xaa0, a kTail site). Missed by the
  A3 scan, which only listed ld/st immediates: found in Eden (null read in 0x76b38 at the first race load) [V]. A scan of the 45
  `add #0x590..0x61f` in 0x70000..0xc0000 found no other AE site (other classes, rodata/string addresses, pools, X, K) [V].
- Moving the array instead needs ~165 patches and hits ldp imm7 limits (0x77c00, 0xa7090): rejected.
- Reset loop 0x76624 (called from 0x764c8 and 0x768f0): x25 = AE+x20, writes AE+0x1d0.. = listeners 1..3 for x20 = 0,0x140,0x280; `cmp x20,#0x3c0` at 0x76734 (f10f029f) -> #0x8c0 (f123029f) covers listeners 1..7 [V].

### G5 SO proposal (C)
- Pool alloc 0xa4ee8 `orr w0,wzr,#0x7c0` 321a13e0 -> `mov w0,#0x840` 52810800 (+0x80 per SO).
- Ext = [SO+0x150]+0x7c0, layout ext[k][4] for k = cc,dc,ec,fc, entries i-4.
- Init: inline at 0xa4f40 (x0 = pool): fill dist 10000, prev 10000, dist^2 1e8, doppler 0.
- One inline hook on each instruction after `add xB, SO, xI, lsl #2`: if xI >= 4 set xB = Ext + (xI-4)*4 - 0xcc (so `[xB,#0xcc+k*0x10]` = ext[k][i-4]). Ext null -> xI forced to 0.
  Sites (hook at the access after the add): 0xa5ed8, 0xa6970, 0xa6b0c, 0xa6bb8, 0xa6cb0, 0xa6d08, 0xa6d68, 0xa6e1c, 0xa6e64, 0xa6ec8, 0xb6e48, 0xba040 (12) [V words A5].
  0xa6d68 `mov x22,x21` covers the write-back group a6d6c..a6d9c.
- Clamps -> #8 together: a5ecc, a6964, a6984, a6aac, a6b58, a6ca4, a6cfc, a6d5c, a6e0c, a6e54, a6eb8, b6e3c, b9fe4, ba034.
- No register-offset forms found [V scan 0xa0000-0xd0000].

## 2. Engine capacity
- Config defaults built in 0x73f610; capacity = cfg+0x20 = 4 (0x73f634) [V]. Patch 321e03e8 -> `orr w8,wzr,#8`? No: 0x73f634's w8 is also stored to cfg+0xbc (meaning unknown [H]).
  Preferred: inline hook at 0x87fb8 (`bl 0x73fa80`, 941adeb2) setting [x0+0x20] = 8 (config at sp+0x30 of 0x87ce4). Leaves cfg+0xbc at 4.
- Growth: engine listeners 4 x 0x1b8 = 0x6e0 B; per handle 4 x 0x98 = 0x260 B x H handles (pool init 0x75afc8, once).
  Audio heap "aal_Sound" 16 MiB (0x87a1c, sys+0x2e8). AE +0x500, SO +0x80 each.
- Measure in Eden: H (log LM+0x38 and handle count after 0x75afc8), heap MaxAlloc of sys+0x2e8 at boot and race start, before/after.

## 3. Listener -> view mapping in 0x76dfc (x21 = AE, x24 = i)
- x25 = clamp4(i) (0x7723c) indexes both AE and director [4] arrays; x27 = clamp5(i) (0x772b8) indexes Scene viewports.
- D1': AE index -> x24 (21 madd Rn patches, A1, word - 0x20); x25 stays clamp4 for the director (RLM [4] arrays, never OOB).
- h1 inline at 0x772c0 (34000088): if split && i >= 4: X27 = i-4 and [x29-0xd0] = hud8::extraVp - 0x38 (Scene base so that +0x38+(i-4)*0x18 = extraVp[i-4]). Restore: the Scene pointer is reloaded only at 0x77190/0x772f0 within the loop [V]; hook must restore the real Scene for the next i < 4 iteration (store original at i==0) [H: order is ascending, so after i>=4 no i<4 follows; still restore at loop exit via 0x76f20 path].
- h4 trampoline on 0xc97e8 (first word 93407c2b, only caller 0x77598): w1 >= 4 && split -> compute from proto::cam[w1-4]: pos = eye+(at-eye)*f, outAt = eye, matrix rows from the cell view matrix, t = -R*pos. Else Orig.
- h2 optional inline at 0x772a4 (f9400008): X0 = proto::proj[i-4] (fovy for cells >= 4).
- 0x76f20 clamp #4 -> #8. View-stack check (0x771bc/0x771d4) uses view 0 for cells >= 4 [H].
- 1-4P: all hooks test `i >= 4 && view8::split`; madd Rn change is a no-op for i < 4 (x24 == x25). Byte-identical behaviour [V by construction].
- Kart -> listener 0x76bf0 (f81e0ff3, only caller 0xaa328): trampoline; if Orig == -1 && split, first extraVp[j] with (active|2)==3 && kart == arg -> 4+j.

## 4. Pan / volume for 5..8
Superseded by "Final plan" (11 Dec 2026). See "Pan / volume tables" above. Implementation: trampoline 0x758ec (6dbc23e9) and 0x7586c (1e2703e0): n in 5..8 -> table values, else Orig.
Open decision items: 0xf21e40 voice-limit column (n >= 5 -> runtime defaults) and 0xa9fe4 M+0x110 (n 5..8 -> 3 like 1P; proposal 5 like 4P [H]).

## 5. Ordered patch table
### Step 1 - infrastructure, count stays 4 (no audible change)
| # | Address | Orig | New / hook | Purpose |
|---|---|---|---|---|
| 1 | 0x87fb8 | 941adeb2 | inline: [X0+0x20]=8 | engine capacity 8 |
| 2 | 0x77f84 | 5280c400 | 52816400 | AE size 0xb20 |
| 3 | 0x75d6c | 5280a002 | 52814002 | memset 0xa00 |
| 4 | 0x75fe4 | fc1b0fe8 | trampoline Orig(p),Orig(p+0x500) | ctor listeners 4..7 |
| 5 | A3 (151) | | imm +0x500 | tail move |
| 6 | 0x76734 | f10f029f | f123029f | reset loop to 8 |
| 7 | 0xa4ee8 | 321a13e0 | 52810800 | SO pool +0x80 |
| 8 | 0xa4f40 | f900aa60 | inline init ext | SO ext init |
| 9 | 12 SO sites | A5 | inline redirect | SO ext |
| 10 | 0xaa078 / 0xaa2fc / 0xaa35c | b940f108 / b900f269 / b900f128 | b9706108 / b9306269 / b9306128 | M+0xf0 -> M+0x3060 |
| 11 | 0xaa2cc | eb1602ff | inline fill M+0x3060..0x3080 = -1 | replaces stp at 0xaa2c8 |
| 12 | 0xac118 | 91172108 | 912b2108 | K+0x58 = AE+0xac8 (tail curve params) |
Log: `aud8: cap 8`, `aud8: AE 0x%p size 0xb20`, H and heap MaxAlloc; 4P race: identical sound, `AE+0x6c=4`.
### Step 2 - X/B extension
See Part 2 (no interim guard).
### Step 3 - activation
Superseded by "Final plan" part B (11 Dec 2026); kept as the first outline.
| # | Address | Orig | New / hook | Purpose |
|---|---|---|---|---|
| 1 | 0x88570 | 97ffb8e0 | inline: W1 = raceMgr+0x178 if 5..8 | listener count N |
| 2 | A4 clamps (AE, SO, M) | 7100x0xx | #8 | indexes 4..7 |
| 3 | A1 (21) | 9b..57.. | word - 0x20 | AE index unclamped |
| 4 | 0x772c0 | 34000088 | inline h1 | Scene viewport for cells 5-8 |
| 5 | 0xc97e8 | 93407c2b | trampoline h4 | listener pose from cell camera |
| 6 | 0x772a4 | f9400008 | inline h2 (optional) | fovy |
| 7 | 0x76bf0 | f81e0ff3 | trampoline | kart -> listener 4..7 |
| 8 | 0xaa06c / 0xaa350 | 7100103f / 7100101f | 7100203f / 7100201f | M clamps |
| 9 | 0x758ec / 0x7586c | 6dbc23e9 / 1e2703e0 | trampolines | pan/volume 5..8 |
Clamps NOT to raise: director 0xc8d64..0xce3c4 (RLM [4] arrays) except 0xc97ec handled by h4.
Log per race start: `aud8: n=%d`, per listener `L%d kart %d vp %d pan %.2f vol %.2f`; expected 8P: kart ids = local karts, vp 1..8.

### 4P-unchanged checklist
- count path: 0x88570 hook acts only for 5..8. Pan trampolines Orig for n <= 4.
- tail move and clamps #8: values < 4 unchanged; SO hooks only when xI >= 4.
- madd Rn x24 vs x25 equal for i < 4. h1/h4/76bf0 test split && i >= 4.
- Memory layout changes (AE, SO, engine) are the only 4P difference: measure heap.

### Trampolines
Current 332/655 (log), 327 release. Estimate: step 1 ~16 (1+1+1+12+1), step 3 ~7, X/B ~10-20 -> ~370/655.

## 6. Risks
- Unmapped reads crash on hardware: never index RLM/director [4] arrays with 4..7 (x25 kept clamped). Test with the GDB stub.
- A missed tail access corrupts listener 4: GDB watchpoint on AE+0x590..0x5a0 in a 4P race.
- G6 (SO+0x9c vec3) unclear: if a reader exists, index 4..7 overflows into +0xc0..: keep clamp 0xa7080 at 4 until resolved.
- Memory: +0x500 AE, +0x6e0 engine, +0x260*H, +0x80 per SO, X/B growth; 16 MiB audio heap headroom to measure.
- Threads: listener data written on the game thread (0x76dfc) read by the mixer [H]; tail move does not change this.


# Part 2 – course sound manager X and BGM manager B
## 0. Corrections to Part 1
- The 0x590-byte object created at 0x9c320 is stored at **G+0x878**, not G+0x870 [V 0x9c378 `str x20,[x19,#0x878]`, ctor 0x8db94
  called at 0x9c334]. G+0x870 holds a 0x70-byte object (ctor 0x95d34) [V 0x9c328]. "X" below = G+0x878.
- B (0x1080 B, ctor 0x7eaa4) is stored at G+0x880 and G+0x98 [V 0x9c3c0, 0x9c3c4].
- X does not only hold flat [4] arrays: it owns 4 per-listener pools, and three of its pooled sub-objects plus its emitter objects
  carry per-listener [4] data (sections 1.2-1.5). The step-2 estimate "~25 X sites" is far too low.

## 1. What X and B are

### 1.1 X = course ambient / area sound manager ("course SE")
- Alloc 0x590 B at 0x9c320, ctor 0x8db94 (base ctor 0x7a90e0), vtable 0x11b5cc8 (GOT 0x12fb5b8): +0x10 dtor-like 0x95894,
  +0x20 0x8dfc8 (dtor), +0x30 0x8e424 (pool setup), +0x40 **0x92388 (per-frame update)** [V vtable dump].
- Course data loaded by 0x8ebd0 (from 0x113a88): emitters, areas, zones read from the course sound table [V calls 0x8efa0,
  0x8ec48, 0x8f9c4].
- Per frame (0x92388): 0x8fcf8 (per-listener frame counters/state reset, unrolled x4) -> reset of every emitter's per-listener
  data (0x923d8..0x92528) -> 0x925c8 (copies listener count AE+0x6c to X+0x498, listener volume AE+0x184+i*0x140 to X+0xb8[i],
  listener kart AE+0xe0+i*0x140 to X+0x460[i]) -> 0x92860 (0x93114 underwater/BGM zone, 0x93250 point sources, 0x936ec areas,
  then emitter X+0x1d0 for every listener) -> 0x94378 per emitter (mixes the per-listener contributions) -> 0x92914 (listener
  filter params into AE+0x1a0/0x1c0/0x1e0 of each listener) -> 0x92a3c / 0x92c20 (region tests, AE listener+0x12c bitmask) ->
  0x92e6c (per-listener BGM zone -> B 0x83c74). 0x94be0 (from G 0x9d504) updates the per-listener pool items [V].
- All listener loops are bounded by X+0x498 (= AE+0x6c, or 1 when AE+0x609/0x60b are set) [V 0x925f8..0x92688], so with step 3
  (AE+0x6c = N) X runs every loop for N listeners: every per-listener array must hold 8 entries.

### 1.2 X fields that are per-listener [4] (no room after any of them)
| Field | Elem | Meaning [H unless stated] | Followed by | New location (8 entries) |
|---|---|---|---|---|
| +0x68 s32[4] | 4 | frames since the listener's kart sound was idle (init 10000, ++ in 0x8fcf8) [V] | +0x78 pool | +0x6e8 |
| +0xb8 f32[4] | 4 | copy of AE listener+0xf4 (volume) [V 0x9266c] | +0xc8 pool | +0x708 |
| +0xe8 [4] x 0x20 | 0x20 | per-listener pools of 30 x 0x88 B "listener voice" items (alloc 0x10e0 each, 0x8e8a0 loop) [V] | +0x168 pool | +0x5a8 |
| +0x1e8 s32[4] | 4 | current BGM zone id per listener [V 0x93038, 0x930e4 -> B] | +0x1f8 | +0x728 |
| +0x1f8 s32[4] | 4 | previous zone id [V 0x92778, 0x93040] | +0x208 | +0x748 |
| +0x208 f32[4] | 4 | zone fade value passed to B [V 0x930d0] | +0x218 flag | +0x768 |
| +0x304 [4] x 0x14 | 0x14 | per-listener zone/filter state {s32 id, f32 x3 (+0xc init 1.0), u8 x3} [V ctor, 0x93184] | +0x354 pad, +0x358 objs | +0x7ac |
| +0x460 u64[4] | 8 | kart sound object K of listener i (AE listener+0x50) [V 0x926ec] | +0x480 | +0x6a8 |
| +0x4a0 s32[4] | 4 | last area id per listener (init -1) [V 0x92f70] | +0x4b0 | +0x788 |
| +0x4b0 u8[4] | 1 | "underwater" filter on per listener [V 0x93d00] | +0x4b4 | +0x590 |
| +0x4b4 u8[4] | 1 | second filter flag per listener [V 0x940b4] | +0x4b8 flag | +0x598 |
Scalars that stay: +0x450 AE, +0x458 G, +0x480 main kart, +0x494 mode, +0x498 count, +0x49c main listener, +0x4b8..0x4bb.

### 1.3 X pooled sub-objects with per-listener data
| Pool (X field, alloc) | Item | Per-listener data | Room | Accesses |
|---|---|---|---|---|
| point sources X+0xc8 (0x5a0 at 0x8e448: 30 x 0x28) | 0x28 | +0x20 u8[4] "in range of listener i" | +0x24..0x27 never accessed [H] | clear 0x8f104, 0x93364; set 0x933ac; read 0x933b8 [V] |
| zones X+0x168 (0x280 at 0x8e56c: 20 x 0x18) | 0x18 | +0x14 u8[4] | none (item end) | clear 0x939f8; set 0x93ab4 [V]; no reader found [H] |
| regions X+0x1a8 (0xf0 at 0x8e71c: 10 x 0x10) | 0x10 | +0xc u8[4] | none (item end) | clear 0x92c7c, 0x8ec94; set 0x92e2c [V]; no reader found [H] |
| emitters E, X+0x98 (0x1590 at 0x8e7a0: 10 x 0x220, ctor 0x95a80) | 0x220 | +0x17c, +0x18c, +0x19c f32[4]; +0x210 u8[4] | none (E packed to 0x21f) | below [V] |
| per-listener pools X+0xe8[i] (30 x 0x88) | 0x88 | none (one pool per listener) | - | - |
Emitter accesses: write 0x94340..0x94358 (index w20 = listener, unclamped), read 0x94414, 0x94430 (`ldrb w9,[x23,x22]`,
x23 = E+0x210) and 0x94444..0x9445c (`ldur [x9,#-0x94/-0x84/-0x74]`), clears 0x923d8..0x92524 (unrolled), 0x946c8..0x946e8,
0x95c88..0x95ca4 [V]. All E come from the X+0x98 pool via 0x8fb18 [H].

### 1.4 B = race BGM manager
- Alloc 0x1080 B at 0x9c370, ctor 0x7eaa4 (base 0x797bc), vtable 0x11b5408 (GOT 0x12fb2a0); strings BGM_START_GRID, BGM_OCEAN_*,
  BGM_GOAL* [V]. Per frame 0x7f4b0 -> 0x840d4, 0x8423c, 0x84620 [V].
- **B+0x1cc [4] x 0xc** = per-listener BGM zone {+0 s32 zone (-1), +4 s32 state (= B+0x230 on reset), +8 s32 previous (-1)}
  [V ctor 0x7eadc..0x7eb0c, reset 0x7fb98]. Followed by +0x1fc (4 B) and +0x200 pointer: no room.
- X feeds it: 0x930e4 `bl 0x83c74(B, &zone, listener, isMain, fade)` [V]. 0x83efc combines all 4 entries in a constant loop
  (`cmp x10,#0x4` 0x84058) [V]. B+0x210 = main listener index (scalar).
- 0x8423c: loop over M+0x10c listener karts, gated by `sub w8,w27,#1; cmp w8,#0x3; b.hi` (count 1..4) [V 0x84280/0x84284].

### 1.5 Other [4] structures checked (item 4)
- All `cmp #4; csel ...,xzr` clamps in 0x70000-0xd0000 are already in Part 1 A4 [V scan, no new one].
- Constant loops of 4 in the same range: 0x84058 (B, new), 0x8e330 / 0x8e9c8 / 0x952d0 (X pools, new), 0x76734 (plan),
  0x9c60c (G+0x4f0 [4] x 0xc8 = BGM stream sets named from "BGM_COURSE_IN,...", 0xa0c14(i) returns null for i > 3: not
  per-listener [H]), 0xc8b2c (director, excluded) [V].
- **Unrolled AE listener accesses** (constant offsets f, f+0x140, f+0x280, f+0x3c0), not covered by the AE tail move:
  - 0x92c2c..0x92c44: `str wzr` to listener+0x12c (AE+0x1bc/0x2fc/0x43c/0x57c) of listeners 0..3 -> listeners 4..7 never
    cleared [V]. Hook H-AE below.
  - 0x8ed9c..0x8edfc: reads listener+0xf4 of listeners 0..3 into X+0xb8[0..3] (X init) [V]. Covered by hook HX5.
  - 0x7608c..0x76250 = 0x75fe4 listener ctor (already plan step 1 #4). Other hits (0xabbd0 SO subclass, 0x2xxxxx+) are not AE [V].
- 0x93cc4 / 0x93ce0 call 0x108900 / 0x108938 (water state per view, array with count at +0xd8, out of range -> element 0) with
  the listener index [V]: safe, but cells 5-8 get view 0's water state unless that array has >= 8 entries [H: camera/water
  side, outside audio].

## 2. Design

### 2.1 X: move every per-listener array to an enlarged X (one layout, [8] each)
Moving "the tail" is not possible (the arrays are spread over 0x68..0x4b7; inserting gaps would move most of X). Moving the
arrays to the end needs only immediate changes for every indexed site, all encodable [V table A1]. The old [4] fields become
dead storage; code that writes them unrolled keeps doing so harmlessly, code that reads them unrolled is replaced by hooks.
New X size **0xb48**:
```
0x590 u8[8] uw (was 0x4b0)      0x598 u8[8] uw2 (0x4b4)      0x5a0 pad 8
0x5a8 [8] x 0x20 pools (0xe8)   0x6a8 u64[8] kart (0x460)    0x6e8 s32[8] (0x68)   0x708 f32[8] (0xb8)
0x728 s32[8] zone (0x1e8)       0x748 s32[8] prev (0x1f8)    0x768 f32[8] (0x208)  0x788 s32[8] (0x4a0)
0x7a8 pad 4                     0x7ac [8] x 0x14 (0x304; base = 4 mod 8 so `str xzr,[x,#+0x308]` stays encodable)
0x84c pad 4   0x850 ext168 [20][4] u8 (zone flags 4..7)   0x8a0 ext1a8 [10][4] u8   0x8c8 extE [10] x 0x40
              (extE: +0 f32[4] (E+0x17c i=4..7), +0x10 f32[4] (E+0x18c), +0x20 f32[4] (E+0x19c), +0x30 u8[4] (E+0x210))
```
- Pools: base 0x5a8 = 0xe8 + 0x26*0x20, so the three pool loops only change their start/end constants and keep every
  pre-index/imm offset (`ldr x8,[x23,#0xf0]!` cannot encode 0x5b0) [V 0x8e294..0x8e328, 0x8e8b8..0x8e9b8, 0x9526c..0x95280].
- c8 point-source items: widen the flags in place to u8[8] at +0x20 (+0x24..0x27 unused [H]): clears become `str xzr`.
- Zones (0x18), regions (0x10), emitters (0x220) have no room and their pools are built by unrolled code with constant
  offsets (0x8e45c..0x8e828), so the item stride is not changed: entries 4..7 go to ext tables inside X, reached by
  "redirect when index >= 4" hooks (same technique as SO proposal C). Item index = (item - pool buffer) / stride, buffers
  X+0x180 (zones, 0x18), X+0x1c0 (regions, 0x10), X+0xb0 (emitters, 0x220) [V 0x8e62c, 0x8e78c, 0x8e81c].
- Emitter hooks run in functions that only have E (0x94288, 0x94378): X comes from a mod global set in the X ctor hook and
  cleared in the dtor hook [H: one X at a time, created/destroyed in G 0x9c044 / dtor].

### 2.2 X word patches (no trampolines)
| Group | Count | Table |
|---|---|---|
| indexed accesses, immediate re-based | 84 | A1 |
| pool loops (start/end constants) | 6 | A2 |
| alloc 0x9c320 `mov w0,#0x590` 5280b200 -> `mov w0,#0xb48` 52816900 | 1 | |
| c8 flags clear: 0x8f104 b900239f -> f900139f `str xzr,[x28,#0x20]`; 0x93364 b900211f -> f900111f `str xzr,[x8,#0x20]` | 2 | |
| 0x8f178 `mov w8,w27` 2a1b03e8 -> `b 0x8f300` 14000062 (skips the unrolled x4 pool add, see HX6) | 1 | |
| X clamps #4 -> #8 (A4 of step13 Part 1): 0x92660 0x92670 0x926e0 0x927dc 0x92814 0x928ac 0x92954 0x92aa8 0x92c94 0x92ebc 0x92efc 0x9300c 0x93178 0x93214 0x9368c 0x93c30 0x93cec 0x93d38 0x94168 0x943e8 0x94ab4 | 21 | Part 1 A4 words |
The 21 clamps belong to step 3 (activation); everything else in this section is layout (step 2) and is inert while N <= 4.

### 2.3 X hooks
| # | Site (orig word) | Type | Registers | Action |
|---|---|---|---|---|
| HX1 | 0x8dfac a9457bfd (`ldp x29,x30` ctor epilogue) | inline | X19 = X | zero 0x590..0xb47; +0x6e8[i] = 10000; +0x7ac[i].f+0xc = 1.0f; +0x788[i] = -1 (ctor values [V 0x8def0, 0x8df18, 0x8df00]); set mod global curX = X |
| HX2 | 0x8dfe8 aa0003f3 (`mov x19,x0`, dtor 0x8dfc8) | inline | X0 = X | curX = null if curX == X |
| HX3 | 0x8e3dc 12800008 (leaf fn, from B 0x83bf4) | trampoline, no Orig | X0 = X | zone[i]=prev[i]=0, fade[i]=0, +0x788[i] = -1 for i < 8 (orig: 0x1e8..0x217 = 0, 0x4a0..0x4af = -1 [V]) |
| HX4 | 0x8e404 320003e8 (leaf fn, from B 0x83a94/0x83c0c) | trampoline, no Orig | X0 = X | X+0x218 = 1; prev[i] = 0 for i < 8 |
| HX5 | 0x8ee08 b9449669 (end of unrolled init block 0x8ed64..0x8ee04 in 0x8ebd0) | inline | X19 = X | for i < 8: zone[i]=prev[i]=0; vol[i] = (X+0x4ba or X+0x4bb) ? 0 : f32 AE+0x184+i*0x140 (AE = X+0x450) |
| HX6 | 0x8f174 6b09011f (in 0x8efa0) + word 0x8f178 | inline | X19 = X, X28 = point item, W22, W27; [sp] = *(X29-0x60) (frame 0x8efbc) | for l < 8 (pool X+0x5a8+l*0x20): if cnt>=cap -> W8 = W27, stop; pop free (+0x10), `0x976e8(item, *(X29-0x60), W22)`, push if cnt<cap, item null -> W8 = W27, stop; after the loop W8 = cnt_0 - 1. Then `b 0x8f300` stores W8 at item+0x1c (orig 0x8f170..0x8f2fc [V]) |
| HX7 | 0x8fcf8 a9be4ff4 (per-frame, only caller 0x923a8) | trampoline, no Orig | X0 = X | for i < 8: cnt[i]++; st[i] = {0,0,0,1.0f,0,0,0}; if kart[i] && kart[i]->+0x258 vt+0x80() -> cnt[i] = 0 (orig unrolled x4 [V]) |
| HX8 | 0x92790 1400002e (`b 0x92848` after the D1->D2 copy) | inline | X19 = X | prev[i] = zone[i] for i < 8 (orig 0x92770..0x9278c copies 4 [V]) |
| H-AE | 0x92c48 b981a809 (after 0x92c2c..0x92c44) | inline | X0 = X | `*(u32*)(AE+0x1bc+i*0x140) = 0` for i = 4..7 (listener+0x12c); needs step-1 AE layout |
| HE1 | 0x9252c aa1303e0 (after emitter reset loop, also reached when X+0x98 == 0) | inline | X19 = X | clear extE of each E in X+0xa0[0..X+0x98) |
| HE2 | 0x94348 bd017d0a (`str s10,[x8,#0x17c]`) | inline | X19 = E, W20 = i, X8, X9 | i >= 4: X8 = extE(E) + (i-4)*4 - 0x17c; X9 = extE(E) + 0x30 + (i-4) - 0x210 |
| HE3 | 0x94418 35000109 (`cbnz w9`) | inline | X20 = E, X22 = i | i >= 4: W9 = extE(E).flag[i-4] (the ldrb at 0x94414 read E+0x214.. inside E, harmless) |
| HE4 | 0x94434 34000469 (`cbz w9`) | inline | same | same as HE3 for 0x94430 |
| HE5 | 0x94448 bc56c120 (`ldur s0,[x9,#-0x94]`) | inline | X20 = E, X22 = i, X9 | i >= 4: X9 = extE(E) + (i-4)*4 + 0x94 (covers 0x94448/0x94454/0x9445c) |
| HE6 | 0x946ec 54001b4b (`b.lt`, after the E clear 0x946c8..0x946e8) | inline | X20 = E | clear extE(E) |
| HE7 | 0x95ca8 97ff78d9 (`bl 0x7400c`, E init 0x95a80) | inline | X19 = E | clear extE(E) (curX may be null during X ctor: then skip; HX1 zeroes) |
| HZ1 | 0x93ab4 39005118 (`strb w24,[x8,#0x14]`) | inline | X8 = zone+i, X20 = i, X19 = X | i >= 4: X8 = X+0x850 + idx*4 + (i-4) - 0x14, idx = (X8-i - [X+0x180]) / 0x18 |
| HZ2 | 0x939f8 b900151f (`str wzr,[x8,#0x14]`) | inline | X8 = zone, X19 = X | clear ext168[idx] |
| HR1 | 0x92e2c 390031ab (`strb w11,[x13,#0xc]`) | inline | X0 = X, X16 = region, X12 = i | i >= 4: X13 = X+0x8a0 + idx*4 + (i-4) - 0xc, idx = (X16 - [X+0x1c0]) / 0x10 |
| HR2 | 0x92c7c b9000d9f (`str wzr,[x12,#0xc]`) | inline | X0 = X, X12 = region | clear ext1a8[idx] |
All orig words above read from main.bin [V]. Hooks on `bl`/`b.cond`/`cbz` follow the existing practice in main.cpp (relocated by
exlaunch). HZ1/HZ2/HR1/HR2 store flags that no code reads
[H]: they are kept so the data matches the game's flow; dropping them would be a shortcut that needs the maintainer's approval.

### 2.4 B: move the [4] x 0xc array to B+0x1084 (8 entries, B size 0x10e8)
- Entry base must be 4 mod 8 (0x83cc0 stores entry+4 as one 64-bit word): 0x1084 [V encodings A3].
- Word patches: alloc 0x9c370 52821000 -> `mov w0,#0x10e8` 52821d00; 13 imm re-bases (A3); loop base 0x83f60 9107426e
  (`add x14,x19,#0x1d0`) -> 9140066e (`add x14,x19,#1,lsl #12`) and 0x83f6c b94001c1 -> b94089c1 (`ldr w1,[x14,#0x88]`);
  0x84440 91074129 -> 91400529 (`add x9,x9,#1,lsl #12`), 0x84444 b940012a -> b940892a, 0x84450 b940012a -> b940892a,
  0x8445c b9400129 -> b9408929 (`[x9,#0x88]`; x9 is dead at 0x84468 [V]); loop 0x84058 f100115f -> f100215f (`cmp x10,#8`).
- Step 3 (activation): B clamps 0x83cac 0x83d24 0x83d50 0x83d8c 0x83e84 0x83f1c 0x8417c 0x84198 0x8441c 0x84690 0x84704
  (#4 -> #8, Part 1 A4 words); gate 0x84284 71000d1f -> 71001d1f (`cmp w8,#7`, M+0x10c 1..8; depends on plan G4).
- Hooks: HB1 inline 0x7eb10 940022bb (`bl 0x875fc` in ctor, X28 = B): fill B+0x1084..0x10e3 with -1 (ctor sets all 0x30 B of
  the old array to -1 [V]). HB2 inline 0x7fbe8 f946cd08 (reset 0x7fb98, X19 = B, W9 = B+0x230): entries 0..7 = {-1, W9, -1}.
  Old-array stores in ctor/reset stay (dead).

### 2.5 1-4 players
- Loops, clamps and values are unchanged for i < 4; entries 4..7 are only touched by the new hooks (kart null, flags 0, -1).
- Behaviour identical [by construction]; memory: X +0x5b8 B, B +0x68 B, and 4 more listener pools (4 x 0x10e0 B,
  heap `[0x12f9e80]`, 0x8e8a0 loop) at course load. Measure heap at race start before/after.

## 3. Trampolines and order
- X: HX1-HX8 + H-AE = 9; emitters 7; zones 2; regions 2; B 2 -> **22 trampolines**, ~148 word patches (X 94 + 21 clamps,
  B 21 + 11 clamps + gate 0x84284).
- Total estimate: 332 (current) + step 1 ~16 + step 3 ~7 + step 2 22 = **~377 / 655**.
- Order: step 2 layout (all words except clamps + hooks) can ship with step 1 while N stays 4 (no audible change); check in a
  4P race: X+0x6a8[0..3] equal the old X+0x460[0..3] and the old fields are no longer read (GDB `rwatch` on X+0x460, X+0x1e8,
  X+0x304, B+0x1cc for a few seconds). Clamps go with step 3.

## 4. Risks
- A missed X read of an old [4] field returns stale data (no crash, old storage still allocated): GDB rwatch on old ranges
  (X+0x68..0x77, 0xb8..0xc7, 0x1e8..0x217, 0x304..0x353, 0x460..0x47f, 0x4a0..0x4b7, B+0x1cc..0x1fb) in a 4P race; any hit
  outside the dead unrolled code listed here is a missed site.
- Point-source item +0x24 assumed unused [H]: rwatch item+0x24 of one item during a race, or keep a side table instead.
- extE / ext168 / ext1a8 rely on item index derived from pool buffers and on curX [H: single X]; E passed to 0x94288 always
  from the X+0x98 pool [H].
- HX6 reimplements a 4x unrolled block (pool add); must keep the 4 original pools in lockstep (index stored once in +0x1c).
- 0x108900/0x108938 water state per view (count at +0xd8): cells 5-8 fall back to view 0 unless that array grows [H].
- Unmapped reads: none introduced (all new data inside X/B); listeners 4..7 of AE must exist (step 1) before clamps are raised.


# Appendix Part 1
## A1. 76dfc madd Rn x25 -> x24 (word - 0x20)
| 0x77188 | 9b14572a | 9b14570a |
| 0x77244 | 9b14573a | 9b14571a |
| 0x77260 | 9b145728 | 9b145708 |
| 0x772c4 | 9b145728 | 9b145708 |
| 0x772d8 | 9b145728 | 9b145708 |
| 0x77314 | 9b145728 | 9b145708 |
| 0x77340 | 9b145728 | 9b145708 |
| 0x77370 | 9b085728 | 9b085708 |
| 0x77390 | 9b145728 | 9b145708 |
| 0x773c4 | 9b145728 | 9b145708 |
| 0x773e4 | 9b145728 | 9b145708 |
| 0x773fc | 9b145729 | 9b145709 |
| 0x77418 | 9b14573c | 9b14571c |
| 0x7743c | 9b145737 | 9b145717 |
| 0x77530 | 9b145728 | 9b145708 |
| 0x77580 | 9b145728 | 9b145708 |
| 0x775b8 | 9b145728 | 9b145708 |
| 0x775ec | 9b175734 | 9b175714 |
| 0x77648 | 9b175734 | 9b175714 |
| 0x77698 | 9b175736 | 9b175716 |
| 0x7779c | 9b145728 | 9b145708 |

## A2. Single words
| 0x73f634 | 321e03e8 |
| 0x87fb8 | 941adeb2 |
| 0x8856c | 321e03e1 |
| 0x88570 | 97ffb8e0 |
| 0x77f84 | 5280c400 |
| 0x75d6c | 5280a002 |
| 0x75d80 | 94000099 |
| 0x75fe4 | fc1b0fe8 |
| 0x7590c | 71000e9f |
| 0x7586c | 1e2703e0 |
| 0x75870 | 71000c1f |
| 0x7587c | 7100091f |
| 0x772a4 | f9400008 |
| 0x772c0 | 34000088 | cbz w8, 0x772d0 |
| 0x772b8 | f100171f |
| 0xc97e8 | 93407c2b | sxtw x11, w1 |
| 0x76bf0 | f81e0ff3 |
| 0xaa2c8 | a90f2268 |
| 0xaa2cc | eb1602ff |
| 0xaa078 | b940f108 |
| 0xaa2fc | b900f269 |
| 0xaa35c | b900f128 |
| 0xac118 | 91172108 |
| 0xa4ee8 | 321a13e0 |
| 0xa4f40 | f900aa60 |
| 0x9c320 | 5280b200 |
| 0x9c370 | 52821000 |
| 0xa9fe4 | 320007e8 |
| 0xa9fdc | b868d928 |

## A3. AE tail +0x500 (addr fn orig new offset)
| 0x75d90 | fn 75d10 | 790b2268 | 79152268 | +0x590 |
| 0x75d94 | fn 75d10 | 790b2668 | 79152668 | +0x592 |
| 0x75d9c | fn 75d10 | f902ce69 | f9054e69 | +0x598 |
| 0x75dbc | fn 75d10 | b905c669 | b90ac669 | +0x5c4 |
| 0x75dc8 | fn 75d10 | b905ee69 | b90aee69 | +0x5ec |
| 0x75dd4 | fn 75d10 | f902d279 | f9055279 | +0x5a0 |
| 0x75de0 | fn 75d10 | f902d678 | f9055678 | +0x5a8 |
| 0x75de4 | fn 75d10 | 91181269 | 912c1269 | +0x604 |
| 0x75de8 | fn 75d10 | f902da77 | f9055a77 | +0x5b0 |
| 0x75dec | fn 75d10 | b905ba7b | b90aba7b | +0x5b8 |
| 0x75df0 | fn 75d10 | b905be7a | b90abe7a | +0x5bc |
| 0x75df4 | fn 75d10 | b905c268 | b90ac268 | +0x5c0 |
| 0x75dfc | fn 75d10 | f902e679 | f9056679 | +0x5c8 |
| 0x75e08 | fn 75d10 | f902ea78 | f9056a78 | +0x5d0 |
| 0x75e0c | fn 75d10 | f902ee77 | f9056e77 | +0x5d8 |
| 0x75e10 | fn 75d10 | b905e27b | b90ae27b | +0x5e0 |
| 0x75e14 | fn 75d10 | b905e67a | b90ae67a | +0x5e4 |
| 0x75e18 | fn 75d10 | b905ea68 | b90aea68 | +0x5e8 |
| 0x75e1c | fn 75d10 | 9117d268 | 912bd268 | +0x5f4 |
| 0x75e20 | fn 75d10 | 3917c27f | 392bc27f | +0x5f0 |
| 0x75e24 | fn 75d10 | f9030a7f | f9058a7f | +0x610 |
| 0x75e28 | fn 75d10 | 3918327f | 392c327f | +0x60c |
| 0x75e30 | fn 75d10 | 9117f269 | 912bf269 | +0x5fc |
| 0x75e40 | fn 75d10 | b9061a68 | b90b1a68 | +0x618 |
| 0x75e5c | fn 75d10 | f9030a76 | f9058a76 | +0x610 |
| 0x75e94 | fn 75d10 | f942d268 | f9455268 | +0x5a0 |
| 0x75eac | fn 75d10 | b905ba7b | b90aba7b | +0x5b8 |
| 0x75eb0 | fn 75d10 | f942d668 | f9455668 | +0x5a8 |
| 0x75eb4 | fn 75d10 | f902d279 | f9055279 | +0x5a0 |
| 0x75ecc | fn 75d10 | b905be7a | b90abe7a | +0x5bc |
| 0x75ed0 | fn 75d10 | f942da68 | f9455a68 | +0x5b0 |
| 0x75ed4 | fn 75d10 | f902d678 | f9055678 | +0x5a8 |
| 0x75efc | fn 75d10 | f902e268 | f9056268 | +0x5c0 |
| 0x75f10 | fn 75d10 | f942e66a | f945666a | +0x5c8 |
| 0x75f24 | fn 75d10 | f902da77 | f9055a77 | +0x5b0 |
| 0x75f28 | fn 75d10 | f902de68 | f9055e68 | +0x5b8 |
| 0x75f2c | fn 75d10 | f902e269 | f9056269 | +0x5c0 |
| 0x75f3c | fn 75d10 | b905e27b | b90ae27b | +0x5e0 |
| 0x75f40 | fn 75d10 | f942ea6a | f9456a6a | +0x5d0 |
| 0x75f44 | fn 75d10 | f902e679 | f9056679 | +0x5c8 |
| 0x75f54 | fn 75d10 | b905e67a | b90ae67a | +0x5e4 |
| 0x75f58 | fn 75d10 | f942ee6a | f9456e6a | +0x5d8 |
| 0x75f5c | fn 75d10 | f902ea78 | f9056a78 | +0x5d0 |
| 0x75f6c | fn 75d10 | f902f669 | f9057669 | +0x5e8 |
| 0x75f7c | fn 75d10 | f902ee77 | f9056e77 | +0x5d8 |
| 0x75f80 | fn 75d10 | f902f268 | f9057268 | +0x5e0 |
| 0x75f84 | fn 75d10 | f902f669 | f9057669 | +0x5e8 |
| 0x762c0 | fn 7627c | f942d268 | f9455268 | +0x5a0 |
| 0x762e4 | fn 7627c | b905ba68 | b90aba68 | +0x5b8 |
| 0x762e8 | fn 7627c | f942d669 | f9455669 | +0x5a8 |
| 0x762f4 | fn 7627c | f902d268 | f9055268 | +0x5a0 |
| 0x76314 | fn 7627c | b905be69 | b90abe69 | +0x5bc |
| 0x76318 | fn 7627c | f942da6a | f9455a6a | +0x5b0 |
| 0x76324 | fn 7627c | f902d669 | f9055669 | +0x5a8 |
| 0x7634c | fn 7627c | f902e26a | f905626a | +0x5c0 |
| 0x76360 | fn 7627c | f942e66d | f945666d | +0x5c8 |
| 0x76378 | fn 7627c | f902da6a | f9055a6a | +0x5b0 |
| 0x7637c | fn 7627c | f902de6b | f9055e6b | +0x5b8 |
| 0x76384 | fn 7627c | f902e26c | f905626c | +0x5c0 |
| 0x7639c | fn 7627c | b905e26d | b90ae26d | +0x5e0 |
| 0x763a0 | fn 7627c | f902e668 | f9056668 | +0x5c8 |
| 0x763a4 | fn 7627c | f942ea68 | f9456a68 | +0x5d0 |
| 0x763bc | fn 7627c | b905e668 | b90ae668 | +0x5e4 |
| 0x763c0 | fn 7627c | f942ee68 | f9456e68 | +0x5d8 |
| 0x763c4 | fn 7627c | f902ea69 | f9056a69 | +0x5d0 |
| 0x763d4 | fn 7627c | f902f66c | f905766c | +0x5e8 |
| 0x763e4 | fn 7627c | 9117d268 | 912bd268 | +0x5f4 |
| 0x763ec | fn 7627c | f902ee6a | f9056e6a | +0x5d8 |
| 0x763f0 | fn 7627c | f902f26b | f905726b | +0x5e0 |
| 0x763f4 | fn 7627c | f902f66c | f905766c | +0x5e8 |
| 0x76408 | fn 7627c | 9117f268 | 912bf268 | +0x5fc |
| 0x7641c | fn 7627c | b9060668 | b90b0668 | +0x604 |
| 0x76448 | fn 76430 | f9430a60 | f9458a60 | +0x610 |
| 0x76464 | fn 76430 | f9030a7f | f9058a7f | +0x610 |
| 0x76490 | fn 76478 | f9430a60 | f9458a60 | +0x610 |
| 0x764ac | fn 76478 | f9030a7f | f9058a7f | +0x610 |
| 0x768c8 | fn 76770 | 39582e68 | 396c2e68 | +0x60b |
| 0x768d4 | fn 76770 | 39182a68 | 392c2a68 | +0x60a |
| 0x768dc | fn 76770 | b9059268 | b90a9268 | +0x590 |
| 0x76ad8 | fn 76ac8 | f9430a60 | f9458a60 | +0x610 |
| 0x76adc | fn 76ac8 | 39182a7f | 392c2a7f | +0x60a |
| 0x76b10 | fn 76ac8 | b9061a68 | b90b1a68 | +0x618 |
| 0x76b30 | fn 76b20 | f902cc08 | f9054c08 | +0x598 |
| 0x76b54 | fn 76b38 | 91168008 | 912a8008 | +0x5a0 |
| 0x76b70 | fn 76b38 | 39582409 | 396c2409 | +0x609 |
| 0x76e34 | fn 76dfc | 391822bf | 392c22bf | +0x608 |
| 0x76e44 | fn 76dfc | 395826b3 | 396c26b3 | +0x609 |
| 0x76e58 | fn 76dfc | 39182ea9 | 392c2ea9 | +0x60b |
| 0x76e5c | fn 76dfc | 391832aa | 392c32aa | +0x60c |
| 0x76eac | fn 76dfc | 391826a8 | 392c26a8 | +0x609 |
| 0x76f60 | fn 76dfc | 395826a8 | 396c26a8 | +0x609 |
| 0x76f88 | fn 76dfc | f942e6aa | f94566aa | +0x5c8 |
| 0x76fa0 | fn 76dfc | bd05e2a0 | bd0ae2a0 | +0x5e0 |
| 0x76fa4 | fn 76dfc | f902e6a9 | f90566a9 | +0x5c8 |
| 0x76fcc | fn 76dfc | f942eaaa | f9456aaa | +0x5d0 |
| 0x76fe4 | fn 76dfc | bd05e6a0 | bd0ae6a0 | +0x5e4 |
| 0x76fe8 | fn 76dfc | f902eaa9 | f9056aa9 | +0x5d0 |
| 0x77010 | fn 76dfc | f942eea9 | f9456ea9 | +0x5d8 |
| 0x7702c | fn 76dfc | bd05eea0 | bd0aeea0 | +0x5ec |
| 0x77030 | fn 76dfc | bd05eaa1 | bd0aeaa1 | +0x5e8 |
| 0x77034 | fn 76dfc | f902eea8 | f9056ea8 | +0x5d8 |
| 0x77038 | fn 76dfc | f942e6a8 | f94566a8 | +0x5c8 |
| 0x77050 | fn 76dfc | bd05e2a0 | bd0ae2a0 | +0x5e0 |
| 0x77054 | fn 76dfc | f942eaa8 | f9456aa8 | +0x5d0 |
| 0x7706c | fn 76dfc | bd05e6a0 | bd0ae6a0 | +0x5e4 |
| 0x77070 | fn 76dfc | f942eea8 | f9456ea8 | +0x5d8 |
| 0x77088 | fn 76dfc | bd05eaa0 | bd0aeaa0 | +0x5e8 |
| 0x77094 | fn 76dfc | bd05eea0 | bd0aeea0 | +0x5ec |
| 0x770c0 | fn 76dfc | 395826a1 | 396c26a1 | +0x609 |
| 0x770c8 | fn 76dfc | 395826a8 | 396c26a8 | +0x609 |
| 0x7711c | fn 76dfc | 911642a8 | 912a42a8 | +0x590 |
| 0x77214 | fn 76dfc | 391822a9 | 392c22a9 | +0x608 |
| 0x772b0 | fn 76dfc | 39582ea8 | 396c2ea8 | +0x60b |
| 0x772d0 | fn 76dfc | 395826a8 | 396c26a8 | +0x609 |
| 0x77404 | fn 76dfc | 395826aa | 396c26aa | +0x609 |
| 0x77434 | fn 76dfc | 39582ea8 | 396c2ea8 | +0x60b |
| 0x774c4 | fn 76dfc | f942cea8 | f9454ea8 | +0x598 |
| 0x776c8 | fn 76dfc | 39582ea8 | 396c2ea8 | +0x60b |
| 0x776d0 | fn 76dfc | 395826a8 | 396c26a8 | +0x609 |
| 0x776f4 | fn 76dfc | 79cb26a8 | 79d526a8 | +0x592 |
| 0x77714 | fn 76dfc | 790b22a9 | 791522a9 | +0x590 |
| 0x77720 | fn 76dfc | 790b26a8 | 791526a8 | +0x592 |
| 0x77768 | fn 76dfc | 790b22a0 | 791522a0 | +0x590 |
| 0x7776c | fn 76dfc | 790b26a8 | 791526a8 | +0x592 |
| 0x77914 | fn 777f8 | bd45f6a3 | bd4af6a3 | +0x5f4 |
| 0x7796c | fn 777f8 | bd45faa3 | bd4afaa3 | +0x5f8 |
| 0x779ac | fn 777f8 | bd45fea4 | bd4afea4 | +0x5fc |
| 0x77a2c | fn 777f8 | bd4602a3 | bd4b02a3 | +0x600 |
| 0x77afc | fn 777f8 | bd4606a2 | bd4b06a2 | +0x604 |
| 0x77b20 | fn 777f8 | 3957c2a8 | 396bc2a8 | +0x5f0 |
| 0x925e0 | fn 925c8 | 39582109 | 396c2109 | +0x608 |
| 0x925e8 | fn 925c8 | 3958250a | 396c250a | +0x609 |
| 0x925f0 | fn 925c8 | 39582d09 | 396c2d09 | +0x60b |
| 0x92a68 | fn 92a3c | 39582929 | 396c2929 | +0x60a |
| 0x957bc | fn 95734 | f9430800 | f9458800 | +0x610 |
| 0x9d4fc | fn 9d4a0 | 3917c288 | 392bc288 | +0x5f0 |
| 0xa5e18 | fn a5dd0 | 39582d29 | 396c2d29 | +0x60b |
| 0xa5f74 | fn a5f18 | f9430800 | f9458800 | +0x610 |
| 0xa6bf8 | fn a689c | 39582908 | 396c2908 | +0x60a |
| 0xa6c78 | fn a6c3c | 39582909 | 396c2909 | +0x60a |
| 0xa704c | fn a7008 | 39582909 | 396c2909 | +0x60a |
| 0xba7d4 | fn ba7a0 | 39582d08 | 396c2d08 | +0x60b |
| 0xbb30c | fn bb2a4 | f9430816 | f9458816 | +0x610 |
| 0xbb364 | fn bb2a4 | bd461808 | bd4b1808 | +0x618 |
| 0xbb378 | fn bb2a4 | 91168008 | 912a8008 | +0x5a0 |
| 0xbb574 | fn bb3e8 | 39582c08 | 396c2c08 | +0x60b |
| 0xbb590 | fn bb3e8 | 39582819 | 396c2819 | +0x60a |
| 0xbb5b0 | fn bb3e8 | 39582008 | 396c2008 | +0x608 |
| 0xbb8a8 | fn bb3e8 | bd46180b | bd4b180b | +0x618 |
| 0xbb990 | fn bb3e8 | 3957c008 | 396bc008 | +0x5f0 |
| 0xbc264 | fn bc09c | bd461808 | bd4b1808 | +0x618 |
151

## A4. Index clamps #4 (addr orig new fn). Raise: AE/SO/M ones; X (92xxx-94xxx) and B (83xxx-84xxx) in step 2; director c8xxx-cexxx and af/b2/b4 (other objects) unchanged unless analysed.
| 0x76798 | 7100129f | 7100229f | fn 76770 |
| 0x76998 | f10012bf | f10022bf | fn 768f0 |
| 0x76bd8 | 7100103f | 7100203f | fn 76bd4 |
| 0x76f20 | f100111f | f100211f | fn 76dfc |
| 0x7723c | f100131f | (stays #4: x25 indexes the director [4] arrays, review M3) | fn 76dfc |
| 0x77ab8 | 710012ff | 710022ff | fn 777f8 |
| 0x77be4 | 710012bf | 710022bf | fn 77b58 |
| 0x83cac | 7100105f | 7100205f | fn 83c74 |
| 0x83d24 | 7100105f | 7100205f | fn 83c74 |
| 0x83d50 | 7100105f | 7100205f | fn 83c74 |
| 0x83d8c | 7100105f | 7100205f | fn 83c74 |
| 0x83e84 | 7100127f | 7100227f | fn 83dd8 |
| 0x83f1c | 7100111f | 7100211f | fn 83efc |
| 0x8417c | 7100111f | 7100211f | fn 840d4 |
| 0x84198 | 7100111f | 7100211f | fn 840d4 |
| 0x8441c | f10012bf | f10022bf | fn 8423c |
| 0x84690 | 7100105f | 7100205f | fn 84620 |
| 0x84704 | 7100111f | 7100211f | fn 84620 |
| 0x92660 | f100113f | f100213f | fn 925c8 |
| 0x92670 | f100113f | f100213f | fn 925c8 |
| 0x926e0 | f100113f | f100213f | fn 925c8 |
| 0x927dc | f100113f | f100213f | fn 925c8 |
| 0x92814 | 7100111f | 7100211f | fn 925c8 |
| 0x928ac | f100129f | f100229f | fn 92860 |
| 0x92954 | f100129f | f100229f | fn 92914 |
| 0x92aa8 | f100129f | f100229f | fn 92a3c |
| 0x92c94 | f100119f | f100219f | fn 92c20 |
| 0x92ebc | 7100113f | 7100213f | fn 92e6c |
| 0x92efc | f100129f | f100229f | fn 92e6c |
| 0x9300c | f100129f | f100229f | fn 92e6c |
| 0x93178 | f100129f | f100229f | fn 93114 |
| 0x93214 | f100129f | f100229f | fn 93114 |
| 0x9368c | f10012df | f10022df | fn 93250 |
| 0x93c30 | f100129f | f100229f | fn 936ec |
| 0x93cec | 7100129f | 7100229f | fn 93c8c |
| 0x93d38 | 7100129f | 7100229f | fn 93c8c |
| 0x94168 | 7100129f | 7100229f | fn 94144 |
| 0x943e8 | f10012df | f10022df | fn 94378 |
| 0x94ab4 | 710012bf | 710022bf | fn 94a80 |
| 0xa5ecc | f100115f | f100215f | fn a5dd0 |
| 0xa6964 | f10012df | f10022df | fn a689c |
| 0xa6984 | f10012df | f10022df | fn a689c |
| 0xa6aac | f10012df | f10022df | fn a689c |
| 0xa6b58 | f10012bf | f10022bf | fn a689c |
| 0xa6ca4 | f100129f | f100229f | fn a6c3c |
| 0xa6cfc | f100129f | f100229f | fn a6c3c |
| 0xa6d5c | f100129f | f100229f | fn a6c3c |
| 0xa6e0c | 7100127f | 7100227f | fn a6de8 |
| 0xa6e54 | 7100127f | 7100227f | fn a6e28 |
| 0xa6eb8 | 7100127f | 7100227f | fn a6e9c |
| 0xa7080 | f100129f | f100229f | fn a7008 |
| 0xaa06c | 7100103f | 7100203f | fn aa068 |
| 0xaa350 | 7100101f | 7100201f | fn aa208 |
| 0xaa9e4 | f100135f | f100235f | fn aa888 |
| 0xac374 | 7100111f | 7100211f | fn ac290 |
| 0xacb24 | 7100113f | 7100213f | fn aca34 |
| 0xaf348 | 7100111f | 7100211f | fn af2b4 |
| 0xaf394 | 7100111f | 7100211f | fn af2b4 |
| 0xaf3c4 | 7100111f | 7100211f | fn af2b4 |
| 0xb2c1c | 7100111f | 7100211f | fn b2bf4 |
| 0xb2fec | 7100111f | 7100211f | fn b2f0c |
| 0xb4884 | 7100111f | 7100211f | fn b4824 |
| 0xb4910 | 7100111f | 7100211f | fn b4824 |
| 0xb4bac | 7100111f | 7100211f | fn b4b50 |
| 0xb4c34 | 7100111f | 7100211f | fn b4b50 |
| 0xb6e3c | f100119f | f100219f | fn b6d5c |
| 0xb9fe4 | f100119f | f100219f | fn b9f34 |
| 0xba034 | f100119f | f100219f | fn b9f34 |
| 0xbb74c | f10012df | f10022df | fn bb3e8 |
| 0xbbb94 | 7100127f | 7100227f | fn bb3e8 |
| 0xbc14c | 710012bf | 710022bf | fn bc09c |
| 0xc8d64 | 7100103f | 7100203f | fn c8d1c |
| 0xc8e98 | 710012df | 710022df | fn c8e68 |
| 0xc9090 | 7100103f | 7100203f | fn c9074 |
| 0xc916c | 7100103f | 7100203f | fn c915c |
| 0xc957c | 7100103f | 7100203f | fn c9568 |
| 0xc96b0 | 7100103f | 7100203f | fn c9698 |
| 0xc97ec | 7100103f | 7100203f | fn c97e8 |
| 0xc99d0 | 710012ff | 710022ff | fn c993c |
| 0xc9ba8 | 7100103f | 7100203f | fn c9b84 |
| 0xcdaec | 7100113f | 7100213f | fn cda58 |
| 0xce334 | 7100111f | 7100211f | fn ce29c |
| 0xce3c4 | 7100111f | 7100211f | fn ce35c |

## A5. SO hook sites (addr word)
| 0xa5ed4 | 8b0c0a6d |
| 0xa5ed8 | bd40eda1 |
| 0xa696c | 8b080a68 |
| 0xa6970 | b900ed15 |
| 0xa6b08 | 8b1a0a68 |
| 0xa6b0c | bd00ed00 |
| 0xa6bb4 | 8b180a68 |
| 0xa6bb8 | bd00ed00 |
| 0xa6cac | 8b080a75 |
| 0xa6cb0 | bd40eea1 |
| 0xa6d04 | 8b080a75 |
| 0xa6d08 | bd40eea1 |
| 0xa6d64 | 8b080a75 |
| 0xa6d68 | aa1503f6 |
| 0xa6e18 | 8b080a88 |
| 0xa6e1c | bd40ed00 |
| 0xa6e60 | 8b080a88 |
| 0xa6e64 | bd40cd00 |
| 0xa6ec4 | 8b080a88 |
| 0xa6ec8 | bd40fd00 |
| 0xb6e44 | 8b0e0a6f |
| 0xb6e48 | bd40ede1 |
| 0xba03c | 8b0e0a6f |
| 0xba040 | bd40ede1 |

# Appendix Part 2
## A1. X indexed accesses re-based (addr | array | orig | new | offset)
| 0x94424 | x68 | b9406908 | b946e908 | +0x68 -> +0x6e8 |
| 0x92680 | xb8 | bd00b941 | bd070941 | +0xb8 -> +0x708 |
| 0x928e0 | xb8 | bd40b901 | bd470901 | +0xb8 -> +0x708 |
| 0x9355c | xb8 | bd40b901 | bd470901 | +0xb8 -> +0x708 |
| 0x93af8 | xb8 | bd40b901 | bd470901 | +0xb8 -> +0x708 |
| 0x93d98 | xb8 | bd40b901 | bd470901 | +0xb8 -> +0x708 |
| 0x94b54 | xb8 | bd40ba60 | bd470a60 | +0xb8 -> +0x708 |
| 0x94b60 | xb8 | b940ba68 | b9470a68 | +0xb8 -> +0x708 |
| 0x93498 | xe8 | f9407929 | f942d929 | +0xf0 -> +0x5b0 |
| 0x94178 | xe8 | f9407929 | f942d929 | +0xf0 -> +0x5b0 |
| 0x93024 | x1e8 | b941e908 | b9472908 | +0x1e8 -> +0x728 |
| 0x93038 | x1e8 | b901e948 | b9072948 | +0x1e8 -> +0x728 |
| 0x93650 | x1e8 | b941e929 | b9472929 | +0x1e8 -> +0x728 |
| 0x93bec | x1e8 | b941e92a | b947292a | +0x1e8 -> +0x728 |
| 0x93040 | x1f8 | b941f92a | b947492a | +0x1f8 -> +0x748 |
| 0x930d0 | x208 | bd420920 | bd476920 | +0x208 -> +0x768 |
| 0x93c24 | x208 | b9020928 | b9076928 | +0x208 -> +0x768 |
| 0x928b8 | x304 | 394c5129 | 395ef129 | +0x314 -> +0x7bc |
| 0x92960 | x304 | 394c552b | 395ef52b | +0x315 -> +0x7bd |
| 0x92964 | x304 | 910c212a | 911ec12a | +0x308 -> +0x7b0 |
| 0x92974 | x304 | 910c3137 | 911ed137 | +0x30c -> +0x7b4 |
| 0x92978 | x304 | 910c4138 | 911ee138 | +0x310 -> +0x7b8 |
| 0x929a8 | x304 | bd430d42 | bd47b542 | +0x30c -> +0x7b4 |
| 0x929b0 | x304 | 910c3157 | 911ed157 | +0x30c -> +0x7b4 |
| 0x929c8 | x304 | bd431142 | bd47b942 | +0x310 -> +0x7b8 |
| 0x929d0 | x304 | 910c4158 | 911ee158 | +0x310 -> +0x7b8 |
| 0x92f14 | x304 | b9430728 | b947af28 | +0x304 -> +0x7ac |
| 0x92f8c | x304 | 390c5917 | 391ef917 | +0x316 -> +0x7be |
| 0x92fc8 | x304 | 910c132b | 911eb32b | +0x304 -> +0x7ac |
| 0x92fd4 | x304 | 390c595f | 391ef95f | +0x316 -> +0x7be |
| 0x93018 | x304 | 394c5908 | 395ef908 | +0x316 -> +0x7be |
| 0x93030 | x304 | b9430508 | b947ad08 | +0x304 -> +0x7ac |
| 0x93184 | x304 | 390c5136 | 391ef136 | +0x314 -> +0x7bc |
| 0x93188 | x304 | 390c5536 | 391ef536 | +0x315 -> +0x7bd |
| 0x9318c | x304 | f901853f | f903d93f | +0x308 -> +0x7b0 |
| 0x93190 | x304 | b9031138 | b907b938 | +0x310 -> +0x7b8 |
| 0x93208 | x304 | b9030509 | b907ad09 | +0x304 -> +0x7ac |
| 0x93574 | x304 | 390c5117 | 391ef117 | +0x314 -> +0x7bc |
| 0x93584 | x304 | 390c5517 | 391ef517 | +0x315 -> +0x7bd |
| 0x93590 | x304 | bd430901 | bd47b101 | +0x308 -> +0x7b0 |
| 0x9359c | x304 | 910c2108 | 911ec108 | +0x308 -> +0x7b0 |
| 0x935ac | x304 | bd430d01 | bd47b501 | +0x30c -> +0x7b4 |
| 0x935b8 | x304 | 910c3108 | 911ed108 | +0x30c -> +0x7b4 |
| 0x935c8 | x304 | bd431101 | bd47b901 | +0x310 -> +0x7b8 |
| 0x935d4 | x304 | 910c4108 | 911ee108 | +0x310 -> +0x7b8 |
| 0x93664 | x304 | 390c5917 | 391ef917 | +0x316 -> +0x7be |
| 0x93670 | x304 | b943052a | b947ad2a | +0x304 -> +0x7ac |
| 0x9367c | x304 | 910c1129 | 911eb129 | +0x304 -> +0x7ac |
| 0x93b10 | x304 | 390c5118 | 391ef118 | +0x314 -> +0x7bc |
| 0x93b20 | x304 | 390c5518 | 391ef518 | +0x315 -> +0x7bd |
| 0x93b2c | x304 | bd430901 | bd47b101 | +0x308 -> +0x7b0 |
| 0x93b38 | x304 | 910c2108 | 911ec108 | +0x308 -> +0x7b0 |
| 0x93b48 | x304 | bd430d01 | bd47b501 | +0x30c -> +0x7b4 |
| 0x93b54 | x304 | 910c3108 | 911ed108 | +0x30c -> +0x7b4 |
| 0x93b64 | x304 | bd431101 | bd47b901 | +0x310 -> +0x7b8 |
| 0x93b70 | x304 | 910c4108 | 911ee108 | +0x310 -> +0x7b8 |
| 0x93c00 | x304 | 390c5918 | 391ef918 | +0x316 -> +0x7be |
| 0x93c0c | x304 | b943054b | b947ad4b | +0x304 -> +0x7ac |
| 0x93c18 | x304 | 910c114a | 911eb14a | +0x304 -> +0x7ac |
| 0x926f8 | x460 | f9023168 | f9035568 | +0x460 -> +0x6a8 |
| 0x92718 | x460 | f9423268 | f9435668 | +0x460 -> +0x6a8 |
| 0x92738 | x460 | f9423268 | f9435668 | +0x460 -> +0x6a8 |
| 0x927e8 | x460 | f942318c | f943558c | +0x460 -> +0x6a8 |
| 0x92820 | x460 | f9423129 | f9435529 | +0x460 -> +0x6a8 |
| 0x92ab4 | x460 | f9423108 | f9435508 | +0x460 -> +0x6a8 |
| 0x92f08 | x460 | f9423348 | f9435748 | +0x460 -> +0x6a8 |
| 0x92f2c | x460 | 9111835a | 911aa35a | +0x460 -> +0x6a8 |
| 0x93e94 | x460 | f9423109 | f9435509 | +0x460 -> +0x6a8 |
| 0x93ea0 | x460 | 91118119 | 911aa119 | +0x460 -> +0x6a8 |
| 0x9400c | x460 | f9423108 | f9435508 | +0x460 -> +0x6a8 |
| 0x943f4 | x460 | f9423108 | f9435508 | +0x460 -> +0x6a8 |
| 0x92f70 | x4a0 | b944a12a | b947892a | +0x4a0 -> +0x788 |
| 0x92f94 | x4a0 | 91128129 | 911e2129 | +0x4a0 -> +0x788 |
| 0x9369c | x4b0 | 3952c108 | 39564108 | +0x4b0 -> +0x590 |
| 0x93abc | x4b0 | 3952c108 | 39564108 | +0x4b0 -> +0x590 |
| 0x93d00 | x4b0 | 3912c2e8 | 391642e8 | +0x4b0 -> +0x590 |
| 0x93d44 | x4b0 | 3952c109 | 39564109 | +0x4b0 -> +0x590 |
| 0x93d4c | x4b0 | 9112c114 | 91164114 | +0x4b0 -> +0x590 |
| 0x94018 | x4b0 | 3952c289 | 39564289 | +0x4b0 -> +0x590 |
| 0x94128 | x4b0 | 3952c100 | 39564100 | +0x4b0 -> +0x590 |
| 0x93e98 | x4b4 | 9112d2f7 | 911662f7 | +0x4b4 -> +0x598 |
| 0x94034 | x4b4 | 9112d294 | 91166294 | +0x4b4 -> +0x598 |
| 0x940b4 | x4b4 | 3952d109 | 39566109 | +0x4b4 -> +0x598 |
| 0x940bc | x4b4 | 9112d114 | 91166114 | +0x4b4 -> +0x598 |

## A2. X pool loops (containers moved to +0x5a8 = 0xe8 + 0x26*0x20)
| 0x8e290 | aa1f03f5 | d28004d5 |
| 0x8e330 | f10012bf | f100babf |
| 0x8e898 | aa1f03f6 | d2809816 |
| 0x8e9c8 | f10202df | f11702df |
| 0x95250 | aa1f03f9 | d2809819 |
| 0x952d0 | f101833f | f116833f |
Pool imm offsets left unchanged (they are relative to the shifted index): 0x8e29c 0x8e2a8 0x8e310..0x8e328 0x8e8c4 0x8e9ac
0x8e9b8 0x95274 0x95280 [V].

## A3. B accesses re-based (+0x1cc -> +0x1084)
| 0x83cc0 | b1cc | f900e909 | f9084509 | +0x1d0 -> +0x1088 |
| 0x83d34 | b1cc | b941d108 | b9508908 | +0x1d0 -> +0x1088 |
| 0x83d60 | b1cc | b941d108 | b9508908 | +0x1d0 -> +0x1088 |
| 0x83da0 | b1cc | b901cd28 | b9108528 | +0x1cc -> +0x1084 |
| 0x83e94 | b1cc | b941d108 | b9508908 | +0x1d0 -> +0x1088 |
| 0x83f34 | b1cc | b901cdcb | b91085cb | +0x1cc -> +0x1084 |
| 0x83f38 | b1cc | b941d1cd | b95089cd | +0x1d0 -> +0x1088 |
| 0x83f44 | b1cc | b901d5cd | b9108dcd | +0x1d4 -> +0x108c |
| 0x83f5c | b1cc | b901d1d1 | b91089d1 | +0x1d0 -> +0x1088 |
| 0x841ac | b1cc | b901cd09 | b9108509 | +0x1cc -> +0x1084 |
| 0x8442c | b1cc | b941d12a | b950892a | +0x1d0 -> +0x1088 |
| 0x846a0 | b1cc | b941cd08 | b9508508 | +0x1cc -> +0x1084 |
| 0x84714 | b1cc | b901cd1f | b910851f | +0x1cc -> +0x1084 |
# Review (independent adversarial review, 10 Dec 2026)
Verdict: valid with corrections, no redesign. All 410 original words of the appendices and every new word re-checked against
main.bin / llvm-mc [V]; independent AE-register scan found no tail access outside A3 (intra-procedural: strong evidence, not proof).

Corrections applied to the plan:
- **R1 (0x7590c `cmp w20,#3; b.hi`, 71000e9f -> 71001e9f)** [V]: 0x758ec skips the whole listener reset for i > 3 (including the
  unlink of the old kart, K+0x1641 / listener+0x50). Patch the bound; the pan trampoline calls Orig first, then writes the 5..8 values.
- **R2 (+0xe4/+0xe8)** (superseded 11 Dec: the pair IS read, see "Final plan" §B.1): 0x758ec also writes a second pan pair; its only reader 0x777f8 selects it when w6 bit 0 is clear, and the
  only caller 0x77d1c passes w6 = 1 (0x77d0c `orr w6,wzr,#1`) [V], so the pair is never read. The trampoline writes
  +0xe4/+0xe8 = +0xf4/+0xf8 for 5..8 so the listener stays consistent.
- **R3 (0x7723c)**: stays #4 (x25 indexes the director [4] pointer arrays and 0xd0 entries; raising it would read out of range
  and call through a bad vtable on hardware) [V].
- **R4 (missed, 0x77d6c `cmp w1,#3; b.hi`, 71000c3f -> 71001c3f)** [V]: AE method updating listener+0x130, called per sound object
  from 0xbb840 and 0xbc24c. Step 3.
- **R5 (missed, 0x76cd4, first word f81d0ff5)** [V word]: second unrolled viewport lookup (caller 0xa09f0, AE = G+0x888) setting
  listener+0x13b and fading the listener+0x60 filter for a local's kart: trampoline with the same extraVp fallback as 0x76bf0. Step 3.
- **R6**: the 0x76bf0 / 0x76cd4 fallback loops over j < nLocal - 4 only (with 5/7 locals the empty cell's extraVp is active with a
  kart that may be a CPU kart).
- **R7**: HX3/HX4/HX7 call Orig first and then extend to 8 (no whole-function replacement).
- **R8 (HX6)**: keep the 8 pools in lockstep, copy the original behaviour of pushing a null item when the free list is empty
  (0x95274..0x95290 and 0x9417c dereference without checks); log the 8 pool counts after each course load.
- **R9**: SO+0x9c vec3[4] (writer 0xa7008, clamp 0xa7080): entries 4..7 go to the SO ext (0x40 B spare) instead of overwriting
  entry 0.
- **R10**: KartMgrCtorHook fills M+0x3060..0x307f with -1.
- **R11 (0x88570)**: x0 is already AE there: the count comes from view8 (split, nLocal), offline only.
- Label fix: X+0xb8 is a copy of listener+0xf4 (3D pan offset), not the volume.
Open points to measure in Eden before step 3:
- engine capacity 8 adds per-handle output work also in 1-4P (not byte-identical in CPU): measure audio-thread load on hardware;
- 0x108900 / 0x108938 water state per view falls back to view 0 for cells 5-8 (underwater filter of P1 for P5-P8) [H]: analyse;
- the count passed to 0x7586c by its callers (`[K+0x28]+0x104`) for 5..8: log it.
- the temporary TMPAUD log hooks are removed before implementation.

# Step 1 verification: GDB watch targets
X = value of `aud8: X=%p`, B = `aud8: B=%p`, AE = `aud8: AE=%p`, M = `R0: M=%p`. Use rwatch/awatch for a few seconds of racing
(region/zone changes, items, an underwater part if the course has one) and once across a course load. Any PC not listed = missed site.
| Range | Expected PCs (still touching the old storage) |
|---|---|
| X+0x68..0x77 (idle s32[4]) | ctor memset (bl at 0x8dc2c, PC inside memset), 0x8def0, 0x8def4; Orig of 0x8fcf8 every frame: 0x8fd08, 0x8fd10, 0x8fd48, 0x8fd4c, 0x8fd6c, 0x8fd88, 0x8fd8c, 0x8fdb0, 0x8fdcc, 0x8fdd0, 0x8fdf0, 0x8fe0c |
| X+0xb8..0xc7 (pan f32[4]) | ctor memset, 0x8df38, 0x8df88; course load 0x8ed78, 0x8ed7c, 0x8eda8, 0x8edc8, 0x8ede8, 0x8ee00 |
| X+0xe8..0x167 (old pools) | ctor memset; 0x8f170 (ldp, each point-source add at course load). Nothing per frame, nothing in the dtor |
| X+0x1e8..0x217 (zone/prev/fade) | ctor memset, 0x8ded4, 0x8ded8, 0x8dedc, 0x8df24, 0x8df28, 0x8df2c, 0x8df50, 0x8df54, 0x8df58; Orig 0x8e3dc: 0x8e3e0, 0x8e3e4, 0x8e3e8, 0x8e3f4; Orig 0x8e404: 0x8e40c; course load 0x8ed70, 0x8ed74, 0x8ed80, 0x8ed84, 0x8edb0, 0x8edb4, 0x8edd0, 0x8edd4, 0x8edec, 0x8edf0, 0x8ee04, 0x8ee0c; per frame 0x92770..0x9278c (dead copy) |
| X+0x304..0x353 (zone/filter state) | ctor memset (bl 0x8dca8) and 0x8dcac..0x8dcfc, 0x8df10..0x8df20, 0x8df3c..0x8df4c, 0x8df6c..0x8df7c, 0x8df8c..0x8df9c; Orig 0x8fcf8 every frame: 0x8fd1c..0x8fd2c, 0x8fd58..0x8fd68, 0x8fd9c..0x8fdac, 0x8fddc..0x8fdec |
| X+0x460..0x47f (kart u64[4]) | ctor 0x8dd88, 0x8dd8c, 0x8dd90, 0x8dd94, 0x8df04, 0x8df34, 0x8df60, 0x8df84; Orig 0x8fcf8 reads 0x8fd14, 0x8fd54, 0x8fd94, 0x8fdd8 (null, the vt call is skipped). A write anywhere = missed writer (also flagged by the once-per-X log) |
| X+0x4a0..0x4b7 (area s32[4], u8 flags) | ctor 0x8ddac, 0x8ddb0, 0x8ddb4, 0x8df00, 0x8df08, 0x8df0c, 0x8df30, 0x8df5c, 0x8df64, 0x8df68, 0x8df80; Orig 0x8e3dc: 0x8e3ec, 0x8e3f0, 0x8e3f8, 0x8e3fc |
| point-source item +0x24..0x27 (one item of [X+0xd0]) | 0x8f104 and 0x93364 (`str xzr` clears) only; 0x933ac / 0x933b8 must touch +0x20..0x23 only while the count is 4 |
| B+0x1cc..0x1fb | B ctor 0x7eae4, 0x7eaec, 0x7eaf8, 0x7eb00, 0x7eb08, 0x7eb0c; B reset 0x7fbb4..0x7fbe4. Nothing else |
| AE+0x590..0x5a0, AE+0x5f0..0x610 (old AE tail, now listener 4 +0x0..0x10 / +0x60..0x80) | listener ctor 0x75fe4 (its Orig for p+0x500, PCs in 0x75fe4..0x762xx), AE ctor memset (0x75d6c), listener reset 0x758ec..0x75ae8 for i = 4 (returns at 0x7590c, i > 3) and the reset loop body 0x76624.. called by 0x76734 for listeners 1..7 (8->1->N transitions: menus, ceremony, replay). Per frame in 4P: nothing |
| M+0xf0..0xff | M ctor 0xa8c00 (Orig in KartMgrCtorHook, if it initialises the range), 0xaa2c8 `stp x8,x8,[x19,#0xf0]` (dead fill). 0xaa078 / 0xaa2fc / 0xaa35c must not appear (re-based in 1a) |

# Final plan (11 Dec 2026): W for 8 views, then step 3 activation
Two Opus plans (static analysis of a runtime dump of main with step 1 installed) and an independent Opus review of each; every
original word below was re-read from the dump by the review [V]. Order of work and commits: (A) W for 8 views, own commit and Eden
test; (B) step 3 activation, own commit and Eden test. Startup: 365 / 655 trampolines today, about 374 after A and 383 after B.

## A. W: course environment-effect manager for 8 views
### A.1 What W is [V unless marked]
- fx = `[0x398898()]+0x268`, W = `[fx+0x70]`, 0x168 B, created in 0x108234 (alloc 0x1082fc, ctor `0x105b20(W, cap)`, single
  caller) with `cap = 4` (0x108304, the only literal 4 of W). Created only when `[0x7e7404()+8]` is 4 or 7 (race modes [H]).
- Shared: W+0x8 "AreaEnv_<course>" effect object (draw group 0, all views) and 16 area handles bound to it.
- Per view v < cap, every array sized by cap (W+0xe8) and every access `csel` to element 0 when v >= count:
  W+0x18[v] "AreaCam_<course>" and W+0x28[v] "ViewManualEffect" effect objects, draw group 0x16+v, with handles at W+0xb8[v] /
  W+0xc8[v]; W+0xe0[v] state entry (stride 0x14): area mask, area cache, countdown, +0xc camera water depth, +0x10 camera under water
  (water query at the camera of `layerSystem[v+2]`), +0x11 kart flag, +0x12 reset request.
- Readers outside W: audio 0x93c8c (0x108900 under water / 0x108938 depth, listener index = view index, underwater filter of
  listener l), the kart screen object 0x14ed00 (0x108968), 0xcec5c (0x1088c8 reset). No inline access to `[fx+0x70]` elsewhere
  (review scan of every `ldr xN,[x?,#0x268]`).
- Per frame: 0x106910(W, n) with n = fx+0x1b0 (loops v < n: 0x106a14 area lookup, 0x106d60, 0x106f4c, 0x107238 -> 0x1077b0 water,
  0x10791c / 0x107a08 kart screen object), and the delegate 0x107af0 (loop v < cap: ViewManualEffect handles at the view camera).
- n = fx+0x1b0 is computed only in 0x108388: number of active Scene viewports. Callers: 0x108324 (race start), 0x1088c8 (camera
  controller reset), 0x3d779c (race reset / views-changed notifier).
- Today with 5..8 locals cells 5-8 get only the shared AreaEnv particles; view-local effects (water entry/exit in front of the
  camera, AreaCam) are missing, and listeners 4..7 would read P1's underwater state. [H] in 5P/7P n may be 5 (Scene vp[4] = empty
  cell active), which would make view 4 alias P1's entry with the camera of slot 6; the first log settles it.
- Render side needs nothing new: groups 0x1a..0x1d (views 4..7) are already added "own view only" by E3b (FxViewGroups8Hook).

### A.2 Patches
Gate `env8::Wide()`: 5..8 local players and offline, read from settings like SceneInitRaceHook (independent of call order).
All 9 inline words checked before installing, all or nothing (`w8: unexpected word at %x`). InlineCtx is enough at every site [V].

| # | Site | Orig | Hook | Registers (hook runs before the instruction) | Action |
|---|---|---|---|---|---|
| W1 | 0x108308 | aa0003f4 | inline EnvCap8Hook | x0 = W (allocated), w1 = 4 (set at 0x108304), ctor call next | `if (Wide()) W[1] = 8` |
| W2 | 0x1083f4 | b940ce88 | inline EnvViewCount8Hook | x19 = fx, x20 = scene; fx+0x1b0 already written | if split && Scene vp[1] active (`(active\|2)==3`): n' = active vp[0..3] + active extraVp[j < split-4]; write fx+0x1b0 = n' only if W = [fx+0x70] != 0 and n' <= [W+0xe8] (M3), else leave the game's value |
| W3 | 0x106adc | 8b090d0b | inline ScreenLayer8Hook | w9 = v+2 | camera of view v: area lookup |
| W4 | 0x1070b4 | 8b29cd0b | inline ScreenLayer8Hook | w9 = v+2 | camera: course-specific emitter |
| W5 | 0x1077f4 | 8b29cd0b | inline ScreenLayer8Hook | w9 = v+2 | camera: water query |
| W6 | 0x107c38 | 8b29cd0b | inline ScreenLayer8Hook | w9 = v+2 | camera: ViewManualEffect handles |
| W7 | 0x1072cc | 3100051f | inline EnvViewKart8<21> | w21 = v, x0 = scene (dead later), w8 = Scene+0xb0[clamp4 v] | split && 4 <= v < split: X0 = &extraVp[v-4] - 0x38, W8 = 0 (game reads active +0x40, kart +0x4c) |
| W8 | 0x107948 | 3100051f | inline EnvViewKart8<19> | w19 = v | same (screen object 0x14f9fc) |
| W9 | 0x107a34 | 3100051f | inline EnvViewKart8<19> | w19 = v | same (screen object 0x14fa04) |
| W10 | 0x1088c8 | existing ScreenFxFlagHook | trampoline | x0 = fx, w1 = vp | `W = [fx+0x70]; if (W && vp >= [W+0xd8]) recount (0x108388); else Orig` (Orig's own `vp < n` stops controllers 6/7 in 6P) |

ScreenLayer8Hook hardening (M1, also hardens A2 and the Gesso sites): remap w9 6..9 -> 14..17 only if `proto::ls`, `proto::layer[j]`
are non-null and `[[proto::ls+0x48]][14+j] == proto::layer[j]`; otherwise `W[9] = 2` (a 3D layer that always exists: one frame
with a wrong camera, never the 2D layer at slot 6..9, which fails the Layer3D check and reads address 0x68). Log the first fallback.

### A.3 Why 1-4P is unchanged
W1 keeps cap 4 unless Wide(); W2-W9 need `view8::split` and v >= 4, and the W2 clamp n <= cap keeps every v < 4 when cap is 4 (stale
split included); W3-W6 only change w9 in 6..9, impossible with v <= 3; W10 is identical for vp < 4 and with cap 4.

### A.4 Edge cases
- 5P/7P: n = split, the empty cell gets its own entry and objects with its 3D Sub camera and kart 0, exactly as the spectator vp of
  vanilla 3P (slot 3 -> kart 0) [V 0x7e78ec]. Accepted vanilla behaviour: on courses 0x25/0x78 the empty cell's 0x14fa04 call acts
  on P1's on-screen object, as in vanilla 3P.
- Intro flyover, replay, single-view modes: Scene vp[1] not active -> W2 keeps the game's count; cap-8 objects stay idle.
- n shrinking (restart while vp[1] inactive): emitters of views 4..7 are neither updated nor killed, as in vanilla when n drops.
- Order (M2) [H]: W2 needs `view8::split` and extraVp when 0x108324 runs. If the log shows 0x108324 before SceneInitRace, stop and
  re-plan (no workaround).
- Memory (M4): about 3 KiB per extra view (2 effect objects 0x278 B, 20 handles 0x48 B, arrays) plus unknown internal allocations,
  from the race scene heap; the game does not null-check these allocations. Measure.
- Cost per frame and extra view: one water query, one area scan, up to 4 handle updates.

### A.5 Logs (MK8DX_LOG=1)
1. `w8: hooks installed (9 sites)` / `w8: unexpected word at %x`.
2. W1: `w8: W cap %d (wide %d, split %d, mode %d, course %d, heap free %zu -> %zu)` (free size of the current heap before the ctor
   and at the first frame).
3. W2: `w8: views %d -> %d (split %d, cap %d)` with the game's value first (settles n = 4 or 5 in 5P/7P and the order vs the
   SceneInitRace line).
4. First 8 remaps / fallbacks per race: `w8: view %d camera slot %d -> %d (site %x)`; first 8 kart mappings `w8: view %d kart %d`.
5. Every 300 frames in split, for v < n: `w8: e[%d] mask %x depth %.1f under %d`.
6. W10: first 8 calls with vp >= 4: `w8: reset view %d (count %d)`.

### A.7 Result (Eden, 11 Dec 2026, driven with a virtual keyboard)
- Startup: `env8` hooks installed, trampolines 374 / 655, step 1a/1b lines, 34 `patch 7d`, 0 unmapped accesses in the whole run.
- 8P race on a course with long underwater parts: W created after SceneInitRace with cap 8 (split 8, mode 4); views 4..7 use camera
  slots 14..17 and karts 4..7 at every site, no fallback to slot 2; the per-view state entries e[0..7] show independent depths
  (e.g. e[4] 2.4, e[0] 32.3) and the under-water flag; water effects drawn in all 8 cells; resets of views 4..7 go through Orig
  (count 8). Abandon -> menu OK.
- 4P race on the same course: cap 4, no remap/kart lines, underwater effects as in vanilla.
- M2 order: W is created after SceneInitRace in the race scene [V log]. Not run: 5P/7P, GDB sanitizer, heap growth measured only as
  "allocatable" at creation (0xa50ddb0 in 8P vs 0xac93020 in 4P, different moments of the session).

### A.6 Eden test (maintainer drives, "fatto")
1. Startup log: step 1a/1b lines, `w8: hooks installed`, trampolines about 374 / 655, 0 unmapped.
2. 1P and 4P race: `W cap 4`, no `w8: view` lines.
3. 8P race on a course with underwater parts: P5 dives while P1 stays above -> `e[4] under 1`, `e[0] under 0`, then the reverse;
   screenshot of the water entry effect in cell 5 vs cell 1 (and Switch 2 reference if available). GDB sanitizer run (no unmapped).
4. 5P and 7P on the same course: `e[0]` follows only P1; empty cell has its own entry.
5. Results, replay, menu, then a 6P race: no crash, cap/views lines as expected.

## B. Step 3: activation of 8 listeners
### B.1 Corrections from the review [V]
- The +0xe4/+0xe8 pair is read: 0xbb878..0xbb89c in the per-voice update 0xbb3e8 (only when AE+0x6c >= 2) picks
  listener+0xe4/+0xe8 when the voice has an owner SO (`[voice+0xd8] != 0`), else +0xf4/+0xf8; pan = offset + width * p, clamped to
  [-1, 1]. 0x777f8 (single caller, constant w6 = 1) always takes +0xf4/+0xf8. Values: maintainer decision of 11 Dec (table above).
- 0xbb3e8 walks the active-window list, so the raised clamp 0xbb74c does not change 4P (windows 0..3 only).
- 0x76bf0 scans Scene vp 0..3 (not AE); its caller 0xaa328 runs every frame.

### B.2 Word patches (83, all orig words [V])
- Clamps `cmp #4 -> #8` (new = orig + 0x1000), 58: AE 9 (0x76798, 0x76998, 0x76bd8, 0x76f20, 0x77ab8, 0x77be4, 0xbb74c, 0xbbb94,
  0xbc14c), SO 15, M 2 (0xaa06c, 0xaa350), X 21, B 11: the site lists of appendix A4 / Part 2 A1-A3 plus the three new AE sites.
- A1: the 21 madd of 0x76dfc, Rn x25 -> x24 (word - 0x20); x25 stays clamped for the director (0x771bc, 0x771d4, 0x77294, 0x772a0).
- Bounds: 0x7590c 71000e9f -> 71001e9f (R1), 0x77d6c 71000c3f -> 71001c3f (R4), 0x84284 71000d1f -> 71001d1f (B loop over M+0x10c
  listener karts), 0x84058 f100115f -> f100215f (BGM zone combine over 8 entries; needed when the main listener is 4..7; 4P unchanged
  if B+0x230 == 0 [H, GDB watch]).
- Not raised [V]: 0x7723c (R3), director 0xc8d64..0xce3c4, the af/b2/b4/acb24 clamps (constant indices from the stack),
  0xaa9e4 / 0xac374 (already #8).
- Left as the game does (no patch): voice-limit table 0x78c90 takes its column 4 for n >= 5 (every row >= the 4P column), and
  M+0x110 = 3 for n 5..8 has no effect (its only reader 0xaa3b8 is dominated by M+0x10c = N) [V].

### B.3 Hooks (9)
Install gate: aud8::ok && aud8::ok1b && kart8::ok, all words, hook sites and neighbour words checked first (all or nothing).
| # | Site | Orig | Type | Action |
|---|---|---|---|---|
| H1 | 0x88570 | 97ffb8e0 | inline | X0 = AE, W1 = count: if W1 == 4 && split && rlm::sceneType == 3 && r = raceMgr+0x178 in 5..8 && r == nLocal: W1 = r (null raceMgr -> r = -1) |
| H2 | 0x772c0 | 34000088 | inline float | i = X24: split && 4 <= i < 8: X27 = i-4, `[X29-0xd0]` = extraVp - 0x38 (Scene vp i -> extraVp[i-4]) |
| H3 | 0x772a4 | f9400008 | inline float | split && proto::active && 4 <= i < 8 && proj[i-4] with the vtable of X0: X0 = proj[i-4] (fovy of the cell) |
| H4 | 0xc97e8 | 93407c2b | trampoline | (dir, i, mtx, pos, at, f): split && proto::active && 4 <= i < nLocal && cam[i-4] valid: listener pose from the cell camera (eye, eye + (c-eye)*f, view rows with -(R·p)); each output may be null; else Orig |
| H5 | 0x76bf0 | f81e0ff3 | trampoline | r = Orig; if r < 0 && split: first j < nLocal-4 with (extraVp[j].active\|2)==3 && kart match -> 4+j |
| H6 | 0x76cd4 | f81d0ff5 | trampoline | l = H5 rule; split && 4 <= l < AE+0x6c: ae[0x1cb + l*0x140] = 1, 0x7400c(ae + 0xf0 + l*0x140, v, 0.0); else Orig |
| H7 | 0x758ec | 6dbc23e9 | trampoline | Orig; if n in 5..8 && 0 <= i < n: write +0xec, +0xf0, +0xf4, +0xe4, +0xf8 = +0xe8 = 0.5 from the table above |
| H8 | 0x7586c | 1e2703e0 | trampoline | if n in 5..8 && 0 <= i < n: sys = 0x875fc(), null-check sys and [sys+0x2d8], AE = 0x88580(sys), if AE && AE+0x6c == n -> own pan[n][i]; every other case Orig. AE is computed only after the n/i test (0x7586c is also called from menus, 0xe1da8) |
| H9 | 0xa7090 | 2d521123 | inline float | 4 <= i = X20 <= 7: e = Ext(SO = X19); X8 = e ? e + 0x40 + (i-4)*0xc - 0x9c : X19 (SO+0x9c entries 4..7 into the extension spare) |
Neighbour words: 0x8856c 321e03e1, 0x76e28 910403fd, 0x770ec f9001bf3, 0x772b8 f100171f, 0x772bc 9a9f331b, 0x772a0 f8797900,
0xc97ec 7100103f, 0x77598 94014894, 0xa7088 9b152509, 0xa708c 9b164d08, 0x75870 71000c1f.

### B.4 Why 1-4P is unchanged
Indexes >= 4 exist only with count >= 5, which only H1 produces (race scene, split, r == nLocal). Clamps: indexes < 4 give the same
result. A1: x24 == x25 for i < 4. Bounds: i <= 3 and M+0x10c <= 4; 0x84058: entries 4..7 hold zone -1 or 0 and do not contribute.
H2-H6 and H9 need split and i >= 4; H7/H8 return Orig for n <= 4. No memory added (all [8] storage exists since step 1).

### B.5 Edge cases
- 5P/7P empty cell: no listener (N = nLocal), as the 4th cell of vanilla 3P; H5/H6 loop j < nLocal-4 only.
- CPU karts never get a listener. Count going down (results, ceremony, replay, menu): 0x76624 resets listeners 1..7, M+0x3060 refilled
  by the step-1 hook; X/B entries >= N keep stale values as vanilla 4 -> 1 does.
- Replay: only listener 0 follows (0x772e0). Menus: H1 needs sceneType 3; H5 result rejected by the caller when >= AE+0x6c.
- Order [H]: H1 needs split of the current race; if 0x884ec ran first, r != nLocal keeps 4 (fails safe). Check in the log.
- cfg+0xbc stays 4 (same source value as the listener capacity, meaning unknown) [H]: check that engine Window4..7 produce output.
- Water: after part A, 0x93cc4 / 0x93ce0 read the listener's own W entry for l 4..7 without changes.

### B.6 Logs (MK8DX_LOG=1)
1. `aud8: step 3 installed (83 words, 9 hooks)` / `aud8: step 3 NOT installed (unexpected word at %x)`.
2. H1, every call: `aud8: listener count %d -> %d (split %d nLocal %d race+0x178 %d scene %d)`.
3. H7, once per (n, i): `aud8: L%d n=%d pan %.3f vol %.2f off %.3f off2 %.3f width %.2f`.
4. H8: first 8 calls while split is set, whatever n is: `aud8: 2D pan i=%d n=%d -> %.3f` (" (game)" when Orig answered).
5. H5/H6, first hit per listener: `aud8: kart %d -> listener %d (extraVp %d)`; H4 first 3 calls per i >= 4; H9 first hit.
6. Frame 600 of each X, then every 3600 frames (implemented: AE+0x6c, split, nLocal, B+0x230, B+0x210 and per listener the fields below): AE+0x6c, X+0x498, M+0x10c, B+0x210, engine active-window count; for i < N: listener kart, K+0x1628, K+0x1641,
   K+0x162c, kartOf[i], listener-kart distance.

### B.7 Eden test (maintainer drives, "fatto"; at most 4 hardware watchpoints, use gdb `commands`)
1. Startup: step 1a/1b/3 and w8 lines, trampolines about 383 / 655.
2. 1P race: no H1 line. 4P race: `4 -> 4`, frame-600 counts 4; watch B+0x230 (no hit) and listener 4 +0x50 (no hit).
3. 5P race: `4 -> 5`, L0..L4 lines = 5P row; L4 linked to kartOf[4], small listener-kart distance; 0xc97ec never reached with
   w1 >= 4 while proto is active.
4. 8P race: `4 -> 8`, 8P row, all listeners linked, 8 active windows; sanitizer run (no unmapped).
5. Results, replay, menu, then 6P and 1P races: `-> 1` / `-> 6`, no stale links, no crash. Restore use_gdbstub=false.
6. Listening test (maintainer, later): P5-P8 slipstream, slash wind, voices, coins audible in their cells far from P1-P4; 2D voices
   panned to their column; 4P identical to the release. Hardware: audio-thread load with 8 windows (Switch 1, 6 Joy-Cons).

### B.8 Still [HYPOTHESIS]
B+0x230 never written after the ctor; [K+0x28] == G and K+0x162c = local index; proto cam/proj classes equal the director's
(vtable checks keep it safe); 0x884ec after SceneInitRace; W race modes and n in 5P/7P today; record+0x14 zone flag meaning;
no reader of SO+0x9c; reader of +0xf0 not located (values 0.9/0.85/0.8 support "volume"); voice-limit column 4 acceptable on hardware.

### B.9 Result (Eden, 11 Dec 2026, driven with a virtual keyboard; no GDB run)
[V log] Startup: `aud8: step 3 installed (83 words, 9 hooks)`, env8 9 sites, trampolines 383 / 655, Iris Xe. 0 `Unmapped` lines in
every run below.
- 8P, Dolphin Shoals, full race to the results and the next-course screen, then abandon: `listener count 4 -> 8 (split 8 nLocal 8
  race+0x178 8 scene 3)`; L0..L7 lines equal to the 8P row of the pan table (own pan -0.750 .. 0.750 step 0.429 column-major,
  +0xf4 by column, +0xe4 bottom row /3, width 0.5, volume 0.60); `kart 4..7 -> listener 4..7 (extraVp 0..3)`; `L4..L7 pose from cell
  cam` with the eyes of the four bottom cells; first SO vec3 store of L4 redirected to the extension. In race (frame 3600):
  AE+0x6c = 8, listener i -> kart i with K+0x1628 = i, K+0x1641 = 1, K+0x162c = i for i = 0..7 (every listener linked to its own local
  kart), B+0x230 = 0. Frame rate the same as before step 3 (23-33 fps, Iris Xe).
- 5P: `4 -> 5 (split 6 nLocal 5)`, L0..L4 = 5P row; env8 views 0..5 active (the empty sixth cell keeps its own state), 6..7 mask 0.
- 4P: `4 -> 4`, no L lines, W cap 4. 1P: no H1 line, count 1, W cap 4.
- Not seen: H8 (0x7586c) was never called in these races (callers 0xb189c, 0xb48d4, 0xb4bfc are conditional 2D player sounds that did
  not fire), so the 2D pan of 5..8 is still unverified. Listening test and audio-thread load on hardware: open.

### B.10 Second run (Eden, 30 Dec 2026, AMD Radeon 890M, automated, see eden_autotest.md)
[V log] 8P, 5P, 4P, 3P, 1P VS races, 6P battle and 5P GP in one session: listener count = number of locals in every race, each listener linked
to its own kart, 0 `Unmapped`, no crash. H8 (2D pan, 0x7586c) now seen for i = 0..7 at n = 8: values equal to the 8P row. First GDB sanitizer
run with 8 listeners (two 8P races, quit to the menu): 0 stops. The maintainer accepts issue #3 on this evidence, without a listening test
(single sounds are hard to tell apart in a race); audio-thread load on hardware to be checked in the final console run.
