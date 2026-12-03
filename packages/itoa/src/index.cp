// Source: crates.io/itoa (https://github.com/dtolnay/itoa) v1.0.18
// @cap/itoa — Fast zero-heap two-digits-per-step and four-digits-per-step integer-to-ASCII formatter
// Clean-room MIT CP 1:1 parity port of crates.io `itoa` (lib.rs + u128_ext.rs)

/// Lookup table of all two-digit decimal pairs `"00"`..`"99"` (200 bytes).
/// Corresponds to `DECIMAL_PAIRS` in `itoa::lib`.
pub const DEC_DIGITS_LUT: string = "00010203040506070809101112131415161718192021222324252627282930313233343536373839404142434445464748495051525354555657585960616263646566676869707172737475767778798081828384858687888990919293949596979899";

const IT_DEC_DIGITS_LUT: string = DEC_DIGITS_LUT;
const IT_HEX_LOWER: string = "0123456789abcdef";
const IT_HEX_UPPER: string = "0123456789ABCDEF";
const IT_RADIX_DIGITS: string = "0123456789abcdefghijklmnopqrstuvwxyz";

/// Maximum decimal ASCII length for `u8` (`"255"`).
pub const U8_MAX_STR_LEN: usize = 3;
/// Maximum decimal ASCII length for `i8` (`"-128"`).
pub const I8_MAX_STR_LEN: usize = 4;
/// Maximum decimal ASCII length for `u16` (`"65535"`).
pub const U16_MAX_STR_LEN: usize = 5;
/// Maximum decimal ASCII length for `i16` (`"-32768"`).
pub const I16_MAX_STR_LEN: usize = 6;
/// Maximum decimal ASCII length for `u32` (`"4294967295"`).
pub const U32_MAX_STR_LEN: usize = 10;
/// Maximum decimal ASCII length for `i32` (`"-2147483648"`).
pub const I32_MAX_STR_LEN: usize = 11;
/// Maximum decimal ASCII length for `u64` (`"18446744073709551615"`).
pub const U64_MAX_STR_LEN: usize = 20;
/// Maximum decimal ASCII length for `i64` (`"-9223372036854775808"`).
pub const I64_MAX_STR_LEN: usize = 20;
/// Maximum decimal ASCII length for `u128` (`"340282366920938463463374607431768211455"`).
pub const U128_MAX_STR_LEN: usize = 39;
/// Maximum decimal ASCII length for `i128` (`"-170141183460469231731687303715884105728"`).
pub const I128_MAX_STR_LEN: usize = 40;
/// Maximum decimal ASCII length for `usize` on 64-bit targets.
pub const USIZE_MAX_STR_LEN: usize = 20;
/// Maximum decimal ASCII length for `isize` on 64-bit targets.
pub const ISIZE_MAX_STR_LEN: usize = 20;

/// Legacy alias for `U64_MAX_STR_LEN`.
pub const ITOA_MAX_U64_LEN: usize = 20;
/// Legacy alias for `I64_MAX_STR_LEN`.
pub const ITOA_MAX_I64_LEN: usize = 20;
/// Alias for `U128_MAX_STR_LEN`.
pub const ITOA_MAX_U128_LEN: usize = 39;
/// Alias for `I128_MAX_STR_LEN`.
pub const ITOA_MAX_I128_LEN: usize = 40;

/// Granlund & Montgomery constant `10^16` used for fast 128-bit decimal splitting.
const DIV_1E16_D: u128 = 10000000000000000;
/// Granlund & Montgomery magic multiplier `M_HIGH` for `N=128, prec=128, d=1E16`.
/// Equals `76624777043294442917917351357515459181` = `(0x39a5652fb1137856 << 64) | 0xd30baf9a1e626a6d`.
const DIV_1E16_M_HIGH: u128 = ((0x39a5652fb1137856 as u128) << 64) | (0xd30baf9a1e626a6d as u128);
/// Granlund & Montgomery post-shift for `d=1E16`.
const DIV_1E16_SH_POST: u7 = 51;

/// Result of fast 4-digit invariant division by 100 (`value / 100` and `value % 100`).
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct DivMod100 {
    pub div: u32,
    pub rem: u32,
}

/// Result of Euclidean division and remainder of a `u128` by `10^16`.
@[Copy, Clone, PartialEq, Eq, Debug, Default]
pub struct DivRem1e16 {
    pub quot: u128,
    pub rem: u64,
}

/// Aligned 200-byte container for two-digit decimal lookup pairs (`DECIMAL_PAIRS`).
@[Copy, Clone, Debug]
pub struct DecimalPairs {
    pub data: [200]u8,

    /// Initializes the 200-byte lookup table from `DEC_DIGITS_LUT`.
    pub static fn init(): DecimalPairs {
        let arr: [200]u8 = undefined;
        let i: usize = 0;
        while (i < 200) {
            arr[i] = DEC_DIGITS_LUT[i];
            i = i + 1;
        }
        return DecimalPairs { data: arr };
    }

    /// Reads the tens digit byte for `pair` in `0..100`.
    pub fn tens(pair: usize): u8 {
        return _.data[pair * 2];
    }

    /// Reads the ones digit byte for `pair` in `0..100`.
    pub fn ones(pair: usize): u8 {
        return _.data[pair * 2 + 1];
    }
}

/// Returns `{ value / 100, value % 100 }` correct for values of up to 4 digits (`value < 10_000`).
/// Uses shift-and-multiply by invariant constant (`EXP = 19`, `SIG = (1 << 19) / 100 + 1`).
pub fn divmod100(value: u32): DivMod100 {
    const EXP: u5 = 19;
    const SIG: u32 = ((1 as u32) << 19) / 100 + 1;
    let div: u32 = (value * SIG) >> EXP;
    return DivMod100 {
        div: div,
        rem: value - div * 100,
    };
}

/// Multiplies two unsigned 128-bit integers and returns the upper 128 bits of the 256-bit product.
/// Direct 1:1 port of `itoa::u128_ext::mulhi`.
pub fn mulhiU128(x: u128, y: u128): u128 {
    let x_lo: u64 = x as u64;
    let x_hi: u64 = (x >> 64) as u64;
    let y_lo: u64 = y as u64;
    let y_hi: u64 = (y >> 64) as u64;

    // Handle possibility of overflow in the 64x64->128 partial products.
    let carry: u128 = ((x_lo as u128) * (y_lo as u128)) >> 64;
    let m: u128 = (x_lo as u128) * (y_hi as u128) + carry;
    let high1: u128 = m >> 64;

    let m_lo: u64 = m as u64;
    let high2: u128 = ((x_hi as u128) * (y_lo as u128) + (m_lo as u128)) >> 64;

    return (x_hi as u128) * (y_hi as u128) + high1 + high2;
}

/// Euclidean division plus remainder with constant `1E16`, consuming 16 decimal digits from `n`.
///
/// Based on T. Granlund and P. Montgomery, "Division by Invariant Integers Using Multiplication",
/// Proc. SIGPLAN '94 PLDI, pp. 61-72.
pub fn divRem1e16(n: u128): DivRem1e16 {
    if (n < DIV_1E16_D) {
        return DivRem1e16 { quot: 0, rem: n as u64 };
    }
    let quot: u128 = mulhiU128(n, DIV_1E16_M_HIGH) >> DIV_1E16_SH_POST;
    let rem: u128 = n - quot * DIV_1E16_D;
    return DivRem1e16 { quot: quot, rem: rem as u64 };
}

/// Encodes the 16 least-significant decimal digits of `n` into `buf[offset..offset + 16]`.
/// Direct 1:1 port of `itoa::enc_16lsd`.
pub fn enc16lsd(buf: []u8, offset: usize, n: u64) {
    let remain: u64 = n;
    let quad_index: usize = 3;
    while (quad_index >= 1) {
        let quad: u64 = remain % 10000;
        remain = remain / 10000;
        let dm = divmod100(quad as u32);
        let p1: usize = (dm.div as usize) * 2;
        let p2: usize = (dm.rem as usize) * 2;
        let base: usize = quad_index * 4 + offset;
        buf[base + 0] = DEC_DIGITS_LUT[p1 + 0];
        buf[base + 1] = DEC_DIGITS_LUT[p1 + 1];
        buf[base + 2] = DEC_DIGITS_LUT[p2 + 0];
        buf[base + 3] = DEC_DIGITS_LUT[p2 + 1];
        quad_index = quad_index - 1;
    }

    // Final two pairs at `buf[offset..offset + 4]`.
    let dm0 = divmod100(remain as u32);
    let f1: usize = (dm0.div as usize) * 2;
    let f2: usize = (dm0.rem as usize) * 2;
    buf[offset + 0] = DEC_DIGITS_LUT[f1 + 0];
    buf[offset + 1] = DEC_DIGITS_LUT[f1 + 1];
    buf[offset + 2] = DEC_DIGITS_LUT[f2 + 0];
    buf[offset + 3] = DEC_DIGITS_LUT[f2 + 1];
}

/// Sealed internal trait preventing arbitrary external implementations of `Integer`.
/// Direct 1:1 port of `itoa::private::Sealed`.
pub trait Sealed {
    /// Writes the decimal representation of this integer into `buf` and returns the byte count.
    fn writeToBuf(buf: []u8): usize;
}

/// An integer primitive that can be formatted into an `itoa::Buffer` or caller byte slice.
/// Direct 1:1 port of `itoa::Integer`.
pub trait Integer {
    /// Returns the maximum ASCII string length that formatting this integer type can produce.
    fn maxStrLen(): usize;
    /// Formats this integer as decimal ASCII into `buf`, returning the written byte count.
    fn formatInto(buf: []u8): usize;
}

/// Internal trait for unsigned integer formatting into a right-aligned scratch buffer.
/// Direct 1:1 port of `itoa::Unsigned`.
pub trait Unsigned {
    /// Formats this unsigned integer right-aligned at the end of `buf`, returning the start offset.
    fn fmtUnsigned(buf: []u8): usize;
}

/// Copies `src[start..total]` into `dst[0..len]` and returns `len` (or `0` if `dst` is too small).
fn copyTail(src: []const u8, start: usize, total: usize, dst: []u8): usize {
    let len: usize = total - start;
    if (len > dst.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < len) {
        dst[i] = src[start + i];
        i = i + 1;
    }
    return len;
}

/// Ported from Rust `macro_rules! impl_Unsigned!` for `u8`.
/// Formats `val: u8` right-aligned into `buf`, returning the starting offset.
pub fn fmtUnsignedU8(val: u8, buf: []u8): usize {
    let offset: usize = buf.len;
    let remain: u8 = val;

    if (remain > 9) {
        offset = offset - 2;
        let dm = divmod100(remain as u32);
        remain = dm.div as u8;
        let pair: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[pair + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[pair + 1];
    }

    if (remain != 0 || val == 0) {
        offset = offset - 1;
        buf[offset] = 48 + (remain & 15);
    }

    return offset;
}

/// Ported from Rust `macro_rules! impl_Unsigned!` for `u16`.
/// Formats `val: u16` right-aligned into `buf`, returning the starting offset.
pub fn fmtUnsignedU16(val: u16, buf: []u8): usize {
    let offset: usize = buf.len;
    let remain: u16 = val;

    while (remain > 999) {
        offset = offset - 4;
        let quad: u16 = remain % 10000;
        remain = remain / 10000;
        let dm = divmod100(quad as u32);
        let p1: usize = (dm.div as usize) * 2;
        let p2: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[p1 + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[p1 + 1];
        buf[offset + 2] = DEC_DIGITS_LUT[p2 + 0];
        buf[offset + 3] = DEC_DIGITS_LUT[p2 + 1];
    }

    if (remain > 9) {
        offset = offset - 2;
        let dm = divmod100(remain as u32);
        remain = dm.div as u16;
        let pair: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[pair + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[pair + 1];
    }

    if (remain != 0 || val == 0) {
        offset = offset - 1;
        buf[offset] = 48 + ((remain as u8) & 15);
    }

    return offset;
}

/// Ported from Rust `macro_rules! impl_Unsigned!` for `u32`.
/// Formats `val: u32` right-aligned into `buf`, returning the starting offset.
pub fn fmtUnsignedU32(val: u32, buf: []u8): usize {
    let offset: usize = buf.len;
    let remain: u32 = val;

    while (remain > 999) {
        offset = offset - 4;
        let quad: u32 = remain % 10000;
        remain = remain / 10000;
        let dm = divmod100(quad);
        let p1: usize = (dm.div as usize) * 2;
        let p2: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[p1 + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[p1 + 1];
        buf[offset + 2] = DEC_DIGITS_LUT[p2 + 0];
        buf[offset + 3] = DEC_DIGITS_LUT[p2 + 1];
    }

    if (remain > 9) {
        offset = offset - 2;
        let dm = divmod100(remain);
        remain = dm.div;
        let pair: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[pair + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[pair + 1];
    }

    if (remain != 0 || val == 0) {
        offset = offset - 1;
        buf[offset] = 48 + ((remain as u8) & 15);
    }

    return offset;
}

/// Ported from Rust `macro_rules! impl_Unsigned!` for `u64`.
/// Formats `val: u64` right-aligned into `buf`, returning the starting offset.
pub fn fmtUnsignedU64(val: u64, buf: []u8): usize {
    let offset: usize = buf.len;
    let remain: u64 = val;

    while (remain > 999) {
        offset = offset - 4;
        let quad: u64 = remain % 10000;
        remain = remain / 10000;
        let dm = divmod100(quad as u32);
        let p1: usize = (dm.div as usize) * 2;
        let p2: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[p1 + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[p1 + 1];
        buf[offset + 2] = DEC_DIGITS_LUT[p2 + 0];
        buf[offset + 3] = DEC_DIGITS_LUT[p2 + 1];
    }

    if (remain > 9) {
        offset = offset - 2;
        let dm = divmod100(remain as u32);
        remain = dm.div as u64;
        let pair: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[pair + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[pair + 1];
    }

    if (remain != 0 || val == 0) {
        offset = offset - 1;
        buf[offset] = 48 + ((remain as u8) & 15);
    }

    return offset;
}

/// Direct 1:1 port of `impl Unsigned for u128` using Granlund-Montgomery `divRem1e16` and `enc16lsd`.
/// Formats `val: u128` right-aligned into `buf` (length >= 39), returning the starting offset.
pub fn fmtUnsignedU128(val: u128, buf: []u8): usize {
    if (val == 0) {
        let off0: usize = buf.len - 1;
        buf[off0] = 48;
        return off0;
    }

    let end: usize = buf.len;
    let d1 = divRem1e16(val);
    let remain: u64 = 0;
    let offset: usize = end;

    if (d1.quot == 0) {
        remain = d1.rem;
        offset = end;
    } else {
        enc16lsd(buf, end - 16, d1.rem);
        let d2 = divRem1e16(d1.quot);
        if (d2.quot == 0) {
            remain = d2.rem;
            offset = end - 16;
        } else {
            enc16lsd(buf, end - 32, d2.rem);
            remain = d2.quot as u64;
            offset = end - 32;
        }
    }

    while (remain > 999) {
        offset = offset - 4;
        let quad: u64 = remain % 10000;
        remain = remain / 10000;
        let dm = divmod100(quad as u32);
        let p1: usize = (dm.div as usize) * 2;
        let p2: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[p1 + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[p1 + 1];
        buf[offset + 2] = DEC_DIGITS_LUT[p2 + 0];
        buf[offset + 3] = DEC_DIGITS_LUT[p2 + 1];
    }

    if (remain > 9) {
        offset = offset - 2;
        let dm = divmod100(remain as u32);
        remain = dm.div as u64;
        let pair: usize = (dm.rem as usize) * 2;
        buf[offset + 0] = DEC_DIGITS_LUT[pair + 0];
        buf[offset + 1] = DEC_DIGITS_LUT[pair + 1];
    }

    if (remain != 0) {
        offset = offset - 1;
        buf[offset] = 48 + ((remain as u8) & 15);
    }

    return offset;
}

/// Ported from Rust `macro_rules! impl_Integer!` for `u8`.
/// Formats `val: u8` as decimal ASCII into `out`.
pub fn formatU8(val: u8, out: []u8): usize {
    let tmp: [4]u8 = undefined;
    let off = fmtUnsignedU8(val, tmp[0..4]);
    return copyTail(tmp[0..4], off, 4, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `i8`.
/// Formats `val: i8` as signed decimal ASCII into `out` (handles `i8::MIN = -128`).
pub fn formatI8(val: i8, out: []u8): usize {
    let tmp: [4]u8 = undefined;
    let mag: u8 = if (val < 0) { 0 -% (val as u8) } else { val as u8 };
    let off = fmtUnsignedU8(mag, tmp[0..4]);
    if (val < 0) {
        off = off - 1;
        tmp[off] = 45;
    }
    return copyTail(tmp[0..4], off, 4, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `u16`.
/// Formats `val: u16` as decimal ASCII into `out`.
pub fn formatU16(val: u16, out: []u8): usize {
    let tmp: [8]u8 = undefined;
    let off = fmtUnsignedU16(val, tmp[0..8]);
    return copyTail(tmp[0..8], off, 8, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `i16`.
/// Formats `val: i16` as signed decimal ASCII into `out` (handles `i16::MIN = -32768`).
pub fn formatI16(val: i16, out: []u8): usize {
    let tmp: [8]u8 = undefined;
    let mag: u16 = if (val < 0) { 0 -% (val as u16) } else { val as u16 };
    let off = fmtUnsignedU16(mag, tmp[0..8]);
    if (val < 0) {
        off = off - 1;
        tmp[off] = 45;
    }
    return copyTail(tmp[0..8], off, 8, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `u32`.
/// Formats `val: u32` as decimal ASCII into `out`.
pub fn formatU32(val: u32, out: []u8): usize {
    let tmp: [12]u8 = undefined;
    let off = fmtUnsignedU32(val, tmp[0..12]);
    return copyTail(tmp[0..12], off, 12, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `i32`.
/// Formats `val: i32` as signed decimal ASCII into `out` (handles `i32::MIN`).
pub fn formatI32(val: i32, out: []u8): usize {
    let tmp: [12]u8 = undefined;
    let mag: u32 = if (val < 0) { 0 -% (val as u32) } else { val as u32 };
    let off = fmtUnsignedU32(mag, tmp[0..12]);
    if (val < 0) {
        off = off - 1;
        tmp[off] = 45;
    }
    return copyTail(tmp[0..12], off, 12, out);
}

/// Formats `val: u64` as decimal ASCII into `out` using a 4-digits-per-division LUT.
/// Returns written byte count (0 if `out` is too small).
pub fn formatU64(val: u64, out: []u8): usize {
    let tmp: [24]u8 = undefined;
    let off = fmtUnsignedU64(val, tmp[0..24]);
    return copyTail(tmp[0..24], off, 24, out);
}

/// Formats `val: i64` as signed decimal ASCII into `out` (safely handles `i64::MIN = -9223372036854775808`).
pub fn formatI64(val: i64, out: []u8): usize {
    let tmp: [24]u8 = undefined;
    let mag: u64 = if (val < 0) { 0 -% (val as u64) } else { val as u64 };
    let off = fmtUnsignedU64(mag, tmp[0..24]);
    if (val < 0) {
        off = off - 1;
        tmp[off] = 45;
    }
    return copyTail(tmp[0..24], off, 24, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `u128`.
/// Formats `val: u128` as decimal ASCII into `out` using Granlund-Montgomery 1e16 splitting.
pub fn formatU128(val: u128, out: []u8): usize {
    let tmp: [40]u8 = undefined;
    let off = fmtUnsignedU128(val, tmp[0..40]);
    return copyTail(tmp[0..40], off, 40, out);
}

/// Ported from Rust `macro_rules! impl_Integer!` for `i128`.
/// Formats `val: i128` as signed decimal ASCII into `out` (safely handles `i128::MIN`).
pub fn formatI128(val: i128, out: []u8): usize {
    let tmp: [40]u8 = undefined;
    let mag: u128 = if (val < 0) { 0 -% (val as u128) } else { val as u128 };
    let off = fmtUnsignedU128(mag, tmp[0..40]);
    if (val < 0) {
        off = off - 1;
        tmp[off] = 45;
    }
    return copyTail(tmp[0..40], off, 40, out);
}

/// Ported from Rust `macro_rules! impl_Integer_size!` for `usize`.
/// Formats `val: usize` as decimal ASCII into `out`.
pub fn formatUsize(val: usize, out: []u8): usize {
    return formatU64(val as u64, out);
}

/// Ported from Rust `macro_rules! impl_Integer_size!` for `isize`.
/// Formats `val: isize` as signed decimal ASCII into `out`.
pub fn formatIsize(val: isize, out: []u8): usize {
    return formatI64(val as i64, out);
}

/// A correctly sized stack allocation for the formatted integer to be written into.
/// Direct 1:1 port of `itoa::Buffer` (40 bytes = `I128_MAX_STR_LEN`).
@[Copy, Clone, Debug, Default]
pub struct Buffer {
    pub bytes: [40]u8,
    pub start: usize,

    /// Creates a new stack buffer. This is a cheap operation.
    pub static fn new(): Buffer {
        let b: [40]u8 = undefined;
        return Buffer { bytes: b, start: 40 };
    }

    /// Returns the currently formatted ASCII byte slice within this buffer.
    pub fn asBytes(): []const u8 {
        return _.bytes[_.start..40];
    }

    /// Returns the length of the currently formatted ASCII representation.
    pub fn len(): usize {
        return 40 - _.start;
    }

    /// Formats a `u8` into this buffer and returns its ASCII slice.
    pub fn formatU8(*_, val: u8): []const u8 {
        _.start = fmtUnsignedU8(val, _.bytes[0..40]);
        return _.bytes[_.start..40];
    }

    /// Formats an `i8` into this buffer and returns its ASCII slice.
    pub fn formatI8(*_, val: i8): []const u8 {
        let mag: u8 = if (val < 0) { 0 -% (val as u8) } else { val as u8 };
        let off = fmtUnsignedU8(mag, _.bytes[0..40]);
        if (val < 0) {
            off = off - 1;
            _.bytes[off] = 45;
        }
        _.start = off;
        return _.bytes[_.start..40];
    }

    /// Formats a `u16` into this buffer and returns its ASCII slice.
    pub fn formatU16(*_, val: u16): []const u8 {
        _.start = fmtUnsignedU16(val, _.bytes[0..40]);
        return _.bytes[_.start..40];
    }

    /// Formats an `i16` into this buffer and returns its ASCII slice.
    pub fn formatI16(*_, val: i16): []const u8 {
        let mag: u16 = if (val < 0) { 0 -% (val as u16) } else { val as u16 };
        let off = fmtUnsignedU16(mag, _.bytes[0..40]);
        if (val < 0) {
            off = off - 1;
            _.bytes[off] = 45;
        }
        _.start = off;
        return _.bytes[_.start..40];
    }

    /// Formats a `u32` into this buffer and returns its ASCII slice.
    pub fn formatU32(*_, val: u32): []const u8 {
        _.start = fmtUnsignedU32(val, _.bytes[0..40]);
        return _.bytes[_.start..40];
    }

    /// Formats an `i32` into this buffer and returns its ASCII slice.
    pub fn formatI32(*_, val: i32): []const u8 {
        let mag: u32 = if (val < 0) { 0 -% (val as u32) } else { val as u32 };
        let off = fmtUnsignedU32(mag, _.bytes[0..40]);
        if (val < 0) {
            off = off - 1;
            _.bytes[off] = 45;
        }
        _.start = off;
        return _.bytes[_.start..40];
    }

    /// Formats a `u64` into this buffer and returns its ASCII slice.
    pub fn formatU64(*_, val: u64): []const u8 {
        _.start = fmtUnsignedU64(val, _.bytes[0..40]);
        return _.bytes[_.start..40];
    }

    /// Formats an `i64` into this buffer and returns its ASCII slice.
    pub fn formatI64(*_, val: i64): []const u8 {
        let mag: u64 = if (val < 0) { 0 -% (val as u64) } else { val as u64 };
        let off = fmtUnsignedU64(mag, _.bytes[0..40]);
        if (val < 0) {
            off = off - 1;
            _.bytes[off] = 45;
        }
        _.start = off;
        return _.bytes[_.start..40];
    }

    /// Formats a `u128` into this buffer and returns its ASCII slice.
    pub fn formatU128(*_, val: u128): []const u8 {
        _.start = fmtUnsignedU128(val, _.bytes[0..40]);
        return _.bytes[_.start..40];
    }

    /// Formats an `i128` into this buffer and returns its ASCII slice.
    pub fn formatI128(*_, val: i128): []const u8 {
        let mag: u128 = if (val < 0) { 0 -% (val as u128) } else { val as u128 };
        let off = fmtUnsignedU128(mag, _.bytes[0..40]);
        if (val < 0) {
            off = off - 1;
            _.bytes[off] = 45;
        }
        _.start = off;
        return _.bytes[_.start..40];
    }

    /// Formats a `usize` into this buffer and returns its ASCII slice.
    pub fn formatUsize(*_, val: usize): []const u8 {
        return _.formatU64(val as u64);
    }

    /// Formats an `isize` into this buffer and returns its ASCII slice.
    pub fn formatIsize(*_, val: isize): []const u8 {
        return _.formatI64(val as i64);
    }
}

/// Ported from Rust `macro_rules! impl_Integer!` — `Integer` trait implementations for primitive types.
impl Integer for u8 {
    pub fn maxStrLen(): usize { return U8_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatU8(_, buf); }
}

impl Integer for i8 {
    pub fn maxStrLen(): usize { return I8_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatI8(_, buf); }
}

impl Integer for u16 {
    pub fn maxStrLen(): usize { return U16_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatU16(_, buf); }
}

impl Integer for i16 {
    pub fn maxStrLen(): usize { return I16_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatI16(_, buf); }
}

impl Integer for u32 {
    pub fn maxStrLen(): usize { return U32_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatU32(_, buf); }
}

impl Integer for i32 {
    pub fn maxStrLen(): usize { return I32_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatI32(_, buf); }
}

impl Integer for u64 {
    pub fn maxStrLen(): usize { return U64_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatU64(_, buf); }
}

impl Integer for i64 {
    pub fn maxStrLen(): usize { return I64_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatI64(_, buf); }
}

impl Integer for u128 {
    pub fn maxStrLen(): usize { return U128_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatU128(_, buf); }
}

impl Integer for i128 {
    pub fn maxStrLen(): usize { return I128_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatI128(_, buf); }
}

/// Ported from Rust `macro_rules! impl_Integer_size!` — `Integer` trait implementations for pointer-width types.
impl Integer for usize {
    pub fn maxStrLen(): usize { return USIZE_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatUsize(_, buf); }
}

impl Integer for isize {
    pub fn maxStrLen(): usize { return ISIZE_MAX_STR_LEN; }
    pub fn formatInto(buf: []u8): usize { return formatIsize(_, buf); }
}

/// Formats `val: u64` as hexadecimal ASCII (`uppercase = false` -> lowercase, `true` -> UPPERCASE).
pub fn formatHexU64(val: u64, uppercase: bool, out: []u8): usize {
    let lut = if (uppercase) { IT_HEX_UPPER } else { IT_HEX_LOWER };
    let tmp: [16]u8 = undefined;
    let pos: usize = 16;
    let n: u64 = val;
    let done: bool = false;
    while (!done) {
        pos = pos - 1;
        tmp[pos] = lut[(n & 15) as usize];
        n = n >> 4;
        if (n == 0) { done = true; }
    }
    return copyTail(tmp[0..16], pos, 16, out);
}

/// Formats `val: u128` as hexadecimal ASCII (`uppercase = false` -> lowercase, `true` -> UPPERCASE).
pub fn formatHexU128(val: u128, uppercase: bool, out: []u8): usize {
    let lut = if (uppercase) { IT_HEX_UPPER } else { IT_HEX_LOWER };
    let tmp: [32]u8 = undefined;
    let pos: usize = 32;
    let n: u128 = val;
    let done: bool = false;
    while (!done) {
        pos = pos - 1;
        tmp[pos] = lut[(n & 15) as usize];
        n = n >> 4;
        if (n == 0) { done = true; }
    }
    return copyTail(tmp[0..32], pos, 32, out);
}

/// Formats `val: u64` in any base `2..=36` (lowercase digits `0-9a-z`).
pub fn formatRadixU64(val: u64, radix: u8, out: []u8): usize {
    if (radix < 2 || radix > 36) { return 0; }
    let tmp: [64]u8 = undefined;
    let pos: usize = 64;
    let n: u64 = val;
    let base: u64 = radix as u64;
    let done: bool = false;
    while (!done) {
        pos = pos - 1;
        tmp[pos] = IT_RADIX_DIGITS[(n % base) as usize];
        n = n / base;
        if (n == 0) { done = true; }
    }
    return copyTail(tmp[0..64], pos, 64, out);
}
