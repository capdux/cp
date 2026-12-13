[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# p-cancelable

> Version: `5.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create a promise that can be canceled — pure CP port of sindresorhus/p-cancelable

## Install & Import

```bash
cap add p-cancelable
```

```cp
import { PCancelable } from "p-cancelable";
```

## Core Exported API

- `export enum PromiseState`
- `export fn PCancelable(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`p-cancelable@5.0.0`) (https://github.com/sindresorhus/p-cancelable), License: MIT
