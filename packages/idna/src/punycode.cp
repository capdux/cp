// Source: crates.io/idna (https://github.com/servo/rust-url)
// Punycode (RFC 3492) implementation for CP, 1:1 parity with `idna-1.1.0/src/punycode.rs`.
//
// Since Punycode fundamentally works on Unicode scalar values (code points `u32`),
// `encode` and `decode` operate on slices of `u32` code points, while `encode_str`
// and `decode_to_string` provide convenience wrappers for UTF-8 byte slices.

import { toLowerByte } from "cap:ascii";

/// Bootstring base parameter for Punycode (RFC 3492 Section 5).
pub const BASE: u32 = 36;
/// Bootstring minimum threshold parameter for Punycode (RFC 3492 Section 5).
pub const T_MIN: u32 = 1;
/// Bootstring maximum threshold parameter for Punycode (RFC 3492 Section 5).
pub const T_MAX: u32 = 26;
/// Bootstring skew parameter for Punycode (RFC 3492 Section 5).
pub const SKEW: u32 = 38;
/// Bootstring damp parameter for Punycode (RFC 3492 Section 5).
pub const DAMP: u32 = 700;
/// Bootstring initial bias parameter for Punycode (RFC 3492 Section 5).
pub const INITIAL_BIAS: u32 = 72;
/// Bootstring initial code point `n` parameter for Punycode (RFC 3492 Section 5).
pub const INITIAL_N: u32 = 0x80;

/// Maximum Unicode scalar value (`char::MAX`).
pub const MAX_CODE_POINT: u32 = 0x10FFFF;
/// Maximum number of non-ASCII insertions buffered in `Decoder` (mirrors `SmallVec<[(usize, char); 59]>`).
pub const DECODER_MAX_INSERTIONS: usize = 256;

/// Bias adaptation function (RFC 3492 Section 6.1).
pub fn adapt(delta_in: u32, num_points: u32, first_time: bool): u32 {
    let delta: u32 = if (first_time) delta_in / DAMP else delta_in / (2 as u32);
    delta = delta + (delta / num_points);
    let k: u32 = 0;
    const limit: u32 = ((BASE - T_MIN) * T_MAX) / (2 as u32);
    while (delta > limit) {
        delta = delta / (BASE - T_MIN);
        k = k + BASE;
    }
    return k + (((BASE - T_MIN + (1 as u32)) * delta) / (delta + SKEW));
}

/// Checked addition for `u32`, returning `null` on overflow.
pub fn checkedAddU32(a: u32, b: u32): u32? {
    const max_val: u32 = 0xFFFFFFFF;
    if (a > max_val - b) {
        return null;
    }
    return a + b;
}

/// Checked multiplication for `u32`, returning `null` on overflow.
pub fn checkedMulU32(a: u32, b: u32): u32? {
    if (a == 0 || b == 0) {
        return 0;
    }
    const max_val: u32 = 0xFFFFFFFF;
    if (a > max_val / b) {
        return null;
    }
    return a * b;
}

/// Returns true if `cp` is a valid Unicode scalar value (not a surrogate and `<= 0x10FFFF`).
pub fn isValidUnicodeScalar(cp: u32): bool {
    if (cp > MAX_CODE_POINT) {
        return false;
    }
    if (cp >= 0xD800 && cp <= 0xDFFF) {
        return false;
    }
    return true;
}

/// Encodes a single Unicode scalar value `cp` into UTF-8 bytes at `out[pos..]`.
/// Returns the number of bytes written (1..=4), or 0 if `out` has insufficient space.
pub fn encodeUtf8Char(cp: u32, out: []u8, pos: usize): usize {
    if (cp < 0x80) {
        if (pos + 1 > out.len) {
            return 0;
        }
        out[pos] = cp as u8;
        return 1;
    }
    if (cp < 0x800) {
        if (pos + 2 > out.len) {
            return 0;
        }
        out[pos] = (0xC0 | (cp >> 6)) as u8;
        out[pos + 1] = (0x80 | (cp & 0x3F)) as u8;
        return 2;
    }
    if (cp < 0x10000) {
        if (pos + 3 > out.len) {
            return 0;
        }
        out[pos] = (0xE0 | (cp >> 12)) as u8;
        out[pos + 1] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[pos + 2] = (0x80 | (cp & 0x3F)) as u8;
        return 3;
    }
    if (cp <= MAX_CODE_POINT) {
        if (pos + 4 > out.len) {
            return 0;
        }
        out[pos] = (0xF0 | (cp >> 18)) as u8;
        out[pos + 1] = (0x80 | ((cp >> 12) & 0x3F)) as u8;
        out[pos + 2] = (0x80 | ((cp >> 6) & 0x3F)) as u8;
        out[pos + 3] = (0x80 | (cp & 0x3F)) as u8;
        return 4;
    }
    return 0;
}

/// Result of decoding one UTF-8 code point from a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8DecodeStep {
    /// Decoded Unicode scalar value, or `0xFFFD` on malformed UTF-8.
    pub code_point: u32 = 0,
    /// Number of input bytes consumed (1..=4).
    pub bytes_consumed: usize = 0,
    /// True if the byte sequence was well-formed UTF-8.
    pub valid: bool = true,
}

/// Decodes one UTF-8 scalar value starting at `bytes[offset]`.
/// On invalid UTF-8 sequences, returns U+FFFD with `valid = false` and consumes 1 byte.
pub fn decodeUtf8Next(bytes: []const u8, offset: usize): Utf8DecodeStep {
    if (offset >= bytes.len) {
        return Utf8DecodeStep{
            code_point: 0,
            bytes_consumed: 0,
            valid: false,
        };
    }
    const b0 = bytes[offset];
    if (b0 < (0x80 as u8)) {
        return Utf8DecodeStep{
            code_point: b0 as u32,
            bytes_consumed: 1,
            valid: true,
        };
    }
    if ((b0 & (0xE0 as u8)) == (0xC0 as u8)) {
        if (offset + 1 >= bytes.len) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const b1 = bytes[offset + 1];
        if ((b1 & (0xC0 as u8)) != (0x80 as u8)) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const cp = (((b0 & (0x1F as u8)) as u32) << 6) | ((b1 & (0x3F as u8)) as u32);
        if (cp < 0x80) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        return Utf8DecodeStep{ code_point: cp, bytes_consumed: 2, valid: true };
    }
    if ((b0 & (0xF0 as u8)) == (0xE0 as u8)) {
        if (offset + 2 >= bytes.len) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const b1 = bytes[offset + 1];
        const b2 = bytes[offset + 2];
        if ((b1 & (0xC0 as u8)) != (0x80 as u8) || (b2 & (0xC0 as u8)) != (0x80 as u8)) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const cp = (((b0 & (0x0F as u8)) as u32) << 12)
            | (((b1 & (0x3F as u8)) as u32) << 6)
            | ((b2 & (0x3F as u8)) as u32);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        return Utf8DecodeStep{ code_point: cp, bytes_consumed: 3, valid: true };
    }
    if ((b0 & (0xF8 as u8)) == (0xF0 as u8)) {
        if (offset + 3 >= bytes.len) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const b1 = bytes[offset + 1];
        const b2 = bytes[offset + 2];
        const b3 = bytes[offset + 3];
        if ((b1 & (0xC0 as u8)) != (0x80 as u8)
            || (b2 & (0xC0 as u8)) != (0x80 as u8)
            || (b3 & (0xC0 as u8)) != (0x80 as u8))
        {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        const cp = (((b0 & (0x07 as u8)) as u32) << 18)
            | (((b1 & (0x3F as u8)) as u32) << 12)
            | (((b2 & (0x3F as u8)) as u32) << 6)
            | ((b3 & (0x3F as u8)) as u32);
        if (cp < 0x10000 || cp > MAX_CODE_POINT) {
            return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
        }
        return Utf8DecodeStep{ code_point: cp, bytes_consumed: 4, valid: true };
    }
    return Utf8DecodeStep{ code_point: 0xFFFD, bytes_consumed: 1, valid: false };
}

/// Marker trait for internal vs. external caller to retain old API behavior
/// while tweaking behavior for internal callers.
///
/// External callers need overflow checks when encoding and handle upper-case ASCII
/// when decoding, whereas internal callers pass lower-case length-limited inputs.
pub trait PunycodeCaller {
    /// Returns true if this caller is an external caller requiring full overflow checks.
    pub fn isExternalCaller(): bool;
}

/// Internal UTS #46 caller marker (length-limited, lower-case inputs).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct InternalCaller {
    _marker: u8 = 0,
}

impl PunycodeCaller for InternalCaller {
    pub fn isExternalCaller(): bool {
        return false;
    }
}

/// External API caller marker (full overflow checking and case-insensitive ASCII digits).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct ExternalCaller {
    _marker: u8 = 0,
}

impl PunycodeCaller for ExternalCaller {
    pub fn isExternalCaller(): bool {
        return true;
    }
}

/// Trait abstracting over code units (`u8` bytes or `u32` Unicode scalar values)
/// accepted by the Punycode decoder.
pub trait PunycodeCodeUnit {
    /// Returns true if this code unit is the Punycode delimiter `'-'`.
    pub fn isDelimiter(): bool;
    /// Returns true if this code unit is an ASCII character (`< 0x80`).
    pub fn isAsciiUnit(): bool;
    /// Decodes a Punycode base-36 digit (`a-z`, `A-Z`, `0-9`), or `null` if invalid.
    pub fn punycodeDigit(): u32?;
    /// Converts this code unit to a Unicode scalar value (`u32`).
    pub fn toCodePoint(): u32;
    /// Converts this code unit to an ASCII lower-cased Unicode scalar value (`u32`).
    pub fn toCodePointAsciiLower(): u32;
}

/// Wrapper around a byte (`u8`) implementing `PunycodeCodeUnit`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct ByteCodeUnit {
    pub value: u8 = 0,
}

impl PunycodeCodeUnit for ByteCodeUnit {
    pub fn isDelimiter(): bool {
        return _.value == ('-' as u8);
    }

    pub fn isAsciiUnit(): bool {
        return _.value < (0x80 as u8);
    }

    pub fn punycodeDigit(): u32? {
        const b = _.value;
        if (b >= ('0' as u8) && b <= ('9' as u8)) {
            return ((b - ('0' as u8)) as u32) + (26 as u32);
        }
        if (b >= ('A' as u8) && b <= ('Z' as u8)) {
            return (b - ('A' as u8)) as u32;
        }
        if (b >= ('a' as u8) && b <= ('z' as u8)) {
            return (b - ('a' as u8)) as u32;
        }
        return null;
    }

    pub fn toCodePoint(): u32 {
        return _.value as u32;
    }

    pub fn toCodePointAsciiLower(): u32 {
        return toLowerByte(_.value) as u32;
    }
}

/// Wrapper around a Unicode scalar value (`u32`) implementing `PunycodeCodeUnit`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct CharCodeUnit {
    pub value: u32 = 0,
}

impl PunycodeCodeUnit for CharCodeUnit {
    pub fn isDelimiter(): bool {
        return _.value == ('-' as u32);
    }

    pub fn isAsciiUnit(): bool {
        return _.value < 0x80;
    }

    pub fn punycodeDigit(): u32? {
        const cp = _.value;
        if (cp >= ('0' as u32) && cp <= ('9' as u32)) {
            return (cp - ('0' as u32)) + (26 as u32);
        }
        if (cp >= ('a' as u32) && cp <= ('z' as u32)) {
            return cp - ('a' as u32);
        }
        if (cp >= ('A' as u32) && cp <= ('Z' as u32)) {
            return cp - ('A' as u32);
        }
        return null;
    }

    pub fn toCodePoint(): u32 {
        return _.value;
    }

    pub fn toCodePointAsciiLower(): u32 {
        if (_.value >= ('A' as u32) && _.value <= ('Z' as u32)) {
            return _.value + 0x20;
        }
        return _.value;
    }
}

/// Error returned by Punycode encoding operations.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum PunycodeEncodeError {
    /// Arithmetic overflow or input exceeds RFC 3492 limits.
    Overflow,
    /// Destination sink buffer was too small or failed to write.
    Sink,
}

/// Error returned by Punycode decoding operations.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum PunycodeDecodeError {
    /// Input contains non-ASCII basic characters, invalid digits, or unexpected EOF.
    Malformed,
    /// Arithmetic overflow or invalid Unicode scalar value.
    Overflow,
    /// Internal insertion buffer or caller output buffer capacity exceeded.
    CapacityExceeded,
}

/// A scheduled insertion of a decoded non-ASCII code point at a target position.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct PunycodeInsertion {
    /// Target character index in the decoded output sequence.
    pub position: usize = 0,
    /// Decoded Unicode scalar value.
    pub code_point: u32 = 0,
}

/// Stateful RFC 3492 Punycode decoder storing decoded non-ASCII insertions inline.
/// Mirrors `idna::punycode::Decoder`.
@[Copy, Clone, Debug]
pub struct Decoder {
    /// Inline buffer of `(position, code_point)` insertions.
    pub insertions: [256]PunycodeInsertion = undefined,
    /// Active number of insertions currently stored.
    pub insertion_len: usize = 0,

    /// Creates a new empty `Decoder`.
    pub static fn init(): Decoder {
        return Decoder{
            insertions: undefined,
            insertion_len: 0,
        };
    }

    /// Clears stored insertions for reuse.
    pub fn clear(*_) {
        _.insertion_len = 0;
    }

    /// Sorts `_.insertions[0.._.insertion_len]` in ascending order of `position`
    /// using insertion sort (optimal for small DNS labels <= 63 chars).
    fn sortInsertions(*_) {
        let i: usize = 1;
        while (i < _.insertion_len) : (i += 1) {
            const key = _.insertions[i];
            let j: usize = i;
            while (j > 0 && _.insertions[j - 1].position > key.position) {
                _.insertions[j] = _.insertions[j - 1];
                j -= 1;
            }
            _.insertions[j] = key;
        }
    }

    /// Decodes a Punycode byte slice (`&[u8]`) into `out_chars`.
    /// When `external_caller` is true, validates that basic code points are ASCII
    /// and preserves their original case; when false, lower-cases ASCII basic code points.
    /// Returns the number of decoded `u32` code points written to `out_chars`, or `null` on error.
    pub fn decodeBytes(
        *_,
        input: []const u8,
        external_caller: bool,
        out_chars: []u32,
    ): usize? {
        _.clear();

        // Find last delimiter '-'
        let delim_opt: usize? = null;
        let scan: usize = input.len;
        while (scan > 0) {
            scan -= 1;
            if (input[scan] == ('-' as u8)) {
                delim_opt = scan;
                break;
            }
        }

        let base_end: usize = 0;
        let enc_start: usize = 0;
        if (delim_opt != null) {
            const pos = delim_opt.?;
            base_end = pos;
            if (pos > 0) {
                enc_start = pos + 1;
            } else {
                enc_start = 0;
            }
        }

        if (external_caller) {
            let bi: usize = 0;
            while (bi < base_end) : (bi += 1) {
                if (input[bi] >= (0x80 as u8)) {
                    return null;
                }
            }
        }

        const base_len: usize = base_end;
        let length: u32 = base_len as u32;
        let code_point: u32 = INITIAL_N;
        let bias: u32 = INITIAL_BIAS;
        let i_val: u32 = 0;
        let cursor: usize = enc_start;

        while (cursor < input.len) {
            const previous_i = i_val;
            let weight: u32 = 1;
            let k: u32 = BASE;
            let b = input[cursor];
            cursor += 1;

            while (true) {
                const unit = ByteCodeUnit{ value: b };
                const digit_opt = unit.punycodeDigit();
                if (digit_opt == null) {
                    return null;
                }
                const digit = digit_opt.?;
                const prod_opt = checkedMulU32(digit, weight);
                if (prod_opt == null) {
                    return null;
                }
                const add_opt = checkedAddU32(i_val, prod_opt.?);
                if (add_opt == null) {
                    return null;
                }
                i_val = add_opt.?;

                const t: u32 = if (k <= bias)
                    T_MIN
                else if (k >= bias + T_MAX)
                    T_MAX
                else
                    k - bias;

                if (digit < t) {
                    break;
                }

                const w_opt = checkedMulU32(weight, BASE - t);
                if (w_opt == null) {
                    return null;
                }
                weight = w_opt.?;
                k = k + BASE;
                if (cursor >= input.len) {
                    return null;
                }
                b = input[cursor];
                cursor += 1;
            }

            bias = adapt(i_val - previous_i, length + (1 as u32), previous_i == 0);
            const cp_add_opt = checkedAddU32(code_point, i_val / (length + (1 as u32)));
            if (cp_add_opt == null) {
                return null;
            }
            code_point = cp_add_opt.?;
            i_val = i_val % (length + (1 as u32));
            if (!isValidUnicodeScalar(code_point)) {
                return null;
            }

            if (_.insertion_len >= DECODER_MAX_INSERTIONS) {
                return null;
            }
            const target_pos = i_val as usize;
            let ins_i: usize = 0;
            while (ins_i < _.insertion_len) : (ins_i += 1) {
                if (_.insertions[ins_i].position >= target_pos) {
                    _.insertions[ins_i].position += 1;
                }
            }
            _.insertions[_.insertion_len] = PunycodeInsertion{
                position: target_pos,
                code_point: code_point,
            };
            _.insertion_len += 1;
            length = length + (1 as u32);
            i_val = i_val + (1 as u32);
        }

        _.sortInsertions();
        const total_len = base_len + _.insertion_len;
        if (total_len > out_chars.len) {
            return null;
        }

        let base_idx: usize = 0;
        let ins_idx: usize = 0;
        let out_pos: usize = 0;
        while (out_pos < total_len) {
            if (ins_idx < _.insertion_len && _.insertions[ins_idx].position == out_pos) {
                out_chars[out_pos] = _.insertions[ins_idx].code_point;
                ins_idx += 1;
                out_pos += 1;
                continue;
            }
            if (base_idx < base_len) {
                const unit = ByteCodeUnit{ value: input[base_idx] };
                out_chars[out_pos] = if (external_caller)
                    unit.toCodePoint()
                else
                    unit.toCodePointAsciiLower();
                base_idx += 1;
                out_pos += 1;
                continue;
            }
            break;
        }
        return out_pos;
    }

    /// Decodes a Punycode slice of `u32` Unicode scalar values into `out_chars`.
    /// Used by UTS #46 after mapping/normalization when a label begins with `"xn--"`.
    pub fn decodeChars(
        *_,
        input: []const u32,
        external_caller: bool,
        out_chars: []u32,
    ): usize? {
        _.clear();

        let delim_opt: usize? = null;
        let scan: usize = input.len;
        while (scan > 0) {
            scan -= 1;
            if (input[scan] == ('-' as u32)) {
                delim_opt = scan;
                break;
            }
        }

        let base_end: usize = 0;
        let enc_start: usize = 0;
        if (delim_opt != null) {
            const pos = delim_opt.?;
            base_end = pos;
            if (pos > 0) {
                enc_start = pos + 1;
            } else {
                enc_start = 0;
            }
        }

        if (external_caller) {
            let bi: usize = 0;
            while (bi < base_end) : (bi += 1) {
                if (input[bi] >= 0x80) {
                    return null;
                }
            }
        }

        const base_len: usize = base_end;
        let length: u32 = base_len as u32;
        let code_point: u32 = INITIAL_N;
        let bias: u32 = INITIAL_BIAS;
        let i_val: u32 = 0;
        let cursor: usize = enc_start;

        while (cursor < input.len) {
            const previous_i = i_val;
            let weight: u32 = 1;
            let k: u32 = BASE;
            let ch = input[cursor];
            cursor += 1;

            while (true) {
                const unit = CharCodeUnit{ value: ch };
                const digit_opt = unit.punycodeDigit();
                if (digit_opt == null) {
                    return null;
                }
                const digit = digit_opt.?;
                const prod_opt = checkedMulU32(digit, weight);
                if (prod_opt == null) {
                    return null;
                }
                const add_opt = checkedAddU32(i_val, prod_opt.?);
                if (add_opt == null) {
                    return null;
                }
                i_val = add_opt.?;

                const t: u32 = if (k <= bias)
                    T_MIN
                else if (k >= bias + T_MAX)
                    T_MAX
                else
                    k - bias;

                if (digit < t) {
                    break;
                }

                const w_opt = checkedMulU32(weight, BASE - t);
                if (w_opt == null) {
                    return null;
                }
                weight = w_opt.?;
                k = k + BASE;
                if (cursor >= input.len) {
                    return null;
                }
                ch = input[cursor];
                cursor += 1;
            }

            bias = adapt(i_val - previous_i, length + (1 as u32), previous_i == 0);
            const cp_add_opt = checkedAddU32(code_point, i_val / (length + (1 as u32)));
            if (cp_add_opt == null) {
                return null;
            }
            code_point = cp_add_opt.?;
            i_val = i_val % (length + (1 as u32));
            if (!isValidUnicodeScalar(code_point)) {
                return null;
            }

            if (_.insertion_len >= DECODER_MAX_INSERTIONS) {
                return null;
            }
            const target_pos = i_val as usize;
            let ins_i: usize = 0;
            while (ins_i < _.insertion_len) : (ins_i += 1) {
                if (_.insertions[ins_i].position >= target_pos) {
                    _.insertions[ins_i].position += 1;
                }
            }
            _.insertions[_.insertion_len] = PunycodeInsertion{
                position: target_pos,
                code_point: code_point,
            };
            _.insertion_len += 1;
            length = length + (1 as u32);
            i_val = i_val + (1 as u32);
        }

        _.sortInsertions();
        const total_len = base_len + _.insertion_len;
        if (total_len > out_chars.len) {
            return null;
        }

        let base_idx: usize = 0;
        let ins_idx: usize = 0;
        let out_pos: usize = 0;
        while (out_pos < total_len) {
            if (ins_idx < _.insertion_len && _.insertions[ins_idx].position == out_pos) {
                out_chars[out_pos] = _.insertions[ins_idx].code_point;
                ins_idx += 1;
                out_pos += 1;
                continue;
            }
            if (base_idx < base_len) {
                const unit = CharCodeUnit{ value: input[base_idx] };
                out_chars[out_pos] = if (external_caller)
                    unit.toCodePoint()
                else
                    unit.toCodePointAsciiLower();
                base_idx += 1;
                out_pos += 1;
                continue;
            }
            break;
        }
        return out_pos;
    }
}

/// Converts a Punycode digit value `0..=35` into its ASCII byte (`'a'..'z'`, `'0'..'9'`).
pub fn value_to_digit(value: u32): u8 {
    if (value <= 25) {
        return (value as u8) + ('a' as u8);
    }
    return ((value - 26) as u8) + ('0' as u8);
}

/// Encodes a slice of Unicode scalar values (`input`) into Punycode ASCII bytes in `out`.
/// Returns the number of bytes written on success, or a `PunycodeEncodeError`.
pub fn encode_into_slice(
    input: []const u32,
    out: []u8,
    external_caller: bool,
): usize? {
    let out_pos: usize = 0;
    let input_length: u32 = 0;
    let basic_length: u32 = 0;

    let idx: usize = 0;
    while (idx < input.len) : (idx += 1) {
        const next_len = checkedAddU32(input_length, 1);
        if (next_len == null) {
            return null;
        }
        input_length = next_len.?;
        const c = input[idx];
        if (c < 0x80) {
            if (out_pos >= out.len) {
                return null;
            }
            out[out_pos] = c as u8;
            out_pos += 1;
            basic_length = basic_length + (1 as u32);
        }
    }

    if (!external_caller) {
        const len_plus_one = checkedAddU32(input_length, 1);
        if (len_plus_one == null) {
            return null;
        }
        const bound = checkedMulU32(len_plus_one.?, MAX_CODE_POINT - INITIAL_N);
        if (bound == null) {
            return null;
        }
    }

    if (basic_length > 0) {
        if (out_pos >= out.len) {
            return null;
        }
        out[out_pos] = '-' as u8;
        out_pos += 1;
    }

    let code_point: u32 = INITIAL_N;
    let delta: u32 = 0;
    let bias: u32 = INITIAL_BIAS;
    let processed: u32 = basic_length;

    while (processed < input_length) {
        let min_cp: u32 = MAX_CODE_POINT + (1 as u32);
        let j: usize = 0;
        while (j < input.len) : (j += 1) {
            const c = input[j];
            if (c >= code_point && c < min_cp) {
                min_cp = c;
            }
        }
        if (min_cp > MAX_CODE_POINT) {
            return null;
        }

        if (external_caller) {
            const prod = checkedMulU32(min_cp - code_point, processed + (1 as u32));
            if (prod == null) {
                return null;
            }
            const next_delta = checkedAddU32(delta, prod.?);
            if (next_delta == null) {
                return null;
            }
            delta = next_delta.?;
        } else {
            delta = delta + ((min_cp - code_point) * (processed + (1 as u32)));
        }
        code_point = min_cp;

        let k_idx: usize = 0;
        while (k_idx < input.len) : (k_idx += 1) {
            const c = input[k_idx];
            if (c < code_point) {
                if (external_caller) {
                    const next_d = checkedAddU32(delta, 1);
                    if (next_d == null) {
                        return null;
                    }
                    delta = next_d.?;
                } else {
                    delta = delta + (1 as u32);
                }
            }
            if (c == code_point) {
                let q: u32 = delta;
                let k: u32 = BASE;
                while (true) {
                    const t: u32 = if (k <= bias)
                        T_MIN
                    else if (k >= bias + T_MAX)
                        T_MAX
                    else
                        k - bias;
                    if (q < t) {
                        break;
                    }
                    const value = t + ((q - t) % (BASE - t));
                    if (out_pos >= out.len) {
                        return null;
                    }
                    out[out_pos] = value_to_digit(value);
                    out_pos += 1;
                    q = (q - t) / (BASE - t);
                    k = k + BASE;
                }
                if (out_pos >= out.len) {
                    return null;
                }
                out[out_pos] = value_to_digit(q);
                out_pos += 1;
                bias = adapt(delta, processed + (1 as u32), processed == basic_length);
                delta = 0;
                processed = processed + (1 as u32);
            }
        }
        delta = delta + (1 as u32);
        code_point = code_point + (1 as u32);
    }

    return out_pos;
}

/// Convert Punycode ASCII string `input` to a UTF-8 byte slice in `out`.
/// Returns the written UTF-8 byte count, or `null` on malformed input or overflow.
pub fn decode_to_string(input: []const u8, out: []u8): usize? {
    let decoder = Decoder.init();
    let chars_buf: [256]u32 = undefined;
    const count_opt = decoder.decodeBytes(input, true, chars_buf[0..256]);
    if (count_opt == null) {
        return null;
    }
    const count = count_opt.?;
    let out_pos: usize = 0;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const written = encodeUtf8Char(chars_buf[i], out, out_pos);
        if (written == 0) {
            return null;
        }
        out_pos += written;
    }
    return out_pos;
}

/// Convert Punycode ASCII string `input` to Unicode scalar values in `out`.
/// Returns the number of decoded `u32` code points, or `null` on malformed input or overflow.
pub fn decode(input: []const u8, out: []u32): usize? {
    let decoder = Decoder.init();
    return decoder.decodeBytes(input, true, out);
}

/// Convert a UTF-8 string `input` to Punycode ASCII bytes in `out`.
/// Returns the number of encoded bytes written, or `null` on overflow or malformed UTF-8.
pub fn encode_str(input: []const u8, out: []u8): usize? {
    let chars_buf: [256]u32 = undefined;
    let char_count: usize = 0;
    let offset: usize = 0;
    while (offset < input.len) {
        if (char_count >= 256) {
            return null;
        }
        const step = decodeUtf8Next(input, offset);
        if (!step.valid || step.bytes_consumed == 0) {
            return null;
        }
        chars_buf[char_count] = step.code_point;
        char_count += 1;
        offset += step.bytes_consumed;
    }
    return encode_into_slice(chars_buf[0..char_count], out, true);
}

/// Convert a slice of Unicode scalar values `input` to Punycode ASCII bytes in `out`.
/// Returns the number of encoded bytes written, or `null` on overflow.
pub fn encode(input: []const u32, out: []u8): usize? {
    return encode_into_slice(input, out, true);
}
