[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# errno-dragonfly

> 版本：`0.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Thread-local errno location helper (DragonFly/POSIX C ABI) in pure CP (1:1 port of crates.io/errno-dragonfly)

## 安装与导入

```bash
cap add errno-dragonfly
```

```cp
import { errnoLocation } from "errno-dragonfly";
```

## 核心导出 API

- `export fn errnoLocation(): &mut c_int;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`errno-dragonfly@0.1.2`)，许可证：MIT
