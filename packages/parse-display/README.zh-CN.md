[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# parse-display

> 版本：`0.11.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Format-template Display/FromStr parser and formatter with case-style conversion and FromStrRegex type inference (migrated from crates.io/parse-display)

## 安装与导入

```bash
cap add parse-display
```

```cp
import { formatTemplate } from "parse-display";
```

## 核心导出 API

- `export enum SegmentKind`
- `export fn formatTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, bindings: &[]FieldBinding): ![]u8;`
- `export fn parseTemplate(allocator: std.mem.Allocator, fmt_str: &[]u8, input: &[]u8): !std.ArrayListUnmanaged(FieldBinding);`
- `export fn parseBindingInt(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingFloat(comptime T: type, bindings: &[]FieldBinding, field_name: &[]u8): !T;`
- `export fn parseBindingBool(bindings: &[]FieldBinding, field_name: &[]u8): !bool;`
- `export fn lookupBindingByName(bindings: &[]FieldBinding, name: &[]u8): (&[]u8)?;`
- `export fn lookupBinding(bindings: &[]FieldBinding, key: &[]u8, pos_idx: usize): (&[]u8)?;`
