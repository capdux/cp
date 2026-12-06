# @cap/rspack@1.0.0 (Agent Quickref)

> Rspack native Rust bundler C-ABI bindings & cap:task integration for CP (zero Node.js required) | License: MIT
> Import: `import { ... } from "@cap/rspack";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn build(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, context_dir: &[]u8, entry: &[]u8, out_dir: &[]u8, out_filename: &[]u8, sourcemap: bool): ![]u8;`
