# Step 6b – HUD of cells 5-8, intro/Lakitu, partitions (static plan, main 4.0.1)

Static analysis: offset = decompressed main (`../img/main.bin`), disassembly `../img/main.ann.asm`; layouts from
`romfs-tmp/v4/race.sarc` (4.0.1). Eden not run, `src/` not modified. Extracts in `step6b_data/h_*`.
Labels: [VERIFIED] = read in the asm/in the layouts; [HYPOTHESIS] = to be confirmed in Eden.
Complementary to `step6b_plan.md` (other agent: drawing order, fix **E1** = segment ids per slot).

## 0. Short answer

| problem | cause | fix | certainty |
|---|---|---|---|
| numbers of cells 5-8 in **red** | per-player colour = `0x420d18(entry)` → `0x86593c` → `0x86a708(entry+0x4c)`: table `{0,1,2,3}`, **index ≥ 4 → 4**, +1 → **colour 5 = red team** (frame 5 of `ColorPtn` in `rc_L_LapCoin_00`: base R=255) | INLINE **0x86a720** (`cmp w20,#4`, 0x7100129f): with split, index 4..7 → 0..3 | cause [VERIFIED], visual effect [HYPOTHESIS] strong |
| **position (rank) missing** | the Rank is shown only from `0x5500e4` (per-frame update of the viewport object: timer +0x10c → `0x513e24`), which the Race page calls **unrolled at 5** (race+0x358[0..4]) in 0x534de4: objects 5..8 are never updated | INLINE **0x5350a8** that calls 0x5500e4 on objects 5..n-1 | [VERIFIED] |
| other blocks unrolled at 5 in the Race page | 0x53430c: end of race (`0x551294`/`0x5512c4` and/or), `0x551378`, `0x551914`, `0x5502f0`; 0x53635c (item alarm: only 0..4 and slot < 4) | 4 INLINE + 1 trampoline (§1.4) | [VERIFIED] |
| flash of the extra views before the intro | [HYPOTHESIS] strong: the black fade (`L_Fade_00` of the common page, 2D Main slot 10) is drawn **before** the extras (order by slot, `step6b_plan.md`) → solved by E1; moreover the extras do not follow the enabled state of 3D Sub0 | E1 + per-frame enabling synchronised with Sub0 (`+0x78` bit0, `mgr+0xc72`) | partial |
| intro camera only 1-4 | the director binds karts only to viewports 0..3 (`0xc89cc`, `cmp x21,#4`) and the "pushed" cameras (`0xc9074`) have clamp vp ≥ 4 → 0; the cell 5-8 copies only the kart descriptor | `RelCam`: before the start copy the **effective camera of Sub0** (matrix) carried from P1's kart to the cell's kart | mechanism [VERIFIED], orbit source [HYPOTHESIS] |
| Lakitu/traffic light only 1-4 | loop 0x7e9b04 only vp 0..3; **SetSlot 0x10f120 hides the Lakitu if slot ≥ 4** (0x10f198) | trampoline 0x7e9b04 + INLINE **0x10f198** | [VERIFIED]; number of Lakitus [HYPOTHESIS] |
| `P_Partition_*` partitions invisible | common page on the **2D Main (slot 10)**, drawn before the extras; the panes are fine (visible parent, alpha 255, no animation touches them, right positions for 6P/8P) | **solved with E1** (same problem as point 1 of `step6b_plan.md`) | [VERIFIED] layout; [HYPOTHESIS] the rest |

## 1. HUD of cells 5-8 (point 2)

### 1.1 Colour chain (red) [VERIFIED] — `step6b_data/h_color_chain.asm`
```
0x547f78(page, obj0xc0, vpObj)            (RaceView onCreate 0x547d20 → 0x547ed4)
  [sp+0x2c] = vpObj+0xf8 = Scene-entry+0x10 = entry id of the kart (for the extras: hud8::extraVp[j].locSlot = 0x86e8e4(d))
  0x5489e4: w21 = 0x420d18(entryId)
     0x420d18: if settings+0x27 (teams) → 5/6 according to entry+0x228; if raceMgr+0x178 < 2 → 0;
               otherwise 0x86593c(entry) (+1)
     0x86593c: w0 = entry+0x4c (local index) → b 0x86a708
     0x86a708: cmp w20,#4 ; b.lo table ; otherwise 4         ← 0x86a720 / 0x86a724
               lazy table 0x135b354 = {0,1,2,3}
  → colour = 1..4 for P1..P4, **5 for local indices 4..7** (5 = red team, 6 = blue team)
  0x5489f8  0x512720(ItemBox, colour)
  0x548a04  Rank+0x1dc = colour      (0x513c24: 1..4 → frame colour-1+8/12; >4 → frame 5±1 = team variants)
  0x548a14  0x512fa4(LapCoin, colour)  → frame of animation group 4 (ColorPtn/TexPtn) = colour
  0x548a24  0x514ecc(…, colour); 0x548a3c/0x548a60 0x526048(…, colour)
```
Layout `rc_L_LapCoin_00`, animation `ColorPtn` (10 frames): `W_CoinBase_00`/`W_FlagBase_00` have a black vertex colour
in frames 0..4, **R=255 at frame 5**, (0,50,255) at frame 6 (`step6b_data/h_layouts.txt`) → red coin and
lap bases. 0x86a708 has a single caller (0x865940); 0x86593c has two: 0x420d18 (per-view HUD: 0x5489e4,
0x52432c, 0x524d04) and 0x420da0 (0x505460, 0x50b008, 0x520600: other elements with player colour, where 5 = "non
local" [HYPOTHESIS: map icons/names]). `entry+0x4c` is 4..7 for locals 4..7 with the mod (CompactLocalsHook uses
`e+0x4c <= 7`).

Fix H6b-C [VERIFIED site/word; effect HYPOTHESIS strong]:
```cpp
/* 0x86a720 `cmp w20,#0x4` (0x7100129f), inside 0x86a708(localIndex) -> colour-1. With split the indices 4..7
   take the colours of P1..P4 (same look as cells 1-4; ColorPtn frames 1..4 identical, Rank frames 8..15). */
HOOK_DEFINE_INLINE(PlayerColorIdxHook) {
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint32_t l = ctx->W[20];
        if (view8::split && l >= 4 && l < 8) ctx->W[20] = l - 4;
    }
};
/* install: PlayerColorIdxHook::InstallAtOffset(0x86a720); */
```
Variant: `ctx->W[20] = 0` for all 4..7 if a single colour is preferred. Intended side effect: 0x420da0 too
treats locals 5-8 as locals (colour ≠ 5).

`0x50efa8(obj, slot)` [VERIFIED, no intervention]: sets the frame of an animation to `(slot & 1) + 2` (or
`slot & 1` if settings+8==3 and +0xc==3) → for slots 4..7 identical to 0..3.

### 1.2 Position chain (L_Rank_00) [VERIFIED] — `h_rank_5134d4.asm`, `h_rank_perframe.asm`
```
0x547f78: w20 = vpObj+0xf4 (kart = Scene-entry+0x14 = view8::kartOf[i]; for the extras hud8::extraVp[j].kart)
  0x5480b4 0x50e824(page, root, "L_Rank_00", &0, &kart) → Rank object (0x1e8 B, vt [0x1309900]), +0x1d0 = kart; page+0x1f8
  0x548a78 vpObj+0x38 = Rank, +0x30 = LapCoin, +0x28 = ItemBox, 0x548ae0 vpObj+0x110 = 1 (active)
Rank 0x513914 (bind): kartObj = raceSys(0x7e7434)->[0x190+4*8]->+0x218->+0x68[kart] → +0x198;
  position = kartObj+0x40 (u16) → +0x1d4/+0x1d6; 0x513ecc per frame follows +0x40.
Visibility: 0x513e24 = show (In, +0x1d8 = 1), 0x513e78 = hide.
  0x551190(vpObj) (arms: +0x10c = 360)   ← cycle COUNTED on race+0x350 at 0x534418..0x534450 (extras included)
  0x5500e4(vpObj) (per frame): if +0x20 and +0x110; if !+0x111: +0x10c-- and at 0 → 0x513e24(+0x38)  ← 0x550224
  0x5500e4 is called ONLY in 0x534de4 (per-frame vt of the Race page), unrolled:
     0x535044 [0], 0x535064 [1], 0x535084 [2], 0x5350a4 [3], 0x5350bc [4]     (no cycle over +0x350)
```
So the timer of the extras stays at 360 and the Rank does not appear. Neither 0x86eb1c nor raceMgr+0x1cc are in the chain
(raceMgr+0x1cc is only used to compute the entry id `0x86e8e4(d)` put in extraVp.locSlot).
Other per-frame functions inside 0x5500e4 (0x5502f0 if kart+0x3c bit0, 0x550698, 0x550844, 0x5510f8) were
also skipped for the extras.

### 1.3 Fix H6b-R (per frame of objects 5..8) [VERIFIED]
`0x5350a8: ldr w8,[x19,#0x350]` (0xb9435268), reached only after the call for object [3] (no jump
points to it); x19 = Race page. The branch that skips everything (state +0x120 == 3 and +0x12c == 0, 0x53501c) does not pass here.
```cpp
namespace hud8 {
    static void EachExtraObj(uint8_t* race, void (*fn)(uint8_t*)) {      /* viewport objects 5..n-1 (race+0x358 at 9) */
        if (!view8::split || !race || *(int32_t*)(race + 0x354) != 9) return;
        int n = *(int32_t*)(race + 0x350); uint8_t** v = *(uint8_t***)(race + 0x358);
        for (int i = 5; i < n && i < 9; i++) if (v[i]) fn(v[i]);
    }
}
HOOK_DEFINE_INLINE(RaceVpFrameHook) {                      /* 0x5350a8 in 0x534de4: after 0x5500e4(obj[3]) */
    static void Callback(exl::hook::InlineCtx* ctx) {
        hud8::EachExtraObj((uint8_t*)ctx->X[19], [](uint8_t* o) { mk8dx::Fn<void (*)(uint8_t*)>(0x5500e4)(o); });
    }
};
```

### 1.4 The other blocks unrolled at 5 (same class) [VERIFIED] — `h_race_unrolled5.asm`, `h_53635c_alarm.asm`
All in 0x53430c (vt calc/states of the Race page, x19 = page). Verified hook sites: original word,
no incoming jump except where indicated, non-PC-relative instruction.

| INLINE site | word | where | what to do for objects 5..n-1 |
|---|---|---|---|
| **0x534848** | 0xf9417668 `ldr x8,[x19,#0x2e8]` | after the 5 reductions (only incoming jump 0x5347fc, same block) | if `o+0x110`: `W22 \|= o[0x111]!=0; W20 &= 0x551294(o); W21 \|= 0x5512c4(o)` (0x551294 = "arrived more than 179 frames ago" or inactive; 0x5512c4 = LapCoin current lap == total laps). **Without this the race may end when 1-4 have finished** [HYPOTHESIS on the effect] |
| **0x53467c** | 0x91088261 `add x1,x19,#0x220` | after 5× `0x551378` (hides ItemBox/LapCoin/Rank/…, then transition 0x8ba5fc) | `0x551378(o)` |
| **0x5345e0** | 0xf941ae68 `ldr x8,[x19,#0x358]` | before index 4 of 5× (`str wzr,[o,#0x108]; 0x551914(o)`) | `*(int32_t*)(o+0x108)=0; 0x551914(o)` (0x5345f0 is a `b`, avoided) |
| **0x5349a8** | 0xf9401108 `ldr x8,[x8,#0x20]` | between index 3 and 4 of 5× `0x5502f0` (incoming jump 0x534990, same block) | `if (!o[0x111]) 0x5502f0(o)`; x8 must not be touched |
| (battle) 0x534bb4 / 0x534ccc | 0xf81e0ff3 | 5× 0x551584 / 0x551594, only settings+8==3 && +0xc==2 | optional: trampoline, after Orig the same conditions and call on the extras with +0x110 |

Example (the others identical in scheme):
```cpp
HOOK_DEFINE_INLINE(RaceFinishReduceHook) {                 /* 0x534848 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        uint8_t* race = (uint8_t*)ctx->X[19];
        if (!view8::split || *(int32_t*)(race + 0x354) != 9) return;
        int n = *(int32_t*)(race + 0x350); uint8_t** v = *(uint8_t***)(race + 0x358);
        for (int i = 5; i < n && i < 9; i++) {
            uint8_t* o = v[i]; if (!o || !o[0x110]) continue;
            ctx->W[22] |= o[0x111] != 0;
            ctx->W[20] &= mk8dx::Fn<bool (*)(uint8_t*)>(0x551294)(o) ? 1 : 0;
            ctx->W[21] |= mk8dx::Fn<bool (*)(uint8_t*)>(0x5512c4)(o) ? 1 : 0;
        }
    }
};
```
**Incoming item alarm** (0x53635c(race, which 0/1, kart), 6 callers 0x5404fc..0x540b84): looks for the kart only in
race+0x358[0..4] and then `slot < 4` (0x5363cc `cmp w8,#4; b.hs`) → page 0x65+slot → 0x547aec(page, which, kart)
(starts page+0x1e0[which], `L_Alarm_00/01` [HYPOTHESIS]). Trampoline (first instruction 0xf81d0ff5
`str x21,[sp,#-0x30]!`):
```cpp
HOOK_DEFINE_TRAMPOLINE(RaceAlarmHook) {                    /* 0x53635c(race, which, kart) */
    static void Callback(uint8_t* race, int32_t which, int32_t kart) {
        Orig(race, which, kart);
        if (!view8::split || kart < 0 || *(int32_t*)(race + 0x354) != 9) return;
        int n = *(int32_t*)(race + 0x350); uint8_t** v = *(uint8_t***)(race + 0x358);
        for (int i = 5; i < n && i < 9; i++) {
            if (!v[i] || *(int32_t*)(v[i] + 0xf4) != kart) continue;
            int s = *(int32_t*)(v[i] + 0x100); if (s < 4 || s > 7) return;
            int id = hud8::kIds[s - 4];
            uint8_t* pg = mk8dx::Fn<uint8_t* (*)(int*)>(0x8bf0ec)(&id);
            if (pg) mk8dx::Fn<void (*)(uint8_t*, int, int)>(0x547aec)(pg, which, kart);   /* pages 4..7 are RaceView (same factory) */
            return;
        }
    }
};
```
Note: with `kart == -1` the original finds vp4 (inactive, kart -1) and stops at `slot < 4`: no effect.

### 1.5 Other uses of slot 4..7 in the extra pages
- 0x54fea0 [VERIFIED]: vpObj+0x48 = effect `WinLogo`/`FinishLogo` ("2DLayout") with id **0x34+slot**, saved as
  u8 in +0xfa of the emitter (0x485df4). The Lakitu also uses an id per view (0x16+slot, §2.3): these are effect
  groups per view 0..3; 0x38..0x3b for the extras probably do not exist [HYPOTHESIS] → finish logo perhaps
  missing/wrong in cells 5-8. To be observed at the end of the race; possible fix: INLINE on 0x54fea0
  (`add w20,w8,#0x34`, 0x1100d114) to use 0x2c (the "all views" value of the branch 0x54fea8).
- 0x547d5c / 0x547df4 (slot, vp) already handled; 0x53635c §1.4; no other `cmp #4` on the slot in 0x547f78
  (the `cmp #3/#4` there concern settings+8/+0xc).

## 2. Intro, enabling of the extras, Lakitu (point 3)

### 2.1 (a) Enabling of the extras [VERIFIED unless indicated] — `h_sub_enable.asm`
- 3D Sub0..3: enabled by **0x3cd194(mgr, …)** (called by RlmSync 0x3cbd94 at 0x3cbfa8 and by 0x3cc86c):
  `enable(sub[i]) = mgr+0x9d4+i*0x20 (slot flag, written by RlmSync 0x3cbf4c from the type of the Scene entry)
  && !mgr+0xc72` (0x3cd264..0x3cd278); **mgr+0xc72** is set to 1 by event 2 of 0x3d58e4 (which also turns off all
  layers with 0x3cd104) and cleared by event 3.
- 2D Sub: 0x3cd008 (list mgr+0x160, flag mgr+0xbe9).
- The proto turns on the extras when `split && sceneType==3 && mgr+0xbd8>=2 && attached` and does not realign them any more.
- Probable cause of the flash [HYPOTHESIS] strong: the black fade of the race is `L_Fade_00` (N_All_01) inside
  `rc_RaceView_Cmn_00`, Race page on the **2D Main slot 10** (0x406b1c-0x406b30 `mov w2,#0xa`); per
  `step6b_plan.md` the GPU executes the segments by slot id, so the extras (14..17) and the extra 2Ds (18..21) come out
  **above** the fade and are seen while the rest is black. **E1 solves it.**
- In addition (cheap, robust): per-frame enabling synchronised with Sub0 / 2D Sub0. In `proto::PerFrame`, in place of the
  block `if (want != active) {...}` for the enables:
```cpp
uint8_t** sub = *reinterpret_cast<uint8_t***>(m + 0x128);
uint8_t** t2 = ls ? *(uint8_t***)(ls + 0x48) : nullptr;
bool on3 = sub && sub[0] && (sub[0][0x78] & 1) && !m[0xc72];        /* effective state of 3D Sub0 (0x3cd264) */
bool on2 = t2 && t2[6] && (t2[6][0x78] & 1);                          /* 2D Sub0 (slot 6) */
for (int j = 0; j < Extra; j++) {                                     /* 0x6651a8 does nothing if the bit does not change */
    mk8dx::Fn<EnableFn>(0x6651a8)(layer[j], want && on3 && j < Used());
    if (hud8::layer2d[j]) mk8dx::Fn<EnableFn>(0x6651a8)(hud8::layer2d[j], want && on2 && j < Used());
}
```
  (leave `active = want` for the rest of the logic). It covers the cases in which the game turns off the Subs (event 2,
  inactive slots); it does not cover the fade (E1 is needed).

### 2.2 (b) Intro camera [mechanism VERIFIED, orbit source HYPOTHESIS] — `h_director_cam.asm`
Director (0xb00 B, [0xc7a48()]+0x1f8):
```
stack per viewport vp 0..3 = dir+0x70+vp*0xd0: +0x78 head (node-0x10: [node] = descriptor, +8 priority, +0xc node type),
  +0x80 count, +0x88 free nodes
0xc89cc (bind, called by 0xc8830, 0xcedb0, 0x13ef00 on rear-view change, 0x3d763c): for vp 0..3 (cmp x21,#4 at 0xc8b2c)
  k = 0xc8f48(dir, vp) (= Scene vp.kart, clamp 5); src = (*e[3]) ? e[1] : e[0] (e = dir+0x3d0+k*0x28);
  node priority 10, type 1; dir+0x3b0[vp] = node
0xc9074(dir, vp, desc, &type, prio) PUSH: clamp vp>=4 -> 0. Callers: 0xce318 (class vt 0x11b8d50, obj+8 = vp, type 2,
  prio 20), 0x147f90 (vp 4 -> 0, type 3, prio 30), 0x3f056c (vp 0), 0x502f68 (vp 0, type 3, prio 30); 0xc8e68 = REMOVE
0xc8b60 (update): for vp 0..3 head → 0xc8d1c: desc type 0 = external camera (dir+0x60[vp] = d+0x10, dir+0x68[vp] = d+0x18),
  1 = 0xc9568 (pos/at/up/fovy → dir+0x5b0+vp*0x60, dir+0x730+vp*0xc0), 2 = 0xc9698
KartCamUnit (0x1184e4 → 0xc8f24): e = {unit+8 desc0 (normal camera), unit+0x40 desc1, unit+0x78, &unit+0xca};
  unit+0xca = rear view (0x1190ec from Vehicle+0x171 bit2; sounds 0x54/0x55) → desc1 is the backward camera, NOT the intro.
```
`proto::DescCam(kartOf[4+j])` reproduces only the "type 1" node of the bind. If in cell 1 during the intro a node of higher
priority wins (type 2/3, pushed with vp clamped to 0..3) or the orbit is computed only for the karts with
a view, the cell 5-8 stays on the fixed camera (desc0 with the kart standing still) — exactly the symptom.
Note: the `KartCam` fallback uses `Pose(0)`/`KartDesc(0)` (kart 0), not `kartOf[0]`: to be fixed anyway.

Fix H6b-I (independent of the source): if the camera actually used by 3D Sub0 is not that of P1's kart, the extra cells copy
**the Sub0 camera carried** from the kart `kartOf[0]` to the cell's kart (same orbit phase). The Sub0 camera is `sub[0]+0x68` (0x3cc29c:
`mgr+0x958[vp]` or `mgr+0x1d8`), with view matrix at +0x8 (Matrix34f) [VERIFIED STRUCTS]; eye/at/up are derived from the matrix, so it
also holds for non-LookAt cameras.
```cpp
static bool RelCam(int k, uint8_t* c, uint8_t* pj, uint8_t* sub0) {
    uint8_t* c0 = *(uint8_t**)(sub0 + 0x68); uint8_t* p0 = *(uint8_t**)(sub0 + 0x70);
    float* P0 = Pose(view8::kartOf[0]); float* Pk = Pose(k); uint8_t* d0 = KartDesc(view8::kartOf[0]);
    if (!c0 || !P0 || !Pk) return false;
    const float* M = (const float*)(c0 + 0x8);                 /* rows: camera X, Y, Z; column 3 = translation */
    float eye[3], at[3], up[3];
    for (int i = 0; i < 3; i++) eye[i] = -(M[0 + i] * M[3] + M[4 + i] * M[7] + M[8 + i] * M[11]);
    for (int i = 0; i < 3; i++) { at[i] = eye[i] - M[8 + i]; up[i] = M[4 + i]; }
    if (d0 && *(int32_t*)(d0 + 0x8) != 0) {                    /* same camera as P1's kart → no intro in progress */
        float dx = eye[0] - ((float*)(d0 + 0xc))[0], dy = eye[1] - ((float*)(d0 + 0xc))[1], dz = eye[2] - ((float*)(d0 + 0xc))[2];
        if (dx * dx + dy * dy + dz * dz < 1.0f) return false;
    }
    /* like KartCam: coordinates in the P0 system (axes X,U,F = P[0..8], T = P[9..11]) and reapplied to Pk */
    float le[3], la[3], lu[3], ve[3], va[3];
    for (int i = 0; i < 3; i++) { ve[i] = eye[i] - P0[9 + i]; va[i] = at[i] - P0[9 + i]; }
    for (int a = 0; a < 3; a++) { le[a] = Dot(ve, P0 + 3 * a); la[a] = Dot(va, P0 + 3 * a); lu[a] = Dot(up, P0 + 3 * a); }
    float* E = (float*)(c + 0x38); float* A = (float*)(c + 0x44); float* U = (float*)(c + 0x50);
    for (int i = 0; i < 3; i++) {
        E[i] = Pk[9 + i]; A[i] = Pk[9 + i]; U[i] = 0;
        for (int a = 0; a < 3; a++) { E[i] += Pk[3 * a + i] * le[a]; A[i] += Pk[3 * a + i] * la[a]; U[i] += Pk[3 * a + i] * lu[a]; }
    }
    if (p0) mk8dx::Fn<void (*)(void*, float)>(0x61bdd0)(pj, *(float*)(p0 + 0xa0));   /* Sub0 fovy [HYPOTHESIS: +0xa0 as Layer2D] */
    mk8dx::Fn<UpdMtxFn>(0x619a08)(c, c + 8);
    return true;
}
/* PerFrame, for cell 4+j:  if (!RelCam(k, cam[j], proj[j], sub[0])) { if (!DescCam(k, cam[j], proj[j])) KartCam(k, cam[j]); }
   (the projection must be copied again beforehand and the aspect reapplied by SetRect, as today) */
```
Risk: with P1's rear view active, `KartDesc` already chooses desc1 → no false positive; with full-screen "external" cameras
(course flyover) the extras are off anyway (mode < 2) [HYPOTHESIS].
Verification log (before writing RelCam): every 30 frames before the start, for vp 0:
`head = *(uint8_t**)(dir+0x78)`, `node = head-0x10`, `[node]`, `node+8` (prio), `node+0xc` (node type), type of the
descriptor `[[node]+8]`, comparison with `KartDesc(kartOf[0])` and with `KartDesc(kartOf[4])`; plus `unit+0xc8` and desc0
pos of karts 4..7. If the head stays node type 1 = desc0 of P1's kart that orbits while desc0 of kart 4 is still,
the orbit is in the KartCamUnit and depends on the view: then RelCam (which compares with d0) does not trigger and the "pre-start"
rule must be used (e.g. Lakitu state of kartOf[0] `+0x158 < 7`, §2.3) [HYPOTHESIS].

### 2.3 (b) Lakitu and traffic light [VERIFIED unless indicated] — `h_lakitu.asm`
```
Lakitu manager (x0 of 0x7e9b04, = [..+0x248], called by 0x86cb5c): +0x38 count, +0x40 ptr[]
  object (factory 0x110298, 0x3d0 B, ctor 0x7e80ec; vt [0x12fc000] = 0x11b9768): +0x168 view slot, +0x169 kart
0x7e9a68(mgr, kart) = Lakitu with +0x169 == kart (or NULL)
0x7e9b04: for each Lakitu vt+0xb0 (reset 0x10f1e0); then for vp 0..3 of Scene (cmp x25,#4 at 0x7e9c0c) with type==1:
          for each Lakitu with +0x169 == vp.kart → vt+0xb8(lak, vp.slot)
vt+0xb8 = 0x10f120 (override of 0x7e8868):
   0x7e8868: +0x168 = slot
   0x68fb7c(lak+8 (model), 1<<slot)          view mask of the model (u16 per sub-model, +0xc)
   effects [lak+0xb0]+0x120: +0xfa = slot<=3 ? 0x16+slot : 0 ;  +0xf8 = slot<=3 ? 1<<slot : 0xffff
   0x10f194: ldrb w8,[x19,#0x168]; 0x10f198: cmp w8,#4; b.lo ret; else +0xa4 &= ~2; vt+0x50(lak, 0)  ← HIDES
Other readers of +0x168: 0x7e8608/0x7e86a0 (re-apply vt+0xb8), 0x7e928c (+0x16e = 300+slot: exit frame,
  harmless), 0x10d0a0 (vt+0xd0 per frame: Scene+0xb0[slot, clamp <4 → 0] → P1's vp → director stack: hides if
  the head is node type 2), 0x10d20c/0x10f5c8/0x10f920 (0x690c6c(model, on, slot) per view → 0x6dc7d8)
```
Fix H6b-L:
```cpp
HOOK_DEFINE_INLINE(LakituHideGateHook) {                   /* 0x10f198 `cmp w8,#0x4` (0x7100111f) in SetSlot 0x10f120 */
    static void Callback(exl::hook::InlineCtx* ctx) {
        if (view8::split && ctx->W[8] >= 4 && ctx->W[8] < 8) ctx->W[8] = 0;   /* b.lo: no hiding for views 5..8 */
    }
};
HOOK_DEFINE_TRAMPOLINE(LakituAssignHook) {                 /* 0x7e9b04(mgr), first instruction 0xa9ba6ffc */
    static void Callback(uint8_t* mgr) {
        Orig(mgr);
        if (!view8::split) return;
        for (int j = 0; j < view8::split - 4 && j < 4; j++) {
            uint8_t* lak = mk8dx::Fn<uint8_t* (*)(uint8_t*, int)>(0x7e9a68)(mgr, view8::kartOf[4 + j]);
            if (!lak) { Logging.Log("[mk8dx-8p] L: no Lakitu for kart %d (count %d)", view8::kartOf[4 + j], *(int32_t*)(mgr + 0x38)); continue; }
            auto setSlot = reinterpret_cast<void (*)(uint8_t*, int)>(*(uintptr_t*)(*(uintptr_t*)lak + 0xb8));
            setSlot(lak, 4 + j);                                /* view mask 1<<(4+j) = R view of extra j */
        }
    }
};
```
Conditions/risks: (1) how many Lakitus exist (`mgr+0x38`, one per kart or only for the locals?) [HYPOTHESIS]: if
0x7e9a68 returns NULL for karts 4..7 they would have to be created with the factory 0x110298 (outside this plan);
(2) the mask `1<<(4+j)` assumes that the extra layer j is the R view 4+j (log "proto: link 3D SubN … index")
and that the Lakitu model has been extended to 8 views by ModelCreateHook (0x690c6c/0x6dc7d8 index per view);
(3) Lakitu effects in the extras with group 0 / mask 0xffff (game fallback: visible in all views)
[VERIFIED]; (4) the per-frame visibility (0x10cfc0) looks at P1's view (clamp) [VERIFIED].

## 3. P_Partition_* partitions (point 4)
[VERIFIED]
- Race page 0x69 (`rc_RaceView_Cmn_00`) registered on layer **10 = 2D Main** (0x406b1c `mov w20,#0x69`,
  0x406b30 `mov w2,#0xa`, 0x406b40 factory). The partitions are `pic1` panes children of `N_All_00` (visible, alpha 255),
  full screen 1280×720: `x` 1280×2 at y=0, `y` 2×720 at x=0, `y3l/y3r` at x=∓213 (6P: columns 426.7), `y4l/y4r` at
  x=∓320 (8P: columns 320), all alpha 255; y3*/y4* invisible by default (`step6b_data/h_layouts.txt`).
- No animation touches them (the only one that names them in the group is `ViewKind`, with keys only on L_RaceNum_00,
  N_BtInfoView_00, W_Check_00); 0x536a88 hides them only in mode 0/1 at creation; 0x53198c (onCreate of a
  parallel page, pause) hides x/y and turns them on again for mode 1/2, never y3*/y4*.
- So `hud8::ApplyPartitions` does the right thing and the positions must not be touched. The invisibility is the same
  as point 1 of `step6b_plan.md`: the 2D Main (slot 10) comes out before the extras (14..21) → **solved with E1**
  [HYPOTHESIS] strong. If after E1 the upper halves were also missing (where 2D Main is already above Sub0..3): check in the log
  that `hud8::cmnPage` is the instance of page 0x69 (`0x8bf0ec(&0x69)`) — 0x536a10 and 0x53198c both write
  `page+0x320` — and that 0x8ad8e8 returns non-null panes.

## 4. Hook/patch summary

| id | type | offset | word/first instruction | purpose | certainty |
|---|---|---|---|---|---|
| H6b-C | INLINE | 0x86a720 | 0x7100129f `cmp w20,#4` | colour P5-8 = P1-4 | VERIFIED |
| H6b-R | INLINE | 0x5350a8 | 0xb9435268 | 0x5500e4 for objects 5..8 (Rank) | VERIFIED |
| H6b-F1 | INLINE | 0x534848 | 0xf9417668 | end-of-race reductions | VERIFIED (effect HYPOTHESIS) |
| H6b-F2 | INLINE | 0x53467c | 0x91088261 | 0x551378 extras | VERIFIED |
| H6b-F3 | INLINE | 0x5345e0 | 0xf941ae68 | +0x108=0, 0x551914 extras | VERIFIED |
| H6b-F4 | INLINE | 0x5349a8 | 0xf9401108 | 0x5502f0 extras | VERIFIED |
| H6b-A | TRAMPOLINE | 0x53635c | 0xf81d0ff5 | item alarm 5-8 | VERIFIED |
| H6b-E | module | proto::PerFrame | – | enable extras = Sub0 state | VERIFIED (flash: E1 needed) |
| H6b-I | module | proto::PerFrame | – | RelCam during the intro | HYPOTHESIS (log first) |
| H6b-L1 | INLINE | 0x10f198 | 0x7100111f `cmp w8,#4` | do not hide Lakitu slot 4..7 | VERIFIED |
| H6b-L2 | TRAMPOLINE | 0x7e9b04 | 0xa9ba6ffc | SetSlot(4+j) on the Lakitus of karts 4..7 | VERIFIED (number of Lakitus HYPOTHESIS) |
| (opt.) | INLINE | 0x54fea0 | 0x1100d114 `add w20,w8,#0x34` | FinishLogo effect id for slot ≥ 4 | HYPOTHESIS |

Recommended order: H6b-C + H6b-R (one build, immediate effect on colours and position) → F1..F4 + A → E1 (other plan)
→ H6b-E → L1+L2 → camera log → H6b-I. All interventions are inert with `view8::split == 0` (1-4P unchanged).
