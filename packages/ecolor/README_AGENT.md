# ecolor@0.38.0 (Agent Quickref)

> egui sRGB/Linear RGBA/HSVA/Hex color & gamma blending math (Color32, Rgba, Hsva, HsvaGamma, HexColor, hexColor) — 1:1 port of crates.io/ecolor | License: MIT OR Apache-2.0
> Import: `import { ... } from "ecolor";` | Full types: `src/index.d.cp`

## Functions
- `export fn relativeLuminance(c: Color32): f32;`
- `export fn contrastRatio(a: Color32, b: Color32): f32;`
- `export fn rgbaFromColor32(c: Color32): Rgba;`
- `export fn color32FromRgba(c: Rgba): Color32;`
- `export fn buildSrgbToLinearLut(): [256]f32;`
