[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simple-get

> Version: `4.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lightweight HTTP request option normalizer, redirect policy engine, and method helpers (migrated from npm/simple-get@4.0.1)

## Install & Import

```bash
cap add simple-get
```

```cp
import { parseUrlParts } from "simple-get";
```

## Core Exported API

- `export class Header`
- `export class RequestOptions`
- `export class NormalizedRequest`
- `export fn parseUrlParts(raw: &[]u8): struct { protocol: []const u8, host: []const u8, path: []const u8 };`
- `export fn normalizeRequest(allocator: std.mem.Allocator, opts: RequestOptions): !NormalizedRequest;`
- `export fn applyRedirect(allocator: std.mem.Allocator, req: &mut NormalizedRequest, status_code: u16, location: &[]u8): !void;`
