// Common character classification, UTF-8 decoding, cheap matching, and formatting utilities.
// Ported 1:1 from Rust `fuzzy-matcher` 0.3.7 (`src/lib.rs` & `src/util.rs`).

const std = @import("std");

pub type IndexType = usize;
pub type ScoreType = i64;

/// Case matching strategy shared across matchers.
pub enum CaseMatching {
    Respect,
    Ignore,
    Smart,
}

/// Owned fuzzy match result containing score and matched character indices.
pub struct MatchResult {
    allocator: std.mem.Allocator,
    pub score: ScoreType,
    pub indices: []IndexType,

    pub fn deinit(*_) {
        if (_.indices.len > 0) {
            _.allocator.free(_.indices);
            _.indices = @as([]IndexType, &.{});
        }
    }
}

/// Decode a UTF-8 byte slice into an owned slice of Unicode scalar values (`u21`).
/// Invalid UTF-8 sequences fall back to their raw byte values so matching never crashes.
pub fn decodeUtf8Chars(allocator: std.mem.Allocator, s: []const u8): ![]u21 {
    let out: std.ArrayListUnmanaged(u21) = .empty;
    errdefer out.deinit(allocator);
    try out.ensureTotalCapacity(allocator, s.len);

    let i: usize = 0;
    while (i < s.len) {
        const len_opt = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        if (i + len_opt <= s.len) {
            const cp = std.unicode.utf8Decode(s[i..(i + len_opt)]) catch @as(u21, s[i]);
            out.appendAssumeCapacity(cp);
            i += len_opt;
        } else {
            out.appendAssumeCapacity(@as(u21, s[i]));
            i += 1;
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Convert an ASCII uppercase codepoint to lowercase; non-ASCII returned unchanged.
pub fn toAsciiLower(ch: u21): u21 {
    if (ch >= 'A' && ch <= 'Z') return ch + 32;
    return ch;
}

/// Check whether a codepoint is an ASCII uppercase letter.
pub fn isAsciiUpper(ch: u21): bool {
    return ch >= 'A' && ch <= 'Z';
}

/// Check whether a codepoint is an ASCII lowercase letter.
pub fn isAsciiLower(ch: u21): bool {
    return ch >= 'a' && ch <= 'z';
}

/// Check whether a codepoint is an ASCII digit.
pub fn isAsciiDigit(ch: u21): bool {
    return ch >= '0' && ch <= '9';
}

/// Check whether a UTF-8 string contains any ASCII uppercase character.
pub fn containsAsciiUpper(s: []const u8): bool {
    for (i of 0..s.len) {
        if (s[i] >= 'A' && s[i] <= 'Z') return true;
    }
    return false;
}

/// Given two characters, check if they are equal (considering ASCII case).
pub fn charEqual(a: u21, b: u21, case_sensitive: bool): bool {
    if (case_sensitive) {
        return a == b;
    }
    return toAsciiLower(a) == toAsciiLower(b);
}

/// Fast linear scan returning the earliest matching indices for `pattern` in `choice`,
/// or `null` if `pattern` is not a subsequence of `choice`.
pub fn cheapMatches(
    allocator: std.mem.Allocator,
    choice: []const u21,
    pattern: []const u21,
    case_sensitive: bool,
): !([]usize)? {
    let first_match_indices: std.ArrayListUnmanaged(usize) = .empty;
    errdefer first_match_indices.deinit(allocator);
    try first_match_indices.ensureTotalCapacity(allocator, pattern.len);

    let p_idx: usize = 0;
    for (idx of 0..choice.len) {
        if (p_idx >= pattern.len) break;
        if (charEqual(choice[idx], pattern[p_idx], case_sensitive)) {
            first_match_indices.appendAssumeCapacity(idx);
            p_idx += 1;
        }
    }

    if (p_idx == pattern.len) {
        return try first_match_indices.toOwnedSlice(allocator);
    }
    first_match_indices.deinit(allocator);
    return null;
}

/// Broad character type used by ClangdMatcher.
pub enum CharType {
    NonWord,
    Lower,
    Upper,
    Number,
}

/// Classify a codepoint into `CharType`.
pub fn charTypeOf(ch: u21): CharType {
    if (isAsciiLower(ch)) return CharType.Lower;
    if (isAsciiUpper(ch)) return CharType.Upper;
    if (isAsciiDigit(ch)) return CharType.Number;
    if (ch > 127) return CharType.Lower;
    return CharType.NonWord;
}

/// Character role within a word segment (ClangdMatcher).
pub enum CharRole {
    Tail,
    Head,
}

/// Determine whether `cur` is a word-segment `Head` or `Tail` given its predecessor `prev`.
pub fn charRole(prev: u21, cur: u21): CharRole {
    const pt = charTypeOf(prev);
    const ct = charTypeOf(cur);
    if (pt == CharType.Lower && ct == CharType.Upper) return CharRole.Head;
    if (pt == CharType.NonWord && (ct == CharType.Lower || ct == CharType.Upper)) {
        return CharRole.Head;
    }
    return CharRole.Tail;
}

/// Format `line` by wrapping each matched character index in `[ch]` for display/testing.
pub fn wrapMatches(allocator: std.mem.Allocator, line: []const u8, indices: []const IndexType): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let ind_cursor: usize = 0;
    let char_idx: usize = 0;
    let byte_i: usize = 0;

    while (byte_i < line.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(line[byte_i]) catch 1;
        const end_i: usize = if (byte_i + seq_len <= line.len) (byte_i + seq_len) else line.len;
        const ch_bytes = line[byte_i..end_i];

        if (ind_cursor < indices.len && indices[ind_cursor] == char_idx) {
            try out.append(allocator, '[');
            try out.appendSlice(allocator, ch_bytes);
            try out.append(allocator, ']');
            ind_cursor += 1;
        } else {
            try out.appendSlice(allocator, ch_bytes);
        }
        char_idx += 1;
        byte_i = end_i;
    }

    return out.toOwnedSlice(allocator);
}
