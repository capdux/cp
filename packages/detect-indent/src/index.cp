// Source: npm/detect-indent@7.0.2 (https://github.com/sindresorhus/detect-indent, MIT) | Upstream LOC: 163 -> CP LOC: 169 (103.7%)
const std = @import("std");

pub const INDENT_TYPE_SPACE: []const u8 = "space";
pub const INDENT_TYPE_TAB: []const u8 = "tab";

pub enum IndentType { space, tab }

pub fn indentTypeToString(kind: IndentType) -> []const u8 {
    return if (kind == .space) INDENT_TYPE_SPACE else INDENT_TYPE_TAB;
}

pub struct Indent {
    pub kind: (IndentType)? = null,
    pub kindName: ([]const u8)? = null,
    pub amount: usize = 0,
    pub indent: []u8,
    pub owned: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            allocator.free(_.indent);
            _.owned = false;
        }
    }
}

pub struct DecodedIndentsKey {
    pub kind: IndentType,
    pub amount: usize,
}

struct IndentEntry {
    kind: IndentType,
    amount: usize,
    usedCount: usize = 1,
    weight: usize = 0,
}

pub fn shouldIgnoreSingleSpace(ignoreSingleSpaces: bool, indentKind: IndentType, value: usize) -> bool {
    return ignoreSingleSpaces && indentKind == .space && value == 1;
}

pub fn encodeIndentsKey(allocator: std.mem.Allocator, indentKind: IndentType, indentAmount: usize) -> ![]u8 {
    const prefix: u8 = if (indentKind == .space) 's' else 't';
    return try std.fmt.allocPrint(allocator, "{c}{d}", .{ prefix, indentAmount });
}

pub fn decodeIndentsKey(indentsKey: []const u8) -> !DecodedIndentsKey {
    if (indentsKey.len < 2) return error.InvalidIndentKey;
    const kind: IndentType = if (indentsKey[0] == 's') .space else .tab;
    const amount = try std.fmt.parseInt(usize, indentsKey[1..], 10);
    return DecodedIndentsKey{ .kind = kind, .amount = amount };
}

pub fn makeIndentString(allocator: std.mem.Allocator, kind: IndentType, amount: usize) -> ![]u8 {
    const buf = try allocator.alloc(u8, amount);
    @memset(buf, if (kind == .space) ' ' else '\t');
    return buf;
}

fn matchLeadingIndent(line: []const u8) -> (DecodedIndentsKey)? {
    if (line.len == 0) return null;
    const ch = line[0];
    if (ch != ' ' && ch != '\t') return null;
    let count: usize = 0;
    while (count < line.len && line[count] == ch) count += 1;
    return DecodedIndentsKey{ .kind = if (ch == ' ') .space else .tab, .amount = count };
}

fn makeIndentsMap(allocator: std.mem.Allocator, text: []const u8, ignoreSingleSpaces: bool) -> !std.ArrayListUnmanaged(IndentEntry) {
    let indents: std.ArrayListUnmanaged(IndentEntry) = .{};
    errdefer indents.deinit(allocator);

    let previousSize: usize = 0;
    let previousIndentType: (IndentType)? = null;
    let currentKey: (DecodedIndentsKey)? = null;

    let lineStart: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        if (pos == text.len || text[pos] == '\n') {
            const line = text[lineStart..pos];
            lineStart = pos + 1;
            if (line.len > 0) {
                if (m := matchLeadingIndent(line)) {
                    if (shouldIgnoreSingleSpace(ignoreSingleSpaces, m.kind, m.amount)) {
                        pos += 1;
                        continue;
                    }
                    if (previousIndentType == null || previousIndentType.? != m.kind) previousSize = 0;
                    previousIndentType = m.kind;

                    let useCount: usize = 1;
                    let weight: usize = 0;
                    const diff: i64 = @as(i64, @intCast(m.amount)) - @as(i64, @intCast(previousSize));
                    previousSize = m.amount;

                    if (diff == 0) {
                        useCount = 0;
                        weight = 1;
                    } else {
                        const absDiff: usize = @intCast(if (diff < 0) -diff else diff);
                        if (shouldIgnoreSingleSpace(ignoreSingleSpaces, m.kind, absDiff)) {
                            pos += 1;
                            continue;
                        }
                        currentKey = DecodedIndentsKey{ .kind = m.kind, .amount = absDiff };
                    }

                    if (key := currentKey) {
                        let found = false;
                        for (*entry of indents.items) {
                            if (entry.kind == key.kind && entry.amount == key.amount) {
                                entry.usedCount += useCount;
                                entry.weight += weight;
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            try indents.append(allocator, IndentEntry{ .kind = key.kind, .amount = key.amount });
                        }
                    }
                } else {
                    previousSize = 0;
                    previousIndentType = null;
                }
            }
        }
        pos += 1;
    }
    return indents;
}

fn getMostUsedKey(indents: []const IndentEntry) -> (DecodedIndentsKey)? {
    let result: (DecodedIndentsKey)? = null;
    let maxUsed: usize = 0;
    let maxWeight: usize = 0;
    for (entry of indents) {
        if (entry.usedCount > maxUsed || (entry.usedCount == maxUsed && entry.weight > maxWeight)) {
            maxUsed = entry.usedCount;
            maxWeight = entry.weight;
            result = DecodedIndentsKey{ .kind = entry.kind, .amount = entry.amount };
        }
    }
    return result;
}

pub fn detectIndent(allocator: std.mem.Allocator, text: []const u8) -> !Indent {
    let indents = try makeIndentsMap(allocator, text, true);
    if (indents.items.len == 0) {
        indents.deinit(allocator);
        indents = try makeIndentsMap(allocator, text, false);
    }
    defer indents.deinit(allocator);

    if (key := getMostUsedKey(indents.items)) {
        const indentBuf = try makeIndentString(allocator, key.kind, key.amount);
        return Indent{
            .kind = key.kind,
            .kindName = indentTypeToString(key.kind),
            .amount = key.amount,
            .indent = indentBuf,
            .owned = true,
        };
    }
    return Indent{ .indent = try allocator.alloc(u8, 0), .owned = true };
}
