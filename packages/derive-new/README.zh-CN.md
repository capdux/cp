[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# derive-new

> 版本：`0.7.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

#[derive(new)] constructor generator for structs and enums with #[new(default|into|into_iter|value|visibility)] (CP port of crates.io/derive-new)

## 安装与导入

```bash
cap add derive-new
```

```cp
import { extractNewParenBody } from "derive-new";
```

## 核心导出 API

- `export enum FieldAttrKind`
- `export class FieldAttr`
- `export class NewOptions`
- `export enum FieldsKind`
- `export enum DataKind`
- `export class FieldDef`
- `export class VariantDef`
- `export class DeriveInput`
- `export class FieldExt`
- `export fn extractNewParenBody(raw_attr: &[]u8): (&[]u8)?;`
- `export fn unquoteStringLiteral(s: &[]u8): (&[]u8)?;`
- `export fn parseFieldAttr(attrs: &[]&[]u8): !FieldAttr;`
- `export fn isLintAttr(raw_attr: &[]u8): bool;`
- `export fn collectParentLintAttrs(allocator: std.mem.Allocator, attrs: &[]&[]u8): ![]&[]u8;`
- `export fn isPhantomDataType(ty: &[]u8): bool;`
- `export fn toSnakeCase(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn generateConstructorImpl(allocator: std.mem.Allocator, input: DeriveInput, fields_kind: FieldsKind, fields: &[]FieldDef, variant_name: (&[]u8)?, options: NewOptions): ![]u8;`
- `export fn deriveNew(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
