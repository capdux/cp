// Source: crates.io/unicode-id-start@1.5.0 (https://github.com/Boshen/unicode-id-start, (MIT OR Apache-2.0) AND Unicode-3.0) | Upstream LOC: 969 -> CP LOC: 853 (88.0%)
//
// Implementation of Unicode Standard Annex #31 (UAX #31) for determining which
// Unicode scalar values (`u21`) have the `ID_Start` or `ID_Continue` properties.
//
// Data structure:
// - Uses a single 2-level compressed bitmap trie for both `ID_Start` and `ID_Continue`,
//   sharing identical 512-bit leaf chunks (64 bytes per chunk) indexed at half-chunk
//   granularity for compact static storage (~9.68 KB total).
// - ASCII fast path (`< 0x80`) uses direct 128-entry boolean lookup tables (`ASCII_START`,
//   `ASCII_CONTINUE`) for branch-minimal classification.
// - Non-ASCII lookups are straight-line table lookups with no binary search:
//   1. `chunk_idx = cp / 8 / CHUNK`
//   2. `chunk = TRIE[chunk_idx]` (0 if out of range)
//   3. `offset = chunk * (CHUNK / 2) + (cp / 8) % CHUNK`
//   4. `(LEAF[offset] >> (cp & 7)) & 1 != 0`

const std = @import("std");
import {
    ASCII_CONTINUE,
    ASCII_START,
    CHUNK,
    LEAF,
    TRIE_CONTINUE,
    TRIE_START,
} from "./tables.cp";

pub const UNICODE_VERSION_MAJOR: u8 = 16;
pub const UNICODE_VERSION_MINOR: u8 = 0;
pub const UNICODE_VERSION_PATCH: u8 = 0;

/// Returns `true` if the ASCII byte `b` (`< 0x80`) has the `ID_Start` property (`A-Z`, `a-z`).
/// Note that per UAX #31, `_` (U+005F) is `ID_Continue` but NOT `ID_Start` (unlike XID/JS).
pub fn isIdStartAscii(b: u8): bool {
    if (b >= 0x80) return false;
    return ASCII_START[@as(usize, b)];
}

/// Returns `true` if the ASCII byte `b` (`< 0x80`) has the `ID_Continue` property (`A-Z`, `a-z`, `0-9`, `_`).
pub fn isIdContinueAscii(b: u8): bool {
    if (b >= 0x80) return false;
    return ASCII_CONTINUE[@as(usize, b)];
}

/// Check unicode-only codepoint for the `ID_Start` property using the 2-level compressed trie.
pub fn isIdStartUnicode(ch: u21): bool {
    const cp: usize = @as(usize, ch);
    const trie_idx: usize = cp / 8 / CHUNK;
    const chunk: usize = if (trie_idx < TRIE_START.len) @as(usize, TRIE_START[trie_idx]) else 0;
    const offset: usize = chunk * (CHUNK / 2) + (cp / 8) % CHUNK;
    const shift: u3 = @intCast(cp & 7);
    return ((LEAF[offset] >> shift) & 1) != 0;
}

/// Check both ASCII and Unicode codepoints for the `ID_Start` property (UAX #31).
pub fn isIdStart(ch: u21): bool {
    if (ch < 0x80) {
        return ASCII_START[@as(usize, ch)];
    }
    return isIdStartUnicode(ch);
}

/// Check unicode-only codepoint for the `ID_Continue` property using the 2-level compressed trie.
pub fn isIdContinueUnicode(ch: u21): bool {
    const cp: usize = @as(usize, ch);
    const trie_idx: usize = cp / 8 / CHUNK;
    const chunk: usize = if (trie_idx < TRIE_CONTINUE.len) @as(usize, TRIE_CONTINUE[trie_idx]) else 0;
    const offset: usize = chunk * (CHUNK / 2) + (cp / 8) % CHUNK;
    const shift: u3 = @intCast(cp & 7);
    return ((LEAF[offset] >> shift) & 1) != 0;
}

/// Check both ASCII and Unicode codepoints for the `ID_Continue` property (UAX #31).
pub fn isIdContinue(ch: u21): bool {
    if (ch < 0x80) {
        return ASCII_CONTINUE[@as(usize, ch)];
    }
    return isIdContinueUnicode(ch);
}

/// Alias matching Rust snake_case API `unicode_id_start::is_id_start`.
pub fn is_id_start(ch: u21): bool {
    return isIdStart(ch);
}

/// Alias matching Rust snake_case API `unicode_id_start::is_id_start_unicode`.
pub fn is_id_start_unicode(ch: u21): bool {
    return isIdStartUnicode(ch);
}

/// Alias matching Rust snake_case API `unicode_id_start::is_id_continue`.
pub fn is_id_continue(ch: u21): bool {
    return isIdContinue(ch);
}

/// Alias matching Rust snake_case API `unicode_id_start::is_id_continue_unicode`.
pub fn is_id_continue_unicode(ch: u21): bool {
    return isIdContinueUnicode(ch);
}

/// Returns `true` if `s` is a non-empty valid UAX #31 identifier:
/// starts with an `ID_Start` codepoint and all remaining codepoints satisfy `ID_Continue`.
pub fn isValidIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    let view = std.unicode.Utf8View.init(s) catch return false;
    let it = view.iterator();
    const first = it.nextCodepoint() orelse return false;
    if (!isIdStart(first)) return false;
    while (cp := it.nextCodepoint()) {
        if (!isIdContinue(cp)) return false;
    }
    return true;
}

/// Scans the longest leading UAX #31 identifier prefix in `s` and returns its byte length.
/// Returns `0` if `s` is empty, invalid UTF-8 at start, or does not begin with `ID_Start`.
pub fn scanIdentPrefix(s: []const u8): usize {
    if (s.len == 0) return 0;
    const first_len = std.unicode.utf8ByteSequenceLength(s[0]) catch return 0;
    if (first_len > s.len) return 0;
    const first_cp = std.unicode.utf8Decode(s[0..first_len]) catch return 0;
    if (!isIdStart(first_cp)) return 0;

    let pos: usize = first_len;
    while (pos < s.len) {
        const b = s[pos];
        if (b < 0x80) {
            if (!ASCII_CONTINUE[@as(usize, b)]) break;
            pos += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch break;
        if (pos + seq_len > s.len) break;
        const cp = std.unicode.utf8Decode(s[pos .. pos + seq_len]) catch break;
        if (!isIdContinueUnicode(cp)) break;
        pos += seq_len;
    }
    return pos;
}

/// Returns `true` if `s` is a valid ECMAScript / JS-style identifier start
/// (`$` or `_` or Unicode `ID_Start`).
pub fn isJsIdStart(ch: u21): bool {
    if (ch == '$' || ch == '_') return true;
    return isIdStart(ch);
}

/// Returns `true` if `ch` is a valid ECMAScript / JS-style identifier continue
/// (`$`, ZWNJ U+200C, ZWJ U+200D, or Unicode `ID_Continue`).
pub fn isJsIdContinue(ch: u21): bool {
    if (ch == '$' || ch == 0x200C || ch == 0x200D) return true;
    return isIdContinue(ch);
}

/// Counts how many codepoints in `s` satisfy `ID_Start`. Returns `null` on invalid UTF-8.
pub fn countIdStart(s: []const u8): usize? {
    let view = std.unicode.Utf8View.init(s) catch return null;
    let it = view.iterator();
    let count: usize = 0;
    while (cp := it.nextCodepoint()) {
        if (isIdStart(cp)) count += 1;
    }
    return count;
}

/// Counts how many codepoints in `s` satisfy `ID_Continue`. Returns `null` on invalid UTF-8.
pub fn countIdContinue(s: []const u8): usize? {
    let view = std.unicode.Utf8View.init(s) catch return null;
    let it = view.iterator();
    let count: usize = 0;
    while (cp := it.nextCodepoint()) {
        if (isIdContinue(cp)) count += 1;
    }
    return count;
}
