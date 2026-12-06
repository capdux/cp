# js-cookie@3.0.8 (Agent Quickref)

> RFC 6265 cookie parser, serializer, and jar with attributes & percent-encoding converter — 1:1 port of npm/js-cookie | License: MIT
> Import: `import { ... } from "js-cookie";` | Full types: `src/index.d.cp`

## Functions
- `export fn hexVal(ch: u8): u8?;`
- `export fn isUnreservedUriComponent(ch: u8): bool;`
- `export fn encodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeURIComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodePercentSequences(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn defaultConverterRead(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn defaultConverterWrite(allocator: std.mem.Allocator, value: &[]u8, _name: &[]u8): ![]u8;`
- `export fn encodeCookieName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn formatUtcDate(allocator: std.mem.Allocator, unix_ms: i64): ![]u8;`
- `export fn beforeSemicolon(val: &[]u8): &[]u8;`
- `export fn freeCookieEntries(allocator: std.mem.Allocator, entries: []CookieEntry);`
