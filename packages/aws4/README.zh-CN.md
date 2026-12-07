[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# aws4

> 版本：`1.13.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

AWS Signature Version 4 HTTP request signer with canonical request, string-to-sign, HMAC-SHA256 signing key LRU cache, Authorization header, and presigned query

## 安装与导入

```bash
cap add aws4
```

```cp
import { getEnv } from "aws4";
```

## 核心导出 API

- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn toHexLower(digest: [32]u8): [64]u8;`
- `export fn sha256Hex(data: &[]u8): [64]u8;`
- `export fn hmacSha256Hex(key: &[]u8, data: &[]u8): [64]u8;`
- `export fn isUnreserved(c: u8): bool;`
- `export fn encodeRfc3986(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn percentDecode(alloc: std.mem.Allocator, input: &[]u8, plus_to_space: bool): ![]u8;`
- `export fn matchHost(host_in: &[]u8): HostMatch;`
- `export fn isSingleRegion(service: &[]u8, region: &[]u8): bool;`
- `export fn createHost(alloc: std.mem.Allocator, service: &[]u8, region: &[]u8): ![]u8;`
- `export fn isIgnoredHeader(name_lower: &[]u8, extra_ignore: &[]&[]u8, extra_include: &[]&[]u8): bool;`
- `export fn deriveSigningKey(alloc: std.mem.Allocator, secret_access_key: &[]u8, date_stamp: &[]u8, region: &[]u8, service: &[]u8, cache: (&mut LruCache)?): ![32]u8;`
- `export fn deriveSigningKeyUncached(alloc: std.mem.Allocator, secret: &[]u8, date_stamp: &[]u8, region: &[]u8, service: &[]u8): ![32]u8;`
- `export fn collapseWhitespace(alloc: std.mem.Allocator, val: &[]u8): ![]u8;`
- `export fn headerLessThan(_ctx: void, a: Header, b: Header): bool;`
- `export fn queryPairLessThan(_ctx: void, a: QueryPair, b: QueryPair): bool;`
- `export fn findHeader(list: &[]Header, name: &[]u8): (&[]u8)?;`
- `export fn appendOwnedHeader(alloc: std.mem.Allocator, list: &mut std.ArrayList(Header), name: &[]u8, value: &[]u8): !void;`
- `export fn canonicalizePath(alloc: std.mem.Allocator, raw_path: &[]u8, is_s3: bool, do_not_encode: bool): ![]u8;`
- `export fn sign(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials): !SignedRequest;`
- `export fn signWithCache(alloc: std.mem.Allocator, opts: SignOptions, creds: Credentials, cache: (&mut LruCache)?): !SignedRequest;`
