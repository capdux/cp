# @cap/usvg@1.0.0 (Agent Quickref)

> usvg native Rust SVG parser & simplifier C-ABI bindings for CP | License: Apache-2.0 OR MIT
> Import: `import { ... } from "@cap/usvg";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error UsvgError { ParseFailed, OutOfMemory }`
- `export class SvgSize`

## Functions
- `export fn version(): &[]u8;`
- `export fn simplify(alloc: std.mem.Allocator, svg: &[]u8): ![]u8;`
- `export fn getSize(svg: &[]u8): !SvgSize;`
