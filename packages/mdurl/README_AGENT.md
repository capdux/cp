# mdurl@2.1.0 (Agent Quickref)

> URL utilities for markdown-it: percent encode, decode, parse, and format (npm mdurl 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "mdurl";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAsciiAlphaNum(ch: u8): bool;`
- `export fn isHexDigit(ch: u8): bool;`
- `export fn hexVal(ch: u8): u8;`
- `export fn toLowerAscii(ch: u8): u8;`
- `export fn isWhitespace(ch: u8): bool;`
- `export fn isProtoChar(ch: u8): bool;`
- `export fn isHostnamePartChar(ch: u8): bool;`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn indexOfByte(haystack: &[]u8, needle: u8): usize?;`
- `export fn lastIndexOfByteUpTo(haystack: &[]u8, needle: u8, limit_inclusive: usize): usize?;`
- `export fn trimAsciiWhitespace(input: &[]u8): &[]u8;`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn appendPercentByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;`
- `export fn buildEncodeAllowTable(exclude: &[]u8): [128]bool;`
- `export fn encodeWith(allocator: std.mem.Allocator, input: &[]u8, exclude: &[]u8, keep_escaped: bool): ![]u8;`
- `export fn encode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn buildDecodeExcludeTable(exclude: &[]u8): [128]bool;`
- `export fn parseHexByte(hi: u8, lo: u8): u8;`
- `export fn decodeWith(allocator: std.mem.Allocator, input: &[]u8, exclude: &[]u8): ![]u8;`
- `export fn decode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn isHostlessProtocol(proto: &[]u8): bool;`
- `export fn isSlashedProtocol(proto: &[]u8): bool;`
- `export fn isSlashedProtocolIgnoreCase(proto: &[]u8): bool;`
- `export fn matchProtocol(rest: &[]u8): usize?;`
- *(+7 more in `src/index.d.cp`)*
