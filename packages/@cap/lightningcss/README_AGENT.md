# @cap/lightningcss@1.0.0 (Agent Quickref)

> LightningCSS native Rust C-ABI bindings (CSS parser, transformer, bundler, minifier) & cap:task plugin for CP | License: MPL-2.0
> Import: `import { ... } from "@cap/lightningcss";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn transform(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn bundle(alloc: std.mem.Allocator, entry_path: &[]u8, opts_json: &[]u8): !CssOutput;`
- `export fn lightningCssVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn lightningCssPlugin(): TaskPlugin;`
