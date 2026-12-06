# @cap/mdx@1.0.0 (Agent Quickref)

> mdxjs-rs native Rust C-ABI bindings (MDX to JSX/JS compiler) & cap:task plugin for CP | License: MIT
> Import: `import { ... } from "@cap/mdx";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: &[]u8, opts_json: &[]u8): !MdxOutput;`
- `export fn mdxVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn mdxPlugin(): TaskPlugin;`
