[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# convert-hrtime

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert nanosecond hrtime duration into seconds, milliseconds, and nanoseconds (port of sindresorhus/convert-hrtime)

## Install & Import

```bash
cap add convert-hrtime
```

```cp
import { convertHrtime } from "convert-hrtime";
```

## Core Exported API

- `export class Hrtime`
- `export fn convertHrtime(nanoseconds: i128): Hrtime;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`convert-hrtime@5.0.0`) (https://github.com/sindresorhus/convert-hrtime), License: MIT
