// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Stepwise cursors for walking `ZeroTrieSimpleAscii` and `ZeroAsciiIgnoreCaseTrie`.
// Mirrors Rust `zerotrie-0.2.4/src/cursor.rs`.

import {
    ZeroTrieBuilderOptions,
    isAsciiByte,
} from "./error.cp";
import {
    AsciiProbeResult,
    probeParameterized,
    stepParameterized,
    takeValue as readerTakeValue,
} from "./reader.cp";

export { AsciiProbeResult };

/// Error returned when writing non-ASCII data to an ASCII trie cursor.
/// Mirrors `core::fmt::Error` returned by `impl fmt::Write for ZeroTrieSimpleAsciiCursor`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CursorWriteError {
    /// Encountered a byte >= 0x80 while writing a string/byte slice to an ASCII cursor.
    NonAsciiByte,
    /// Encountered a Unicode scalar value >= 0x80 while writing a character to an ASCII cursor.
    NonAsciiChar,
}

/// Result of a longest-prefix search performed via a cursor.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CursorPrefixMatch {
    /// Length in bytes of the longest matched prefix.
    pub matched_len: usize,
    /// Value associated with the longest matched prefix (0 if `found == false`).
    pub value: usize,
    /// `true` if at least one prefix (possibly the empty prefix) had a value.
    pub found: bool,
}

/// Result of normalizing a query key through a `ZeroAsciiIgnoreCaseTrieCursor`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct NormalizedLookupResult {
    /// Associated trie value if the full key matched, or `null` if not found.
    pub value: usize?,
    /// Number of canonical bytes written into the output buffer.
    pub written_len: usize,
    /// `true` if any byte changed ASCII case during normalization.
    pub case_changed: bool,
}

/// Trait mirroring `core::fmt::Write` for stepwise ASCII trie cursors.
pub trait CursorWrite {
    /// Steps the cursor through each ASCII byte of `s`.
    /// Returns `CursorWriteError.NonAsciiByte` if any byte is non-ASCII.
    fn writeStr(*_, s: []const u8): CursorWriteError?;

    /// Steps the cursor by a single Unicode scalar value `c`.
    /// Returns `CursorWriteError.NonAsciiChar` if `c >= 128`.
    fn writeChar(*_, c: u32): CursorWriteError?;
}

/// A cursor into a `ZeroTrieSimpleAscii`, useful for stepwise lookup, longest-prefix
/// matching, and edge-by-edge probing without allocating.
///
/// Mirrors Rust `zerotrie::cursor::ZeroTrieSimpleAsciiCursor<'a>`.
@[Clone, PartialEq, Eq, Debug]
pub struct ZeroTrieSimpleAsciiCursor {
    /// Current sub-trie byte slice.
    pub store: []const u8,

    /// Creates a new cursor positioned at the root of `trie_bytes`.
    pub static fn fromBytes(trie_bytes: []const u8): ZeroTrieSimpleAsciiCursor {
        return ZeroTrieSimpleAsciiCursor { store: trie_bytes };
    }

    /// Steps the cursor one character into the trie based on `byte`.
    /// If the byte does not match (or is non-ASCII), the cursor becomes empty.
    ///
    /// Mirrors Rust `ZeroTrieSimpleAsciiCursor::step`.
    pub fn step(*_, byte: u8) {
        let res = stepParameterized(ZeroTrieBuilderOptions.simpleAscii(), _.store, byte);
        _.store = res.trie;
    }

    /// Steps the cursor one byte into the trie, returning `true` if the byte matched.
    pub fn stepChecked(*_, byte: u8): bool {
        let res = stepParameterized(ZeroTrieBuilderOptions.simpleAscii(), _.store, byte);
        _.store = res.trie;
        if (_m := res.matched) {
            return true;
        }
        return false;
    }

    /// Steps the cursor through all bytes of `bytes`, stopping early if the cursor becomes empty.
    pub fn stepBytes(*_, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            if (_.store.len == 0) {
                return;
            }
            _.step(bytes[i]);
            i = i + 1;
        }
    }

    /// Takes the value at the current position, if any.
    ///
    /// Calling this on a fresh cursor is equivalent to looking up `""`, except
    /// it consumes the value node so subsequent calls at the same position return `null`.
    ///
    /// Mirrors Rust `ZeroTrieSimpleAsciiCursor::take_value`.
    pub fn takeValue(*_): usize? {
        let res = readerTakeValue(_.store);
        _.store = res.trie;
        return res.value;
    }

    /// Steps the cursor one character into the trie based on an edge `index`,
    /// returning the corresponding `AsciiProbeResult` (byte and total siblings).
    ///
    /// Mirrors Rust `ZeroTrieSimpleAsciiCursor::probe`.
    pub fn probe(*_, index: usize): AsciiProbeResult? {
        let res = probeParameterized(ZeroTrieBuilderOptions.simpleAscii(), _.store, index);
        _.store = res.trie;
        return res.probe;
    }

    /// Checks whether the cursor points to an empty trie.
    ///
    /// Mirrors Rust `ZeroTrieSimpleAsciiCursor::is_empty`.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the number of remaining bytes in the cursor's sub-trie slice.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying remaining sub-trie byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns an independent copy of this cursor at the same position
    /// (cheap slice copy, useful before calling `probe()`).
    pub fn cloneCursor(): ZeroTrieSimpleAsciiCursor {
        return ZeroTrieSimpleAsciiCursor { store: _.store };
    }

    /// Steps through each ASCII byte of `s`. Returns `CursorWriteError.NonAsciiByte`
    /// if a non-ASCII byte is encountered.
    ///
    /// Mirrors `impl fmt::Write for ZeroTrieSimpleAsciiCursor::write_str`.
    pub fn writeStr(*_, s: []const u8): CursorWriteError? {
        let i: usize = 0;
        while (i < s.len) {
            let b: u8 = s[i];
            if (!isAsciiByte(b)) {
                return CursorWriteError.NonAsciiByte;
            }
            _.step(b);
            i = i + 1;
        }
        return null;
    }

    /// Steps the cursor by a single ASCII Unicode scalar `c`.
    /// Returns `CursorWriteError.NonAsciiChar` if `c >= 128`.
    ///
    /// Mirrors `impl fmt::Write for ZeroTrieSimpleAsciiCursor::write_char`.
    pub fn writeChar(*_, c: u32): CursorWriteError? {
        if (c >= 128) {
            return CursorWriteError.NonAsciiChar;
        }
        _.step(c as u8);
        return null;
    }

    /// Finds the longest prefix of `query` that has a value in the trie reachable
    /// from the current cursor position.
    pub fn longestPrefixMatch(*_, query: []const u8): CursorPrefixMatch {
        let best_found: bool = false;
        let best_len: usize = 0;
        let best_val: usize = 0;

        let i: usize = 0;
        while (i < query.len) {
            if (_.isEmpty()) {
                break;
            }
            if (v := _.takeValue()) {
                best_found = true;
                best_len = i;
                best_val = v;
            }
            _.step(query[i]);
            i = i + 1;
        }
        if (!_.isEmpty()) {
            if (v := _.takeValue()) {
                best_found = true;
                best_len = i;
                best_val = v;
            }
        }
        return CursorPrefixMatch {
            matched_len: best_len,
            value: best_val,
            found: best_found,
        };
    }

    /// Follows edge index 0 repeatedly until the first value in the sub-trie is found,
    /// writing the key bytes into `key_out` and returning `(written_len, value)`.
    pub fn extractFirstValue(*_, key_out: []u8): CursorPrefixMatch {
        let pos: usize = 0;
        while (true) {
            if (v := _.takeValue()) {
                return CursorPrefixMatch {
                    matched_len: pos,
                    value: v,
                    found: true,
                };
            }
            if (p := _.probe(0)) {
                if (pos < key_out.len) {
                    key_out[pos] = p.byte;
                }
                pos = pos + 1;
            } else {
                return CursorPrefixMatch {
                    matched_len: pos,
                    value: 0,
                    found: false,
                };
            }
        }
    }
}

impl CursorWrite for ZeroTrieSimpleAsciiCursor {
    fn writeStr(*_, s: []const u8): CursorWriteError? {
        return _.writeStr(s);
    }

    fn writeChar(*_, c: u32): CursorWriteError? {
        return _.writeChar(c);
    }
}

/// A cursor into a `ZeroAsciiIgnoreCaseTrie`, useful for stepwise case-insensitive
/// lookup and canonical case normalization.
///
/// Mirrors Rust `zerotrie::cursor::ZeroAsciiIgnoreCaseTrieCursor<'a>`.
@[Clone, PartialEq, Eq, Debug]
pub struct ZeroAsciiIgnoreCaseTrieCursor {
    /// Current sub-trie byte slice.
    pub store: []const u8,

    /// Creates a new cursor positioned at the root of `trie_bytes`.
    pub static fn fromBytes(trie_bytes: []const u8): ZeroAsciiIgnoreCaseTrieCursor {
        return ZeroAsciiIgnoreCaseTrieCursor { store: trie_bytes };
    }

    /// Steps the cursor one byte into the trie (case-insensitive).
    ///
    /// Returns the canonical byte stored in the trie if matched (which may differ
    /// in ASCII case from `byte`), or `null` if unmatched.
    ///
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrieCursor::step`.
    pub fn step(*_, byte: u8): u8? {
        let res = stepParameterized(ZeroTrieBuilderOptions.asciiIgnoreCase(), _.store, byte);
        _.store = res.trie;
        return res.matched;
    }

    /// Steps the cursor through all bytes of `bytes`, returning `false` if any byte fails to match.
    pub fn stepBytes(*_, bytes: []const u8): bool {
        let i: usize = 0;
        while (i < bytes.len) {
            if (_m := _.step(bytes[i])) {
                i = i + 1;
            } else {
                return false;
            }
        }
        return true;
    }

    /// Takes the value at the current position, if any.
    ///
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrieCursor::take_value`.
    pub fn takeValue(*_): usize? {
        let res = readerTakeValue(_.store);
        _.store = res.trie;
        return res.value;
    }

    /// Probes the next byte at edge `index` in the cursor.
    ///
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrieCursor::probe`.
    pub fn probe(*_, index: usize): AsciiProbeResult? {
        let res = probeParameterized(ZeroTrieBuilderOptions.asciiIgnoreCase(), _.store, index);
        _.store = res.trie;
        return res.probe;
    }

    /// Checks whether the cursor points to an empty trie.
    ///
    /// Mirrors Rust `ZeroAsciiIgnoreCaseTrieCursor::is_empty`.
    pub fn isEmpty(): bool {
        return _.store.len == 0;
    }

    /// Returns the number of remaining bytes in the cursor's sub-trie slice.
    pub fn byteLen(): usize {
        return _.store.len;
    }

    /// Returns the underlying remaining sub-trie byte slice.
    pub fn asBytes(): []const u8 {
        return _.store;
    }

    /// Returns an independent copy of this cursor at the same position.
    pub fn cloneCursor(): ZeroAsciiIgnoreCaseTrieCursor {
        return ZeroAsciiIgnoreCaseTrieCursor { store: _.store };
    }

    /// Steps through each ASCII byte of `s`. Returns `CursorWriteError.NonAsciiByte`
    /// if a non-ASCII byte is encountered.
    ///
    /// Mirrors `impl fmt::Write for ZeroAsciiIgnoreCaseTrieCursor::write_str`.
    pub fn writeStr(*_, s: []const u8): CursorWriteError? {
        let i: usize = 0;
        while (i < s.len) {
            let b: u8 = s[i];
            if (!isAsciiByte(b)) {
                return CursorWriteError.NonAsciiByte;
            }
            let _matched = _.step(b);
            i = i + 1;
        }
        return null;
    }

    /// Steps the cursor by a single ASCII Unicode scalar `c`.
    /// Returns `CursorWriteError.NonAsciiChar` if `c >= 128`.
    ///
    /// Mirrors `impl fmt::Write for ZeroAsciiIgnoreCaseTrieCursor::write_char`.
    pub fn writeChar(*_, c: u32): CursorWriteError? {
        if (c >= 128) {
            return CursorWriteError.NonAsciiChar;
        }
        let _matched = _.step(c as u8);
        return null;
    }

    /// Looks up `query` case-insensitively while writing the canonical trie-cased bytes
    /// into `normalized_out`.
    pub fn normalizeAndLookup(*_, query: []const u8, normalized_out: []u8): NormalizedLookupResult {
        let i: usize = 0;
        let changed: bool = false;
        while (i < query.len) {
            let input_byte: u8 = query[i];
            if (matched := _.step(input_byte)) {
                if (i < normalized_out.len) {
                    normalized_out[i] = matched;
                }
                if (matched != input_byte) {
                    changed = true;
                }
                i = i + 1;
            } else {
                return NormalizedLookupResult {
                    value: null,
                    written_len: i,
                    case_changed: changed,
                };
            }
        }
        return NormalizedLookupResult {
            value: _.takeValue(),
            written_len: i,
            case_changed: changed,
        };
    }
}

impl CursorWrite for ZeroAsciiIgnoreCaseTrieCursor {
    fn writeStr(*_, s: []const u8): CursorWriteError? {
        return _.writeStr(s);
    }

    fn writeChar(*_, c: u32): CursorWriteError? {
        return _.writeChar(c);
    }
}

/// Unified cursor facade supporting both `ZeroTrieSimpleAsciiCursor` and
/// `ZeroAsciiIgnoreCaseTrieCursor`.
@[Clone, PartialEq, Eq, Debug]
pub enum ZeroTrieCursor {
    /// Cursor over a case-sensitive `ZeroTrieSimpleAscii`.
    SimpleAscii(ZeroTrieSimpleAsciiCursor),
    /// Cursor over a case-insensitive `ZeroAsciiIgnoreCaseTrie`.
    AsciiIgnoreCase(ZeroAsciiIgnoreCaseTrieCursor),

    /// Creates a case-sensitive ASCII cursor from `bytes`.
    pub static fn simpleAscii(bytes: []const u8): ZeroTrieCursor {
        return ZeroTrieCursor.SimpleAscii(ZeroTrieSimpleAsciiCursor.fromBytes(bytes));
    }

    /// Creates a case-insensitive ASCII cursor from `bytes`.
    pub static fn asciiIgnoreCase(bytes: []const u8): ZeroTrieCursor {
        return ZeroTrieCursor.AsciiIgnoreCase(ZeroAsciiIgnoreCaseTrieCursor.fromBytes(bytes));
    }

    /// Returns `true` if the underlying cursor points to an empty sub-trie.
    pub fn isEmpty(): bool {
        match (_) {
            ZeroTrieCursor.SimpleAscii(c) => {
                return c.isEmpty();
            }
            ZeroTrieCursor.AsciiIgnoreCase(c) => {
                return c.isEmpty();
            }
        }
    }

    /// Returns the remaining sub-trie bytes of the underlying cursor.
    pub fn asBytes(): []const u8 {
        match (_) {
            ZeroTrieCursor.SimpleAscii(c) => {
                return c.asBytes();
            }
            ZeroTrieCursor.AsciiIgnoreCase(c) => {
                return c.asBytes();
            }
        }
    }
}
