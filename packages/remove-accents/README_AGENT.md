# remove-accents@0.5.0 (Agent Quickref)

> Remove accents/diacritics from strings | License: MIT
> Import: `import { ... } from "remove-accents";` | Full types: `src/index.d.cp`

## Functions
- `export fn findMatch(slice: &[]u8): AccentEntry?;`
- `export fn removeAccents(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn remove(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hasAccents(input: &[]u8): bool;`
- `export fn has(input: &[]u8): bool;`
