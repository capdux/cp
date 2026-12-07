# jsdoc-type-pratt-parser@9.5.1 (Agent Quickref)

> Pratt parser for JSDoc, Closure, and TypeScript type expressions with AST traversal and stringification | License: MIT
> Import: `import { ... } from "jsdoc-type-pratt-parser";` | Full types: `src/index.d.cp`

## Functions
- `export fn parse(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn tryParse(allocator: std.mem.Allocator, expression: &[]u8, modes: &[]ParseMode): !ParseResult;`
- `export fn tryParseDefault(allocator: std.mem.Allocator, expression: &[]u8): !ParseResult;`
- `export fn parseName(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn parseNamePath(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
