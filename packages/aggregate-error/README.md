[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# aggregate-error

> Version: `5.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create an error from multiple errors with cleaned, indented stack traces in pure CP

## Install & Import

```bash
cap add aggregate-error
```

```cp
import { cleanInternalStack } from "aggregate-error";
```

## Core Exported API

- `export class ErrorItem`
- `export class AggregateError`
- `export fn cleanInternalStack(alloc: std.mem.Allocator, stack: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`aggregate-error@5.1.0`) (https://github.com/sindresorhus/aggregate-error), License: MIT
