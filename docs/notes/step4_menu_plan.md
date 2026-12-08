# Step 4 – 5-8 player menu flow: plan (static analysis)

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main; IPS = +0x100. No runtime evidence in this
document: [VERIFIED static] unless marked [HYPOTHESIS] / [TO BE VERIFIED AT RUNTIME].
Raw data in `step4_data (unpublished data)/` (disassemblies, jump tables, page factories, sites for step 5/6).

## 0. Summary

- The handler 0x4d92e8 **already handles 2..8**: the second jump table (0xf29604) sends the ids 0x14..0x1a
  (2g..8g) all to **0x4d9774** with `w21 = id - 0x12` = 2..8. The only obstacle is the filter at 0x4d9460, which
  intercepts 0x17..0x1a *before* that table and shows the dialog.
- 0x4d9774 for N > 4 has a branch that is **new in 4.0.1** (in 3.0.5 it is not there: `csel` 2/4 and mode 2/3 without comparison):
  `cmp w21,#4; b.gt 0x4d9928` → mode (cfg+0x1fa8) **not written** (the old value stays) and
  `0x13d56c(audio, 0)`, which reads the table {0,1,2,2} at index **-1** (inside a static mutex).
  The count (cfg+0x1fa4 = N), `0x869180(raceMgr, N, 1, 0)` and the transition to page 0x24 are instead
  common to all N.
- The "next screen" is **page 0x24** (Multi mode choice: `L_GrandPrix_Ml_00`, `L_Battle_Ml_00`,
  `L_OriginalRule_Ml_00`), the same for 2..8. The applet is not called there but in the character selection
  (0x4ba77c → 0x4baa6c) and in the cup selection (page 0x3c, 0x491f50 → 0x492390).
- Applet loop with N=5..8: loop `for i<N: 0x8be248(0x8bf158(i))`. 0x8bf158 clamps to 5 (i ≥ 5 → UI pad 0),
  so **only i = 4 fails**: UI pad 4 is the "special" pad (any-controller), with idx 4 → 0x8be248 false
  (`cmp w0,#3; b.hi`) every frame, whatever the applet does.
- **Minimum for step 4 = 2 patches + 1 hook** (below, §4). Everything else (real UI pads 5..8,
  raceMgr+0x17c at 8, input players 4..7, 8-seat selection) is for step 5/6 (§5).

## 1. Path in the handler 0x4d92e8 [VERIFIED]

*(excerpt of the game's disassembly removed)*
What the path writes, for N = 3/4 and for N = 5..8 after the patches:

| field | 3-4P | 5-8P vanilla (b.gt branch) | 5-8P with P5b |
|---|---|---|---|
| cfg+0x1fa4 (count) | N | N | N |
| cfg+0x1fa8 (mode: 1 Single, 2 Multi-2P, 3 Multi-3/4P, 4/5 online 1/2, 6/7 local 1/2, 8 = id 0x66) | 3 | unchanged (previous value) | 3 |
| 0x13d56c arg (object+0xec; table 0x131f32c[arg-1] = {0,1,2,2}, used by 0x13e59c on ≤4 audio objects) | 4 → 2 | 0 → index -1 = word of a mutex [HYPOTHESIS: 0] | 4 → 2 |
| raceMgr (0x8ace28) +0x50/+0x58 entries | N local entries | N | N |
| raceMgr +0x178 / +0x17c[4] (fill 0x869648, inside 0x869180) | N / entries 0..N-1 | N / **+0x17c[4..7] overflows into +0x18c[0..3]** | same |
| settings (system+0x240) +0x180/+0x184/+0x188 | not written here (race preparation, step 6) | – | – |

Notes: raceMgr+0x178 is the **number of locals** (zeroed and incremented by the fill), not "==1 handheld"
as in STRUCTS; +0x17c..+0x188 = int[4] local→entry (0x868f30-0x868f80 read them as +0x180/+0x184/+0x188);
+0x18c int[16] = slot (entry+0x230) → entry (setter 0x86af68). The memset 0x50 at 0x868db8 covers +0x17c..+0x1cb.
0x869180 has no 4-limits in the creation (16 entries); 0x868f00 (compaction, called because arg2=1)
is unrolled over +0x17c[0..3] but returns the number only if `count < 0` (here count = N ≥ 0: irrelevant).

## 2. Character selection 0x4ba77c (vtable slot 86 of the CharaSelect pages) [VERIFIED]
Pages: 0x2c/0x2d/0x2e = factories 0x4091b8/0x4091e4/0x409210 (Single/WiFi/Multi, size 0xa28).
```
N = cfg+0x1fa4 ; slot = +0x8c0 (Multi 4)
for i < slot: count w28 = slots in state 7 (+0x904[i]); w26 = slots ≥5 with +0x120 outside 3..7
w28 == N          -> 0x8ba5fc(this, this+0x1d0): forward (with N>4 never: step 5)
!+0x8c4 && w26<N && !+0x8c5:
   for i < N: 0x8be248(0x8bf158(i), N==1); the first false -> w20=1
   pad0+0x10 & 0x18  or  w20  or  +0x9d0  -> 0x49ea60(N, N, 1, 0) (0x4baa6c), page +0x4e8
0x8be478 on UI pads 0..3 (highlights +0x900)
```
With N=5: i=4 → UI pad 4 (idx 4) → false. With N=6..8: i=4 false, i=5..7 → UI pad 0 (clamp 5 of 0x8bf158).
Same scheme at 0x4922fc (page 0x3c, cup selection). The site 0x49c938 (race page, state +0x1630)
is unrolled over 0..3 (step 6). 0x49ea60 copies min/max into bytes without limiting them; it reads cfg+0x1fa8 (`cmp #7`).

Past experiments in the light of this: `ips_A`/`ips_C` "applet skip" = 0x4baa04 `tbz` → nop (never records
the false: applet never called); `ips_C` 0x4ba938 `cmp w28,w22` → `cmp w28,w28` (always advances). No
IPS contained the patch at 0x4d9898: with 5-8 the mode stayed old and 0x13d56c received 0.

## 3. UI pads and the "ready" check 0x8be248 [VERIFIED]
- Container `[[0x1306e70]]+0x58` (alloc 0x38 at 0x8b1210): ptr[5] at +0x00..+0x20, +0x28 ptr, +0x30 mask.
  Not extensible in place (+0x28/+0x30 read at fixed offsets: 0x8bab30, 0x8bc398, 0x4c3fac, 0x8af764…).
- Filled at 0x3ffaec-0x3ffb90: 5 pads of 0x2c8 B (ctor 0x8bde24), setter 0x8bf040 (`pad+8 = i`, clamp 5).
  Pad 4 is "any-controller": turned off at 0x3ffba0/0x3ffbac, on/off with `0x8bf158(4)` at 0x4b82a4,
  0x4bbcdc, 0x4c17c8, 0x4c3c98; in 0x8be674 (per-pad calc) it merges the inputs of pads 0..3 (0x8beb70-0x8bec08,
  `cmp x22,#0x20`). It never goes through 0x8be248 in the original game (the loops reach N-1 ≤ 3).
- 0x8be248(pad, flag): `idx=[pad+8]`; idx>3 → false; `p = 0x86ebf8(idx)` (raceMgr+0x17c[idx], idx>3 → -1);
  `e = raceMgr+0x58[p]`; `gp = e+0x200`; flag=0 → false if gp vt+0xa0 (handheld); then gp vt+0x80 (state).
- e+0x200 is assigned by 0x864fcc → **0x86a594**, unrolled over the player indices 0..3 of PIM+0x58:
  the local entries 4..7 have gp = NULL even with PIM at 8 players until 0x86a594 is extended.

## 4. Minimal changes for the acceptance of step 4

### P5a – skip of the dialog (= ips_v2)
| offset | original | new |
|---|---|---|
| 0x4d9468 | `54001708` b.hi 0x4d9748 | `140000b8` b 0x4d9748 |
For the ids ≠ 0x17..0x1a the branch was already 0x4d9748: no effect on 1-4P.

### P5b – 5-8 follow the 3-4P branch (mode 3, audio arg 4)
| offset | original | new |
|---|---|---|
| 0x4d9898 | `5400048c` b.gt 0x4d9928 | `d503201f` nop |
Avoids the "old" mode and the out-of-table read in 0x13e59c. With N ≤ 4 the jump was never taken:
no effect on 1-4P. Intended side effect: for 5-8 the behaviours of Multi 3/4P apply
(readers of `cfg+0x1fa8 == 3`: `step4_data/cfg1fa8_readers.txt`).

### H4 – "ready" of UI pad 4 for N > 4 (trampoline on 0x8be248, replaces PadReadyHook)
UI pad 4 is the only one queried for i ≥ 4 in the loops 0x4ba994/0x4922fc: for N > 4 it is made to answer for
all the npads 4..N-1. With N ≤ 4 `Orig` is always called (identical behaviour).
```cpp
namespace menu8 {
    /* menu config: 0x8bf0b0(&3) -> object, +0x30 = config (like 0x4d9984-0x4d99a4, without the RTTI check) */
    static uint8_t* Cfg() {
        int id = 3;
        uint8_t* o = mk8dx::Fn<uint8_t* (*)(int*)>(0x8bf0b0)(&id);
        return o ? *(uint8_t**)(o + 0x30) : nullptr;
    }
    static int LocalCount() { uint8_t* c = Cfg(); return c ? *(int32_t*)(c + 0x1fa4) : 0; }
    static int Mode()       { uint8_t* c = Cfg(); return c ? *(int32_t*)(c + 0x1fa8) : -1; }
    /* sead::ControllerMgr: GOT main+0x12fbcb0 -> variable -> mgr (like 0xca054-0xca05c) */
    static uint8_t* CtrlMgr() {
        uintptr_t* var = *(uintptr_t**)(mk8dx::Base() + 0x12fbcb0);
        return var ? (uint8_t*)*var : nullptr;
    }
    static bool NpadConnected(int npad) {       /* game NpadController (step 3: npad 4..7 in pos 6..9) */
        uint8_t* mgr = CtrlMgr(); if (!mgr) return false;
        int n = *(int32_t*)(mgr + 0x188); uint8_t** list = *(uint8_t***)(mgr + 0x190);
        for (int p = 0; p < n; p++) {
            uint8_t* c = list[p];
            if (*(int32_t*)(c + 0x138) == 0x11 && *(int32_t*)(c + 0x178) == npad) return c[0x17c] & 1;
        }
        return false;
    }
}
HOOK_DEFINE_TRAMPOLINE(PadReadyHook) {                       /* 0x8be248(padUI, flag) */
    static bool Callback(uint8_t* pad, uint32_t flag) {
        int idx = pad ? *(int32_t*)(pad + 0x8) : -1;
        int n = menu8::LocalCount();
        bool r;
        if (idx == 4 && n > 4 && n <= 8) {                   /* 5-8 flow only */
            r = true;
            for (int k = 4; k < n; k++) r = r && menu8::NpadConnected(k);
        } else r = Orig(pad, flag);
        static int last[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
        if (idx >= 0 && idx < 8 && last[idx] != (int)r) {
            last[idx] = r;
            Logging.Log("[mk8dx-8p] applet: UI pad %d (flag %u, N=%d) ready=%d", idx, flag, n, (int)r);
        }
        return r;
    }
};
```
Installation in `exl_main` (after the step 3 patches):
```cpp
input::Patch(0x4d9468, 0x54001708, 0x140000b8, "P5a 5g-8g: dialog skip");
input::Patch(0x4d9898, 0x5400048c, 0xd503201f, "P5b 5-8 in the Multi 3/4P branch (mode 3)");
/* PadReadyHook::InstallAtOffset(0x8be248) stays where it is: only the Callback changes */
```
Risk: H4 does not check the GamePlayer state for 4..N-1 (which does not exist yet: §3), only the connection
of the controller. It is enough to leave the loop: after `0x49ea60(N,N,1,0)` Eden connects the npads 0..N-1
(take_over/left_justify, step 3 §3) and at the next frame all the controls are real.
Expected result in Eden: 5g..8g → page 0x24 → (Grand Prix/VS) → Multi character selection with **4 seats**,
applet called **once** with min=max=N, no dialog; the 4 seats confirm but the page does not
advance (w28 ≤ 4 ≠ N: step 5).

### Acceptance log
1. Stored number – in the existing `MenuEventHook`, after `Orig`, also for the confirmation:
```cpp
if (kind == 2 && id >= 0x14 && id <= 0x1a) {
    uint8_t* rm = mk8dx::Fn<uint8_t* (*)()>(0x8ace28)();
    int32_t* l = (int32_t*)(rm + 0x17c);
    Logging.Log("[mk8dx-8p] step4: button %ug -> cfg+0x1fa4=%d +0x1fa8=%d race+0x178=%d +0x17c={%d,%d,%d,%d}",
                id - 0x12, menu8::LocalCount(), menu8::Mode(), *(int32_t*)(rm + 0x178), l[0], l[1], l[2], l[3]);
}
```
   Expected for 5..8: `1fa4 = N`, `1fa8 = 3`, `+0x178 = N`; no "menu event" line of the dialog.
2. Applet calls – in the `ControllerAppletHook`: caller and loop detector (frame from `input::calls`,
   incremented by ControllerMgrCalcHook every frame):
```cpp
uintptr_t lr = (uintptr_t)__builtin_return_address(0) - mk8dx::Base();   /* exlaunch: x30 of the caller [TO BE VERIFIED AT RUNTIME] */
static unsigned long lastFrame; static int burst;
burst = (input::calls - lastFrame < 120) ? burst + 1 : 0; lastFrame = input::calls;
Logging.Log("[mk8dx-8p] applet: from main+%lx min=%u max=%u N=%d mode=%d%s", lr, mn, mx,
            menu8::LocalCount(), menu8::Mode(), burst >= 2 ? " LOOP!" : "");
```
   Expected: `from main+4baa70` (character selection) or `+492394` (cup selection), only once per entry.
3. Ready pads – PadReadyHook: `UI pad 1..3 ready=1` and `UI pad 4 (N=n) ready=1` after the applet.
4. Optional: a line every 600 frames from ControllerMgrCalcHook with `conn` of pos 6..9 (already present).

Acceptance: for N = 5, 6, 7, 8 (Eden: profiles 1..8 connected) → step4 line with N, one applet call
min=max=N, no LOOP line, `UI pad 4 ready=1`, character screen visible; no crash for 2 minutes
in the menu. Regression: 1P, 2P, 3P, 4P with only N profiles connected (the step4 lines must give 1fa8 = 2/3/3 as
before, applet and UI pads 0..3 as in the 3d log of step 3).

## 5. What can wait (step 5/6), with indicative patches and code

Sites with original word in `step4_data/sites_step5.txt`.

### 5.1 raceMgr+0x17c at 8 locals and repair of +0x18c (recommended at the beginning of step 5)
The fill (5 copies: functions 0x868cfc, 0x868e5c, 0x869180, 0x869760, 0x86b19c) writes +0x17c[k++] without
limit: with N>4 it overwrites +0x18c[0..N-5] (slot→entry). In the menus it causes no visible problems, in the race it does.
Trampoline **after** `Orig` on each of the 5 functions (same signature x0 = raceMgr):
```cpp
namespace race8 {
    static int32_t local[8]; static int localN;
    static void AfterFill(uint8_t* rm) {
        int cnt = *(int32_t*)(rm + 0x50); uint8_t** e = *(uint8_t***)(rm + 0x58);
        localN = 0;
        for (int j = 0; j < cnt; j++) if (*(int32_t*)(e[j] + 0x44) == 0 && localN < 8) local[localN++] = *(int32_t*)(e[j] + 0x48);
        if (localN <= 4) return;                                    /* 1-4P: nothing to repair */
        for (int s = 0; s < 16; s++) *(int32_t*)(rm + 0x18c + 4 * s) = -1;
        for (int j = 0; j < cnt; j++) { int32_t s = *(int32_t*)(e[j] + 0x230);
            if (s >= 0 && s < 16) *(int32_t*)(rm + 0x18c + 4 * s) = *(int32_t*)(e[j] + 0x48); }
    }
}
HOOK_DEFINE_TRAMPOLINE(LocalMapHook) {                             /* 0x86ebf8(i) -> entry of local i */
    static int32_t Callback(int32_t i) { return (i >= 4 && i < 8) ? (i < race8::localN ? race8::local[i] : -1) : Orig(i); }
};
```
Then `cmp #3 → #7` at the 12 UI pad sites (`71000c1f → 71001c1f`) and at 0x86ec08 (`71000e7f → 71001e7f`), only
together with the UI pads 5..8 (5.2). Still unrolled at 4: 0x868f00 (compaction), 0x8653cc (+0x214[4]).

### 5.2 Real UI pads 4..7, "special" moved to 8
- REPLACE hook on 0x8bf158(i): `i<4 → orig`; `4≤i<8 → extra[i-4]`; `i==8 → ptr[4]` (the special one);
  extras created the first time with `0x5fa960(0x2c8)` + ctor 0x8bde24 + `pad+8 = i` (like 0x8bf040) and flags
  `0x8be458/0x8be478(p, 0)` like pad 4 at 0x3ffb94.
- Patch `orr w0,wzr,#4` → `#8` (`321e03e0 → 321d03e0`) at 0x4b82a4, 0x4bbcdc, 0x4c17c8, 0x4c3c98.
- Trampoline after `Orig` on 0x8bf058 (calc of the 5 pads): `0x8be674(extra[k])` for k=0..3.
- Input merge of the special pad (0x8beb70-0x8bec08) over pads 0..3: hook or recomputation for the extras.
- With 5.1+5.2 the special case of H4 is removed (0x8be248 goes back to `Orig` with `cmp #7`).

### 5.3 Input players 4..7 (step 3 plan §2c G1-G8) + 0x86a594
0x86a594(raceMgr, entryId) assigns the free GamePlayer by searching the indices 0,1,2,3 (unrolled): REPLACE
```cpp
HOOK_DEFINE_TRAMPOLINE(AssignGamePlayerHook) {                    /* 0x86a594 */
    static void* Callback(uint8_t* rm, uint32_t entryId) {
        uint8_t* pim = mk8dx::Fn<uint8_t* (*)()>(0x8ace0c)();
        int pc = *(int32_t*)(pim + 0x50); void** pl = *(void***)(pim + 0x58);
        uint8_t** e = *(uint8_t***)(rm + 0x58);
        for (int k = 0; k < pc && k < 8; k++) {
            bool used = false;
            for (uint32_t j = 0; j < entryId && j < 16 && !used; j++) {
                uint8_t* gp = *(uint8_t**)(e[j] + 0x200);
                used = gp && *(int32_t*)(gp + 0x768) == k;
            }
            if (!used) return pl[k];
        }
        return nullptr;
    }
};
```
(requires G1/G3: PIM+0x50 at 8 players; with PIM at 4 the behaviour is identical to the original).

### 5.4 Character selection with 6/8 seats (step 5)
+0x8c0 (0x4bcc70), array +0x904 (17 clamps, size 0xa28), 8pl layout, advancing `w28 == N` at 0x4ba938,
0x422efc (4 iterations), CharaParts pages: catalog step 1 §3.

### 5.5 Race / real console (step 6+)
0x49c938 (ready/applet unrolled over 0..3 in the race), 0x13e59c (audio ≤4 objects), applet arg 0x21c
(4 players) on a real console.

## 6. 1-4P regression risks

| change | effect on 1-4P | verification |
|---|---|---|
| P5a 0x4d9468 | none: for ids ≠ 0x17..0x1a the jump was already taken | 2g/3g/4g: step4 line with 1fa8 = 2/3/3 |
| P5b 0x4d9898 | none: with N ≤ 4 `b.gt` never taken | same |
| H4 0x8be248 | none: new branch only with idx==4 and N>4; pad 4 never reaches 0x8be248 with N≤4 | log `UI pad 0..3` as in the 3d log |
| MenuEvent/applet log | reads only (0x8bf0b0 is the same getter as the game) | – |
| 5.1 (step 5) | AfterFill returns immediately with ≤4 locals; LocalMapHook passes to Orig for i<4 | 1P/4P race |
| 5.2/5.3 (step 5) | change shared objects (special pad, GamePlayer assignment) | full 1-4P regression |

Residual risks for 5-8 in step 4 (accepted): 4-seat selection without advancing; entries 4..7 without
GamePlayer (gp NULL, already handled with `cbz` in the readers seen: 0x8be28c, 0x8be6ec, 0x8653e0); +0x18c
dirtied by the fill (5.1); Eden: keep exactly N profiles connected before the choice.

## 7. Ordered list of the changes
1. P5a 0x4d9468 `54001708 → 140000b8` (dialog skipped).
2. P5b 0x4d9898 `5400048c → d503201f` (5-8 in the 3/4P branch: 1fa8 = 3, 0x13d56c arg 4).
3. H4: Callback of PadReadyHook (0x8be248) with the case `idx==4 && N>4` → npads 4..N-1 connected.
4. Log: MenuEventHook (type 2, id 0x14..0x1a), ControllerAppletHook (caller + LOOP), PadReadyHook (N).
5. Eden test N=5..8 and 1-4P regression.
Step 5: 5.1 (raceMgr+0x17c/+0x18c, 0x86ebf8) → 5.2 (UI pads 4..7, special at 8, `cmp #3→#7`) → 5.3 (G1-G8,
0x86a594) → 5.4 (selection with 6/8 seats). Step 6: 5.5.
