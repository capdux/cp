[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# epaint

> Version: `0.38.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minimal 2D graphics library for turning 2D shapes and text into textured triangles (Mesh, Shape, Tessellator, Fonts, Galley, TextureAtlas, TextureManager, CornerRadius, Margin, Stroke, Shadow) — 1:1 port of crates.io/epaint

## Install & Import

```bash
cap add epaint
```

```cp
import { tessellateShapes } from "epaint";
```

## Core Exported API

- `export fn tessellateShapes(alloc: std.mem.Allocator, pixels_per_point: f32, options: TessellationOptions, font_tex_size: [2]usize, prepared_discs: &[]PreparedDisc, shapes: &[]ClippedShape): !std.ArrayListUnmanaged(ClippedPrimitive);`
- `export fn freeClippedPrimitives(alloc: std.mem.Allocator, prims: *std.ArrayListUnmanaged(ClippedPrimitive)!);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`epaint@0.38.0`) (https://github.com/emilk/egui/tree/main/crates/epaint), License: MIT OR Apache-2.0
