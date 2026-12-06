# @cap/minify-html@0.18.1 (Agent Quickref)

> minify-html native Rust C-ABI bindings (HTML + inline JS/CSS minifier) & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/minify-html";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn minify(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn minifyHtmlVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn minifyHtmlPlugin(): TaskPlugin;`
