[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# ecolor

> 版本：`0.38.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

egui sRGB/Linear RGBA/HSVA/Hex color & gamma blending math (Color32, Rgba, Hsva, HsvaGamma, HexColor, hexColor) — 1:1 port of crates.io/ecolor

## 安装与导入

```bash
cap add ecolor
```

```cp
import { relativeLuminance } from "ecolor";
```

## 核心导出 API

- `export fn relativeLuminance(c: Color32): f32;`
- `export fn contrastRatio(a: Color32, b: Color32): f32;`
- `export fn rgbaFromColor32(c: Color32): Rgba;`
- `export fn color32FromRgba(c: Rgba): Color32;`
- `export fn buildSrgbToLinearLut(): [256]f32;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`ecolor@0.38.0`)，许可证：MIT OR Apache-2.0
