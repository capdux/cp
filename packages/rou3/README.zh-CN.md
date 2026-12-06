[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# rou3

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lightweight and fast radix-tree HTTP router (npm rou3 1:1 port in pure CP)

## 安装与导入

```bash
cap add rou3
```

```cp
import { freeMatchedRoutes } from "rou3";
```

## 核心导出 API

- `export enum RouteComparison`
- `export enum SegmentKind`
- `export enum SegTokenKind`
- `export enum ShapeAtomKind`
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
- `export fn isPlainTextSegment(seg: &[]u8): bool;`
- `export fn dotSegments(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn classifySegment(segment: &[]u8): SegmentKind;`
- `export fn isPlainParamSegment(segment: &[]u8): bool;`
- `export fn isValidParamName(name: &[]u8): bool;`
- `export fn compileSegmentMatcher(allocator: std.mem.Allocator, segment: &[]u8, unnamed_start: usize, next_unnamed_out: &mut usize): !SegmentMatcher;`
- `export fn classifyConstraintBody(inner: &[]u8): ClassifiedConstraint;`
- `export fn findClosingParen(s: &[]u8, open_idx: usize): usize?;`
- `export fn expandFirstGroup(allocator: std.mem.Allocator, path: &[]u8): !([][]u8)?;`
- `export fn rewriteStarGroups(allocator: std.mem.Allocator, path: &[]u8): ![]u8;`
- `export fn expandSegmentModifiers(allocator: std.mem.Allocator, segments: &[][]u8): !([][]u8)?;`
- `export fn joinSegmentsExcept(allocator: std.mem.Allocator, segments: &[][]u8, skip_idx: usize): ![]u8;`
- `export fn joinSegmentsReplace(allocator: std.mem.Allocator, segments: &[][]u8, rep_idx: usize, replacement: &[]u8): ![]u8;`
- `export fn joinSegmentsAll(allocator: std.mem.Allocator, segments: &[][]u8): ![]u8;`
- `export fn addRoute(ctx: &mut RouterContext, method: &[]u8, path: &[]u8, data: &[]u8): !void;`
- `export fn addExpanded(ctx: &mut RouterContext, method: &[]u8, path: &[]u8, data: &[]u8, route_id: &[]u8, variant_tok: &mut u64): !void;`
- 完整签名请参阅 [src/index.d.cp](./src/index.d.cp)

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`rou3@1.0.0`)，许可证：MIT
