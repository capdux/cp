[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tiny-warning

> Version: `1.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight warning helper for CP (port of alexreardon/tiny-warning)

## Install & Import

```bash
cap add tiny-warning
```

```cp
import { setProduction } from "tiny-warning";
```

## Core Exported API

- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn warningCount(): usize;`
- `export fn lastWarning(): &[]u8;`
- `export fn resetWarnings();`
- `export fn warning(condition: bool, message: &[]u8);`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`tiny-warning@1.0.3`) (https://github.com/alexreardon/tiny-warning), License: MIT
