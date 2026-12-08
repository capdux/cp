// Tag-aware string wrapper for RenderKid layout engine (port of lib/layout/SpecialString.js)
const std = @import("std");
import { strEq } from "cap:ascii";

fn isTagAt(s: []const u8, pos: usize): usize? {
    if (pos >= s.len or s[pos] != '<') return null;
    const end = std.mem.indexOfScalarPos(u8, s, pos + 1, '>') orelse return null;
    return end + 1;
}

fn isEntityAt(s: []const u8, pos: usize): usize? {
    if (pos >= s.len or s[pos] != '&') return null;
    if (pos + 4 <= s.len and (strEq(s[pos .. pos + 4], "&sp;") or strEq(s[pos .. pos + 4], "&lt;") or strEq(s[pos .. pos + 4], "&gt;"))) {
        return pos + 4;
    }
    if (pos + 5 <= s.len and strEq(s[pos .. pos + 5], "&amp;")) return pos + 5;
    if (pos + 6 <= s.len and strEq(s[pos .. pos + 6], "&quot;")) return pos + 6;
    return null;
}

fn isVisibleSpaceAt(s: []const u8, pos: usize): usize? {
    if (pos >= s.len) return null;
    if (s[pos] == ' ' or s[pos] == '\t') return pos + 1;
    if (pos + 4 <= s.len and strEq(s[pos .. pos + 4], "&sp;")) return pos + 4;
    return null;
}

pub struct SplitResult {
    left: SpecialString,
    right: SpecialString,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.left.deinit(alloc);
        _.right.deinit(alloc);
    }
}

/// String carrying inline `<color>`/`<bg>` markup tags and HTML entities where
/// `visibleLength()` counts only visible columns, ignoring tags and treating entities as 1 char.
pub struct SpecialString {
    buf: std.ArrayList(u8),

    pub static fn init(alloc: std.mem.Allocator, initial: []const u8): !SpecialString {
        let ss = SpecialString{ buf: std.ArrayList(u8).empty };
        errdefer ss.buf.deinit(alloc);
        try ss.buf.appendSlice(alloc, initial);
        return ss;
    }

    pub static fn empty(): SpecialString {
        return SpecialString{ buf: std.ArrayList(u8).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn str(): []const u8 {
        return _.buf.items;
    }

    pub fn clone(alloc: std.mem.Allocator): !SpecialString {
        return SpecialString.init(alloc, _.buf.items);
    }

    pub fn reset(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn set(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        _.buf.clearRetainingCapacity();
        try _.buf.appendSlice(alloc, s);
    }

    pub fn append(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.buf.appendSlice(alloc, s);
    }

    pub fn prepend(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        if (s.len == 0) return;
        const old = try alloc.dupe(u8, _.buf.items);
        defer alloc.free(old);
        _.buf.clearRetainingCapacity();
        try _.buf.appendSlice(alloc, s);
        try _.buf.appendSlice(alloc, old);
    }

    /// Visible column length (ignoring `<...>` tags and counting entities as 1 column).
    pub fn visibleLength(): usize {
        const s = _.buf.items;
        let count: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            if (next_tag := isTagAt(s, i)) {
                i = next_tag;
            } else if (next_ent := isEntityAt(s, i)) {
                count += 1;
                i = next_ent;
            } else {
                count += 1;
                i += 1;
            }
        }
        return count;
    }

    pub fn isEmpty(): bool {
        return _.buf.items.len == 0;
    }

    pub fn isOnlySpecialChars(): bool {
        return !_.isEmpty() and _.visibleLength() == 0;
    }

    /// Return the visible plain text with all `<...>` markup tags stripped.
    pub fn stripTags(alloc: std.mem.Allocator): ![]u8 {
        const s = _.buf.items;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < s.len) {
            if (next_tag := isTagAt(s, i)) {
                i = next_tag;
            } else {
                try out.append(alloc, s[i]);
                i += 1;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Trim leading visible spaces while preserving leading markup tags.
    pub fn trimLeft(*_, alloc: std.mem.Allocator): !void {
        const s = _.buf.items;
        let out = std.ArrayList(u8).empty;
        defer out.deinit(alloc);
        let i: usize = 0;
        let trimming = true;
        while (i < s.len) {
            if (next_tag := isTagAt(s, i)) {
                try out.appendSlice(alloc, s[i..next_tag]);
                i = next_tag;
            } else if (trimming) {
                if (next_sp := isVisibleSpaceAt(s, i)) {
                    i = next_sp;
                } else {
                    trimming = false;
                    try out.append(alloc, s[i]);
                    i += 1;
                }
            } else {
                try out.append(alloc, s[i]);
                i += 1;
            }
        }
        _.buf.clearRetainingCapacity();
        try _.buf.appendSlice(alloc, out.items);
    }

    /// Trim trailing visible spaces while preserving trailing markup tags.
    pub fn trimRight(*_, alloc: std.mem.Allocator): !void {
        const s = _.buf.items;
        let last_non_ws_end: usize = 0;
        let i: usize = 0;
        while (i < s.len) {
            if (next_tag := isTagAt(s, i)) {
                i = next_tag;
            } else if (next_sp := isVisibleSpaceAt(s, i)) {
                i = next_sp;
            } else if (next_ent := isEntityAt(s, i)) {
                last_non_ws_end = next_ent;
                i = next_ent;
            } else {
                last_non_ws_end = i + 1;
                i += 1;
            }
        }
        let out = std.ArrayList(u8).empty;
        defer out.deinit(alloc);
        try out.appendSlice(alloc, s[0..last_non_ws_end]);
        // Preserve any closing/markup tags after last visible char
        let k = last_non_ws_end;
        while (k < s.len) {
            if (next_tag := isTagAt(s, k)) {
                try out.appendSlice(alloc, s[k..next_tag]);
                k = next_tag;
            } else {
                k += 1;
            }
        }
        _.buf.clearRetainingCapacity();
        try _.buf.appendSlice(alloc, out.items);
    }

    /// Cut visible columns `[start_col, end_col)` (preserving tags encountered inside).
    pub fn cut(alloc: std.mem.Allocator, start_col: usize, end_col: usize): !SpecialString {
        const s = _.buf.items;
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        // Track open tags before `start_col` so cut slice stays well-formed
        let open_tags = std.ArrayList([]const u8).empty;
        defer open_tags.deinit(alloc);

        let col: usize = 0;
        let i: usize = 0;
        let started = false;
        while (i < s.len) {
            if (next_tag := isTagAt(s, i)) {
                const tag_slice = s[i..next_tag];
                if (!started) {
                    if (tag_slice.len >= 3 and tag_slice[1] == '/') {
                        if (open_tags.items.len > 0) * = open_tags.pop();
                    } else {
                        try open_tags.append(alloc, tag_slice);
                    }
                } else if (col < end_col) {
                    try out.appendSlice(alloc, tag_slice);
                    if (tag_slice.len >= 3 and tag_slice[1] == '/') {
                        if (open_tags.items.len > 0) * = open_tags.pop();
                    } else {
                        try open_tags.append(alloc, tag_slice);
                    }
                }
                i = next_tag;
                continue;
            }

            const step_end = isEntityAt(s, i) orelse (i + 1);
            if (col >= start_col and col < end_col) {
                if (!started) {
                    started = true;
                    for (t of 0..open_tags.items.len) {
                        try out.appendSlice(alloc, open_tags.items[t]);
                    }
                }
                try out.appendSlice(alloc, s[i..step_end]);
            }
            col += 1;
            i = step_end;
        }
        // Close any still-open tags at the end of the slice
        if (started) {
            let k: usize = open_tags.items.len;
            while (k > 0) {
                k -= 1;
                const tag = open_tags.items[k];
                if (tag.len >= 2) {
                    try out.appendSlice(alloc, "</");
                    try out.appendSlice(alloc, tag[1..]);
                }
            }
        }
        return SpecialString{ buf: out };
    }

    /// Split into `[left, right]` at visible column `limit` (preferring word boundary if possible).
    pub fn splitAtWord(alloc: std.mem.Allocator, limit: usize): !SplitResult {
        const total = _.visibleLength();
        if (total <= limit or limit == 0) {
            return SplitResult{
                left: try _.clone(alloc),
                right: SpecialString.empty(),
            };
        }

        // Find last visible space at or before `limit`
        const s = _.buf.items;
        let col: usize = 0;
        let i: usize = 0;
        let last_space_col: usize? = null;
        while (i < s.len and col <= limit) {
            if (next_tag := isTagAt(s, i)) {
                i = next_tag;
                continue;
            }
            if (next_sp := isVisibleSpaceAt(s, i)) {
                last_space_col = col;
                col += 1;
                i = next_sp;
                continue;
            }
            const next_ent = isEntityAt(s, i) orelse (i + 1);
            col += 1;
            i = next_ent;
        }

        let split_col = limit;
        if (sp := last_space_col) {
            if (sp > 0) split_col = sp;
        }
        let left = try _.cut(alloc, 0, split_col);
        errdefer left.deinit(alloc);
        let right = try _.cut(alloc, split_col, total);
        errdefer right.deinit(alloc);
        try right.trimLeft(alloc);
        return SplitResult{ left: left, right: right };
    }
}
