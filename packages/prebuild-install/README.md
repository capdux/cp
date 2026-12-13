[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prebuild-install

> Version: `7.1.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Prebuilt native binary URL resolver, cache manager, proxy config, and installer planner (npm/prebuild-install@7.1.3)

## Install & Import

```bash
cap add prebuild-install
```

```cp
import { isUnsupportedElectron } from "prebuild-install";
```

## Core Exported API

- `export fn isUnsupportedElectron(opts: &RcConfig): bool;`
- `export fn isNodeAddonPath(entry_name: &[]u8): bool;`
- `export fn planInstall(allocator: std.mem.Allocator, pkg: &PackageMeta, opts: &RcConfig, env: &EnvConfig): !InstallPlan;`
