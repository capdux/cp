[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# shallowequal

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Like lodash isEqualWith but for shallow equal.

## Install & Import

```bash
cap add shallowequal
```

```cp
import { strictEqual } from "shallowequal";
```

## Core Exported API

- `export fn strictEqual(a: std.json.Value, b: std.json.Value): bool;`
- `export fn shallowEqual(objA: std.json.Value, objB: std.json.Value, compare: CompareFn?, compareContext: (&mut anyopaque)?): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`shallowequal@1.1.0`) (https://github.com/dashed/shallowequal), License: MIT
