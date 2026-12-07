# parseley@0.13.1 (Agent Quickref)

> CSS selectors parser, serializer, normalizer, and specificity comparator — 1:1 port of npm/parseley | License: MIT
> Import: `import { ... } from "parseley";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum AttrMatcher`
- `export enum AttrModifier`
- `export enum CombinatorKind`
- `export enum NormalizeMode`
- `export enum TokKind`

## Functions
- `export fn sumSpec(a: Specificity, b: Specificity): Specificity;`
- `export fn maxSpec(a: Specificity, b: Specificity): Specificity;`
- `export fn compareSpecificity(a: Specificity, b: Specificity): i8;`
- `export fn compareSelectors(a: SimpleSelector, b: SimpleSelector): i8;`
- `export fn compareCompoundSelectors(a: CompoundSelector, b: CompoundSelector): i8;`
- `export fn isCssWs(c: u8): bool;`
- `export fn isHexDigit(c: u8): bool;`
- `export fn hexVal(c: u8): u32;`
- `export fn isNonAscii(c: u8): bool;`
- `export fn matchUnicodeEscape(s: &[]u8, pos: usize): usize;`
- `export fn matchSimpleEscape(s: &[]u8, pos: usize): usize;`
- `export fn matchNmStart(s: &[]u8, pos: usize): usize;`
- `export fn matchNmChar(s: &[]u8, pos: usize): usize;`
- `export fn matchIdent(s: &[]u8, pos: usize): usize;`
- `export fn matchHash(s: &[]u8, pos: usize): usize;`
- `export fn matchQuotedString(s: &[]u8, pos: usize, quote: u8): usize;`
- `export fn tokenizeSelector(allocator: std.mem.Allocator, input: &[]u8): []CssToken ! AnyErr;`
- `export fn unescapeCss(allocator: std.mem.Allocator, escaped: &[]u8): []u8 ! AnyErr;`
- `export fn prettyPrintPosition(allocator: std.mem.Allocator, str: &[]u8, offset: usize, len: usize): []u8 ! AnyErr;`
- `export fn parse(allocator: std.mem.Allocator, str: &[]u8): ListSelector ! AnyErr;`
- `export fn parse1(allocator: std.mem.Allocator, str: &[]u8): CompoundSelector ! AnyErr;`
- `export fn appendCodePointEscape(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), byte_val: u8): usize ! AnyErr;`
- `export fn serIdent(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- `export fn serStr(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- *(+16 more in `src/index.d.cp`)*
