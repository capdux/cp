[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# get-uri

> 版本：`8.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Returns a readable payload/stream from a URI string supporting data:, file:, ftp:, http:, and https: protocols with caching

## 安装与导入

```bash
cap add get-uri
```

```cp
import { isValidProtocol } from "get-uri";
```

## 核心导出 API

- `export enum Protocol`
- `export fn isValidProtocol(proto: string): bool;`
- `export fn parseProtocol(uri: string): Protocol?;`
- `export fn errorCodeName(err: GetUriError): string;`
- `export fn percentDecode(alloc: std.mem.Allocator, input: string): ![]u8;`
- `export fn fileUrlToPath(alloc: std.mem.Allocator, uri: string): ![]u8;`
- `export fn sha1Hex(alloc: std.mem.Allocator, input: string): ![]u8;`
- `export fn getDataUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;`
- `export fn getFileUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;`
- `export fn parseIntI64(s: string): i64?;`
- `export fn isCacheFresh(cache: HttpResponse, now_ms: i64): bool;`
- `export fn resolveRedirectUrl(alloc: std.mem.Allocator, base_url: string, location: string): ![]u8;`
- `export fn getHttpUri(alloc: std.mem.Allocator, uri: string, proto: Protocol, opts: GetUriOptions): !UriResult;`
- `export fn parseFtpUrl(alloc: std.mem.Allocator, uri: string): !FtpEndpoint;`
- `export fn getFtpUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;`
- `export fn getUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`get-uri@8.0.2`)，许可证：MIT
