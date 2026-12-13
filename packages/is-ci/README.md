[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-ci

> Version: `1.2.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Super lightweight CI environment checker. Just tells you if you're in CI or not without much fuss.

## Install & Import

```bash
cap add is-ci
```

```cp
import { is_ci } from "is-ci";
```

## Core Exported API

- `export class EnvEntry`
- `export fn is_ci(): bool;`
- `export fn isCi(): bool;`
- `export fn cached(): bool;`
- `export fn resetCache();`
- `export fn uncached(): bool;`
- `export fn uncachedFromEntries(entries: &[]EnvEntry): bool;`
- `export fn cliExitCode(): i32;`
- `export fn getEnv(name: [:0:const]u8): (&[]u8)?;`
- `export fn check(name: [:0:const]u8): bool;`
