// Source: npm/emojilib@4.0.3 (https://github.com/muan/emojilib, MIT) | Upstream LOC: 19242 -> CP LOC: 17634 (91.6%)
const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
export { EmojiRange, EmojiEntry } from "./types.cp";
import { EmojiRange, EmojiEntry } from "./types.cp";
import { KEYWORDS_0, ENTRIES_0 } from "./data_0.cp";
import { KEYWORDS_1, ENTRIES_1 } from "./data_1.cp";
import { KEYWORDS_2, ENTRIES_2 } from "./data_2.cp";
import { KEYWORDS_3, ENTRIES_3 } from "./data_3.cp";
import { KEYWORDS_4, ENTRIES_4 } from "./data_4.cp";
import { KEYWORDS_5, ENTRIES_5 } from "./data_5.cp";
import { KEYWORDS_6, ENTRIES_6 } from "./data_6.cp";
import { KEYWORDS_7, ENTRIES_7 } from "./data_7.cp";
import { KEYWORDS_8, ENTRIES_8 } from "./data_8.cp";
import { KEYWORDS_9, ENTRIES_9 } from "./data_9.cp";

struct ShardRef {
    entries: []const EmojiRange,
    keywords: []const []const u8,
}

const SHARDS: [10]ShardRef = [
    ShardRef{ entries: &ENTRIES_0, keywords: &KEYWORDS_0 },
    ShardRef{ entries: &ENTRIES_1, keywords: &KEYWORDS_1 },
    ShardRef{ entries: &ENTRIES_2, keywords: &KEYWORDS_2 },
    ShardRef{ entries: &ENTRIES_3, keywords: &KEYWORDS_3 },
    ShardRef{ entries: &ENTRIES_4, keywords: &KEYWORDS_4 },
    ShardRef{ entries: &ENTRIES_5, keywords: &KEYWORDS_5 },
    ShardRef{ entries: &ENTRIES_6, keywords: &KEYWORDS_6 },
    ShardRef{ entries: &ENTRIES_7, keywords: &KEYWORDS_7 },
    ShardRef{ entries: &ENTRIES_8, keywords: &KEYWORDS_8 },
    ShardRef{ entries: &ENTRIES_9, keywords: &KEYWORDS_9 },
];

pub const EMOJI_COUNT: usize =
    ENTRIES_0.len + ENTRIES_1.len + ENTRIES_2.len + ENTRIES_3.len + ENTRIES_4.len +
    ENTRIES_5.len + ENTRIES_6.len + ENTRIES_7.len + ENTRIES_8.len + ENTRIES_9.len;

pub const KEYWORD_COUNT: usize =
    KEYWORDS_0.len + KEYWORDS_1.len + KEYWORDS_2.len + KEYWORDS_3.len + KEYWORDS_4.len +
    KEYWORDS_5.len + KEYWORDS_6.len + KEYWORDS_7.len + KEYWORDS_8.len + KEYWORDS_9.len;

pub fn len(): usize {
    return EMOJI_COUNT;
}

pub fn totalKeywords(): usize {
    return KEYWORD_COUNT;
}

/// Look up the keyword slice for an exact emoji string (matches `emojilib[emoji]`).
pub fn get(emoji: []const u8): ([]const []const u8)? {
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            const r = shard.entries[i];
            if (strEq(r.emoji, emoji)) {
                const start: usize = @intCast(r.start);
                const count: usize = @intCast(r.len);
                return shard.keywords[start .. start + count];
            }
        }
    }
    return null;
}

/// Alias for `get(emoji)`.
pub fn keywords(emoji: []const u8): ([]const []const u8)? {
    return get(emoji);
}

/// Returns true if the emoji exists in the emojilib dataset.
pub fn has(emoji: []const u8): bool {
    return get(emoji) != null;
}

/// Returns the primary (first / canonical) keyword name for an emoji.
pub fn primaryKeyword(emoji: []const u8): ([]const u8)? {
    if (kws := get(emoji)) {
        if (kws.len > 0) return kws[0];
    }
    return null;
}

/// Returns the entry at flat index `0 .. EMOJI_COUNT - 1`.
pub fn at(index: usize): EmojiEntry? {
    let rem = index;
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        if (rem < shard.entries.len) {
            const r = shard.entries[rem];
            const start: usize = @intCast(r.start);
            const count: usize = @intCast(r.len);
            return EmojiEntry{
                emoji: r.emoji,
                keywords: shard.keywords[start .. start + count],
            };
        }
        rem -= shard.entries.len;
    }
    return null;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (prefix.len > haystack.len) return false;
    return eqIgnoreCase(haystack[0..prefix.len], prefix);
}

/// Find the first emoji that has an exact (case-insensitive) matching keyword.
pub fn findByKeyword(keyword: []const u8): ([]const u8)? {
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            const r = shard.entries[i];
            const start: usize = @intCast(r.start);
            const count: usize = @intCast(r.len);
            const kws = shard.keywords[start .. start + count];
            for (k of 0..kws.len) {
                if (eqIgnoreCase(kws[k], keyword)) {
                    return r.emoji;
                }
            }
        }
    }
    return null;
}

/// Find all emojis that have an exact (case-insensitive) matching keyword.
pub fn searchExact(alloc: std.mem.Allocator, keyword: []const u8): !std.ArrayList([]const u8) {
    let results = std.ArrayList([]const u8).empty;
    errdefer results.deinit(alloc);
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            const r = shard.entries[i];
            const start: usize = @intCast(r.start);
            const count: usize = @intCast(r.len);
            const kws = shard.keywords[start .. start + count];
            for (k of 0..kws.len) {
                if (eqIgnoreCase(kws[k], keyword)) {
                    try results.append(alloc, r.emoji);
                    break;
                }
            }
        }
    }
    return results;
}

/// Find all emojis with any keyword starting with `prefix` (case-insensitive).
pub fn searchPrefix(alloc: std.mem.Allocator, prefix: []const u8): !std.ArrayList([]const u8) {
    let results = std.ArrayList([]const u8).empty;
    errdefer results.deinit(alloc);
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            const r = shard.entries[i];
            const start: usize = @intCast(r.start);
            const count: usize = @intCast(r.len);
            const kws = shard.keywords[start .. start + count];
            for (k of 0..kws.len) {
                if (startsWithIgnoreCase(kws[k], prefix)) {
                    try results.append(alloc, r.emoji);
                    break;
                }
            }
        }
    }
    return results;
}

/// Find all emojis with any keyword containing `query` as a substring (case-insensitive).
pub fn search(alloc: std.mem.Allocator, query: []const u8): !std.ArrayList([]const u8) {
    let results = std.ArrayList([]const u8).empty;
    errdefer results.deinit(alloc);
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            const r = shard.entries[i];
            const start: usize = @intCast(r.start);
            const count: usize = @intCast(r.len);
            const kws = shard.keywords[start .. start + count];
            for (k of 0..kws.len) {
                if (containsIgnoreCase(kws[k], query)) {
                    try results.append(alloc, r.emoji);
                    break;
                }
            }
        }
    }
    return results;
}

/// Collect all emoji keys into a freshly allocated list.
pub fn keys(alloc: std.mem.Allocator): !std.ArrayList([]const u8) {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, EMOJI_COUNT);
    for (s of 0..SHARDS.len) {
        const shard = SHARDS[s];
        for (i of 0..shard.entries.len) {
            try out.append(alloc, shard.entries[i].emoji);
        }
    }
    return out;
}
