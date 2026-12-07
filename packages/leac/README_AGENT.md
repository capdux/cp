# leac@0.7.0 (Agent Quickref)

> Lexer / tokenizer — 1:1 port of npm/leac | License: MIT
> Import: `import { ... } from "leac";` | Full types: `src/index.d.cp`

## Functions
- `export fn escapeRegExp(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- `export fn toLowerAscii(c: u8): u8;`
- `export fn eqChar(a: u8, b: u8, ci: bool): bool;`
- `export fn isSpaceChar(c: u8): bool;`
- `export fn isWordChar(c: u8): bool;`
- `export fn isDigitChar(c: u8): bool;`
- `export fn matchEscapeClass(esc: u8, c: u8, ci: bool): bool;`
- `export fn matchSingleAtom(pat: &[]u8, pidx: usize, ch: u8, ci: bool): usize?;`
- `export fn atomEnd(pat: &[]u8, pidx: usize): usize;`
- `export fn parseQuantifier(pat: &[]u8, qidx: usize): Quant;`
- `export fn matchSeq(pat: &[]u8, pidx: usize, input: &[]u8, pos: usize, ci: bool): usize?;`
- `export fn matchStickyPattern(pattern: &[]u8, input: &[]u8, offset: usize, case_insensitive: bool): usize;`
- `export fn applyReplaceTemplate(allocator: std.mem.Allocator, matched: &[]u8, template: &[]u8): []u8 ! AnyErr;`
- `export fn hasFlag(flags: &[]u8, target: u8): bool;`
- `export fn createLexer(rules: &[]Rule, state: &[]u8, options: Options): Lexer ! AnyErr;`
- `export fn createLexerWithOptions(rules: &[]Rule, options: Options): Lexer ! AnyErr;`
