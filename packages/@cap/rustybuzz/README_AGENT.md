# @cap/rustybuzz@1.0.0 (Agent Quickref)

> rustybuzz native Rust HarfBuzz-compatible OpenType text shaping engine C-ABI bindings for CP | License: MIT
> Import: `import { ... } from "@cap/rustybuzz";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error RustybuzzError { ShapeFailed, OutOfMemory }`
- `export class ShapeMetrics`

## Functions
- `export fn version(): &[]u8;`
- `export fn shapeTsv(alloc: std.mem.Allocator, font_data: &[]u8, face_index: u32, text: &[]u8): ![]u8;`
- `export fn measure(font_data: &[]u8, face_index: u32, text: &[]u8): !ShapeMetrics;`
