# emojilib@4.0.3 (Agent Quickref)

> Emoji keyword library mapping 1,914 Unicode emojis to English search keywords | License: MIT
> Import: `import { ... } from "emojilib";` | Full types: `src/index.d.cp`

## Functions
- `export fn len(): usize;`
- `export fn totalKeywords(): usize;`
- `export fn get(emoji: &[]u8): (&[]&[]u8)?;`
- `export fn keywords(emoji: &[]u8): (&[]&[]u8)?;`
- `export fn has(emoji: &[]u8): bool;`
- `export fn primaryKeyword(emoji: &[]u8): (&[]u8)?;`
- `export fn at(index: usize): EmojiEntry?;`
- `export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;`
- `export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn findByKeyword(keyword: &[]u8): (&[]u8)?;`
- `export fn searchExact(alloc: std.mem.Allocator, keyword: &[]u8): !std.ArrayList([]const u8);`
- `export fn searchPrefix(alloc: std.mem.Allocator, prefix: &[]u8): !std.ArrayList([]const u8);`
- `export fn search(alloc: std.mem.Allocator, query: &[]u8): !std.ArrayList([]const u8);`
- `export fn keys(alloc: std.mem.Allocator): !std.ArrayList([]const u8);`
