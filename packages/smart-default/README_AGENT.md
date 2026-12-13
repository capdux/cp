# smart-default@0.7.1 (Agent Quickref)

> Custom derive for SmartDefault generating impl Default with #[default = ...] field and enum variant attributes (CP port of crates.io/smart-default) | License: MIT
> Import: `import { ... } from "smart-default";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ConversionStrategy`
- `export enum DefaultAttrKind`
- `export class DefaultAttr`
- `export enum FieldsKind`
- `export class FieldDef`
- `export class VariantDef`
- `export enum DataKind`
- `export class DeriveInput`
- `export class FieldDefault`
- `export class BodyTokens`

## Functions
- `export fn isStrOrByteStrLiteral(s: &[]u8): bool;`
- `export fn parseDefaultList(inner: &[]u8): !DefaultAttr;`
- `export fn parseAttribute(raw_attr: &[]u8): !DefaultAttr?;`
- `export fn findOnlyDefaultAttr(attrs: &[]&[]u8): !DefaultAttr?;`
- `export fn fieldDefaultExprAndDoc(allocator: std.mem.Allocator, field: FieldDef): !FieldDefault;`
- `export fn defaultBody(allocator: std.mem.Allocator, kind: FieldsKind, fields: &[]FieldDef): !BodyTokens;`
- `export fn deriveSmartDefault(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
