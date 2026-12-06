# @cap/biome@1.0.0 (Agent Quickref)

> Biome native Rust JS/TS/JSX/TSX/JSON formatter C-ABI bindings & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/biome";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn formatJs(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8): ![]u8;`
- `export fn formatJson(alloc: std.mem.Allocator, code: &[]u8): ![]u8;`
- `export fn isJsLikeExt(ext: &[]u8): bool;`
- `export fn biomeFormatVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn biomeFormatPlugin(): TaskPlugin;`
