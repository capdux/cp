[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsc-safe-url

> Version: `0.2.4` | License: `0BSD` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert between normal URLs and JavaScriptCore-safe query-free URLs in pure CP (1:1 port of robhogan/jsc-safe-url)

## Install & Import

```bash
cap add jsc-safe-url
```

```cp
import { rfc3986Parse } from "jsc-safe-url";
```

## Core Exported API

- `export class ParsedUri`
- `export fn rfc3986Parse(url: &[]u8): ParsedUri;`
- `export fn isJscSafeUrl(url: &[]u8): bool;`
- `export fn toNormalUrl(alloc: std.mem.Allocator, url_to_normalize: &[]u8): ![]u8;`
- `export fn toJscSafeUrl(alloc: std.mem.Allocator, url_to_convert: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`jsc-safe-url@0.2.4`) (https://github.com/robhogan/jsc-safe-url), License: 0BSD
