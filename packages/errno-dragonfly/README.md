[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# errno-dragonfly

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Thread-local errno location helper (DragonFly/POSIX C ABI) in pure CP (1:1 port of crates.io/errno-dragonfly)

## Install & Import

```bash
cap add errno-dragonfly
```

```cp
import { errnoLocation } from "errno-dragonfly";
```

## Core Exported API

- `export fn errnoLocation(): &mut c_int;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`errno-dragonfly@0.1.2`) (https://github.com/mneumann/errno-dragonfly-rs), License: MIT
