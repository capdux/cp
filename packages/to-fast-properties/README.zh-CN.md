[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# to-fast-properties

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Force fast-mode property layout normalization on objects and maps

## 安装与导入

```bash
cap add to-fast-properties
```

```cp
import { toFastProperties } from "to-fast-properties";
```

## 核心导出 API

- `export fn toFastProperties(comptime T: type, value: T): T;`
- `export fn toFastMap(comptime V: type, map: &mut std.StringArrayHashMap(V), allocator: std.mem.Allocator): !void;`
