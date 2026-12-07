[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# append-field

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A W3C HTML JSON forms spec compliant field appender for form-urlencoded and multipart/form-data parsers.

## 安装与导入

```bash
cap add append-field
```

```cp
import { valueType } from "append-field";
```

## 核心导出 API

- `export enum StepType`
- `export enum ValueKind`
- `export fn valueType(val: &FieldValue): ValueKind;`
- `export fn makeFailurePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn parsePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn ensureSlot(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep): !&mut FieldValue;`
- `export fn setLastValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn setValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn appendField(alloc: std.mem.Allocator, store: &mut FieldValue, key: &[]u8, value: &[]u8): !void;`
