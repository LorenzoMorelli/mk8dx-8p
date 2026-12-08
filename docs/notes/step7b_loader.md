# Step 7 B – Loader of the character resources in the menu (sys = 0x8ace44())

Static analysis of `img/main.ann.asm` (4.0.1). Words verified: `step7b_data/loader_verify.py` -> `loader_verify.txt`
(66/66 OK). No Eden/GDB start. [V] = VERIFIED (disassembly or already existing logs), [H] = HYPOTHESIS.

## 0. Summary
- The character change does not go through 0x148038: there is a **per-frame scheduler** (0x3deee8) that serves **only one slot at a time**,
  and only when **all** the existing KartUnits (up to dir+0xc0 = 8) are in state 3. The loading thread loads into slot i,
  the callback notifies **unit[i]**, which swaps the buffer of slot **unit+0x40** and rebuilds itself with **0x89fc4c(unit+0x40)**.
  With 8 players the four indices coincide (i = sys+0x2d8[i] = unit+0x40 = entry+0x230; log: unit+0x40 = 0..7, entry+0x230 = 0..7).
  So the callback does not get the wrong KartUnit [V].
- **Correction of a reading:** `sys+0x5040 = 0` is the normal idle state. Every 30 frames the scheduler sends a preload of type 10
  (0x8826a0), which zeroes 0x5040 and does not put back bits 2..13 (flag 0x200, no cycle per slot) [V]. The right indicator of "thread
  blocked or dead" is **sys+0x5050 ≠ 0 that stays so** (request type in progress). In that case the scheduler exits immediately (0x3def10)
  and all 8 previews stay still.
- **Most likely cause [H strong]: the init creates a sharing between slots that the double buffer does not foresee.** At the init at 8,
  KartResHook (karts 4..7 without entry) makes the KartUnits 4..7 be built with the resources of **slots 0..3** (0x16ec7c -> 0x16eddc ->
  0x89fc4c). From then on the front model of unit j+4 uses the active buffer of slot j. The double buffer of slot j
  knows a single user: at the 2nd change of Pj the thread reloads exactly that buffer (`0x892338(L[1-cur])`), while unit j+4 is still
  drawing or destroying it. The result is an inconsistent resource, which explains "works for a few changes, then it blocks",
  the floats read as pointers and the failures also in the models of units 0..3.

## 1. How the loading of a slot is requested [V]
**Scheduler 0x3deee8(this)**: called by 0x3df438 only if KartDirector+0xe9 is 1 (menu). `this` is a menu manager;
this+0x8d4 is the next slot of the round.
1. Exits if `sys+0x5050 ≠ 0` (busy) or if `sys+0x4f19 == 0`.
2. For i = 0..11 takes `u = 0x13d540(dir, i)` (NULL if i ≥ dir+0xc0). If `u+0x350` is 1 ("changed"), increments
   `u+0x354` (frames since the change, maximum 999) and puts bit i in mask. It also checks that **all** the u have `+0x358 == 3`.
3. If mask ≠ 0, all are idle and the system is free, it scans the slots starting from this+0x8d4. For every slot i with the bit:
   `res = 0x89fc4c(i)` (KartResHook), `e = rm+0x58[rm+0x1cc[i]]` (**rm+0x1cc[i] read without a check for -1**, 0x3df0f8),
   `desc = e+0x210` (0x1c bytes). Then `res->vt+0x18(desc)` / `vt+0x10(desc)` tell whether the resource is different
   (body 0x34/0x1d: also e+0x2a8 bit 2).
   - If it is different and `u+0x354 ≥ 0x15` (21 frames of waiting): `u+0x358 = 4` (0x3df194), clears e+0x2a8 bit 2, `u+0x350`, `u+0x354`,
     sets `u+0x361 = 1` and `this+0x8d4 = i+1`, then calls **`0x88259c(sys, 1<<i)`**.
   - If it is equal: clears +0x350/+0x354 and calls 0x16f2a8(u) (shows the model again, no loading).
4. If there are no requests: one preload every 30 frames, **0x8826a0(sys, entry)** (type 10, entry round-robin 0..15).

**0x88259c (type 5)**: refuses if busy. Otherwise writes `sys+0x5050 = 5`, wakes the thread (vt+0x18), zeroes
`sys+0x5040` and calls **0x8821c0(sys, 0x86f7d4(), mask)**.

**0x8821c0** (who writes sys+0x2d8 and sys+0x4d1c):
- activates the callbacks: `sys+0x4ee8/0x4ef8/0x4f08 = sys+0x4ef0/0x4f00/0x4f10`. These three delegates are written by the init of the
  KartDirector (0x13d998..0x13d9b8, only with e9 = 1);
- `sys+0x4d1c+i*0x1c` = settings(0x86f7d4)+0x30+i*0x1c for i = 0..11;
- for i = 0..11 sets `sys+0x2d8[i] = -1`. If bit i is in mask and `rm+0x18c[i] ≠ -1`: `desc[i] = entry[rm+0x18c[i]]+0x210`
  (0x86f074) and `sys+0x2d8[i] = i`. This is the branch where slot 0 is prepared, that is always in the menu. In the other branch
  `sys+0x2d8[i] = entry+0x22c`.
- The maps are built like this: `rm+0x18c[entry+0x230] = entry+0x48` (0x868e30). 0x869040 assigns k = 0,1,.. to the entries with
  +0x230 ≠ -1: `entry+0x22c = k`, `rm+0x1cc[k] = entry index`. With 8 players and entries 0..7 → slots 0..7 are all identities [V
  for the entries from the logs; maps to be measured].

Answer (1): the index is **the slot of KartUnit i**, which coincides with kart = entry+0x22c and with the resource slot entry+0x230.
The request concerns a single slot. 8 loads never start together: the scheduler queues them one after the other,
each after 21 frames of waiting.

## 2. Thread (0x882a40..0x883318) and callback [V]
Flags per type at 0xf73d50: type 5 = 0xc (bit 2 = cycle per slot, bit 3 = 0x8920ec), type 10 = 0x200, type 2 = 0x10, type 6 = 0x2.
Cycle 0x882fd4, for i = 0..11 with `w23 = sys+0x2d8[i] ≠ -1`:
- predicate `sys+0x4ee8` = 0x13e2ac(dir, w23): **unit[w23]+0x358 == 4**. If false it skips the loading and only sets the bit;
- `L = sys+i*0x20+0x160+cur*8`, with cur = +0x170. **`L+0xd38` is the buffer prepared by 0x891984** (vt+0x20(L, heap), 0x8919e0),
  not "loaded resource". If prepared: `0x892338(L[1-cur], desc_i)` (+0x8920ec). Otherwise loads into the default
  `sys+0xf8[i]` (0x892338 or 0x892080);
- if there is the callback `sys+0x4ef8`: **callback(w23) and no swap here** (0x8830d8). Without callback it swaps +0x170 of slot w23;
- then `sys+0x5040 |= 0xf73d14[w23]`; at the end of the cycle `|= 0x3ffc`; second cycle (bit 3) with callback 0x4f08 -> 0x16f12c(unit)
  (`+0x361 = 1`); `|= 0x200000`; at the end `sys+0x5050 = 0`.

**Callback**: delegate dir+0x100 → ptmf 0x13e2e8(dir, w23) → if e9 and w23 < dir+0xc0: **0x16f08c(unit[w23])**:
- if `unit+0x350` is 1 (changed again during the loading): state 7, no swap and no construction;
- otherwise swaps +0x170 of slot **unit+0x40** (if L[cur]+0xd38 ≠ 0), then **0x16eddc(unit)**: `sel' = 1-sel` (+0x34c),
  `res = 0x89fc4c(unit+0x40)`, 0x16def4 (kart 0x370 from res, driver 0x1620/0x1548), **0x16e0cc(list, res+0xd40)** → 0x1724c0 →
  0x122cd4. The latter re-reads `0x89fc4c([obj+0x10]+0xa8)`, uses res+0x528/+0x8d8 and 0x68f2dc, then looks for "m_Body" /
  "emission_intensity" in the **kart** model (obj+0x18). Finally state 5.
- Per frame (0x16e8d4, table 0xf24198): 5 → 0x16eb20 (swaps sel, destroys the old model) → 6 → 7 → 8 → 9 → 10 → 3.

Answer (2): it notifies **only the KartUnit of the requested slot**. It uses the **active resource after the swap** (= the buffer just
loaded, through 0x884b50: active if prepared, otherwise default), never the default one if the slot is prepared. Everything happens in the
loading thread, model construction included.

## 3. Why a model without m_Body or an inconsistent resource
Excluded or scaled down:
- callback to the wrong KartUnit: no, the indices are identities [V];
- missing state in slots 4..7 prepared only with 0x891984: 0x884bd8 does for i < n **only** 0x891984 (s0 = 1.5) on the two
  loaders. 0x892018 on the 12 defaults and the other inits (0x884f2c, 0x8852b8) do not depend on i. The callbacks are global
  (sys+0x4ef0..), predicate and callback check dir+0xc0 = 8. No other state is missing [V]. From the logs slots 4..7 already use the
  double buffer (cur = 1, both d38 ≠ 0);
- KartResHook with 16 entries: triggers **only if rm+0x1cc[kart] = -1** (0x86e8e4 → rm+0x1cc[k]; unsigned comparison with rm+0x50 = 16) [V].

Hypotheses in order:
- **H1 [H strong] – sharing created at the init.** At the init rm+0x1cc[4..7] = -1, so KartResHook → Orig(kart-4) and the models
  of units 4..7 are built from the active buffer of slots 0..3. The redirect really acted at the init (§7, stage 1 #1).
  Consequences:
  - (a) at the second change of Pj (j = 0..3) the thread reloads the buffer still used by unit j+4. It is use after free in the
    rendering/animation of the model of unit j+4: "float as pointer" reads 0xBF0BDEDD/0xBF26B0FA. In slots 1..3 cur = 1
    on entry, slot 0 cur = 0 (log 7b13);
  - (b) when unit j+4 is rebuilt (P5..P8 change), 0x16eb20 destroys its old model. It thus releases bindings and
    refcounts (0x68f2dc / 0x6a8230) inside a resource of slot j that in the meantime may have been reloaded for unit j. The
    next construction of unit j finds a damaged resource: "m_Body" missing (models of unit0/unit1 in log 7b13) and jump
    to 0 in 0xd4ffc → ... → 0x6dd30c;
  - (c) if the thread dies, sys+0x5050 stays ≠ 0 and the scheduler sends nothing more: **all 8 previews still**.
- **H2 [H] – rm+0x1cc[4..7] stays -1 also in the selection at 8** (map 0x869040 not recomputed). In that case the sharing is
  permanent: the scheduler reads `rm+0x58[-1]` (0x3df0f8, garbage pointer as entry → random desc → continuous reloads)
  and models 4..7 are rebuilt from slots 0..3 while the loads go into slots 4..7. P5 keeps the old character,
  the coins are a fallback of the body [H].
- **H3 [H] – block without crash:** if a request for slot k finds `rm+0x18c[k] = -1`, then sys+0x2d8[k] = -1. No
  loading and no callback: unit k stays forever in state 4 and the scheduler never finds "all in 3", so everything
  stops with sys+0x5050 = 0.
- 3D coins in P6-P8 [H]: fallback model of the kart when the resource of that kart in the buffer does not match the descriptor
  (see H1b/H2). There is no static proof of which fallback it is.

## 4. Proposed minimal fix
All the words are verified in `loader_verify.txt`.
1. **Break the sharing of the init (for H1).** In `m3d8::PrepareLoaders()`, after the 0x891984s, for k = 4..7 set
   `unit[k]+0x350 = 1` and `unit[k]+0x354 = 0x15`: the scheduler immediately rebuilds 4..7 from their own slots. With `KartSchedHook`
   (trampoline 0x3deee8 `d101c3ff`) save `this` and, only once, write `this+0x8d4 = 4` so that 4..7 go first.
2. **No reload of slots 0..3 as long as 4..7 still use their resources.** Hook on 0x88259c (`a9bc5ff8`, single caller
   0x3df2dc). If `mask = 1<<j` with j < 4 and a unit k ∈ 4..7 has not yet been rebuilt from its own slot (mod flag), swap
   the request:
   - unit j: `+0x358 = 3`, `+0x350 = 1`, `+0x354 = 0x15`;
   - unit k: `+0x358 = 4`, `+0x350 = 0`, `+0x354 = 0`, `+0x361 = 1`;
   - then `Orig(sys, 1<<k)`.

   The "rebuilt" flag for k is set in a hook on 0x16eddc (`a9bd57f6`) when `0x89fc4c(k) == 0x884b50(sys, k)` and the slot
   returned is k.
3. **H2:** in KartResHook, outside `init8`, do **not** redirect. If `rm+0x1cc[kart] = -1` outside the init, log and return
   `Orig(kart)` only after having fixed the map: mod `rm+0x1cc[k] = k` and `entry[k]+0x22c = k` for the entries with +0x230 = k,
   as 0x869040 does. Better still call 0x869040(rm) (start to be confirmed: the function ends at 0x86917c, `fstart`
   makes it start from 0x869040) on entering the selection at 8.
4. Keep MatFindHook/MatUseHook as a safety net. With 1-3 active they must stay at 0 events.

## 5. What to measure at runtime (log only)
- Every 30 frames in the selection at 8 and at every change of value:
  - `sys+0x5050`, `sys+0x5040`;
  - for units 0..7: `+0x358 +0x350 +0x354 +0x361 +0x348`;
  - for slots 0..7: `cur`, L[cur];
  - `rm+0x1cc[0..11]`, `rm+0x18c[0..15]`, entry[0..7] `+0x22c +0x230 +0x48`.
- Log-only hooks:
  - 0x88259c (mask, caller);
  - 0x16f08c (unit, unit+0x40, +0x350, cur before and after);
  - 0x16eddc (unit+0x40 and **res = 0x89fc4c(unit+0x40)**, with the slot and the buffer to which res belongs: comparison with
    sys+i*0x20+0x160/+0x168);
  - KartResHook with a counter when it redirects (kart, idx, init8).
- Tests: H1 is confirmed if, in sel8 before every change, res of unit k (4..7) = buffer of slot k-4 and the failure appears at the
  2nd change of the same Pj. H2 is confirmed if rm+0x1cc[4..7] = -1 in sel8. H3 is confirmed if a unit stays in state 4 with
  sys+0x5050 = 0. Thread dead if sys+0x5050 stays ≠ 0 for more than 120 frames.
