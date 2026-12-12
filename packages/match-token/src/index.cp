// Source: crates.io/match_token@0.35.0 (https://github.com/servo/html5ever, MIT OR Apache-2.0) | Upstream LOC: 369 -> CP LOC: 413 (111.9%)
// HTML5 tree-builder `match_token!(token { ... })` macro parser, validator, and Rust match expander.

const std = @import("std");

pub const MatchTokenError = error{
    MissingTargetIdent,
    MissingBraceBlock,
    MissingArrow,
    InvalidTagSyntax,
    EmptyTagArm,
    DuplicateTag,
    ElseWithOrdinaryPattern,
    ElseWithWildcardTag,
    OrdinaryPatternAfterWildcard,
    SpecificTagAfterWildcard,
    WildcardMustAppearAlone,
    EmptyArms,
    LastArmHasBinding,
    LastArmHasTags,
    LastArmUsesElse,
    OutOfMemory,
};

pub enum TagKind {
    StartTag,
    EndTag,
}

/// HTML tag matcher (`<html>`, `</head>`, `<_>`, `</_>`). `name == null` represents a wildcard.
pub struct Tag {
    pub kind: TagKind,
    pub name: ([]const u8)?,

    pub fn eql(other: Tag): bool {
        if (_.kind != other.kind) return false;
        if (_.name == null and other.name == null) return true;
        if (_.name == null or other.name == null) return false;
        return std.mem.eql(u8, _.name.?, other.name.?);
    }

    pub fn isWildcard(): bool {
        return _.name == null;
    }
}

pub enum LhsKind {
    Tags,
    Pattern,
}

pub enum RhsKind {
    Expression,
    Else,
}

pub struct MatchTokenArm {
    pub binding: ([]const u8)?,
    pub lhs_kind: LhsKind,
    pub tags: []Tag,
    pub pattern: []const u8,
    pub rhs_kind: RhsKind,
    pub expr: []const u8,
}

pub struct MatchToken {
    pub ident: []const u8,
    pub arms: []MatchTokenArm,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.arms.len) {
            if (_.arms[i].tags.len > 0) allocator.free(_.arms[i].tags);
            i += 1;
        }
        allocator.free(_.arms);
    }
}

fn skipWs(src: []const u8, pos: usize): usize {
    let i = pos;
    while (i < src.len and (src[i] == ' ' or src[i] == '\t' or src[i] == '\r' or src[i] == '\n')) {
        i += 1;
    }
    return i;
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_' or c == '-';
}

/// Parse a single `<tag>`, `</tag>`, `<_>`, or `</_>` token starting at `pos`.
pub fn parseTag(src: []const u8, pos: usize): !struct { tag: Tag, next: usize } {
    let i = skipWs(src, pos);
    if (i >= src.len or src[i] != '<') return MatchTokenError.InvalidTagSyntax;
    i += 1;
    i = skipWs(src, i);
    let kind: TagKind = .StartTag;
    if (i < src.len and src[i] == '/') {
        kind = .EndTag;
        i += 1;
        i = skipWs(src, i);
    }
    const start = i;
    while (i < src.len and isIdentChar(src[i])) : (i += 1) {}
    if (i == start) return MatchTokenError.InvalidTagSyntax;
    const raw_name = src[start..i];
    i = skipWs(src, i);
    if (i >= src.len or src[i] != '>') return MatchTokenError.InvalidTagSyntax;
    i += 1;
    const name: ([]const u8)? = if (std.mem.eql(u8, raw_name, "_")) null else raw_name;
    return .{ .tag = .{ .kind = kind, .name = name }, .next = i };
}

/// Scan balanced `{ ... }` or expression up to a top-level comma or closing brace.
fn scanRhsExpr(src: []const u8, pos: usize): struct { expr: []const u8, next: usize } {
    let i = skipWs(src, pos);
    const start = i;
    let depth_brace: usize = 0;
    let depth_paren: usize = 0;
    let depth_brack: usize = 0;
    let in_str = false;
    while (i < src.len) {
        const c = src[i];
        if (in_str) {
            if (c == '\\' and i + 1 < src.len) {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '"') {
            in_str = true;
            i += 1;
            continue;
        }
        if (c == '{') {
            depth_brace += 1;
        } else if (c == '}') {
            if (depth_brace == 0) break;
            depth_brace -= 1;
            if (depth_brace == 0 and depth_paren == 0 and depth_brack == 0 and src[start] == '{') {
                i += 1;
                break;
            }
        } else if (c == '(') {
            depth_paren += 1;
        } else if (c == ')') {
            if (depth_paren > 0) depth_paren -= 1;
        } else if (c == '[') {
            depth_brack += 1;
        } else if (c == ']') {
            if (depth_brack > 0) depth_brack -= 1;
        } else if (c == ',' and depth_brace == 0 and depth_paren == 0 and depth_brack == 0) {
            break;
        }
        i += 1;
    }
    const expr = std.mem.trim(u8, src[start..i], " \t\r\n");
    let next = skipWs(src, i);
    if (next < src.len and src[next] == ',') next += 1;
    return .{ .expr = expr, .next = next };
}

/// Parse `token { arm1, arm2, ... }` into a `MatchToken` AST.
pub fn parseMatchToken(allocator: std.mem.Allocator, src: []const u8): !MatchToken {
    let i = skipWs(src, 0);
    const id_start = i;
    while (i < src.len and isIdentChar(src[i])) : (i += 1) {}
    if (i == id_start) return MatchTokenError.MissingTargetIdent;
    const ident = src[id_start..i];

    i = skipWs(src, i);
    if (i >= src.len or src[i] != '{') return MatchTokenError.MissingBraceBlock;
    const body_start = i + 1;
    let end = src.len;
    while (end > body_start) {
        end -= 1;
        if (src[end] == '}') break;
    }
    if (end <= body_start or src[end] != '}') return MatchTokenError.MissingBraceBlock;
    const body = src[body_start..end];

    let arms: std.ArrayListUnmanaged(MatchTokenArm) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < arms.items.len) {
            if (arms.items[k].tags.len > 0) allocator.free(arms.items[k].tags);
            k += 1;
        }
        arms.deinit(allocator);
    }

    let p: usize = 0;
    while (true) {
        p = skipWs(body, p);
        if (p >= body.len) break;

        // Optional `binding @` prefix
        let binding: ([]const u8)? = null;
        if (isIdentChar(body[p])) {
            let q = p;
            while (q < body.len and isIdentChar(body[q])) : (q += 1) {}
            const after_id = skipWs(body, q);
            if (after_id < body.len and body[after_id] == '@') {
                binding = body[p..q];
                p = skipWs(body, after_id + 1);
            }
        }

        // LHS: tag sequence `<...>` or ordinary pattern up to `=>`
        let lhs_kind: LhsKind = .Pattern;
        let empty_tags_buf: [1]Tag = .{.{ .kind = .StartTag, .name = null }};
        let tags_slice: []Tag = empty_tags_buf[0..0];
        let pat_slice: []const u8 = "";

        if (p < body.len and body[p] == '<') {
            lhs_kind = .Tags;
            let tag_list: std.ArrayListUnmanaged(Tag) = .empty;
            errdefer tag_list.deinit(allocator);
            while (true) {
                p = skipWs(body, p);
                if (p + 1 < body.len and body[p] == '=' and body[p + 1] == '>') break;
                const parsed = try parseTag(body, p);
                try tag_list.append(allocator, parsed.tag);
                p = parsed.next;
            }
            tags_slice = try tag_list.toOwnedSlice(allocator);
        } else {
            const pat_start = p;
            let arrow_pos: usize? = null;
            while (p + 1 < body.len) {
                if (body[p] == '=' and body[p + 1] == '>') {
                    arrow_pos = p;
                    break;
                }
                p += 1;
            }
            const ap = arrow_pos orelse return MatchTokenError.MissingArrow;
            pat_slice = std.mem.trim(u8, body[pat_start..ap], " \t\r\n");
            p = ap;
        }

        if (p + 1 >= body.len or body[p] != '=' or body[p + 1] != '>') {
            if (tags_slice.len > 0) allocator.free(tags_slice);
            return MatchTokenError.MissingArrow;
        }
        p = skipWs(body, p + 2);

        // RHS: `else,` or expression
        let rhs_kind: RhsKind = .Expression;
        let expr_slice: []const u8 = "";
        if (std.mem.startsWith(u8, body[p..], "else") and (p + 4 == body.len or !isIdentChar(body[p + 4]))) {
            rhs_kind = .Else;
            p = skipWs(body, p + 4);
            if (p < body.len and body[p] == ',') p += 1;
        } else {
            const scanned = scanRhsExpr(body, p);
            expr_slice = scanned.expr;
            p = scanned.next;
        }

        try arms.append(allocator, .{
            .binding = binding,
            .lhs_kind = lhs_kind,
            .tags = tags_slice,
            .pattern = pat_slice,
            .rhs_kind = rhs_kind,
            .expr = expr_slice,
        });
    }

    return .{ .ident = ident, .arms = try arms.toOwnedSlice(allocator) };
}

/// Format a `crate::tree_builder::types::Token::Tag(...)` pattern for a single HTML `Tag`.
pub fn makeTagPattern(allocator: std.mem.Allocator, binding: ([]const u8)?, tag: Tag): ![]u8 {
    const kind_str = switch (tag.kind) {
        .StartTag => "crate::tokenizer::StartTag",
        .EndTag => "crate::tokenizer::EndTag",
    };
    const bind_prefix = if (b := binding) try std.fmt.allocPrint(allocator, "{s} @ ", .{b}) else try allocator.dupe(u8, "");
    defer allocator.free(bind_prefix);

    if (n := tag.name) {
        return std.fmt.allocPrint(
            allocator,
            "crate::tree_builder::types::Token::Tag({s}crate::tokenizer::Tag {{ kind: {s}, name: local_name!(\"{s}\"), .. }})",
            .{ bind_prefix, kind_str, n },
        );
    }
    return std.fmt.allocPrint(
        allocator,
        "crate::tree_builder::types::Token::Tag({s}crate::tokenizer::Tag {{ kind: {s}, .. }})",
        .{ bind_prefix, kind_str },
    );
}

fn hasSeenTag(seen: []const Tag, tag: Tag): bool {
    let i: usize = 0;
    while (i < seen.len) {
        if (seen[i].eql(tag)) return true;
        i += 1;
    }
    return false;
}

/// Expand a parsed `MatchToken` into the generated Rust `match` expression.
pub fn expandMatchToken(allocator: std.mem.Allocator, mt: MatchToken): ![]u8 {
    if (mt.arms.len == 0) return MatchTokenError.EmptyArms;

    const last_arm = mt.arms[mt.arms.len - 1];
    if (last_arm.binding != null) return MatchTokenError.LastArmHasBinding;
    if (last_arm.lhs_kind == .Tags) return MatchTokenError.LastArmHasTags;
    if (last_arm.rhs_kind == .Else) return MatchTokenError.LastArmUsesElse;

    let seen: std.ArrayListUnmanaged(Tag) = .empty;
    defer seen.deinit(allocator);
    let arms_code: std.ArrayListUnmanaged(u8) = .empty;
    defer arms_code.deinit(allocator);
    let wild_excluded: std.ArrayListUnmanaged(u8) = .empty;
    defer wild_excluded.deinit(allocator);
    let wild_arms: std.ArrayListUnmanaged(u8) = .empty;
    defer wild_arms.deinit(allocator);
    let has_wildcards = false;

    let idx: usize = 0;
    while (idx + 1 < mt.arms.len) {
        const arm = mt.arms[idx];
        if (arm.lhs_kind == .Pattern) {
            if (arm.rhs_kind == .Else) return MatchTokenError.ElseWithOrdinaryPattern;
            if (has_wildcards) return MatchTokenError.OrdinaryPatternAfterWildcard;
            try arms_code.appendSlice(allocator, "    ");
            if (b := arm.binding) {
                try arms_code.appendSlice(allocator, b);
                try arms_code.appendSlice(allocator, " @ ");
            }
            try arms_code.appendSlice(allocator, arm.pattern);
            try arms_code.appendSlice(allocator, " => ");
            try arms_code.appendSlice(allocator, arm.expr);
            try arms_code.appendSlice(allocator, ",\n");
        } else if (arm.rhs_kind == .Else) {
            let t: usize = 0;
            while (t < arm.tags.len) {
                const tag = arm.tags[t];
                if (hasSeenTag(seen.items, tag)) return MatchTokenError.DuplicateTag;
                if (tag.isWildcard()) return MatchTokenError.ElseWithWildcardTag;
                try seen.append(allocator, tag);
                const pat = try makeTagPattern(allocator, null, tag);
                defer allocator.free(pat);
                try wild_excluded.appendSlice(allocator, "            ");
                try wild_excluded.appendSlice(allocator, pat);
                try wild_excluded.appendSlice(allocator, " => false,\n");
                t += 1;
            }
        } else {
            if (arm.tags.len == 0) return MatchTokenError.EmptyTagArm;
            let wildcard_state: u8 = 0; // 0 = unset, 1 = specific, 2 = wildcard
            let t: usize = 0;
            while (t < arm.tags.len) {
                const tag = arm.tags[t];
                if (hasSeenTag(seen.items, tag)) return MatchTokenError.DuplicateTag;
                try seen.append(allocator, tag);
                if (!tag.isWildcard()) {
                    if (wildcard_state == 2) return MatchTokenError.WildcardMustAppearAlone;
                    if (has_wildcards) return MatchTokenError.SpecificTagAfterWildcard;
                    if (wildcard_state == 1) {
                        try arms_code.appendSlice(allocator, " | ");
                    } else {
                        try arms_code.appendSlice(allocator, "    ");
                    }
                    const pat = try makeTagPattern(allocator, arm.binding, tag);
                    defer allocator.free(pat);
                    try arms_code.appendSlice(allocator, pat);
                    wildcard_state = 1;
                } else {
                    if (wildcard_state != 0) return MatchTokenError.WildcardMustAppearAlone;
                    wildcard_state = 2;
                    has_wildcards = true;
                    const pat = try makeTagPattern(allocator, arm.binding, tag);
                    defer allocator.free(pat);
                    try wild_arms.appendSlice(allocator, "            (true, ");
                    try wild_arms.appendSlice(allocator, pat);
                    try wild_arms.appendSlice(allocator, ") => ");
                    try wild_arms.appendSlice(allocator, arm.expr);
                    try wild_arms.appendSlice(allocator, ",\n");
                }
                t += 1;
            }
            if (wildcard_state == 1) {
                try arms_code.appendSlice(allocator, " => ");
                try arms_code.appendSlice(allocator, arm.expr);
                try arms_code.appendSlice(allocator, ",\n");
            }
        }
        idx += 1;
    }

    return std.fmt.allocPrint(
        allocator,
        "match {s} {{\n{s}    last_arm_token => {{\n        let enable_wildcards = match last_arm_token {{\n{s}            _ => true,\n        }};\n        match (enable_wildcards, last_arm_token) {{\n{s}            (_, {s}) => {s},\n        }}\n    }}\n}}",
        .{ mt.ident, arms_code.items, wild_excluded.items, wild_arms.items, last_arm.pattern, last_arm.expr },
    );
}

/// Convenience entry point matching upstream `match_token!(input)`: parse and expand.
pub fn matchToken(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let mt = try parseMatchToken(allocator, input);
    defer mt.deinit(allocator);
    return expandMatchToken(allocator, mt);
}
