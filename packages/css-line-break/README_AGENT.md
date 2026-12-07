# css-line-break@2.1.0 (Agent Quickref)

> CSS Text Level 3 and UAX #14 Unicode Line Breaking Algorithm iterator | License: MIT
> Import: `import { ... } from "css-line-break";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum BreakDecision`
- `export enum LineBreakStyle`
- `export enum WordBreakStyle`

## Functions
- `export fn isAlphabetic(c: u8): bool;`
- `export fn isHardLineBreak(c: u8): bool;`
- `export fn isSpace(c: u8): bool;`
- `export fn isPrefixPostfix(c: u8): bool;`
- `export fn isLineBreak(c: u8): bool;`
- `export fn isKoreanSyllableBlock(c: u8): bool;`
- `export fn isHyphen(c: u8): bool;`
- `export fn isEastAsianOp(cp: u32): bool;`
- `export fn codePointsToCharacterClasses(allocator: std.mem.Allocator, codePoints: &[]u32, lineBreak: LineBreakStyle): !CharacterClasses;`
- `export fn matchesPair(c: u8, a1: u8, a2: u8): bool;`
- `export fn isAdjacentWithSpaceIgnored(a1: u8, a2: u8, b: u8, currentIndex: usize, classTypes: &[]u8): bool;`
- `export fn previousNonSpaceClassType(currentIndex: usize, classTypes: &[]u8): u8;`
- `export fn evalLineBreakAtIndex(codePoints: &[]u32, classTypes: &[]u8, indices: &[]usize, index: usize, forbiddenBreaks: (&[]bool)?): BreakDecision;`
- `export fn lineBreakAtIndex(allocator: std.mem.Allocator, codePoints: &[]u32, index: usize): !BreakDecision;`
- `export fn cssFormattedClasses(allocator: std.mem.Allocator, codePoints: &[]u32, options: Options): !CssClasses;`
- `export fn inlineBreakOpportunities(allocator: std.mem.Allocator, str: &[]u8, options: Options): ![]u8;`
