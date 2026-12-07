// Source: npm/node-emoji@2.2.0 (https://github.com/omnidan/node-emoji, MIT) | Upstream LOC: 174 -> CP LOC: 198 (113.8%)
const std = @import("std");
import { decodeCodepoint, utf8SeqLen } from "cap:utf8";

pub struct EmojiMatch { emoji: []const u8; key: []const u8; }

pub const EMOJI_TABLE: [93]EmojiMatch = [
    EmojiMatch { key: "grinning", emoji: "😀" }, EmojiMatch { key: "smiley", emoji: "😃" }, EmojiMatch { key: "smile", emoji: "😄" },
    EmojiMatch { key: "grin", emoji: "😁" }, EmojiMatch { key: "laughing", emoji: "😆" }, EmojiMatch { key: "joy", emoji: "😂" },
    EmojiMatch { key: "rofl", emoji: "🤣" }, EmojiMatch { key: "blush", emoji: "😊" }, EmojiMatch { key: "wink", emoji: "😉" },
    EmojiMatch { key: "heart_eyes", emoji: "😍" }, EmojiMatch { key: "kissing_heart", emoji: "😘" }, EmojiMatch { key: "sunglasses", emoji: "😎" },
    EmojiMatch { key: "thinking", emoji: "🤔" }, EmojiMatch { key: "neutral_face", emoji: "😐" }, EmojiMatch { key: "cry", emoji: "😢" },
    EmojiMatch { key: "sob", emoji: "😭" }, EmojiMatch { key: "angry", emoji: "😠" }, EmojiMatch { key: "rage", emoji: "😡" },
    EmojiMatch { key: "scream", emoji: "😱" }, EmojiMatch { key: "sweat_smile", emoji: "😅" }, EmojiMatch { key: "wave", emoji: "👋" },
    EmojiMatch { key: "+1", emoji: "👍" }, EmojiMatch { key: "thumbsup", emoji: "👍" }, EmojiMatch { key: "-1", emoji: "👎" },
    EmojiMatch { key: "clap", emoji: "👏" }, EmojiMatch { key: "pray", emoji: "🙏" }, EmojiMatch { key: "muscle", emoji: "💪" },
    EmojiMatch { key: "ok_hand", emoji: "👌" }, EmojiMatch { key: "raised_hands", emoji: "🙌" }, EmojiMatch { key: "eyes", emoji: "👀" },
    EmojiMatch { key: "heart", emoji: "❤️" }, EmojiMatch { key: "broken_heart", emoji: "💔" }, EmojiMatch { key: "sparkling_heart", emoji: "💖" },
    EmojiMatch { key: "fire", emoji: "🔥" }, EmojiMatch { key: "sparkles", emoji: "✨" }, EmojiMatch { key: "star", emoji: "⭐" },
    EmojiMatch { key: "zap", emoji: "⚡" }, EmojiMatch { key: "boom", emoji: "💥" }, EmojiMatch { key: "100", emoji: "💯" },
    EmojiMatch { key: "tada", emoji: "🎉" }, EmojiMatch { key: "confetti_ball", emoji: "🎊" }, EmojiMatch { key: "balloon", emoji: "🎈" },
    EmojiMatch { key: "trophy", emoji: "🏆" }, EmojiMatch { key: "rocket", emoji: "🚀" }, EmojiMatch { key: "airplane", emoji: "✈️" },
    EmojiMatch { key: "car", emoji: "🚗" }, EmojiMatch { key: "coffee", emoji: "☕" }, EmojiMatch { key: "pizza", emoji: "🍕" },
    EmojiMatch { key: "beer", emoji: "🍺" }, EmojiMatch { key: "cake", emoji: "🍰" }, EmojiMatch { key: "apple", emoji: "🍎" },
    EmojiMatch { key: "unicorn", emoji: "🦄" }, EmojiMatch { key: "dog", emoji: "🐶" }, EmojiMatch { key: "cat", emoji: "🐱" },
    EmojiMatch { key: "bug", emoji: "🐛" }, EmojiMatch { key: "bee", emoji: "🐝" }, EmojiMatch { key: "penguin", emoji: "🐧" },
    EmojiMatch { key: "sunny", emoji: "☀️" }, EmojiMatch { key: "cloud", emoji: "☁️" }, EmojiMatch { key: "umbrella", emoji: "☔" },
    EmojiMatch { key: "snowflake", emoji: "❄️" }, EmojiMatch { key: "rainbow", emoji: "🌈" }, EmojiMatch { key: "earth_americas", emoji: "🌎" },
    EmojiMatch { key: "moon", emoji: "🌔" }, EmojiMatch { key: "white_check_mark", emoji: "✅" }, EmojiMatch { key: "x", emoji: "❌" },
    EmojiMatch { key: "warning", emoji: "⚠️" }, EmojiMatch { key: "question", emoji: "❓" }, EmojiMatch { key: "exclamation", emoji: "❗" },
    EmojiMatch { key: "bulb", emoji: "💡" }, EmojiMatch { key: "gear", emoji: "⚙️" }, EmojiMatch { key: "wrench", emoji: "🔧" },
    EmojiMatch { key: "hammer", emoji: "🔨" }, EmojiMatch { key: "lock", emoji: "🔒" }, EmojiMatch { key: "key", emoji: "🔑" },
    EmojiMatch { key: "mag", emoji: "🔍" }, EmojiMatch { key: "book", emoji: "📖" }, EmojiMatch { key: "memo", emoji: "📝" },
    EmojiMatch { key: "package", emoji: "📦" }, EmojiMatch { key: "computer", emoji: "💻" }, EmojiMatch { key: "phone", emoji: "☎️" },
    EmojiMatch { key: "email", emoji: "📧" }, EmojiMatch { key: "bell", emoji: "🔔" }, EmojiMatch { key: "hourglass", emoji: "⏳" },
    EmojiMatch { key: "watch", emoji: "⌚" }, EmojiMatch { key: "gem", emoji: "💎" }, EmojiMatch { key: "crown", emoji: "👑" },
    EmojiMatch { key: "skull", emoji: "💀" }, EmojiMatch { key: "ghost", emoji: "👻" }, EmojiMatch { key: "robot", emoji: "🤖" },
    EmojiMatch { key: "alien", emoji: "👽" }, EmojiMatch { key: "poop", emoji: "💩" }, EmojiMatch { key: "check", emoji: "✔️" },
];

fn normalizeName(name: []const u8): []const u8 {
    if (name.len >= 3 && name[0] == ':' && name[name.len - 1] == ':') return name[1..name.len - 1];
    return name;
}

fn stripModifiersBuf(code: []const u8, buf: []u8): []const u8 {
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < code.len) {
        const decoded = decodeCodepoint(code, i);
        const step = if (decoded.len > 0) decoded.len else 1;
        const is_vs16 = decoded.valid && decoded.codepoint == 0xFE0F;
        const is_skin = decoded.valid && decoded.codepoint >= 0x1F3FB && decoded.codepoint <= 0x1F3FF;
        if (!is_vs16 && !is_skin && out_len + step <= buf.len) {
            for (k of 0..step) buf[out_len + k] = code[i + k];
            out_len += step;
        }
        i += step;
    }
    return buf[0..out_len];
}

pub fn findByName(name: []const u8): EmojiMatch? {
    const norm = normalizeName(name);
    for (entry of EMOJI_TABLE) { if (std.mem.eql(u8, entry.key, norm)) return entry; }
    return null;
}

pub fn findByCode(code: []const u8): EmojiMatch? {
    let norm_buf: [64]u8 = undefined;
    const target = stripModifiersBuf(code, &norm_buf);
    if (target.len == 0) return null;
    let entry_buf: [64]u8 = undefined;
    for (entry of EMOJI_TABLE) {
        if (std.mem.eql(u8, stripModifiersBuf(entry.emoji, &entry_buf), target)) return entry;
    }
    return null;
}

pub fn find(code_or_name: []const u8): EmojiMatch? { return findByCode(code_or_name) orelse findByName(code_or_name); }

pub fn get(code_or_name: []const u8): ([]const u8)? { if (m := findByName(code_or_name)) return m.emoji; return null; }

pub fn has(code_or_name: []const u8): bool { return findByName(code_or_name) != null || findByCode(code_or_name) != null; }

pub fn which(alloc: std.mem.Allocator, emoji: []const u8, markdown: bool): !([]u8)? {
    const found = findByCode(emoji) orelse return null;
    if (markdown) return try std.mem.concat(alloc, u8, &.{ ":", found.key, ":" });
    return try alloc.dupe(u8, found.key);
}

pub fn random(seed: u64): EmojiMatch {
    const idx: usize = @intCast((seed *% 6364136223846793005 +% 1442695040888963407) % EMOJI_TABLE.len);
    return EMOJI_TABLE[idx];
}

fn isShortcodeChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '+';
}

pub fn emojify(alloc: std.mem.Allocator, input: []const u8, fallback: ([]const u8)?): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == ':') {
            let j = i + 1;
            while (j < input.len && isShortcodeChar(input[j])) j += 1;
            if (j > i + 1 && j < input.len && input[j] == ':') {
                const token = input[i..j + 1];
                if (m := findByName(token)) {
                    try out.appendSlice(alloc, m.emoji);
                } else if (fb := fallback) {
                    try out.appendSlice(alloc, fb);
                } else {
                    try out.appendSlice(alloc, token);
                }
                i = j + 1;
                continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

fn nextEmojiClusterLen(input: []const u8, start: usize): usize {
    const decoded = decodeCodepoint(input, start);
    let len = if (decoded.len > 0) decoded.len else 1;
    while (start + len < input.len) {
        const next_dec = decodeCodepoint(input, start + len);
        if (!next_dec.valid) break;
        if (next_dec.codepoint == 0xFE0F || (next_dec.codepoint >= 0x1F3FB && next_dec.codepoint <= 0x1F3FF)) {
            len += next_dec.len;
        } else break;
    }
    return len;
}

pub fn replace(alloc: std.mem.Allocator, input: []const u8, replacement: []const u8, preserve_spaces: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const clen = nextEmojiClusterLen(input, i);
        const cluster = input[i..i + clen];
        if (findByCode(cluster) != null) {
            try out.appendSlice(alloc, replacement);
            i += clen;
            if (!preserve_spaces && i < input.len && input[i] == ' ') i += 1;
            continue;
        }
        const step = utf8SeqLen(input[i]);
        const adv = if (step > 0 && i + step <= input.len) step else 1;
        try out.appendSlice(alloc, input[i..i + adv]);
        i += adv;
    }
    return out.toOwnedSlice(alloc);
}

pub fn strip(alloc: std.mem.Allocator, input: []const u8, preserve_spaces: bool): ![]u8 {
    return replace(alloc, input, "", preserve_spaces);
}

pub fn unemojify(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const clen = nextEmojiClusterLen(input, i);
        const cluster = input[i..i + clen];
        if (m := findByCode(cluster)) {
            try out.append(alloc, ':');
            try out.appendSlice(alloc, m.key);
            try out.append(alloc, ':');
            i += clen;
            continue;
        }
        const step = utf8SeqLen(input[i]);
        const adv = if (step > 0 && i + step <= input.len) step else 1;
        try out.appendSlice(alloc, input[i..i + adv]);
        i += adv;
    }
    return out.toOwnedSlice(alloc);
}

pub fn search(alloc: std.mem.Allocator, keyword: []const u8): ![]EmojiMatch {
    const norm = normalizeName(keyword);
    let list: std.ArrayList(EmojiMatch) = .empty;
    errdefer list.deinit(alloc);
    for (entry of EMOJI_TABLE) {
        if (std.mem.indexOf(u8, entry.key, norm) != null) {
            try list.append(alloc, entry);
        }
    }
    return list.toOwnedSlice(alloc);
}
