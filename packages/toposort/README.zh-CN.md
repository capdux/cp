[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# toposort

> 版本：`2.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Topological sort of directed acyclic graphs (like dependency lists)

## 安装与导入

```bash
cap add toposort
```

```cp
import { toposort } from "toposort";
```

## 核心导出 API

- `export fn toposort(allocator: std.mem.Allocator, edges: &[]Edge): []&[]u8 ! ToposortError;`
- `export fn array(allocator: std.mem.Allocator, nodes: &[]&[]u8, edges: &[]Edge): []&[]u8 ! ToposortError;`
- `export fn visit(node: &[]u8, idx: usize, cursor: &mut usize, sorted: []&[]u8, visited: []bool, nodes_hash: &std.StringHashMap(usize), outgoing_edges: &std.StringHashMap(std.ArrayList([]const u8)), predecessors: &mut std.StringHashMap(void)): void ! ToposortError;`
- `export fn uniqueNodes(allocator: std.mem.Allocator, edges: &[]Edge): !&[]&[]u8;`
