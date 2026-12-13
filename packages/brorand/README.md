[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# brorand

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cryptographically secure random byte generator (port of indutny/brorand)

## Install & Import

```bash
cap add brorand
```

```cp
import { rand } from "brorand";
```

## Core Exported API

- `export class CustomRandSource`
- `export class Rand`
- `export fn rand(len: usize): []u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`brorand@1.1.0`) (https://github.com/indutny/brorand), License: MIT
