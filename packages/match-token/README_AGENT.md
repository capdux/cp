# match-token@0.35.0 (Agent Quickref)

> HTML5 tree-builder match_token!() macro parser, validator, and Rust match expander (CP port of crates.io/match_token) | License: MIT OR Apache-2.0
> Import: `import { ... } from "match-token";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TagKind`
- `export class Tag`
- `export enum LhsKind`
- `export enum RhsKind`
- `export class MatchTokenArm`
- `export class MatchToken`

## Functions
- `export fn skipWs(src: &[]u8, pos: usize): usize;`
- `export fn isIdentChar(c: u8): bool;`
- `export fn parseTag(src: &[]u8, pos: usize): !struct { tag: Tag, next: usize };`
- `export fn scanRhsExpr(src: &[]u8, pos: usize): struct { expr: []const u8, next: usize };`
- `export fn parseMatchToken(allocator: std.mem.Allocator, src: &[]u8): !MatchToken;`
- `export fn makeTagPattern(allocator: std.mem.Allocator, binding: (&[]u8)?, tag: Tag): ![]u8;`
- `export fn hasSeenTag(seen: &[]Tag, tag: Tag): bool;`
- `export fn expandMatchToken(allocator: std.mem.Allocator, mt: MatchToken): ![]u8;`
- `export fn matchToken(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
