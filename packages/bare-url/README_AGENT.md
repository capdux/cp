# bare-url@2.7.0 (Agent Quickref)

> WHATWG URL and URLSearchParams implementation for Bare / CP | License: Apache-2.0
> Import: `import { ... } from "bare-url";` | Full types: `src/index.d.cp`

## Functions
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): BareURL?;`
- `export fn canParse(allocator: std.mem.Allocator, input: &[]u8, base: (&[]u8)?): bool;`
- `export fn format(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8;`
