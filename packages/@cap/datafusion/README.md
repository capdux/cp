[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/datafusion

> Version: `56.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Apache DataFusion native Rust Arrow SQL query planner and execution engine C-ABI bindings for CP

## Install & Import

```bash
cap add @cap/datafusion
```

```cp
import { version } from "@cap/datafusion";
```

## Core Exported API

- `export error DataFusionError { InitFailed, QueryFailed, OutOfMemory }`
- `export class SessionContext`
- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`datafusion@56.0.0`) (https://github.com/apache/datafusion), License: Apache-2.0
