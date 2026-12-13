[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ecolor

> Version: `0.38.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

egui sRGB/Linear RGBA/HSVA/Hex color & gamma blending math (Color32, Rgba, Hsva, HsvaGamma, HexColor, hexColor) — 1:1 port of crates.io/ecolor

## Install & Import

```bash
cap add ecolor
```

```cp
import { relativeLuminance } from "ecolor";
```

## Core Exported API

- `export class LinearRgb`
- `export class EncodedSrgb`
- `export fn relativeLuminance(c: Color32): f32;`
- `export fn contrastRatio(a: Color32, b: Color32): f32;`
- `export fn rgbaFromColor32(c: Color32): Rgba;`
- `export fn color32FromRgba(c: Rgba): Color32;`
- `export fn buildSrgbToLinearLut(): [256]f32;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`ecolor@0.38.0`) (https://github.com/emilk/egui), License: MIT OR Apache-2.0
