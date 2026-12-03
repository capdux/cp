// Source: crates.io/ciborium-ll (https://github.com/enarx/ciborium)
// @cap/ciborium-ll — Zero-heap RFC 8949 low-level streaming CBOR primitives.
//
// Ported 1:1 from Rust's `ciborium-ll` 0.2.2 (`lib.rs`, `hdr.rs`, `dec.rs`, `enc.rs`, `seg.rs`).
//
// # Anatomy of a CBOR Item
//
// ```text
// +------------+-----------+
// |   Major    |   Minor   |
// |  (3bits)   |  (5bits)  |
// +------------+-----------+
//       |            |
//       +----------------------------+--------------+
//       |   Prefix   |     Affix     |    Suffix    |
//       |  (1 byte)  |  (0-8 bytes)  |  (0+ bytes)  |
//       +------------+---------------+--------------+
//                    |                       |
//                    v                       v
//                  Header                   Body
// ```

// ============================================================================
// Simple Value Constants (RFC 8949 Section 3.3 / ciborium_ll::simple)
// ============================================================================

/// CBOR simple value constant for `false` (0xF4, minor 20).
pub const SIMPLE_FALSE: u8 = 20;

/// CBOR simple value constant for `true` (0xF5, minor 21).
pub const SIMPLE_TRUE: u8 = 21;

/// CBOR simple value constant for `null` (0xF6, minor 22).
pub const SIMPLE_NULL: u8 = 22;

/// CBOR simple value constant for `undefined` (0xF7, minor 23).
pub const SIMPLE_UNDEFINED: u8 = 23;

/// Namespace wrapper for RFC 8949 CBOR simple value constants (`ciborium_ll::simple`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Simple {
    /// Raw 8-bit simple value payload (`0..=23` inline or `32..=255` one-byte affix).
    pub value: u8,

    /// Constructs a `Simple` value wrapper.
    pub static fn new(value: u8): Simple {
        return Simple { value: value };
    }

    /// Returns `Simple` representing CBOR `false` (`20`).
    pub static fn falseVal(): Simple {
        return Simple { value: SIMPLE_FALSE };
    }

    /// Returns `Simple` representing CBOR `true` (`21`).
    pub static fn trueVal(): Simple {
        return Simple { value: SIMPLE_TRUE };
    }

    /// Returns `Simple` representing CBOR `null` (`22`).
    pub static fn nullVal(): Simple {
        return Simple { value: SIMPLE_NULL };
    }

    /// Returns `Simple` representing CBOR `undefined` (`23`).
    pub static fn undefinedVal(): Simple {
        return Simple { value: SIMPLE_UNDEFINED };
    }

    /// Returns `true` if the simple value is encoded inline in the 5-bit minor field (`<= 23`).
    pub fn isInline(): bool {
        return _.value <= 23;
    }

    /// Returns `true` if the simple value is well-formed per RFC 8949 (`<= 23` or `>= 32`).
    pub fn isValid(): bool {
        return _.value <= 23 || _.value >= 32;
    }
}

// ============================================================================
// Tag Constants (RFC 8949 Section 3.4 / ciborium_ll::tag)
// ============================================================================

/// Standard date/time string tag (RFC 8949 tag 0).
pub const TAG_DATETIME_STR: u64 = 0;

/// Epoch-based date/time tag (RFC 8949 tag 1).
pub const TAG_EPOCH: u64 = 1;

/// Unsigned bignum tag (`ciborium_ll::tag::BIGPOS`, RFC 8949 tag 2).
pub const TAG_BIGPOS: u64 = 2;

/// Negative bignum tag (`ciborium_ll::tag::BIGNEG`, RFC 8949 tag 3).
pub const TAG_BIGNEG: u64 = 3;

/// Decimal fraction tag (RFC 8949 tag 4).
pub const TAG_DECIMAL_FRAC: u64 = 4;

/// Bigfloat tag (RFC 8949 tag 5).
pub const TAG_BIGFLOAT: u64 = 5;

/// Expected conversion to base64url encoding (RFC 8949 tag 21).
pub const TAG_BASE64URL_EXPECTED: u64 = 21;

/// Expected conversion to base64 encoding (RFC 8949 tag 22).
pub const TAG_BASE64_EXPECTED: u64 = 22;

/// Expected conversion to base16 encoding (RFC 8949 tag 23).
pub const TAG_BASE16_EXPECTED: u64 = 23;

/// Encoded CBOR data item tag (RFC 8949 tag 24).
pub const TAG_CBOR_DATA: u64 = 24;

/// URI text string tag (RFC 8949 tag 32).
pub const TAG_URI: u64 = 32;

/// Base64url-encoded text string tag (RFC 8949 tag 33).
pub const TAG_BASE64URL: u64 = 33;

/// Base64-encoded text string tag (RFC 8949 tag 34).
pub const TAG_BASE64: u64 = 34;

/// Self-described CBOR magic tag (RFC 8949 tag 55799, wire bytes `D9 D9 F7`).
pub const TAG_SELF_DESCRIBE_CBOR: u64 = 55799;

/// Namespace wrapper for RFC 8949 CBOR semantic tags (`ciborium_ll::tag`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Tag {
    /// 64-bit CBOR semantic tag number.
    pub number: u64,

    /// Constructs a `Tag` wrapper from a 64-bit tag number.
    pub static fn new(number: u64): Tag {
        return Tag { number: number };
    }

    /// Returns the unsigned bignum tag (`2`).
    pub static fn bigPos(): Tag {
        return Tag { number: TAG_BIGPOS };
    }

    /// Returns the negative bignum tag (`3`).
    pub static fn bigNeg(): Tag {
        return Tag { number: TAG_BIGNEG };
    }

    /// Returns the self-described CBOR tag (`55799`).
    pub static fn selfDescribe(): Tag {
        return Tag { number: TAG_SELF_DESCRIBE_CBOR };
    }
}

/// Inline 5-bit CBOR minor value (`0..=23`) stored directly in the prefix byte.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct Tiny {
    /// Raw 5-bit value in `0..=23`.
    pub value: u8,

    /// Attempts to construct a `Tiny` value if `v <= 23`, returning `null` otherwise.
    pub static fn tryNew(v: u8): Tiny? {
        if (v > 23) {
            return null;
        }
        return Tiny { value: v };
    }

    /// Returns the underlying byte value (`0..=23`).
    pub fn asU8(): u8 {
        return _.value;
    }
}

// ============================================================================
// Legacy Compatible Header / Decoder / Encoder API (Preserved 100%)
// ============================================================================

/// Discriminant kind of a decoded `CborHeader`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CborHeaderKind {
    Positive,
    Negative,
    Bytes,
    Text,
    Array,
    Map,
    Tag,
    Bool,
    Null,
    Undefined,
    Float,
    Break,
    Invalid,
}

/// Flat decoded CBOR item header representation.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct CborHeader {
    kind: CborHeaderKind,
    u64_val: u64,
    i64_val: i64,
    f64_val: f64,
    bool_val: bool,
    len: i64,

    /// Returns an invalid sentinel `CborHeader`.
    static fn invalid(): CborHeader {
        return CborHeader{
            kind: CborHeaderKind.Invalid,
            u64_val: 0,
            i64_val: 0,
            f64_val: 0.0,
            bool_val: false,
            len: 0,
        };
    }
}

fn cblMaxI64AsU64(): u64 {
    const hi: u64 = 0x7FFFFFFF;
    const lo: u64 = 0xFFFFFFFF;
    return (hi << 32) | lo;
}

fn cblReadBe16(data: []const u8, pos: usize): u16 {
    const b0: u16 = data[pos] as u16;
    const b1: u16 = data[pos + 1] as u16;
    return (b0 << 8) | b1;
}

fn cblReadBe32(data: []const u8, pos: usize): u32 {
    const b0: u32 = data[pos] as u32;
    const b1: u32 = data[pos + 1] as u32;
    const b2: u32 = data[pos + 2] as u32;
    const b3: u32 = data[pos + 3] as u32;
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

fn cblReadBe64(data: []const u8, pos: usize): u64 {
    const hi: u64 = cblReadBe32(data, pos) as u64;
    const lo: u64 = cblReadBe32(data, pos + 4) as u64;
    return (hi << 32) | lo;
}

/// Decodes an IEEE 754 binary16 (half-precision float) bit pattern to `f64`.
fn cblDecodeHalf(bits: u16): f64 {
    const sign: u64 = ((bits >> 15) as u64) << 63;
    const exp: u32 = ((bits >> 10) & 0x1F) as u32;
    const frac: u32 = (bits & 0x03FF) as u32;

    if (exp == 0) {
        if (frac == 0) {
            return @as(f64, @bitCast(sign));
        }
        const sub: f64 = (frac as f64) / 16777216.0;
        if (sign != 0) return -sub;
        return sub;
    }
    if (exp == 31) {
        const inf_exp: u64 = (0x7FF as u64) << 52;
        const inf_frac: u64 = (frac as u64) << 42;
        return @as(f64, @bitCast(sign | inf_exp | inf_frac));
    }
    const f64_exp: u64 = ((exp + 1008) as u64) << 52;
    const f64_frac: u64 = (frac as u64) << 42;
    return @as(f64, @bitCast(sign | f64_exp | f64_frac));
}

/// Encodes an IEEE 754 binary64 (`f64`) value into binary16 (`u16`) bits with round-to-nearest-even.
///
/// Mirrors `half::f16::from_f64` used by `ciborium-ll`'s `From<Header> for Title`
/// to implement RFC 8949 Section 4.2.1 preferred shortest-width float serialization.
pub fn cblEncodeHalf(val: f64): u16 {
    const bits: u64 = @as(u64, @bitCast(val));
    const sign: u16 = ((bits >> 48) & 0x8000) as u16;
    const exp64: i32 = (((bits >> 52) & 0x7FF) as i32);
    const frac64: u64 = bits & 0x000F_FFFF_FFFF_FFFF;

    // NaN or Infinity
    if (exp64 == 0x7FF) {
        if (frac64 != 0) {
            // Canonical quiet NaN in half precision: 0x7E00 (sign preserved)
            return sign | 0x7E00;
        }
        return sign | 0x7C00;
    }

    // Rebias exponent from f64 (1023) to f16 (15)
    const exp16: i32 = exp64 - 1023 + 15;

    // Overflow -> infinity
    if (exp16 >= 31) {
        return sign | 0x7C00;
    }

    // Subnormal or underflow
    if (exp16 <= 0) {
        if (exp16 < -10) {
            return sign;
        }
        // Implicit leading 1 bit shifted into subnormal mantissa position
        const full_mant: u64 = (1 as u64 << 52) | frac64;
        const shift: u32 = (42 + (1 - exp16)) as u32;
        const half_mant: u64 = full_mant >> shift;
        const rem_mask: u64 = ((1 as u64) << shift) - 1;
        const rem: u64 = full_mant & rem_mask;
        const halfway: u64 = (1 as u64) << (shift - 1);
        let rounded: u64 = half_mant;
        if (rem > halfway || (rem == halfway && (half_mant & 1) != 0)) {
            rounded += 1;
        }
        return sign | (rounded as u16);
    }

    // Normal half-precision number
    const mant10: u64 = frac64 >> 42;
    const rem: u64 = frac64 & 0x03FF_FFFF_FFFF;
    const halfway: u64 = 0x0200_0000_0000;
    let rounded: u64 = mant10;
    if (rem > halfway || (rem == halfway && (mant10 & 1) != 0)) {
        rounded += 1;
    }
    if (rounded >= 0x400) {
        const next_exp: i32 = exp16 + 1;
        if (next_exp >= 31) {
            return sign | 0x7C00;
        }
        return sign | ((next_exp as u16) << 10);
    }
    return sign | ((exp16 as u16) << 10) | (rounded as u16);
}

/// Validates UTF-8 bytes and returns the length of the longest valid UTF-8 prefix.
///
/// Mirrors `core::str::from_utf8(bytes)` error `valid_up_to()` used by `TextParser`
/// and `Encoder::text` for UTF-8 boundary-safe CBOR text segmentation.
pub fn cblUtf8ValidPrefix(bytes: []const u8): usize {
    let i: usize = 0;
    const n: usize = bytes.len;
    while (i < n) {
        const b0: u8 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= n) return i;
            const b1: u8 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) return i;
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= n) return i;
            const b1: u8 = bytes[i + 1];
            const b2: u8 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) return i;
            if (b0 == 0xE0 && b1 < 0xA0) return i;
            if (b0 == 0xED && b1 >= 0xA0) return i;
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= n) return i;
            const b1: u8 = bytes[i + 1];
            const b2: u8 = bytes[i + 2];
            const b3: u8 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return i;
            if (b0 == 0xF0 && b1 < 0x90) return i;
            if (b0 == 0xF4 && b1 >= 0x90) return i;
            i += 4;
        } else {
            return i;
        }
    }
    return i;
}

fn cblArgSize(val: u64): usize {
    if (val < 24) return 1;
    if (val <= 0xFF) return 2;
    if (val <= 0xFFFF) return 3;
    if (val <= 0xFFFFFFFF) return 5;
    return 9;
}

fn cblWriteHead(buf: []u8, pos: usize, major: u8, val: u64): usize {
    const prefix: u8 = major << 5;
    if (val < 24) {
        buf[pos] = prefix | (val as u8);
        return pos + 1;
    }
    if (val <= 0xFF) {
        buf[pos] = prefix | 24;
        buf[pos + 1] = val as u8;
        return pos + 2;
    }
    if (val <= 0xFFFF) {
        buf[pos] = prefix | 25;
        buf[pos + 1] = ((val >> 8) & 0xFF) as u8;
        buf[pos + 2] = (val & 0xFF) as u8;
        return pos + 3;
    }
    if (val <= 0xFFFFFFFF) {
        buf[pos] = prefix | 26;
        buf[pos + 1] = ((val >> 24) & 0xFF) as u8;
        buf[pos + 2] = ((val >> 16) & 0xFF) as u8;
        buf[pos + 3] = ((val >> 8) & 0xFF) as u8;
        buf[pos + 4] = (val & 0xFF) as u8;
        return pos + 5;
    }
    buf[pos] = prefix | 27;
    buf[pos + 1] = ((val >> 56) & 0xFF) as u8;
    buf[pos + 2] = ((val >> 48) & 0xFF) as u8;
    buf[pos + 3] = ((val >> 40) & 0xFF) as u8;
    buf[pos + 4] = ((val >> 32) & 0xFF) as u8;
    buf[pos + 5] = ((val >> 24) & 0xFF) as u8;
    buf[pos + 6] = ((val >> 16) & 0xFF) as u8;
    buf[pos + 7] = ((val >> 8) & 0xFF) as u8;
    buf[pos + 8] = (val & 0xFF) as u8;
    return pos + 9;
}

/// Low-level streaming CBOR cursor decoder (RFC 8949).
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct CborDecoder {
    data: []const u8,
    pos: usize,

    static fn new(data: []const u8): CborDecoder {
        return CborDecoder{
            data: data,
            pos: 0,
        };
    }

    fn remaining(): usize {
        return _.data.len - _.pos;
    }

    fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    fn readBytes(*_, n: usize): ([]const u8)? {
        if (n > _.data.len - _.pos) {
            return null;
        }
        const start = _.pos;
        _.pos += n;
        return _.data[start .. start + n];
    }

    fn pull(*_): CborHeader {
        if (_.pos >= _.data.len) {
            return CborHeader.invalid();
        }
        const initial: u8 = _.data[_.pos];
        const major: u8 = initial >> 5;
        const ai: u8 = initial & 0x1F;

        // Major type 7: simple values, floats, break
        if (major == 7) {
            if (ai == 20) {
                _.pos += 1;
                return CborHeader{
                    kind: CborHeaderKind.Bool,
                    u64_val: 0,
                    i64_val: 0,
                    f64_val: 0.0,
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 21) {
                _.pos += 1;
                return CborHeader{
                    kind: CborHeaderKind.Bool,
                    u64_val: 1,
                    i64_val: 1,
                    f64_val: 0.0,
                    bool_val: true,
                    len: 0,
                };
            }
            if (ai == 22) {
                _.pos += 1;
                return CborHeader{
                    kind: CborHeaderKind.Null,
                    u64_val: 0,
                    i64_val: 0,
                    f64_val: 0.0,
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 23) {
                _.pos += 1;
                return CborHeader{
                    kind: CborHeaderKind.Undefined,
                    u64_val: 0,
                    i64_val: 0,
                    f64_val: 0.0,
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 25) {
                if (_.data.len - _.pos < 3) return CborHeader.invalid();
                const bits: u16 = cblReadBe16(_.data, _.pos + 1);
                _.pos += 3;
                return CborHeader{
                    kind: CborHeaderKind.Float,
                    u64_val: bits as u64,
                    i64_val: 0,
                    f64_val: cblDecodeHalf(bits),
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 26) {
                if (_.data.len - _.pos < 5) return CborHeader.invalid();
                const bits: u32 = cblReadBe32(_.data, _.pos + 1);
                _.pos += 5;
                const f32_val = @as(f32, @bitCast(bits));
                return CborHeader{
                    kind: CborHeaderKind.Float,
                    u64_val: bits as u64,
                    i64_val: 0,
                    f64_val: f32_val as f64,
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 27) {
                if (_.data.len - _.pos < 9) return CborHeader.invalid();
                const bits: u64 = cblReadBe64(_.data, _.pos + 1);
                _.pos += 9;
                const f64_val = @as(f64, @bitCast(bits));
                return CborHeader{
                    kind: CborHeaderKind.Float,
                    u64_val: bits,
                    i64_val: 0,
                    f64_val: f64_val,
                    bool_val: false,
                    len: 0,
                };
            }
            if (ai == 31) {
                _.pos += 1;
                return CborHeader{
                    kind: CborHeaderKind.Break,
                    u64_val: 0,
                    i64_val: 0,
                    f64_val: 0.0,
                    bool_val: false,
                    len: 0,
                };
            }
            return CborHeader.invalid();
        }

        // Major types 0..6: parse argument or indefinite marker (ai == 31)
        let is_indef: bool = false;
        let arg: u64 = 0;
        let advance: usize = 1;

        if (ai < 24) {
            arg = ai as u64;
        } else if (ai == 24) {
            if (_.data.len - _.pos < 2) return CborHeader.invalid();
            arg = _.data[_.pos + 1] as u64;
            advance = 2;
        } else if (ai == 25) {
            if (_.data.len - _.pos < 3) return CborHeader.invalid();
            arg = cblReadBe16(_.data, _.pos + 1) as u64;
            advance = 3;
        } else if (ai == 26) {
            if (_.data.len - _.pos < 5) return CborHeader.invalid();
            arg = cblReadBe32(_.data, _.pos + 1) as u64;
            advance = 5;
        } else if (ai == 27) {
            if (_.data.len - _.pos < 9) return CborHeader.invalid();
            arg = cblReadBe64(_.data, _.pos + 1);
            advance = 9;
        } else if (ai == 31) {
            if (major < 2 || major > 5) return CborHeader.invalid();
            is_indef = true;
        } else {
            return CborHeader.invalid();
        }

        _.pos += advance;
        const max_i64: u64 = cblMaxI64AsU64();

        if (major == 0) {
            let iv: i64 = 0;
            if (arg <= max_i64) iv = arg as i64;
            return CborHeader{
                kind: CborHeaderKind.Positive,
                u64_val: arg,
                i64_val: iv,
                f64_val: 0.0,
                bool_val: false,
                len: 0,
            };
        }
        if (major == 1) {
            let iv: i64 = 0;
            if (arg <= max_i64) {
                iv = (-1 as i64) - (arg as i64);
            }
            return CborHeader{
                kind: CborHeaderKind.Negative,
                u64_val: arg,
                i64_val: iv,
                f64_val: 0.0,
                bool_val: false,
                len: 0,
            };
        }
        if (major == 2) {
            let l: i64 = -1;
            if (!is_indef) l = arg as i64;
            return CborHeader{
                kind: CborHeaderKind.Bytes,
                u64_val: arg,
                i64_val: 0,
                f64_val: 0.0,
                bool_val: false,
                len: l,
            };
        }
        if (major == 3) {
            let l: i64 = -1;
            if (!is_indef) l = arg as i64;
            return CborHeader{
                kind: CborHeaderKind.Text,
                u64_val: arg,
                i64_val: 0,
                f64_val: 0.0,
                bool_val: false,
                len: l,
            };
        }
        if (major == 4) {
            let l: i64 = -1;
            if (!is_indef) l = arg as i64;
            return CborHeader{
                kind: CborHeaderKind.Array,
                u64_val: arg,
                i64_val: 0,
                f64_val: 0.0,
                bool_val: false,
                len: l,
            };
        }
        if (major == 5) {
            let l: i64 = -1;
            if (!is_indef) l = arg as i64;
            return CborHeader{
                kind: CborHeaderKind.Map,
                u64_val: arg,
                i64_val: 0,
                f64_val: 0.0,
                bool_val: false,
                len: l,
            };
        }
        // major == 6 (Tag)
        return CborHeader{
            kind: CborHeaderKind.Tag,
            u64_val: arg,
            i64_val: 0,
            f64_val: 0.0,
            bool_val: false,
            len: 0,
        };
    }
}

/// Zero-heap RFC 8949 CBOR encoder writing directly into a caller-supplied `[]u8` buffer.
pub struct CborEncoder {
    buf: []u8,
    pos: usize,

    static fn new(buf: []u8): CborEncoder {
        return CborEncoder{
            buf: buf,
            pos: 0,
        };
    }

    fn written(): usize {
        return _.pos;
    }

    fn remaining(): usize {
        return _.buf.len - _.pos;
    }

    fn slice(): []const u8 {
        return _.buf[0.._.pos];
    }

    fn pushPositive(*_, val: u64): bool {
        const need = cblArgSize(val);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 0, val);
        return true;
    }

    fn pushNegativeRaw(*_, raw: u64): bool {
        const need = cblArgSize(raw);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 1, raw);
        return true;
    }

    fn pushNegative(*_, val: i64): bool {
        if (val >= 0) return false;
        const raw: u64 = (-(val + 1)) as u64;
        return _.pushNegativeRaw(raw);
    }

    fn pushBytesHeader(*_, len: i64): bool {
        if (len < 0) {
            if (_.buf.len - _.pos < 1) return false;
            _.buf[_.pos] = 0x5F;
            _.pos += 1;
            return true;
        }
        const ulen: u64 = len as u64;
        const need = cblArgSize(ulen);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 2, ulen);
        return true;
    }

    fn pushBytes(*_, data: []const u8): bool {
        const ulen: u64 = data.len as u64;
        const need = cblArgSize(ulen) + data.len;
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 2, ulen);
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.pos] = data[i];
            _.pos += 1;
            i += 1;
        }
        return true;
    }

    fn pushTextHeader(*_, len: i64): bool {
        if (len < 0) {
            if (_.buf.len - _.pos < 1) return false;
            _.buf[_.pos] = 0x7F;
            _.pos += 1;
            return true;
        }
        const ulen: u64 = len as u64;
        const need = cblArgSize(ulen);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 3, ulen);
        return true;
    }

    fn pushText(*_, text: string): bool {
        const ulen: u64 = text.len as u64;
        const need = cblArgSize(ulen) + text.len;
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 3, ulen);
        let i: usize = 0;
        while (i < text.len) {
            _.buf[_.pos] = text[i];
            _.pos += 1;
            i += 1;
        }
        return true;
    }

    fn pushArray(*_, len: i64): bool {
        if (len < 0) {
            if (_.buf.len - _.pos < 1) return false;
            _.buf[_.pos] = 0x9F;
            _.pos += 1;
            return true;
        }
        const ulen: u64 = len as u64;
        const need = cblArgSize(ulen);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 4, ulen);
        return true;
    }

    fn pushMap(*_, len: i64): bool {
        if (len < 0) {
            if (_.buf.len - _.pos < 1) return false;
            _.buf[_.pos] = 0xBF;
            _.pos += 1;
            return true;
        }
        const ulen: u64 = len as u64;
        const need = cblArgSize(ulen);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 5, ulen);
        return true;
    }

    fn pushTag(*_, tag: u64): bool {
        const need = cblArgSize(tag);
        if (_.buf.len - _.pos < need) return false;
        _.pos = cblWriteHead(_.buf, _.pos, 6, tag);
        return true;
    }

    fn pushBool(*_, val: bool): bool {
        if (_.buf.len - _.pos < 1) return false;
        if (val) {
            _.buf[_.pos] = 0xF5;
        } else {
            _.buf[_.pos] = 0xF4;
        }
        _.pos += 1;
        return true;
    }

    fn pushNull(*_): bool {
        if (_.buf.len - _.pos < 1) return false;
        _.buf[_.pos] = 0xF6;
        _.pos += 1;
        return true;
    }

    fn pushUndefined(*_): bool {
        if (_.buf.len - _.pos < 1) return false;
        _.buf[_.pos] = 0xF7;
        _.pos += 1;
        return true;
    }

    fn pushFloat64(*_, val: f64): bool {
        if (_.buf.len - _.pos < 9) return false;
        const bits = @as(u64, @bitCast(val));
        _.buf[_.pos] = 0xFB;
        _.buf[_.pos + 1] = ((bits >> 56) & 0xFF) as u8;
        _.buf[_.pos + 2] = ((bits >> 48) & 0xFF) as u8;
        _.buf[_.pos + 3] = ((bits >> 40) & 0xFF) as u8;
        _.buf[_.pos + 4] = ((bits >> 32) & 0xFF) as u8;
        _.buf[_.pos + 5] = ((bits >> 24) & 0xFF) as u8;
        _.buf[_.pos + 6] = ((bits >> 16) & 0xFF) as u8;
        _.buf[_.pos + 7] = ((bits >> 8) & 0xFF) as u8;
        _.buf[_.pos + 8] = (bits & 0xFF) as u8;
        _.pos += 9;
        return true;
    }

    fn pushBreak(*_): bool {
        if (_.buf.len - _.pos < 1) return false;
        _.buf[_.pos] = 0xFF;
        _.pos += 1;
        return true;
    }
}

// ============================================================================
// 1:1 Rust ciborium-ll Wire Types: Major, Minor, Title, Header, Error
// ============================================================================

/// Internal conversion error when converting a wire `Title` into a semantic `Header`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct InvalidError {}

/// I/O error variants for `Read` and `Write` trait implementations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IoError {
    /// Input ended before the requested number of bytes could be read.
    UnexpectedEof,
    /// Output buffer had insufficient space to write the requested bytes.
    WriteZero,
    /// Decoded text segment contained an invalid UTF-8 byte sequence.
    InvalidUtf8,
    /// Scratch buffer was too small to make progress.
    BufferTooSmall,
}

/// An error that occurred while decoding a CBOR stream (`ciborium_ll::Error`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Error {
    /// An error occurred while reading bytes from the underlying reader.
    Io(IoError),
    /// An error occurred while parsing bytes; contains the stream byte offset.
    Syntax(usize),
}

/// CBOR 3-bit major type (`0..=7`) encoded in the upper bits of the prefix byte.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Major {
    /// Major type 0: unsigned positive integer.
    Positive,
    /// Major type 1: negative integer (`-1 - n`).
    Negative,
    /// Major type 2: byte string.
    Bytes,
    /// Major type 3: UTF-8 text string.
    Text,
    /// Major type 4: array of data items.
    Array,
    /// Major type 5: map of key-value data item pairs.
    Map,
    /// Major type 6: semantic tag.
    Tag,
    /// Major type 7: floating-point numbers, simple values, and break stop code.
    Other,
}

/// Returns the 3-bit wire code (`0..=7`) for a CBOR `Major` type.
pub fn majorCode(major: Major): u8 {
    match (major) {
        Major.Positive => return 0,
        Major.Negative => return 1,
        Major.Bytes => return 2,
        Major.Text => return 3,
        Major.Array => return 4,
        Major.Map => return 5,
        Major.Tag => return 6,
        Major.Other => return 7,
    }
}

/// Decodes a 3-bit wire code (`0..=7`) into a `Major` type.
pub fn majorFromCode(code: u8): Major {
    if (code == 0) return Major.Positive;
    if (code == 1) return Major.Negative;
    if (code == 2) return Major.Bytes;
    if (code == 3) return Major.Text;
    if (code == 4) return Major.Array;
    if (code == 5) return Major.Map;
    if (code == 6) return Major.Tag;
    return Major.Other;
}

/// CBOR 5-bit minor additional information and its big-endian affix payload.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Minor {
    /// Inline 5-bit value (`0..=23`) with zero affix bytes.
    This(u8),
    /// Additional info `24`: 1-byte unsigned argument affix.
    Next1([1]u8),
    /// Additional info `25`: 2-byte big-endian affix.
    Next2([2]u8),
    /// Additional info `26`: 4-byte big-endian affix.
    Next4([4]u8),
    /// Additional info `27`: 8-byte big-endian affix.
    Next8([8]u8),
    /// Additional info `31`: indefinite-length marker or break stop code.
    More,
}

/// Returns the number of affix bytes following the prefix byte for a `Minor` value.
pub fn minorAffixLen(minor: Minor): usize {
    match (minor) {
        Minor.This(_) => return 0,
        Minor.Next1(_) => return 1,
        Minor.Next2(_) => return 2,
        Minor.Next4(_) => return 4,
        Minor.Next8(_) => return 8,
        Minor.More => return 0,
    }
}

/// Returns the 5-bit minor code (`0..=31`) written into the low bits of the prefix byte.
pub fn minorPrefixBits(minor: Minor): u8 {
    match (minor) {
        Minor.This(x) => return x,
        Minor.Next1(_) => return 24,
        Minor.Next2(_) => return 25,
        Minor.Next4(_) => return 26,
        Minor.Next8(_) => return 27,
        Minor.More => return 31,
    }
}

/// Decodes the unsigned integer argument carried by a `Minor` value, or `null` for `Minor.More`.
pub fn minorToU64(minor: Minor): u64? {
    match (minor) {
        Minor.This(x) => return x as u64,
        Minor.Next1(a) => return a[0] as u64,
        Minor.Next2(a) => return ((a[0] as u64) << 8) | (a[1] as u64),
        Minor.Next4(a) => return ((a[0] as u64) << 24) | ((a[1] as u64) << 16) | ((a[2] as u64) << 8) | (a[3] as u64),
        Minor.Next8(a) => {
            const hi: u64 = ((a[0] as u64) << 24) | ((a[1] as u64) << 16) | ((a[2] as u64) << 8) | (a[3] as u64);
            const lo: u64 = ((a[4] as u64) << 24) | ((a[5] as u64) << 16) | ((a[6] as u64) << 8) | (a[7] as u64);
            return (hi << 32) | lo;
        }
        Minor.More => return null,
    }
}

/// Encodes a `u64` argument into the shortest canonical `Minor` representation.
pub fn minorFromU64(val: u64): Minor {
    if (val <= 23) {
        return Minor.This(val as u8);
    }
    if (val <= 0xFF) {
        return Minor.Next1([val as u8]);
    }
    if (val <= 0xFFFF) {
        return Minor.Next2([((val >> 8) & 0xFF) as u8, (val & 0xFF) as u8]);
    }
    if (val <= 0xFFFFFFFF) {
        return Minor.Next4([
            ((val >> 24) & 0xFF) as u8,
            ((val >> 16) & 0xFF) as u8,
            ((val >> 8) & 0xFF) as u8,
            (val & 0xFF) as u8,
        ]);
    }
    return Minor.Next8([
        ((val >> 56) & 0xFF) as u8,
        ((val >> 48) & 0xFF) as u8,
        ((val >> 40) & 0xFF) as u8,
        ((val >> 32) & 0xFF) as u8,
        ((val >> 24) & 0xFF) as u8,
        ((val >> 16) & 0xFF) as u8,
        ((val >> 8) & 0xFF) as u8,
        (val & 0xFF) as u8,
    ]);
}

/// Raw wire-level CBOR header pair `(Major, Minor)` (`ciborium_ll::Title`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Title {
    /// 3-bit major type.
    pub major: Major,
    /// 5-bit minor type and big-endian affix bytes.
    pub minor: Minor,

    /// Constructs a new `Title` from `(major, minor)`.
    pub static fn new(major: Major, minor: Minor): Title {
        return Title { major: major, minor: minor };
    }

    /// Returns the 1-byte wire prefix `(major << 5) | minor_bits`.
    pub fn prefixByte(): u8 {
        return (majorCode(_.major) << 5) | minorPrefixBits(_.minor);
    }

    /// Returns the total encoded wire length of this title (`1 + affix_len`).
    pub fn encodedLen(): usize {
        return 1 + minorAffixLen(_.minor);
    }

    /// Converts a semantic `Header` into its canonical wire `Title` (`From<Header> for Title`).
    ///
    /// Floating-point values are serialized using RFC 8949 preferred shortest-width
    /// encoding: `f16` if exact, else `f32` if exact, else `f64`.
    pub static fn fromHeader(header: Header): Title {
        match (header) {
            Header.Positive(x) => return Title.new(Major.Positive, minorFromU64(x)),
            Header.Negative(x) => return Title.new(Major.Negative, minorFromU64(x)),
            Header.Bytes(opt_len) => {
                if (l := opt_len) {
                    return Title.new(Major.Bytes, minorFromU64(l as u64));
                }
                return Title.new(Major.Bytes, Minor.More);
            }
            Header.Text(opt_len) => {
                if (l := opt_len) {
                    return Title.new(Major.Text, minorFromU64(l as u64));
                }
                return Title.new(Major.Text, Minor.More);
            }
            Header.Array(opt_len) => {
                if (l := opt_len) {
                    return Title.new(Major.Array, minorFromU64(l as u64));
                }
                return Title.new(Major.Array, Minor.More);
            }
            Header.Map(opt_len) => {
                if (l := opt_len) {
                    return Title.new(Major.Map, minorFromU64(l as u64));
                }
                return Title.new(Major.Map, Minor.More);
            }
            Header.Tag(x) => return Title.new(Major.Tag, minorFromU64(x)),
            Header.Break => return Title.new(Major.Other, Minor.More),
            Header.Simple(x) => {
                if (x <= 23) {
                    return Title.new(Major.Other, Minor.This(x));
                }
                return Title.new(Major.Other, Minor.Next1([x]));
            }
            Header.Float(n64) => {
                const n64_bits: u64 = @as(u64, @bitCast(n64));
                const n16_bits: u16 = cblEncodeHalf(n64);
                const back16: f64 = cblDecodeHalf(n16_bits);
                const back16_bits: u64 = @as(u64, @bitCast(back16));
                if (back16_bits == n64_bits || (n64 != n64 && back16 != back16)) {
                    return Title.new(Major.Other, Minor.Next2([
                        ((n16_bits >> 8) & 0xFF) as u8,
                        (n16_bits & 0xFF) as u8,
                    ]));
                }
                const n32: f32 = n64 as f32;
                const back32: f64 = n32 as f64;
                if (@as(u64, @bitCast(back32)) == n64_bits) {
                    const b32: u32 = @as(u32, @bitCast(n32));
                    return Title.new(Major.Other, Minor.Next4([
                        ((b32 >> 24) & 0xFF) as u8,
                        ((b32 >> 16) & 0xFF) as u8,
                        ((b32 >> 8) & 0xFF) as u8,
                        (b32 & 0xFF) as u8,
                    ]));
                }
                return Title.new(Major.Other, Minor.Next8([
                    ((n64_bits >> 56) & 0xFF) as u8,
                    ((n64_bits >> 48) & 0xFF) as u8,
                    ((n64_bits >> 40) & 0xFF) as u8,
                    ((n64_bits >> 32) & 0xFF) as u8,
                    ((n64_bits >> 24) & 0xFF) as u8,
                    ((n64_bits >> 16) & 0xFF) as u8,
                    ((n64_bits >> 8) & 0xFF) as u8,
                    (n64_bits & 0xFF) as u8,
                ]));
            }
        }
    }

    /// Attempts to convert this wire `Title` into a semantic `Header` (`TryFrom<Title> for Header`).
    pub fn toHeader(): Header? {
        match (_.major) {
            Major.Positive => {
                if (v := minorToU64(_.minor)) {
                    return Header.Positive(v);
                }
                return null;
            }
            Major.Negative => {
                if (v := minorToU64(_.minor)) {
                    return Header.Negative(v);
                }
                return null;
            }
            Major.Bytes => {
                if (v := minorToU64(_.minor)) {
                    return Header.Bytes(v as usize);
                }
                return Header.Bytes(null);
            }
            Major.Text => {
                if (v := minorToU64(_.minor)) {
                    return Header.Text(v as usize);
                }
                return Header.Text(null);
            }
            Major.Array => {
                if (v := minorToU64(_.minor)) {
                    return Header.Array(v as usize);
                }
                return Header.Array(null);
            }
            Major.Map => {
                if (v := minorToU64(_.minor)) {
                    return Header.Map(v as usize);
                }
                return Header.Map(null);
            }
            Major.Tag => {
                if (v := minorToU64(_.minor)) {
                    return Header.Tag(v);
                }
                return null;
            }
            Major.Other => {
                match (_.minor) {
                    Minor.More => return Header.Break,
                    Minor.This(x) => return Header.Simple(x),
                    Minor.Next1(a) => return Header.Simple(a[0]),
                    Minor.Next2(a) => {
                        const bits: u16 = ((a[0] as u16) << 8) | (a[1] as u16);
                        return Header.Float(cblDecodeHalf(bits));
                    }
                    Minor.Next4(a) => {
                        const bits: u32 = ((a[0] as u32) << 24) | ((a[1] as u32) << 16) | ((a[2] as u32) << 8) | (a[3] as u32);
                        const f32v: f32 = @as(f32, @bitCast(bits));
                        return Header.Float(f32v as f64);
                    }
                    Minor.Next8(a) => {
                        const hi: u64 = ((a[0] as u64) << 24) | ((a[1] as u64) << 16) | ((a[2] as u64) << 8) | (a[3] as u64);
                        const lo: u64 = ((a[4] as u64) << 24) | ((a[5] as u64) << 16) | ((a[6] as u64) << 8) | (a[7] as u64);
                        return Header.Float(@as(f64, @bitCast((hi << 32) | lo)));
                    }
                }
            }
        }
    }
}

/// A semantic representation of a CBOR item header (`ciborium_ll::Header`).
///
/// Represents all valid RFC 8949 CBOR item headers without owning the item body.
/// For `Bytes` and `Text` items, use `Decoder.bytes()` and `Decoder.text()` to
/// stream definite or indefinite-length segmented payloads.
@[Copy, Clone, PartialEq, Debug]
pub enum Header {
    /// A positive integer (major type 0).
    Positive(u64),
    /// A negative integer (major type 1); value is bit-inverted (`val as i128 ^ -1`).
    Negative(u64),
    /// An IEEE 754 floating-point value (major type 7, minor 25/26/27).
    Float(f64),
    /// A CBOR simple value (major type 7, minor `0..=24`).
    Simple(u8),
    /// A semantic tag (major type 6).
    Tag(u64),
    /// The "break" stop code (`0xFF`) terminating indefinite-length items.
    Break,
    /// A byte string header: `Some(len)` for definite length, `null` for indefinite.
    Bytes(usize?),
    /// A UTF-8 text string header: `Some(len)` for definite length, `null` for indefinite.
    Text(usize?),
    /// An array header: `Some(len)` for definite length, `null` for indefinite.
    Array(usize?),
    /// A map header: `Some(len)` for definite length, `null` for indefinite.
    Map(usize?),
}

/// Migrated from Rust `macro_rules! neg!`: builds `Header.Negative((i ^ !0) as u64)` from a signed `i128`.
pub fn negHeader(val: i128): Header {
    const inverted: u64 = (val ^ (-1 as i128)) as u64;
    return Header.Negative(inverted);
}

/// Migrated from Rust `simple!` helper pattern: constructs a `Header.Simple(code)`.
pub fn simpleHeader(code: u8): Header {
    return Header.Simple(code);
}

/// Returns `true` if `header` is `Header.Break`.
pub fn headerIsBreak(header: Header): bool {
    match (header) {
        Header.Break => return true,
        _ => return false,
    }
}

// ============================================================================
// I/O & Segment Parser Traits (ciborium_io::Read/Write + ciborium_ll::seg::Parser)
// ============================================================================

/// Minimal zero-alloc byte reader trait mirroring `ciborium_io::Read`.
pub trait Read {
    /// Reads exact number of bytes to fill `data`, or returns an `IoError`.
    fn readExact(*_, data: []u8): IoError?;
}

/// Minimal zero-alloc byte writer trait mirroring `ciborium_io::Write`.
pub trait Write {
    /// Writes all bytes from `data`, or returns an `IoError`.
    fn writeAll(*_, data: []const u8): IoError?;
    /// Flushes any buffered output.
    fn flush(*_): IoError?;
}

/// A parser for incoming CBOR byte or text segments (`ciborium_ll::seg::Parser`).
pub trait Parser {
    /// Indicates the number of incomplete trailing bytes saved in the parser.
    fn saved(): usize;
    /// Resets any saved parser state for a new segment.
    fn reset(*_);
}

/// Zero-heap slice reader implementing `Read`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceReader {
    /// Underlying input byte slice.
    pub data: []const u8,
    /// Current cursor position within `data`.
    pub pos: usize,

    /// Creates a new `SliceReader` starting at offset 0.
    pub static fn new(data: []const u8): SliceReader {
        return SliceReader { data: data, pos: 0 };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }
}

impl Read for SliceReader {
    pub fn readExact(*_, data: []u8): IoError? {
        if (data.len > _.data.len - _.pos) {
            return IoError.UnexpectedEof;
        }
        let i: usize = 0;
        while (i < data.len) {
            data[i] = _.data[_.pos + i];
            i += 1;
        }
        _.pos += data.len;
        return null;
    }
}

/// Zero-heap slice writer implementing `Write`.
pub struct SliceWriter {
    /// Destination mutable byte buffer.
    pub buf: []u8,
    /// Number of bytes written so far.
    pub pos: usize,

    /// Creates a new `SliceWriter` targeting `buf`.
    pub static fn new(buf: []u8): SliceWriter {
        return SliceWriter { buf: buf, pos: 0 };
    }

    /// Returns the number of bytes written.
    pub fn written(): usize {
        return _.pos;
    }

    /// Returns the slice of bytes written so far.
    pub fn slice(): []const u8 {
        return _.buf[0.._.pos];
    }
}

impl Write for SliceWriter {
    pub fn writeAll(*_, data: []const u8): IoError? {
        if (data.len > _.buf.len - _.pos) {
            return IoError.WriteZero;
        }
        let i: usize = 0;
        while (i < data.len) {
            _.buf[_.pos + i] = data[i];
            i += 1;
        }
        _.pos += data.len;
        return null;
    }

    pub fn flush(*_): IoError? {
        return null;
    }
}

/// A bytes segment parser (`ciborium_ll::seg::Bytes`).
///
/// No transformation is performed and no bytes are saved internally.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct BytesParser {}

impl Parser for BytesParser {
    pub fn saved(): usize {
        return 0;
    }

    pub fn reset(*_) {}
}

/// Result of parsing a chunk via `TextParser`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum TextParseResult {
    /// Valid UTF-8 byte length within the caller's scratch buffer (`buffer[0..len]`).
    Ok(usize),
    /// Invalid UTF-8 sequence encountered.
    Err(IoError),
}

/// A UTF-8 text segment parser (`ciborium_ll::seg::Text`).
///
/// Preserves up to 3 trailing incomplete UTF-8 bytes across chunk boundaries so
/// multi-byte codepoints split across scratch buffer refills decode seamlessly.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TextParser {
    /// Number of trailing bytes currently stored in `buffer` (`0..=3`).
    pub stored: usize,
    /// Scratch storage for trailing incomplete UTF-8 prefix bytes.
    pub buffer: [3]u8,

    /// Creates a fresh `TextParser` with zero stored bytes.
    pub static fn new(): TextParser {
        return TextParser {
            stored: 0,
            buffer: [0, 0, 0],
        };
    }

    /// Prepends any saved bytes into `bytes[0..stored]` and validates UTF-8.
    ///
    /// Returns the valid UTF-8 prefix length, saving up to 3 trailing incomplete
    /// bytes for the next `parseChunk` call.
    pub fn parseChunk(*_, bytes: []u8): TextParseResult {
        if (bytes.len <= _.stored) {
            return TextParseResult.Ok(0);
        }

        // Copy previously saved trailing bytes into the start of `bytes`.
        let k: usize = 0;
        while (k < _.stored) {
            bytes[k] = _.buffer[k];
            k += 1;
        }

        const valid_len: usize = cblUtf8ValidPrefix(bytes);
        if (valid_len == bytes.len) {
            _.stored = 0;
            return TextParseResult.Ok(valid_len);
        }

        const invalid_len: usize = bytes.len - valid_len;
        if (invalid_len > 3) {
            return TextParseResult.Err(IoError.InvalidUtf8);
        }

        let j: usize = 0;
        while (j < invalid_len) {
            _.buffer[j] = bytes[valid_len + j];
            j += 1;
        }
        _.stored = invalid_len;
        return TextParseResult.Ok(valid_len);
    }
}

impl Parser for TextParser {
    pub fn saved(): usize {
        return _.stored;
    }

    pub fn reset(*_) {
        _.stored = 0;
        _.buffer[0] = 0;
        _.buffer[1] = 0;
        _.buffer[2] = 0;
    }
}

// ============================================================================
// High-Parity Decoder, Encoder, Chunk, Segment, Segments (dec.rs / enc.rs / seg.rs)
// ============================================================================

/// Result of pulling a semantic `Header` from a `Decoder`.
@[Copy, Clone, PartialEq, Debug]
pub enum PullHeaderResult {
    /// Successfully decoded header.
    Ok(Header),
    /// Decoding or I/O error.
    Err(Error),
}

/// Result of pulling a wire `Title` from a `Decoder`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum PullTitleResult {
    /// Successfully decoded wire title.
    Ok(Title),
    /// Decoding or I/O error.
    Err(Error),
}

/// A parsed chunk returned from a streaming `Segment` (`Bytes` or UTF-8 `Text`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum Chunk {
    /// Byte slice chunk.
    Bytes([]const u8),
    /// Validated UTF-8 text chunk.
    Text(string),
}

/// A low-level CBOR decoder with single-header pushback and byte-offset tracking (`ciborium_ll::Decoder`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Decoder {
    /// Underlying byte slice reader.
    pub reader: SliceReader,
    /// Current byte offset into the CBOR stream.
    pub stream_offset: usize,
    /// Optional pushed-back wire `Title` buffered for the next `pull()`.
    pub buffered: Title?,

    /// Creates a new `Decoder` reading from `data`.
    pub static fn fromSlice(data: []const u8): Decoder {
        return Decoder {
            reader: SliceReader.new(data),
            stream_offset: 0,
            buffered: null,
        };
    }

    /// Gets the current byte offset into the stream (`Decoder::offset`).
    pub fn offset(): usize {
        return _.stream_offset;
    }

    /// Pushes a raw wire `Title` back into the 1-slot lookahead buffer.
    pub fn pushTitle(*_, item: Title) {
        _.buffered = item;
        _.stream_offset -= item.encodedLen();
    }

    /// Pushes a semantic `Header` back into the lookahead buffer (`Decoder::push`).
    pub fn push(*_, item: Header) {
        _.pushTitle(Title.fromHeader(item));
    }

    /// Pulls the next wire `Title` from either the pushback buffer or the reader.
    pub fn pullTitle(*_): PullTitleResult {
        if (title := _.buffered) {
            _.buffered = null;
            _.stream_offset += title.encodedLen();
            return PullTitleResult.Ok(title);
        }

        let prefix: [1]u8 = [0];
        if (io_err := _.readExact(prefix[0..1])) {
            return PullTitleResult.Err(Error.Io(io_err));
        }

        const major: Major = majorFromCode(prefix[0] >> 5);
        const low: u8 = prefix[0] & 0x1F;

        if (low < 24) {
            return PullTitleResult.Ok(Title.new(major, Minor.This(low)));
        }
        if (low == 24) {
            let b: [1]u8 = [0];
            if (io_err := _.readExact(b[0..1])) {
                return PullTitleResult.Err(Error.Io(io_err));
            }
            return PullTitleResult.Ok(Title.new(major, Minor.Next1(b)));
        }
        if (low == 25) {
            let b: [2]u8 = [0, 0];
            if (io_err := _.readExact(b[0..2])) {
                return PullTitleResult.Err(Error.Io(io_err));
            }
            return PullTitleResult.Ok(Title.new(major, Minor.Next2(b)));
        }
        if (low == 26) {
            let b: [4]u8 = [0, 0, 0, 0];
            if (io_err := _.readExact(b[0..4])) {
                return PullTitleResult.Err(Error.Io(io_err));
            }
            return PullTitleResult.Ok(Title.new(major, Minor.Next4(b)));
        }
        if (low == 27) {
            let b: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
            if (io_err := _.readExact(b[0..8])) {
                return PullTitleResult.Err(Error.Io(io_err));
            }
            return PullTitleResult.Ok(Title.new(major, Minor.Next8(b)));
        }
        if (low == 31) {
            return PullTitleResult.Ok(Title.new(major, Minor.More));
        }
        return PullTitleResult.Err(Error.Syntax(_.stream_offset - 1));
    }

    /// Pulls the next semantic `Header` from the CBOR input stream (`Decoder::pull`).
    pub fn pull(*_): PullHeaderResult {
        const start_offset: usize = _.stream_offset;
        match (_.pullTitle()) {
            PullTitleResult.Err(e) => return PullHeaderResult.Err(e),
            PullTitleResult.Ok(title) => {
                if (hdr := title.toHeader()) {
                    return PullHeaderResult.Ok(hdr);
                }
                return PullHeaderResult.Err(Error.Syntax(start_offset));
            }
        }
    }

    /// Begins streaming a definite or indefinite-length CBOR byte string (`Decoder::bytes`).
    ///
    /// Must be called immediately after pulling `Header.Bytes(len)`.
    pub fn bytes(*_, len: usize?): Segments {
        _.push(Header.Bytes(len));
        return Segments.newBytes(_);
    }

    /// Begins streaming a definite or indefinite-length CBOR UTF-8 text string (`Decoder::text`).
    ///
    /// Must be called immediately after pulling `Header.Text(len)`.
    pub fn text(*_, len: usize?): Segments {
        _.push(Header.Text(len));
        return Segments.newText(_);
    }
}

impl Read for Decoder {
    pub fn readExact(*_, data: []u8): IoError? {
        if (err := _.reader.readExact(data)) {
            return err;
        }
        _.stream_offset += data.len;
        return null;
    }
}

/// Kind of segment stream (`Bytes` or `Text`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SegmentKind {
    /// Raw byte string segment stream.
    Bytes,
    /// UTF-8 text string segment stream.
    Text,
}

/// Result of pulling a chunk from a `Segment`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum PullChunkResult {
    /// A chunk was read (slice length in the caller's scratch buffer).
    Some(usize),
    /// All bytes in this segment have been consumed.
    None,
    /// A syntax or I/O error occurred.
    Err(Error),
}

/// A single CBOR byte or text segment on the wire (`ciborium_ll::Segment`).
pub struct Segment {
    /// Pointer to the parent `Decoder`.
    pub decoder: *Decoder,
    /// Number of unread bytes remaining in this segment on the wire.
    pub unread: usize,
    /// Stream byte offset where this segment's header began.
    pub start_offset: usize,
    /// Whether this segment decodes raw bytes or UTF-8 text.
    pub kind: SegmentKind,
    /// Stateful UTF-8 boundary parser (active when `kind == SegmentKind.Text`).
    pub text_parser: TextParser,

    /// Gets the number of unprocessed bytes remaining in this segment (`Segment::left`).
    pub fn left(): usize {
        if (_.kind == SegmentKind.Text) {
            return _.unread + _.text_parser.saved();
        }
        return _.unread;
    }

    /// Pulls the next parsed chunk into `buffer`, returning the valid byte count (`Segment::pull`).
    ///
    /// For `SegmentKind.Text`, guarantees `buffer[0..n]` is valid UTF-8 and preserves
    /// up to 3 trailing incomplete UTF-8 bytes across calls.
    pub fn pull(*_, buffer: []u8): PullChunkResult {
        const prev: usize = if (_.kind == SegmentKind.Text) _.text_parser.saved() else 0;
        if (_.unread == 0) {
            if (prev == 0) {
                return PullChunkResult.None;
            }
            return PullChunkResult.Err(Error.Syntax(_.start_offset));
        }

        const total_avail: usize = prev + _.unread;
        const size: usize = if (buffer.len < total_avail) buffer.len else total_avail;
        const prefix_len: usize = if (size < prev) size else prev;
        const read_len: usize = size - prefix_len;

        if (read_len > 0) {
            if (io_err := _.decoder.readExact(buffer[prefix_len..size])) {
                return PullChunkResult.Err(Error.Io(io_err));
            }
            _.unread -= read_len;
        }

        if (_.kind == SegmentKind.Bytes) {
            return PullChunkResult.Some(size);
        }

        match (_.text_parser.parseChunk(buffer[0..size])) {
            TextParseResult.Ok(valid_len) => return PullChunkResult.Some(valid_len),
            TextParseResult.Err(_) => return PullChunkResult.Err(Error.Syntax(_.start_offset)),
        }
    }
}

/// Result of pulling the next `Segment` from a `Segments` stream.
pub enum PullSegmentResult {
    /// Next definite-length segment to read.
    Some(Segment),
    /// End of segmented stream reached.
    None,
    /// Syntax or I/O error encountered.
    Err(Error),
}

/// A sequence of CBOR byte or text segments (`ciborium_ll::Segments`).
///
/// Handles both single definite-length items and arbitrarily nested indefinite-length
/// segmented streams terminated by `Header.Break`.
pub struct Segments {
    /// Pointer to the parent `Decoder`.
    pub decoder: *Decoder,
    /// Whether the stream has completed.
    pub finish: bool,
    /// Current indefinite-length nesting depth.
    pub nested: usize,
    /// Whether expecting `Header.Bytes` or `Header.Text` segments.
    pub kind: SegmentKind,

    /// Creates a `Segments` stream for byte strings.
    pub static fn newBytes(decoder: *Decoder): Segments {
        return Segments {
            decoder: decoder,
            finish: false,
            nested: 0,
            kind: SegmentKind.Bytes,
        };
    }

    /// Creates a `Segments` stream for UTF-8 text strings.
    pub static fn newText(decoder: *Decoder): Segments {
        return Segments {
            decoder: decoder,
            finish: false,
            nested: 0,
            kind: SegmentKind.Text,
        };
    }

    /// Gets the next `Segment` in the stream (`Segments::pull`).
    ///
    /// Returns `PullSegmentResult.None` at the conclusion of the stream.
    pub fn pull(*_): PullSegmentResult {
        while (!_.finish) {
            const off: usize = _.decoder.offset();
            match (_.decoder.pull()) {
                PullHeaderResult.Err(e) => return PullSegmentResult.Err(e),
                PullHeaderResult.Ok(hdr) => {
                    match (hdr) {
                        Header.Break => {
                            if (_.nested == 1) {
                                _.finish = true;
                                return PullSegmentResult.None;
                            }
                            if (_.nested > 1) {
                                _.nested -= 1;
                            } else {
                                return PullSegmentResult.Err(Error.Syntax(off));
                            }
                        }
                        Header.Bytes(opt_len) => {
                            if (_.kind != SegmentKind.Bytes) {
                                return PullSegmentResult.Err(Error.Syntax(off));
                            }
                            if (seg_len := opt_len) {
                                _.finish = (_.nested == 0);
                                return PullSegmentResult.Some(Segment {
                                    decoder: _.decoder,
                                    unread: seg_len,
                                    start_offset: off,
                                    kind: SegmentKind.Bytes,
                                    text_parser: TextParser.new(),
                                });
                            }
                            _.nested += 1;
                        }
                        Header.Text(opt_len) => {
                            if (_.kind != SegmentKind.Text) {
                                return PullSegmentResult.Err(Error.Syntax(off));
                            }
                            if (seg_len := opt_len) {
                                _.finish = (_.nested == 0);
                                return PullSegmentResult.Some(Segment {
                                    decoder: _.decoder,
                                    unread: seg_len,
                                    start_offset: off,
                                    kind: SegmentKind.Text,
                                    text_parser: TextParser.new(),
                                });
                            }
                            _.nested += 1;
                        }
                        _ => return PullSegmentResult.Err(Error.Syntax(off)),
                    }
                }
            }
        }
        return PullSegmentResult.None;
    }
}

/// An encoder for serializing CBOR `Header` items and segmented payloads (`ciborium_ll::Encoder`).
pub struct Encoder {
    /// Underlying byte slice writer.
    pub writer: SliceWriter,

    /// Creates a new `Encoder` writing into `buf`.
    pub static fn fromSlice(buf: []u8): Encoder {
        return Encoder {
            writer: SliceWriter.new(buf),
        };
    }

    /// Returns the number of bytes written to the output buffer.
    pub fn written(): usize {
        return _.writer.written();
    }

    /// Returns the encoded output slice written so far.
    pub fn slice(): []const u8 {
        return _.writer.slice();
    }

    /// Pushes a semantic `Header` to the wire using canonical RFC 8949 encoding (`Encoder::push`).
    pub fn push(*_, header: Header): IoError? {
        const title: Title = Title.fromHeader(header);
        const prefix_arr: [1]u8 = [title.prefixByte()];
        if (err := _.writer.writeAll(prefix_arr[0..1])) {
            return err;
        }
        match (title.minor) {
            Minor.This(_) => return null,
            Minor.More => return null,
            Minor.Next1(a) => return _.writer.writeAll(a[0..1]),
            Minor.Next2(a) => return _.writer.writeAll(a[0..2]),
            Minor.Next4(a) => return _.writer.writeAll(a[0..4]),
            Minor.Next8(a) => return _.writer.writeAll(a[0..8]),
        }
    }

    /// Serializes a byte slice as CBOR, optionally segmented into chunks of size `segment` (`Encoder::bytes`).
    ///
    /// If `segment == 0`, it is silently upgraded to `1` per `ciborium-ll` semantics.
    pub fn bytes(*_, value: []const u8, segment: usize?): IoError? {
        let max_seg: usize = value.len;
        if (s := segment) {
            max_seg = s;
        }
        if (max_seg < 1) {
            max_seg = 1;
        }

        if (max_seg >= value.len) {
            if (err := _.push(Header.Bytes(value.len))) return err;
            return _.writer.writeAll(value);
        }

        if (err := _.push(Header.Bytes(null))) return err;
        let offset: usize = 0;
        while (offset < value.len) {
            const rem: usize = value.len - offset;
            const chunk_len: usize = if (rem < max_seg) rem else max_seg;
            if (err := _.push(Header.Bytes(chunk_len))) return err;
            if (err := _.writer.writeAll(value[offset .. offset + chunk_len])) return err;
            offset += chunk_len;
        }
        return _.push(Header.Break);
    }

    /// Serializes a UTF-8 string slice as CBOR, optionally segmented on valid UTF-8 boundaries (`Encoder::text`).
    ///
    /// If `segment < 4`, it is silently upgraded to `4` so every segment can hold at least
    /// one full 4-byte UTF-8 scalar value.
    pub fn text(*_, value: string, segment: usize?): IoError? {
        let max_seg: usize = value.len;
        if (s := segment) {
            max_seg = s;
        }
        if (max_seg < 4) {
            max_seg = 4;
        }

        if (max_seg >= value.len) {
            if (err := _.push(Header.Text(value.len))) return err;
            return _.writer.writeAll(value);
        }

        if (err := _.push(Header.Text(null))) return err;
        let offset: usize = 0;
        while (offset < value.len) {
            const rem: usize = value.len - offset;
            let len: usize = if (rem < max_seg) rem else max_seg;
            // Shrink segment length until it ends on a valid UTF-8 character boundary.
            const valid_len: usize = cblUtf8ValidPrefix(value[offset .. offset + len]);
            if (valid_len > 0) {
                len = valid_len;
            }
            if (err := _.push(Header.Text(len))) return err;
            if (err := _.writer.writeAll(value[offset .. offset + len])) return err;
            offset += len;
        }
        return _.push(Header.Break);
    }
}

impl Write for Encoder {
    pub fn writeAll(*_, data: []const u8): IoError? {
        return _.writer.writeAll(data);
    }

    pub fn flush(*_): IoError? {
        return _.writer.flush();
    }
}
