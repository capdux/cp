[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# minipass-fetch

> Version: `6.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minipass-based Fetch API implementation with Headers, Request, Response, Body, Blob, data: URI decoding, redirect handling, and FetchError/AbortError

## Install & Import

```bash
cap add minipass-fetch
```

```cp
import { isRedirect } from "minipass-fetch";
```

## Core Exported API

- `export class MockRoute`
- `export fn isRedirect(code: u16): bool;`
- `export fn acceptsEncoding(acceptHeader: string?, encoding: string): bool;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn decodePercent(allocator: std.mem.Allocator, input: string): ![]u8;`
- `export fn fetchDataUri(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;`
- `export fn resolveRedirectUrl(allocator: std.mem.Allocator, base: &ParsedUrl, location: string): !string;`
- `export fn findMockRoute(routes: &[]MockRoute, url: string): MockRoute?;`
- `export fn fetchWithRoutes(allocator: std.mem.Allocator, urlStr: string, init: RequestInit, routes: &[]MockRoute): !Response;`
- `export fn fetch(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;`
- `export fn fetchSync(allocator: std.mem.Allocator, urlStr: string, init: RequestInit): !Response;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`minipass-fetch@6.0.1`) (https://github.com/npm/minipass-fetch), License: MIT
