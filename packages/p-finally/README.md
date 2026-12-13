[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# p-finally

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cleanup combinator helper for result/error paths — pure CP port of sindresorhus/p-finally

## Install & Import

```bash
cap add p-finally
```

```cp
import { pFinally } from "p-finally";
```

## Core Exported API

- `export fn pFinally(comptime T: type, result: !T, onFinally: (&() => void)?): !T;`
- `export fn pFinallyCtx(comptime T: type, comptime Ctx: type, result: !T, ctx: Ctx, onFinally: &(Ctx) => void): !T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`p-finally@3.0.0`) (https://github.com/sindresorhus/p-finally), License: MIT
