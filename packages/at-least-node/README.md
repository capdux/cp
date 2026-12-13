[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# at-least-node

> Version: `1.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sniff the Node.js / runtime version against a minimum semver requirement in pure CP

## Install & Import

```bash
cap add at-least-node
```

```cp
import { atLeastVersion } from "at-least-node";
```

## Core Exported API

- `export fn atLeastVersion(current: &[]u8, required: &[]u8): bool;`
- `export fn atLeastNode(required: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`at-least-node@1.0.0`) (https://github.com/RyanZim/at-least-node), License: ISC
