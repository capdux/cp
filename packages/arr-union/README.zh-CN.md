[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# arr-union

> 版本：`3.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Combines a list of arrays, returning a single array with unique values, using strict equality for comparisons.

## 安装与导入

```bash
cap add arr-union
```

```cp
import { contains } from "arr-union";
```

## 核心导出 API

- `export fn contains(comptime T: type, items: &[]T, needle: T): bool;`
- `export fn containsString(items: &[]&[]u8, needle: &[]u8): bool;`
- `export fn arrUnionInto(comptime T: type, alloc: std.mem.Allocator, init: &mut std.ArrayListUnmanaged(T), arrays: &[]&[]T): !void;`
- `export fn arrUnion(comptime T: type, alloc: std.mem.Allocator, arrays: &[]&[]T): ![]T;`
- `export fn arrUnionStrings(alloc: std.mem.Allocator, arrays: &[]&[]&[]u8): ![]&[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`arr-union@3.1.0`)，许可证：MIT
