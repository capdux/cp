[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# shallow-clone

> 版本：`3.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Creates a shallow clone of any JSON or structured value

## 安装与导入

```bash
cap add shallow-clone
```

```cp
import { kindOf } from "shallow-clone";
```

## 核心导出 API

- `export fn kindOf(val: JsonValue): &[]u8;`
- `export fn shallowClone(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn freeShallowClone(alloc: std.mem.Allocator, val: JsonValue);`
- `export fn cloneDate(val: DateValue): DateValue;`
- `export fn cloneRegExp(val: RegExpValue): RegExpValue;`
- `export fn cloneBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneArrayBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneTypedArray(val: TypedArraySlice): TypedArraySlice;`
