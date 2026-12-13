[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jiff-tzdb-platform

> Version: `1.0.0` | License: `Unlicense OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Platform-conditional bundled IANA Time Zone Database wrapper for Jiff (CP port of crates.io/jiff-tzdb-platform)

## Install & Import

```bash
cap add jiff-tzdb-platform
```

```cp
import { usesBundledTzdbByDefault } from "jiff-tzdb-platform";
```

## Core Exported API

- `export fn usesBundledTzdbByDefault(is_windows: bool, is_wasm: bool): bool;`
- `export fn hostUsesBundledTzdb(): bool;`
