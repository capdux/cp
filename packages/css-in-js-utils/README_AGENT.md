# css-in-js-utils@3.1.0 (Agent Quickref)

> Utility functions for CSS in JS solutions | License: MIT
> Import: `import { ... } from "css-in-js-utils";` | Full types: `src/index.d.cp`

## Functions
- `export fn containsStr(haystack: string, needle: string): bool;`
- `export fn inList(list: &[]string, target: string): bool;`
- `export fn hyphenateProperty(alloc: std.mem.Allocator, property: string): ![]u8;`
- `export fn camelCaseInto(property: string, buf: []u8): usize;`
- `export fn camelCaseProperty(alloc: std.mem.Allocator, property: string): ![]u8;`
- `export fn isPrefixedProperty(property: string): bool;`
- `export fn isPrefixedValue(value: string): bool;`
- `export fn unprefixProperty(alloc: std.mem.Allocator, property: string): ![]u8;`
- `export fn unprefixValue(alloc: std.mem.Allocator, value: string): ![]u8;`
- `export fn normalizeProperty(alloc: std.mem.Allocator, property: string): ![]u8;`
- `export fn isUnitlessProperty(property: string): bool;`
- `export fn cssifyDeclaration(alloc: std.mem.Allocator, property: string, value: string): ![]u8;`
- `export fn resolveArrayValue(alloc: std.mem.Allocator, property: string, values: &[]string): ![]u8;`
- `export fn cssifyObject(alloc: std.mem.Allocator, entries: &[]StyleEntry): ![]u8;`
- `export fn assignStyle(alloc: std.mem.Allocator, base: &[]StyleEntry, overrides: &[]StyleEntry): ![]StyleEntry;`
