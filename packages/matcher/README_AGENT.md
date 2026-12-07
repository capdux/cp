# matcher@7.0.0 (Agent Quickref)

> Simple wildcard matching (pure CP 1:1 port of npm matcher). | License: MIT
> Import: `import { ... } from "matcher";` | Full types: `src/index.d.cp`

## Functions
- `export fn splitOnWildcards(alloc: std.mem.Allocator, pattern: &[]u8): ![][]u8;`
- `export fn matchesParts(input: &[]u8, parts: &[]&[]u8): bool;`
- `export fn normalizeCase(alloc: std.mem.Allocator, input: &[]u8, case_sensitive: bool): ![]u8;`
- `export fn matcher(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): ![]&[]u8;`
- `export fn isMatch(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): !bool;`
- `export fn isMatchOne(alloc: std.mem.Allocator, input: &[]u8, pattern: &[]u8, options: MatcherOptions): !bool;`
