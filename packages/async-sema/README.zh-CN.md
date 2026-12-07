[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# async-sema

> 版本：`3.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Counting Semaphore and RateLimit token-bucket concurrency controller with power-of-two ring-buffer deque.

## 安装与导入

```bash
cap add async-sema
```

```cp
import { pow2AtLeast } from "async-sema";
```

## 核心导出 API

- `export fn pow2AtLeast(n_in: usize): usize;`
- `export fn getCapacity(cap: usize): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`async-sema@3.1.1`)，许可证：MIT
