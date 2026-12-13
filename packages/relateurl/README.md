[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# relateurl

> Version: `0.2.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minify URLs by converting them from absolute to relative (pure CP 1:1 port of npm relateurl).

## Install & Import

```bash
cap add relateurl
```

```cp
import { relate } from "relateurl";
```

## Core Exported API

- `export class RelateUrl`
- `export fn relate(alloc: std.mem.Allocator, from_url: &[]u8, to_url: &[]u8, options_patch: OptionsPatch?): []u8 ! RelateError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`relateurl@0.2.7`) (https://github.com/stevenvachon/relateurl), License: MIT
