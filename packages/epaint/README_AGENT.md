# epaint@0.38.0 (Agent Quickref)

> Minimal 2D graphics library for turning 2D shapes and text into textured triangles (Mesh, Shape, Tessellator, Fonts, Galley, TextureAtlas, TextureManager, CornerRadius, Margin, Stroke, Shadow) — 1:1 port of crates.io/epaint | License: MIT OR Apache-2.0
> Import: `import { ... } from "epaint";` | Full types: `src/index.d.cp`

## Functions
- `export fn tessellateShapes(alloc: std.mem.Allocator, pixels_per_point: f32, options: TessellationOptions, font_tex_size: [2]usize, prepared_discs: &[]PreparedDisc, shapes: &[]ClippedShape): !std.ArrayListUnmanaged(ClippedPrimitive);`
- `export fn freeClippedPrimitives(alloc: std.mem.Allocator, prims: *std.ArrayListUnmanaged(ClippedPrimitive)!);`
