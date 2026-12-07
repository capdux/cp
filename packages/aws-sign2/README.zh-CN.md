[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# aws-sign2

> 版本：`0.7.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

AWS S3 v2 request signing (HMAC-SHA1, canonicalizeHeaders, canonicalizeResource, stringToSign)

## 安装与导入

```bash
cap add aws-sign2
```

```cp
import { hmacSha1 } from "aws-sign2";
```

## 核心导出 API

- `export fn hmacSha1(allocator: std.mem.Allocator, secret: &[]u8, payload: &[]u8): ![]u8;`
- `export fn stringToSign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;`
- `export fn queryStringToSign(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8;`
- `export fn sign(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;`
- `export fn signQuery(allocator: std.mem.Allocator, opts: QuerySignOptions): ![]u8;`
- `export fn authorization(allocator: std.mem.Allocator, opts: SignOptions): ![]u8;`
- `export fn sliceLessThan(_ctx: void, a: []u8, b: []u8): bool;`
- `export fn canonicalizeHeaders(allocator: std.mem.Allocator, headers: &[]Header): ![]u8;`
- `export fn isSubresourceKey(key: &[]u8): bool;`
- `export fn isUnreservedUriChar(c: u8): bool;`
- `export fn encodeUriComponent(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn canonicalizeResource(allocator: std.mem.Allocator, resource: &[]u8): ![]u8;`
