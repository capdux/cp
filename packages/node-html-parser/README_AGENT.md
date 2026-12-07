# node-html-parser@9.0.15 (Agent Quickref)

> A very fast HTML parser, generating a simplified DOM, with basic element query support | License: MIT
> Import: `import { ... } from "node-html-parser";` | Full types: `src/index.d.cp`

## Functions
- `export fn findTagEnd(data: &[]u8, start: usize): usize?;`
- `export fn findClosingTag(data: &[]u8, tag: &[]u8, start_pos: usize): usize?;`
- `export fn reparentChildren(arena: std.mem.Allocator, source: &mut Node, parent: &mut Node): !void;`
- `export fn baseParse(arena: std.mem.Allocator, data: &[]u8, options: ParseOptions, out_stack: &mut std.ArrayListUnmanaged(*Node)): !&mut Node;`
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParsedDocument;`
- `export fn valid(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !bool;`
