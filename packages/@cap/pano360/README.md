# `@cap/pano360`

Pure Safe CP 360-degree equirectangular panorama projection, camera controller, rectilinear crop/stitching, spatial hotspots, seam-safe 360-degree mask canvas, and multi-room tour graph.

## Highlights

- **Strict-RAII & Pure Safe CP**: Zero `unsafe`, zero FFI, zero raw allocator calls, deterministic `~init()` cleanup via `cap:col` (`OwnedBytes`, `ManagedVec`, `ManagedStringMap`).
- **Exact Spherical & Equirectangular Projection** (`src/projection.cp`):
  - Right-handed Y-up coordinate system aligned with Three.js inside-out `SphereGeometry` (`u=0.5, v=0.5` maps to `+X`, `yaw=0 deg, pitch=0 deg`; `v=0` zenith `+Y`, `v=1` nadir `-Y`).
  - `equirectUvToVec3` / `vec3ToEquirectUv`, `sphericalToVec3` / `vec3ToSpherical`, `projectVec3ToScreen` / `screenToVec3` / `screenToSpherical` (< 1e-10 round-trip error).
  - `PanoCamera` with yaw/pitch/FOV clamping, drag sensitivity, auto-pan, and exponential damping.
  - `extractRectilinearFace` & `extractCubeFace` bilinear RGBA8 samplers with horizontal wrap-seam continuity.
  - `stitchRectilinearPatch` inverse-perspective spherical back-projection and `featherWrapSeam` 0/360-degree seam blending.
- **Hotspots, Seam-Safe Masking & Tour Graph** (`src/hotspots.cp`):
  - `Hotspot`, `HotspotKind`, `PanoScene` with angular distance and screen-space hit-testing, plus JSON export/import.
  - `MaskCanvas` with geodesic spherical brush/stroke painting, seam-wrapping polygon rasterizer across `u=0/u=1`, separable wrap-aware feathering, binary/feathered mask export, and wrapped bounding box calculation for `@cap/ai-media` inpainting.
  - `TourGraph` for multi-room navigation, history back-stack, BFS shortest path, and JSON sync.

## Quick Verification

```bash
/root/.cap/bin/cpc brief --strict-raii packages/@cap/pano360/src/*.cp
/root/.cap/bin/cap run packages/@cap/pano360/test/testPano360.cp
```
