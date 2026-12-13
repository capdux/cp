[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# configstore

> Version: `8.0.0` | License: `BSD-2-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Easily load and persist JSON config without thinking about where and how (npm/configstore 1:1 port in pure CP)

## Install & Import

```bash
cap add configstore
```

```cp
import { isSafeFilename } from "configstore";
```

## Core Exported API

- `export class ConfigstoreOptions`
- `export class Configstore`
- `export fn isSafeFilename(id: &[]u8): bool;`
- `export fn getConfigDirectory(allocator: std.mem.Allocator, id: &[]u8, global_config_path: bool): ![]u8;`
- `export fn emptyObject(): JsonValue;`
- `export fn lookupDot(root: JsonValue, key: &[]u8): JsonValue?;`
- `export fn setDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8, value: JsonValue): !JsonValue;`
- `export fn deleteDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8): !JsonValue;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`configstore@8.0.0`) (https://github.com/sindresorhus/configstore), License: BSD-2-Clause
