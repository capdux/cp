# derive-new@0.7.0 (Agent Quickref)

> #[derive(new)] constructor generator for structs and enums with #[new(default|into|into_iter|value|visibility)] (CP port of crates.io/derive-new) | License: MIT
> Import: `import { ... } from "derive-new";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum FieldAttrKind`
- `export class FieldAttr`
- `export class NewOptions`
- `export enum FieldsKind`
- `export enum DataKind`
- `export class FieldDef`
- `export class VariantDef`
- `export class DeriveInput`
- `export class FieldExt`

## Functions
- `export fn extractNewParenBody(raw_attr: &[]u8): (&[]u8)?;`
- `export fn unquoteStringLiteral(s: &[]u8): (&[]u8)?;`
- `export fn parseFieldAttr(attrs: &[]&[]u8): !FieldAttr;`
- `export fn isLintAttr(raw_attr: &[]u8): bool;`
- `export fn collectParentLintAttrs(allocator: std.mem.Allocator, attrs: &[]&[]u8): ![]&[]u8;`
- `export fn isPhantomDataType(ty: &[]u8): bool;`
- `export fn toSnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn generateConstructorImpl(allocator: std.mem.Allocator, input: DeriveInput, fields_kind: FieldsKind, fields: &[]FieldDef, variant_name: (&[]u8)?, options: NewOptions): ![]u8;`
- `export fn deriveNew(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
