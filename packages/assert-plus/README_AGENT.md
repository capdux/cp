# assert-plus@1.0.0 (Agent Quickref)

> Extra assertions on top of node's assert module | License: MIT
> Import: `import { ... } from "assert-plus";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TypeKind`

## Functions
- `export fn isHexDigit(c: u8): bool;`
- `export fn isUuid(s: &[]u8): bool;`
- `export fn capitalize(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn formatAssertionMessage(allocator: std.mem.Allocator, name: &[]u8, expected: &[]u8): ![]u8;`
- `export fn setExports(ndebug: bool): AssertPlus;`
- `export fn ok(arg: bool, msg: &[]u8): bool ! AssertError;`
- `export fn equal(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn notEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn strictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn notStrictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn fail(msg: &[]u8): bool ! AssertError;`
- `export fn assertBool(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn func(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn assertString(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn object(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn number(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn finite(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn buffer(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn array(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn stream(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn date(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn regexp(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn uuid(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalBool(arg: Value, msg: &[]u8): bool ! AssertError;`
- *(+35 more in `src/index.d.cp`)*
