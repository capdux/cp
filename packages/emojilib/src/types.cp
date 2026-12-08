// Shared data structures for emojilib@4.0.3
pub struct EmojiRange {
    emoji: []const u8,
    start: u32,
    len: u16,
}

pub struct EmojiEntry {
    emoji: []const u8,
    keywords: []const []const u8,
}
