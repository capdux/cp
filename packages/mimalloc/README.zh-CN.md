[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# mimalloc

> 版本：`0.1.52` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

High-performance Mimalloc-style GlobalAlloc interface, aligned allocation, and heap stats in pure CP (1:1 port of crates.io/mimalloc)

## 安装与导入

```bash
cap add mimalloc
```

```cp
import { global } from "mimalloc";
```

## 核心导出 API

- `export fn global(): &mut MiMalloc;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`mimalloc@0.1.52`)，许可证：MIT
