# Step 11 – Intro camera of cells 5-8 (issue #2, comment of 9 Dec)

A tester on a real Switch 1 (6 players) reported that at race start the camera of players 5 and 6 "snaps into position right
before settling behind the player". Cells 1-4 settle smoothly.

Addresses are offsets in the decompressed main 4.0.1. [VERIFIED] = disassembly (address cited) or Eden log; [HYPOTHESIS] = deduction.

## 1. How the game goes from the intro to the driving camera (vp 0..3)
- The director does not blend: 0xc8d1c copies the head descriptor of each vp stack (type 0 pointers, type 1 0xc9568 and type 2
  0xc9698 pos/at/up/fovy). The switch from the type 2 node (controller camera) to the type 1 node (kart descriptor) is instant
  [VERIFIED 0xc8d34..0xc8d54].
- The race-start swoop is mode 3 of each viewport's camera controller [VERIFIED code + log]:
  - manager vt+0x98 = 0xcf8f4 sets the forced mode `mgr+0xac = 3`; 0xcf224 then puts every controller `i < mgr+0x38` whose
    Scene viewport (clamp5 at 0xcf278) is active with a kart into that mode through 0xcd4c0, and resets `mgr+0xac = -1`;
  - mode 3 sub-camera = controller+0x130 (update 0x7db7ec): orbit around the controller's own kart, 30 frames hold
    (+0x74), then `t` (+0x70) += 0.007 per frame (constant 0xed5cb8), eased weight at +0x44; each parameter is
    start + w·(target − start), the target being the driving pose of the controller's own kart-target object (c+0x98, 0x7d51ec);
  - at t >= 1 (0x7dc438) the controller goes back to mode 0, detaches (0xce35c) and the director head returns to the kart
    descriptor, which at that moment has the same pose.
- Eden (9 Dec, 5P and 6P): controllers 0..3 in mode 3 together with kart 0..3, hold 30 frames, t 0 -> 1, weight eased
  (0.001 at t 0.03, 0.53 at t 0.52, 0.999 at t 0.97); director heads vp0..3 go 2 -> 1 on the same frame, ~175 frames after
  the start of the intro [VERIFIED log].

## 2. Why cells 5-8 snap
- Cells 5-8 have no camera controller in mode 3: the game creates one controller per viewport (4; 5 with the mod, the 5th used only
  for the spectator cell with 5/7 locals, step 7c).
- During the intro the mod (`proto::RelCam`) copies P1's camera re-expressed from P1's kart to the cell's kart. At the end that is
  P1's driving pose carried over, not the driving pose of the cell's kart, and the cell jumps to its kart descriptor (`DescCam`).
- Measured eye displacement per frame (world units) [VERIFIED log]: during the swoop all cells move together (peak ~1.8/frame);
  on the frame the intro ends cells 1-4 move 0.0, cell 5 0.5 (5P and 6P), cell 6 3.1 (6P); 0.0 everywhere afterwards. The size
  depends on the kart: the driving pose depends on the vehicle [HYPOTHESIS: KartCamUnit vehicle fields 0x118828..0x118870].

## 3. Fix (following the original flow with N = 8)
The 4-limit is the number of camera controllers (0xcf040) and the Scene viewport entry read by 0xcf224 (clamp5). The director's
4 stacks do not need extending: the mod keeps controllers >= 4 out of the director (0xce29c / 0xce35c hooks, step 7c) and copies
their camera itself.
1. 0xcf040: 8 controllers instead of 5 (one per cell).
2. Trampoline on 0xcf224: the original for controllers 0..3, the same loop body for controllers 4..7 with the kart of the cell's
   local (or the spectator rule for the empty cell).
3. Spectator of step 7c: controller index = index of the empty cell (instead of controller 4).
4. `proto::PerFrame`: extra cell 4+j shows the camera of controller 4+j while it is active, otherwise the kart descriptor.
   `RelCam` / `IntroActive` are removed.

## 4. Audit of the vp 5..7 readers (static)
No out-of-bounds read for controllers 5..7 on the paths they run (modes 0, 1 and the spectator modes reached from 1, 3) [VERIFIED]:
- 0xcd158 (mode 4, writes Scene vp type) and 0xcdae4 (aspect, clamp4 -> RLM slot 0) are reached only by ctrl[0];
- the sphere 0xcdd18 -> 0x19d3e8 indexes shape*viewCount + vp: correct with 8-view models (ModelCreateHook). Before step 11 it was
  remapped for controller 4 (CamCtrlSphereHook); now controller = cell, so the hook was removed;
- attach/detach (clamp4) stay blocked for vp >= 4 by CamCtrlAttachHook / CamCtrlDetachHook (detach now hides the objects in view vp);
- audio listener 0xcec38 checks `vp < +0x6c`; 0x1088c8 is handled by ScreenFxFlagHook;
- mode 3 (0x7db7ec) reads no per-vp Scene/RLM/director resource; the kart it orbits (`[[c+0x98]+0x40]`) follows `c+0xf0`
  [VERIFIED log: 4..7 for controllers 4..7];
- only three loops run over the controllers (0x7d4ae8 restart, 0x7d4b84 per-frame, 0xcf224); the race list of 0x3a8fc4 has room for 128.
- Heap: ~4.5 KB of direct allocations per controller (6-8 KB with nested ones), ~25 KB for controllers 5..7 [HYPOTHESIS for the nested part].

## 5. Implementation
| site | word | hook | what |
|---|---|---|---|
| 0xcf040 | 0x321e03e1 -> 0x52800101 | patch | 8 camera controllers (was 5 for step 7c) |
| 0xcf224 | 0xd10183ff | trampoline `CamCtrlStartHook` | Orig with `mgr+0x38` = 4, then the loop body for controllers 4..7 with `hud8::extraVp[i-4]` (kart, type) |
| 0xcc834 | 0xf81c0ff7 | `CamCtrlCtorHook` | records controllers 4..7 (`spect::Ctrl(vp)`) |
| 0xce35c | 0xf81d0ff5 | `CamCtrlDetachHook` | view = vp |
| 0x86ca88 | 0x71000d1f | `SpectAutoHook` | 0x7d4c94(mgr, nLocal): kart choice of the empty cell's controller |
| 0xcdd18 | – | removed | no remap needed |
`proto::CtrlCam(4+j)` shows the controller camera of the cell while its mode is not 0, otherwise `DescCam(kart)`; `RelCam` /
`IntroActive` removed. Single-viewport Scene modes: controllers 4..7 inactive when Scene vp1 is inactive [HYPOTHESIS, flyover not
reached in race].

## 6. Results (Eden, 9 Dec)
- 5P, 6P, 7P, 8P: controllers 4..n-1 in mode 3 on karts 4..n-1 together with 0..3 (same t and weight), all return to mode 0 on the
  same frame as vp0..3; eye displacement on that frame 0.0 in every cell (was 0.5 / 3.1) [VERIFIED log].
- 5P / 7P: the empty cell's controller (5 / 7) in mode 1 with automatic kart choice, spectator camera as before.
- 7P with the GDB sanitizer (intro + 30 s of race): 0 stops.
- 8P race 25-36 frames/s on the Iris Xe (as before). Not tested: pause during the intro, console.
