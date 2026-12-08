# Step 7 – pause, end of race and standings with 8: outcome and Switch 2 references

Date: 3 Nov 2026. Plans: step7_plan.md (pause, results, debug), step7_plan_cursor.md (pause cursor/colour).
Screenshots in step7_data/ (not in git: *.png).

## Official Switch 2 interface references (provided by the user)
- `ref_switch2_gara8.png` – 8-player VS race (Mario Kart Stadium), 4x2 grid:
  - minimap in the centre of the screen **smaller** than in 4P (estimated from the comparison with eden_7_gara8_fine.png: about
    0.75 of the 4P size, smaller player icons), does not cover the HUD of the neighbouring cells;
  - item box at the top of the cells: columns 1-2 on the left, columns 3-4 on the right (mirrored with respect to the centre);
  - position at the bottom left (columns 1-2) / right (columns 3-4), coins and laps at the bottom left; laps also as a
    large "2/3" at the top right in some cells (separate HUD object).
- `ref_switch2_classifica8.png` – end-of-race standings with 8: 12 rows; the player rows have the player's colour:
  yellow, cyan, blue, red, orange, purple, green, pink (CPUs in dark grey).

## Outcome in Eden (complete 8-player race, driven with auto-accelerate)
- `eden_7_gara8_fine.png`: "FINISH!" logo in the right cell (P2), complete HUD; **minimap too large**: the map
  icons cover the HUD (item box) of cells 6 and 7 → fixed with RaceMapParamHook (0x533368, scale
  and translation ×0.75 with split 8).
- `eden_7_classifica8.png`: 12-row standings correct (positions, points, characters); **player row colours
  5-8 wrong** (they repeat yellow/green/red/cyan of players 1-4 instead of their own; P5-P8 have colours ≥ 4 from
  0x86a708 remapped to 0..3 by our PlayerColorIdxHook) → C1 of step7_plan.md §2: the 8-palette (frame/colours
  5-8 of the 4.0.1 RomFS) must be used instead of the remapping, together with the 8 cursors of step 5b.
- `eden_7_menu_fine.png`: end-of-race menu (Next race / Highlights / Quit) with background captured and darkened
  in all 8 cells.
- Pause (`eden_7_pausa8`, 14:38 session): 8 panels 4x2, background correct in all cells.

## Corrections after the Switch 2 comparison (3 Nov 2026, verified at the start of a race in Eden)
- **HUD per column**: 0x50efa8(lyt, slot) sets the PlayerPos frame = (slot&1)+2 (even = left); with split 8 the slot passed
  becomes 0 for columns 1-2 and 1 for columns 3-4 (RaceViewSideHook). Cells 2,3,6,7 with the HUD towards the outside as on Switch 2.
- **Minimap**: 0x533368 loads scale/translation from a table (race+0x338/+0x33c/+0x340; 4P Mario Kart Stadium: scale 0.6);
  with split 8 they are multiplied by 0.65 (MK8DX_MAP8_SCALE, chosen by the user by trying 0.55/0.60/0.65/0.75).
- **P5-P8 assists** (step7_plan_hud8.md §B): 0x3fe040 (save) and 0x3fdd70 (load) looped over 8 locals writing/reading the guest
  arrays int[4] cfg+0x2310/+0x2320/+0x2330 out of bounds (assists of P2-P4 and structure cfg+0x2340 with a pointer). Now limited
  to 4; P5-P8 in a module shadow (aid8::code) valid as long as the game stays open. Persistence to file: step 5b (per-player config).
- **exlaunch pool**: the ~81 trampolines of JitSize 0x4000 were exceeded (abort in hook_impl.cpp:602 at startup): JitSize and
  InlinePoolSize raised to 0x8000 in src/program/setting.hpp.

## Outcome of step 7
Completed as far as verifiable: complete pause with 8, end of race with 8 with FINISH logo in the right cell, 12-row standings,
end-of-race menu, HUD and minimap like Switch 2. Postponed: colours of players 5-8 (position HUD, standings rows,
cursors: 8-palette, step 5b), persistence of P5-P8 assists (step 5b), full Grand Prix and 1P/4P regression (fast PC).

## Switch 2 comparison of 4 Nov 2026 evening (Ryzen Z2 Extreme PC) [VERIFIED in Eden]
Screenshots normalised to 1280x720 (reference without the 34 px title bar): coins/laps, position, side of the item box,
coloured ring and minimap match. Difference found and fixed: **internal layout of the item box** in
columns 3-4 (Switch 2: mirrored, small circle of the second item on the right; mod: small circle on the left, large circle at x 264/320
instead of 246 = mirror of 74).
- Cause (static analysis, subagent): onCreate of the ItemBox 0x510460 chooses N_All_01 (small circle on the left) / N_All_02 (mirrored)
  with the parity of the local seat k of the Scene (0x510820..0x51098c, `tbnz w25,#0` at 0x510a6c); w25 re-read only at 0x510e38 (id
  ItemTeresa 0x34|k). In the original 4P the right-hand cells (odd k) are mirrored. With 8 cells: cells 1-4 = k 0..3 (columns 2 and 3
  inverted), cells 5-8 not in the Scene (k = 0, all on the left).
- Fix (split 8): inline 0x548024 registers ItemBox -> cell (viewport object X24 +0x100), inline 0x510a68 sets w25 = column
  (0 for 1-2, 1 for 3-4), inline 0x510e38 restores k. Screenshot 23:22: columns 3-4 mirrored like Switch 2.
- Final standings with 8 (screenshot 23:06) equal to the reference: 12 rows, points 15..1, 8 player colours, CPUs dark grey.
  Finish logo in cells 5-8: present (user). Complete 8-player races without errors.
