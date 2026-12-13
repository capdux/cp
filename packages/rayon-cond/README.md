[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rayon-cond

> Version: `0.4.0` | License: `Apache-2.0/MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Experimental iterator wrapper that is conditionally parallel or serial with a unified Rayon/Iterator API — 1:1 pure CP port of crates.io/rayon-cond

## Install & Import

```bash
cap add rayon-cond
```

```cp
import { CondIterator } from "rayon-cond";
```

## Core Exported API

- `export fn CondIterator(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rayon-cond@0.4.0`) (https://github.com/cuviper/rayon-cond), License: Apache-2.0/MIT
