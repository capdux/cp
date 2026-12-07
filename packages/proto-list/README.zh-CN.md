[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# proto-list

> 版本：`1.2.4` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A list of objects bound by prototype-chain lookup semantics

## 安装与导入

```bash
cap add proto-list
```

```cp
import { emptyLayer } from "proto-list";
```

## 核心导出 API

- `export fn emptyLayer(): Layer;`
- `export fn collectKeys(allocator: std.mem.Allocator, layer: Layer, seen: &mut std.StringHashMapUnmanaged(void), out: &mut std.ArrayList([]const u8)): !void;`
