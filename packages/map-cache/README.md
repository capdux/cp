[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# map-cache

> Version: `0.2.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Basic cache object for storing key-value pairs (pure CP 1:1 port of npm map-cache).

## Install & Import

```bash
cap add map-cache
```

```cp
import { isProtoKey } from "map-cache";
```

## Core Exported API

- `export fn isProtoKey(key: &[]u8): bool;`
- `export fn MapCache(comptime V: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`map-cache@0.2.2`) (https://github.com/jonschlinkert/map-cache), License: MIT
