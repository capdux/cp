[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# flru

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A tiny (215B) and fast Least Recently Used (LRU) cache

## 安装与导入

```bash
cap add flru
```

```cp
import { Flru } from "flru";
```

## 核心导出 API

- `export fn Flru(comptime V: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`flru@1.0.2`)（https://github.com/lukeed/flru），许可证：MIT
