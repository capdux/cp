[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/datafusion

> 版本：`56.0.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Apache DataFusion native Rust Arrow SQL query planner and execution engine C-ABI bindings for CP

## 安装与导入

```bash
cap add @cap/datafusion
```

```cp
import { version } from "@cap/datafusion";
```

## 核心导出 API

- `export error DataFusionError { InitFailed, QueryFailed, OutOfMemory }`
- `export class SessionContext`
- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`datafusion@56.0.0`)（https://github.com/apache/datafusion），许可证：Apache-2.0
