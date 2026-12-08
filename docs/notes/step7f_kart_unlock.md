# Step 7f – unlock animation of a vehicle part only for P1-P4 in the 8-player kart selection (open, minor)

Status: **resolved (5 Nov 2026 evening)**: 8P and 4P with kart unlock forced by the debugger, P5-P8 controls after the opening correct (8-pad Dialog). Character gift verified with forcing at the source (state byte in the save). Reported by the user on 5 Nov 2026, twice (8P, kart page 0x31 with set B at 8 slots).

## Observed
- Entering the 8-player kart selection with a newly unlocked part, the game shows the unlock animation (gift boxes that
  open with a flash of light on the new part) **only in the panels of P1-P4** (first two rows, left/right columns).
- P5-P8 have the new part in their own list (wheel with the "!" new mark) but **no box and no flash**; during
  the animation their panels stay darkened/empty.

| file | moment |
|---|---|
| `step7f_data/sblocco8_1_scatole.png` | 15:56:27: gift boxes only on P1-P4 (rows 1-2); rows 3-4 (P5-P8) without boxes |
| `step7f_data/sblocco8_2_apertura.png` | 15:56:31: flash on the unlocked part only on P1-P4; P5-P8 with the "!" wheel but without effect |

Session log: `step7f_data/eden_log_sblocco8_20261105.txt` (8P -> 4P -> 1P, build with raceMgr at 20 entries and kart page at
set A for N <= 4). First sighting: `step7e_data/eden_log_8p_irisxe_sblocco_kart.txt` (t = 1482.9 s, entry to page 0x31).

## Starting hypothesis [H]
The unlock animation is a per-panel element (4 panels in the original): the kart page set B (p5::BuildB, 8 slots on
names 0x12) is built with the 8pl controls but the unlock animation is probably started by a 4-slot loop (or on
objects/animations of set A). To find: who starts the unlock animation in page 0x31 (onEnter 0x4c0898 and following), on how
many slots, and whether the 8pl panels of the RomFS (`mn_Page_Lyt_CharaParts_8pl`) have the same animations/parts for panels 5-8.
Expected comparison with Switch 2: no reference available for this screen.

## Static analysis (5 Nov 2026 evening) [VERIFIED on the disassembly and on the RomFS]
- The animation is the **Present** page (enum `PartsPresent`, id 0x27; `CharaPresent` 0x26), layout `mn_Page_Present_Parts`, class
  0x4b0954..0x4b27c0 (vtable GOT 0x13092f8; onCreate 0x4b09dc, onEnter 0x4b0e20, per frame 0x4b1654/0x4b18cc, 0x4b21d4, 0x4b2414),
  object of 0x368 bytes (factories 0x409e38 character, +0x208 = 1; 0x40a174 parts, +0x208 = 0).
- **RomFS**: `mn_Page_Present_Parts` 3.0.5 has 4 parts `mn_L_KartParts_Gift_00_0..3`; **4.0.1 has 8** (`_0.._7`, all at (0,0): the code
  positions them on the panel frame). Another asset for 8 players is present but not used by the Switch 1 main.
- **Code 4.0.1**: onCreate loops over 8 names (0x4b0b80 `orr #8`) but creates the control only for i < 4 (0x4b0ba8 `cmp #4; b.lo`) and **hides**
  parts 4..7 (0x4b0bb4..0x4b0bcc). In 3.0.5 (0x4ad810) the loop was at 4: the extension to 8 was done halfway in the Switch 1 build.
- State per gift, everything at [4] with index limited by `cmp #4; csel lo`: flag +0x20a[4] (from the per-slot state of the selection +0x904 ->
  +0xa28 of the mod, unrolled 0x4b111c..0x4b11d8), Gift controls +0x218[4], panel frames +0x238[4], "Unlock"/"UnlockPart" effects
  (HandleELink) in 4 pairs with stride 0x10: +0x268/+0x270, +0x2a8/+0x2b0, +0x2e8/+0x2f0, +0x328/+0x330 (end 0x368). Counts for the parts `orr #4`
  (csinc: character = 1) in 0x4b0a84, 0x4b11e4, 0x4b1718, 0x4b19b0, 0x4b2288, 0x4b2448.
- Loops unrolled at 4: focus of pads 0..3 on the page (0x4b13c8..0x4b1408, 0x8bd5f8), 0x14b824(i) (KartUnit of menu i) for the flags (0x4b1cc0..0x4b1cfc).
- **Kart side** (0x4c2584..0x4c275c): if part 0 of the column (body +0x3d0, wheels +0x3e0, glider +0x3f0) has +0x324 != -1 it opens
  the Present and copies the frames of the +0x39c panels into Present+0x238 with `cmp #4` (0x4c2658, 0x4c26cc, 0x4c2748): with set B (8 panels) indices
  4..7 ended up on slot 0; the old `PartsPresentFixHook` (0x4c2768) rewrote 0..3 with the panels of P1-P4 -> boxes only on P1-P4.
- External writer also from the character gift: 0x4b8a00 (`str [x8,#0x238]`, index 0).

## Patch (original flow with N = 8; `gift8` in src/program/main.cpp, all or none)
- 98 words generated and verified by `step7f_data/gen7f.py` (excluding 4 GOT loads `[xN,#0x2e8]`): size 0x368 -> 0x5f0 (2), arrays at the tail
  of the object: flags +0x368[8], controls +0x370[8], frames +0x3b0[8], effects +0x3f0/+0x470/+0x4f0/+0x570 (stride 0x10, [8]); 6 counts 4 -> 8;
  12 `cmp #4` limits -> #8 (9 in the class, 3 in the kart); 0x4b8a00 and the 3 `str +0x238` of the kart on the new offset.
- Hooks: 0x4b0e20 (onEnter trampoline: flags 4..7 to 0 before the original, needed in branch 0x3fe658 which writes only 0..3); 0x4b11b0 (inline,
  x8 = selection: flags 4..7 with the same rule `state != 0,1,4` on slots +0xa28+8i, only for i < N so as not to read old states of an 8P);
  0x4b140c (focus 0x8bd5f8 also for pads 4..N-1, routed by the cur8 shadow); 0x4b1d00 (0x14b824(i) for i = 4..7 with flag).
- Removed `PartsPresentFixHook` 0x4c2768 (patch on the effect). With N <= 4 controls 4..7 are created and hidden by onEnter (flag 0), as
  the hidden parts did.
- Not changed: gift scale for N > 2 = 0.7 (0xed5990, like 4P): a Switch 2 reference for this screen is missing.

## Verification
- [VERIFIED in Eden] startup: `7f: Present page with 8 gifts (98 words, object 0x5f0, 4 hooks)`, page created at menu loading.
- [VERIFIED in Eden, 8P, GDB sanitizer] forced unlock: breakpoint at main+0x4c2610 (x9 = part 0 of the body column) that writes
  `+0x324 = 0` (standard Kart, already owned) at the first stop; save copied beforehand (switch_env/save_backup_7f_20261105, not in git) and
  restored afterwards. Result: **8 boxes on the 8 panels** (`step7f_data/sblocco8_fix_1_scatole.png`) and **8 flashes** at the opening with P5-P8 not
  darkened and 3D karts visible (`sblocco8_fix_2_apertura.png`); only 1 sanitizer stop (the breakpoint), 0 unmapped reads by the game
  (the 7 "Unmapped" lines in the log are gdb reads: attach and `bt`). Log: `step7f_data/eden_log_7f_8regali_20261105.txt`.

## Second test (5 Nov evening): P5-P8 controls after the gift, Dialog page
- Symptom: after the gifts open, P5-P8 did not respond to left/right/A/B (the 8 cursors move together with the shared keys; the stick
  "down" is key 3..8 for P3-P8, test configuration of step 3).
- Measurement (gdb): focus of pads 0..3 (mgr+0xc68) = kart page 0x31; cur8::foc shadow of pads 4..7 = page **7 (Dialog)**, +0x190 = fffffff0.
- Cause: the Dialog page (always in the list, above the menu pages) on opening 0x49be54 sets bit p of +0x190 and the focus and on closing
  0x49c118 clears them, **unrolled for pads 0..3**: when closed it stays the owner of pads 4..7. When the Present closes, the focus of pads 4..7 is
  chosen again (FocusExtra = 0x8bd894..0x8bd930: highest page with bit p) and goes to the Dialog. Without a gift it worked because SetWide assigns pads 4..7 to
  the kart page on entry.
- Fix (flow N = 8): DialogOpen8Hook 0x49bf0c and DialogClose8Hook 0x49c1ac extend bits 4..7 of +0x190 (always) and setFocus (only with the cursor
  at 8, p < N) to pads 4..7; Gift8FocusHook with the same guard (without the cursor at 8 the original 0x8bd5f8 would reduce p >= 4 to pad 0).
- [VERIFIED in Eden, gdb] 8P: after the opening all cursors respond (D/A/arrows, keys 5-8 for P5-P8, X); 4P with forced gift fine;
  0 unexpected stops, 0 unmapped reads by the game. Log `step7f_data/eden_log_7f_dialog8_ok_20261105.txt`.

## Character gift (0x26) [VERIFIED in Eden with forcing at the source]
- First test (downstream): writing sel+0x8c8 at 0x4b88f4 opened page 0x26 but the box stayed closed and the input blocked (0x4b14a8 and 0x4b21d4
  never called), same in 4P and with `MK8DX_GIFT8=0`: incomplete forcing, not a regression. Log `eden_log_7f_chara8_blocco_20261105.txt`,
  `eden_log_7f_chara4_gift8off_blocco_20261105.txt`, `gdb_7f_chara8_blocco.txt`.
- Source: sel+0x8c8 comes from 0x866d50 (call at 0x4b5a5c on the save data 0x8ad024()+0x190): per-character state table, 1 byte x 53
  at [0x8a1fc0(...)+0x188]+0x1f48; 2 = unlocked to be shown (returns the first), 3 = already shown, 0 = locked. In the user's save
  all 3 except index 37 (0 = locked, presumably gold Mario).
- Forcing at the source: breakpoint at main+0x866d98 (x11 = base) that sets the byte of character 0 to 2 at the first stop (save copied
  beforehand and restored afterwards). [VERIFIED] 8P: the character gift opens with the game's flow; 4P (clean start): same.
- Order: in both 8P and 4P the gift appears **before** the controller applet (the gift starts in the selection onEnter 0x4b88f4,
  the applet is requested afterwards by the same page). In 4P the mod does not touch the applet path (P5a/P5b only for 5-8): original behaviour
  **confirmed without the mod** (4P, original game 4.0.1 with the same breakpoint: first the gift, then the applet). Log `eden_log_7f_chara_fonte_4p_20261105.txt`.
- After a manual gdb interruption the breakpoint at 0x866d98 no longer fired (stub): to re-arm a forcing restart Eden.

## Method notes
- A breakpoint on 0x4b14a8 (first instruction `str x19,[sp,#-0x20]!`) made the game jump to a heap address (pc = lr = 0x215bfbf260):
  almost certainly the stub's bug (instruction with the breakpoint re-executed -> sp moved twice); without that breakpoint no jump. Avoid
  breakpoints on prologues with a pre-indexed write. `gdb_7f_salto_bp_prologo.txt`.
- With the stub active, opening Eden's settings makes it close (log truncated without game errors).
- Logging: stall at the title with the debugger (MainThread waiting on the spinlock with svcSleepThread(0), lowest-priority Prepare Thread stopped
  in snprintf holding the lock): the wait is now svcSleepThread(100 us) (src/program/loggers.hpp). Possible on a real Switch too.
