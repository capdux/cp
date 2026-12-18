// packages/cxx/src/cxx_string.cp — Binding to C++ std::string
// Ported 1:1 from crates.io/cxx@1.0.206 (src/cxx_string.rs)

import { CpVec } from "cap:collections";
import {
    isValidUtf8 as checkValidUtf8,
    firstUtf8ErrorOffset,
    toUtf8Lossy,
    formatDebugLossy,
    cxxHashBytes,
    compareBytes,
} from "./lossy.cp";

/// UTF-8 decoding error returned by `CxxString.toStr()`.
pub struct Utf8Error {
    pub valid_up_to: usize;
    pub message: string;
}

/// Result of `CxxString.toStr()` validation.
pub struct CxxStrResult {
    pub ok: bool;
    pub text: string;
    pub err: Utf8Error;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Binding to C++ `std::string` (mirrors `cxx::CxxString`).
///
/// Maintains an owned byte buffer with a trailing NUL byte invariant (`data[len] == 0`)
/// so C/C++ interop views (`c_str()`) remain valid at all times.
pub struct CxxString {
    pub data: CpVec<u8>;

    /// Creates an empty `CxxString` (`""`).
    pub static fn new(): CxxString {
        let v = CpVec<u8>.withCapacity(1);
        v.push(0); // trailing NUL terminator
        return CxxString { data: v };
    }

    /// Creates a `CxxString` initialized from a UTF-8 string slice.
    pub static fn fromStr(s: string): CxxString {
        let v = CpVec<u8>.withCapacity(s.len + 1);
        let i: usize = 0;
        while (i < s.len) {
            v.push(s[i]);
            i += 1;
        }
        v.push(0);
        return CxxString { data: v };
    }

    /// Creates a `CxxString` initialized from arbitrary raw bytes (may contain non-UTF-8 or interior NULs).
    pub static fn fromBytes(bytes: []const u8): CxxString {
        let v = CpVec<u8>.withCapacity(bytes.len + 1);
        let i: usize = 0;
        while (i < bytes.len) {
            v.push(bytes[i]);
            i += 1;
        }
        v.push(0);
        return CxxString { data: v };
    }

    /// Creates an empty `CxxString` with pre-allocated capacity for `cap` bytes.
    pub static fn withCapacity(cap: usize): CxxString {
        let v = CpVec<u8>.withCapacity(cap + 1);
        v.push(0);
        return CxxString { data: v };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    /// Returns the length of the string in bytes (excluding the trailing NUL).
    /// Mirrors `CxxString::len(&self) -> usize` / `std::string::size()`.
    pub fn len(): usize {
        if (_.data.len == 0) {
            return 0;
        }
        return _.data.len - 1;
    }

    /// Returns true if the string has length 0.
    /// Mirrors `CxxString::is_empty(&self) -> bool`.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the raw byte slice of the string (excluding the trailing NUL).
    /// Mirrors `CxxString::as_bytes(&self) -> &[u8]`.
    pub fn asBytes(): []const u8 {
        const n = _.len();
        return _.data.asSlice()[0..n];
    }

    /// Returns the NUL-terminated byte slice including the trailing `0x00` byte.
    pub fn asBytesWithNul(): []const u8 {
        return _.data.asSlice();
    }

    /// Validates that the contents are valid UTF-8 and returns a `CxxStrResult`.
    /// Mirrors `CxxString::to_str(&self) -> Result<&str, Utf8Error>`.
    pub fn toStr(): CxxStrResult {
        const raw = _.asBytes();
        if (bad_pos := firstUtf8ErrorOffset(raw)) {
            return CxxStrResult {
                ok: false,
                text: "",
                err: Utf8Error {
                    valid_up_to: bad_pos,
                    message: "invalid UTF-8 sequence in CxxString",
                },
            };
        }
        return CxxStrResult {
            ok: true,
            text: raw,
            err: Utf8Error { valid_up_to: raw.len, message: "" },
        };
    }

    /// Returns true if the contents are valid UTF-8.
    pub fn isValidUtf8(): bool {
        return checkValidUtf8(_.asBytes());
    }

    /// Converts the contents into valid UTF-8 bytes, replacing invalid sequences with U+FFFD.
    /// Mirrors `CxxString::to_string_lossy(&self)`.
    pub fn toStringLossy(): CpVec<u8> {
        return toUtf8Lossy(_.asBytes());
    }

    /// Formats the string as a debug-escaped UTF-8 byte buffer (`"..."`).
    pub fn toDebugString(): CpVec<u8> {
        return formatDebugLossy(_.asBytes());
    }

    /// Clears the string contents to empty while preserving trailing NUL.
    /// Mirrors `CxxString::clear(self: Pin<&mut Self>)`.
    pub fn clear(*_) {
        _.data.clear();
        _.data.push(0);
    }

    /// Appends a single byte to the string (mirrors `push_byte`).
    pub fn pushByte(*_, b: u8) {
        if (_.data.len > 0) {
            _.data.set(_.data.len - 1, b);
            _.data.push(0);
        } else {
            _.data.push(b);
            _.data.push(0);
        }
    }

    /// Appends a raw byte slice to the string (mirrors `CxxString::push_bytes`).
    pub fn pushBytes(*_, bytes: []const u8) {
        if (bytes.len == 0) {
            return;
        }
        if (_.data.len > 0) {
            * = _.data.pop();
        }
        let i: usize = 0;
        while (i < bytes.len) {
            _.data.push(bytes[i]);
            i += 1;
        }
        _.data.push(0);
    }

    /// Appends a UTF-8 string slice (mirrors `CxxString::push_str`).
    pub fn pushStr(*_, s: string) {
        _.pushBytes(s);
    }

    /// Truncates the string to at most `new_len` bytes.
    pub fn truncate(*_, new_len: usize) {
        const cur = _.len();
        if (new_len >= cur) {
            return;
        }
        while (_.data.len > new_len + 1) {
            * = _.data.pop();
        }
        _.data.set(new_len, 0);
    }

    /// Returns the byte at index `idx`, or `null` if out of bounds.
    pub fn byteAt(idx: usize): u8? {
        if (idx >= _.len()) {
            return null;
        }
        return _.data.get(idx);
    }

    /// Clones this `CxxString` into an independent owned copy.
    pub fn clone(): CxxString {
        return CxxString.fromBytes(_.asBytes());
    }

    /// Compares equality with another `CxxString`.
    pub fn eq(other: CxxString): bool {
        return compareBytes(_.asBytes(), other.asBytes()) == 0;
    }

    /// Compares equality with a CP `string` slice.
    pub fn eqStr(s: string): bool {
        return compareBytes(_.asBytes(), s) == 0;
    }

    /// Lexicographical comparison against another `CxxString` (`-1`, `0`, `1`).
    pub fn cmp(other: CxxString): i32 {
        return compareBytes(_.asBytes(), other.asBytes());
    }

    /// Computes a 64-bit hash over the string bytes.
    pub fn hash(): u64 {
        return cxxHashBytes(_.asBytes());
    }
}
