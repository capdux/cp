[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/icu-segmenter-data

> 版本：`2.4.0` | 许可证：`Unicode-3.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ICU4X icu_segmenter_data native Rust C-ABI bindings (compiled UAX #29/#14 & LSTM/dictionary segmentation data) for CP

## 安装与导入

```bash
cap add @cap/icu-segmenter-data
```

```cp
import { version } from "@cap/icu-segmenter-data";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn hasBakedProvider(): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`icu_segmenter_data@2.4.0`)（https://github.com/unicode-org/icu4x），许可证：Unicode-3.0
