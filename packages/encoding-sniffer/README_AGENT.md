# encoding-sniffer@1.0.2 (Agent Quickref)

> Implementation of the HTML encoding sniffer algorithm (WHATWG), with stream support. | License: MIT
> Import: `import { ... } from "encoding-sniffer";` | Full types: `src/index.d.cp`

## Functions
- `export fn isSpaceCharacter(c: u8): bool;`
- `export fn isEndOfUnquotedAttributeValue(c: u8): bool;`
- `export fn isAsciiAlpha(c: u8): bool;`
- `export fn isQuote(c: u8): bool;`
- `export fn toLowerAsciiByte(c: u8): u8;`
- `export fn labelToName(raw_label: &[]u8): (&[]u8)?;`
- `export fn getEncoding(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): &[]u8;`
- `export fn appendCodepointUtf8(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn decodeBuffer(alloc: std.mem.Allocator, buffer: &[]u8, options: SnifferOptions): ![]u8;`
