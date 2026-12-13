[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# better-scoped-tls

> Version: `2.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Scoped thread-local storage with descriptive diagnostics when accessed outside set() (migrated from crates.io/better_scoped_tls@2.0.0)

## Install & Import

```bash
cap add better-scoped-tls
```

```cp
import { ScopedKey } from "better-scoped-tls";
```

## Core Exported API

- `export fn ScopedKey(comptime T: type, comptime module_path: &[]u8, comptime key_name: &[]u8): type;`
