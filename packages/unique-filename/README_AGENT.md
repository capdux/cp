# unique-filename@6.0.0 (Agent Quickref)

> Generate a unique filename for use in temporary directories or caches | License: ISC
> Import: `import { ... } from "unique-filename";` | Full types: `src/index.d.cp`

## Functions
- `export fn uniqueFilename(allocator: std.mem.Allocator, filepath: &[]u8, prefix: (&[]u8)?, uniq: (&[]u8)?): ![]u8;`
- `export fn uniqueTempFile(allocator: std.mem.Allocator, filepath: &[]u8): ![]u8;`
