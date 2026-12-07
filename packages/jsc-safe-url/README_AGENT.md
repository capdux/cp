# jsc-safe-url@0.2.4 (Agent Quickref)

> Convert between normal URLs and JavaScriptCore-safe query-free URLs in pure CP (1:1 port of robhogan/jsc-safe-url) | License: 0BSD
> Import: `import { ... } from "jsc-safe-url";` | Full types: `src/index.d.cp`

## Functions
- `export fn rfc3986Parse(url: &[]u8): ParsedUri;`
- `export fn isJscSafeUrl(url: &[]u8): bool;`
- `export fn toNormalUrl(alloc: std.mem.Allocator, url_to_normalize: &[]u8): ![]u8;`
- `export fn toJscSafeUrl(alloc: std.mem.Allocator, url_to_convert: &[]u8): ![]u8;`
