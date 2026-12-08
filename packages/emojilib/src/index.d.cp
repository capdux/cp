// Type definitions for CP

import { strEq, eqIgnoreCase } from "cap:ascii";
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
export class ShardRef {
    entries: &[]EmojiRange,
    keywords: &[]&[]u8,
}

export fn len(): usize;
export fn totalKeywords(): usize;
export fn get(emoji: &[]u8): (&[]&[]u8)?;
export fn keywords(emoji: &[]u8): (&[]&[]u8)?;
export fn has(emoji: &[]u8): bool;
export fn primaryKeyword(emoji: &[]u8): (&[]u8)?;
export fn at(index: usize): EmojiEntry?;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn findByKeyword(keyword: &[]u8): (&[]u8)?;
export fn searchExact(alloc: std.mem.Allocator, keyword: &[]u8): !std.ArrayList([]const u8);
export fn searchPrefix(alloc: std.mem.Allocator, prefix: &[]u8): !std.ArrayList([]const u8);
export fn search(alloc: std.mem.Allocator, query: &[]u8): !std.ArrayList([]const u8);
export fn keys(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
