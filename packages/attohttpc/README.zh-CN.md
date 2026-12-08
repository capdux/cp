[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# attohttpc

> 版本：`0.32.0` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Small, lightweight synchronous HTTP/1.1 client with multipart, chunked transfer, proxy, redirect, and session support (1:1 port of crates.io/attohttpc)

## 安装与导入

```bash
cap add attohttpc
```

```cp
import { get } from "attohttpc";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`attohttpc@0.32.0`)，许可证：MPL-2.0
