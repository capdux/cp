// @cap/lexical-write-float — Zero-allocation pure CP integer & floating-point formatter
/// Zero-allocation pure CP integer, fixed-point, scientific, and shortest-precision
/// floating-point formatter.
///
/// Parity with Alexhuszagh/rust-lexical (`lexical-write-float` / `lexical-write-integer`, MIT)
/// and Mozilla `dtoa-short` v0.3.5 (MPL-2.0) for precision-restricted shortest float notation.

// ============================================================================
// Compile-Time Feature Gates (Mirrors #![no_std] & cfg!(debug_assertions))
// ============================================================================

/// Compile-time feature flag mirroring Rust `cfg!(debug_assertions)` in `dtoa-short`.
pub const FEATURE_DEBUG_ASSERTIONS: bool = false;

/// Compile-time feature flag mirroring `#![no_std]` in `dtoa-short`.
pub const FEATURE_NO_STD: bool = true;

/// Verifies that formatted float output is strictly 7-bit ASCII when debug assertions are enabled.
@cfg(FEATURE_DEBUG_ASSERTIONS)
pub fn validateAsciiOutput(data: []const u8): bool {
    let i: usize = 0;
    while (i < data.len) {
        if (data[i] >= 0x80) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Fast-path no-op ASCII check when debug assertions are disabled (mirrors `else { from_utf8_unchecked }`).
@cfg(not(FEATURE_DEBUG_ASSERTIONS))
pub fn validateAsciiOutput(data: []const u8): bool {
    * = data;
    return true;
}

// ============================================================================
// Internal Power-of-10 Lookup Tables & Helpers
// ============================================================================

/// Precomputed powers of 10 in `f64` (`10^0` .. `10^18`).
const LEXW_POW10_F64: [19]f64 = @as([19]f64, [
    1.0, 1.0e1, 1.0e2, 1.0e3, 1.0e4, 1.0e5, 1.0e6, 1.0e7, 1.0e8, 1.0e9,
    1.0e10, 1.0e11, 1.0e12, 1.0e13, 1.0e14, 1.0e15, 1.0e16, 1.0e17, 1.0e18,
]);

/// Precomputed powers of 10 in `u64` (`10^0` .. `10^18`).
const LEXW_POW10_U64: [19]u64 = @as([19]u64, [
    1,
    10,
    100,
    1000,
    10000,
    100000,
    1000000,
    10000000,
    100000000,
    1000000000,
    10000000000,
    100000000000,
    1000000000000,
    10000000000000,
    100000000000000,
    1000000000000000,
    10000000000000000,
    100000000000000000,
    1000000000000000000,
]);

fn lexwCopyStr(out: []u8, pos: usize, src: string): usize {
    if (pos + src.len > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[pos + i] = src[i];
        i += 1;
    }
    return pos + src.len;
}

fn lexwWritePaddedU64(out: []u8, pos: usize, val: u64, width: usize): usize {
    if (pos + width > out.len) {
        return 0;
    }
    let v: u64 = val;
    let i: usize = width;
    while (i > 0) {
        i -= 1;
        const d: u8 = (v % 10) as u8;
        out[pos + i] = ('0' as u8) + d;
        v = v / 10;
    }
    return pos + width;
}

fn lexwWriteSpecialFloat(val: f64, out: []u8): usize {
    if (std.math.isNan(val)) {
        return lexwCopyStr(out, 0, "NaN");
    }
    if (std.math.isPositiveInf(val)) {
        return lexwCopyStr(out, 0, "inf");
    }
    if (std.math.isNegativeInf(val)) {
        return lexwCopyStr(out, 0, "-inf");
    }
    return 0;
}

// ============================================================================
// Integer & Fixed/Scientific Float Formatting API (Preserved Legacy Exports)
// ============================================================================

/// Format an unsigned 64-bit integer in base `radix` (`2..=36`).
///
/// Returns bytes written, or `0` on invalid radix or insufficient buffer.
pub fn writeUintRadix(val: u64, radix: u32, uppercase: bool, out: []u8): usize {
    if (radix < 2 || radix > 36) {
        return 0;
    }
    let tmp: [64]u8 = undefined;
    let count: usize = 0;
    const r64: u64 = radix as u64;
    const alphaBase: u8 = if (uppercase) ('A' as u8) else ('a' as u8);
    if (val == 0) {
        tmp[0] = '0' as u8;
        count = 1;
    } else {
        let v: u64 = val;
        while (v > 0) {
            const rem: u8 = (v % r64) as u8;
            if (rem < (10 as u8)) {
                tmp[count] = ('0' as u8) + rem;
            } else {
                tmp[count] = alphaBase + (rem - (10 as u8));
            }
            count += 1;
            v = v / r64;
        }
    }
    if (out.len < count) {
        return 0;
    }
    let i: usize = 0;
    while (i < count) {
        out[i] = tmp[count - 1 - i];
        i += 1;
    }
    return count;
}

/// Format a signed 64-bit integer in base `radix` (`2..=36`), safely handling `i64::MIN`.
///
/// Returns bytes written, or `0` on invalid radix or insufficient buffer.
pub fn writeIntRadix(val: i64, radix: u32, uppercase: bool, out: []u8): usize {
    if (radix < 2 || radix > 36) {
        return 0;
    }
    if (val < 0) {
        if (out.len < 2) {
            return 0;
        }
        const minI64: i64 = (-9223372036854775807 as i64) - (1 as i64);
        let mag: u64 = 0;
        if (val == minI64) {
            mag = ((0x80000000 as u64) << 32);
        } else {
            const posVal: i64 = -val;
            mag = posVal as u64;
        }
        const n = writeUintRadix(mag, radix, uppercase, out[1..out.len]);
        if (n == 0) {
            return 0;
        }
        out[0] = '-' as u8;
        return n + 1;
    }
    return writeUintRadix(val as u64, radix, uppercase, out);
}

/// Format an IEEE-754 `f64` in fixed-point notation with `decimals` fractional digits.
///
/// Supports `NaN`, `inf`, `-inf`, negative zero (`-0.0`), and half-up rounding.
pub fn writeFloatFixed(val: f64, decimals: u8, out: []u8): usize {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        return lexwWriteSpecialFloat(val, out);
    }

    const isNeg: bool = std.math.signbit(val);
    const absVal: f64 = if (isNeg) -val else val;
    const decCount: usize = if ((decimals as usize) > 18) 18 else (decimals as usize);

    let pos: usize = 0;
    if (isNeg) {
        if (out.len < 1) {
            return 0;
        }
        out[0] = '-' as u8;
        pos = 1;
    }

    const intFloorF: f64 = @floor(absVal);
    const fracPart: f64 = absVal - intFloorF;
    const scaleF: f64 = LEXW_POW10_F64[decCount];

    let intPart: u64 = @as(u64, @intFromFloat(intFloorF));
    let fracRoundedF: f64 = @floor(fracPart * scaleF + 0.5);
    let fracInt: u64 = 0;
    if (fracRoundedF >= scaleF) {
        intPart += 1;
        fracInt = 0;
    } else {
        fracInt = @as(u64, @intFromFloat(fracRoundedF));
    }

    const intWritten = writeUintRadix(intPart, 10, false, out[pos..out.len]);
    if (intWritten == 0) {
        return 0;
    }
    pos += intWritten;

    if (decCount > 0) {
        if (pos >= out.len) {
            return 0;
        }
        out[pos] = '.' as u8;
        pos += 1;
        pos = lexwWritePaddedU64(out, pos, fracInt, decCount);
        if (pos == 0) {
            return 0;
        }
    }

    return pos;
}

/// Format an IEEE-754 `f64` in scientific notation with `precision` fractional digits
/// (e.g. `1.23e+4`, `-5.00e-3`).
///
/// Supports `NaN`, `inf`, `-inf`, and negative zero.
pub fn writeFloatSci(val: f64, precision: u8, out: []u8): usize {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        return lexwWriteSpecialFloat(val, out);
    }

    const isNeg: bool = std.math.signbit(val);
    let absVal: f64 = if (isNeg) -val else val;
    const prec: usize = if ((precision as usize) > 17) 17 else (precision as usize);

    let pos: usize = 0;
    if (isNeg) {
        if (out.len < 1) {
            return 0;
        }
        out[0] = '-' as u8;
        pos = 1;
    }

    let exp10: i32 = 0;
    let leadDigit: u64 = 0;
    let fracDigits: u64 = 0;

    if (absVal > 0.0) {
        while (absVal >= 1.0e16) {
            absVal = absVal / 1.0e16;
            exp10 += 16;
        }
        while (absVal >= 10.0) {
            absVal = absVal / 10.0;
            exp10 += 1;
        }
        while (absVal < 1.0e-15) {
            absVal = absVal * 1.0e16;
            exp10 -= 16;
        }
        while (absVal < 1.0) {
            absVal = absVal * 10.0;
            exp10 -= 1;
        }

        const scaleF: f64 = LEXW_POW10_F64[prec];
        let scaledF: f64 = @floor(absVal * scaleF + 0.5);
        if (scaledF >= scaleF * 10.0) {
            scaledF = @floor(scaledF / 10.0 + 0.5);
            exp10 += 1;
        }
        const scaledInt: u64 = @as(u64, @intFromFloat(scaledF));
        const scaleU64: u64 = LEXW_POW10_U64[prec];
        leadDigit = scaledInt / scaleU64;
        fracDigits = scaledInt % scaleU64;
    }

    if (pos >= out.len) {
        return 0;
    }
    out[pos] = ('0' as u8) + (leadDigit as u8);
    pos += 1;

    if (prec > 0) {
        if (pos >= out.len) {
            return 0;
        }
        out[pos] = '.' as u8;
        pos += 1;
        pos = lexwWritePaddedU64(out, pos, fracDigits, prec);
        if (pos == 0) {
            return 0;
        }
    }

    if (pos + 2 > out.len) {
        return 0;
    }
    out[pos] = 'e' as u8;
    pos += 1;
    if (exp10 < 0) {
        out[pos] = '-' as u8;
        exp10 = -exp10;
    } else {
        out[pos] = '+' as u8;
    }
    pos += 1;

    const expWritten = writeUintRadix(exp10 as u64, 10, false, out[pos..out.len]);
    if (expWritten == 0) {
        return 0;
    }
    return pos + expWritten;
}

// ============================================================================
// Precision-Restricted Shortest Float Notation (1:1 Port of `dtoa-short` v0.3.5)
// ============================================================================

/// Form of the formatted floating-point number (mirrors `dtoa_short::Notation`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Notation {
    /// Whether it contains a decimal point.
    pub decimal_point: bool,
    /// Whether it uses E-notation.
    pub scientific: bool,

    /// Construct an integer `Notation` (`decimal_point: false, scientific: false`).
    pub static fn integer(): Notation {
        return Notation {
            decimal_point: false,
            scientific: false,
        };
    }
}

/// Formatting error returned when the destination writer runs out of capacity
/// (mirrors `core::fmt::Error`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum FmtError {
    /// Destination buffer did not have enough remaining bytes.
    BufferTooSmall,
}

/// Result of formatting the number (mirrors `dtoa_short::DtoaResult = Result<Notation, fmt::Error>`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DtoaResult {
    /// `true` if formatting succeeded; `false` on `FmtError.BufferTooSmall`.
    pub ok: bool,
    /// Notation flags describing whether a decimal point or E-notation was emitted.
    pub notation: Notation,
    /// Number of bytes written to the destination writer.
    pub written: usize,
}

/// Span and `Notation` returned by `restrictPrec`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct RestrictPrecResult {
    /// Start index within the scratch buffer.
    pub start: usize,
    /// Exclusive end index within the scratch buffer.
    pub end: usize,
    /// Resulting `Notation` metadata.
    pub notation: Notation,
}

/// Destination sink for formatted float strings (mirrors `core::fmt::Write`).
pub trait FloatWriter {
    /// Append `s` to the writer, returning `true` on success or `false` if out of space.
    fn writeStr(*_, s: string): bool;
}

/// Zero-allocation `FloatWriter` backed by a caller-provided mutable byte slice.
@[Copy, Clone, Debug]
pub struct SliceWriter {
    /// Destination byte slice.
    pub buf: []u8,
    /// Number of bytes written so far.
    pub pos: usize,

    /// Create a new `SliceWriter` wrapping `buf`.
    pub static fn init(buf: []u8): SliceWriter {
        return SliceWriter { buf: buf, pos: 0 };
    }

    /// Return the slice of bytes written so far.
    pub fn asSlice(): string {
        return _.buf[0 .. _.pos];
    }
}

impl FloatWriter for SliceWriter {
    /// Append `s` into `_.buf`, returning `false` if remaining capacity is insufficient.
    pub fn writeStr(*_, s: string): bool {
        if (_.pos + s.len > _.buf.len) {
            return false;
        }
        let i: usize = 0;
        while (i < s.len) {
            _.buf[_.pos + i] = s[i];
            i += 1;
        }
        _.pos += s.len;
        return true;
    }
}

/// Trait implemented by floating-point types formatted by `dtoa-short`
/// (mirrors `pub trait Floating : dtoa::Float`).
pub trait Floating {
    /// Format this floating-point value into `dest` and return its `DtoaResult`.
    fn writeFloat<W: FloatWriter>(dest: *W): DtoaResult;
}

/// Wrapper for `f32` implementing `Floating` with 6 significant digits of precision
/// (mirrors `impl Floating for f32` in `dtoa-short`).
@[Copy, Clone, PartialEq, Debug]
pub struct Float32 {
    /// Underlying IEEE-754 single-precision float.
    pub value: f32,
}

/// Wrapper for `f64` implementing `Floating` with 15 significant digits of precision
/// (mirrors `impl Floating for f64` in `dtoa-short`).
@[Copy, Clone, PartialEq, Debug]
pub struct Float64 {
    /// Underlying IEEE-754 double-precision float.
    pub value: f64,
}

/// Restricts the significant-digit precision of a formatted float in `buf` in place
/// (1:1 port of `dtoa_short::restrict_prec`).
///
/// Caller must reserve `buf[0] == 0` as a leading scratch byte to capture carry propagation.
pub fn restrictPrec(buf: []u8, prec: usize): RestrictPrecResult {
    const len: usize = buf.len;
    if (len < 2) {
        return RestrictPrecResult {
            start: 0,
            end: len,
            notation: Notation.integer(),
        };
    }

    // Put a leading zero to capture any carry.
    buf[0] = '0' as u8;

    // Remove the sign for now. We will put it back at the end.
    let sign: u8? = null;
    if (buf[1] == ('+' as u8) || buf[1] == ('-' as u8)) {
        sign = buf[1];
        buf[1] = '0' as u8;
    }

    // Locate dot, exponent, and the first significant digit.
    let pos_dot: usize? = null;
    let pos_exp: usize? = null;
    let prec_start: usize? = null;
    let i: usize = 1;
    while (i < len) {
        if (buf[i] == ('.' as u8)) {
            pos_dot = i;
        } else if (buf[i] == ('e' as u8) || buf[i] == ('E' as u8)) {
            pos_exp = i;
            break;
        } else if (prec_start == null && buf[i] != ('0' as u8)) {
            prec_start = i;
        }
        i += 1;
    }

    let p_start: usize = 0;
    if (ps := prec_start) {
        p_start = ps;
    } else {
        // If there is no non-zero digit at all, it is just zero.
        return RestrictPrecResult {
            start: 0,
            end: 1,
            notation: Notation.integer(),
        };
    }

    // Coefficient part ends at 'e' or the length.
    let coeff_end: usize = len;
    if (pe := pos_exp) {
        coeff_end = pe;
    }
    // Decimal dot is effectively at the end of coefficient part if no dot presents before that.
    let dot_pos: usize = coeff_end;
    if (pd := pos_dot) {
        dot_pos = pd;
    }

    // Find the end position of the number within the given precision.
    const raw_end: usize = p_start + prec;
    const prec_end: usize = if (dot_pos > p_start && dot_pos <= raw_end) raw_end + 1 else raw_end;

    let new_coeff_end: usize = coeff_end;
    if (prec_end < coeff_end) {
        // Round to the given precision.
        const next_char: u8 = buf[prec_end];
        new_coeff_end = prec_end;
        if (next_char >= ('5' as u8)) {
            let r: usize = prec_end;
            while (r > 0) {
                r -= 1;
                if (buf[r] == ('.' as u8)) {
                    continue;
                }
                if (buf[r] != ('9' as u8)) {
                    buf[r] += 1;
                    new_coeff_end = r + 1;
                    break;
                }
                buf[r] = '0' as u8;
            }
        }
    }

    if (new_coeff_end < dot_pos) {
        // If the precision isn't enough to reach the dot, set all digits
        // in-between to zero and keep the number until the dot.
        let z: usize = new_coeff_end;
        while (z < dot_pos) {
            buf[z] = '0' as u8;
            z += 1;
        }
        new_coeff_end = dot_pos;
    } else {
        // Strip any trailing zeros.
        let r: usize = new_coeff_end;
        while (r > 0) {
            r -= 1;
            if (buf[r] != ('0' as u8)) {
                if (buf[r] == ('.' as u8)) {
                    new_coeff_end = r;
                }
                break;
            }
            new_coeff_end = r;
        }
    }

    // Move exponent part if necessary.
    let real_end: usize = new_coeff_end;
    if (pe := pos_exp) {
        const exp_len: usize = len - pe;
        if (new_coeff_end != pe) {
            let k: usize = 0;
            while (k < exp_len) {
                buf[new_coeff_end + k] = buf[pe + k];
                k += 1;
            }
        }
        real_end = new_coeff_end + exp_len;
    }

    // Add back the sign and strip the leading zero.
    let start_idx: usize = 0;
    if (s := sign) {
        if (buf[1] == ('0' as u8) && (2 >= len || buf[2] != ('.' as u8))) {
            buf[1] = s;
            start_idx = 1;
        } else {
            buf[0] = s;
            start_idx = 0;
        }
    } else {
        if (buf[0] == ('0' as u8) && (1 >= len || buf[1] != ('.' as u8))) {
            start_idx = 1;
        } else {
            start_idx = 0;
        }
    }

    // Generate the notation info.
    const notation = Notation {
        decimal_point: dot_pos < new_coeff_end,
        scientific: pos_exp != null,
    };
    return RestrictPrecResult {
        start: start_idx,
        end: real_end,
        notation: notation,
    };
}

/// Internal helper formatting `value` with `prec` significant digits into `dest`
/// (mirrors `dtoa_short::write_with_prec`).
fn writeWithPrec<W: FloatWriter>(dest: *W, value: f64, prec: usize): DtoaResult {
    let scratch: [64]u8 = [0; 64];
    const absVal: f64 = if (value < 0.0) -value else value;

    let raw_len: usize = 0;
    if (std.math.isNan(value) || std.math.isInf(value)) {
        raw_len = lexwWriteSpecialFloat(value, scratch[0..64]);
        if (raw_len == 0 || !dest.writeStr(scratch[0..raw_len])) {
            return DtoaResult { ok: false, notation: Notation.integer(), written: 0 };
        }
        return DtoaResult { ok: true, notation: Notation.integer(), written: raw_len };
    }

    if (absVal != 0.0 && (absVal >= 1.0e15 || absVal < 1.0e-4)) {
        const sci_prec: u8 = if (prec > 1) ((prec - 1) as u8) else 0;
        raw_len = writeFloatSci(value, sci_prec, scratch[1..64]);
    } else {
        const dec_digits: u8 = if (prec > 15) 15 else (prec as u8);
        raw_len = writeFloatFixed(value, dec_digits, scratch[1..64]);
    }

    if (raw_len == 0) {
        return DtoaResult { ok: false, notation: Notation.integer(), written: 0 };
    }

    const restricted = restrictPrec(scratch[0 .. raw_len + 1], prec);
    const out_slice: string = scratch[restricted.start .. restricted.end];
    if (!validateAsciiOutput(out_slice)) {
        return DtoaResult { ok: false, notation: Notation.integer(), written: 0 };
    }
    if (!dest.writeStr(out_slice)) {
        return DtoaResult { ok: false, notation: Notation.integer(), written: 0 };
    }
    return DtoaResult {
        ok: true,
        notation: restricted.notation,
        written: out_slice.len,
    };
}

impl Floating for Float32 {
    /// Format an `f32` value with 6 significant digits of precision.
    pub fn writeFloat<W: FloatWriter>(dest: *W): DtoaResult {
        return writeWithPrec(dest, _.value as f64, 6);
    }
}

impl Floating for Float64 {
    /// Format an `f64` value with 15 significant digits of precision.
    pub fn writeFloat<W: FloatWriter>(dest: *W): DtoaResult {
        return writeWithPrec(dest, _.value, 15);
    }
}

/// Format the given `value` into `dest` and return the `Notation` it uses
/// (mirrors `dtoa_short::write<W: Write, V: Floating>`).
pub fn write<W: FloatWriter, V: Floating>(dest: *W, value: V): DtoaResult {
    return value.writeFloat(dest);
}

/// Convenience helper formatting a raw `f32` into `dest` using `dtoa-short` precision (6 digits).
pub fn writeShortF32<W: FloatWriter>(dest: *W, value: f32): DtoaResult {
    return writeWithPrec(dest, value as f64, 6);
}

/// Convenience helper formatting a raw `f64` into `dest` using `dtoa-short` precision (15 digits).
pub fn writeShortF64<W: FloatWriter>(dest: *W, value: f64): DtoaResult {
    return writeWithPrec(dest, value, 15);
}
