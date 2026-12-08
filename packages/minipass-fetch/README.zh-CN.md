[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# minipass-fetch

> 版本：`6.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Minipass-based Fetch API implementation with Headers, Request, Response, Body, Blob, data: URI decoding, redirect handling, and FetchError/AbortError

## 安装与导入

```bash
cap add minipass-fetch
```

```cp
import { isRedirect } from "minipass-fetch";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`npm` (`minipass-fetch@6.0.1`)，许可证：MIT
