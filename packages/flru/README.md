[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# flru

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A tiny (215B) and fast Least Recently Used (LRU) cache

## Install & Import

```bash
cap add flru
```

```cp
import { Flru } from "flru";
```

## Core Exported API

- `export fn Flru(comptime V: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`flru@1.0.2`) (https://github.com/lukeed/flru), License: MIT
