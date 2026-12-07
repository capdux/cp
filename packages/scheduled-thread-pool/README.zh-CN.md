[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# scheduled-thread-pool

> 版本：`0.2.8` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Scheduled thread pool supporting immediate, delayed, fixed-rate, dynamic-rate, fixed-delay, and dynamic-delay job execution with cancellation — pure CP port of crates.io/scheduled-thread-pool

## 安装与导入

```bash
cap add scheduled-thread-pool
```

```cp
import { workerMain } from "scheduled-thread-pool";
```

## 核心导出 API

- `export enum PoolError`
- `export enum OnPoolDropBehavior`
- `export enum JobKind`
- `export fn workerMain(shared: &mut SharedPool, thread_name: ([]u8)?);`
- `export fn formatThreadName(allocator: std.mem.Allocator, pattern: &[]u8, index: usize): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`scheduled-thread-pool@0.2.8`)，许可证：MIT/Apache-2.0
