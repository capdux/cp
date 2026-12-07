# named-placeholders@1.1.6 (Agent Quickref)

> Compile named SQL placeholders (:name) to positional (?) or numbered ($1) parameters | License: MIT
> Import: `import { ... } from "named-placeholders";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAlpha(c: u8): bool;`
- `export fn isDigit(c: u8): bool;`
- `export fn findNextParam(query: &[]u8, start_pos: usize): ParamMatch?;`
- `export fn parse(alloc: std.mem.Allocator, query: &[]u8): !ParseResult;`
- `export fn noTrailingColon(s: &[]u8): &[]u8;`
- `export fn joinTree(alloc: std.mem.Allocator, parsed: ParseResult, placeholder: &[]u8): !&[]u8;`
- `export fn lookupParam(params: &[]Param, key: &[]u8): &[]u8;`
- `export fn toArrayParams(alloc: std.mem.Allocator, sql: &[]u8, tokens: &[]&[]u8, params: (&[]Param)?): !CompileResult;`
- `export fn toNumbered(alloc: std.mem.Allocator, query: &[]u8, params: &[]Param): !CompileResult;`
