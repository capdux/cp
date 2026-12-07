# assert@2.1.0 (Agent Quickref)

> The Node.js assert module and AssertionError with deep/strict equality, diff formatting, match, throws, and CallTracker | License: MIT
> Import: `import { ... } from "assert";` | Full types: `src/index.d.cp`

## Functions
- `export fn makeFailure(alloc: std.mem.Allocator, actual: Value, expected: Value, operator: &[]u8, msg: (&[]u8)?): !AssertResult;`
- `export fn ok(alloc: std.mem.Allocator, val: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn equal(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn notEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn strictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn notStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn deepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn notDeepEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn deepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn notDeepStrictEqual(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?): !AssertResult;`
- `export fn fail(alloc: std.mem.Allocator, msg: (&[]u8)?): !AssertResult;`
- `export fn failWith(alloc: std.mem.Allocator, actual: Value, expected: Value, msg: (&[]u8)?, operator: (&[]u8)?): !AssertResult;`
- `export fn ifError(alloc: std.mem.Allocator, val: Value): !AssertResult;`
- `export fn toLowerAscii(c: u8): u8;`
- `export fn charEq(a: u8, b: u8, case_insensitive: bool): bool;`
- `export fn isWordChar(c: u8): bool;`
- `export fn isDigitChar(c: u8): bool;`
- `export fn isSpaceChar(c: u8): bool;`
- `export fn matchClass(pat: &[]u8, pi: usize, ch: u8, ci: bool): TokenMatch;`
- `export fn atomEnd(pat: &[]u8, pi: usize): usize;`
- `export fn matchAtom(pat: &[]u8, pi: usize, ch: u8, ci: bool): bool;`
- `export fn matchHere(pat: &[]u8, pi: usize, text: &[]u8, ti: usize, ci: bool, depth: usize): bool;`
- `export fn regexpTest(re: RegExpVal, text: &[]u8): bool;`
- `export fn assertMatch(alloc: std.mem.Allocator, text: &[]u8, pattern: RegExpVal, msg: (&[]u8)?): !AssertResult;`
- *(+6 more in `src/index.d.cp`)*
