// Source: crates.io/smallvec (smallvec-1.15.1/src/{lib.rs, specialization.rs, arbitrary.rs})
// Migrated `smallvec!` & `smallvec_inline!` macros, `io::Write`, `serde`, `bincode`,
// `malloc_size_of`, `arbitrary`, and `specialization` feature parity.

import {
    SMALLVEC_U64_CAP,
    SMALLVEC_U8_CAP,
    SMALLVEC_U32_CAP,
    SMALLVEC_I64_CAP,
    SMALLVEC_F64_CAP,
    SizeHint,
} from "./types.cp";

import {
    SmallVecU64,
    SmallVecU8,
} from "./vec_core.cp";

import {
    SmallVecU32,
    SmallVecI64,
    SmallVecI32,
    SmallVecF64,
} from "./vec_numeric.cp";

// ============================================================================
// Migrated Rust `macro_rules! smallvec!` (`smallvec-1.15.1/src/lib.rs:184`)
// ============================================================================

/// Ported from Rust `macro_rules! smallvec!()` (`smallvec-1.15.1/src/lib.rs:187`).
/// Creates an empty `SmallVecU64`.
pub fn smallvecU64Empty(): SmallVecU64 {
    return SmallVecU64.new();
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` (`smallvec-1.15.1/src/lib.rs:190`).
/// Creates a `SmallVecU64` with `n` copies of `elem`.
pub fn smallvecU64Repeat(elem: u64, n: usize): SmallVecU64 {
    return SmallVecU64.fromElem(elem, n);
}

/// Ported from Rust `macro_rules! smallvec![$($x),+]` (`smallvec-1.15.1/src/lib.rs:193`).
/// Creates a `SmallVecU64` from a slice of elements.
pub fn smallvecU64From(items: []const u64): SmallVecU64 {
    return SmallVecU64.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec![a]` (1-element literal builder).
pub fn smallvecU64Of1(a: u64): SmallVecU64 {
    let v = SmallVecU64.new();
    * = v.push(a);
    return v;
}

/// Ported from Rust `macro_rules! smallvec![a, b]` (2-element literal builder).
pub fn smallvecU64Of2(a: u64, b: u64): SmallVecU64 {
    let v = SmallVecU64.new();
    * = v.push(a);
    * = v.push(b);
    return v;
}

/// Ported from Rust `macro_rules! smallvec![a, b, c]` (3-element literal builder).
pub fn smallvecU64Of3(a: u64, b: u64, c: u64): SmallVecU64 {
    let v = SmallVecU64.new();
    * = v.push(a);
    * = v.push(b);
    * = v.push(c);
    return v;
}

/// Ported from Rust `macro_rules! smallvec![a, b, c, d]` (4-element literal builder).
pub fn smallvecU64Of4(a: u64, b: u64, c: u64, d: u64): SmallVecU64 {
    let v = SmallVecU64.new();
    * = v.push(a);
    * = v.push(b);
    * = v.push(c);
    * = v.push(d);
    return v;
}

/// Ported from Rust `macro_rules! smallvec![a..h]` (8-element literal builder).
pub fn smallvecU64Of8(
    a: u64, b: u64, c: u64, d: u64,
    e: u64, f: u64, g: u64, h: u64,
): SmallVecU64 {
    let v = SmallVecU64.new();
    * = v.push(a);
    * = v.push(b);
    * = v.push(c);
    * = v.push(d);
    * = v.push(e);
    * = v.push(f);
    * = v.push(g);
    * = v.push(h);
    return v;
}

/// Ported from Rust `macro_rules! smallvec!()` for `SmallVecU8`.
pub fn smallvecU8Empty(): SmallVecU8 {
    return SmallVecU8.new();
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` for `SmallVecU8`.
pub fn smallvecU8Repeat(elem: u8, n: usize): SmallVecU8 {
    return SmallVecU8.fromElem(elem, n);
}

/// Ported from Rust `macro_rules! smallvec![$($x),+]` for `SmallVecU8`.
pub fn smallvecU8From(items: []const u8): SmallVecU8 {
    return SmallVecU8.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec![a, b, c, d]` for `SmallVecU8`.
pub fn smallvecU8Of4(a: u8, b: u8, c: u8, d: u8): SmallVecU8 {
    let v = SmallVecU8.new();
    * = v.push(a);
    * = v.push(b);
    * = v.push(c);
    * = v.push(d);
    return v;
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` for `SmallVecU32`.
pub fn smallvecU32Repeat(elem: u32, n: usize): SmallVecU32 {
    return SmallVecU32.fromElem(elem, n);
}

/// Ported from Rust `macro_rules! smallvec![$($x),+]` for `SmallVecU32`.
pub fn smallvecU32From(items: []const u32): SmallVecU32 {
    return SmallVecU32.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` for `SmallVecI64`.
pub fn smallvecI64Repeat(elem: i64, n: usize): SmallVecI64 {
    return SmallVecI64.fromElem(elem, n);
}

/// Ported from Rust `macro_rules! smallvec![$($x),+]` for `SmallVecI64`.
pub fn smallvecI64From(items: []const i64): SmallVecI64 {
    return SmallVecI64.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` for `SmallVecI32`.
pub fn smallvecI32Repeat(elem: i32, n: usize): SmallVecI32 {
    return SmallVecI32.fromElem(elem, n);
}

/// Ported from Rust `macro_rules! smallvec![$elem; $n]` for `SmallVecF64`.
pub fn smallvecF64Repeat(elem: f64, n: usize): SmallVecF64 {
    return SmallVecF64.fromElem(elem, n);
}

// ============================================================================
// Migrated Rust `macro_rules! smallvec_inline!` (`smallvec-1.15.1/src/lib.rs:237`)
// ============================================================================

/// Ported from Rust `macro_rules! smallvec_inline![$elem; $n]` (`const_new` feature).
/// Constructs a strictly inline `SmallVecU64` with `n` copies of `elem`.
pub fn smallvecInlineU64Repeat(elem: u64, n: usize): SmallVecU64 {
    const count = if (n <= SMALLVEC_U64_CAP) { n } else { SMALLVEC_U64_CAP };
    return SmallVecU64.fromElem(elem, count);
}

/// Ported from Rust `macro_rules! smallvec_inline![$($x),+]` (`const_new` feature).
/// Constructs a strictly inline `SmallVecU64` from `items`.
pub fn smallvecInlineU64(items: []const u64): SmallVecU64 {
    return SmallVecU64.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec_inline![$elem; $n]` for `SmallVecU8`.
pub fn smallvecInlineU8Repeat(elem: u8, n: usize): SmallVecU8 {
    const count = if (n <= SMALLVEC_U8_CAP) { n } else { SMALLVEC_U8_CAP };
    return SmallVecU8.fromElem(elem, count);
}

/// Ported from Rust `macro_rules! smallvec_inline![$($x),+]` for `SmallVecU8`.
pub fn smallvecInlineU8(items: []const u8): SmallVecU8 {
    return SmallVecU8.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec_inline![$($x),+]` for `SmallVecU32`.
pub fn smallvecInlineU32(items: []const u32): SmallVecU32 {
    return SmallVecU32.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec_inline![$($x),+]` for `SmallVecI64`.
pub fn smallvecInlineI64(items: []const i64): SmallVecI64 {
    return SmallVecI64.fromSlice(items);
}

/// Ported from Rust `macro_rules! smallvec_inline![$($x),+]` for `SmallVecF64`.
pub fn smallvecInlineF64(items: []const f64): SmallVecF64 {
    return SmallVecF64.fromSlice(items);
}

// ============================================================================
// `io::Write` Parity (`#[cfg(feature = "write")]`, `lib.rs:1898`)
// ============================================================================

/// Result of a `SmallVecWrite` operation mirroring `std::io::Result<usize>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct WriteResult {
    pub ok: bool,
    pub written: usize,

    pub static fn success(n: usize): WriteResult {
        return WriteResult { ok: true, written: n };
    }

    pub static fn errFull(): WriteResult {
        return WriteResult { ok: false, written: 0 };
    }
}

/// Byte sink trait mirroring `std::io::Write` for `SmallVec<[u8; _]>`.
pub trait SmallVecWrite {
    /// Writes bytes from `buf` into the vector, returning bytes written.
    fn writeBytes(*_, buf: []const u8): WriteResult;
    /// Writes all bytes from `buf` or fails if insufficient inline capacity.
    fn writeAllBytes(*_, buf: []const u8): bool;
    /// Flushes buffered output (no-op for in-memory `SmallVecU8`).
    fn flushBytes(*_): bool;
}

impl SmallVecWrite for SmallVecU8 {
    pub fn writeBytes(*_, buf: []const u8): WriteResult {
        const avail = SMALLVEC_U8_CAP - _.len();
        const take = if (buf.len <= avail) { buf.len } else { avail };
        let i: usize = 0;
        while (i < take) {
            * = _.push(buf[i]);
            i = i + 1;
        }
        return WriteResult.success(take);
    }

    pub fn writeAllBytes(*_, buf: []const u8): bool {
        return _.extendFromSlice(buf);
    }

    pub fn flushBytes(*_): bool {
        return true;
    }
}

// ============================================================================
// `malloc_size_of` Parity (`#[cfg(feature = "malloc_size_of")]`, `lib.rs:1978`)
// ============================================================================

/// Heap memory accounting trait mirroring `malloc_size_of::MallocShallowSizeOf`
/// and `malloc_size_of::MallocSizeOf`.
pub trait SmallVecMallocSize {
    /// Returns heap bytes owned directly by this vector (`0` when inline).
    fn shallowSizeOf(): usize;
    /// Returns total inline stack footprint in bytes.
    fn inlineFootprintBytes(): usize;
}

impl SmallVecMallocSize for SmallVecU64 {
    pub fn shallowSizeOf(): usize { return 0; }
    pub fn inlineFootprintBytes(): usize { return SMALLVEC_U64_CAP * 8; }
}

impl SmallVecMallocSize for SmallVecU8 {
    pub fn shallowSizeOf(): usize { return 0; }
    pub fn inlineFootprintBytes(): usize { return SMALLVEC_U8_CAP; }
}

impl SmallVecMallocSize for SmallVecU32 {
    pub fn shallowSizeOf(): usize { return 0; }
    pub fn inlineFootprintBytes(): usize { return SMALLVEC_U32_CAP * 4; }
}

impl SmallVecMallocSize for SmallVecI64 {
    pub fn shallowSizeOf(): usize { return 0; }
    pub fn inlineFootprintBytes(): usize { return SMALLVEC_I64_CAP * 8; }
}

// ============================================================================
// `bincode` Binary Codec Parity (`#[cfg(feature = "impl_bincode")]`, `lib.rs:2512`)
// ============================================================================

/// Result of decoding a `SmallVecU8` from a bincode-formatted byte stream.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecodeU8Result {
    pub ok: bool,
    pub value: SmallVecU8,
    pub bytes_read: usize,
}

/// Result of decoding a `SmallVecU64` from a bincode-formatted byte stream.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecodeU64Result {
    pub ok: bool,
    pub value: SmallVecU64,
    pub bytes_read: usize,
}

fn writeU64Le(out: []u8, pos: usize, v: u64): usize {
    if (pos + 8 > out.len) { return 0; }
    out[pos] = (v & 0xFF) as u8;
    out[pos + 1] = ((v >> 8) & 0xFF) as u8;
    out[pos + 2] = ((v >> 16) & 0xFF) as u8;
    out[pos + 3] = ((v >> 24) & 0xFF) as u8;
    out[pos + 4] = ((v >> 32) & 0xFF) as u8;
    out[pos + 5] = ((v >> 40) & 0xFF) as u8;
    out[pos + 6] = ((v >> 48) & 0xFF) as u8;
    out[pos + 7] = ((v >> 56) & 0xFF) as u8;
    return 8;
}

fn readU64Le(buf: []const u8, pos: usize): u64 {
    let v: u64 = 0;
    v = v | (buf[pos] as u64);
    v = v | ((buf[pos + 1] as u64) << 8);
    v = v | ((buf[pos + 2] as u64) << 16);
    v = v | ((buf[pos + 3] as u64) << 24);
    v = v | ((buf[pos + 4] as u64) << 32);
    v = v | ((buf[pos + 5] as u64) << 40);
    v = v | ((buf[pos + 6] as u64) << 48);
    v = v | ((buf[pos + 7] as u64) << 56);
    return v;
}

/// Encodes `vec` as little-endian `u64` length followed by raw bytes.
/// Mirrors `impl Encode for SmallVec<[u8; N]>` (`lib.rs:2587`).
pub fn bincodeEncodeU8(vec: SmallVecU8, out: []u8): usize {
    const need = 8 + vec.len();
    if (out.len < need) { return 0; }
    let pos = writeU64Le(out, 0, vec.len() as u64);
    let i: usize = 0;
    while (i < vec.len()) {
        const b = vec.get(i);
        out[pos + i] = if (b.ok) { b.value } else { 0 };
        i = i + 1;
    }
    return need;
}

/// Decodes a `SmallVecU8` from a bincode-formatted buffer.
/// Mirrors `impl Decode for SmallVec<[u8; N]>` (`lib.rs:2513`).
pub fn bincodeDecodeU8(buf: []const u8): DecodeU8Result {
    let empty = SmallVecU8.new();
    if (buf.len < 8) {
        return DecodeU8Result { ok: false, value: empty, bytes_read: 0 };
    }
    const raw_len = readU64Le(buf, 0);
    if (raw_len > (SMALLVEC_U8_CAP as u64)) {
        return DecodeU8Result { ok: false, value: empty, bytes_read: 0 };
    }
    const n = raw_len as usize;
    if (buf.len < 8 + n) {
        return DecodeU8Result { ok: false, value: empty, bytes_read: 0 };
    }
    let out = SmallVecU8.new();
    let i: usize = 0;
    while (i < n) {
        * = out.push(buf[8 + i]);
        i = i + 1;
    }
    return DecodeU8Result { ok: true, value: out, bytes_read: 8 + n };
}

/// Encodes `vec` as little-endian `u64` length followed by `len` little-endian `u64` words.
/// Mirrors `impl Encode for SmallVec<[u64; N]>`.
pub fn bincodeEncodeU64(vec: SmallVecU64, out: []u8): usize {
    const need = 8 + vec.len() * 8;
    if (out.len < need) { return 0; }
    let pos = writeU64Le(out, 0, vec.len() as u64);
    let i: usize = 0;
    while (i < vec.len()) {
        const item = vec.get(i);
        const w = if (item.ok) { item.value } else { 0 };
        pos = pos + writeU64Le(out, pos, w);
        i = i + 1;
    }
    return need;
}

/// Decodes a `SmallVecU64` from a bincode-formatted buffer.
/// Mirrors `impl Decode for SmallVec<[u64; N]>`.
pub fn bincodeDecodeU64(buf: []const u8): DecodeU64Result {
    let empty = SmallVecU64.new();
    if (buf.len < 8) {
        return DecodeU64Result { ok: false, value: empty, bytes_read: 0 };
    }
    const raw_len = readU64Le(buf, 0);
    if (raw_len > (SMALLVEC_U64_CAP as u64)) {
        return DecodeU64Result { ok: false, value: empty, bytes_read: 0 };
    }
    const n = raw_len as usize;
    const total = 8 + n * 8;
    if (buf.len < total) {
        return DecodeU64Result { ok: false, value: empty, bytes_read: 0 };
    }
    let out = SmallVecU64.new();
    let i: usize = 0;
    while (i < n) {
        const w = readU64Le(buf, 8 + i * 8);
        * = out.push(w);
        i = i + 1;
    }
    return DecodeU64Result { ok: true, value: out, bytes_read: total };
}

// ============================================================================
// `arbitrary` Unstructured Generator Parity (`smallvec-1.15.1/src/arbitrary.rs`)
// ============================================================================

/// Byte-backed unstructured entropy source mirroring `arbitrary::Unstructured<'a>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SmallVecUnstructured {
    pub cursor: usize,
    pub limit: usize,

    pub static fn new(len: usize): SmallVecUnstructured {
        return SmallVecUnstructured { cursor: 0, limit: len };
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.limit) { return 0; }
        return _.limit - _.cursor;
    }

    /// Consumes arbitrary bytes from `entropy` into a `SmallVecU8`.
    /// Mirrors `impl Arbitrary for SmallVec<A>` (`src/arbitrary.rs:8`).
    pub fn arbitraryU8(*_, entropy: []const u8): SmallVecU8 {
        let out = SmallVecU8.new();
        const avail = if (entropy.len < _.limit) { entropy.len } else { _.limit };
        if (_.cursor >= avail) { return out; }
        const raw_count = entropy[_.cursor] as usize;
        _.cursor = _.cursor + 1;
        const max_take = avail - _.cursor;
        let count = if (raw_count < max_take) { raw_count } else { max_take };
        if (count > SMALLVEC_U8_CAP) { count = SMALLVEC_U8_CAP; }
        let i: usize = 0;
        while (i < count) {
            * = out.push(entropy[_.cursor + i]);
            i = i + 1;
        }
        _.cursor = _.cursor + count;
        return out;
    }

    /// Consumes all remaining bytes from `entropy` into a `SmallVecU8`.
    /// Mirrors `Arbitrary::arbitrary_take_rest` (`src/arbitrary.rs:12`).
    pub fn arbitraryTakeRestU8(*_, entropy: []const u8): SmallVecU8 {
        let out = SmallVecU8.new();
        const avail = if (entropy.len < _.limit) { entropy.len } else { _.limit };
        while (_.cursor < avail && !out.isFull()) {
            * = out.push(entropy[_.cursor]);
            _.cursor = _.cursor + 1;
        }
        return out;
    }

    /// Returns the `arbitrary::size_hint` lower bound `(0, None)`.
    pub static fn sizeHint(): SizeHint {
        return SizeHint.unbounded(0);
    }
}

// ============================================================================
// `serde` Sequence Visitor Parity (`#[cfg(feature = "serde")]`, `lib.rs:1917`)
// ============================================================================

/// Sequence visitor descriptor mirroring `struct SmallVecVisitor<A>` (`lib.rs:1946`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallVecVisitor {
    pub expected_elem_size: usize,

    pub static fn new(elem_size: usize): SmallVecVisitor {
        return SmallVecVisitor { expected_elem_size: elem_size };
    }

    /// Mirrors `Visitor::expecting` (`"a sequence"`).
    pub fn expecting(): string {
        return "a sequence";
    }
}

/// Serializes a `SmallVecU64` as a compact JSON array `[1,2,3]` into `out`.
/// Returns number of bytes written, or `0` if `out` is too small.
pub fn serializeU64Json(vec: SmallVecU64, out: []u8): usize {
    if (out.len < 2) { return 0; }
    let pos: usize = 0;
    out[pos] = '[' as u8;
    pos = pos + 1;
    let i: usize = 0;
    while (i < vec.len()) {
        if (i > 0) {
            if (pos >= out.len) { return 0; }
            out[pos] = ',' as u8;
            pos = pos + 1;
        }
        const item = vec.get(i);
        let v = if (item.ok) { item.value } else { 0 };
        let digits: [24]u8 = undefined;
        let dlen: usize = 0;
        if (v == 0) {
            digits[0] = '0' as u8;
            dlen = 1;
        } else {
            while (v > 0 && dlen < 24) {
                digits[dlen] = ('0' as u8) + ((v % 10) as u8);
                v = v / 10;
                dlen = dlen + 1;
            }
        }
        if (pos + dlen >= out.len) { return 0; }
        let k: usize = dlen;
        while (k > 0) {
            k = k - 1;
            out[pos] = digits[k];
            pos = pos + 1;
        }
        i = i + 1;
    }
    if (pos >= out.len) { return 0; }
    out[pos] = ']' as u8;
    return pos + 1;
}

/// Deserializes a compact JSON array of unsigned integers `[1, 2, 3]` into `SmallVecU64`.
pub fn deserializeU64Json(input: string): SmallVecU64 {
    let out = SmallVecU64.new();
    let i: usize = 0;
    while (i < input.len && (input[i] == (' ' as u8) || input[i] == ('[' as u8))) {
        i = i + 1;
    }
    while (i < input.len) {
        const ch = input[i];
        if (ch == (']' as u8)) { break; }
        if (ch >= ('0' as u8) && ch <= ('9' as u8)) {
            let val: u64 = 0;
            while (i < input.len && input[i] >= ('0' as u8) && input[i] <= ('9' as u8)) {
                val = val * 10 + ((input[i] - ('0' as u8)) as u64);
                i = i + 1;
            }
            * = out.push(val);
        } else {
            i = i + 1;
        }
    }
    return out;
}

// ============================================================================
// `ToSmallVec` Convenience Constructors (`lib.rs:2465`)
// ============================================================================

/// Mirrors `ToSmallVec::to_smallvec` for `u64` slices.
pub fn sliceToSmallVecU64(slice: []const u64): SmallVecU64 {
    return SmallVecU64.fromSlice(slice);
}

/// Mirrors `ToSmallVec::to_smallvec` for `u8` slices.
pub fn sliceToSmallVecU8(slice: []const u8): SmallVecU8 {
    return SmallVecU8.fromSlice(slice);
}

/// Mirrors `ToSmallVec::to_smallvec` for `u32` slices.
pub fn sliceToSmallVecU32(slice: []const u32): SmallVecU32 {
    return SmallVecU32.fromSlice(slice);
}

/// Mirrors `ToSmallVec::to_smallvec` for `i64` slices.
pub fn sliceToSmallVecI64(slice: []const i64): SmallVecI64 {
    return SmallVecI64.fromSlice(slice);
}

/// Mirrors `ToSmallVec::to_smallvec` for `f64` slices.
pub fn sliceToSmallVecF64(slice: []const f64): SmallVecF64 {
    return SmallVecF64.fromSlice(slice);
}

/// Mirrors `SpecFrom::spec_from` (`src/specialization.rs:16`) for `u64` slices.
pub fn specFromSliceU64(slice: []const u64): SmallVecU64 {
    return SmallVecU64.fromSlice(slice);
}

/// Mirrors `SpecFrom::spec_from` (`src/specialization.rs:16`) for `u8` slices.
pub fn specFromSliceU8(slice: []const u8): SmallVecU8 {
    return SmallVecU8.fromSlice(slice);
}
