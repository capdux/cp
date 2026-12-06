# @cap/rolldown@1.0.0 (Agent Quickref)

> Rolldown native Rust ES/CJS bundler C-ABI bindings for CP (zero Node.js required) | License: MIT
> Import: `import { ... } from "@cap/rolldown";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn bundle(alloc: std.mem.Allocator, config_json: &[]u8): ![]u8;`
- `export fn bundleEntry(alloc: std.mem.Allocator, cwd: &[]u8, input: &[]u8, out_dir: &[]u8, minify: bool): ![]u8;`
