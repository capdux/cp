# csso@5.0.5 (Agent Quickref)

> CSS minifier with structural optimizations: CSS AST parser/generator, color/number/dimension/shorthand replacement, specificity engine, and 8-pass restructuring | License: MIT
> Import: `import { ... } from "csso";` | Full types: `src/index.d.cp`

## Functions
- `export fn syntaxParse(alloc: std.mem.Allocator, source: &[]u8): !StyleSheet;`
- `export fn syntaxGenerate(alloc: std.mem.Allocator, sheet: StyleSheet): ![]u8;`
- `export fn compress(alloc: std.mem.Allocator, sheet: &mut StyleSheet, opts: MinifyOptions): !CleanStats;`
- `export fn minify(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;`
- `export fn minifyBlock(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;`
