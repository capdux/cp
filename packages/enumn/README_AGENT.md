# enumn@0.1.14 (Agent Quickref)

> Convert primitive integers into unit enum variants via safe discriminant lookup and #[derive(N)] codegen (migrated from crates.io/enumn) | License: MIT OR Apache-2.0
> Import: `import { ... } from "enumn";` | Full types: `src/index.d.cp`

## Functions
- `export fn fromInt(comptime E: type, value: auto): E?;`
- `export fn toI64(comptime E: type, variant: E): i64;`
- `export fn isValidDiscriminant(comptime E: type, value: i128): bool;`
- `export fn isValidReprType(name: &[]u8): bool;`
- `export fn deriveN(allocator: std.mem.Allocator, decl: EnumDecl): ![]u8;`
- `export fn resolveDiscriminant(decl: EnumDecl, target_value: i64): (&[]u8)?;`
- `export fn variantCount(decl: EnumDecl): usize;`
- `export fn fromIntOr(comptime E: type, value: auto, fallback: E): E;`
- `export fn hasDataVariants(decl: EnumDecl): bool;`
