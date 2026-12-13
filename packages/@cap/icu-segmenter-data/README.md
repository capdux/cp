[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/icu-segmenter-data

> Version: `2.4.0` | License: `Unicode-3.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ICU4X icu_segmenter_data native Rust C-ABI bindings (compiled UAX #29/#14 & LSTM/dictionary segmentation data) for CP

## Install & Import

```bash
cap add @cap/icu-segmenter-data
```

```cp
import { version } from "@cap/icu-segmenter-data";
```

## Core Exported API

- `export fn version(): &[]u8;`
- `export fn hasBakedProvider(): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`icu_segmenter_data@2.4.0`) (https://github.com/unicode-org/icu4x), License: Unicode-3.0
