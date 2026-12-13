[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# os-paths

> Version: `7.4.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cross-platform OS standard directory paths (home and temp)

## Install & Import

```bash
cap add os-paths
```

```cp
import { home } from "os-paths";
```

## Core Exported API

- `export enum Platform`
- `export class EnvEntry`
- `export class OsPaths`
- `export fn home(alloc: std.mem.Allocator): !([]u8)?;`
- `export fn temp(alloc: std.mem.Allocator): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`os-paths@7.4.0`) (https://github.com/rivy/js.os-paths), License: MIT
