[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# to-buffer

> 版本：`1.2.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Convert a string, byte slice, numeric array, or view into an owned byte buffer with encoding support

## 安装与导入

```bash
cap add to-buffer
```

```cp
import { hexVal } from "to-buffer";
```

## 核心导出 API

- `export enum Encoding`
- `export fn hexVal(c: u8): u8?;`
- `export fn fromString(allocator: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! ToBufferError;`
- `export fn fromNumberArray(allocator: std.mem.Allocator, items: &[]f64): []u8 ! ToBufferError;`
- `export fn toBuffer(allocator: std.mem.Allocator, input: BufferInput, encoding: Encoding): []u8 ! ToBufferError;`
