# structured-headers@2.1.1 (Agent Quickref)

> RFC 8941 / RFC 9651 HTTP Structured Field Values parser and serializer | License: MIT
> Import: `import { ... } from "structured-headers";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error ParseError { UnexpectedEndOfInput, UnexpectedCharacter, TrailingComma, TrailingCharacters, InvalidInteger, InvalidDecimal, IntegerOverflow, DecimalOverflow, InvalidString, InvalidEscape, InvalidDisplayString, InvalidUtf8, InvalidToken, InvalidByteSequence, InvalidBoolean, InvalidDate, InvalidKey, UnterminatedInnerList, ExpectedInnerListSeparator }`
- `export error SerializeError { IntegerOutOfRange, DecimalOutOfRange, NonAsciiString, InvalidToken, InvalidKey }`
- `export class Param`
- `export class Parameters`
- `export class Item`
- `export class InnerList`
- `export class List`
- `export class DictEntry`
- `export class Dictionary`
- `export class Parser`

## Functions
- `export fn isAscii(str: &[]u8): bool;`
- `export fn isDigit(c: u8): bool;`
- `export fn isTokenFirst(c: u8): bool;`
- `export fn isTokenChar(c: u8): bool;`
- `export fn isValidTokenStr(str: &[]u8): bool;`
- `export fn isKeyFirst(c: u8): bool;`
- `export fn isKeyChar(c: u8): bool;`
- `export fn isValidKeyStr(str: &[]u8): bool;`
- `export fn isBase64Char(c: u8): bool;`
- `export fn lowerHexVal(c: u8): u8?;`
- `export fn encodeBase64(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn decodeBase64(alloc: std.mem.Allocator, b64: &[]u8): ![]u8;`
- `export fn parseDictionary(alloc: std.mem.Allocator, input: &[]u8): !Dictionary;`
- `export fn parseList(alloc: std.mem.Allocator, input: &[]u8): !List;`
- `export fn parseItem(alloc: std.mem.Allocator, input: &[]u8): !Item;`
- `export fn serializeKey(alloc: std.mem.Allocator, key: &[]u8): ![]u8;`
- `export fn serializeInteger(alloc: std.mem.Allocator, val: i64): ![]u8;`
- `export fn serializeDecimal(alloc: std.mem.Allocator, val: f64): ![]u8;`
- `export fn serializeString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn serializeDisplayString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn serializeBoolean(alloc: std.mem.Allocator, v: bool): ![]u8;`
- `export fn serializeByteSequence(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn serializeToken(alloc: std.mem.Allocator, tok: &[]u8): ![]u8;`
- `export fn serializeDate(alloc: std.mem.Allocator, secs: i64): ![]u8;`
- *(+6 more in `src/index.d.cp`)*
