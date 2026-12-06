# rou3@1.0.0 (Agent Quickref)

> Lightweight and fast radix-tree HTTP router (npm rou3 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "rou3";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum RouteComparison`
- `export enum SegmentKind`
- `export enum SegTokenKind`
- `export enum ShapeAtomKind`

## Functions
- `export fn freeMatchedRoutes(allocator: std.mem.Allocator, list: []MatchedRoute);`
- `export fn charMatchesCharset(c: u8, spec: &[]u8): bool;`
- `export fn sliceMatchesToken(tok: SegToken, slice: &[]u8): bool;`
- `export fn matchTokens(tokens: &[]SegToken, tok_idx: usize, seg: &[]u8, seg_pos: usize, params: (&mut RouteParams)?, join_slash: bool): bool;`
- `export fn createRouter(allocator: std.mem.Allocator): !RouterContext;`
- `export fn isAlphaChar(c: u8): bool;`
- `export fn isDigitChar(c: u8): bool;`
- `export fn isWordChar(c: u8): bool;`
- `export fn isHexChar(c: u8): bool;`
- `export fn toUpperAscii(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn toGroupName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;`
- `export fn fromGroupName(allocator: std.mem.Allocator, key: &[]u8): ![]u8;`
- `export fn formatUnnamedIndex(allocator: std.mem.Allocator, index: usize): ![]u8;`
- `export fn needsLiteralEncode(c: u8): bool;`
- `export fn encodeLiteral(allocator: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn absolutePattern(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn normalizePath(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn splitPath(allocator: std.mem.Allocator, path: &[]u8): ![]&[]u8;`
- `export fn splitRouteOwned(allocator: std.mem.Allocator, path: &[]u8): ![][]u8;`
- `export fn freeStringSlice(allocator: std.mem.Allocator, list: [][]u8);`
- `export fn encodeEscapes(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn decodeEscapes(allocator: std.mem.Allocator, segment: &[]u8, prefix: &[]u8): ![]u8;`
- `export fn checkConstraints(route: &[]u8): !void;`
- `export fn isDotSeg(seg: &[]u8): u8;`
- *(+64 more in `src/index.d.cp`)*
