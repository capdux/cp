# @cap/swc@1.0.0 (Agent Quickref)

> SWC (Speedy Web Compiler) native Rust C-ABI bindings & cap:task plugins for CP | License: Apache-2.0
> Import: `import { ... } from "@cap/swc";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SwcOutput;`
- `export fn swcTransformVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcMinifyVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn swcTransformPlugin(): TaskPlugin;`
- `export fn swcMinifyPlugin(): TaskPlugin;`
