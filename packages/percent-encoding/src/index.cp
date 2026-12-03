// Source: crates.io/percent-encoding (https://github.com/servo/rust-url)
/// @cap/percent-encoding — Pure CP zero-allocation WHATWG URL Standard percent-encoding.
///
/// URLs use special characters to indicate the parts of the request.
/// For example, a `?` question mark marks the end of a path and the start of a query string.
/// In order for that character to exist inside a path, it needs to be encoded differently.
///
/// Percent encoding replaces reserved characters with the `%` escape character
/// followed by a byte value as two hexadecimal digits.
/// For example, an ASCII space is replaced with `%20`.
///
/// When encoding, the set of characters that can (and should, for readability) be left alone
/// depends on the context.
/// The `?` question mark mentioned above is not a separator when used literally
/// inside of a query string, and therefore does not need to be encoded.
/// The `AsciiSet` parameter of `percentEncode`, `percentEncodeIter`, and `utf8PercentEncode`
/// lets callers configure this.
///
/// Clean-room MIT implementation with full 1:1 parity to Rust `percent-encoding` v2.3.2
/// and the WHATWG URL Standard.

// ============================================================================
// Compile-Time Feature Gates (Mirrors Cargo #[cfg(feature = "std" / "alloc")])
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `alloc` feature (`#[cfg(feature = "alloc")]`).
pub const FEATURE_ALLOC: bool = true;

/// Compile-time feature flag mirroring `#![no_std]`.
pub const FEATURE_NO_STD: bool = false;

/// Returns `true` when built with the `std` feature (`#[cfg(feature = "std")]`).
@cfg(FEATURE_STD)
pub fn hasStdSupport(): bool {
    return true;
}

/// Returns `false` when built without the `std` feature (`#[cfg(not(feature = "std"))]`).
@cfg(not(FEATURE_STD))
pub fn hasStdSupport(): bool {
    return false;
}

/// Returns `true` when built with the `alloc` feature (`#[cfg(feature = "alloc")]`).
@cfg(FEATURE_ALLOC)
pub fn hasAllocSupport(): bool {
    return true;
}

/// Returns `false` when built without the `alloc` feature (`#[cfg(not(feature = "alloc"))]`).
@cfg(not(FEATURE_ALLOC))
pub fn hasAllocSupport(): bool {
    return false;
}

// ============================================================================
// Internal Constants & SIMD Lookup Helpers
// ============================================================================

/// 16-lane SIMD byte vector used for accelerated ASCII scanning.
type PeVec16 = @Vector(16, u8);

/// Uppercase hexadecimal digit alphabet for `%XX` encoding.
const PE_HEX_UPPER: string = "0123456789ABCDEF";

/// Number of ASCII byte values (`0x00..=0x7F`).
pub const ASCII_RANGE_LEN: usize = 0x80;

/// Number of bits per bitmask chunk (`8 * size_of::<u32>() = 32`).
pub const BITS_PER_CHUNK: usize = 32;

/// Precomputed 768-byte table mapping every `u8` byte `0x00..=0xFF` to its 3-byte `%XX` string.
const PE_ENC_TABLE: string =
    "%00%01%02%03%04%05%06%07%08%09%0A%0B%0C%0D%0E%0F" ++
    "%10%11%12%13%14%15%16%17%18%19%1A%1B%1C%1D%1E%1F" ++
    "%20%21%22%23%24%25%26%27%28%29%2A%2B%2C%2D%2E%2F" ++
    "%30%31%32%33%34%35%36%37%38%39%3A%3B%3C%3D%3E%3F" ++
    "%40%41%42%43%44%45%46%47%48%49%4A%4B%4C%4D%4E%4F" ++
    "%50%51%52%53%54%55%56%57%58%59%5A%5B%5C%5D%5E%5F" ++
    "%60%61%62%63%64%65%66%67%68%69%6A%6B%6C%6D%6E%6F" ++
    "%70%71%72%73%74%75%76%77%78%79%7A%7B%7C%7D%7E%7F" ++
    "%80%81%82%83%84%85%86%87%88%89%8A%8B%8C%8D%8E%8F" ++
    "%90%91%92%93%94%95%96%97%98%99%9A%9B%9C%9D%9E%9F" ++
    "%A0%A1%A2%A3%A4%A5%A6%A7%A8%A9%AA%AB%AC%AD%AE%AF" ++
    "%B0%B1%B2%B3%B4%B5%B6%B7%B8%B9%BA%BB%BC%BD%BE%BF" ++
    "%C0%C1%C2%C3%C4%C5%C6%C7%C8%C9%CA%CB%CC%CD%CE%CF" ++
    "%D0%D1%D2%D3%D4%D5%D6%D7%D8%D9%DA%DB%DC%DD%DE%DF" ++
    "%E0%E1%E2%E3%E4%E5%E6%E7%E8%E9%EA%EB%EC%ED%EE%EF" ++
    "%F0%F1%F2%F3%F4%F5%F6%F7%F8%F9%FA%FB%FC%FD%FE%FF";

fn peBuildHexLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [255; 256];
    let c: usize = 48;
    while (c <= 57) {
        lut[c] = (c - 48) as u8;
        c += 1;
    }
    c = 65;
    while (c <= 70) {
        lut[c] = (c - 55) as u8;
        c += 1;
    }
    c = 97;
    while (c <= 102) {
        lut[c] = (c - 87) as u8;
        c += 1;
    }
    return lut;
}

const PE_HEX_LUT: [256]u8 = peBuildHexLut();

fn peFindByte(s: string, target: u8, start: usize): usize {
    let i: usize = start;
    const len = s.len;
    const vt: PeVec16 = @splat(target);
    while (i + 16 <= len) {
        const v: PeVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == vt)) {
            let k: usize = 0;
            while (k < 16) {
                if (s[i + k] == target) {
                    return i + k;
                }
                k += 1;
            }
        }
        i += 16;
    }
    while (i < len) {
        if (s[i] == target) {
            return i;
        }
        i += 1;
    }
    return len;
}

fn peFindPctOrPlus(s: string, start: usize): usize {
    let i: usize = start;
    const len = s.len;
    const v_pct: PeVec16 = @splat(0x25 as u8);
    const v_plus: PeVec16 = @splat(0x2B as u8);
    while (i + 16 <= len) {
        const v: PeVec16 = s[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == v_pct) || @reduce(.Or, v == v_plus)) {
            let k: usize = 0;
            while (k < 16) {
                const b = s[i + k];
                if (b == 0x25 || b == 0x2B) {
                    return i + k;
                }
                k += 1;
            }
        }
        i += 16;
    }
    while (i < len) {
        const b = s[i];
        if (b == 0x25 || b == 0x2B) {
            return i;
        }
        i += 1;
    }
    return len;
}

fn peAllowsAllAlnum(set: AsciiSet): bool {
    return (set.bits[1] & (0x03FF0000 as u32)) == 0
        && (set.bits[2] & (0x07FFFFFE as u32)) == 0
        && (set.bits[3] & (0x07FFFFFE as u32)) == 0;
}

fn peSkipSafeAlnumSimd(input: []const u8, start: usize): usize {
    let i: usize = start;
    const len = input.len;
    const v_0: PeVec16 = @splat(48 as u8);
    const v_9: PeVec16 = @splat(57 as u8);
    const v_A: PeVec16 = @splat(65 as u8);
    const v_Z: PeVec16 = @splat(90 as u8);
    const v_a: PeVec16 = @splat(97 as u8);
    const v_z: PeVec16 = @splat(122 as u8);
    const v_one: PeVec16 = @splat(1 as u8);
    const v_zero: PeVec16 = @splat(0 as u8);
    while (i + 16 <= len) {
        const v: PeVec16 = input[i .. i + 16][0..16].*;
        const is_dig = @select(u8, v >= v_0, @select(u8, v <= v_9, v_one, v_zero), v_zero);
        const is_up = @select(u8, v >= v_A, @select(u8, v <= v_Z, v_one, v_zero), v_zero);
        const is_lo = @select(u8, v >= v_a, @select(u8, v <= v_z, v_one, v_zero), v_zero);
        const ok = is_dig | is_up | is_lo;
        if (@reduce(.And, ok != v_zero)) {
            i += 16;
        } else {
            break;
        }
    }
    return i;
}

fn peBitMask(byte: u8): u32 {
    return (1 as u32) << ((byte & 31) as u5);
}

fn peHexUpper(nib: u8): u8 {
    return PE_HEX_UPPER[(nib & 0x0F) as usize];
}

fn peHexVal(ch: u8): u8 {
    return PE_HEX_LUT[ch as usize];
}

// ============================================================================
// Core Traits (Mirrors ops::Add, ops::Not, Iterator, fmt::Display, From)
// ============================================================================

/// Size bounds returned by an iterator's `sizeHint` method (mirrors `Iterator::size_hint`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    /// Lower bound on the remaining length of the iterator.
    pub lower: usize,
    /// Optional upper bound on the remaining length of the iterator.
    pub upper: usize?,
}

/// Set union operator trait (mirrors `core::ops::Add` for `AsciiSet`).
pub trait SetAdd {
    /// Return the union of `self` and `other`.
    fn addSet(other: Self): Self;
}

/// Set complement operator trait (mirrors `core::ops::Not` for `AsciiSet`).
pub trait SetNot {
    /// Return the bitwise complement of `self`.
    fn negate(): Self;
}

/// Iterator yielding string slices (mirrors `core::iter::Iterator<Item = &'a str>`).
pub trait StrIterator {
    /// Advance the iterator and return the next string slice, or `null` when finished.
    fn next(*_): string?;

    /// Return the bounds on the remaining length of the iterator.
    fn sizeHint(): SizeHint;
}

/// Iterator yielding decoded bytes (mirrors `core::iter::Iterator<Item = u8>`).
pub trait ByteIterator {
    /// Advance the iterator and return the next decoded byte, or `null` when finished.
    fn next(*_): u8?;

    /// Return the bounds on the remaining length of the iterator.
    fn sizeHint(): SizeHint;
}

/// Formatting trait writing into a byte buffer (mirrors `core::fmt::Display`).
pub trait DisplayFmt {
    /// Format the value into `out` and return the number of bytes written.
    fn fmtInto(out: []u8): usize;
}

// ============================================================================
// AsciiSet (Mirrors percent_encoding::ascii_set::AsciiSet)
// ============================================================================

/// Represents a set of characters or bytes in the ASCII range (`0x00..=0x7F`).
///
/// This is used in `percentEncode`, `percentEncodeIter`, and `utf8PercentEncode`.
/// This is similar to WHATWG [percent-encode sets](https://url.spec.whatwg.org/#percent-encoded-bytes).
///
/// 128-bit ASCII bitmap for O(1) percent-encode membership lookup.
/// Non-ASCII bytes (`>= 0x80`) are always percent-encoded per WHATWG URL Standard.
///
/// Use `add` (in-place) or `withAdded` (immutable builder) on an existing set
/// such as `CONTROLS` to define a new set.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsciiSet {
    /// Four 32-bit bitmask chunks covering ASCII bytes `0x00..=0x7F`.
    pub bits: [4]u32,

    /// An empty set containing no ASCII bytes (mirrors `AsciiSet::EMPTY`).
    pub static fn empty(): AsciiSet {
        let b: [4]u32 = [0, 0, 0, 0];
        return AsciiSet { bits: b };
    }

    /// Returns `true` if the given ASCII byte is a member of this set.
    ///
    /// Called with UTF-8 bytes rather than code points.
    /// Not used for non-ASCII bytes (`>= 0x80`, which always return `false`).
    pub fn contains(byte: u8): bool {
        if (byte >= 0x80) {
            return false;
        }
        let wi: usize = (byte >> 5) as usize;
        return (_.bits[wi] & peBitMask(byte)) != 0;
    }

    /// Adds an ASCII byte to this set in place (no-op for non-ASCII bytes `>= 0x80`).
    pub fn add(*_, byte: u8) {
        if (byte >= 0x80) {
            return;
        }
        let wi: usize = (byte >> 5) as usize;
        _.bits[wi] = _.bits[wi] | peBitMask(byte);
    }

    /// Removes an ASCII byte from this set in place (no-op for non-ASCII bytes `>= 0x80`).
    pub fn remove(*_, byte: u8) {
        if (byte >= 0x80) {
            return;
        }
        let wi: usize = (byte >> 5) as usize;
        _.bits[wi] = _.bits[wi] & (~peBitMask(byte));
    }

    /// Returns a new `AsciiSet` with `byte` added (mirrors Rust `const fn AsciiSet::add(&self, byte: u8) -> Self`).
    pub fn withAdded(byte: u8): AsciiSet {
        let b: [4]u32 = [_.bits[0], _.bits[1], _.bits[2], _.bits[3]];
        if (byte < 0x80) {
            const wi: usize = (byte >> 5) as usize;
            b[wi] = b[wi] | peBitMask(byte);
        }
        return AsciiSet { bits: b };
    }

    /// Returns a new `AsciiSet` with `byte` removed (mirrors Rust `const fn AsciiSet::remove(&self, byte: u8) -> Self`).
    pub fn withRemoved(byte: u8): AsciiSet {
        let b: [4]u32 = [_.bits[0], _.bits[1], _.bits[2], _.bits[3]];
        if (byte < 0x80) {
            const wi: usize = (byte >> 5) as usize;
            b[wi] = b[wi] & (~peBitMask(byte));
        }
        return AsciiSet { bits: b };
    }

    /// Return the union of two sets (mirrors `AsciiSet::union`).
    pub fn unionWith(other: AsciiSet): AsciiSet {
        let b: [4]u32 = [
            _.bits[0] | other.bits[0],
            _.bits[1] | other.bits[1],
            _.bits[2] | other.bits[2],
            _.bits[3] | other.bits[3]
        ];
        return AsciiSet { bits: b };
    }

    /// Return the negation (complement) of the set (mirrors `AsciiSet::complement`).
    pub fn complement(): AsciiSet {
        let b: [4]u32 = [
            ~_.bits[0],
            ~_.bits[1],
            ~_.bits[2],
            ~_.bits[3]
        ];
        return AsciiSet { bits: b };
    }

    /// Returns `true` if `byte` should be percent-encoded under this set.
    ///
    /// Non-ASCII bytes (`>= 0x80`) always return `true`; ASCII bytes return `_.contains(byte)`.
    pub fn shouldPercentEncode(byte: u8): bool {
        if (byte >= 0x80) {
            return true;
        }
        let wi: usize = (byte >> 5) as usize;
        return (_.bits[wi] & peBitMask(byte)) != 0;
    }
}

impl SetAdd for AsciiSet {
    /// Return the union of two `AsciiSet`s (mirrors `impl ops::Add for AsciiSet`).
    pub fn addSet(other: AsciiSet): AsciiSet {
        return _.unionWith(other);
    }
}

impl SetNot for AsciiSet {
    /// Return the complement of this `AsciiSet` (mirrors `impl ops::Not for AsciiSet`).
    pub fn negate(): AsciiSet {
        return _.complement();
    }
}

// ============================================================================
// Predefined WHATWG & Rust `percent-encoding` Sets
// ============================================================================

fn peBuildControlsSet(): AsciiSet {
    let b: [4]u32 = [
        0xFFFFFFFF as u32,
        0 as u32,
        0 as u32,
        0x80000000 as u32
    ];
    return AsciiSet { bits: b };
}

fn peBuildFragmentSet(): AsciiSet {
    let s = peBuildControlsSet();
    s.add(0x20); // ' '
    s.add(0x22); // '"'
    s.add(0x3C); // '<'
    s.add(0x3E); // '>'
    s.add(0x60); // '`'
    return s;
}

fn peBuildQuerySet(): AsciiSet {
    let s = peBuildControlsSet();
    s.add(0x20); // ' '
    s.add(0x22); // '"'
    s.add(0x23); // '#'
    s.add(0x3C); // '<'
    s.add(0x3E); // '>'
    return s;
}

fn peBuildPathSet(): AsciiSet {
    let s = peBuildFragmentSet();
    s.add(0x23); // '#'
    s.add(0x3F); // '?'
    s.add(0x7B); // '{'
    s.add(0x7D); // '}'
    return s;
}

fn peBuildUserinfoSet(): AsciiSet {
    let s = peBuildPathSet();
    s.add(0x2F); // '/'
    s.add(0x3A); // ':'
    s.add(0x3B); // ';'
    s.add(0x3D); // '='
    s.add(0x40); // '@'
    s.add(0x5B); // '['
    s.add(0x5C); // '\'
    s.add(0x5D); // ']'
    s.add(0x5E); // '^'
    s.add(0x7C); // '|'
    return s;
}

fn peBuildComponentSet(): AsciiSet {
    let s = peBuildUserinfoSet();
    s.add(0x24); // '$'
    s.add(0x25); // '%'
    s.add(0x26); // '&'
    s.add(0x2B); // '+'
    s.add(0x2C); // ','
    return s;
}

fn peBuildNonAlphanumericSet(): AsciiSet {
    let b: [4]u32 = [
        0xFFFFFFFF as u32,
        0xFFFFFFFF as u32,
        0xFFFFFFFF as u32,
        0xFFFFFFFF as u32
    ];
    let s = AsciiSet { bits: b };
    let c: u8 = 48; // '0'..'9'
    while (c <= 57) {
        s.remove(c);
        c = c + 1;
    }
    c = 65; // 'A'..'Z'
    while (c <= 90) {
        s.remove(c);
        c = c + 1;
    }
    c = 97; // 'a'..'z'
    while (c <= 122) {
        s.remove(c);
        c = c + 1;
    }
    return s;
}

const PE_CONTROLS_SET: AsciiSet = peBuildControlsSet();
const PE_FRAGMENT_SET: AsciiSet = peBuildFragmentSet();
const PE_QUERY_SET: AsciiSet = peBuildQuerySet();
const PE_PATH_SET: AsciiSet = peBuildPathSet();
const PE_USERINFO_SET: AsciiSet = peBuildUserinfoSet();
const PE_COMPONENT_SET: AsciiSet = peBuildComponentSet();
const PE_NON_ALNUM_SET: AsciiSet = peBuildNonAlphanumericSet();

/// The set of `0x00` to `0x1F` (C0 controls), and `0x7F` (DEL).
///
/// Note that this includes the newline and tab characters, but not the space `0x20`.
///
/// <https://url.spec.whatwg.org/#c0-control-percent-encode-set>
pub const CONTROLS: AsciiSet = PE_CONTROLS_SET;

/// Everything that is not an ASCII letter or digit.
///
/// This is probably more eager than necessary in any context.
pub const NON_ALPHANUMERIC: AsciiSet = PE_NON_ALNUM_SET;

// ============================================================================
// Migrated Rust `macro_rules! static_assert!` (ascii_set.rs)
// ============================================================================
//
// In Rust `percent-encoding/src/ascii_set.rs`:
// ```rust
// macro_rules! static_assert {
//     ($( $bool: expr, )+) => {
//         fn _static_assert() {
//             $(
//                 let _ = mem::transmute::<[u8; $bool as usize], u8>;
//             )+
//         }
//     }
// }
//
// static_assert! {
//     CONTROLS.contains(0x00),
//     CONTROLS.contains(0x1F),
//     !CONTROLS.contains(0x20),
//     !CONTROLS.contains(0x7E),
//     CONTROLS.contains(0x7F),
// }
// ```

/// Compile-time static assertion helper migrating Rust's `macro_rules! static_assert!`.
///
/// Evaluates `cond` at compile time and triggers `@compileError` if `cond` is `false`.
pub fn staticAssert(cond: bool): bool {
    if (!cond) {
        @compileError("percent-encoding static_assert failed");
    }
    return true;
}

/// Verifies all compile-time invariants of `CONTROLS` (mirrors `static_assert!` in `ascii_set.rs`).
fn verifyControlsStaticAssert(): bool {
    const _a0 = staticAssert(CONTROLS.contains(0x00));
    const _a1 = staticAssert(CONTROLS.contains(0x1F));
    const _a2 = staticAssert(!CONTROLS.contains(0x20));
    const _a3 = staticAssert(!CONTROLS.contains(0x7E));
    const _a4 = staticAssert(CONTROLS.contains(0x7F));
    return _a0 && _a1 && _a2 && _a3 && _a4;
}

/// Compile-time verification witness for `CONTROLS` invariants.
const _PE_CONTROLS_VERIFIED: bool = verifyControlsStaticAssert();

/// WHATWG C0 control percent-encode set: `0x00..=0x1F`, `0x7F`, and all non-ASCII (`>= 0x80`).
pub fn controlsSet(): AsciiSet {
    return PE_CONTROLS_SET;
}

/// WHATWG fragment percent-encode set: controls + `' '`, `'"'`, `'<'`, `'>'`, `` '`' ``.
pub fn fragmentSet(): AsciiSet {
    return PE_FRAGMENT_SET;
}

/// WHATWG query percent-encode set: controls + `' '`, `'"'`, `'#'`, `'<'`, `'>'`.
pub fn querySet(): AsciiSet {
    return PE_QUERY_SET;
}

/// WHATWG path percent-encode set: fragment + `'#'`, `'?'`, `'{'`, `'}'`.
pub fn pathSet(): AsciiSet {
    return PE_PATH_SET;
}

/// WHATWG userinfo percent-encode set: path + `'/'`, `':'`, `';'`, `'='`, `'@'`, `'['`, `'\'`, `']'`, `'^'`, `'|'`.
pub fn userinfoSet(): AsciiSet {
    return PE_USERINFO_SET;
}

/// WHATWG component percent-encode set: userinfo + `'$'`, `'%'`, `'&'`, `'+'`, `','`.
pub fn componentSet(): AsciiSet {
    return PE_COMPONENT_SET;
}

/// Non-alphanumeric percent-encode set: encodes all bytes except ASCII `A-Z`, `a-z`, `0-9`.
pub fn nonAlphanumericSet(): AsciiSet {
    return PE_NON_ALNUM_SET;
}

// ============================================================================
// Single-Byte & Streaming Percent-Encoding (`percentEncodeByte`, `PercentEncode`)
// ============================================================================

/// Return the percent-encoding of the given byte.
///
/// This is unconditional, unlike `percentEncode()` which has an `AsciiSet` parameter.
/// Uses the static 768-byte ASCII lookup table (`%00`..`%FF`).
pub fn percentEncodeByte(byte: u8): string {
    const idx: usize = (byte as usize) * 3;
    return PE_ENC_TABLE[idx .. idx + 3];
}

/// The return type of `percentEncodeIter` and `utf8PercentEncode`
/// (mirrors Rust `percent_encoding::PercentEncode<'a>`).
///
/// - Implements `StrIterator` yielding unchanged slices and `%XX` encoded slices.
/// - Implements `DisplayFmt` for zero-allocation formatting into a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PercentEncode {
    /// Remaining unencoded input bytes.
    pub bytes: []const u8,
    /// Current read offset into `bytes`.
    pub pos: usize,
    /// ASCII percent-encode set controlling which bytes are escaped.
    pub ascii_set: AsciiSet,
}

impl StrIterator for PercentEncode {
    /// Returns the next unchanged ASCII slice or `%XX` encoded byte slice,
    /// or `null` when all input bytes have been consumed.
    pub fn next(*_): string? {
        if (_.pos >= _.bytes.len) {
            return null;
        }
        const first_byte: u8 = _.bytes[_.pos];
        if (_.ascii_set.shouldPercentEncode(first_byte)) {
            _.pos += 1;
            return percentEncodeByte(first_byte);
        }
        const start: usize = _.pos;
        _.pos += 1;
        while (_.pos < _.bytes.len) {
            if (_.ascii_set.shouldPercentEncode(_.bytes[_.pos])) {
                break;
            }
            _.pos += 1;
        }
        return _.bytes[start .. _.pos];
    }

    /// Returns `(0, 0)` if empty, otherwise `(1, remaining_len)`.
    pub fn sizeHint(): SizeHint {
        const rem: usize = _.bytes.len - _.pos;
        if (rem == 0) {
            return SizeHint { lower: 0, upper: 0 };
        }
        return SizeHint { lower: 1, upper: rem };
    }
}

impl DisplayFmt for PercentEncode {
    /// Formats all remaining chunks of this `PercentEncode` iterator into `out`.
    pub fn fmtInto(out: []u8): usize {
        return percentEncode(_.bytes[_.pos .. _.bytes.len], _.ascii_set, out);
    }
}

/// Percent-encode the given bytes with the given set, returning a streaming `PercentEncode` iterator.
///
/// Non-ASCII bytes and bytes in `ascii_set` are encoded.
/// Mirrors Rust `percent_encoding::percent_encode`.
pub fn percentEncodeIter(input: []const u8, ascii_set: AsciiSet): PercentEncode {
    return PercentEncode {
        bytes: input,
        pos: 0,
        ascii_set: ascii_set,
    };
}

/// Percent-encode the UTF-8 encoding of the given string, returning a streaming `PercentEncode` iterator.
///
/// See `percentEncodeIter` regarding the return type.
/// Mirrors Rust `percent_encoding::utf8_percent_encode`.
pub fn utf8PercentEncode(input: string, ascii_set: AsciiSet): PercentEncode {
    return PercentEncode {
        bytes: input,
        pos: 0,
        ascii_set: ascii_set,
    };
}

// ============================================================================
// Streaming Percent-Decoding (`PercentDecode`)
// ============================================================================

/// The return type of `percentDecodeIter` and `percentDecodeStr`
/// (mirrors Rust `percent_encoding::PercentDecode<'a>`).
///
/// Any sequence of `%` followed by two hexadecimal digits is decoded.
/// Implements `ByteIterator` yielding decoded bytes one by one.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PercentDecode {
    /// Input bytes to decode.
    pub bytes: []const u8,
    /// Current read offset into `bytes`.
    pub pos: usize,
}

impl ByteIterator for PercentDecode {
    /// Advance the iterator and return the next decoded byte, or `null` when finished.
    pub fn next(*_): u8? {
        if (_.pos >= _.bytes.len) {
            return null;
        }
        const b: u8 = _.bytes[_.pos];
        _.pos += 1;
        if (b == 0x25 && _.pos + 1 < _.bytes.len) {
            const hi = PE_HEX_LUT[_.bytes[_.pos] as usize];
            const lo = PE_HEX_LUT[_.bytes[_.pos + 1] as usize];
            if (hi != 255 && lo != 255) {
                _.pos += 2;
                return ((hi << 4) | lo) as u8;
            }
        }
        return b;
    }

    /// Returns `((rem + 2) / 3, rem)` matching Rust `PercentDecode::size_hint`.
    pub fn sizeHint(): SizeHint {
        const rem: usize = _.bytes.len - _.pos;
        return SizeHint {
            lower: (rem + 2) / 3,
            upper: rem,
        };
    }
}

/// Percent-decode the given bytes, returning a streaming `PercentDecode` iterator.
///
/// <https://url.spec.whatwg.org/#percent-decode>
///
/// Any sequence of `%` followed by two hexadecimal digits is decoded.
/// Mirrors Rust `percent_encoding::percent_decode`.
pub fn percentDecodeIter(input: []const u8): PercentDecode {
    return PercentDecode {
        bytes: input,
        pos: 0,
    };
}

/// Percent-decode the given string, returning a streaming `PercentDecode` iterator.
///
/// <https://url.spec.whatwg.org/#string-percent-decode>
///
/// See `percentDecodeIter` regarding the return type.
/// Mirrors Rust `percent_encoding::percent_decode_str`.
pub fn percentDecodeStr(input: string): PercentDecode {
    return PercentDecode {
        bytes: input,
        pos: 0,
    };
}

// ============================================================================
// Alloc-Feature Cow & UTF-8 Decoding Helpers (Mirrors #[cfg(feature = "alloc")])
// ============================================================================

/// Zero-copy copy-on-write string result (mirrors `alloc::borrow::Cow<'a, str>`).
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CowStr {
    /// True if the slice was borrowed directly from input without modification.
    pub borrowed: bool,
    /// The resulting UTF-8 slice (either borrowed from input or written into caller buffer).
    pub data: string,
}

/// Zero-copy copy-on-write byte slice result (mirrors `alloc::borrow::Cow<'a, [u8]>`).
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CowBytes {
    /// True if the slice was borrowed directly from input without modification.
    pub borrowed: bool,
    /// The resulting byte slice (either borrowed from input or written into caller buffer).
    pub data: []const u8,
}

/// UTF-8 validation error returned by `decodeUtf8` (mirrors `core::str::Utf8Error`).
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8DecodeError {
    /// Byte index up to which the decoded output is valid UTF-8.
    pub valid_up_to: usize,
    /// Length of the invalid byte sequence, or `0` for unexpected EOF.
    pub error_len: u8,
}

/// Result of `decodeUtf8` carrying either a valid `CowStr` or a `Utf8DecodeError`.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8DecodeResult {
    /// True if decoding produced valid UTF-8.
    pub ok: bool,
    /// Decoded string when `ok == true`.
    pub value: CowStr,
    /// Error details when `ok == false`.
    pub err: Utf8DecodeError,
}

/// Internal UTF-8 validator helper used by `decodeUtf8` and `decodeUtf8Lossy`.
@cfg(FEATURE_ALLOC)
fn peValidateUtf8(data: []const u8): Utf8DecodeError? {
    let i: usize = 0;
    while (i < data.len) {
        const b0 = data[i];
        if (b0 < 0x80) {
            i += 1;
            continue;
        }
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            if ((data[i + 1] & 0xC0) != 0x80) {
                return Utf8DecodeError { valid_up_to: i, error_len: 1 };
            }
            i += 2;
            continue;
        }
        if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 1 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            const b1 = data[i + 1];
            const lo1: u8 = if (b0 == 0xE0) 0xA0 else 0x80;
            const hi1: u8 = if (b0 == 0xED) 0x9F else 0xBF;
            if (b1 < lo1 || b1 > hi1) {
                return Utf8DecodeError { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            if ((data[i + 2] & 0xC0) != 0x80) {
                return Utf8DecodeError { valid_up_to: i, error_len: 2 };
            }
            i += 3;
            continue;
        }
        if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 1 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            const b1 = data[i + 1];
            const lo1: u8 = if (b0 == 0xF0) 0x90 else 0x80;
            const hi1: u8 = if (b0 == 0xF4) 0x8F else 0xBF;
            if (b1 < lo1 || b1 > hi1) {
                return Utf8DecodeError { valid_up_to: i, error_len: 1 };
            }
            if (i + 2 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            if ((data[i + 2] & 0xC0) != 0x80) {
                return Utf8DecodeError { valid_up_to: i, error_len: 2 };
            }
            if (i + 3 >= data.len) {
                return Utf8DecodeError { valid_up_to: i, error_len: 0 };
            }
            if ((data[i + 3] & 0xC0) != 0x80) {
                return Utf8DecodeError { valid_up_to: i, error_len: 3 };
            }
            i += 4;
            continue;
        }
        return Utf8DecodeError { valid_up_to: i, error_len: 1 };
    }
    return null;
}

/// Converts a `PercentEncode` iterator into a `CowStr`, borrowing `input` directly when
/// none of its bytes require percent-encoding (mirrors `impl From<PercentEncode<'a>> for Cow<'a, str>`).
@cfg(FEATURE_ALLOC)
pub fn percentEncodeToCow(iter: PercentEncode, out: []u8): CowStr {
    const slice = iter.bytes[iter.pos .. iter.bytes.len];
    let i: usize = 0;
    while (i < slice.len) {
        if (iter.ascii_set.shouldPercentEncode(slice[i])) {
            const written = percentEncode(slice, iter.ascii_set, out);
            return CowStr { borrowed: false, data: out[0..written] };
        }
        i += 1;
    }
    return CowStr { borrowed: true, data: slice };
}

/// If percent-decoding `iter` differs from the input, writes the decoded bytes into `out`
/// and returns the written length; otherwise returns `null` (mirrors `PercentDecode::if_any`).
@cfg(FEATURE_ALLOC)
pub fn percentDecodeIfAny(iter: PercentDecode, out: []u8): usize? {
    const slice = iter.bytes[iter.pos .. iter.bytes.len];
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == 0x25 && i + 2 < slice.len) {
            const hi = PE_HEX_LUT[slice[i + 1] as usize];
            const lo = PE_HEX_LUT[slice[i + 2] as usize];
            if (hi != 255 && lo != 255) {
                const written = percentDecode(slice, out);
                return written;
            }
        }
        i += 1;
    }
    return null;
}

/// Converts a `PercentDecode` iterator into a `CowBytes`, borrowing `input` directly when
/// it contains no valid `%XX` sequences (mirrors `impl From<PercentDecode<'a>> for Cow<'a, [u8]>`).
@cfg(FEATURE_ALLOC)
pub fn percentDecodeToCow(iter: PercentDecode, out: []u8): CowBytes {
    const slice = iter.bytes[iter.pos .. iter.bytes.len];
    if (written := percentDecodeIfAny(iter, out)) {
        return CowBytes { borrowed: false, data: out[0..written] };
    }
    return CowBytes { borrowed: true, data: slice };
}

/// Decode the result of percent-decoding as strict UTF-8 (mirrors `PercentDecode::decode_utf8`).
///
/// Returns `ok == false` with `Utf8DecodeError` when the percent-decoded bytes are not
/// well-formed UTF-8.
@cfg(FEATURE_ALLOC)
pub fn decodeUtf8(iter: PercentDecode, out: []u8): Utf8DecodeResult {
    const cow = percentDecodeToCow(iter, out);
    if (err := peValidateUtf8(cow.data)) {
        return Utf8DecodeResult {
            ok: false,
            value: CowStr { borrowed: true, data: "" },
            err: err,
        };
    }
    return Utf8DecodeResult {
        ok: true,
        value: CowStr { borrowed: cow.borrowed, data: cow.data },
        err: Utf8DecodeError { valid_up_to: 0, error_len: 0 },
    };
}

/// Decode the result of percent-decoding as UTF-8, lossily (mirrors `PercentDecode::decode_utf8_lossy`).
///
/// Invalid UTF-8 percent-encoded byte sequences are replaced with `U+FFFD` (`0xEF 0xBF 0xBD`),
/// the Unicode replacement character.
@cfg(FEATURE_ALLOC)
pub fn decodeUtf8Lossy(iter: PercentDecode, tmp: []u8, out: []u8): CowStr {
    const cow = percentDecodeToCow(iter, tmp);
    if (peValidateUtf8(cow.data) == null) {
        return CowStr { borrowed: cow.borrowed, data: cow.data };
    }
    let pos: usize = 0;
    let i: usize = 0;
    const data = cow.data;
    while (i < data.len && pos < out.len) {
        const b0 = data[i];
        if (b0 < 0x80) {
            out[pos] = b0;
            pos += 1;
            i += 1;
            continue;
        }
        let valid_len: usize = 0;
        let skip_len: usize = 1;
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 < data.len && (data[i + 1] & 0xC0) == 0x80) {
                valid_len = 2;
            }
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 1 < data.len) {
                const b1 = data[i + 1];
                const lo1: u8 = if (b0 == 0xE0) 0xA0 else 0x80;
                const hi1: u8 = if (b0 == 0xED) 0x9F else 0xBF;
                if (b1 >= lo1 && b1 <= hi1) {
                    if (i + 2 < data.len && (data[i + 2] & 0xC0) == 0x80) {
                        valid_len = 3;
                    } else {
                        skip_len = 2;
                    }
                }
            }
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 1 < data.len) {
                const b1 = data[i + 1];
                const lo1: u8 = if (b0 == 0xF0) 0x90 else 0x80;
                const hi1: u8 = if (b0 == 0xF4) 0x8F else 0xBF;
                if (b1 >= lo1 && b1 <= hi1) {
                    if (i + 2 < data.len && (data[i + 2] & 0xC0) == 0x80) {
                        if (i + 3 < data.len && (data[i + 3] & 0xC0) == 0x80) {
                            valid_len = 4;
                        } else {
                            skip_len = 3;
                        }
                    } else {
                        skip_len = 2;
                    }
                }
            }
        }
        if (valid_len > 0) {
            let k: usize = 0;
            while (k < valid_len && pos < out.len) {
                out[pos] = data[i + k];
                pos += 1;
                k += 1;
            }
            i += valid_len;
        } else {
            if (pos + 3 <= out.len) {
                out[pos] = 0xEF;
                out[pos + 1] = 0xBF;
                out[pos + 2] = 0xBD;
                pos += 3;
            }
            i += skip_len;
        }
    }
    return CowStr { borrowed: false, data: out[0..pos] };
}

// ============================================================================
// High-Performance SIMD Buffer-Oriented API (Preserved Legacy Exports)
// ============================================================================

/// Computes the exact encoded byte length for `input` under `set`.
pub fn percentEncodeLen(input: []const u8, set: AsciiSet): usize {
    let total: usize = 0;
    let i: usize = 0;
    const fast_alnum = peAllowsAllAlnum(set);
    while (i < input.len) {
        if (fast_alnum && i + 16 <= input.len) {
            const next_i = peSkipSafeAlnumSimd(input, i);
            if (next_i > i) {
                total = total + (next_i - i);
                i = next_i;
                if (i >= input.len) {
                    break;
                }
            }
        }
        if (set.shouldPercentEncode(input[i])) {
            total = total + 3;
        } else {
            total = total + 1;
        }
        i = i + 1;
    }
    return total;
}

/// Percent-encodes `input` into `out` using uppercase `%XX` notation.
///
/// Automatically encodes all non-ASCII bytes (`>= 0x80`).
/// Stops safely without overflowing `out` or emitting truncated `%` sequences.
pub fn percentEncode(input: []const u8, set: AsciiSet, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    const fast_alnum = peAllowsAllAlnum(set);
    while (i < input.len && pos < out.len) {
        const seg_start = i;
        while (i < input.len) {
            if (fast_alnum && i + 16 <= input.len) {
                const next_i = peSkipSafeAlnumSimd(input, i);
                if (next_i > i) {
                    i = next_i;
                    if (i >= input.len) {
                        break;
                    }
                }
            }
            if (set.shouldPercentEncode(input[i])) {
                break;
            }
            i = i + 1;
        }
        if (i > seg_start) {
            const seg_len = i - seg_start;
            const avail = out.len - pos;
            const n = if (seg_len < avail) seg_len else avail;
            @memcpy(out[pos .. pos + n], input[seg_start .. seg_start + n]);
            pos = pos + n;
            if (n < seg_len || i >= input.len) {
                break;
            }
        }
        if (pos + 3 > out.len) {
            break;
        }
        const b = input[i];
        out[pos] = 0x25; // '%'
        out[pos + 1] = peHexUpper(b >> 4);
        out[pos + 2] = peHexUpper(b & 0x0F);
        pos = pos + 3;
        i = i + 1;
    }
    return pos;
}

/// Lenient percent-decoding (Rust `percent_decode` parity).
///
/// Valid `%XX` sequences (case-insensitive) are decoded to bytes;
/// malformed or incomplete `%` sequences are preserved verbatim.
pub fn percentDecode(input: string, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < input.len && pos < out.len) {
        const next_pct = peFindByte(input, 0x25, i);
        if (next_pct > i) {
            const seg_len = next_pct - i;
            const avail = out.len - pos;
            const n = if (seg_len < avail) seg_len else avail;
            @memcpy(out[pos .. pos + n], input[i .. i + n]);
            pos = pos + n;
            i = next_pct;
            if (n < seg_len || i >= input.len || pos >= out.len) {
                break;
            }
        }
        if (i + 2 < input.len) {
            const hi = PE_HEX_LUT[input[i + 1] as usize];
            const lo = PE_HEX_LUT[input[i + 2] as usize];
            if (hi != 255 && lo != 255) {
                out[pos] = ((hi << 4) | lo) as u8;
                pos = pos + 1;
                i = i + 3;
                continue;
            }
        }
        out[pos] = 0x25;
        pos = pos + 1;
        i = i + 1;
    }
    return pos;
}

/// Strict percent-decoding.
///
/// Returns the decoded byte length (`>= 0`), or `-1` if any `%` is incomplete,
/// has non-hex digits, or `out` is too small.
pub fn percentDecodeStrict(input: string, out: []u8): i64 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const next_pct = peFindByte(input, 0x25, i);
        if (next_pct > i) {
            const seg_len = next_pct - i;
            if (pos + seg_len > out.len) {
                return -1;
            }
            @memcpy(out[pos .. pos + seg_len], input[i .. next_pct]);
            pos = pos + seg_len;
            i = next_pct;
            if (i >= input.len) {
                break;
            }
        }
        if (i + 2 >= input.len) {
            return -1;
        }
        const hi = PE_HEX_LUT[input[i + 1] as usize];
        const lo = PE_HEX_LUT[input[i + 2] as usize];
        if (hi == 255 || lo == 255) {
            return -1;
        }
        if (pos >= out.len) {
            return -1;
        }
        out[pos] = ((hi << 4) | lo) as u8;
        pos = pos + 1;
        i = i + 3;
    }
    return pos as i64;
}

/// Form `application/x-www-form-urlencoded` compatible decoding.
///
/// Decodes `+` to space (`0x20`) and valid `%XX` sequences to bytes (lenient on malformed `%`).
pub fn percentDecodePlus(input: string, out: []u8): usize {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < input.len && pos < out.len) {
        const next_sp = peFindPctOrPlus(input, i);
        if (next_sp > i) {
            const seg_len = next_sp - i;
            const avail = out.len - pos;
            const n = if (seg_len < avail) seg_len else avail;
            @memcpy(out[pos .. pos + n], input[i .. i + n]);
            pos = pos + n;
            i = next_sp;
            if (n < seg_len || i >= input.len || pos >= out.len) {
                break;
            }
        }
        const b = input[i];
        if (b == 0x2B) { // '+'
            out[pos] = 0x20; // ' '
            pos = pos + 1;
            i = i + 1;
            continue;
        }
        if (i + 2 < input.len) {
            const hi = PE_HEX_LUT[input[i + 1] as usize];
            const lo = PE_HEX_LUT[input[i + 2] as usize];
            if (hi != 255 && lo != 255) {
                out[pos] = ((hi << 4) | lo) as u8;
                pos = pos + 1;
                i = i + 3;
                continue;
            }
        }
        out[pos] = b;
        pos = pos + 1;
        i = i + 1;
    }
    return pos;
}

export {
    FEATURE_STD,
    FEATURE_ALLOC,
    FEATURE_NO_STD,
    hasStdSupport,
    hasAllocSupport,
    ASCII_RANGE_LEN,
    BITS_PER_CHUNK,
    SizeHint,
    SetAdd,
    SetNot,
    StrIterator,
    ByteIterator,
    DisplayFmt,
    AsciiSet,
    CONTROLS,
    NON_ALPHANUMERIC,
    staticAssert,
    controlsSet,
    fragmentSet,
    querySet,
    pathSet,
    userinfoSet,
    componentSet,
    nonAlphanumericSet,
    percentEncodeByte,
    PercentEncode,
    percentEncodeIter,
    utf8PercentEncode,
    PercentDecode,
    percentDecodeIter,
    percentDecodeStr,
    CowStr,
    CowBytes,
    Utf8DecodeError,
    Utf8DecodeResult,
    percentEncodeToCow,
    percentDecodeIfAny,
    percentDecodeToCow,
    decodeUtf8,
    decodeUtf8Lossy,
    percentEncodeLen,
    percentEncode,
    percentDecode,
    percentDecodeStrict,
    percentDecodePlus
};
