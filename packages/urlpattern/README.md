[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# urlpattern

> Version: `0.6.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

WHATWG URLPattern parser, compiler, test & exec matching across protocol/username/password/hostname/port/pathname/search/hash — pure CP port of crates.io/urlpattern (denoland/rust-urlpattern)

## Install & Import

```bash
cap add urlpattern
```

```cp
import { buildComponentResult } from "urlpattern";
```

## Core Exported API

- `export class UrlPatternOptions`
- `export class GroupEntry`
- `export class UrlPatternComponentResult`
- `export class UrlPatternResult`
- `export class UrlPattern`
- `export fn buildComponentResult(allocator: std.mem.Allocator, comp: Component, input: &[]u8): !UrlPatternComponentResult?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`urlpattern@0.6.0`) (https://github.com/denoland/rust-urlpattern), License: MIT
