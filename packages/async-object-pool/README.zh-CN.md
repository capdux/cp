[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# async-object-pool

> 版本：`0.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Reusable generic thread-safe object pool (Pool, put, take, takeOrCreate, len) — 1:1 port of crates.io/async-object-pool

## 安装与导入

```bash
cap add async-object-pool
```

```cp
import { Pool } from "async-object-pool";
```

## 核心导出 API

- `export fn Pool(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`async-object-pool@0.2.0`)，许可证：MIT
