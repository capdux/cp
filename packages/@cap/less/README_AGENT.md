# @cap/less@0.13.0 (Agent Quickref)

> Less 4.x native Rust compiler (undercoat) C-ABI bindings & cap:task plugin for CP (zero Node.js) | License: MIT
> Import: `import { ... } from "@cap/less";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LessOutput;`
- `export fn lessVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lessPlugin(): TaskPlugin;`
