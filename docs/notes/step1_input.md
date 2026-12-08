# Step 1 – catalog "max 4 local players": INPUT / CONTROLLER / VIBRATION / APPLET

Main 4.0.1 (BID 158C0C73…), offsets in the decompressed main. Static analysis, no change to the game.
Raw data: `step1_data/input_*.txt` (disassembly of the cited regions, list of nn::hid calls).

## 1. Architecture (three levels) [VERIFIED]

```
InputSystem (ctor 0x7e4554 -> 0x7c53ec)                 device list [+0x170] (0x5faf8c),
 ├─ Touch        0x2940 B, ctor 0xa7ff0c                  array [+0x190], count [+0x188], cap [+0x18c]
 ├─ NpadDevice   0x7128 B, ctor 0x5fbce0  <-- nn::hid wrapper, ALREADY at 9 pads (0..7 + handheld)
 ├─ Controller#0..3  0x298 B, ctor 0xa7f1a0(sys, idx=0..3)   idx in [+0x178]  (loop 0x7c54e4, cmp w24,#4)
 ├─ Controller#H     0x298 B, ctor 0xa7f1a0(sys, idx=8)      handheld (0x7c55c0, w2=8)
 └─ Misc         0x178 B, ctor 0x6254cc ([+0x138]=0x12)
```

### 1a. NpadDevice (0x5fbce0, 0x7128 B object) – nn::hid level, already sized for 8+1
| offset | content | evidence |
|---|---|---|
| +0x28 | number of polled pads (1..8); setter 0x5fc290: `cmp w1,#8; b.hi` → `str w1,[x0,#0x28]` | 0x5fc290 |
| +0x2c | hold type | 0x5fc2a0 |
| +0x30..+0x50 | current style per slot 0..8 (int) | 0x5fbddc.. `str w21,[x20,#0x30+4i]` |
| +0x90, +0xcd0, +0x1910, +0x2550, +0x3190, +0x3dd0, +0x4a10, +0x5650, +0x6290 | 9 slots of 0xc40 B (npad state, six-axis handle +0x80/+0x88, vibration handles +0x84/+0xc90) | memset 0x5fbde4..0x5fbee4, stride `mov w25,#0xc40` at 0x5fc070 |
| +0x6e98.. | vibration queues / mutex | 0x5fbd14.. |

- Init 0x5fbda8: `InitializeNpad`; `memcpy(sp, 0xf554ac, 0x24)` + `SetSupportedNpadIdType(ids, 9)` (0x5fbdc8): **{0,1,2,3,4,5,6,7,0x20}**; `SetSupportedNpadStyleSet(0x1f)` (0x5fbeec).
- Polling 0x5fc03c: loop `w22 = 0 .. [x19+0x28]` (0x5fc260-0x5fc26c, `b.ls`): for `w22 == count` it uses id 0x20 and slot 8 (`csel w8,w24(0x20),w22,eq` / `csel w20,w21(8),w22,eq` at 0x5fc084/0x5fc08c); slot clamp `cmp w20,#9` (0x5fc09c). So with count=4 it polls pads 0..3 + handheld; with count=8 it polls 0..7 + handheld **with no other changes**.
- Per-pad vibration 0x5fc37c: `cmp w1,#9` slot, `cmp w2,#2` side (0x5fc394-0x5fc3a8); `SendVibrationValue` at 0x5fc510.
- Joy-Con assignment: 0x5fc2ac/0x5fc2d8 (`SetNpadJoyAssignmentModeSingle`, `cmp w1,#7`), 0x5fc308 (`Merge…`, `orr w8,w2,w1; cmp #7`), 0x5fc350 (`DisconnectNpad`, `cmp #7`): all accept ids 0..7.
- [VERIFIED] Callers of 0x5fc290 (max pads): **only 0x7c54b8** with `orr w1,wzr,#4`.

### 1b. Game controller (0x298 B, ctor 0xa7f1a0)
- `str w19,[x20,#0x178]` = npad id/index (0..3, 8=handheld); `[+0x17c]`,`[+0x17d]=5`,`[+0x138]=0x11` (0xa7f1c0-0xa7f1dc).
- Update reads the NpadDevice slot with its own id: 0x7c7b84 `ldrsw x8,[x20,#0x178]; cmp w8,#9; csel; madd x8,x8,#0xc40,x19` → slot[+0x78] style. No other table: **controller index = npad id** (8 → slot 8 = handheld).
- Style → jump table 0xf72e70 (`cmp w21,#4` at 0x7c7bb8: 5 styles, not a player limit).
- Handheld: 0x7c9040-0x7c9084 `SetNpadHandheldActivationMode(race.[+0x178]==1 ? 2 : 0)` driven by `[x19+0x39d]`.
- Swap: 0x7c64b8-0x7c654c searches the list `[sys+0x190][0..count)` for the controller with `[+0x178]==id` and calls `SwapNpadAssignment` (0x7c653c).

### 1c. Game accessors (hard limits)
| site | code | limit |
|---|---|---|
| 0x8bf158 | `bl 0x8bf09c` (= `[[0x1306e70]]+0x58` = controller array) ; `cmp w19,#5; csel x8,x8,xzr,lo; ldr x0,[x0,x8,lsl#3]` | **array of 5 pointers** (0..3 pads, 4 handheld); index ≥5 → entry 0 |
| 0x8be248 | `ldr w0,[x0,#8]; cmp w0,#3; b.hi fail` → `bl 0x86ebf8` → `race.[+0x58][idx]→[+0x200]` (player's controller) | **local index ≤3** |
| 0x86ebf8 | `cmp w19,#3; b.ls` → `race.[+0x17c + i*4]` | local->player table of **4 ints** |
| 0x7caf0 / 0x7ce88 | `cmp w19,#5; b.ls` (device index 0..5) on global table `[0x12fb230]` | 6 entries |
| 0x7c5794 | zeroes 7 entries of `race.[+0x98]` (int), `[+0xa0]` (byte), `[+0xa8]` (int) indexed by **device index** (0x619348: position of the controller in the list `[sys+0x190]`), then assigns players 0..3 (`cmp [x19+0x50],#2/#3/#4` → 0x7ce168) | 7 entries; loop unrolled to 4 |
| 0x7c5740 | `race.[+0xa0][dev]=1`, `[+0xa8][dev]=0xf` with dev = 0x619348(sys, ctrl) | same |
| 0x7c6550 | player's controller: `player.[+0xb0]` = device index, compared with `[sys+0x188]` | – |

### 1d. Controller applet (0x49ea60) [VERIFIED]
Arguments (w0=min, w1=max, w2=permit_joy_dual, w3=?) → `ControllerSupportArg` structure on the stack:
`[+0]=min` `[+1]=max` `[+2]=1 take_over` `[+3]=1 left_justify` `[+4]=1` `[+5]=(max==1) single_mode`
`[+6]=1 identification_color` `[+7..+0x16]` **4 colors** from 0x1341f78 (`ldp w9,w10,[x8,#0x28]` / `[x8,#0x30]`, 0x49ebe8-0x49ec1c), `[+0x1f]` (config+0x1f99); then `SetNpadJoyHoldType(1)`, `race.[+0x210/+0x211]`, 0x8ab9e8 → applet thread → `ShowControllerSupport` at 0x86105c (arg at obj+0xf5, result in `[obj+0x311]` ok, `[obj+0x314]` = returned player count).
Callers: 0x492390 `(w22,w22,1,0)` with w22 = count; 0x4baa6c `(w22,w22,?,0)`; 0x4dc460 `(w21,w21,?,0)`; 0x49ca2c/0x49cc38 `([x19+0x1628], same, 0, 0)` (single player). With count 5–8 min/max ≥5 are already passed as integers: the applet is NOT the bottleneck, the downstream loop is (0x4ba77c, step 4). The identification colors cover only 4 players (5–8 → 0 = black).

### 1e. Vibration [VERIFIED]
- Manager: ctor 0x7ca0c0 builds **18 `VibrationTarget`** (stride 0x48, +0x0..+0x4c8) = 9 pads × 2 sides.
- Handle linking 0x7cae18: `cmp w23,#9` (pad), target = `pad*2 (+side)` with `cmp w8,#0x12; csel` (0x7cae5c) at `[x19+0x48d8]`; handle from the NpadDevice slot `[+0xc90]`.
- Node/Player/Writer (0x7cc360-0x7ccf70): per controller, no comparison with 4.
→ no "4 players" assumption: it is per pad, already at 9.

### 1f. Hard comparisons in the controller region 0x7c5000-0x7d0000
`cmp #3/#4/#5/#8`: 0x7c7e0/0x7c894/0x7c914 (config accessors `mode == N`, not limits), 0x7cb10/0x7cea4 (device index clamp 5), plus 0x7c55b8 (`cmp w24,#4` controller construction loop), 0x7c5574/0x7c564c/0x7c56b4 (`cmp count,cap` device list).

## 2. Eden: more than 4 controllers [VERIFIED]
- `hid_core/hid_types.h:214-215`: `Player7 = 0x6, Player8 = 0x7` (+ Handheld 0x20): the emulated HID handles 8 pads.
- `qt-config.ini`: profiles `player_0..player_7` with `player_N_connected`, `player_N_type` (lines 235-362). Current: player_0..4 connected, 5..7 not. For step 3: `player_N_connected=true` (+ `\default=false`) for N=4..7 and a keyboard/pad mapping for each (Eden allows different keys per profile; `player_N_type=0` = Pro Controller).
- Controller applet: Eden shows the Qt selection dialog (frontend `QtControllerSelector`), which respects the arg's min/max; with `player_N_connected` already true the dialog confirms. [HYPOTHESIS] with min=max=8 all 8 must be "connected" before opening the applet, otherwise the dialog stays open.

## 3. Summary table

| address | function | what it limits | type | alloc / ctor | change | risk | dependencies |
|---|---|---|---|---|---|---|---|
| 0x7c54a4-0x7c54ac | 0x7c53ec | `SetSupportedNpadIdType(0xf72e48, 5)` {0,1,2,3,0x20} | constant + table | – | hook after 0x7c53ec: call again with 0xf554ac, 9 (or IPS: table 0xf554ac, `mov w1,#9`) | low | – |
| 0x7c54b0 | 0x7c53ec | `orr w1,wzr,#4` → 0x5fc290 (polled pads) | constant | – | 8 (IPS 1 instruction) | low | NpadDevice already at 9 slots [VERIFIED] |
| 0x7c54e4-0x7c55bc | 0x7c53ec | loop `cmp w24,#4`: 4 controllers + 1 handheld | logic/alloc | 0x5faba8(0x298) + 0xa7f1a0(idx) | post-ctor hook: create controllers idx 4..7 and register them in the list `[sys+0x190]` (capacity `[sys+0x18c]` to be read at runtime) | medium | order: before the handheld controller? (device index used by 0x7c5794/0x7c5740) |
| 0x8bf158 | accessor | `cmp w19,#5` on array of 5 ptr (`[[0x1306e70]]+0x58`) | fixed array 5×8 | fill site to be found (who writes +0x58) | relocate to 9 (0..7 + handheld) or rewrite accessor with REPLACE hook | medium | 185 callers use index ≤4 today; handheld goes from 4 to 8? |
| 0x8be248 / 0x86ebf8 | accessor | `cmp #3` local index; `race.[+0x17c]` 4 ints | constant + array of 4 | race-system ctor (0x8c0c0 area) | 8 (REPLACE hook of the 2 functions, relocated table) | medium | race-system layout: +0x17c..+0x18b followed by other fields → external table needed |
| 0x7c5794 / 0x7c5740 | race-system | tables `[+0x98]/[+0xa0]/[+0xa8]` 7 entries, loop unrolled to 4 | array of 7 + logic | race-system ctor | tables relocated to ≥10 devices; generalized loop (REPLACE hook 0x7c5794) | medium | device index = position in the list: insert the new controllers before handheld/misc or handle indices >6 |
| 0x7caf0 / 0x7ce88 | accessors | `cmp w19,#5` global table `[0x12fb230]` | array of 6 | lazy init 0x7cb44.. | verify usage (per device); extend to 10 | low | – |
| 0x49ea60 | applet | 4 identification colors; min/max passed as integers | data | – | pass 8 colors (optional) | low | – |
| vibration 0x7ca0c0/0x7cae18 | manager | 18 targets = 9 pads × 2 | – | – | none | – | – |
| NpadDevice 0x5fbce0 | wrapper | 9 slots, 9 ids, `cmp #8` setter | – | – | none | – | – |

## 4. Input conclusion
[VERIFIED] The game's nn::hid level is already at 8 pads + handheld (table of 9 ids, 9 slots, 18 vibration
targets, setter up to 8): the limit of 4 is imposed only by the game level in 4 compact places
(0x7c54a4/0x7c54b0, loop 0x7c54e4, accessors 0x8bf158/0x8be248/0x86ebf8, tables 0x7c5794). Estimated change:
2 constants + 4 additional controllers + 3 relocated tables + 3 rewritten accessors. Main risk: the device index
(position in the list) used by 0x7c5794/0x7c5740/0x7c6550 and the list capacity `[sys+0x18c]` (not determined
statically: read it with GDB in step 3).
