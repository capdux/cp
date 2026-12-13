[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# get-uri

> Version: `8.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns a readable payload/stream from a URI string supporting data:, file:, ftp:, http:, and https: protocols with caching

## Install & Import

```bash
cap add get-uri
```

```cp
import { isValidProtocol } from "get-uri";
```

## Core Exported API

- `export enum Protocol`
- `export class HttpHeader`
- `export class HttpResponse`
- `export class UriResult`
- `export class FtpEndpoint`
- `export class FtpResponse`
- `export class GetUriOptions`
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
## Upstream Source & License

- **Upstream**: `npm` (`get-uri@8.0.2`) (https://github.com/TooTallNate/proxy-agents), License: MIT
