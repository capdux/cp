# unique-slug@7.0.0 (Agent Quickref)

> Generate a unique character string suitible for use in files and URLs (MurmurHash3 / random 8-hex slug) | License: ISC
> Import: `import { ... } from "unique-slug";` | Full types: `src/index.d.cp`

## Functions
- `export fn formatHex8(value: u32): [8]u8;`
- `export fn uniqueSlugBuf(uniq: (&[]u8)?): [8]u8;`
- `export fn uniqueSlug(allocator: std.mem.Allocator, uniq: (&[]u8)?): ![]u8;`
