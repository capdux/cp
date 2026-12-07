[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hashery

> 版本：`3.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast, extensible hashing with FIFO caching, fuzzy provider lookup, WebCrypto (SHA-256/384/512), CRC32, DJB2, FNV-1, and MurmurHash3 (npm hashery 1:1 port in pure CP)

## 安装与导入

```bash
cap add hashery
```

```cp
import { mapHexHashToRange } from "hashery";
```

## 核心导出 API

- `export fn mapHexHashToRange(hash: &[]u8, min_val: i64, max_val: i64): !i64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`hashery@3.0.6`)，许可证：MIT
