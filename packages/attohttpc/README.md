[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# attohttpc

> Version: `0.32.0` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Small, lightweight synchronous HTTP/1.1 client with multipart, chunked transfer, proxy, redirect, and session support (1:1 port of crates.io/attohttpc)

## Install & Import

```bash
cap add attohttpc
```

```cp
import { get } from "attohttpc";
```

## Core Exported API

- `export fn get(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn post(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn put(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn delete(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn patch(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn head(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn options(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn connect(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`
- `export fn trace(allocator: std.mem.Allocator, base_url: &[]u8): !RequestBuilder;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`attohttpc@0.32.0`) (https://github.com/sbstp/attohttpc), License: MPL-2.0
