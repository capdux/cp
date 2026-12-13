[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# server-only

> 版本：`0.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Marker module to prevent importing server-only modules in client components (ported from npm/server-only@0.0.1)

## 安装与导入

```bash
cap add server-only
```

```cp
import { assertServerOnly } from "server-only";
```

## 核心导出 API

- `export fn assertServerOnly(is_server: bool): !void;`
- `export fn isServerOnlyGuard(): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`server-only@0.0.1`)（https://github.com/facebook/react），许可证：MIT
