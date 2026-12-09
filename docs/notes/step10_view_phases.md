# Step 10 – Cells 5-8 drawn every frame (issue #2, "player 5 runs at a higher framerate")

Date: 9 Dec 2026. Sources: disassembly of main 4.0.1 (regenerated with `tools/re/disasm.sh`), Eden log of 9 Dec (5- and 6-player
races, build with the `fps8` log-only hooks). Background: docs/notes/step6c_flash.md §2.1 (same mechanism, found while chasing the
flashes; the phase fix tested then as "S2" was dropped because the flashes had another cause, step6d §15).
Labels: [V] verified (address or log), [H] hypothesis.

## 1. Findings

### 1.1 How the game refreshes the views with 3-4 players [V static]
- `0x3cd5c8(mgr, w1, w2, x3)` (only caller `0x3cbfc8`, RLM sync): with `!mgr[0xbe8] && mgr+0xbd8 == 2` (4-view layout) it gives the view
  groups of the "Main" renderer R the phases `g[0..3]+0x409 = 0,0,1,1` and sets `R+0x4239 = 2` (number of phases); otherwise
  `g[0..3]+0x409 = 0xff`, `R+0x4239 = 1`. The four groups are unrolled; groups 4..7 keep the init value `0xff`.
  R = `[0x3c46d4()+0x298]`; groups: count `R+0x4228`, array `R+0x4230` (stride 0x410).
- Every frame `0xafecc8(R+0x4220)`: `++R[0x4238]`; for each group, phase `0xff` (or `R+0x4239 < 2`) -> `+0x408 = 0` (drawn every
  frame); `counter % phases == phase` -> `2` (drawn, image cached); otherwise `1` (not drawn, the cached image is shown).
- `0x6aba00..0x6aba34` (R calc): a view is active only if its group (`view+0x8`) is not in state 1.
- So in the original 4P each view is redrawn one frame out of two: views 0,1 (top row) on even frames, 2,3 (bottom row) on odd ones.

### 1.2 What happens with 5-8 players [V log, 9 Dec]
- View i of R uses group i; views 0..3 are 3D Sub0..3 (layer slots 2..5), views 4..7 the mod's extra layers (slots 14..17).
- In race (5 and 6 players, `split=6`, mode 2) `0x3cd5c8` runs after R is created and before the extras are turned on, and again at
  every mode change (intro): phases `00 00 01 01 ff ff ff ff`, `R+0x4239 = 2`.
- Frames skipped out of 600: **groups 0..3: 299-300; groups 4..7: 0**. Cells 5 and 6 (P5, P6 or the spectator cell in 5P) are redrawn
  every frame, cells 1-4 every other frame. This is issue #2: P5 smoother, and more views per frame (4 in 6P, 6 in 8P, against 2
  in the original 4P), so the game runs slower on weaker hardware.
- `0x87e538(engine, view)` (the game's "view drawn this frame" query, only caller `0x522bf8`): **0 calls in race**. The phases do
  not change any game logic; only rendering.
- Menu (scene type 1, mode 0): all phases `0xff`, not affected.

## 2. Fix (original flow with N views) – implemented (`ViewPhase8Hook`, always active)

The game assigns the phase by screen row (2x2 grid: row 0 = phase 0, row 1 = phase 1) and the number of phases = number of rows.
`0x3cd5c8` is unrolled over 4 groups; the same rule extended to the 3x2 / 4x2 grid of the mod:

| layout | cells | phases g0..g7 | `R+0x4239` | views drawn per frame (now -> after) |
|---|---|---|---|---|
| 5P, 6P (`split` 6, 3x2) | 0..5 | `0 0 0 1 1 1 ff ff` | 2 | 4 -> 3 |
| 7P, 8P (`split` 8, 4x2) | 0..7 | `0 0 0 0 1 1 1 1` | 2 | 6 -> 4 |

(cell i = view i: `proto::Cell(i)` for Sub0..3 and `Cell(4+j)` for the extras; row = i / columns.) The empty cell of 5P/7P (spectator
camera) is drawn like the others.

### 2.1 Hook (1 trampoline, no word patch)
| address | original word | type | registers |
|---|---|---|---|
| `0x3cd5c8` | `d10143ff` (`sub sp, sp, #0x50`) | trampoline, code after `Orig` | x0 = RLM mgr, w1, w2, x3 passed through unchanged |

```cpp
HOOK_DEFINE_TRAMPOLINE(ViewPhase8Hook) {                    /* 0x3cd5c8 d10143ff (mgr, w1, w2, x3) */
    static void Callback(uint8_t* mgr, uint32_t a, uint32_t b, int32_t* c) {
        Orig(mgr, a, b, c);
        if (!view8::split) return;
        uint8_t* eng = mk8dx::Fn<uint8_t* (*)()>(0x3c46d4)();
        uint8_t* R = eng ? *(uint8_t**)(eng + 0x298) : nullptr;                     /* as 0x3cd5f0/0x3cd5f4 */
        if (!R || R[0x4239] != 2) return;            /* follow the game: phases enabled for cells 1-4 (4-view layout) */
        int n = *(int32_t*)(R + 0x4228); uint8_t* g = *(uint8_t**)(R + 0x4230);
        int cols = proto::Cols(), cells = 2 * cols;
        if (!g || n < cells) return;
        for (int i = 0; i < n; i++) g[i * 0x410 + 0x409] = i < cells ? (uint8_t)(i / cols) : 0xff;
        R[0x4239] = 2;
    }
};
```
- 1-4 players: `view8::split == 0` -> the hook returns after `Orig`, game unchanged.
- The hook follows the game's decision instead of repeating its test (9 Dec, second version): `0x3cd5c8` writes `R+0x4239 = 2` only in
  the branch that enables the phases for cells 1-4 and 1 otherwise (whenever R exists) [V static + log]. A mod that makes the game skip
  the phases (every view every frame, e.g. a 60 fps patch on the layout test of `0x3cd5c8`) then applies to cells 5-8 too; a mod that
  acts elsewhere (e.g. in `0xafecc8`) would have to be checked.
- Re-application: not needed [V log]: every R created for a race gets a call of `0x3cd5c8` with R valid before the extras are turned
  on, and the game calls it again at every mode change.
- The log-only hooks of the measurement (`PhaseAssignHook`, `ViewDrawnHook`) were replaced by this hook plus a log line; the
  per-group skip counter and the copy-pool counter (`fps8::Frame`) stay in the log build (they are the test criterion).

### 2.2 Risks
- **Texture pool of the cached images** [V static; measured in §4]: in state 2 each group takes a "copy" texture from the global pool
  `[0x1306018]` (`0x64ae4c` -> `0x64a680`: fixed number of entries `pool+0x650`, entries of 0x228 B). If no entry is free,
  `0x64a988` writes at `0+0x1e9`: crash. Today at most 4 groups hold a cache; after the fix 6 (5-6P) or 8 (7-8P), each smaller
  (6 x 426x360 or 8 x 320x360 against 4 x 640x360 in the original 4P: same total area). The number of entries in use must be
  measured: log-only counter of the pool (entries in use / `pool+0x650`) in the test build.
- Pause: the pause background is built from captures of the views (`layer+0x218`, `de4` bit 5). With phases on 6-8 views the
  captured image of a skipped view is the cached one, as for views 2,3 in the original 4P. To be checked on screen.
- Visible effect: P5-P8 at 30 updates per second like P1-P4 (behaviour of the original 3-4P).

## 3. Test (Eden, `MK8DX_LOG=1`, sanitizer)
1. 5P, 6P, 8P race, 30 s after the start: log `skipped frames out of 600` = ~300 for every used group, 0 for unused ones;
   pool counter below its capacity; 0 sanitizer stops.
2. Same races: no stale or flickering cell, spectator cell (5P) moving, pause opened by P1 and by P5 with correct background in all cells.
3. 1P and 4P race: skip counts unchanged (4P: 300 for groups 0..3, 1P: 0).
4. Console (maintainer): 5-6 players docked and handheld; P5/P6 as smooth as P1-P4.

## 4. Results in Eden (9 Dec 2026, Iris Xe, `MK8DX_LOG=1`) [V log]
| run | build | skipped frames / 600, groups 0..5 | game frames/s | copy pool |
|---|---|---|---|---|
| 5P, with sanitizer | fix | 300 ×6 | 16-46 (PC under load: CPU at 100 °C, other builds running, swap full) | max 8 / 256 |
| 5P (A) | without fix (temporary A/B build) | 300 300 300 300 0 0 | 20-25, min 9 (PC under load) | max 6 / 256 |
| 5P (B) | fix | 300 ×6 | 29-36 | max 8 / 256 |
| 6P (B) | fix | 300 ×6 | 30-43 | max 8 / 256 |
| 4P | fix (not active with 4 players) | – | 50-60 | – |

- All the used cells (P5, P6 and the 5P spectator cell included) are now redrawn every other frame like P1-P4; 0 sanitizer stops in the
  5P run; no hang in the runs without the GDB stub. The first run (sanitizer) froze Eden at the start of the 6P race with the PC
  overloaded; not reproduced in the 6P run without the stub [H: host load / GDB stub, not the fix].
- Pause opened by P1 and by P5/P6 in 5P/6P: correct background (maintainer, by eye).
- One "Unmapped Device ReadBlock" (GPU side) in the 6P run: the known Eden behaviour, also without the mod.
- In run A the intermittent red tint of Eden appeared (Open issues in STATE.md); that build did not contain the fix.
- By eye the maintainer sees no difference between P5 and P1-P4, before or after: at 20-40 game frames/s in Eden every cell updates
  10-20 times per second; the skip counter is the objective criterion. To be confirmed on the console (P5/P6 as smooth as P1-P4).
- **5-8P against 4P in Eden (resolved, same session, Iris Xe, CPU at 84-100 °C):** 4P 50-60 frames/s; 5P 29-36, 6P 30-43, 8P 28-38
  with the fix; 8P with the v0.1.0 build (no fix, 6 views per frame) 18-27. Ratio v0.1.0 / now ~ 4/6 views: the frame rate follows the
  views drawn per frame and there is no regression since v0.1.0; the fix gives ~+50% at 8P. The 51-60 frames/s of 5 Nov (8P, STATE.md
  step 2) are not reproduced on today's host [H: measured on another machine or with the PC in a different state].
- Second version (follows `R+0x4239`), same day: 5P 29-49 frames/s, 8P 24-33, 4P 48-59; skip counter 300/600 on every used cell
  (5P: 6 cells, 8P: 8 cells), copy pool max 10 / 256. The windows in which the race is being left show frozen states
  (e.g. `84 ... | 516 ...`): the calc of R no longer runs there, not a defect.
