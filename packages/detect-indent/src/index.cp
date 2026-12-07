// Source: npm/detect-indent@7.0.2 (https://github.com/sindresorhus/detect-indent, MIT) | Upstream LOC: 163 -> CP LOC: 320 (196.3%)

const std = @import("std");

/// Constant string identifying space-based indentation.
pub const INDENT_TYPE_SPACE: []const u8 = "space";

/// Constant string identifying tab-based indentation.
pub const INDENT_TYPE_TAB: []const u8 = "tab";

/// The kind of indentation detected in a text document.
pub enum IndentType {
    space,
    tab,
}

/// Converts an `IndentType` enum value to its canonical npm string (`"space"` or `"tab"`).
pub fn indentTypeToString(kind: IndentType) -> []const u8 {
    return switch (kind) {
        .space => INDENT_TYPE_SPACE,
        .tab => INDENT_TYPE_TAB,
    };
}

/// Result returned by `detectIndent`.
/// Mirrors the `Indent` interface from `detect-indent@7.0.2`.
pub struct Indent {
    /// The type of indentation (`"tab"` or `"space"`), or `null` if no indentation is detected.
    pub kind: (IndentType)? = null,
    /// The string representation of `kind` (`"tab"`, `"space"`, or `null`).
    pub kindName: ([]const u8)? = null,
    /// The amount of indentation (for example, `2` or `4`, or `0` when none detected).
    pub amount: usize = 0,
    /// The actual indentation string (e.g. `"  "`, `"    "`, `"\t"`, or `""`).
    pub indent: []u8,
    /// Whether `indent` was heap-allocated and must be freed via `deinit`.
    pub owned: bool = false,

    /// Free any heap memory owned by this `Indent` result.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            allocator.free(_.indent);
            _.owned = false;
        }
    }
}

/// Decoded key from the internal indents frequency map.
pub struct DecodedIndentsKey {
    pub kind: IndentType,
    pub amount: usize,
}

/// Usage statistics stored for each indentation key:
/// - `usedCount`: how many times this indent difference was newly entered/exited.
/// - `weight`: tie-breaking count of subsequent lines continuing the same indent.
struct IndentStat {
    usedCount: usize = 1,
    weight: usize = 0,
}

/// Internal entry in the ordered indents map (preserves insertion order like JS `Map`).
struct IndentMapEntry {
    key: []u8,
    stat: IndentStat,
}

/// Helper function to check if we should ignore single space patterns
/// (prevents common false positives such as aligned JSDoc/block comments).
pub fn shouldIgnoreSingleSpace(ignoreSingleSpaces: bool, indentKind: IndentType, value: usize) -> bool {
    return ignoreSingleSpaces && indentKind == .space && value == 1;
}

/// Encode the indent type and amount as a string (e.g. `"s4"`, `"t1"`)
/// for use as a compound key in the indents map.
pub fn encodeIndentsKey(allocator: std.mem.Allocator, indentKind: IndentType, indentAmount: usize) -> ![]u8 {
    const prefix: u8 = if (indentKind == .space) 's' else 't';
    return try std.fmt.allocPrint(allocator, "{c}{d}", .{ prefix, indentAmount });
}

/// Extract the indent type and amount from an encoded key (e.g. `"s4"` -> `{ .space, 4 }`).
pub fn decodeIndentsKey(indentsKey: []const u8) -> !DecodedIndentsKey {
    if (indentsKey.len < 2) {
        return error.InvalidIndentKey;
    }
    const kind: IndentType = if (indentsKey[0] == 's') .space else .tab;
    const amount = try std.fmt.parseInt(usize, indentsKey[1..], 10);
    return DecodedIndentsKey{
        .kind = kind,
        .amount = amount,
    };
}

/// Build the repeated indentation string (`" "` or `"\t"` repeated `amount` times).
pub fn makeIndentString(allocator: std.mem.Allocator, kind: IndentType, amount: usize) -> ![]u8 {
    const ch: u8 = if (kind == .space) ' ' else '\t';
    let buf = try allocator.alloc(u8, amount);
    let i: usize = 0;
    while (i < amount) {
        buf[i] = ch;
        i += 1;
    }
    return buf;
}

/// Match leading spaces or leading tabs (never both), equivalent to `/^(?:( )+|\t+)/`.
struct LeadingMatch {
    len: usize,
    kind: IndentType,
}

fn matchLeadingIndent(line: []const u8) -> (LeadingMatch)? {
    if (line.len == 0) {
        return null;
    }
    if (line[0] == ' ') {
        let count: usize = 0;
        while (count < line.len && line[count] == ' ') {
            count += 1;
        }
        return LeadingMatch{
            .len = count,
            .kind = .space,
        };
    }
    if (line[0] == '\t') {
        let count: usize = 0;
        while (count < line.len && line[count] == '\t') {
            count += 1;
        }
        return LeadingMatch{
            .len = count,
            .kind = .tab,
        };
    }
    return null;
}

fn findEntryIndex(entries: []const IndentMapEntry, key: []const u8) -> (usize)? {
    let i: usize = 0;
    while (i < entries.len) {
        if (std.mem.eql(u8, entries[i].key, key)) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn freeEntries(allocator: std.mem.Allocator, entries: *std.ArrayListUnmanaged(IndentMapEntry)) {
    let i: usize = 0;
    while (i < entries.items.len) {
        allocator.free(entries.items[i].key);
        i += 1;
    }
    entries.deinit(allocator);
}

/// Make an ordered map that counts how many indents/unindents have occurred for a given
/// size and how many lines follow a given indentation.
fn makeIndentsMap(
    allocator: std.mem.Allocator,
    text: []const u8,
    ignoreSingleSpaces: bool,
) -> !std.ArrayListUnmanaged(IndentMapEntry) {
    let indents: std.ArrayListUnmanaged(IndentMapEntry) = .{};
    errdefer freeEntries(allocator, &indents);

    // Remember the size and type of the previous line's indentation
    let previousSize: usize = 0;
    let previousIndentType: (IndentType)? = null;

    // Indents key (indent type + size of the indents/unindents)
    let currentKey: ([]u8)? = null;
    defer {
        if (k := currentKey) {
            allocator.free(k);
        }
    }

    let lineStart: usize = 0;
    let pos: usize = 0;
    while (pos <= text.len) {
        if (pos == text.len || text[pos] == '\n') {
            const line = text[lineStart..pos];
            lineStart = pos + 1;

            if (line.len > 0) {
                const matched = matchLeadingIndent(line);
                if (matched == null) {
                    previousSize = 0;
                    previousIndentType = null;
                } else {
                    const m = matched.?;
                    const indent = m.len;
                    const indentType = m.kind;

                    // Ignore single space unless it's the only indent detected
                    if (shouldIgnoreSingleSpace(ignoreSingleSpaces, indentType, indent)) {
                        pos += 1;
                        continue;
                    }

                    if (previousIndentType == null || previousIndentType.? != indentType) {
                        previousSize = 0;
                    }

                    previousIndentType = indentType;

                    let useCount: usize = 1;
                    let weight: usize = 0;

                    const indentDiff: i64 = @as(i64, @intCast(indent)) - @as(i64, @intCast(previousSize));
                    previousSize = indent;

                    if (indentDiff == 0) {
                        // Not a new "use" of the current indent, but add weight for breaking ties
                        useCount = 0;
                        weight = 1;
                    } else {
                        const absDiff: usize = if (indentDiff < 0)
                            @as(usize, @intCast(-indentDiff))
                        else
                            @as(usize, @intCast(indentDiff));

                        // Ignore single space changes when ignoreSingleSpaces is true
                        if (shouldIgnoreSingleSpace(ignoreSingleSpaces, indentType, absDiff)) {
                            pos += 1;
                            continue;
                        }

                        const newKey = try encodeIndentsKey(allocator, indentType, absDiff);
                        if (oldKey := currentKey) {
                            allocator.free(oldKey);
                        }
                        currentKey = newKey;
                    }

                    if (activeKey := currentKey) {
                        const idx = findEntryIndex(indents.items, activeKey);
                        if (foundIdx := idx) {
                            indents.items[foundIdx].stat.usedCount += useCount;
                            indents.items[foundIdx].stat.weight += weight;
                        } else {
                            const ownedKey = try allocator.dupe(u8, activeKey);
                            errdefer allocator.free(ownedKey);
                            try indents.append(allocator, IndentMapEntry{
                                .key = ownedKey,
                                .stat = IndentStat{
                                    .usedCount = 1,
                                    .weight = 0,
                                },
                            });
                        }
                    }
                }
            }
        }
        pos += 1;
    }

    return indents;
}

/// Return the key (e.g. `"s4"`) from the indents map that represents the most common indent,
/// or return `null` if there are no indents.
fn getMostUsedKey(indents: []const IndentMapEntry) -> ([]const u8)? {
    let result: ([]const u8)? = null;
    let maxUsed: usize = 0;
    let maxWeight: usize = 0;

    let i: usize = 0;
    while (i < indents.len) {
        const entry = indents[i];
        if (entry.stat.usedCount > maxUsed || (entry.stat.usedCount == maxUsed && entry.stat.weight > maxWeight)) {
            maxUsed = entry.stat.usedCount;
            maxWeight = entry.stat.weight;
            result = entry.key;
        }
        i += 1;
    }

    return result;
}

/// Detect the indentation of code.
/// Mirrors default export `detectIndent(string)` from npm `detect-indent@7.0.2`.
/// Caller owns the returned `Indent` and should call `result.deinit(allocator)`.
pub fn detectIndent(allocator: std.mem.Allocator, text: []const u8) -> !Indent {
    // Identify indents while skipping single space indents to avoid common edge cases (e.g. code comments).
    // If no indents are identified, run again and include all indents for comprehensive detection.
    let indents = try makeIndentsMap(allocator, text, true);
    if (indents.items.len == 0) {
        freeEntries(allocator, &indents);
        indents = try makeIndentsMap(allocator, text, false);
    }
    defer freeEntries(allocator, &indents);

    const keyOfMostUsed = getMostUsedKey(indents.items);
    if (key := keyOfMostUsed) {
        const decoded = try decodeIndentsKey(key);
        const indentBuf = try makeIndentString(allocator, decoded.kind, decoded.amount);
        return Indent{
            .kind = decoded.kind,
            .kindName = indentTypeToString(decoded.kind),
            .amount = decoded.amount,
            .indent = indentBuf,
            .owned = true,
        };
    }

    const emptyBuf = try allocator.alloc(u8, 0);
    return Indent{
        .kind = null,
        .kindName = null,
        .amount = 0,
        .indent = emptyBuf,
        .owned = true,
    };
}
