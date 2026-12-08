# from-variant@4.0.0 (Agent Quickref)

> Derive From<T> implementations for single-field tuple enum variants with #[from_variant(ignore)] support (migrated from crates.io/from_variant) | License: Apache-2.0
> Import: `import { ... } from "from-variant";` | Full types: `src/index.d.cp`

## Functions
- `export fn isIgnoredAttr(attr_str: &[]u8): bool;`
- `export fn deriveFromVariant(allocator: std.mem.Allocator, spec: EnumSpec): ![]u8;`
