[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# epaint

> 版本：`0.38.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minimal 2D graphics library for turning 2D shapes and text into textured triangles (Mesh, Shape, Tessellator, Fonts, Galley, TextureAtlas, TextureManager, CornerRadius, Margin, Stroke, Shadow) — 1:1 port of crates.io/epaint

## 安装与导入

```bash
cap add epaint
```

```cp
import { tessellateShapes } from "epaint";
```

## 核心导出 API

- `export fn tessellateShapes(alloc: std.mem.Allocator, pixels_per_point: f32, options: TessellationOptions, font_tex_size: [2]usize, prepared_discs: &[]PreparedDisc, shapes: &[]ClippedShape): !std.ArrayListUnmanaged(ClippedPrimitive);`
- `export fn freeClippedPrimitives(alloc: std.mem.Allocator, prims: *std.ArrayListUnmanaged(ClippedPrimitive)!);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`epaint@0.38.0`)，许可证：MIT OR Apache-2.0
