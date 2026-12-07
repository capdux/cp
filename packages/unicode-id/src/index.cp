// Source: crates.io/unicode-id@0.3.7 (https://github.com/Boshen/unicode-id, MIT OR Apache-2.0) | Upstream LOC: 1648 -> CP LOC: 1659 (100.7%)
//
// Determine if a Unicode scalar value (`u21`) is a valid identifier character
// according to Unicode Standard Annex #31 (UAX #31) `ID_Start` / `ID_Continue`.
const std = @import("std");
import {
    UNICODE_VERSION_MAJOR,
    UNICODE_VERSION_MINOR,
    UNICODE_VERSION_PATCH,
    CharRange,
    ID_START_TABLE,
    ID_CONTINUE_TABLE,
    bsearchRangeTable,
    derivedIdStart,
    derivedIdContinue,
} from "./tables.cp";

pub const UnicodeVersion = struct {
    pub major: u64;
    pub minor: u64;
    pub patch: u64;
};

/// The version of Unicode that this version of `unicode-id` is based on (18.0.0).
pub const UNICODE_VERSION: UnicodeVersion = UnicodeVersion {
    major: UNICODE_VERSION_MAJOR,
    minor: UNICODE_VERSION_MINOR,
    patch: UNICODE_VERSION_PATCH,
};

pub const Range = CharRange;
pub const START_TABLE = ID_START_TABLE;
pub const CONTINUE_TABLE = ID_CONTINUE_TABLE;

/// Returns whether the specified Unicode scalar value `c` satisfies the
/// `ID_Start` Unicode property (UAX #31).
pub fn isIdStart(c: u21): bool {
    if ((c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z')) {
        return true;
    }
    return c > 0x7F and derivedIdStart(c);
}

/// Returns whether the specified Unicode scalar value `c` satisfies the
/// `ID_Continue` Unicode property (UAX #31).
pub fn isIdContinue(c: u21): bool {
    if ((c >= 'a' and c <= 'z')
        or (c >= 'A' and c <= 'Z')
        or (c >= '0' and c <= '9')
        or c == '_')
    {
        return true;
    }
    return c > 0x7F and derivedIdContinue(c);
}

/// Returns whether `c` is a valid ASCII-only `ID_Start` byte.
pub fn isAsciiIdStart(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z');
}

/// Returns whether `c` is a valid ASCII-only `ID_Continue` byte.
pub fn isAsciiIdContinue(b: u8): bool {
    return (b >= 'a' and b <= 'z')
        or (b >= 'A' and b <= 'Z')
        or (b >= '0' and b <= '9')
        or b == '_';
}

/// Returns whether a UTF-8 string is a non-empty valid UAX #31 identifier
/// (first scalar satisfies `isIdStart`, remaining scalars satisfy `isIdContinue`).
pub fn isValidIdentifier(s: []const u8): bool {
    if (s.len == 0) {
        return false;
    }
    let idx: usize = 0;
    let first = true;
    while (idx < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[idx]) catch return false;
        if (idx + seq_len > s.len) {
            return false;
        }
        const cp = std.unicode.utf8Decode(s[idx..idx + seq_len]) catch return false;
        if (first) {
            if (!isIdStart(cp)) {
                return false;
            }
            first = false;
        } else {
            if (!isIdContinue(cp)) {
                return false;
            }
        }
        idx += seq_len;
    }
    return !first;
}

/// Namespace wrapper matching Rust's `UnicodeID::is_id_start` / `UnicodeID::is_id_continue`.
pub struct UnicodeID {
    pub static fn isIdStartChar(c: u21): bool {
        return isIdStart(c);
    }

    pub static fn isIdContinueChar(c: u21): bool {
        return isIdContinue(c);
    }
}
