[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rope-sequence

> 版本：`1.3.4` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A persistent sequence data structure represented as a mostly-balanced tree (npm rope-sequence 1:1 port in pure CP)

## 安装与导入

```bash
cap add rope-sequence
```

```cp
import { appendNodes } from "rope-sequence";
```

## 核心导出 API

- `export enum RopeNodeKind`
- `export fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: &RopeNode<T>, b: &RopeNode<T>): !&RopeNode<T>;`
