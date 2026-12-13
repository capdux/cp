// Core error types, `escapeTestName`, `TestCaseComment`, and `Modifier` mirroring `utils.rs`, `comment.rs`, `modifier.rs`.

const std = @import("std");

pub const TestCaseCoreError = error{
    InvalidComment,
    UnknownModifier,
    InvalidModifierReason,
    MissingFatArrow,
    InvalidExpression,
    MalformedPanicMessage,
    InvalidComplexExpr,
    UnboundedRangeNotSupported,
    RangeBoundMustBeInt,
    HeterogeneousLiteralTypes,
    EmptyArgs,
    OutOfMemory,
};

pub fn isAsciiAlnum(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9');
}

pub fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

/// Escape an arbitrary string into a valid snake_case Rust test identifier,
/// matching `test_case_core::utils::escape_test_name` (including `"_empty"` and leading `"_"` for digits).
pub fn escapeTestName(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) return allocator.dupe(u8, "_empty");

    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(allocator);

    let last_under = false;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (isAsciiAlnum(c)) {
            last_under = false;
            try buf.append(allocator, std.ascii.toLower(c));
        } else {
            // Skip multi-byte UTF-8 continuation bytes so unicode arrows like `⟶` produce a single `_`
            if (c >= 0x80 and (c & 0xC0) == 0x80) {
                i += 1;
                continue;
            }
            if (!last_under) {
                last_under = true;
                try buf.append(allocator, '_');
            }
        }
        i += 1;
    }

    if (buf.items.len == 0) {
        try buf.appendSlice(allocator, "_empty");
        return buf.toOwnedSlice(allocator);
    }

    if (buf.items[0] != '_' and !isAsciiAlpha(buf.items[0])) {
        try buf.insert(allocator, 0, '_');
    }
    return buf.toOwnedSlice(allocator);
}

/// Optional `; "description"` comment at the end of `#[test_case(... ; "desc")]`.
pub struct TestCaseComment {
    pub comment: []const u8,

    pub static fn parse(raw: []const u8): !TestCaseComment {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len < 3 or t[0] != ';') return TestCaseCoreError.InvalidComment;
        const rest = std.mem.trim(u8, t[1..], " \t\r\n");
        if (rest.len < 2 or rest[0] != '"' or rest[rest.len - 1] != '"') {
            return TestCaseCoreError.InvalidComment;
        }
        return .{ .comment = rest[1 .. rest.len - 1] };
    }
}

/// Extra test modifier (`inconclusive`, `ignore`, `inconclusive["reason"]`, `ignore["reason"]`).
pub struct Modifier {
    pub reason: ([]const u8)?,

    pub static fn inconclusive(): Modifier {
        return .{ .reason = null };
    }

    pub static fn withReason(reason: []const u8): Modifier {
        return .{ .reason = reason };
    }

    pub fn formatAttribute(allocator: std.mem.Allocator): ![]u8 {
        if (r := _.reason) {
            return std.fmt.allocPrint(allocator, "#[ignore = \"{s}\"]", .{r});
        }
        return allocator.dupe(u8, "#[ignore]");
    }
}

pub struct ParsedModifiers {
    pub modifiers: []Modifier,
    pub rest: []const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.modifiers.len > 0) allocator.free(_.modifiers);
    }
}

/// Parse zero or more leading `inconclusive` / `ignore` modifiers (with optional `["reason"]`).
pub fn parseLeadingModifiers(allocator: std.mem.Allocator, raw: []const u8): !ParsedModifiers {
    let list: std.ArrayListUnmanaged(Modifier) = .empty;
    errdefer list.deinit(allocator);

    let s = std.mem.trimStart(u8, raw, " \t\r\n");
    while (true) {
        let matched_len: usize = 0;
        if (std.mem.startsWith(u8, s, "inconclusive") and (s.len == 12 or !isAsciiAlnum(s[12]))) {
            matched_len = 12;
        } else if (std.mem.startsWith(u8, s, "ignore") and (s.len == 6 or !isAsciiAlnum(s[6]))) {
            matched_len = 6;
        } else {
            break;
        }
        s = std.mem.trimStart(u8, s[matched_len..], " \t\r\n");
        if (s.len > 0 and s[0] == '[') {
            const close_b = std.mem.indexOfScalar(u8, s, ']') orelse return TestCaseCoreError.InvalidModifierReason;
            const inner = std.mem.trim(u8, s[1..close_b], " \t\r\n");
            if (inner.len < 2 or inner[0] != '"' or inner[inner.len - 1] != '"') {
                return TestCaseCoreError.InvalidModifierReason;
            }
            try list.append(allocator, Modifier.withReason(inner[1 .. inner.len - 1]));
            s = std.mem.trimStart(u8, s[close_b + 1 ..], " \t\r\n");
        } else {
            try list.append(allocator, Modifier.inconclusive());
        }
    }

    return .{ .modifiers = try list.toOwnedSlice(allocator), .rest = s };
}
