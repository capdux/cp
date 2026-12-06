# @cap/oxc-resolver@11.25.0 (Agent Quickref)

> oxc_resolver native Rust C-ABI bindings (ESM/CJS/TypeScript/package.json exports module resolution) for CP | License: MIT
> Import: `import { ... } from "@cap/oxc-resolver";` | Full types: `src/index.d.cp`

## Functions
- `export fn version(): &[]u8;`
- `export fn resolve(alloc: std.mem.Allocator, dir: &[]u8, specifier: &[]u8): ![]u8;`
