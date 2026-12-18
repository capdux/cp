// packages/cxx/src/lossy.cp — UTF-8 validation, lossy decoding, and FNV-1a hashing
// Ported 1:1 from crates.io/cxx@1.0.206 (src/lossy.rs, src/fmt.rs, src/hash.rs)

import { CpVec } from "cap:collections";

/// Unicode replacement character U+FFFD encoded in UTF-8 (`EF BF BD`).
pub const UTF8_REPLACEMENT_0: u8 = 0xEF;
pub const UTF8_REPLACEMENT_1: u8 = 0xBF;
pub const UTF8_REPLACEMENT_2: u8 = 0xBD;

/// Result of inspecting a single UTF-8 sequence starting at `offset`.
pub struct Utf8Step {
    pub valid: bool;
    pub byte_len: usize;
    pub codepoint: u32;
}

/// Validates and decodes a single UTF-8 codepoint starting at `bytes[offset]`.
pub fn decodeUtf8Step(bytes: []const u8, offset: usize): Utf8Step {
    if (offset >= bytes.len) {
        return Utf8Step { valid: false, byte_len: 0, codepoint: 0xFFFD };
    }
    const b0 = bytes[offset];
    // 1-byte ASCII: 0xxxxxxx
    if (b0 < 0x80) {
        return Utf8Step { valid: true, byte_len: 1, codepoint: b0 as u32 };
    }
    // 2-byte sequence: 110xxxxx 10xxxxxx (U+0080..U+07FF)
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        if (offset + 1 < bytes.len) {
            const b1 = bytes[offset + 1];
            if ((b1 & 0xC0) == 0x80) {
                const cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
                return Utf8Step { valid: true, byte_len: 2, codepoint: cp };
            }
        }
        return Utf8Step { valid: false, byte_len: 1, codepoint: 0xFFFD };
    }
    // 3-byte sequence: 1110xxxx 10xxxxxx 10xxxxxx (U+0800..U+FFFF, excluding surrogates)
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (offset + 2 < bytes.len) {
            const b1 = bytes[offset + 1];
            const b2 = bytes[offset + 2];
            const b1_ok = (b1 & 0xC0) == 0x80;
            const b2_ok = (b2 & 0xC0) == 0x80;
            if (b1_ok && b2_ok) {
                const cp = (((b0 & 0x0F) as u32) << 12)
                    | (((b1 & 0x3F) as u32) << 6)
                    | ((b2 & 0x3F) as u32);
                const overlong = cp < 0x800;
                const surrogate = cp >= 0xD800 && cp <= 0xDFFF;
                if (!overlong && !surrogate) {
                    return Utf8Step { valid: true, byte_len: 3, codepoint: cp };
                }
            }
        }
        return Utf8Step { valid: false, byte_len: 1, codepoint: 0xFFFD };
    }
    // 4-byte sequence: 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx (U+10000..U+10FFFF)
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (offset + 3 < bytes.len) {
            const b1 = bytes[offset + 1];
            const b2 = bytes[offset + 2];
            const b3 = bytes[offset + 3];
            if (((b1 & 0xC0) == 0x80) && ((b2 & 0xC0) == 0x80) && ((b3 & 0xC0) == 0x80)) {
                const cp = (((b0 & 0x07) as u32) << 18)
                    | (((b1 & 0x3F) as u32) << 12)
                    | (((b2 & 0x3F) as u32) << 6)
                    | ((b3 & 0x3F) as u32);
                if (cp >= 0x10000 && cp <= 0x10FFFF) {
                    return Utf8Step { valid: true, byte_len: 4, codepoint: cp };
                }
            }
        }
        return Utf8Step { valid: false, byte_len: 1, codepoint: 0xFFFD };
    }
    return Utf8Step { valid: false, byte_len: 1, codepoint: 0xFFFD };
}

/// Returns true if `bytes` is completely valid UTF-8.
pub fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        const step = decodeUtf8Step(bytes, i);
        if (!step.valid) {
            return false;
        }
        i += step.byte_len;
    }
    return true;
}

/// Returns the byte index of the first invalid UTF-8 byte, or `null` if valid.
pub fn firstUtf8ErrorOffset(bytes: []const u8): usize? {
    let i: usize = 0;
    while (i < bytes.len) {
        const step = decodeUtf8Step(bytes, i);
        if (!step.valid) {
            return i;
        }
        i += step.byte_len;
    }
    return null;
}

/// Converts arbitrary C++ byte sequences into valid UTF-8, replacing invalid byte runs
/// with U+FFFD (`\u{FFFD}`), matching upstream `cxx::lossy::display`.
pub fn toUtf8Lossy(bytes: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(bytes.len);
    let i: usize = 0;
    while (i < bytes.len) {
        const step = decodeUtf8Step(bytes, i);
        if (step.valid) {
            let k: usize = 0;
            while (k < step.byte_len) {
                out.push(bytes[i + k]);
                k += 1;
            }
            i += step.byte_len;
        } else {
            out.push(UTF8_REPLACEMENT_0);
            out.push(UTF8_REPLACEMENT_1);
            out.push(UTF8_REPLACEMENT_2);
            i += 1;
        }
    }
    return out;
}

/// Escapes `bytes` into a Rust/C++ debug-quoted representation (`"..."` with `\xNN` escapes
/// for invalid UTF-8 or control characters), matching upstream `cxx::lossy::debug`.
pub fn formatDebugLossy(bytes: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(bytes.len + 2);
    out.push(34); // '"'
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b == 34) {
            out.push(92); out.push(34);
            i += 1;
        } else if (b == 92) {
            out.push(92); out.push(92);
            i += 1;
        } else if (b == 10) {
            out.push(92); out.push(110);
            i += 1;
        } else if (b == 13) {
            out.push(92); out.push(114);
            i += 1;
        } else if (b == 9) {
            out.push(92); out.push(116);
            i += 1;
        } else if (b >= 32 && b < 127) {
            out.push(b);
            i += 1;
        } else {
            const step = decodeUtf8Step(bytes, i);
            if (step.valid && step.byte_len > 1) {
                let k: usize = 0;
                while (k < step.byte_len) {
                    out.push(bytes[i + k]);
                    k += 1;
                }
                i += step.byte_len;
            } else {
                const hex = "0123456789abcdef";
                out.push(92); // '\\'
                out.push(120); // 'x'
                out.push(hex[(b >> 4) as usize]);
                out.push(hex[(b & 0x0F) as usize]);
                i += 1;
            }
        }
    }
    out.push(34); // '"'
    return out;
}

/// Computes a 64-bit FNV-1a hash over a byte slice (mirrors `cxx::hash` utility).
pub fn cxxHashBytes(bytes: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < bytes.len) {
        h = h ^ (bytes[i] as u64);
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}

/// Lexicographical comparison of two byte slices returning `-1`, `0`, or `1`.
pub fn compareBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
        i += 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
