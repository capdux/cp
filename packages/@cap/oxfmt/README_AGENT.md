# @cap/oxfmt@0.81.0 (Agent Quickref)

> Official Oxc Formatter (oxfmt / oxc_formatter) native Rust C-ABI bindings & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/oxfmt";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn format(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn check(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !bool;`
- `export fn oxfmtVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxfmtPlugin(): TaskPlugin;`
