[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# shared-child

> Version: `1.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A library for awaiting and killing child processes from multiple threads (1:1 port of crates.io/shared_child)

## Install & Import

```bash
cap add shared-child
```

```cp
import { example } from "shared-child";
```

## Core Exported API

- `export class ExitStatus`
- `export class CommandSpec`
- `export class SharedChild`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`shared_child@1.1.2`) (https://github.com/oconnor663/shared_child.rs), License: MIT
