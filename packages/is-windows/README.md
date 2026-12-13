[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-windows

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns true if the platform is windows (npm is-windows@1.0.2 1:1 port in pure CP)

## Install & Import

```bash
cap add is-windows
```

```cp
import { hostPlatform } from "is-windows";
```

## Core Exported API

- `export fn hostPlatform(): &[]u8;`
- `export fn isWindowsPlatform(platform: (&[]u8)?): bool;`
- `export fn isMsysOrCygwin(ostype: (&[]u8)?): bool;`
- `export fn isWindowsEnv(platform: (&[]u8)?, ostype: (&[]u8)?): bool;`
- `export fn isWindows(): bool;`
