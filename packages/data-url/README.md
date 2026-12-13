[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# data-url

> Version: `0.3.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Processing of data: URLs according to WHATWG Fetch Standard with MIME parsing and forgiving base64 decoding in pure CP (ported 1:1 from Rust data-url 0.3.2)

## Install & Import

```bash
cap add data-url
```

```cp
import { sliceEq } from "data-url";
```

## Core Exported API

- `export enum InvalidBase64Kind`
- `export class InvalidBase64`
- `export class Base64Decoder`
- `export class Split2Result`
- `export class MimeParam`
- `export class Mime`
- `export enum DataUrlErrorKind`
- `export class FragmentIdentifier`
- `export class DecodedDataUrl`
- `export class DataUrl`
- `export class SlicePair`
- `export class ParsedHeader`
- `export fn sliceEq(a: &[]u8, b: &[]u8): bool;`
- `export fn toAsciiLowerByte(b: u8): u8;`
- `export fn eqIgnoreAsciiCaseByte(a: u8, b: u8): bool;`
- `export fn toAsciiLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn hexDigitValue(b: u8): u8?;`
- `export fn percentEncodeByte(allocator: std.mem.Allocator, byte: u8, out: &mut std.ArrayListUnmanaged(u8)): !void;`
- `export fn forgivingBase64DecodeToVec(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Base64Error;`
- `export fn isHttpWhitespace(b: u8): bool;`
- `export fn onlyHttpTokenCodePoints(s: &[]u8): bool;`
- `export fn validMimeValue(s: &[]u8): bool;`
- `export fn trimStartHttpWhitespace(s: &[]u8): &[]u8;`
- `export fn trimEndHttpWhitespace(s: &[]u8): &[]u8;`
- `export fn trimHttpWhitespace(s: &[]u8): &[]u8;`
- `export fn split2(s: &[]u8, sep: u8): Split2Result;`
- `export fn containsParam(params: &[]MimeParam, name_lower: &[]u8): bool;`
- `export fn parseMimeParameters(allocator: std.mem.Allocator, input: &[]u8, params: &mut std.ArrayListUnmanaged(MimeParam)): !void;`
- `export fn dataUrlErrorMessage(kind: DataUrlErrorKind): &[]u8;`
- `export fn pretendParseDataUrl(input: &[]u8): (&[]u8)?;`
- `export fn findCommaBeforeFragment(after_colon: &[]u8): SlicePair?;`
- `export fn removeBase64Suffix(s: &[]u8): (&[]u8)?;`
- `export fn parseHeader(allocator: std.mem.Allocator, from_colon_to_comma: &[]u8): !ParsedHeader;`
- `export fn decodeWithoutBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: &[]u8): !DecodedDataUrl;`
- `export fn decodeWithBase64(allocator: std.mem.Allocator, encoded_body_plus_fragment: &[]u8): DecodedDataUrl ! Base64Error;`
