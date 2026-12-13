# aws4fetch@1.0.20 (Agent Quickref)

> AWS Signature Version 4 (SigV4) request signer and presigned URL generator | License: MIT
> Import: `import { ... } from "aws4fetch";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class Header`
- `export class QueryParam`
- `export class ServiceRegion`
- `export class SignOptions`
- `export class SignedRequest`
- `export class ParsedUrl`
- `export class AwsV4Signer`
- `export class AwsClient`

## Functions
- `export fn mapHostService(svc: &[]u8): &[]u8;`
- `export fn isUnsignableHeader(lower: &[]u8): bool;`
- `export fn hmacSha256(key: &[]u8, msg: &[]u8): [32]u8;`
- `export fn sha256Hex(data: &[]u8): [64]u8;`
- `export fn buf2hex(bytes: &[32]u8): [64]u8;`
- `export fn isUnreserved(c: u8): bool;`
- `export fn encodeRfc3986(alloc: std.mem.Allocator, input: &[]u8, keep_slash: bool): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn percentDecode(alloc: std.mem.Allocator, input: &[]u8, plus_as_space: bool): ![]u8;`
- `export fn endsWithDashDigit(s: &[]u8): bool;`
- `export fn guessServiceRegion(hostname: &[]u8, pathname: &[]u8, amz_target: (&[]u8)?): ServiceRegion;`
- `export fn parseUrl(raw: &[]u8): ParsedUrl;`
- `export fn headerLess(_: void, a: Header, b: Header): bool;`
- `export fn queryLess(_: void, a: QueryParam, b: QueryParam): bool;`
- `export fn collapseSpaces(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
