// Source: crates.io/regex-syntax (https://github.com/rust-lang/regex)
/// Debug formatting helpers for bytes and UTF-8 sequences.
/// 1:1 port of upstream `regex_syntax::debug`.

/// Result of decoding a single UTF-8 codepoint from a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8DecodeResult {
    /// `true` if a valid UTF-8 scalar value was decoded.
    pub valid: bool,
    /// Decoded Unicode scalar value when `valid` is `true`, else the raw invalid byte.
    pub codepoint: u32,
    /// Number of bytes consumed (`1..=4` when valid, `1` when invalid).
    pub byte_len: usize,
}

/// A type that wraps a single byte with a convenient debug escaping helper.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DebugByte {
    /// The wrapped byte.
    pub value: u8,

    /// Formats this byte into `out`, returning the number of bytes written.
    /// Special-cases ASCII space as `' '` and escapes control/non-ASCII bytes as `\xHH`.
    pub fn fmtInto(out: []u8): usize {
        if (_.value == 0x20) {
            if (out.len < 3) { return 0; }
            out[0] = 0x27;
            out[1] = 0x20;
            out[2] = 0x27;
            return 3;
        }
        return escapeAsciiByte(_.value, out, true);
    }
}

/// A type that provides a human-readable debug representation for arbitrary bytes.
///
/// This generally works best when the bytes are presumed to be mostly UTF-8,
/// but works for any byte sequence.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DebugBytes {
    /// Underlying byte slice.
    pub bytes: []const u8,

    /// Formats the byte slice as a quoted debug string into `out`, returning bytes written.
    pub fn fmtInto(out: []u8): usize {
        let pos: usize = 0;
        if (pos < out.len) {
            out[pos] = 0x22;
            pos = pos + 1;
        }
        let idx: usize = 0;
        while (idx < _.bytes.len) {
            let decoded = utf8Decode(_.bytes[idx.._.bytes.len]);
            if (decoded == null) {
                break;
            }
            let d = decoded.?;
            if (!d.valid) {
                pos = pos + writeHexByte(d.codepoint as u8, out[pos..out.len], false);
                idx = idx + 1;
                continue;
            }
            idx = idx + d.byte_len;
            let ch = d.codepoint;
            if (ch == 0) {
                if (pos + 2 <= out.len) {
                    out[pos] = 0x5C;
                    out[pos + 1] = 0x30;
                    pos = pos + 2;
                }
            } else if ((ch >= 0x01 && ch <= 0x08) || ch == 0x0B || ch == 0x0C || (ch >= 0x0E && ch <= 0x19) || ch == 0x7F) {
                pos = pos + writeHexByte(ch as u8, out[pos..out.len], false);
            } else if (ch == 0x0A) {
                if (pos + 2 <= out.len) {
                    out[pos] = 0x5C;
                    out[pos + 1] = 0x6E;
                    pos = pos + 2;
                }
            } else if (ch == 0x0D) {
                if (pos + 2 <= out.len) {
                    out[pos] = 0x5C;
                    out[pos + 1] = 0x72;
                    pos = pos + 2;
                }
            } else if (ch == 0x09) {
                if (pos + 2 <= out.len) {
                    out[pos] = 0x5C;
                    out[pos + 1] = 0x74;
                    pos = pos + 2;
                }
            } else if (ch == 0x5C || ch == 0x22) {
                if (pos + 2 <= out.len) {
                    out[pos] = 0x5C;
                    out[pos + 1] = ch as u8;
                    pos = pos + 2;
                }
            } else if (ch >= 0x20 && ch <= 0x7E) {
                if (pos < out.len) {
                    out[pos] = ch as u8;
                    pos = pos + 1;
                }
            } else {
                let written = utf8Encode(ch, out[pos..out.len]);
                pos = pos + written;
            }
        }
        if (pos < out.len) {
            out[pos] = 0x22;
            pos = pos + 1;
        }
        return pos;
    }
}

fn hexDigit(v: u8, upper: bool): u8 {
    if (v < 10) {
        return 0x30 + v;
    }
    if (upper) {
        return 0x41 + (v - 10);
    }
    return 0x61 + (v - 10);
}

fn writeHexByte(b: u8, out: []u8, upper: bool): usize {
    if (out.len < 4) {
        return 0;
    }
    out[0] = 0x5C;
    out[1] = 0x78;
    out[2] = hexDigit((b >> 4) & 0x0F, upper);
    out[3] = hexDigit(b & 0x0F, upper);
    return 4;
}

/// Escapes a single ASCII/raw byte into `out`, returning bytes written.
pub fn escapeAsciiByte(b: u8, out: []u8, upper_hex: bool): usize {
    if (b == 0x09) {
        if (out.len < 2) { return 0; }
        out[0] = 0x5C; out[1] = 0x74; return 2;
    }
    if (b == 0x0A) {
        if (out.len < 2) { return 0; }
        out[0] = 0x5C; out[1] = 0x6E; return 2;
    }
    if (b == 0x0D) {
        if (out.len < 2) { return 0; }
        out[0] = 0x5C; out[1] = 0x72; return 2;
    }
    if (b == 0x5C || b == 0x27 || b == 0x22) {
        if (out.len < 2) { return 0; }
        out[0] = 0x5C; out[1] = b; return 2;
    }
    if (b >= 0x20 && b <= 0x7E) {
        if (out.len < 1) { return 0; }
        out[0] = b; return 1;
    }
    return writeHexByte(b, out, upper_hex);
}

/// Returns the expected UTF-8 sequence length for leading byte `b`, or `0` if invalid.
pub fn utf8ByteLen(byte: u8): usize {
    if (byte <= 0x7F) {
        return 1;
    }
    if ((byte & 0xC0) == 0x80) {
        return 0;
    }
    if (byte <= 0xDF) {
        return 2;
    }
    if (byte <= 0xEF) {
        return 3;
    }
    if (byte <= 0xF7) {
        return 4;
    }
    return 0;
}

/// Decodes the next UTF-8 encoded codepoint from the given byte slice.
///
/// If no valid encoding of a codepoint exists at the beginning of the given
/// byte slice, then `valid = false` and `codepoint` holds the first byte.
/// Returns `null` if and only if `bytes` is empty.
pub fn utf8Decode(bytes: []const u8): Utf8DecodeResult? {
    if (bytes.len == 0) {
        return null;
    }
    let b0 = bytes[0];
    let n = utf8ByteLen(b0);
    if (n == 0 || n > bytes.len) {
        return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
    }
    if (n == 1) {
        return Utf8DecodeResult { valid: true, codepoint: b0 as u32, byte_len: 1 };
    }
    if (n == 2) {
        let b1 = bytes[1];
        if ((b1 & 0xC0) != 0x80) {
            return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
        }
        let cp = (((b0 & 0x1F) as u32) << 6) | ((b1 & 0x3F) as u32);
        if (cp < 0x80) {
            return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
        }
        return Utf8DecodeResult { valid: true, codepoint: cp, byte_len: 2 };
    }
    if (n == 3) {
        let b1 = bytes[1];
        let b2 = bytes[2];
        if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) {
            return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
        }
        let cp = (((b0 & 0x0F) as u32) << 12) | (((b1 & 0x3F) as u32) << 6) | ((b2 & 0x3F) as u32);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
        }
        return Utf8DecodeResult { valid: true, codepoint: cp, byte_len: 3 };
    }
    let b1 = bytes[1];
    let b2 = bytes[2];
    let b3 = bytes[3];
    if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
        return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
    }
    let cp = (((b0 & 0x07) as u32) << 18) | (((b1 & 0x3F) as u32) << 12) | (((b2 & 0x3F) as u32) << 6) | ((b3 & 0x3F) as u32);
    if (cp < 0x10000 || cp > 0x10FFFF) {
        return Utf8DecodeResult { valid: false, codepoint: b0 as u32, byte_len: 1 };
    }
    return Utf8DecodeResult { valid: true, codepoint: cp, byte_len: 4 };
}

/// Encodes a Unicode scalar value `cp` as UTF-8 into `out`, returning the number of bytes written (`1..=4`, or `0` on invalid/insufficient buffer).
pub fn utf8Encode(cp: u32, out: []u8): usize {
    if (cp <= 0x7F) {
        if (out.len < 1) { return 0; }
        out[0] = cp as u8;
        return 1;
    }
    if (cp <= 0x7FF) {
        if (out.len < 2) { return 0; }
        out[0] = (0xC0 | ((cp >> 6) & 0x1F)) as u8;
        out[1] = (0x80 | (cp & 0x3F)) as u8;
        return 2;
    }
    if (cp <= 0xFFFF) {
        if ((cp >= 0xD800 && cp <= 0xDFFF) || out.len < 3) { return 0; }
        out[0] = (0xE0 | ((cp >> 12) & 0x0F)) as u8;
        out[1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[2] = (0x80 | (cp & 0x3F)) as u8;
        return 3;
    }
    if (cp <= 0x10FFFF) {
        if (out.len < 4) { return 0; }
        out[0] = (0xF0 | ((cp >> 18) & 0x07)) as u8;
        out[1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
        out[2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[3] = (0x80 | (cp & 0x3F)) as u8;
        return 4;
    }
    return 0;
}

/// Returns the UTF-8 encoded byte length of Unicode scalar value `cp`.
pub fn utf8ScalarLen(cp: u32): usize {
    if (cp <= 0x7F) { return 1; }
    if (cp <= 0x7FF) { return 2; }
    if (cp <= 0xFFFF) { return 3; }
    return 4;
}
