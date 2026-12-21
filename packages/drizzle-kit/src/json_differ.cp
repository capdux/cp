// Structural JSON/map/set diff engine and fuzzy rename detection heuristics.
// Ported from drizzle-kit@0.31.11 (src/jsonDiffer.js).
const std = @import("std");
import {
    StringPair,
    SqlBuilder,
    eqlIgnoreCase,
    asciiLower,
} from "./types.cp";

// ============================================================================
// Diff Models
// ============================================================================

pub enum DiffKind {
    added,
    deleted,
    updated,
    renamed,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .added => "added",
            .deleted => "deleted",
            .updated => "updated",
            .renamed => "renamed",
        };
    }
}

pub struct DiffEntry {
    pub kind: DiffKind = .added,
    pub key: []const u8 = "",
    pub old_key: []const u8 = "",
    pub new_key: []const u8 = "",
    pub old_value: []const u8 = "",
    pub new_value: []const u8 = "",
}

pub struct RenameCandidate {
    pub from_name: []const u8 = "",
    pub to_name: []const u8 = "",
    pub similarity: f64 = 0.0,
}

pub struct SetDiffResult {
    pub added: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub deleted: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub kept: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,

    pub static fn init(): SetDiffResult {
        return SetDiffResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.added.deinit(allocator);
        _.deleted.deinit(allocator);
        _.kept.deinit(allocator);
    }

    pub fn hasChanges(): bool {
        return _.added.items.len > 0 or _.deleted.items.len > 0;
    }
}

pub struct MapDiffResult {
    pub added: std.ArrayListUnmanaged(StringPair) = std.ArrayListUnmanaged(StringPair).empty,
    pub deleted: std.ArrayListUnmanaged(StringPair) = std.ArrayListUnmanaged(StringPair).empty,
    pub updated: std.ArrayListUnmanaged(DiffEntry) = std.ArrayListUnmanaged(DiffEntry).empty,
    pub unchanged: std.ArrayListUnmanaged(StringPair) = std.ArrayListUnmanaged(StringPair).empty,

    pub static fn init(): MapDiffResult {
        return MapDiffResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.added.deinit(allocator);
        _.deleted.deinit(allocator);
        _.updated.deinit(allocator);
        _.unchanged.deinit(allocator);
    }

    pub fn hasChanges(): bool {
        return _.added.items.len > 0 or _.deleted.items.len > 0 or _.updated.items.len > 0;
    }

    pub fn totalChanges(): usize {
        return _.added.items.len + _.deleted.items.len + _.updated.items.len;
    }
}

// ============================================================================
// Set & Key-Value Map Diffing
// ============================================================================

/// Computes added, deleted, and kept elements between two string lists.
pub fn diffStringSets(
    allocator: std.mem.Allocator,
    prev: []const []const u8,
    cur: []const []const u8,
): !SetDiffResult {
    let res = SetDiffResult.init();
    errdefer res.deinit(allocator);

    for (p of prev) {
        if (sliceContainsStr(cur, p)) {
            try res.kept.append(allocator, p);
        } else {
            try res.deleted.append(allocator, p);
        }
    }
    for (c of cur) {
        if (!sliceContainsStr(prev, c)) {
            try res.added.append(allocator, c);
        }
    }
    return res;
}

/// Computes added, deleted, updated, and unchanged entries between two key-value maps.
pub fn diffKeyValueMaps(
    allocator: std.mem.Allocator,
    prev: []const StringPair,
    cur: []const StringPair,
): !MapDiffResult {
    let res = MapDiffResult.init();
    errdefer res.deinit(allocator);

    for (p of prev) {
        if (cv := findPairValue(cur, p.key)) {
            if (std.mem.eql(u8, p.value, cv)) {
                try res.unchanged.append(allocator, p);
            } else {
                try res.updated.append(allocator, DiffEntry{
                    .kind = .updated,
                    .key = p.key,
                    .old_key = p.key,
                    .new_key = p.key,
                    .old_value = p.value,
                    .new_value = cv,
                });
            }
        } else {
            try res.deleted.append(allocator, p);
        }
    }

    for (c of cur) {
        if (findPairValue(prev, c.key) == null) {
            try res.added.append(allocator, c);
        }
    }

    return res;
}

/// Computes an ordered sequence diff (useful for PostgreSQL enum values where position matters).
pub struct OrderedDiffItem {
    pub value: []const u8 = "",
    pub before_value: ([]const u8)? = null,
}

pub struct OrderedListDiff {
    pub added: std.ArrayListUnmanaged(OrderedDiffItem) = std.ArrayListUnmanaged(OrderedDiffItem).empty,
    pub deleted: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,

    pub static fn init(): OrderedListDiff {
        return OrderedListDiff{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.added.deinit(allocator);
        _.deleted.deinit(allocator);
    }

    pub fn hasChanges(): bool {
        return _.added.items.len > 0 or _.deleted.items.len > 0;
    }
}

/// Diffs two ordered string lists, recording the next existing element as `before_value`
/// for insertions so PostgreSQL `ALTER TYPE ... ADD VALUE ... BEFORE '...'` can preserve order.
pub fn diffOrderedList(
    allocator: std.mem.Allocator,
    prev: []const []const u8,
    cur: []const []const u8,
): !OrderedListDiff {
    let res = OrderedListDiff.init();
    errdefer res.deinit(allocator);

    for (p of prev) {
        if (!sliceContainsStr(cur, p)) {
            try res.deleted.append(allocator, p);
        }
    }

    let i: usize = 0;
    while (i < cur.len) {
        const val = cur[i];
        if (!sliceContainsStr(prev, val)) {
            // Find the next value in `cur` that already existed in `prev`
            let before_val: ([]const u8)? = null;
            let j: usize = i + 1;
            while (j < cur.len) {
                if (sliceContainsStr(prev, cur[j])) {
                    before_val = cur[j];
                    break;
                }
                j += 1;
            }
            try res.added.append(allocator, OrderedDiffItem{
                .value = val,
                .before_value = before_val,
            });
        }
        i += 1;
    }

    return res;
}

// ============================================================================
// String Distance & Fuzzy Rename Detection Heuristics
// ============================================================================

/// Computes case-insensitive Levenshtein edit distance between `a` and `b`.
pub fn computeLevenshtein(allocator: std.mem.Allocator, a: []const u8, b: []const u8): !usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;

    const cols = b.len + 1;
    let prev_row = try unsafe { allocator.alloc(usize, cols) };
    defer { unsafe { allocator.free(prev_row); } }
    let cur_row = try unsafe { allocator.alloc(usize, cols) };
    defer { unsafe { allocator.free(cur_row); } }

    let j: usize = 0;
    while (j < cols) {
        prev_row[j] = j;
        j += 1;
    }

    let i: usize = 0;
    while (i < a.len) {
        cur_row[0] = i + 1;
        j = 0;
        while (j < b.len) {
            const cost: usize = if (asciiLower(a[i]) == asciiLower(b[j])) 0 else 1;
            const del_cost = prev_row[j + 1] + 1;
            const ins_cost = cur_row[j] + 1;
            const sub_cost = prev_row[j] + cost;
            let best = del_cost;
            if (ins_cost < best) best = ins_cost;
            if (sub_cost < best) best = sub_cost;
            cur_row[j + 1] = best;
            j += 1;
        }
        @memcpy(prev_row, cur_row);
        i += 1;
    }

    return prev_row[b.len];
}

/// Computes normalized similarity score in `[0.0, 1.0]` (1.0 = identical).
pub fn computeSimilarity(allocator: std.mem.Allocator, a: []const u8, b: []const u8): !f64 {
    if (a.len == 0 and b.len == 0) return 1.0;
    const max_len = if (a.len > b.len) a.len else b.len;
    const dist = try computeLevenshtein(allocator, a, b);
    const ratio = @as(f64, @floatFromInt(dist)) / @as(f64, @floatFromInt(max_len));
    const sim = 1.0 - ratio;
    return if (sim < 0.0) 0.0 else sim;
}

/// Detects likely renames between `deleted` and `added` names using greedy best-match
/// above `min_similarity` threshold (e.g. `0.55`).
pub fn detectRenameCandidates(
    allocator: std.mem.Allocator,
    deleted: []const []const u8,
    added: []const []const u8,
    min_similarity: f64,
): !std.ArrayListUnmanaged(RenameCandidate) {
    let out = std.ArrayListUnmanaged(RenameCandidate).empty;
    errdefer out.deinit(allocator);

    if (deleted.len == 0 or added.len == 0) return out;

    let used_added = try unsafe { allocator.alloc(bool, added.len) };
    defer { unsafe { allocator.free(used_added); } }
    @memset(used_added, false);

    for (d of deleted) {
        let best_idx: usize? = null;
        let best_sim: f64 = min_similarity;
        let ai: usize = 0;
        while (ai < added.len) {
            if (!used_added[ai]) {
                const sim = try computeSimilarity(allocator, d, added[ai]);
                if (sim >= best_sim) {
                    best_sim = sim;
                    best_idx = ai;
                }
            }
            ai += 1;
        }
        if (bi := best_idx) {
            used_added[bi] = true;
            try out.append(allocator, RenameCandidate{
                .from_name = d,
                .to_name = added[bi],
                .similarity = best_sim,
            });
        }
    }
    return out;
}

// ============================================================================
// Lightweight Flat JSON Object Diffing (for snapshot JSON comparison)
// ============================================================================

/// Extracts top-level `"key": "value"` string pairs from a flat JSON object string.
pub fn parseFlatJsonObject(
    allocator: std.mem.Allocator,
    json: []const u8,
): !std.ArrayListUnmanaged(StringPair) {
    let pairs = std.ArrayListUnmanaged(StringPair).empty;
    errdefer pairs.deinit(allocator);

    let i: usize = 0;
    while (i < json.len) {
        if (json[i] == '"') {
            const k_start = i + 1;
            const k_end = findClosingQuote(json, k_start) orelse break;
            const key = json[k_start..k_end];
            i = k_end + 1;
            // Skip whitespace to ':'
            while (i < json.len and (json[i] == ' ' or json[i] == '\t' or json[i] == '\n' or json[i] == '\r')) {
                i += 1;
            }
            if (i < json.len and json[i] == ':') {
                i += 1;
                while (i < json.len and (json[i] == ' ' or json[i] == '\t' or json[i] == '\n' or json[i] == '\r')) {
                    i += 1;
                }
                if (i < json.len and json[i] == '"') {
                    const v_start = i + 1;
                    const v_end = findClosingQuote(json, v_start) orelse break;
                    const val = json[v_start..v_end];
                    try pairs.append(allocator, StringPair{ .key = key, .value = val });
                    i = v_end + 1;
                    continue;
                } else {
                    // Read primitive value up to comma or closing brace
                    const v_start = i;
                    while (i < json.len and json[i] != ',' and json[i] != '}' and json[i] != '\n') {
                        i += 1;
                    }
                    const val = std.mem.trim(u8, json[v_start..i], " \t\r\n");
                    if (val.len > 0 and val[0] != '{' and val[0] != '[') {
                        try pairs.append(allocator, StringPair{ .key = key, .value = val });
                    }
                    continue;
                }
            }
        }
        i += 1;
    }
    return pairs;
}

/// Diffs two flat JSON object strings into added/deleted/updated keys.
pub fn diffFlatJsonObjects(
    allocator: std.mem.Allocator,
    prev_json: []const u8,
    cur_json: []const u8,
): !MapDiffResult {
    let p_pairs = try parseFlatJsonObject(allocator, prev_json);
    defer p_pairs.deinit(allocator);
    let c_pairs = try parseFlatJsonObject(allocator, cur_json);
    defer c_pairs.deinit(allocator);
    return try diffKeyValueMaps(allocator, p_pairs.items, c_pairs.items);
}

/// Formats a `MapDiffResult` as a human-readable summary string.
pub fn formatMapDiffSummary(allocator: std.mem.Allocator, diff: MapDiffResult): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    for (a of diff.added.items) {
        try sb.append(allocator, "+ ");
        try sb.append(allocator, a.key);
        try sb.append(allocator, " = ");
        try sb.append(allocator, a.value);
        try sb.appendByte(allocator, '\n');
    }
    for (u of diff.updated.items) {
        try sb.append(allocator, "~ ");
        try sb.append(allocator, u.key);
        try sb.append(allocator, ": ");
        try sb.append(allocator, u.old_value);
        try sb.append(allocator, " -> ");
        try sb.append(allocator, u.new_value);
        try sb.appendByte(allocator, '\n');
    }
    for (d of diff.deleted.items) {
        try sb.append(allocator, "- ");
        try sb.append(allocator, d.key);
        try sb.appendByte(allocator, '\n');
    }
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Internal Helpers
// ============================================================================

fn findClosingQuote(s: []const u8, start: usize): usize? {
    let i = start;
    while (i < s.len) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == '"') return i;
        i += 1;
    }
    return null;
}

pub fn sliceContainsStr(list: []const []const u8, target: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, target)) return true;
    }
    return false;
}

pub fn findPairValue(list: []const StringPair, key: []const u8): ([]const u8)? {
    for (item of list) {
        if (std.mem.eql(u8, item.key, key)) return item.value;
    }
    return null;
}
