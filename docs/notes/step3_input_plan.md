# Step 3 – input with 8 controllers: implementation plan (static analysis)

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main (`../img/main.bin`). No runtime test in
this document: everything is [VERIFIED static] except where written [HYPOTHESIS] or [TO BE VERIFIED AT RUNTIME].
Raw data: `step3_data (unpublished data)/input3_*.txt` (commented disassemblies per region).

## 0. Corrections to step 1 (important for the plan)

| step 1 said | in reality | proof |
|---|---|---|
| "InputSystem" with device list/controller array | it is **`sead::ControllerMgr`** (ctor 0x61900c, vtable 0x12afc68): device list `OffsetList` at +0x170 (count +0x180, node offset +0x184), **`PtrArray<Controller>` at +0x188** (count +0x188, **capacity +0x18c**, buffer +0x190). Singleton: `**(main+0x12fbcb0)` | input3_ctrlmgr.txt |
| capacity `[sys+0x18c]` "to be read at runtime" | **7**, constant: `ControllerMgr::Parameter.controllerMax` written at **0x7e4468** `orr w8,wzr,#0x7` → `str w8,[x20,#0x220]`; `ControllerMgr::initialize` 0x619060 does `allocBuffer([param+8])` (0x6190e8 → 0x5fb2a4). Today the list holds 6 entries (pad 0..3, handheld, misc) | 0x7e4448, 0x619060 |
| "controller array `[[0x1306e70]]+0x58` ptr[5]" | they are not nn::hid controllers but menu **UI pads**: object 0x38 B (ctor 0x8beff4) with `ptr[5]` at +0..+0x20, +0x28 ptr, +0x30 int; filled at **0x3ffaec-0x3ffb90** with 5 objects 0x2c8 B (ctor 0x8bde24) indices 0..4; index 4 is a "special" pad (flags +0x1c/+0x1d off, turned on again by the character selection at 0x4b82a4/0x4c17c8). The input of UI pads 0..3 goes through raceMgr+0x17c → player → +0x200 (input player, below) | input3_uipads.txt |
| "global table 0x12fb230 clamp 5 (0x7caf0/0x7ce88)" | **not input**: 0x7caf4/0x7ce88 are enum→string tables of the BGMs (`BGM_MENU_SINGLE_MULTI, …` at 0xed88a4) | dump 0x7cb10 |
| tables `race.[+0x98/+0xa0/+0xa8]` | belong to the **input players manager "PIM"** (`system+0x7f0`, getter 0x8ace0c), not to raceMgr | 0x7c5d88 |

## 1. Real input architecture (three levels + game)

```
sead::ControllerMgr  (task; Parameter at owner+0x218: controllerMax=7, delegate 0x7e4554)
 ├─ devices (+0x170): Touch 0x2940 B, NpadDevice 0x7128 B (9 slots × 0xc40, already 8+1)
 └─ controllers (+0x188 PtrArray, cap 7):   pos  0..3  NpadController idx 0..3   (id 0x11)
                                            pos  4     NpadController idx 8 = handheld (id 0x11)
                                            pos  5     Misc 0x178 B (id 0x12)
PIM = input players manager (system+0x7f0; base 0x180 B ctor 0x7c4dc4, game vtable 0x11b8ab8)
 ├─ +0x50 FixedPtrArray<Player,4> (count +0x50, cap +0x54 = 4, inline buffer +0x60..+0x7f)
 │      GamePlayer 0x7b8 B (ctor 0xcb5b4 ⊃ Player 0x780 ctor 0x7cdf24): +0x760 sead::Controller*,
 │      +0x73c type/state, +0x768 player index, +0x770 device index, +0x78c reconnection state
 ├─ +0x38/+0x40 task list (cap 5: 4 players + 1), +0x88 object 0x59c0 B
 ├─ +0x90 index (position) of the handheld controller (= owner+0x270), +0xb0 misc index (= owner+0x268)
 ├─ +0x98 int[7] / +0xa0 u8[7] / +0xa8 int[7]: tables per **device index** (= position in the list)
 └─ +0x130/+0x138: 0x18 B entries per controller (sized on count at init time: dynamic)
raceMgr (system+0x800): +0x178 n locals, +0x17c int[4] local→player, +0x18c int[16], +0x58 players[]
      player+0x200 = GamePlayer (PIM)  → +0x760 = sead::Controller → NpadDevice slot [+0x178]
UI pad (menu): [[0x1306e70]]+0x58 → ptr[5]; idx ≤3 → raceMgr+0x17c → player+0x200
```

Key facts for the extension:
- **`getControllerByOrder(id, n)` 0x619268** returns the n-th controller with that id in the order of the
  list. With id 0x11 order **4 = handheld** and it is used as a constant in 5 sites (0xca064, 0x7ce3f0,
  0x7ce514, 0x7ce6d8, 0x7ce7ec); with a variable index = player index in 0x7ce47c, 0x7ce5a0, 0x7ce630,
  0x7ce740, 0x7ce8f0 (input3_order_callers.txt). ⇒ the new controllers must be **appended after the misc**
  (positions 6..9, order 0x11 = 5..8): the handheld stays order 4 and positions 4/5 (copied into
  owner+0x270/+0x268 and PIM+0x90/+0xb0) do not change.
- **`findControllerPort` 0x619348** = position in the list → index of the 7-entry PIM tables.
  With 4 controllers appended the positions reach 9 ⇒ **the tables must be raised to ≥10 right away**, even
  for 1-4 players: `findFreeController` 0x7c63a0 → 0x7c5f7c reads `[+0xa8][pos]`/`[+0x98][pos]` for
  **all** the entries of the list (0x7c604c-0x7c6060).
- Game controller: `sead::Controller::calc` **0x625540** (shared) saves `prevHold=[+0x114]`, calls
  `calcImpl_` (vt+0x30 = 0x7c6b64 for NpadController) and `updateDerivativeParams` 0x6259b0. Fields
  (sead::ControllerBase layout, confirmed by the accesses): **+0x8 trig, +0xc release, +0x10 repeat,
  +0x14 pointer flag, +0x114 hold, +0x120 stick L (float2), +0x128 stick R**, +0x138 id (0x11),
  +0x140 mgr, +0x148 addon OffsetList; game: **+0x178 npad idx**, +0x17c bit0 connected, +0x17d style.
- NpadDevice (`findDevice(mgr, 0xe)` = 0x619220): slot `s` (= npad id, 8 = handheld) at `dev + s*0xc40`;
  `GetNpadState` state at +0x58: **+0x60 buttons u64**, +0x68/+0x70 stick, **+0x78 attributes (bit0 connected)**;
  style per slot at `dev + 0x30 + 4*s` (5 = none); number of polled pads `dev+0x28`.

## 2. Changes – input part (implementation order)

### 2a. Instruction patches (in `exl_main`, before the game starts; verify the original word)

| # | offset | original | new | effect |
|---|---|---|---|---|
| P1 | 0x7c54ac | `940e3a45` bl SetSupportedNpadIdType(tab 5 ids, 5) | `d503201f` nop | the NpadDevice ctor call at 0x5fbdc8 stays in force: {0..7, 0x20} (9 ids). Equivalent to the "9 npad ids" part of ips_v2 with 1 instruction |
| P2 | 0x7c54b0 | `321e03e1` orr w1,wzr,#4 | `321d03e1` orr w1,wzr,#8 | NpadDevice polls pads 0..7 + handheld (setter 0x5fc290 accepts ≤8; polling 0x5fc03c already generic) |
| P3 | 0x7e4468 | `32000be8` orr w8,wzr,#7 | `52800188` mov w8,#12 | controller PtrArray capacity 7 → 12 (6 + 4 + margin) |
| P4a | 0x7c5dc0 | `321e0be0` orr w0,wzr,#0x1c | `321a03e0` orr w0,wzr,#0x40 | PIM+0x98 int[16] |
| P4b | 0x7c5dcc | `32000be0` orr w0,wzr,#0x7 | `321c03e0` orr w0,wzr,#0x10 | PIM+0xa0 u8[16] |
| P4c | 0x7c5ddc | `321e0be0` orr w0,wzr,#0x1c | `321a03e0` orr w0,wzr,#0x40 | PIM+0xa8 int[16] |

(P4 changes only the size of the `new[]` 0x5fa9c0; entries 7..15 are initialised with H3.)

### 2b. Hooks

**H1 – creation of controllers 4..7: trampoline on 0x7c53ec** `void(ControllerMgr* mgr, Out* out)`.
After `Orig`, for `idx = 4..7` replicate the body of the loop 0x7c54e4-0x7c5590 (without `0x5fc2a0`, idempotent):
```cpp
auto New   = Fn<void*(*)(size_t, void*, int)>(0x5faba8);      // (size, heap=nullptr→current, align 8)
uintptr_t vt = *(uintptr_t*)(Base() + 0x130edc0);             // = main+0x12c6f80 relocated
uint8_t* c = (uint8_t*)New(0x298, nullptr, 8);
Fn<void(*)(void*, void*, int)>(0xa7f1a0)(c, mgr, idx);         // Controller ctor: +0x178=idx, id 0x11
*(uintptr_t*)c = vt + 0x10;  *(uintptr_t*)(c + 0x180) = vt + 0x68;   // NpadController vtable (+secondary)
Fn<void(*)(void*)>(0x8cd878)(c + 0x188);
*(uint32_t*)(c+0x1b8) = 0; *(uint32_t*)(c+0x1fc) = 0; *(uint32_t*)(c+0x204) = 0;
memset(c + 0x230, 0, 0x5c);
Fn<void(*)(void*)>(0x7c6a34)(c);                               // stick thresholds
void* a = New(0x40, nullptr, 8);
Fn<void(*)(void*, void*, int)>(0xa7fad0)(a, c, 0);             // addon
Fn<void(*)(void*, void*)>(0x5faf8c)(c + 0x148, (uint8_t*)a + *(int32_t*)(c + 0x15c));
(*(int32_t*)(c + 0x158))++;
int32_t& n = *(int32_t*)(mgr+0x188); if (n < *(int32_t*)(mgr+0x18c)) ((void**)*(uintptr_t*)(mgr+0x190))[n++] = c;
else Logging.Log("[mk8dx-8p] controller list full");          // with P3 it must not happen
```
`out` must not be touched (handheld/misc stay at position 4/5). Log: positions and final `mgr+0x188` (expected 10).

**H2 – acceptance log: trampoline on 0x6192a4** (`ControllerMgr::calc`, mgr vtable slot 0xb0:
calls vt+0x20 = calc on every device and then on every controller). After `Orig(mgr)`:
```cpp
uint8_t* dev = Fn<uint8_t*(*)(void*, int)>(0x619220)(mgr, 0xe);       // NpadDevice
for (int p = 0; p < *(int32_t*)(mgr+0x188); p++) {
  uint8_t* c = ((uint8_t**)*(uintptr_t*)(mgr+0x190))[p];
  if (*(int32_t*)(c+0x138) != 0x11) continue;                        // NpadController only
  int id = *(int32_t*)(c+0x178); int s = id < 9 ? id : 0;
  uint32_t hold = *(uint32_t*)(c+0x114); uint8_t conn = *(uint8_t*)(c+0x17c) & 1, sty = *(uint8_t*)(c+0x17d);
  uint64_t raw = dev ? *(uint64_t*)(dev + s*0xc40 + 0x60) : 0; uint32_t attr = dev ? *(uint32_t*)(dev + s*0xc40 + 0x78) : 0;
  if (hold != last[s].hold || conn != last[s].conn || raw != last[s].raw)   // changes only
    Logging.Log("[mk8dx-8p] in pos=%d npad=%d conn=%d style=%d attr=%x hold=%08x raw=%016lx", p, id, conn, sty, attr, hold, raw);
}
```
plus one line every 600 calls (frames) with `dev+0x28` (polled pads, expected 8) and list count (expected 10).
The first log also confirms that 0x6192a4 is called per frame [TO BE VERIFIED AT RUNTIME]. Equivalent
alternative: trampoline on 0x625540 filtering `+0x138 == 0x11`.

**H3 – PIM tables per device index at 16** (`x0` = PIM in all; entries 0..6 handled by the original code):
- 0x7c5d88 (init, vt+0x70) **after** `Orig`: for i = 7..15 `a98[i]=-1, a0[i]=0, a8[i]=0` (the tail `br vt+0xd0`
  = 0xca878 writes only PIM+0x180, does not touch the tables).
- 0x7c58d0 and 0x7c5794 (reset/reassignment) **before** `Orig`: same zeroing 7..15 (then `Orig`
  reassigns and may mark the entries ≥7 through 0x7c5740/0x7c5710: doing it afterwards would erase the markers).
- 0x7c4e50 (per frame, called by 0xca050) **after** `Orig`: for i = 7..15 the same logic as entries 0..6:
  `if (a0[i]) { a98[i]=-1; a0[i]=0; a8[i]=0; }  if (a8[i]-1 >= 0) a8[i]--;`

With P1-P4 + H1-H3 step 3 "input recognised" is complete for the controller level: 8 Eden pads →
NpadDevice slot 0..7 → NpadController idx 0..7 with distinct holds, handheld unchanged.

### 2c. Input players 4..7 (step 3b: needed for menu/race, not for the acceptance log)

| # | site | limit | method |
|---|---|---|---|
| G1 | PIM+0x50 `FixedPtrArray<4>` (cap +0x54=4, inline buffer +0x60) | 4 players | after the game's initPlayers **0xca3e0** (vt+0xc8): copy the 4 ptrs into a static array of the module [9], `PIM+0x58 = array`, `PIM+0x54 = 8` (never freed: it is inline originally, no `delete`) |
| G2 | 0xca3fc `52800500` mov w0,#0x28 / 0xca410 `528000a8` mov w8,#5 | task list +0x38 cap 5 | `52800900` mov w0,#0x48 / `52800128` mov w8,#9 |
| G3 | creation of GamePlayer 4..7 (in G1) | – | like 0xca4b0-0xca52c: `0x5faae0(0x7b8, 8)`, `0xcb5b4(p)`, `p+0x28=PIM`, `p+0x30=[PIM+0x30]`, insertion into the task list (+0x38/+0x40/+0x4c), `0x7cdfac(p, idx)`, push into +0x50 |
| G4 | 0x7c5340, 0x7c6218, 0x7c62bc | bit +0x270/+0x610 on players 0..3 **without count check** | trampoline: after `Orig` same operation on 4..count-1 |
| G5 | 0x7c5044 (from 0x8aba58) | flag +0x270 bit0/1/2, `0x7ce140`, +0x39b/+0x275 per player 0..3 | trampoline: replicate for 4..count-1 |
| G6 | 0x7c60c0 (returns bool, from 0xcb698/0xcb808) | checks 4 players | trampoline: `r = Orig(); for i≥4 same condition (vt+0x90 && +0x778 != -1 && +0x778 < w1 → false)` |
| G7 | 0x7c5794 / 0x7c58d0 (players part, `cmp #2/#3/#4`) | 4 | after `Orig`: `0x7ce168(p)` / `0x7ce2fc(p)` for 4..count-1 |
| G8 | search by player index with `getControllerByOrder(0x11, idx)` (0x7ce47c, 0x7ce5a0, 0x7ce630, 0x7ce740, 0x7ce8f0) | order 4 = handheld | for idx 4..7 order idx+1 is needed: trampoline on 0x7ce8c4 (w1 = idx) and on the function that contains 0x7ce3a0 (w1 = idx) with `if (4 <= idx && idx < 8) idx++` [TO BE VERIFIED: start of function and use of w1] |
| G9 | game PIM +0x180 u8[4] (0xca878) and +0x184 u8[4] (0xca03c, connected pads 0..3) | 4 contiguous bytes | left at 4: they concern the pad↔handheld switching; for players 4..7 no handheld mode |

Outside input (step 4/5, listed for completeness): raceMgr+0x17c int[4] (memset 0x50 at 0x868db8,
filling **without limit** at 0x868df4-0x868e18: with >4 humans it overflows into +0x18c), 0x86ebf8 `cmp #3`,
0x8be248/0x8be2e8/0x8be36c/0x8be3f0/0x8be674 `cmp #3`, UI pad ptr[5] (0x8bf040/0x8bf058/0x8bf158,
filler 0x3ffaec), 0x86a998/0x86aac8 (per-local assignments unrolled at 4), character selection.

## 3. Controller applet and infinite loop

What 0x4ba77c does today (per frame character selection, x19 = page): `N = config+0x1fa4`; counts the slots
`+0x904[i]` (i < `+0x8c0`, 1/2/4) in state 7; if the count == N it moves on (0x8ba5fc). Otherwise, if
not busy (+0x8c4/+0x8c5), for i = 0..N-1: `ui = 0x8bf158(i)` (clamp 5: i ≥ 5 → UI pad 0) and
`0x8be248(ui, N==1)`; if one returns false → **`0x49ea60(N, N, 1, 0)`** (0x4baa5c-0x4baa6c) and reset.
0x8be248: `ui.idx = [ui+8]`; **idx > 3 → false** (0x8be25c); `p = raceMgr+0x17c[idx]` (0x86ebf8, -1 → false);
`gp = raceMgr+0x58[p]+0x200`; false if `gp` is handheld (vt+0xa0 = 0xcbfd0: +0x73c==2 and npad==8),
otherwise `gp->vt+0x80` (0xcc3b0: state +0x78c ∉ {0,1}).
**Loop**: with N=5..8 the UI pad 4 has idx 4 → 0x8be248 false **at every frame**, regardless of what the
applet does → 0x49ea60 at every frame. The applet's outcome (`+0x311` ok, `+0x314` player_count, written at
0x861068/0x861070) is never read by this flow: the game rechecks only with 0x8be248.

What is needed for 5..8 to be accepted and "connected":
1. Eden: `player_0..7_connected=true` (+ `\default=false`), one mapping per profile. The frontend
   (`applet_controller.cpp:37-38`) takes `max_players` from the header without limiting it to 4 even with the
   "old" arg; `QtControllerSelector` enables OK only if the ticked players are between min and max
   (`qt_controller.cpp:349-360`); the returned `player_count` = connected P1-P8.
2. The game's arg is the 4-player version: SDK `ShowControllerSupport` (sdk.bin 0x24f194) sets
   `arg_size = 0x21c` (= 7 + 4×4 colours + 1 + 4×0x81), 4 colours at +7..+0x16, text off (+0x17=0).
   On Eden that is enough (colours 5..8 absent = no border). On a real console [HYPOTHESIS] the applet with arg 0x21c
   might limit to 4 players: the new arg would be needed (0x430 B, 8 colours/texts) and a hand-built call
   to the applet (the SDK core 0x24eeb0 always writes 0x21c). Postponed.
3. `take_over=1, left_justify=1`: after the applet the connected pads occupy npad id 0..N-1 ⇒ with P1/P2/H1
   the NpadControllers 0..N-1 read them right away (verifiable with the H2 log).
4. Exit from the loop (step 4): 0x8be248 must return true for i = 0..N-1:
   - minimum for testing: REPLACE hook on 0x8be248: `idx < 4 → Orig`; `4 ≤ idx < 8 → ` connected state of the
     NpadController with `+0x178 == idx` (`+0x17c & 1`, or attribute bit0 of the slot). By itself it is enough to
     exit the loop (i = 5..7 today fall back on UI pad 0 because of the clamp 5), but the count of ready
     slots stays ≤ 4 (+0x8c0) → the page does not advance (behaviour of ips_C): step 4 is needed.
   - complete: UI pad ptr[9] ("special" index moved from 4 to 8: the 4 sites `orr w0,wzr,#4` before
     `bl 0x8bf158` at 0x4b82a4, 0x4bbcdc, 0x4c17c8, 0x4c3c98), `cmp #3`→`#7` in 0x8be248/…/0x8be674 and
     0x86ebf8, raceMgr+0x17c relocated to 8, input players 4..7 (2c) linked to the raceMgr players.

## 4. 1-4P regression risks

| change | risk | mitigation / verification |
|---|---|---|
| P1 (9 npad ids) | Eden/console also connect the 5th connected profile (today player_0..4 connected): it becomes npad 4 → NpadController 4 (H1). With the applet min=max=N the Eden dialog shows more ticked players than max → OK disabled until one is removed | for 1-4P tests leave only N profiles connected; no effect on the game if pad 4 is not used |
| P2 (polling 8) | +4 `GetNpadState` per frame; slots 4..7 never written before | negligible; H2 periodic log line |
| P3/P4 | heap +40 B (list) and +48 B (tables) | allocated in the same heap as the original |
| H1 | 4 more controllers in the list: `findFreeController` 0x7c63a0 and the swap 0x7c64b8 consider them (a pressed pad 5..8 may "take" a disconnected player) | behaviour consistent with 8 pads; handheld order 0x11 unchanged (4); misc/handheld positions unchanged (5/4) |
| H1 without H3 | **read/write outside the 7-entry tables** for positions 7..9 (0x7c5f7c, 0x7c5710/0x7c5740) | H3+P4 mandatory together with H1 |
| init order | if the PIM init 0x7c5d88 ran before 0x7c53ec, +0x130 would be sized on fewer controllers | [TO BE VERIFIED AT RUNTIME]: log in H1 and in H3-init of `mgr+0x188` (expected 10 in both, H1 first) |
| vibration | 18 targets (9 pads × 2) already present; controllers 4..7 do not yet have linked nodes/targets | no vibration on 5..8 (acceptable at step 3) |
| G1-G8 (3b) | functions unrolled at 4 not extended → players 4..7 not updated; 0x7c5340/0x7c6218/0x7c62bc access 4 players without count | apply G4-G7 together with G1. Since G3 always creates 8 players, PIM+0x50 is 8 even in 1-4P: players 4..7 without a controller must stay inert (state +0x78c = 0); verify 1P/2P/4P race after 3b |
| ips_v2 | P1/P2 are the same substance as ips_v2 (verified "works with 4 players") | do not install ips_v2 and the module together |

## 5. Proposed acceptance (Eden)
1. `qt-config.ini`: player_0..7 connected, distinct keys; startup, main menu (no match).
2. Expected log: `H1 controllers 4..7 created, list=10`, `H3 init count=10`, periodic line `polled pads=8`.
3. Press a key per profile: 8 distinct lines `in pos=… npad=0..7 hold=…` (pos 0..3, 6..9), handheld pos 4.
4. Regression: 1P and 4P race with only N profiles connected, no unexpected applet dialog, no crash.
