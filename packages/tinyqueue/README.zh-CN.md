[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tinyqueue

> 版本：`3.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The smallest and simplest priority queue (binary min-heap)

## 安装与导入

```bash
cap add tinyqueue
```

```cp
import { defaultCompare } from "tinyqueue";
```

## 核心导出 API

- `export fn defaultCompare(comptime T: type, a: T, b: T): i32;`
- `export fn TinyQueue(comptime T: type, comptime compare: (T, T) => i32): type;`
