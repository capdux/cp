# @cap/syntect@1.0.0 (Agent Quickref)

> syntect native Rust TextMate syntax highlighting engine C-ABI bindings for CP | License: MIT
> Import: `import { ... } from "@cap/syntect";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error SyntectError { HighlightFailed, OutOfMemory }`

## Functions
- `export fn version(): &[]u8;`
- `export fn highlightHtml(alloc: std.mem.Allocator, code: &[]u8, ext: &[]u8, theme: &[]u8): ![]u8;`
- `export fn listThemes(alloc: std.mem.Allocator): ![]u8;`
