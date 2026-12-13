[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# before-after-hook

> Version: `4.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Before/after/wrap/error lifecycle hooks (before-after-hook 1:1 port in pure CP)

## Install & Import

```bash
cap add before-after-hook
```

```cp
import { example } from "before-after-hook";
```

## Core Exported API

- `export error HookError { MethodFailed, HookAborted }`
- `export enum HookKind`
- `export class HookEntry`
- `export class HookCollection`
- `export class SingularHook`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`before-after-hook@4.0.0`) (https://github.com/gr2m/before-after-hook), License: Apache-2.0
