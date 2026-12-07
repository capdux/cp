[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-utils

> 版本：`0.5.3` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Utilities shared by gitoxide crates: backoff, btoi, buffers, cache, decode, interrupt, io pipe, iter, progress, rng, str — 1:1 port of crates.io/gix-utils

## 安装与导入

```bash
cap add gix-utils
```

```cp
import { gitIsSpace } from "gix-utils";
```

## 核心导出 API

- `export fn gitIsSpace(byte: u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-utils@0.5.3`)，许可证：MIT OR Apache-2.0
