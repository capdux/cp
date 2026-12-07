# fast-content-type-parse@4.0.1 (Agent Quickref)

> Parse HTTP Content-Type header according to RFC 9110 | License: MIT
> Import: `import { ... } from "fast-content-type-parse";` | Full types: `src/index.d.cp`

## Functions
- `export fn buildCharClass(): [256]u8;`
- `export fn defaultContentType(): ContentType;`
- `export fn unescapeQuotedPairs(alloc: std.mem.Allocator, header: string, start_in: usize, end: usize): ![]u8;`
- `export fn toLowerAlloc(alloc: std.mem.Allocator, s: string): ![]u8;`
- `export fn parseHeader(alloc: std.mem.Allocator, header: string): !InternalResult;`
- `export fn parse(alloc: std.mem.Allocator, header: string): ContentType ! ParseError;`
- `export fn safeParse(alloc: std.mem.Allocator, header: string): ContentType ! std.mem.Allocator.Error;`
