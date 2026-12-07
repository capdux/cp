# protobuf-support@3.7.2 (Agent Quickref)

> Supporting code for protobuf (lexer, tokenizer, text format escaping, JSON field naming, topological sort) in pure CP — 1:1 port of crates.io/protobuf-support | License: MIT
> Import: `import { ... } from "protobuf-support";` | Full types: `src/index.d.cp`

## Functions
- `export fn jsonName(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn escapeBytesTo(alloc: std.mem.Allocator, bytes: &[]u8, out: &mut std.ArrayList(u8)): !void;`
- `export fn quoteBytesTo(alloc: std.mem.Allocator, bytes: &[]u8, out: &mut std.ArrayList(u8)): !void;`
- `export fn escapeBytes(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn quoteBytes(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn topoContains(list: &[]&[]u8, needle: &[]u8): bool;`
- `export fn topoFindDeps(nodes: &[]TopoNode, key: &[]u8): &[]&[]u8;`
- `export fn topoVisit(alloc: std.mem.Allocator, nodes: &[]TopoNode, key: &[]u8, result: &mut std.ArrayList([]const u8), stack: &mut std.ArrayList([]const u8)): !void;`
- `export fn toposort(alloc: std.mem.Allocator, nodes: &[]TopoNode): ![]&[]u8;`
