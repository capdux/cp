[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# generic-pool

> 版本：`3.9.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generic resource pool with min/max capacity, acquire/release/destroy, priority queue, FIFO/LIFO, validation, and idle eviction — pure CP port of npm/generic-pool

## 安装与导入

```bash
cap add generic-pool
```

```cp
import { createPool } from "generic-pool";
```

## 核心导出 API

- `export fn createPool(comptime T: type, allocator: std.mem.Allocator, factory: Factory<T>, options: PoolOptions): Pool<T> ! PoolError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`generic-pool@3.9.0`)，许可证：MIT
