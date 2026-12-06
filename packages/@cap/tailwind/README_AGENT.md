# @cap/tailwind@4.3.5 (Agent Quickref)

> Tailwind CSS v4 (native Rust compiler + tailwindcss-oxide scanner + lightningcss optimizer) C-ABI bindings & cap:task plugin for CP | License: Apache-2.0
> Import: `import { ... } from "@cap/tailwind";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, css: &[]u8, candidates: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn scanAndCompile(alloc: std.mem.Allocator, css: &[]u8, scan_dir: &[]u8, opts_json: &[]u8): ![]u8;`
- `export fn tailwindVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn tailwindPlugin(): TaskPlugin;`
