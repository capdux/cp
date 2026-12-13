[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# streamsearch

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming Boyer-Moore-Horspool searching (npm streamsearch 1:1 port in pure CP)

## Install & Import

```bash
cap add streamsearch
```

```cp
import { memcmp } from "streamsearch";
```

## Core Exported API

- `export class StreamSearch`
- `export fn memcmp(buf1: &[]u8, pos1: usize, buf2: &[]u8, pos2: usize, num: usize): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`streamsearch@1.1.0`) (https://github.com/mscdex/streamsearch), License: MIT
