# wide-align@1.1.5 (Agent Quickref)

> Unicode display-width aware left/center/right string alignment in pure CP (port of iarna/wide-align) | License: ISC
> Import: `import { ... } from "wide-align";` | Full types: `src/index.d.cp`
> Deps: `string-width`

## Functions
- `export fn isSpace(ch: u8): bool;`
- `export fn trimLeft(s: &[]u8): &[]u8;`
- `export fn trimRight(s: &[]u8): &[]u8;`
- `export fn trimBoth(s: &[]u8): &[]u8;`
- `export fn createPadding(alloc: std.mem.Allocator, width: usize): ![]u8;`
- `export fn buildAligned(alloc: std.mem.Allocator, pad_left: usize, body: &[]u8, pad_right: usize): ![]u8;`
- `export fn left(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn right(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn center(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
