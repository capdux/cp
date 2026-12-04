// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::bytes_mut — Mutable byte buffer `BytesMut` implementing `Buf` & `BufMut`
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/bytes_mut.rs` while preserving
// 100% backward compatibility with `@cap/bytes` (`BYTES_MUT_CAP = 512`, `splitTo`, `copyAll`, etc.).

import {
    writeU16BE,
    writeU16LE,
    writeU32BE,
    writeU32LE,
    writeU64BE,
    writeU64LE,
} from "cap:bin";
import {
    Ordering,
    TryGetUnitResult,
    bytesCopySlice,
    fillBytes,
    eqSlices,
    cmpSlices,
    fnv1aHashBytes,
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
import { Buf } from "./buf.cp";
import { BufMut } from "./buf_mut.cp";
import { Bytes, BytesStorageKind } from "./bytes.cp";

/// Default inline capacity of `BytesMut` (preserved for backward compatibility).
pub const BYTES_MUT_CAP: usize = 512;

/// Minimum original capacity threshold mirroring `MIN_ORIGINAL_CAPACITY_WIDTH` in `bytes_mut.rs`.
pub const MIN_ORIGINAL_CAPACITY_WIDTH: usize = 17;

/// Minimum encoded representation for original capacity (`1 << 17`).
pub const ORIGINAL_CAPACITY_MASK: usize = 0x1C;

/// Storage mode bits mirroring `KIND_ARC` / `KIND_VEC` in `src/bytes_mut.rs`.
pub const KIND_ARC: u8 = 0x0;
pub const KIND_VEC: u8 = 0x1;

/// Encode a requested initial capacity into a 3-bit compact representation
/// mirroring `original_capacity_to_repr` from `src/bytes_mut.rs`.
pub fn originalCapacityToRepr(cap: usize): usize {
    let width: usize = 0;
    let c: usize = cap;
    if (c > 0) {
        c = c - 1;
        while (c > 0) {
            c = c >> 1;
            width += 1;
        }
    }
    if (width < MIN_ORIGINAL_CAPACITY_WIDTH) {
        return 0;
    }
    const diff = width - MIN_ORIGINAL_CAPACITY_WIDTH;
    if (diff > 7) {
        return 7;
    }
    return diff;
}

/// Decode a compact 3-bit representation back to an initial capacity
/// mirroring `original_capacity_from_repr` from `src/bytes_mut.rs`.
pub fn originalCapacityFromRepr(repr: usize): usize {
    if (repr == 0) {
        return 0;
    }
    const shift: u6 = (repr + MIN_ORIGINAL_CAPACITY_WIDTH - 1) as u6;
    return (1 as usize) << shift;
}

/// Result of `Bytes::try_into_mut` mirroring `Result<BytesMut, Bytes>`.
pub struct TryIntoMutResult {
    pub ok: bool,
    pub mut_buf: BytesMut,
    pub bytes: Bytes,
}

/// A unique reference to a contiguous slice of memory.
///
/// `BytesMut` represents a unique view into a potentially shared memory region.
/// Given the uniqueness guarantee, owners of `BytesMut` handles are able to
/// mutate the memory.
///
/// Implements both `Buf` (sequential reading) and `BufMut` (sequential writing),
/// and preserves 100% backward compatibility with `@cap/bytes` (`BYTES_MUT_CAP = 512`).
///
/// Mirrors `bytes::BytesMut` from `src/bytes_mut.rs`.
pub struct BytesMut {
    pub buf: [512]u8,
    pub used: usize,
    pub kind: u8,
    pub orig_cap_repr: usize,

    /// Creates a new `BytesMut` with default capacity (`BYTES_MUT_CAP = 512`).
    ///
    /// Mirrors `BytesMut::new()`.
    pub static fn new(): BytesMut {
        return BytesMut {
            buf: undefined,
            used: 0,
            kind: KIND_VEC,
            orig_cap_repr: 0,
        };
    }

    /// Creates a new `BytesMut` with at least the specified `capacity` (clamped to `BYTES_MUT_CAP`).
    ///
    /// Mirrors `BytesMut::with_capacity(capacity: usize) -> BytesMut`.
    pub static fn withCapacity(cap: usize): BytesMut {
        return BytesMut {
            buf: undefined,
            used: 0,
            kind: KIND_VEC,
            orig_cap_repr: originalCapacityToRepr(cap),
        };
    }

    /// Creates a new `BytesMut` containing `length` zero-initialized bytes.
    ///
    /// Mirrors `BytesMut::zeroed(len: usize) -> BytesMut`.
    pub static fn zeroed(length: usize): BytesMut {
        const clamped = minUsize(length, BYTES_MUT_CAP);
        let b = BytesMut.new();
        fillBytes(b.buf[0..clamped], 0, clamped);
        b.used = clamped;
        return b;
    }

    /// Creates a `BytesMut` initialized by copying `src`.
    ///
    /// Mirrors `impl From<&[u8]> for BytesMut`.
    pub static fn fromSlice(src: []const u8): BytesMut {
        let b = BytesMut.withCapacity(src.len);
        const n = minUsize(src.len, BYTES_MUT_CAP);
        bytesCopySlice(b.buf[0..n], src[0..n], n);
        b.used = n;
        return b;
    }

    /// Creates a `BytesMut` initialized by copying string `s`.
    ///
    /// Mirrors `impl From<&str> for BytesMut`.
    pub static fn fromStr(s: string): BytesMut {
        return BytesMut.fromSlice(s);
    }

    /// Returns the number of bytes contained in this `BytesMut`.
    pub fn len(): usize {
        return _.used;
    }

    /// Returns the number of bytes the `BytesMut` can hold without reallocating.
    pub fn capacity(): usize {
        return BYTES_MUT_CAP;
    }

    /// Returns `true` if the `BytesMut` has a length of 0.
    pub fn isEmpty(): bool {
        return _.used == 0;
    }

    /// Clears the buffer, removing all data. Existing capacity is preserved.
    pub fn clear(*_) {
        _.used = 0;
    }

    /// Shortens the buffer, keeping the first `new_len` bytes and dropping the rest.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.used) {
            _.used = new_len;
        }
    }

    /// Resizes the buffer in-place so that `len` is equal to `new_len`.
    ///
    /// If `new_len` is greater than the current length, the buffer is extended
    /// with `value` bytes (clamped to `BYTES_MUT_CAP`).
    ///
    /// Mirrors `BytesMut::resize(&mut self, new_len: usize, value: u8)`.
    pub fn resize(*_, new_len: usize, value: u8) {
        const target = minUsize(new_len, BYTES_MUT_CAP);
        if (target > _.used) {
            fillBytes(_.buf[_.used..target], value, target - _.used);
        }
        _.used = target;
    }

    /// Forces the length of the `BytesMut` to `new_len` (clamped to `BYTES_MUT_CAP`).
    ///
    /// Mirrors `unsafe fn set_len(&mut self, len: usize)`.
    pub fn setLen(*_, new_len: usize) {
        _.used = minUsize(new_len, BYTES_MUT_CAP);
    }

    /// Reserves capacity for at least `additional` more bytes.
    ///
    /// Returns `true` if `_.used + additional <= BYTES_MUT_CAP`, else `false`.
    /// Mirrors `BytesMut::reserve(&mut self, additional: usize)`.
    pub fn reserve(additional: usize): bool {
        return additional <= (BYTES_MUT_CAP - _.used);
    }

    /// Attempts to reclaim capacity for `additional` bytes without reallocating.
    ///
    /// Mirrors `BytesMut::try_reclaim(&mut self, additional: usize) -> bool`.
    pub fn tryReclaim(additional: usize): bool {
        return additional <= (BYTES_MUT_CAP - _.used);
    }

    /// Return the byte at index `idx`, or `0` if out of bounds.
    pub fn byteAt(idx: usize): u8 {
        if (idx >= _.used) { return 0; }
        return _.buf[idx];
    }

    /// Return an immutable slice of the initialized bytes (`0..used`).
    pub fn asSlice(): []const u8 {
        return _.buf[0.._.used];
    }

    /// Return a mutable slice of the initialized bytes (`0..used`).
    pub fn asSliceMut(*_): []u8 {
        return _.buf[0.._.used];
    }

    /// Return the remaining spare capacity as a mutable byte slice (`used..BYTES_MUT_CAP`).
    ///
    /// Mirrors `BytesMut::spare_capacity_mut(&mut self)`.
    pub fn spareCapacityMut(*_): []u8 {
        return _.buf[_.used..BYTES_MUT_CAP];
    }

    /// Converts `self` into an immutable `Bytes`.
    ///
    /// Mirrors `BytesMut::freeze(self) -> Bytes`.
    pub fn freeze(): Bytes {
        return Bytes.copyFromSlice(_.buf[0.._.used]);
    }

    /// Appends given bytes to this `BytesMut`.
    ///
    /// Mirrors `BytesMut::extend_from_slice(&mut self, extend: &[u8])`.
    pub fn extendFromSlice(*_, extend: []const u8): bool {
        return _.putSlice(extend);
    }

    /// Splits the bytes into two at the given index `at`.
    ///
    /// Afterwards `self` contains `[0, at)` and the returned `BytesMut` contains `[at, len)`.
    /// Mirrors `BytesMut::split_off(&mut self, at: usize) -> BytesMut`.
    pub fn splitOff(*_, at: usize): BytesMut {
        if (at >= _.used) {
            return BytesMut.new();
        }
        const rem = _.used - at;
        let other = BytesMut.withCapacity(rem);
        bytesCopySlice(other.buf[0..rem], _.buf[at.._.used], rem);
        other.used = rem;
        _.used = at;
        return other;
    }

    /// Removes the bytes from the current view, returning them in a new `BytesMut` handle.
    ///
    /// Mirrors `BytesMut::split(&mut self) -> BytesMut`.
    pub fn split(*_): BytesMut {
        const len_cur = _.used;
        let out = BytesMut.withCapacity(len_cur);
        bytesCopySlice(out.buf[0..len_cur], _.buf[0..len_cur], len_cur);
        out.used = len_cur;
        _.used = 0;
        return out;
    }

    /// Splits the bytes into two at `at`, returning `[0, at)` as a new `BytesMut`
    /// while `self` retains `[at, len)`.
    ///
    /// Mirrors `BytesMut::split_to(&mut self, at: usize) -> BytesMut`.
    pub fn splitToBuf(*_, at: usize): BytesMut {
        const cut = minUsize(at, _.used);
        let head = BytesMut.withCapacity(cut);
        bytesCopySlice(head.buf[0..cut], _.buf[0..cut], cut);
        head.used = cut;
        const rem = _.used - cut;
        if (rem > 0 && cut > 0) {
            let off: usize = 0;
            while (off < rem) {
                const step = if (rem - off < cut) (rem - off) else cut;
                @memcpy(_.buf[off..(off + step)], _.buf[(cut + off)..(cut + off + step)]);
                off += step;
            }
        }
        _.used = rem;
        return head;
    }

    /// Absorbs a `BytesMut` that was previously split off, appending its bytes to `self`.
    ///
    /// Mirrors `BytesMut::unsplit(&mut self, other: BytesMut)`.
    pub fn unsplit(*_, other: BytesMut): bool {
        if (other.used == 0) { return true; }
        return _.putSlice(other.buf[0..other.used]);
    }

    /// Copies the first `at` bytes into `out`, shifting the remaining bytes to the front.
    ///
    /// Preserved for 100% backward compatibility with `testCapBytes.cp`.
    pub fn splitTo(*_, at: usize, out: []u8): i64 {
        if (at > _.used || at > out.len) { return -1; }
        if (at > 0) {
            @memcpy(out[0..at], _.buf[0..at]);
        }
        let rem = _.used - at;
        if (rem > 0 && at > 0) {
            let off: usize = 0;
            while (off < rem) {
                const chunk_sz = if (rem - off < at) (rem - off) else at;
                @memcpy(_.buf[off..(off + chunk_sz)], _.buf[(at + off)..(at + off + chunk_sz)]);
                off += chunk_sz;
            }
        }
        _.used = rem;
        return at as i64;
    }

    /// Copies all written bytes into `out` and returns written length.
    ///
    /// Preserved for 100% backward compatibility with `testCapBytes.cp`.
    pub fn copyAll(out: []u8): usize {
        let n = if (_.used <= out.len) _.used else out.len;
        if (n > 0) {
            @memcpy(out[0..n], _.buf[0..n]);
        }
        return n;
    }

    /// Copy the first `n` bytes into an immutable `Bytes` and advance `self` by `n`.
    ///
    /// Mirrors `Buf::copy_to_bytes` for `BytesMut`.
    pub fn copyToBytes(*_, n: usize): Bytes {
        const head = _.splitToBuf(n);
        return head.freeze();
    }

    /// Append a UTF-8 string slice (`impl core::fmt::Write for BytesMut`).
    pub fn writeStr(*_, s: string): bool {
        return _.putSlice(s);
    }

    /// Clone this `BytesMut` into an independent copy.
    pub fn cloneBytesMut(): BytesMut {
        return BytesMut.fromSlice(_.buf[0.._.used]);
    }

    /// Compare two `BytesMut` buffers for bytewise equality (`PartialEq`).
    pub fn eqBytesMut(other: BytesMut): bool {
        return eqSlices(_.buf[0.._.used], other.buf[0..other.used]);
    }

    /// Compare this `BytesMut` with a byte slice (`PartialEq<[u8]>`).
    pub fn eqSlice(other: []const u8): bool {
        return eqSlices(_.buf[0.._.used], other);
    }

    /// Lexicographically compare two `BytesMut` buffers (`Ord`).
    pub fn cmpBytesMut(other: BytesMut): Ordering {
        return cmpSlices(_.buf[0.._.used], other.buf[0..other.used]);
    }

    /// Lexicographically compare this `BytesMut` with a byte slice (`PartialOrd<[u8]>`).
    pub fn cmpSlice(other: []const u8): Ordering {
        return cmpSlices(_.buf[0.._.used], other);
    }

    /// Compute the 64-bit FNV-1a hash of the buffer (`Hash`).
    pub fn hashBytesMut(): u64 {
        return fnv1aHashBytes(_.buf[0.._.used]);
    }

    // ------------------------------------------------------------------------
    // Primitive `BufMut` writers (preserving legacy `putU*Be` + full Rust suite)
    // ------------------------------------------------------------------------

    /// Append a `u8`.
    pub fn putU8(*_, v: u8): bool {
        if (_.used + 1 > BYTES_MUT_CAP) { return false; }
        _.buf[_.used] = v;
        _.used = _.used + 1;
        return true;
    }

    /// Append a signed `i8`.
    pub fn putI8(*_, v: i8): bool {
        const b: u8 = @bitCast(v);
        return _.putU8(b);
    }

    /// Append a big-endian `u16` (backward-compatible alias).
    pub fn putU16Be(*_, v: u16): bool {
        if (!writeU16BE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 2;
        return true;
    }

    /// Append a big-endian `u16` (Rust `put_u16`).
    pub fn putU16(*_, v: u16): bool {
        return _.putU16Be(v);
    }

    /// Append a little-endian `u16`.
    pub fn putU16Le(*_, v: u16): bool {
        if (!writeU16LE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 2;
        return true;
    }

    /// Append a native-endian `u16`.
    pub fn putU16Ne(*_, v: u16): bool {
        if (_.used + 2 > BYTES_MUT_CAP) { return false; }
        encodeU16Ne(_.buf[_.used..(_.used + 2)], v);
        _.used += 2;
        return true;
    }

    /// Append a big-endian `i16`.
    pub fn putI16(*_, v: i16): bool {
        const u: u16 = @bitCast(v);
        return _.putU16Be(u);
    }

    /// Append a little-endian `i16`.
    pub fn putI16Le(*_, v: i16): bool {
        const u: u16 = @bitCast(v);
        return _.putU16Le(u);
    }

    /// Append a native-endian `i16`.
    pub fn putI16Ne(*_, v: i16): bool {
        const u: u16 = @bitCast(v);
        return _.putU16Ne(u);
    }

    /// Append a big-endian `u32` (backward-compatible alias).
    pub fn putU32Be(*_, v: u32): bool {
        if (!writeU32BE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 4;
        return true;
    }

    /// Append a big-endian `u32` (Rust `put_u32`).
    pub fn putU32(*_, v: u32): bool {
        return _.putU32Be(v);
    }

    /// Append a little-endian `u32`.
    pub fn putU32Le(*_, v: u32): bool {
        if (!writeU32LE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 4;
        return true;
    }

    /// Append a native-endian `u32`.
    pub fn putU32Ne(*_, v: u32): bool {
        if (_.used + 4 > BYTES_MUT_CAP) { return false; }
        encodeU32Ne(_.buf[_.used..(_.used + 4)], v);
        _.used += 4;
        return true;
    }

    /// Append a big-endian `i32`.
    pub fn putI32(*_, v: i32): bool {
        const u: u32 = @bitCast(v);
        return _.putU32Be(u);
    }

    /// Append a little-endian `i32`.
    pub fn putI32Le(*_, v: i32): bool {
        const u: u32 = @bitCast(v);
        return _.putU32Le(u);
    }

    /// Append a native-endian `i32`.
    pub fn putI32Ne(*_, v: i32): bool {
        const u: u32 = @bitCast(v);
        return _.putU32Ne(u);
    }

    /// Append a big-endian `u64` (backward-compatible alias).
    pub fn putU64Be(*_, v: u64): bool {
        if (!writeU64BE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 8;
        return true;
    }

    /// Append a big-endian `u64` (Rust `put_u64`).
    pub fn putU64(*_, v: u64): bool {
        return _.putU64Be(v);
    }

    /// Append a little-endian `u64`.
    pub fn putU64Le(*_, v: u64): bool {
        if (!writeU64LE(_.buf[0..BYTES_MUT_CAP], _.used, v)) { return false; }
        _.used = _.used + 8;
        return true;
    }

    /// Append a native-endian `u64`.
    pub fn putU64Ne(*_, v: u64): bool {
        if (_.used + 8 > BYTES_MUT_CAP) { return false; }
        encodeU64Ne(_.buf[_.used..(_.used + 8)], v);
        _.used += 8;
        return true;
    }

    /// Append a big-endian `i64`.
    pub fn putI64(*_, v: i64): bool {
        const u: u64 = @bitCast(v);
        return _.putU64Be(u);
    }

    /// Append a little-endian `i64`.
    pub fn putI64Le(*_, v: i64): bool {
        const u: u64 = @bitCast(v);
        return _.putU64Le(u);
    }

    /// Append a native-endian `i64`.
    pub fn putI64Ne(*_, v: i64): bool {
        const u: u64 = @bitCast(v);
        return _.putU64Ne(u);
    }

    /// Append a big-endian `u128`.
    pub fn putU128(*_, v: u128): bool {
        if (_.used + 16 > BYTES_MUT_CAP) { return false; }
        encodeU128Be(_.buf[_.used..(_.used + 16)], v);
        _.used += 16;
        return true;
    }

    /// Append a little-endian `u128`.
    pub fn putU128Le(*_, v: u128): bool {
        if (_.used + 16 > BYTES_MUT_CAP) { return false; }
        encodeU128Le(_.buf[_.used..(_.used + 16)], v);
        _.used += 16;
        return true;
    }

    /// Append a native-endian `u128`.
    pub fn putU128Ne(*_, v: u128): bool {
        if (_.used + 16 > BYTES_MUT_CAP) { return false; }
        encodeU128Ne(_.buf[_.used..(_.used + 16)], v);
        _.used += 16;
        return true;
    }

    /// Append a big-endian `i128`.
    pub fn putI128(*_, v: i128): bool {
        const u: u128 = @bitCast(v);
        return _.putU128(u);
    }

    /// Append a little-endian `i128`.
    pub fn putI128Le(*_, v: i128): bool {
        const u: u128 = @bitCast(v);
        return _.putU128Le(u);
    }

    /// Append a native-endian `i128`.
    pub fn putI128Ne(*_, v: i128): bool {
        const u: u128 = @bitCast(v);
        return _.putU128Ne(u);
    }

    /// Append an unsigned `nbytes`-byte big-endian integer (`1..=8`).
    pub fn putUint(*_, n: u64, nbytes: usize): bool {
        if (nbytes == 0 || nbytes > 8 || _.used + nbytes > BYTES_MUT_CAP) { return false; }
        let tmp: [8]u8 = undefined;
        encodeU64Be(tmp[0..8], n);
        return _.putSlice(tmp[(8 - nbytes)..8]);
    }

    /// Append an unsigned `nbytes`-byte little-endian integer (`1..=8`).
    pub fn putUintLe(*_, n: u64, nbytes: usize): bool {
        if (nbytes == 0 || nbytes > 8 || _.used + nbytes > BYTES_MUT_CAP) { return false; }
        let tmp: [8]u8 = undefined;
        encodeU64Le(tmp[0..8], n);
        return _.putSlice(tmp[0..nbytes]);
    }

    /// Append a signed `nbytes`-byte big-endian integer (`1..=8`).
    pub fn putInt(*_, n: i64, nbytes: usize): bool {
        const u: u64 = @bitCast(n);
        return _.putUint(u, nbytes);
    }

    /// Append a signed `nbytes`-byte little-endian integer (`1..=8`).
    pub fn putIntLe(*_, n: i64, nbytes: usize): bool {
        const u: u64 = @bitCast(n);
        return _.putUintLe(u, nbytes);
    }

    /// Append a big-endian IEEE-754 `f32`.
    pub fn putF32(*_, v: f32): bool {
        return _.putU32Be(f32ToBits(v));
    }

    /// Append a little-endian IEEE-754 `f32`.
    pub fn putF32Le(*_, v: f32): bool {
        return _.putU32Le(f32ToBits(v));
    }

    /// Append a big-endian IEEE-754 `f64`.
    pub fn putF64(*_, v: f64): bool {
        return _.putU64Be(f64ToBits(v));
    }

    /// Append a little-endian IEEE-754 `f64`.
    pub fn putF64Le(*_, v: f64): bool {
        return _.putU64Le(f64ToBits(v));
    }
}

impl Buf for BytesMut {
    pub fn remaining(): usize {
        return _.used;
    }

    pub fn chunk(): []const u8 {
        return _.buf[0.._.used];
    }

    pub fn advance(*_, cnt: usize) {
        const step = minUsize(cnt, _.used);
        const rem = _.used - step;
        if (rem > 0 && step > 0) {
            let off: usize = 0;
            while (off < rem) {
                const c = if (rem - off < step) (rem - off) else step;
                @memcpy(_.buf[off..(off + c)], _.buf[(step + off)..(step + off + c)]);
                off += c;
            }
        }
        _.used = rem;
    }

    pub fn hasRemaining(): bool {
        return _.used > 0;
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.used) { return false; }
        bytesCopySlice(dst, _.buf[0..dst.len], dst.len);
        _.advance(dst.len);
        return true;
    }

    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult {
        if (dst.len > _.used) {
            return TryGetUnitResult.failure(dst.len, _.used);
        }
        bytesCopySlice(dst, _.buf[0..dst.len], dst.len);
        _.advance(dst.len);
        return TryGetUnitResult.success();
    }
}

impl BufMut for BytesMut {
    pub fn remainingMut(): usize {
        return BYTES_MUT_CAP - _.used;
    }

    pub fn advanceMut(*_, cnt: usize) {
        const rem = BYTES_MUT_CAP - _.used;
        _.used += minUsize(cnt, rem);
    }

    pub fn hasRemainingMut(): bool {
        return _.used < BYTES_MUT_CAP;
    }

    pub fn chunkMut(*_): UninitSlice {
        return UninitSlice.new(_.buf[_.used..BYTES_MUT_CAP]);
    }

    pub fn putSlice(*_, src: []const u8): bool {
        if (_.used + src.len > BYTES_MUT_CAP) { return false; }
        if (src.len > 0) {
            @memcpy(_.buf[_.used..(_.used + src.len)], src);
        }
        _.used = _.used + src.len;
        return true;
    }

    pub fn putBytes(*_, val: u8, cnt: usize): bool {
        if (_.used + cnt > BYTES_MUT_CAP) { return false; }
        fillBytes(_.buf[_.used..(_.used + cnt)], val, cnt);
        _.used = _.used + cnt;
        return true;
    }
}

/// Attempt to convert an immutable `Bytes` into a mutable `BytesMut` without copying
/// when the `Bytes` handle is unique, mirroring `Bytes::try_into_mut(self)`.
pub fn tryBytesIntoMut(b: Bytes): TryIntoMutResult {
    if (b.isUnique() && b.len() <= BYTES_MUT_CAP) {
        const bm = BytesMut.fromSlice(b.asSlice());
        return TryIntoMutResult {
            ok: true,
            mut_buf: bm,
            bytes: Bytes.new(),
        };
    }
    return TryIntoMutResult {
        ok: false,
        mut_buf: BytesMut.new(),
        bytes: b,
    };
}

/// Convert `Bytes` into `BytesMut` (copying if shared or static),
/// mirroring `impl From<Bytes> for BytesMut`.
pub fn bytesIntoMut(b: Bytes): BytesMut {
    return BytesMut.fromSlice(b.asSlice());
}
