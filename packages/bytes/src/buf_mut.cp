// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::buf_mut — `BufMut` trait, `SliceBufMut`, `VecBufMut`, and `DerefBufMut`
// (migrating `deref_forward_bufmut!` macro from `src/buf/buf_mut.rs`).
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/buf/buf_mut.rs`.

import {
    bytesCopySlice,
    fillBytes,
    minUsize,
    encodeU16Be,
    encodeU16Le,
    encodeU16Ne,
    encodeU32Be,
    encodeU32Le,
    encodeU32Ne,
    encodeU64Be,
    encodeU64Le,
    encodeU64Ne,
    encodeU128Be,
    encodeU128Le,
    encodeU128Ne,
    f32ToBits,
    f64ToBits,
} from "./error.cp";
import { UninitSlice } from "./uninit_slice.cp";
import { SliceBuf } from "./buf.cp";

// ============================================================================
// `BufMut` Trait (mirrors `bytes::BufMut`)
// ============================================================================

/// A trait for values that provide sequential write access to bytes and
/// automatically advance an internal cursor.
///
/// A `BufMut` can be thought of as a mutable cursor into a byte buffer. Writing
/// bytes advances the cursor position. Implementations include `SliceBufMut`,
/// `VecBufMut`, `DerefBufMut`, `BytesMut`, `LimitBufMut`, and `ChainBufMut`.
///
/// Mirrors `pub unsafe trait BufMut` from `src/buf/buf_mut.rs`.
pub trait BufMut {
    /// Returns the number of bytes that can be written from the current position
    /// until the end of the buffer is reached.
    pub fn remainingMut(): usize;

    /// Advance the internal cursor of the `BufMut` by `cnt` bytes.
    ///
    /// Mirrors `unsafe fn advance_mut(&mut self, cnt: usize)`.
    pub fn advanceMut(*_, cnt: usize);

    /// Returns true if there is space in `self` for more bytes.
    pub fn hasRemainingMut(): bool;

    /// Returns a mutable `UninitSlice` starting at the current `BufMut` position
    /// and of length between `0` and `remainingMut()`.
    pub fn chunkMut(*_): UninitSlice;

    /// Transfer bytes into `self` from `src` and advance the cursor by the
    /// number of bytes written. Returns `true` on success.
    pub fn putSlice(*_, src: []const u8): bool;

    /// Put `cnt` copies of `val` into `self` and advance the cursor by `cnt`.
    /// Returns `true` on success.
    pub fn putBytes(*_, val: u8, cnt: usize): bool;
}

// ============================================================================
// `SliceBufMut` — Mutable `[]u8` Cursor (mirrors `impl BufMut for &mut [u8]`)
// ============================================================================

/// Mutable byte-slice write cursor mirroring `impl BufMut for &mut [u8]` and
/// `impl BufMut for &mut [MaybeUninit<u8>]`.
///
/// Implements `BufMut` and the complete `put_*` primitive writer suite
/// (`u8`, `i8`, `u16`, `i16`, `u32`, `i32`, `u64`, `i64`, `u128`, `i128`,
/// `uint`, `int`, `f32`, `f64` in BE/LE/NE byte orders).
@[Debug]
pub struct SliceBufMut {
    pub data: []u8,
    pub pos: usize,

    /// Create a new `SliceBufMut` starting at offset 0 of `data`.
    pub static fn new(data: []u8): SliceBufMut {
        return SliceBufMut { data: data, pos: 0 };
    }

    /// Return the number of bytes written so far.
    pub fn writtenLen(): usize {
        return _.pos;
    }

    /// Return a slice of all bytes written so far (`data[0..pos]`).
    pub fn written(): []const u8 {
        return _.data[0.._.pos];
    }

    /// Transfer all remaining bytes from a `SliceBuf` into `self`.
    /// Mirrors `BufMut::put<T: Buf>(&mut self, mut src: T)`.
    pub fn putBuf(*_, src: *SliceBuf): bool {
        const n = src.remaining();
        if (n > _.remainingMut()) { return false; }
        const c = src.chunk();
        if (!_.putSlice(c)) { return false; }
        src.advance(c.len);
        return true;
    }

    /// Writes an unsigned 8 bit integer to `self`.
    pub fn putU8(*_, n: u8): bool {
        if (_.remainingMut() < 1) { return false; }
        _.data[_.pos] = n;
        _.pos += 1;
        return true;
    }

    /// Writes a signed 8 bit integer to `self`.
    pub fn putI8(*_, n: i8): bool {
        const b: u8 = @bitCast(n);
        return _.putU8(b);
    }

    /// Writes an unsigned 16 bit integer to `self` in big-endian byte order.
    pub fn putU16(*_, n: u16): bool {
        if (_.remainingMut() < 2) { return false; }
        encodeU16Be(_.data[_.pos..(_.pos + 2)], n);
        _.pos += 2;
        return true;
    }

    /// Writes an unsigned 16 bit integer to `self` in little-endian byte order.
    pub fn putU16Le(*_, n: u16): bool {
        if (_.remainingMut() < 2) { return false; }
        encodeU16Le(_.data[_.pos..(_.pos + 2)], n);
        _.pos += 2;
        return true;
    }

    /// Writes an unsigned 16 bit integer to `self` in native-endian byte order.
    pub fn putU16Ne(*_, n: u16): bool {
        if (_.remainingMut() < 2) { return false; }
        encodeU16Ne(_.data[_.pos..(_.pos + 2)], n);
        _.pos += 2;
        return true;
    }

    /// Writes a signed 16 bit integer to `self` in big-endian byte order.
    pub fn putI16(*_, n: i16): bool {
        const u: u16 = @bitCast(n);
        return _.putU16(u);
    }

    /// Writes a signed 16 bit integer to `self` in little-endian byte order.
    pub fn putI16Le(*_, n: i16): bool {
        const u: u16 = @bitCast(n);
        return _.putU16Le(u);
    }

    /// Writes a signed 16 bit integer to `self` in native-endian byte order.
    pub fn putI16Ne(*_, n: i16): bool {
        const u: u16 = @bitCast(n);
        return _.putU16Ne(u);
    }

    /// Writes an unsigned 32 bit integer to `self` in big-endian byte order.
    pub fn putU32(*_, n: u32): bool {
        if (_.remainingMut() < 4) { return false; }
        encodeU32Be(_.data[_.pos..(_.pos + 4)], n);
        _.pos += 4;
        return true;
    }

    /// Writes an unsigned 32 bit integer to `self` in little-endian byte order.
    pub fn putU32Le(*_, n: u32): bool {
        if (_.remainingMut() < 4) { return false; }
        encodeU32Le(_.data[_.pos..(_.pos + 4)], n);
        _.pos += 4;
        return true;
    }

    /// Writes an unsigned 32 bit integer to `self` in native-endian byte order.
    pub fn putU32Ne(*_, n: u32): bool {
        if (_.remainingMut() < 4) { return false; }
        encodeU32Ne(_.data[_.pos..(_.pos + 4)], n);
        _.pos += 4;
        return true;
    }

    /// Writes a signed 32 bit integer to `self` in big-endian byte order.
    pub fn putI32(*_, n: i32): bool {
        const u: u32 = @bitCast(n);
        return _.putU32(u);
    }

    /// Writes a signed 32 bit integer to `self` in little-endian byte order.
    pub fn putI32Le(*_, n: i32): bool {
        const u: u32 = @bitCast(n);
        return _.putU32Le(u);
    }

    /// Writes a signed 32 bit integer to `self` in native-endian byte order.
    pub fn putI32Ne(*_, n: i32): bool {
        const u: u32 = @bitCast(n);
        return _.putU32Ne(u);
    }

    /// Writes an unsigned 64 bit integer to `self` in big-endian byte order.
    pub fn putU64(*_, n: u64): bool {
        if (_.remainingMut() < 8) { return false; }
        encodeU64Be(_.data[_.pos..(_.pos + 8)], n);
        _.pos += 8;
        return true;
    }

    /// Writes an unsigned 64 bit integer to `self` in little-endian byte order.
    pub fn putU64Le(*_, n: u64): bool {
        if (_.remainingMut() < 8) { return false; }
        encodeU64Le(_.data[_.pos..(_.pos + 8)], n);
        _.pos += 8;
        return true;
    }

    /// Writes an unsigned 64 bit integer to `self` in native-endian byte order.
    pub fn putU64Ne(*_, n: u64): bool {
        if (_.remainingMut() < 8) { return false; }
        encodeU64Ne(_.data[_.pos..(_.pos + 8)], n);
        _.pos += 8;
        return true;
    }

    /// Writes a signed 64 bit integer to `self` in big-endian byte order.
    pub fn putI64(*_, n: i64): bool {
        const u: u64 = @bitCast(n);
        return _.putU64(u);
    }

    /// Writes a signed 64 bit integer to `self` in little-endian byte order.
    pub fn putI64Le(*_, n: i64): bool {
        const u: u64 = @bitCast(n);
        return _.putU64Le(u);
    }

    /// Writes a signed 64 bit integer to `self` in native-endian byte order.
    pub fn putI64Ne(*_, n: i64): bool {
        const u: u64 = @bitCast(n);
        return _.putU64Ne(u);
    }

    /// Writes an unsigned 128 bit integer to `self` in big-endian byte order.
    pub fn putU128(*_, n: u128): bool {
        if (_.remainingMut() < 16) { return false; }
        encodeU128Be(_.data[_.pos..(_.pos + 16)], n);
        _.pos += 16;
        return true;
    }

    /// Writes an unsigned 128 bit integer to `self` in little-endian byte order.
    pub fn putU128Le(*_, n: u128): bool {
        if (_.remainingMut() < 16) { return false; }
        encodeU128Le(_.data[_.pos..(_.pos + 16)], n);
        _.pos += 16;
        return true;
    }

    /// Writes an unsigned 128 bit integer to `self` in native-endian byte order.
    pub fn putU128Ne(*_, n: u128): bool {
        if (_.remainingMut() < 16) { return false; }
        encodeU128Ne(_.data[_.pos..(_.pos + 16)], n);
        _.pos += 16;
        return true;
    }

    /// Writes a signed 128 bit integer to `self` in big-endian byte order.
    pub fn putI128(*_, n: i128): bool {
        const u: u128 = @bitCast(n);
        return _.putU128(u);
    }

    /// Writes a signed 128 bit integer to `self` in little-endian byte order.
    pub fn putI128Le(*_, n: i128): bool {
        const u: u128 = @bitCast(n);
        return _.putU128Le(u);
    }

    /// Writes a signed 128 bit integer to `self` in native-endian byte order.
    pub fn putI128Ne(*_, n: i128): bool {
        const u: u128 = @bitCast(n);
        return _.putU128Ne(u);
    }

    /// Writes an unsigned `nbytes`-byte integer to `self` in big-endian byte order (`1..=8`).
    pub fn putUint(*_, n: u64, nbytes: usize): bool {
        if (nbytes == 0 || nbytes > 8 || _.remainingMut() < nbytes) { return false; }
        let buf: [8]u8 = undefined;
        encodeU64Be(buf[0..8], n);
        const start = 8 - nbytes;
        return _.putSlice(buf[start..8]);
    }

    /// Writes an unsigned `nbytes`-byte integer to `self` in little-endian byte order (`1..=8`).
    pub fn putUintLe(*_, n: u64, nbytes: usize): bool {
        if (nbytes == 0 || nbytes > 8 || _.remainingMut() < nbytes) { return false; }
        let buf: [8]u8 = undefined;
        encodeU64Le(buf[0..8], n);
        return _.putSlice(buf[0..nbytes]);
    }

    /// Writes an unsigned `nbytes`-byte integer to `self` in native-endian byte order (`1..=8`).
    pub fn putUintNe(*_, n: u64, nbytes: usize): bool {
        return _.putUintLe(n, nbytes);
    }

    /// Writes a signed `nbytes`-byte integer to `self` in big-endian byte order (`1..=8`).
    pub fn putInt(*_, n: i64, nbytes: usize): bool {
        const u: u64 = @bitCast(n);
        return _.putUint(u, nbytes);
    }

    /// Writes a signed `nbytes`-byte integer to `self` in little-endian byte order (`1..=8`).
    pub fn putIntLe(*_, n: i64, nbytes: usize): bool {
        const u: u64 = @bitCast(n);
        return _.putUintLe(u, nbytes);
    }

    /// Writes a signed `nbytes`-byte integer to `self` in native-endian byte order (`1..=8`).
    pub fn putIntNe(*_, n: i64, nbytes: usize): bool {
        const u: u64 = @bitCast(n);
        return _.putUintNe(u, nbytes);
    }

    /// Writes an IEEE-754 single-precision float (`f32`) in big-endian byte order.
    pub fn putF32(*_, n: f32): bool {
        return _.putU32(f32ToBits(n));
    }

    /// Writes an IEEE-754 single-precision float (`f32`) in little-endian byte order.
    pub fn putF32Le(*_, n: f32): bool {
        return _.putU32Le(f32ToBits(n));
    }

    /// Writes an IEEE-754 single-precision float (`f32`) in native-endian byte order.
    pub fn putF32Ne(*_, n: f32): bool {
        return _.putU32Ne(f32ToBits(n));
    }

    /// Writes an IEEE-754 double-precision float (`f64`) in big-endian byte order.
    pub fn putF64(*_, n: f64): bool {
        return _.putU64(f64ToBits(n));
    }

    /// Writes an IEEE-754 double-precision float (`f64`) in little-endian byte order.
    pub fn putF64Le(*_, n: f64): bool {
        return _.putU64Le(f64ToBits(n));
    }

    /// Writes an IEEE-754 double-precision float (`f64`) in native-endian byte order.
    pub fn putF64Ne(*_, n: f64): bool {
        return _.putU64Ne(f64ToBits(n));
    }
}

impl BufMut for SliceBufMut {
    pub fn remainingMut(): usize {
        if (_.pos >= _.data.len) { return 0; }
        return _.data.len - _.pos;
    }

    pub fn advanceMut(*_, cnt: usize) {
        const rem = _.remainingMut();
        _.pos += minUsize(cnt, rem);
    }

    pub fn hasRemainingMut(): bool {
        return _.pos < _.data.len;
    }

    pub fn chunkMut(*_): UninitSlice {
        if (_.pos >= _.data.len) {
            return UninitSlice.empty();
        }
        return UninitSlice.new(_.data[_.pos.._.data.len]);
    }

    pub fn putSlice(*_, src: []const u8): bool {
        if (src.len > _.remainingMut()) { return false; }
        bytesCopySlice(_.data[_.pos..(_.pos + src.len)], src, src.len);
        _.pos += src.len;
        return true;
    }

    pub fn putBytes(*_, val: u8, cnt: usize): bool {
        if (cnt > _.remainingMut()) { return false; }
        fillBytes(_.data[_.pos..(_.pos + cnt)], val, cnt);
        _.pos += cnt;
        return true;
    }
}

// ============================================================================
// `VecBufMut` — Fixed-Capacity Vec-Style `BufMut` (mirrors `impl BufMut for Vec<u8>`)
// ============================================================================

/// Default inline capacity for `VecBufMut`.
pub const VEC_BUF_MUT_CAP: usize = 1024;

/// Owned byte-vector `BufMut` mirroring `impl BufMut for Vec<u8>` from `src/buf/buf_mut.rs`.
pub struct VecBufMut {
    pub storage: [1024]u8,
    pub len_used: usize,

    /// Create a new empty `VecBufMut`.
    pub static fn new(): VecBufMut {
        return VecBufMut { storage: undefined, len_used: 0 };
    }

    /// Return the current length of initialized bytes.
    pub fn len(): usize {
        return _.len_used;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.len_used == 0;
    }

    /// Return total capacity.
    pub fn capacity(): usize {
        return VEC_BUF_MUT_CAP;
    }

    /// Reset length to 0 without zeroing storage.
    pub fn clear(*_) {
        _.len_used = 0;
    }

    /// Return the initialized bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.storage[0.._.len_used];
    }

    /// Copy all initialized bytes into `out` and return bytes copied.
    pub fn copyTo(out: []u8): usize {
        const n = minUsize(_.len_used, out.len);
        bytesCopySlice(out, _.storage[0..n], n);
        return n;
    }

    /// Append a `u8`.
    pub fn putU8(*_, n: u8): bool {
        if (_.len_used + 1 > VEC_BUF_MUT_CAP) { return false; }
        _.storage[_.len_used] = n;
        _.len_used += 1;
        return true;
    }

    /// Append a big-endian `u16`.
    pub fn putU16(*_, n: u16): bool {
        if (_.len_used + 2 > VEC_BUF_MUT_CAP) { return false; }
        encodeU16Be(_.storage[_.len_used..(_.len_used + 2)], n);
        _.len_used += 2;
        return true;
    }

    /// Append a little-endian `u16`.
    pub fn putU16Le(*_, n: u16): bool {
        if (_.len_used + 2 > VEC_BUF_MUT_CAP) { return false; }
        encodeU16Le(_.storage[_.len_used..(_.len_used + 2)], n);
        _.len_used += 2;
        return true;
    }

    /// Append a big-endian `u32`.
    pub fn putU32(*_, n: u32): bool {
        if (_.len_used + 4 > VEC_BUF_MUT_CAP) { return false; }
        encodeU32Be(_.storage[_.len_used..(_.len_used + 4)], n);
        _.len_used += 4;
        return true;
    }

    /// Append a little-endian `u32`.
    pub fn putU32Le(*_, n: u32): bool {
        if (_.len_used + 4 > VEC_BUF_MUT_CAP) { return false; }
        encodeU32Le(_.storage[_.len_used..(_.len_used + 4)], n);
        _.len_used += 4;
        return true;
    }

    /// Append a big-endian `u64`.
    pub fn putU64(*_, n: u64): bool {
        if (_.len_used + 8 > VEC_BUF_MUT_CAP) { return false; }
        encodeU64Be(_.storage[_.len_used..(_.len_used + 8)], n);
        _.len_used += 8;
        return true;
    }

    /// Append a little-endian `u64`.
    pub fn putU64Le(*_, n: u64): bool {
        if (_.len_used + 8 > VEC_BUF_MUT_CAP) { return false; }
        encodeU64Le(_.storage[_.len_used..(_.len_used + 8)], n);
        _.len_used += 8;
        return true;
    }
}

impl BufMut for VecBufMut {
    pub fn remainingMut(): usize {
        return VEC_BUF_MUT_CAP - _.len_used;
    }

    pub fn advanceMut(*_, cnt: usize) {
        const rem = _.remainingMut();
        _.len_used += minUsize(cnt, rem);
    }

    pub fn hasRemainingMut(): bool {
        return _.len_used < VEC_BUF_MUT_CAP;
    }

    pub fn chunkMut(*_): UninitSlice {
        return UninitSlice.new(_.storage[_.len_used..VEC_BUF_MUT_CAP]);
    }

    pub fn putSlice(*_, src: []const u8): bool {
        if (src.len > _.remainingMut()) { return false; }
        bytesCopySlice(_.storage[_.len_used..(_.len_used + src.len)], src, src.len);
        _.len_used += src.len;
        return true;
    }

    pub fn putBytes(*_, val: u8, cnt: usize): bool {
        if (cnt > _.remainingMut()) { return false; }
        fillBytes(_.storage[_.len_used..(_.len_used + cnt)], val, cnt);
        _.len_used += cnt;
        return true;
    }
}

// ============================================================================
// `DerefBufMut` — Migrates `deref_forward_bufmut!` macro from `buf_mut.rs`
// (Rust `impl<T: BufMut> BufMut for &mut T` and `impl<T: BufMut> BufMut for Box<T>`)
// ============================================================================

/// Forwarding `BufMut` wrapper migrating Rust's `deref_forward_bufmut!` macro
/// (`unsafe impl BufMut for &mut T` and `unsafe impl BufMut for Box<T>`).
///
/// Forwards every `BufMut` trait method and every `put_*` primitive writer to
/// the wrapped `SliceBufMut` inner cursor.
@[Debug]
pub struct DerefBufMut {
    pub inner: SliceBufMut,

    /// Wrap an inner `SliceBufMut`.
    pub static fn new(inner: SliceBufMut): DerefBufMut {
        return DerefBufMut { inner: inner };
    }

    /// Unwrap and return the inner `SliceBufMut`.
    pub fn intoInner(): SliceBufMut {
        return _.inner;
    }

    pub fn putU8(*_, n: u8): bool { return _.inner.putU8(n); }
    pub fn putI8(*_, n: i8): bool { return _.inner.putI8(n); }
    pub fn putU16(*_, n: u16): bool { return _.inner.putU16(n); }
    pub fn putU16Le(*_, n: u16): bool { return _.inner.putU16Le(n); }
    pub fn putU16Ne(*_, n: u16): bool { return _.inner.putU16Ne(n); }
    pub fn putI16(*_, n: i16): bool { return _.inner.putI16(n); }
    pub fn putI16Le(*_, n: i16): bool { return _.inner.putI16Le(n); }
    pub fn putI16Ne(*_, n: i16): bool { return _.inner.putI16Ne(n); }
    pub fn putU32(*_, n: u32): bool { return _.inner.putU32(n); }
    pub fn putU32Le(*_, n: u32): bool { return _.inner.putU32Le(n); }
    pub fn putU32Ne(*_, n: u32): bool { return _.inner.putU32Ne(n); }
    pub fn putI32(*_, n: i32): bool { return _.inner.putI32(n); }
    pub fn putI32Le(*_, n: i32): bool { return _.inner.putI32Le(n); }
    pub fn putI32Ne(*_, n: i32): bool { return _.inner.putI32Ne(n); }
    pub fn putU64(*_, n: u64): bool { return _.inner.putU64(n); }
    pub fn putU64Le(*_, n: u64): bool { return _.inner.putU64Le(n); }
    pub fn putU64Ne(*_, n: u64): bool { return _.inner.putU64Ne(n); }
    pub fn putI64(*_, n: i64): bool { return _.inner.putI64(n); }
    pub fn putI64Le(*_, n: i64): bool { return _.inner.putI64Le(n); }
    pub fn putI64Ne(*_, n: i64): bool { return _.inner.putI64Ne(n); }
    pub fn putU128(*_, n: u128): bool { return _.inner.putU128(n); }
    pub fn putU128Le(*_, n: u128): bool { return _.inner.putU128Le(n); }
    pub fn putU128Ne(*_, n: u128): bool { return _.inner.putU128Ne(n); }
    pub fn putI128(*_, n: i128): bool { return _.inner.putI128(n); }
    pub fn putI128Le(*_, n: i128): bool { return _.inner.putI128Le(n); }
    pub fn putI128Ne(*_, n: i128): bool { return _.inner.putI128Ne(n); }
    pub fn putUint(*_, n: u64, nbytes: usize): bool { return _.inner.putUint(n, nbytes); }
    pub fn putUintLe(*_, n: u64, nbytes: usize): bool { return _.inner.putUintLe(n, nbytes); }
    pub fn putUintNe(*_, n: u64, nbytes: usize): bool { return _.inner.putUintNe(n, nbytes); }
    pub fn putInt(*_, n: i64, nbytes: usize): bool { return _.inner.putInt(n, nbytes); }
    pub fn putIntLe(*_, n: i64, nbytes: usize): bool { return _.inner.putIntLe(n, nbytes); }
    pub fn putIntNe(*_, n: i64, nbytes: usize): bool { return _.inner.putIntNe(n, nbytes); }
    pub fn putF32(*_, n: f32): bool { return _.inner.putF32(n); }
    pub fn putF32Le(*_, n: f32): bool { return _.inner.putF32Le(n); }
    pub fn putF32Ne(*_, n: f32): bool { return _.inner.putF32Ne(n); }
    pub fn putF64(*_, n: f64): bool { return _.inner.putF64(n); }
    pub fn putF64Le(*_, n: f64): bool { return _.inner.putF64Le(n); }
    pub fn putF64Ne(*_, n: f64): bool { return _.inner.putF64Ne(n); }
}

impl BufMut for DerefBufMut {
    pub fn remainingMut(): usize { return _.inner.remainingMut(); }
    pub fn advanceMut(*_, cnt: usize) { _.inner.advanceMut(cnt); }
    pub fn hasRemainingMut(): bool { return _.inner.hasRemainingMut(); }
    pub fn chunkMut(*_): UninitSlice { return _.inner.chunkMut(); }
    pub fn putSlice(*_, src: []const u8): bool { return _.inner.putSlice(src); }
    pub fn putBytes(*_, val: u8, cnt: usize): bool { return _.inner.putBytes(val, cnt); }
}
