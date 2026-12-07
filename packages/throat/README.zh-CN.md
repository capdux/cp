[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# throat

> 版本：`6.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Concurrency limiter and bounded-slot FIFO semaphore scheduler

## 安装与导入

```bash
cap add throat
```

```cp
import { throat } from "throat";
```

## 核心导出 API

- `export fn throat(alloc: std.mem.Allocator, size: usize): !Throat;`
- `export fn throatBound(alloc: std.mem.Allocator, size: usize, task: &((&mut anyopaque)?) => void): !BoundThroat;`
