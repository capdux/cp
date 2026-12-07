[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# array-back

> 版本：`6.2.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Normalize scalar, optional, or slice input into an owned array in pure CP (port of 75lb/array-back)

## 安装与导入

```bash
cap add array-back
```

```cp
import { ArrayInput } from "array-back";
```

## 核心导出 API

- `export fn ArrayInput(comptime T: type): type;`
- `export fn empty(comptime T: type, alloc: std.mem.Allocator): ![]T;`
- `export fn fromScalar(comptime T: type, alloc: std.mem.Allocator, value: T): ![]T;`
- `export fn fromOptional(comptime T: type, alloc: std.mem.Allocator, input: T?): ![]T;`
- `export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, items: &[]T): ![]T;`
- `export fn fromOptionalSlice(comptime T: type, alloc: std.mem.Allocator, input: (&[]T)?): ![]T;`
- `export fn arrayify(comptime T: type, alloc: std.mem.Allocator, input: ArrayInput(T)): ![]T;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`array-back@6.2.3`)，许可证：MIT
