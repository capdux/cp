[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# smart-default

> 版本：`0.7.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Custom derive for SmartDefault generating impl Default with #[default = ...] field and enum variant attributes (CP port of crates.io/smart-default)

## 安装与导入

```bash
cap add smart-default
```

```cp
import { isStrOrByteStrLiteral } from "smart-default";
```

## 核心导出 API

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
- `export fn isStrOrByteStrLiteral(s: &[]u8): bool;`
- `export fn parseDefaultList(inner: &[]u8): !DefaultAttr;`
- `export fn parseAttribute(raw_attr: &[]u8): !DefaultAttr?;`
- `export fn findOnlyDefaultAttr(attrs: &[]&[]u8): !DefaultAttr?;`
- `export fn fieldDefaultExprAndDoc(allocator: std.mem.Allocator, field: FieldDef): !FieldDefault;`
- `export fn defaultBody(allocator: std.mem.Allocator, kind: FieldsKind, fields: &[]FieldDef): !BodyTokens;`
- `export fn deriveSmartDefault(allocator: std.mem.Allocator, input: DeriveInput): ![]u8;`
