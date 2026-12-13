// Type definitions for CP

export enum TagKind {
    StartTag,
    EndTag
}

export class Tag {
    kind: TagKind,
    name: (&[]u8)?,
    fn eql(other: Tag): bool;
    fn isWildcard(): bool;
}

export enum LhsKind {
    Tags,
    Pattern
}

export enum RhsKind {
    Expression,
    Else
}

export class MatchTokenArm {
    binding: (&[]u8)?,
    lhs_kind: LhsKind,
    tags: []Tag,
    pattern: &[]u8,
    rhs_kind: RhsKind,
    expr: &[]u8,
}

export class MatchToken {
    ident: &[]u8,
    arms: []MatchTokenArm,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn skipWs(src: &[]u8, pos: usize): usize;
export fn isIdentChar(c: u8): bool;
export fn parseTag(src: &[]u8, pos: usize): !struct { tag: Tag, next: usize };
export fn scanRhsExpr(src: &[]u8, pos: usize): struct { expr: []const u8, next: usize };
export fn parseMatchToken(allocator: std.mem.Allocator, src: &[]u8): !MatchToken;
export fn makeTagPattern(allocator: std.mem.Allocator, binding: (&[]u8)?, tag: Tag): ![]u8;
export fn hasSeenTag(seen: &[]Tag, tag: Tag): bool;
export fn expandMatchToken(allocator: std.mem.Allocator, mt: MatchToken): ![]u8;
export fn matchToken(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
