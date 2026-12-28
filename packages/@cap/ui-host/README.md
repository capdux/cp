# `@cap/ui-host`

Cross-platform native GPU Window & Compositor Host package for `@cap/ui`, `CapSurf`, `CapEDA`, and `CapBIM` (MIT, derived from `anomalyco/blood` commit `302a713fa5f2`).

## Highlights

- **ABA-Safe Generation-Tagged Window Handles**: 16-slot borrow-counted handle table (`(gen << 32) | (slot + 1)`), eliminating stale handle aliasing and UAF.
- **Linux Native Host (`prebuilt/linux-x86_64/libcp_ui_host.so`)**:
  - Live **Wayland** (`wl_compositor`, `wl_seat`, `wl_pointer`, `xkbcommon`) and **X11/XCB** fallback plus deterministic **Headless Offscreen RGBA8888** renderer (`UI_WINDOW_HEADLESS_DAEMON`).
  - Fixes **Wayland `zwp_text_input_manager_v3` CJK IME** (`UI_EV_PREEDIT` + `UI_EV_COMMIT` with `UI_COMMIT_COMPOSED` + cursor rectangle sync).
  - Fixes **Horizontal + Vertical Scroll** on both Wayland (`WL_POINTER_AXIS_HORIZONTAL_SCROLL`) and X11/XCB (buttons 6/7 -> `UI_EV_SCROLL` `a` in 1/16 pt).
  - Real **2-layer (Base + Overlay) 6-band** compositor supporting `QuadInst` (solid, rounded/squircle SDF, gradient, glass/frost blur), `TriInst`, `ImageInst` (including `ImageId.external`), `StrokeInst`, and `TextRun` with `ClipRect` clipping and `readbackRgba`.
  - Real **FreeType2 + HarfBuzz + Fontconfig** text measurement, shaping, and glyph rasterization.
- **Zero-Copy External Surface Bridge (`ExternalSurfaceBridge`)**: 64 external RGBA8888/BGRA8888 texture slots (`UI_IMAGE_EXTERNAL | slot`) for compositing `CapSurf` web viewports or CAD/BIM render targets inside `@cap/ui`.
- **Strict-RAII Safe CP Wrappers**: `NativeHostWindow`, `ExternalSurfaceBridge`, `HostReadback`, `HostBytes`, `HostGlyphs` — 0 `unsafe` in public CP APIs, automatic `~init()` teardown.

## Building Native Binaries

```bash
bash packages/@cap/ui-host/native/build_linux.sh
# Cross-platform scripts:
# bash packages/@cap/ui-host/native/build_macos.sh
# bash packages/@cap/ui-host/native/build_windows.sh
```
