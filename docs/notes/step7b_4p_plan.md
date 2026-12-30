# Step 7b – 4P stuck after character selection with the "8 flow": cause and plan

Date: 4 Nov 2026. Static work only (`img/main.ann.asm`, `img/main.bin`) plus the Eden logs already present in `step7b_data/`.
Eden and GDB were not started and `src/` was not modified.
Verification: `step7b_data/fourp_verify.py` → `step7b_data/fourp_verify.txt` (**197 OK, 0 FAIL**). The script checks:
- the 4-byte words;
- the targets of `bl`, `b`, `b.cond`, `tbz` and `cbz`;
- the 5 jump tables;
- the encoding of the 2 new words.

Labels: **[V]** verified in the disassembly, **[D]** given by the logs, **[H]** hypothesis.

---

## 0. Summary
- **Exact cause.** The block is not in the selection advance (0x4ba938). It is in the **exit** from the page (vt87 0x4badb0), at
  **stage 4**: `0x14b5a4()` must return true, and it does so only if **all the visible models of the KartDirector** are in the
  "idle" state (+0x191 = 0) or "decided" (+0x191 = 4/0xb with +0xd5 ≠ 0). The loop scans `dir+0xc0` = **8** units, not the +0x8c0 = 4 of the
  selection [V].
  - In 4P units 4..7 are **visible** (`obj+0xd4 = 1`, log "unit4..7 … vis=1" [D]) but no player confirms them, so
    0x14b5a4 stays false forever: no kart page, no crash.
  - Units 4..7 are visible because the original hides the surplus units only in the range `[+0x8c0, 4)`
    (0x4b8658..0x4b8678, **fixed limit 4**). Meanwhile our `MenuKartCfgHook` configures them with type 2 ("all visible")
    like 0..3.
- **In the original** the number of menu KartUnits is **not** N. It is the **capacity** (4): it is decided by the default call
  `0x869180(rm, 4)` at 0x4f9e60, followed by `0x869a14` at the scene change. The KartDirector is born **before** the mode is chosen.
  The Ng button (0x4d99bc) changes only the entries and the locals.
  - In 1-3P units N..3 exist but are **hidden** on entering the selection. Also the B/A descriptors 2..3 stay those
    of startup, so in 2P you get +0x180 = 4.
  - The default 4 therefore holds in 2P too.
- **Plan (faithful to the flow, 0 new hooks).**
  - Bring the "hide units beyond N" loop from 4 to 8, with **2 words**:
    - 0x4b865c `71000edf` → `71001edf`;
    - 0x4b8674 `710012df` → `710022df`.
  - Optional but recommended: **remove** the word 0x4fa254 (entering the menu) from kFlow8. It does not affect the KartDirector, which
    is initialised earlier [D, 10 cases], and this way outside 5-8g the locals go back to 4 as in the original.
  - kFlow8 goes from 5 to 6 words: 0x4f9e60, the 3 limits and the 2 new ones.
  - With 1-4P the behaviour becomes that of the original in 1-3P: units beyond N exist but are hidden.
- **Verifiable prediction:** with the current build also **3P** gets stuck (type 2), while 1P and 2P pass (type 0/1 → units 4..7
  already invisible) [H].

---

## 1. Q1 – How the original determines the menu players (1P..4P)

### 1.1 Sequence [V unless stated]
| moment | site | what it writes |
|---|---|---|
| scene change (startup, return from race/demo) | 0x4f9e60 `orr w1,#4` → `bl 0x869180` (0x4f9e6c) | `0x869180(rm, 4, 1, 0)`: entries 0..3 human, 4..15 CPU; locals rm+0x178/+0x17c; maps rm+0x18c and rm+0x1cc (see 1.2) |
| right after, same sequence | 0x7e6100 → 0x8ac6a4 → `b 0x869a14` (0x8ac704) | **settings B** from the valid entries: desc[k] = entry+0x210, count with the mode 5 limit (0x86f4ec = 4) → **B+0x180 = 4** |
| creation of the menu scene | 0x3d6c38 → `b 0x7e6e54` | **A ← B**, full copy including +0x180 |
| KartDirector init of the menu | 0x13d7b8/0x13d7bc | `dir+0xc0 = A+0x180` = **4** (n KartUnits), resource slots 0..3 prepared and loaded |
| entering the menu (after the init, log [D]) | 0x4fa254 `orr w1,#4` → 0x4fa260 | `0x869180(rm, 4)`: 4 default locals again (settings and KartDirector **not** recomputed) |
| Ng button (events 0x13..0x1a) | 0x4d9774 `sub w21,w8,#0x12` (N = id−0x12); 0x4d99a8 cfg+0x1fa4 = N; 0x4d99bc `0x869180(rm, N, 1, 0)` | entries 0..N−1 human, N..15 CPU; rm+0x178 = N; **no** 0x869a14, **no** KartDirector |
| model configuration | 0x13e59c(dir, n, …) | same type for all units: n=1 → 0, n=2 → 1, n=3/4 → 2 (table at 0x131f32c); 0x147678: type 0 → only slot 0 visible, type 1 → slot < 2, type 2 → **all visible** |
| entering the selection (vt77) | 0x4b8308..0x4b862c, then 0x4b8658..0x4b8678 | for i < +0x8c0: state 3 → show, otherwise hide (0x14a7ac); then **hides i ∈ [+0x8c0, 4)** if +0x8c0 ≤ 3 |
| exit from the selection (vt87, stage 1) | 0x4bb000..0x4bb134 | `0x42022c(i, 4)` on 16 entries, then type 0 for the slots in state 7. B.desc[k] is updated only for the entries with k = +0x22c ≠ −1, then the count is redone (b 0x86f074) |

### 1.2 What `0x869180(rm, N, a, b)` does [V]
- Loop from N to 16:
  - i < N → `0x864fcc(e, &1)` (+0x44 = 1, human) and `0x8657dc(e)`;
  - i ≥ N → `0x864fcc(e, &2)` (CPU).
- `0x865238(e, 0)` on all: for the CPUs **e+0x230 = −1**. For i < N, `0x8651c4(e, k++)` sets e+0x230 = k and **e+0x224 = 0**.
- `0x869040`:
  - e+0x22c = −1 and rm+0x1cc[0..11] = −1;
  - for the entries with +0x230 ≠ −1: e+0x22c = k, **rm+0x1cc[k] = index**.
- Recomputes the locals: rm+0x178/+0x17c (0x869618..0x869684).

### 1.3 Who decides what (original)
- **Entries/locals**: always `0x869180`. 4 by default at the scene change and on entering the menu, N at the button.
- **settings+0x180 and descriptors**: `0x869a14` **only at the scene change**, with the default entries (4), then copied into A. In the menu only
  the types of the descriptors of the entries that still have k change. Those of the entries turned into CPUs (2P: desc 2..3) stay type 0 from startup,
  so **B+0x180 stays 4 even in 1-3P** [strong H, derived from the code of 0x42022c/0x86ebbc].
- **Type 4 in descriptors 4..7** ("end of list"): comes from the cleanup of 0x869a14 (12 types = 4) for the indices k ≥ number of valid entries.
- **KartDirector n** = A+0x180 at the init of the menu scene = **capacity** (4), not N. The default 4 of 0x869180 holds in 2P too: in 2P
  there are 4 units and 2..3 are hidden.
- **With kFlow8**:
  - 0x4f9e60 = 8 → 8 valid entries in 0x869a14 → B+0x180 = 8 (limit 8) → **n = 8**. The 8-unit KartDirector is born from the game code [D: log
    block lines 313-332, 383-467].
  - The 4g button puts 4 locals back (rm+0x1cc = {0,1,2,3,−1…}) but does not touch the KartDirector or the descriptors. B.desc[4..7] stays type 0
    (log "slot4..7 desc 0 0 0 0 type=0" [D]).

---

## 2. Q2 – From character selection to kart selection, and where it stops

### 2.1 Selection (per frame, 0x4ba77c → loop 0x4ba3c0) [V]
States of slot i (i < +0x8c0, array +0x904, relocated by the mod to +0xa28), tables 0xf29164/0xf29150:
- **2** → waits for `obj+0x191 == 3` (0x14a858) → 3;
- **3** = is choosing;
- **4** → waits for `obj+0x191 == 0` → 1;
- **5** (confirmed) → waits for CharaList 0x28+i to be closed (+0x120 ∉ [3,7]) → 6 and `0x14b46c(i)`. The latter, if the model is
  visible, calls 0x149b28: request for state 4 or 0xb in +0x1b8/+0x193, the "decided" animation;
- **6** → counter +0x908 up to 10 → **7**.

**Advance** (0x4ba81c..0x4ba948): counts the slots i < +0x8c0 in state 7 and compares them with `cfg+0x1fa4`. If equal it calls
`0x8ba5fc(this, this+0x1d0)` towards page 0x31. It uses only +0x8c0 and N, so in 4P it works even with 8 units.

### 2.2 Exit from the page (vt87 0x4badb0, stage +0x124, table 0xf2917c) [V]
| stage | site | condition to advance (0x8bbec4) |
|---|---|---|
| 1 | 0x4baf64 | entry types (16 × type 4, then type 0 for the slots in state 7), cfg+0x1434 |
| 2 | 0x4bb1bc | CharaList of the slots < +0x8c0 closed |
| 3 | 0x4bb278 | +0x938[i] ≤ 0 |
| **4** | **0x4bb2b4** | destination 0x2f..0x31 (kart = 0x31): **`0x14b5a4()` true** (0x4bb2bc/0x4bb2c0); otherwise `b 0x4bb4e8` = stays |
| 5 | 0x4bb2c8 | flag +0x220 of page 3 |
| 6 | 0x4bb350 | for the kart (w21 < 3) passes immediately |
| 7 | 0x4bb36c | ≥ 25 frames (+0x12c); for the kart skips 0x14ad4c; then 0x8bbc64 = opens the next page (onEnter kart 0x4c0898) |

**`0x14b5a4()`** [V] (0x14b5f4..0x14b6d8) scans `i < dir+0xc0`, with `obj = 0x13d47c(dir, i)`:
- unit ignored if `obj` is NULL or `obj+0xd4 == 0` (hidden);
- OK if `+0x191 == 0`, or if `+0x191 ∈ {4, 0xb}` and `+0xd5 ≠ 0`;
- **any other state → returns false.**

It is the only caller (0x4bb2bc). The other checks on the units (0x14ad4c stage 7, 0x14ac5c stage 6) also rely on
`dir+0xc0` and only on the visible units [V], but for the kart page they are not executed.

### 2.3 Why 4P stops (site, registers, field)
- **Site:** 0x4bb2bc `bl 0x14b5a4` → `w0 = 0` → 0x4bb2c0 `tbnz w0` does not jump → 0x4bb2c4 `b 0x4bb4e8`. The stage stays 4 forever.
- **Inside 0x14b5a4:**
  - `w20 = dir+0xc0 = 8` (0x14b5f4) [D: "KartDirInit -> n=8", "m3d8 sel: … n=8"];
  - for i = 4: `obj+0xd4 = 1` (0x14b670) [D: "unit4 … vis=1", and so 5..7];
  - `obj+0x191` is neither 0 nor 4/0xb [strong H: units 4..7 never receive the 4/0xb request, because 0x14b46c is called only for
    the slots < +0x8c0, nor the exit request 2, which arrives only at stage 6];
  - hence `w8 = 1` (0x14b6a8), `(w8|4)&7 = 5 ≠ 4` (0x14b6b4) → returns `w8 == 2` = false.
- **Why they are visible:**
  1. at the 4g button our `MenuKartCfgHook` (0x13e59c) extends the configuration to units 4..7 with `kTipo[n−1]`. With n = 4 the type is
     2 → `+0xd4 = 1` (0x1478d4) [D: "menu-kart objects configured n=4 models=8 locals=4"];
  2. on entering the selection 0x4b865c skips the "hide" loop, because +0x8c0 = 4 > 3, and anyway the loop stops at 4 (0x4b8674).
     Units 4..7 are never hidden.
  - They are not seen on screen because their view masks are empty (`+0x362 = 0100`, "kart masks 01 02 04 08 00 00 00 00" [D]).
    For the exit loop, though, they are "visible".

### 2.4 Hypotheses ruled out with the logs [D]
| hypothesis | evidence |
|---|---|
| advance 0x4ba938 not reached | the selection left the per-frame: the only probe "m3d8 sel" is at fr = 90 (line 1083) and the next one (fr = 600) does not appear, although the log goes on for ~890 frames (cache f = 1800, 2400). Without the kart page (no "C: sel" line, against 4 in the OK log) only the exit phase vt87 remains |
| applet / pad / locals | identical: applet (4,4) return 1, race+0x178 = 4, +0x17c = {0..3}, cfg+0x1fa4 = 4 in both logs |
| loading thread dead | sys+0x5050 = 5 at the probe, but after it there are the rebuilds of kart 1 and kart 2 (lines 1142, 1153) and the cache reports no errors (f = 1800/2400: "-0") |
| memory / HeapResident | allocatable 0xad1d30 (block) and 0xad10c0 (OK), practically equal; no crash |
| settings+0x180 = 8 used by the exit | no: stage 4 uses `dir+0xc0` (which derives from +0x180 at init), not +0x180 |
| entries 4..7 type 0 / random characters | they are CPUs (+0x44 = 2 from 0x869180(4)) and the exit loop does not read them. They are a side effect, not the cause |

### 2.5 Prediction (to be verified): 1P, 2P, 3P with the current build
| mode | unit type (0x13e59c) | visibility 4..7 | expected outcome |
|---|---|---|---|
| 1P | 0 | invisible | OK |
| 2P | 1 | invisible | OK |
| 3P | 2 | **visible** | **stuck like 4P** |

[H]

---

## 3. Q3 – Plan faithful to the original flow

### 3.1 Choice: capacity 8, visibility = N (the scheme the original already uses in 1-3P)
In the original the menu units are always 4, that is the capacity, and those beyond N are hidden. With the 8 flow the capacity is
8, so the same flow requires hiding up to 8. The tail loop of the selection entry (vt77) becomes:
```
// original                                   // with N = 8 (2 words)
w22 = +0x8c0                                  w22 = +0x8c0
if (w22 <= 3)                                 if (w22 <= 7)              // 0x4b865c cmp w22,#3 -> #7
  do 0x14a7ac(w22, false) while (++w22 != 4)    do 0x14a7ac(w22, false) while (++w22 != 8)   // 0x4b8674 #4 -> #8
```

| # | site | original [V] | new [V encoding] | effect |
|---|---|---|---|---|
| H1 | 0x4b865c | `71000edf` cmp w22,#3 | `71001edf` cmp w22,#7 | loop also executed with +0x8c0 = 4..7 |
| H2 | 0x4b8674 | `710012df` cmp w22,#4 | `710022df` cmp w22,#8 | hides units +0x8c0..7 |
| (R) | 0x4fa254 | `321e03e1` (#4) | **no patch** (remove from kFlow8) | default locals 4 on entering the menu, like the original |

- **Safety of H1/H2:**
  - with a 4-unit KartDirector, for example in the build without the option, `0x13d47c(dir, i ≥ 4)` returns NULL (0x13d488) and 0x14a7ac
    returns without doing anything (0x14a82c/0x14a848). The words are therefore harmless even outside the 8 flow;
  - in 8P (+0x8c0 = 8) the loop stays skipped;
  - in 5-7P (+0x8c0 = 8 from the mod p4) the empty slots are already hidden by the first loop (state ≠ 3 → 0x4b83f8) [V code, H at runtime].
- **(R) removing 0x4fa254:** the call arrives **after** the KartDirector init and after the rebuilds of units 4..7 [D: in all
  10 menu entries of the flow8/cache/stress logs, "KartDirInit -> n=8" precedes "0x869180 … from main+4fa264"; in stress8 the rebuilds
  of karts 4..7 happen inside the init]. So it is not needed by the 8 flow. Leaving it at 8 gives "8 locals" also in the menus before the choice
  (single, online, wireless), which is not the original.
- **Resulting kFlow8 (6 words):** 0x4f9e60 #8, 0x86edd4/0x86f080/0x86f4ec #8, 0x4b865c #7, 0x4b8674 #8. All or nothing must be applied,
  with the check of the original words as today. No new hooks, no patch that corrects effects.
- **Comment to correct in `MenuPresetHook`** ("1-4P: models 4..7 invisible"): today in 3P/4P they are not. With H1/H2 they become so.

### 3.2 Effects on the KartDirector init and on the session
- **Init.** Unchanged with respect to the current build: the menu KartDirector is created **once per scene**, at the scene change and
  before the mode is chosen, with n = 8 (0x4f9e60 → 0x869a14 → A+0x180 = 8). The Ng button does not recreate it [D: a single KartDirInit per
  menu entry].
- **4P.** Units 4..7 hidden on entering the selection. Nobody marks them as changed (0x13d424 is called only in the loops < +0x8c0) and they
  stay in state 3, so the scheduler does not touch them. Stage 4 ignores them, you move on to the karts. The kart page touches visibility only
  for i < +0x39c (0x4c0fd0..0x4c101c), so 4..7 stay hidden. The race rebuilds the settings from 0x869a14 at the scene change
  (mode 4, limit 12), identical to the original [D: "0x869a14 from main+7e6104 sceneType=1" before every race].
- **8P → 4P → 8P in the same menu scene:**
  - 8g: `0x869180(8)`, rm+0x1cc = {0..7}. `MenuKartCfgHook` with type 2 makes 4..7 visible [D line 731], the first loop of the entry
    (+0x8c0 = 8, state 3) shows them, the tail is skipped;
  - back and 4g: `0x869180(4)`, tail H1/H2 → 4..7 hidden;
  - 8g again: they become visible again for the configuration and the first loop. The KartDirector stays the same (8 units) for the whole scene;
  - after a race (4P or 8P) the return to the menu redoes 0x4f9e60(8) → n = 8 [D: stress8 line 760, "N=8 from main+4f9e70 sceneType=3"].

### 3.3 Alternatives evaluated and discarded
| alternative | why not |
|---|---|
| `0x869180(rm, N of the mode)` at 0x4f9e60 | at the scene change the mode is not yet chosen. With N saved (cfg+0x1fa4), the 8P → 4P → 8P passage in the same scene would give a wrongly sized KartDirector (it is not recreated at the choice). H1/H2 would be needed anyway |
| `0x869180(rm, N)` at 0x4fa254 | arrives after the KartDirector init [D]: does not change n. The button already uses N (0x4d99bc) |
| KartDirector n = 4 in 4P | requires destroying and recreating it at the mode choice, which the original never does: not the "same flow" |
| `MenuKartCfgHook` that hides the i ≥ locals | patches the effect in a hook of ours instead of extending the limit 4 of the original loop of 0x4b8658 |
| forcing 0x14b5a4 / stage 4 | patch on the effect, forbidden |

---

## 4. Q4 – Risks and acceptance measurements

### 4.1 Risks
- **R1 (medium).** 4P is not byte-for-byte identical to the original: 8 KartUnits and 8 slots prepared at init, KartWork and scene heap
  enlarged, B/A+0x180 = 8 in the menu. It is the same scheme as the original in 2P (units and descriptors = capacity). If a literal n = 4
  is wanted in 4P, the only way is to recreate the KartDirector, outside the original flow.
- **R2 (low).** Other loops with a fixed 4 on the visible units not found. The three exit checks rely on `dir+0xc0` and skip the
  hidden units. 0x14a7ac has only 3 callers (0x4b8620, 0x4b866c, 0x4c1010) [V].
- **R3 (low).** Without the word 0x4fa254, between entering the menu and the button you have rm+0x1cc[4..7] = −1 with units 4..7 alive. It is
  the same situation as units 2..3 in 2P in the original. Their rebuilds of the init are already finished [D]. It remains to rule out a
  per-frame `0x89fc4c(4..7)` (read `[NULL+0x230]`).
- **R4 (low).** 5-7P: the units of the empty slots must be hidden by the first loop (state ≠ 3). Otherwise stage 4 gets stuck there too. To be
  tested with 5P.

### 4.2 Measurements (log only, to be added to existing hooks)
1. **Diagnosis (optional, before the change).** In `CharselStageHook` (0x4badb0): at every change of `+0x124` log the stage. Then,
   every 60 frames while the stage is 4, for i < dir+0xc0 log `obj+0xd4 +0x191 +0xd5 +0x1b8 +0x193`.
   - Expected with the current build in 4P: stage stuck at 4, units 4..7 with `d4=1` and `191 ∉ {0,4,0xb}`.
   - In the same build 3P must get stuck and 1P/2P not.
2. **4P acceptance (with H1/H2 and without 0x4fa254):**
   - probe "m3d8 sel": unit4..7 `vis=0`;
   - stage 1 → 7 without stops, then the lines "C: sel0..3" (onEnter kart 0x4c0898);
   - race started: "KartDirInit … settings+8=4 +0x180=12" as in the OK log;
   - "0x869180(N=4…) from main+4fa264" after "KartDirInit -> n=8";
   - no line "rebuild … kart 4..7 … entry -1/-9" in the menu.
3. **1P, 2P, 3P:** same sequence of stages and kart page. Units N..7 `vis=0`.
4. **8P (unchanged):**
   - unit4..7 `vis=1`, stage 4 passed, "C:" or "p5: single-round kart";
   - 8pl preset and previews as in `eden_log_flow8_rebuild.txt`.
5. **Session:**
   - 8g → back → 4g → kart → back → 8g → kart (visibility 4..7: 1 → 0 → 1);
   - then race 8P → menu → race 4P → menu → 8P.

   On every entry: "KartDirInit -> n=8" only once per scene.
6. **5P:** units 5..7 `vis=0` on entering the selection, advance with 5 confirmations.

---

## 5. Static verification
`python3 -I step7b_data (unpublished data)/fourp_verify.py > step7b_data (unpublished data)/fourp_verify.txt` → **197 OK, 0 FAIL**. Content:
- 130 words of the flow: Ng button, 0x869180, 0x869040, entry setters, limits, KartDirector, 0x13e59c/0x147678/0x14a7ac,
  entry, per-frame and exit of the selection, 0x14b5a4/0x14ad4c/0x14ac5c, state requests, scheduler;
- 57 jumps;
- 5 jump tables (stages 0xf2917c, slot states 0xf29164/0xf29150, type → visibility 0xf23c28, confirmation 0xf23c38);
- 5 checks on the new words: `cmp` encoder (2), original words of H1/H2 (2), encoding of `71001edf`/`710022df` (1).

## Outcome in Eden (4 Nov 2026)
Applied: kFlow8 = 6 words (0x4f9e60 #8, limits 0x86edd4/0x86f080/0x86f4ec, H1 0x4b865c `cmp #7`, H2 0x4b8674 `cmp #8`), 0x4fa254 removed.
User's test in the same session: 4P -> kart OK, 8P -> previews and kart OK, 4P -> kart OK, 3P -> kart OK (2P not tested).
Log: a single `KartDirInit -> n=8`, "C: sel0" lines at every entry into the karts, 0 guards, 0 crashes; only the -1 of Arm (acquire failed, §7 of the records plan).

## Correction (30 Dec 2026): (R) was wrong, the word 0x4fa254 is needed (issue #4)
[V, static] With (R) the call at 0x4fa260 is `0x869180(rm, 4)`: entries 4..7 become type 2 and lose their GamePlayer (`0x864fcc`). When the menu
is entered to continue a series, no Ng button follows: 0x499f48 (cfg+0x1fb0 = 2) calls 0x4fc2c0, whose `0x869760(rm, cfg+0x1fa4)` at
0x4fc630 handles only entries that are still human (+0x44 = 0). It can only trim the locals to N, never add any, so P5-P8 stayed CPU from the
second VS race on. In the original 4 is the capacity trimmed to N; with 8 the capacity is 8. The same trim exists at 0x4fb6cc (cfg+0x1fb0 = 1),
0x4fcf44 and 0x4fd35c [H: other modes had the same defect].
Applied: 0x4fa254 `321e03e1` -> `321d03e1` back in kFlow8 (7 words). The 4P block was caused by the visible units 4..7 and is
handled by H1/H2, not by (R). Proposed by the reporters in issue #4 (tested there in Ryubing and Eden as an IPS patch).

### Results in Eden (30 Dec 2026, log build, automated) [V]
| case | result |
|---|---|
| VS 8P | races 1-3: 8 locals in every race; P5-P8 checked one by one in race 2 (rear view on their own key); points add up; quit from the pause OK |
| VS 5P, 4P, 3P, 1P after 8P in the same session | race 1 finished, race 2 started with the right number of locals; P5 responds in race 2 (5P); selection and kart screens OK |
| Battle 6P | round 1 finished, round 2: 6 locals, P5 and P6 respond |
| GP 5P | race 1 finished, P5 responds in race 2; quit, second GP: P5 responds. Full cup not played |
| log | 0 `Unmapped`, no crash |
| Sanitizer (GDB stub), VS 8P | race 1 finished, race 2: P5-P8 respond, quit to the menu: 0 stops. The only `Unmapped` line is gdb's own read when it connects |

Not tested: 2P, 6P/7P in VS, a full cup, hardware.
