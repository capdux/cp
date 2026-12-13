# htmlescape@0.3.1 (Agent Quickref)

> HTML entity encoding (minimal & attribute) and decoding (252 named + decimal/hex entities) — 1:1 pure CP port of crates.io/htmlescape | License: Apache-2.0 OR MIT OR MPL-2.0
> Import: `import { ... } from "htmlescape";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DecodeErrKind`
- `export class DecodeErr`
- `export class DecodeOutcome`
- `export class NamedEntity`
- `export error CharsError { NotUtf8 }`
- `export class Chars`

## Functions
- `export fn encodeMinimalW(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;`
- `export fn encodeMinimal(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn encodeAttributeW(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): !void;`
- `export fn encodeAttribute(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn decodeHtmlRw(s: &[]u8, writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): DecodeErr?;`
- `export fn decodeHtml(allocator: std.mem.Allocator, s: &[]u8): DecodeOutcome;`
- `export fn lookupMinimalEntity(c: u21): (&[]u8)?;`
- `export fn lookupNamedEntity(entity: &[]u8): u21?;`
- `export fn encodeCharUtf8(c: u21, buf: &mut [4]u8): usize;`
- `export fn writeChar(writer: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, c: u21): !void;`
- `export fn utf8CharBytes(first: u8): usize;`
- `export fn chars(bytes: &[]u8): Chars;`
