# ansi-html-community@0.0.8 (Agent Quickref)

> An elegant lib that converts ANSI escape coded text to HTML | License: Apache-2.0
> Import: `import { ... } from "ansi-html-community";` | Full types: `src/index.d.cp`

## Functions
- `export fn containsSeq(items: &[]string, seq: string): bool;`
- `export fn isOpenSeq(seq: string): bool;`
- `export fn ansiHtml(alloc: std.mem.Allocator, text: string): ![]u8;`
