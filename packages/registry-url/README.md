[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# registry-url

> Version: `7.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the set npm registry URL for a package scope from .npmrc or environment variables (reuses cap:ini)

## Install & Import

```bash
cap add registry-url
```

```cp
import { normalize } from "registry-url";
```

## Core Exported API

- `export fn normalize(alloc: std.mem.Allocator, url: &[]u8): ![]u8;`
- `export fn registryUrl(alloc: std.mem.Allocator, scope: (&[]u8)?, npmrc_content: (&[]u8)?, npm_config_registry: (&[]u8)?, npm_config_registry_upper: (&[]u8)?): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`registry-url@7.2.0`) (https://github.com/sindresorhus/registry-url), License: MIT
