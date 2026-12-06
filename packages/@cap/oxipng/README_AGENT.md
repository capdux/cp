# @cap/oxipng@1.0.0 (Agent Quickref)

> oxipng native Rust C-ABI bindings (lossless PNG optimizer) & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/oxipng";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn optimize(alloc: std.mem.Allocator, png_bytes: &[]u8, level: u8): ![]u8;`
- `export fn oxipngVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxipngPlugin(): TaskPlugin;`
