[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# server-only

> Version: `0.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Marker module to prevent importing server-only modules in client components (ported from npm/server-only@0.0.1)

## Install & Import

```bash
cap add server-only
```

```cp
import { assertServerOnly } from "server-only";
```

## Core Exported API

- `export fn assertServerOnly(is_server: bool): !void;`
- `export fn isServerOnlyGuard(): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`server-only@0.0.1`) (https://github.com/facebook/react), License: MIT
