# aws-sign2@0.7.0 (Agent Quickref)

> AWS S3 v2 request signing (HMAC-SHA1, canonicalizeHeaders, canonicalizeResource, stringToSign) | License: Apache-2.0
> Import: `import { ... } from "aws-sign2";` | Full types: `src/index.d.cp`

## Functions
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
