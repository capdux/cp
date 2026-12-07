# escape-goat@4.0.0 (Agent Quickref)

> Escape a string for use in HTML or the inverse | License: MIT
> Import: `import { ... } from "escape-goat";` | Full types: `src/index.d.cp`

## Functions
- `export fn htmlEscape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn htmlUnescape(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn renderTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string, escape: bool): ![]u8;`
- `export fn htmlEscapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
- `export fn htmlUnescapeTemplate(allocator: std.mem.Allocator, strings: &[]string, values: &[]string): ![]u8;`
