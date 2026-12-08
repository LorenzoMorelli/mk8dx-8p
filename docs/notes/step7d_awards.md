# Step 7d – crash in the final scene of the 8-player Grand Prix (static diagnosis, 4 Nov 2026 night)

Offset = decompressed main 4.0.1 (`../img/main.bin`, `../img/main.ann.asm`). [V] = read in the disassembly/log; [I] = hypothesis.
Crash log: `step7d_data/eden_log_gp8_crash.txt`. Analysis: Opus subagent, summarised here. No patch written.

## What happened
8-local-player Grand Prix (4 races) completed without errors; at the end of the fourth race, at the start of the final movie / award ceremony
(`SceneInit type=5`), crash: PC=4 (almost-null jump), R1=R19=7 (event byte, not the index), R20=0, LR=main+0xb158c.
Backtrace: 0xb158c <- 0x3a87ac <- 0x79ba24 <- 0x79cf80 <- 0x3aa9ac <- 0x7e3cdc <- 0x602104 <- 0x60211c x5 <- 0x6020bc <- 0xa847d4
<- 0xa84758 <- 0x624378 <- 0x7e35b4. Eden ignores memory aborts (reads at 0 return 0), hence the jump to 4.

## Cause
Scene 5 is the **replay playback** of the last race (12 recorded karts), but the scene's KartDirector has only 8 units:
the event group of kart 8 finds d[8] = NULL.
- `this` of 0x3a86f4 = receiver of a kart's entries (ctor 0x3a8608, base 0x79ce08, +0x288 = kart k) [V]. Created by 0x87c918(group, k):
  group 0x38 B {+0 k, +8 A = pose stream 0x879758, +0x10 B 0x3a7e44, +0x18 C = receiver}; 0x878b..-0x878d50 creates 12 groups in
  mgr+0x118..+0x170 (k = 0..11) [V].
- mgr = [sub4+0x230] = replay manager: 13 stations at +0x40..+0xa0 (1 global + 12 per kart); state +0x194 = 5 (playback):
  0x3ab62c..0x3ab6b0 requests mode 6 from all of them (0x7a6c48) -> station in state 6 = type 2 (receiver) (0x7a7174..0x7a71a8); right after,
  `SceneInit type=5` (bt 0x3aba3c) [V].
- Group 8 crashes: LR 0x3aa9ac after `bl 0x87cadc` (0x3aa9a8) with x0 = [mgr+0x158] = group 8; 0x87cadc updates A, B, C (C in tail
  call); 0x79cf00 on a type 2 C delivers the events to 0x3a86f4 [V].
- 0x3a86f4: for each event x0 = 0x142764([[sys+0x238] + clamp12(k)*8 + 0x50]) and then 0xb154c(x0, ev0, ev1, 0) (0xb154c uses [x0+0x258]).
  sys+0x238 = KartDirector O: O+0x50[k] = d (ctor 0x141a5c) for k < O+0xc0, NULL for k >= n (0x13e100..0x13e13c); 0x142764(d) =
  [[[d+0x48]+8]+0x28] = kart, NULL if d is NULL [V].
- From the log: in the final scene settingsB+0x180 = 8 and KartDirector n = 8 (12 in race) -> d[8..11] = NULL [V]. The kart ids of the scene
  are 0..7: the data of group 8 is the recording of the race (12 karts) [strong I].

## Original limit [I, to be verified]
Before 0x869a14 of the final scene (log): entries 0..7 (humans) are hidden (+0x50 = 1, type +0x224 = 4, slot +0x230 = -1) and
entries 8..15 are accepted with the characters of P1..P8 in order (10, 0, 12, 3, 18, 20, 15, 33), slot +0x230 = 8, 9, 10, 11, 0, 1, 2, 3.
Hypothesis: for the replay the game hides the locals' entries and creates **copies at the tail** of the raceMgr's array of 16 entries (object
0x238 B, entry 0x2b0 B). Original (N <= 4): 8 CPUs (4..11) + 4 copies in 12..15 = 12 karts, like the recording. With N = 8 the copies
occupy 8..15 and **overwrite CPUs 8..11**: 8 karts, and the recorded streams 8..11 have no unit. The limit is the fixed capacity
of 16 entries, not a loop over 4. The function that writes the copies is NOT yet found.

## Checks to do first (GDB, Eden stub)
1. bp 0x3a8794: [x19+0x288] == 8 and [[sub4+0x238]+0xc0] == 8.
2. Watchpoint on entry8+0x21c during the final transition: finds the function that creates the copies and the formula (16 - N or 12 + i).
3. On entering scene 5: [mgr+0x194] == 5 and [[mgr+0x158]+8]+8 == 2.

## Options (to be decided with the user)
- **Structural (original flow)**, after check 2: the copies must not overwrite the CPUs. 20 entries are needed (8 humans + 4 CPUs
  + 8 copies) and n = 12 (4 CPUs + 8 copies): rm+0x1cc[12] and KartDirector stay at 12. Hook on ctor 0x8689b8: rm+0x50 = 20 and its own
  rm+0x58 array with 4 more entries (entry ctor like the others); survey the loops over 16 (`cmp x24,#0x10` at 0x869cd8 in 0x869a14 and
  others). Invasive.
- **Prudent**: trampoline on **0x87cb60** (first word `f9400408`, "group active?"; called only from the 12 sites 0x3aa8fc..0x3aa9d8):
  if k = [x0] >= [[sub4+0x238]+0xc0] -> false, otherwise Orig. Excludes A/B/C of the karts that do not exist in the scene (same rule as the
  game for d = NULL for k >= n, 0x13e12c). Effect: CPUs 8..11 absent from the final movie (as today). Tighter but insufficient:
  trampoline on 0x3a86f4 (`d10143ff`): covers only the entry, not the pose (0x879998..) nor the 20+ readers of +0x238 in 0x3a2b88..0x3a46c8.
- Risks: other replay readers for k >= 8 (pose, camera); check that the final movie shows the right 8 humans (units 0..3
  bound to entries 8..11 with the CPUs' resource slots).
