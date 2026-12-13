[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bb8

> Version: `0.9.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Full-featured generic connection pool with FIFO/LIFO queue strategies, idle/lifetime reaping, health validation, connection customization, and atomic statistics — 1:1 pure CP port of crates.io/bb8

## Install & Import

```bash
cap add bb8
```

```cp
import { PooledConnection } from "bb8";
```

## Core Exported API

- `export fn PooledConnection(comptime M: type): type;`
- `export fn PoolGetResult(comptime M: type): type;`
- `export fn PoolBuildResult(comptime M: type): type;`
- `export fn Builder(comptime M: type): type;`
- `export fn Pool(comptime M: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`bb8@0.9.1`) (https://github.com/djc/bb8), License: MIT
