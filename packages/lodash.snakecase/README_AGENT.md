# lodash.snakecase@4.1.1 (Agent Quickref)

> The lodash method _.snakeCase exported as a module | License: MIT
> Import: `import { ... } from "lodash.snakecase";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CharClass`

## Functions
- `export fn isComboMark(cp: u32): bool;`
- `export fn isApostrophe(cp: u32): bool;`
- `export fn isUnicodeSpace(cp: u32): bool;`
- `export fn isBreakCodepoint(cp: u32): bool;`
- `export fn isUpperCodepoint(cp: u32): bool;`
- `export fn isLowerCodepoint(cp: u32): bool;`
- `export fn isEmojiCodepoint(cp: u32): bool;`
- `export fn isEmojiExtend(cp: u32): bool;`
- `export fn classifyCodepoint(cp: u32): CharClass;`
- `export fn deburrLetter(cp: u32): (&[]u8)?;`
- `export fn deburr(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn stripApostrophes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hasUnicodeWord(input: &[]u8): bool;`
- `export fn asciiWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn tokenizeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]CpToken;`
- `export fn unicodeWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn words(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn snakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn snakeCaseOptional(allocator: std.mem.Allocator, input: (&[]u8)?): ![]u8;`
