[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# vfile-location

> Version: `5.0.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert between byte offsets and 1-based line/column positions in a document (npm vfile-location 1:1 port in pure CP)

## Install & Import

```bash
cap add vfile-location
```

```cp
import { location } from "vfile-location";
```

## Core Exported API

- `export class Point`
- `export class Location`
- `export fn location(allocator: std.mem.Allocator, doc: &[]u8): Location;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`vfile-location@5.0.4`) (https://github.com/vfile/vfile-location), License: MIT
