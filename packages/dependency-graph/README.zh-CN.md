[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dependency-graph

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple dependency graph with topological sort and cycle detection.

## 安装与导入

```bash
cap add dependency-graph
```

```cp
import { findIndex } from "dependency-graph";
```

## 核心导出 API

- `export fn findIndex(list: &[]&[]u8, target: &[]u8): usize?;`
- `export fn removeFromList(list: &mut std.ArrayListUnmanaged([]const u8), target: &[]u8);`
- `export fn formatCycleError(allocator: std.mem.Allocator, cycle_path: &[]&[]u8): ![]u8;`
