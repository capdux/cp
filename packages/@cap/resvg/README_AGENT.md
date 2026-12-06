# @cap/resvg@1.0.0 (Agent Quickref)

> resvg native Rust C-ABI bindings (SVG-to-PNG renderer) & cap:task plugin for CP | License: MPL-2.0
> Import: `import { ... } from "@cap/resvg";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn renderPng(alloc: std.mem.Allocator, svg: &[]u8, width: u32, height: u32): ![]u8;`
- `export fn svgToPngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn svgToPngPlugin(): TaskPlugin;`
