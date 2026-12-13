// packages/onig/src/match_param.cp — MatchParam execution limits and EncodedBytes/EncodedChars buffers
// Ported 1:1 from crates.io/onig@6.5.3 (src/match_param.rs & src/buffers.rs)

/// Default backtracking retry limit per match attempt.
pub const DEFAULT_RETRY_LIMIT_IN_MATCH: u64 = 10000000;

/// Default backtracking retry limit across an entire search (0 = unlimited).
pub const DEFAULT_RETRY_LIMIT_IN_SEARCH: u64 = 0;

/// Default maximum subexpression call nesting depth.
pub const DEFAULT_SUBEXP_CALL_MAX_NEST_LEVEL: u32 = 20;

/// Controls runtime limits for Oniguruma matching/searching (mirrors `onig::MatchParam`).
pub struct MatchParam {
    pub retry_limit_in_match: u64;
    pub retry_limit_in_search: u64;
    pub subexp_call_max_nest_level: u32;
    pub match_stack_limit: u32;

    pub static fn defaultParam(): MatchParam {
        return MatchParam {
            retry_limit_in_match: DEFAULT_RETRY_LIMIT_IN_MATCH,
            retry_limit_in_search: DEFAULT_RETRY_LIMIT_IN_SEARCH,
            subexp_call_max_nest_level: DEFAULT_SUBEXP_CALL_MAX_NEST_LEVEL,
            match_stack_limit: 0,
        };
    }

    pub fn setRetryLimitInMatch(*_, limit: u64) {
        _.retry_limit_in_match = limit;
    }

    pub fn setRetryLimitInSearch(*_, limit: u64) {
        _.retry_limit_in_search = limit;
    }

    pub fn setSubexpCallMaxNestLevel(*_, level: u32) {
        _.subexp_call_max_nest_level = level;
    }

    pub fn setMatchStackLimit(*_, limit: u32) {
        _.match_stack_limit = limit;
    }

    pub fn retryLimitInMatch(): u64 {
        return _.retry_limit_in_match;
    }

    pub fn retryLimitInSearch(): u64 {
        return _.retry_limit_in_search;
    }

    pub fn subexpCallMaxNestLevel(): u32 {
        return _.subexp_call_max_nest_level;
    }
}

/// Supported character encodings for `EncodedBytes` / `EncodedChars` (mirrors `onig::EncodedBytes`).
pub enum EncodingKind {
    Utf8,
    Ascii,
    Iso8859_1,
    Utf16Le,
    Utf16Be,
    Utf32Le,
    Utf32Be,
}

/// Returns the canonical Oniguruma encoding name string.
pub fn encodingName(enc: EncodingKind): string {
    match (enc) {
        EncodingKind.Utf8 => return "UTF-8",
        EncodingKind.Ascii => return "ASCII",
        EncodingKind.Iso8859_1 => return "ISO-8859-1",
        EncodingKind.Utf16Le => return "UTF-16LE",
        EncodingKind.Utf16Be => return "UTF-16BE",
        EncodingKind.Utf32Le => return "UTF-32LE",
        EncodingKind.Utf32Be => return "UTF-32BE",
    }
}

/// Returns the minimum byte width per code unit for an encoding.
pub fn encodingMinByteWidth(enc: EncodingKind): usize {
    match (enc) {
        EncodingKind.Utf16Le => return 2,
        EncodingKind.Utf16Be => return 2,
        EncodingKind.Utf32Le => return 4,
        EncodingKind.Utf32Be => return 4,
        _ => return 1,
    }
}

/// Byte buffer paired with an explicit `EncodingKind` (mirrors `onig::EncodedBytes`).
pub struct EncodedBytes {
    pub bytes: []const u8;
    pub encoding: EncodingKind;

    pub static fn utf8(s: string): EncodedBytes {
        return EncodedBytes {
            bytes: s,
            encoding: EncodingKind.Utf8,
        };
    }

    pub static fn ascii(bytes: []const u8): EncodedBytes {
        return EncodedBytes {
            bytes: bytes,
            encoding: EncodingKind.Ascii,
        };
    }

    pub static fn withEncoding(bytes: []const u8, enc: EncodingKind): EncodedBytes {
        return EncodedBytes {
            bytes: bytes,
            encoding: enc,
        };
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.bytes;
    }
}

/// Character-indexed wrapper around a UTF-8 string (mirrors `onig::EncodedChars`).
pub struct EncodedChars {
    pub text: string;

    pub static fn fromStr(s: string): EncodedChars {
        return EncodedChars { text: s };
    }

    pub fn byteLen(): usize {
        return _.text.len;
    }

    /// Counts UTF-8 Unicode scalar values in `text`.
    pub fn charCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.text.len) {
            const b = _.text[i];
            if ((b & 0xC0) != 0x80) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Converts a character index into its byte offset within `text`.
    pub fn charToByteOffset(char_idx: usize): usize {
        let seen: usize = 0;
        let i: usize = 0;
        while (i < _.text.len) {
            if (seen == char_idx) {
                return i;
            }
            const b = _.text[i];
            if ((b & 0xC0) != 0x80) {
                seen += 1;
            }
            i += 1;
        }
        return _.text.len;
    }

    /// Converts a byte offset into its character index within `text`.
    pub fn byteToCharOffset(byte_idx: usize): usize {
        const limit = if (byte_idx > _.text.len) { _.text.len } else { byte_idx };
        let count: usize = 0;
        let i: usize = 0;
        while (i < limit) {
            const b = _.text[i];
            if ((b & 0xC0) != 0x80) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }
}
