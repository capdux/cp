# compare-versions@6.1.1 (Agent Quickref)

> Compare semver version strings to find greater, equal or lesser (npm compare-versions@6.1.1 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "compare-versions";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CompareOperator`

## Functions
- `export fn parseCompareOperator(op: &[]u8): !CompareOperator;`
- `export fn isAsciiDigit(c: u8): bool;`
- `export fn isAsciiAlpha(c: u8): bool;`
- `export fn isIdentChar(c: u8): bool;`
- `export fn isPrefixChar(c: u8): bool;`
- `export fn isWildcardChar(c: u8): bool;`
- `export fn isWildcard(s: &[]u8): bool;`
- `export fn parseIdentList(s: &[]u8, start: usize): usize?;`
- `export fn parseNumOrWildcard(s: &[]u8, start: usize): usize?;`
- `export fn matchSemver(version: &[]u8): ParsedSemver?;`
- `export fn validateAndParse(version: &[]u8): !ParsedSemver;`
- `export fn tryParseJsInt(v: &[]u8): i64?;`
- `export fn compareLex(a: &[]u8, b: &[]u8): i8;`
- `export fn compareStrings(a: &[]u8, b: &[]u8): i8;`
- `export fn compareSegments(a: &[]&[]u8, b: &[]&[]u8): i8;`
- `export fn comparePrereleaseStrings(p1: &[]u8, p2: &[]u8): i8;`
- `export fn compareVersions(v1: &[]u8, v2: &[]u8): !i8;`
- `export fn compare(v1: &[]u8, v2: &[]u8, operator: &[]u8): !bool;`
- `export fn compareOp(v1: &[]u8, v2: &[]u8, operator: CompareOperator): !bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isRangeOpChar(c: u8): bool;`
- `export fn isCmpOpChar(c: u8): bool;`
- `export fn cleanRangeWhitespace(allocator: std.mem.Allocator, range: &[]u8): ![]u8;`
- `export fn satisfies(allocator: std.mem.Allocator, version: &[]u8, range: &[]u8): !bool;`
- *(+4 more in `src/index.d.cp`)*
