[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# async-object-pool

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Reusable generic thread-safe object pool (Pool, put, take, takeOrCreate, len) — 1:1 port of crates.io/async-object-pool

## Install & Import

```bash
cap add async-object-pool
```

```cp
import { Pool } from "async-object-pool";
```

## Core Exported API

- `export fn Pool(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`async-object-pool@0.2.0`) (https://github.com/alexliesenfeld/async-object-pool), License: MIT
