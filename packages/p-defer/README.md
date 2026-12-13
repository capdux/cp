[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# p-defer

> Version: `4.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create a deferred state container in pure CP (1:1 port of sindresorhus/p-defer)

## Install & Import

```bash
cap add p-defer
```

```cp
import { Deferred } from "p-defer";
```

## Core Exported API

- `export fn Deferred(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`p-defer@4.0.1`) (https://github.com/sindresorhus/p-defer), License: MIT
