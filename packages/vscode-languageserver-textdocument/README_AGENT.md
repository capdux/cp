# vscode-languageserver-textdocument@1.0.16 (Agent Quickref)

> A simple text document implementation for LSP servers (npm vscode-languageserver-textdocument@1.0.16 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "vscode-languageserver-textdocument";` | Full types: `src/index.d.cp`

## Functions
- `export fn isEOL(ch: u8): bool;`
- `export fn getWellformedRange(range: Range): Range;`
- `export fn getWellformedEdit(text_edit: TextEdit): TextEdit;`
- `export fn computeLineOffsets(allocator: std.mem.Allocator, text: &[]u8, is_at_line_start: bool, text_offset: usize): !std.ArrayListUnmanaged(usize);`
- `export fn compareTextEdits(a: TextEdit, b: TextEdit): i64;`
- `export fn mergeSortEdits(allocator: std.mem.Allocator, data: []TextEdit): !void;`
