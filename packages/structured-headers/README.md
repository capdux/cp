[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# structured-headers

> Version: `2.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

RFC 8941 / RFC 9651 HTTP Structured Field Values parser and serializer

## Install & Import

```bash
cap add structured-headers
```

```cp
import { isAscii } from "structured-headers";
```

## Core Exported API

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
- `export fn serializeBareItem(alloc: std.mem.Allocator, item: BareItem): ![]u8;`
- `export fn serializeParameters(alloc: std.mem.Allocator, params: Parameters): ![]u8;`
- `export fn serializeItem(alloc: std.mem.Allocator, item: Item): ![]u8;`
- `export fn serializeInnerList(alloc: std.mem.Allocator, inner: InnerList): ![]u8;`
- `export fn serializeList(alloc: std.mem.Allocator, list: List): ![]u8;`
- `export fn serializeDictionary(alloc: std.mem.Allocator, dict: Dictionary): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`structured-headers@2.1.1`) (https://github.com/evert/structured-header), License: MIT
