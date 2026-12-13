[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strict-uri-encode

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A stricter URI encode adhering to RFC 3986 (pure CP 1:1 port of npm strict-uri-encode).

## Install & Import

```bash
cap add strict-uri-encode
```

```cp
import { strictUriEncodeToBuf } from "strict-uri-encode";
```

## Core Exported API

- `export fn strictUriEncodeToBuf(str: &[]u8, out: []u8): usize;`
- `export fn strictUriEncode(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`strict-uri-encode@2.0.0`) (https://github.com/kevva/strict-uri-encode), License: MIT
