# @cap/sass@0.13.0 (Agent Quickref)

> Sass/SCSS native Rust compiler (undercoat / Dart Sass 1.93.2 + SourceMap v3) C-ABI bindings & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/sass";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn compileFile(alloc: std.mem.Allocator, path: &[]u8, opts_json: &[]u8): !SassOutput;`
- `export fn sassVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn sassPlugin(): TaskPlugin;`
