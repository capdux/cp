# find-my-way@9.10.2 (Agent Quickref)

> Fastify radix-tree HTTP router supporting static, parametric, optional, multi-parametric, pattern, wildcard, and constrained routes | License: MIT
> Import: `import { ... } from "find-my-way";` | Full types: `src/index.d.cp`

## Functions
- `export fn commonPrefixLen(a: &[]u8, b: &[]u8): usize;`
- `export fn isParamNameChar(c: u8): bool;`
- `export fn parseParametricSegment(alloc: std.mem.Allocator, seg: &[]u8): !ParsedParamSegment;`
- `export fn insertStaticChunk(alloc: std.mem.Allocator, parent: &mut Node, chunk: &[]u8): !&mut Node;`
- `export fn lowercaseStaticPortions(alloc: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn removeRouteInTree(node: &mut Node, path: &[]u8, constraints: &[]ConstraintPair, constrainer: &Constrainer, removed_any: &mut bool): !void;`
