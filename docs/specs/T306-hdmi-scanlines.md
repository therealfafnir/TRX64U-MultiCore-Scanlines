# T306 ? Per-core HDMI scanlines

**Status:** PROPOSED (2026-12-13).
**Origin:** Requested for the C64 Ultimate to give MultiCore pictures CRT-like scanlines.

## ?1 The problem

P1. Most cores lack a persistent scanline setting. The VIC scaler and Apple IIe already have distinct controls.

P2. An output filter must follow source rows without buffering another frame or altering sync or menu text.

## ?2 Scenarios

- S1 (P1): On a compatible core, switch between Off, Soft and Medium and restart. The core retains its setting. On old gateware and Apple IIe, the shared option is absent. Check the Picture app tests and exercise the menu on the board.
- S2 (P2): Feed flat colours through the VIC and frame-buffer simulations at integral and fractional scale. Check bypass, dark-row placement, unchanged control timing and output channels. Check 50 and 60 Hz on the board and compare implementation timing and area with the baseline.

## ?3 Decision

Expose an opt-in byte at overlay address 0x4F0E. The existing VIC last-row marker and the frame-buffer vertical recurrence time the effect. The two intensities use shifts and subtraction in the existing pixel stages. Keep the legacy VIC flag available to applications that never write the new register.

## ?4 Out

Composite and S-Video, phosphor masks and persistence, vendor bitstreams, and replacing Apple IIe's native filter.

## §5 Validation

- S1 local: test_picture 400 checks and test_baserows 1036 checks passed. The board menu still needs a pass.
- S2 local: host/sim/scanlines/tb_scanlines.v passed in Icarus 12. Host and fourteen monolithic HDMI variants elaborated. The existing HDMI mode 0 bench passed with the filter off. Vivado timing and hardware verification at 50 and 60 Hz remain open.
