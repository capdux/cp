# forwarded-parse@2.2.0 (Agent Quickref)

> Parse the HTTP Forwarded header field (RFC 7239) | License: MIT
> Import: `import { ... } from "forwarded-parse";` | Full types: `src/index.d.cp`

## Functions
- `export fn isDelimiter(code: u8): bool;`
- `export fn isTokenChar(code: u8): bool;`
- `export fn isPrint(code: u8): bool;`
- `export fn isExtended(code: u8): bool;`
- `export fn decode(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn unexpectedCharacterMessage(allocator: std.mem.Allocator, header: &[]u8, position: usize): ![]u8;`
- `export fn toLowerAscii(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn parseDetailed(allocator: std.mem.Allocator, header: &[]u8): !ParseResult;`
- `export fn parse(allocator: std.mem.Allocator, header: &[]u8): ForwardedList ! ParseErr;`
