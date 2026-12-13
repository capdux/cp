[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# perfect-debounce

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Promise-aware debounce and throttling state machine (perfect-debounce 1:1 port in pure CP)

## Install & Import

```bash
cap add perfect-debounce
```

```cp
import { example } from "perfect-debounce";
```

## Core Exported API

- `export error DebounceError { InvalidWait }`
- `export class DebounceOptions`
- `export enum CallAction`
- `export class TickResult`
- `export class Debounced`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`perfect-debounce@2.1.0`) (https://github.com/unjs/perfect-debounce), License: MIT
