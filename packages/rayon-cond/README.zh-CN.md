[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rayon-cond

> 版本：`0.4.0` | 许可证：`Apache-2.0/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Experimental iterator wrapper that is conditionally parallel or serial with a unified Rayon/Iterator API — 1:1 pure CP port of crates.io/rayon-cond

## 安装与导入

```bash
cap add rayon-cond
```

```cp
import { CondIterator } from "rayon-cond";
```

## 核心导出 API

- `export fn CondIterator(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`rayon-cond@0.4.0`)，许可证：Apache-2.0/MIT
