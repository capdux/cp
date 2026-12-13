[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# match-token

> 版本：`0.35.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

HTML5 tree-builder match_token!() macro parser, validator, and Rust match expander (CP port of crates.io/match_token)

## 安装与导入

```bash
cap add match-token
```

```cp
import { skipWs } from "match-token";
```

## 核心导出 API

- `export enum TagKind`
- `export class Tag`
- `export enum LhsKind`
- `export enum RhsKind`
- `export class MatchTokenArm`
- `export class MatchToken`
- `export fn skipWs(src: &[]u8, pos: usize): usize;`
- `export fn isIdentChar(c: u8): bool;`
- `export fn parseTag(src: &[]u8, pos: usize): !struct { tag: Tag, next: usize };`
- `export fn scanRhsExpr(src: &[]u8, pos: usize): struct { expr: []const u8, next: usize };`
- `export fn parseMatchToken(allocator: std.mem.Allocator, src: &[]u8): !MatchToken;`
- `export fn makeTagPattern(allocator: std.mem.Allocator, binding: (&[]u8)?, tag: Tag): ![]u8;`
- `export fn hasSeenTag(seen: &[]Tag, tag: Tag): bool;`
- `export fn expandMatchToken(allocator: std.mem.Allocator, mt: MatchToken): ![]u8;`
- `export fn matchToken(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
