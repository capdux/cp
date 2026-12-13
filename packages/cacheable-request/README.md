[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cacheable-request

> Version: `13.0.19` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wrap native HTTP requests with RFC compliant cache support.

## Install & Import

```bash
cap add cacheable-request
```

```cp
import { parseWithWhatwg } from "cacheable-request";
```

## Core Exported API

- `export class ParsedUrl`
- `export class RequestOptions`
- `export class UpstreamResponse`
- `export class CachePolicy`
- `export class CacheEntry`
- `export class CacheableResponse`
- `export class HookEntry`
- `export class CacheableRequest`
- `export fn parseWithWhatwg(raw: &[]u8): !ParsedUrl;`
- `export fn normalizeUrlObject(u: ParsedUrl): ParsedUrl;`
- `export fn formatNormalizedUrl(alloc: std.mem.Allocator, u: ParsedUrl): ![]u8;`
