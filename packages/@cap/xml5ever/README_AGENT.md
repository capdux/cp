# @cap/xml5ever@1.0.0 (Agent Quickref)

> xml5ever native Rust Servo XML5 streaming parser C-ABI bindings for CP | License: MIT OR Apache-2.0
> Import: `import { ... } from "@cap/xml5ever";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error Xml5everError { ParseFailed, OutOfMemory }`

## Functions
- `export fn version(): &[]u8;`
- `export fn tokenize(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`
- `export fn extractText(alloc: std.mem.Allocator, xml: &[]u8): ![]u8;`
