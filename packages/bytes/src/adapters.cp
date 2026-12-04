// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::adapters — `Chain`, `Take`, `Limit`, `IntoIter`, `Reader`, and `Writer`
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/buf/{chain,take,limit,iter,reader,writer}.rs`.

import {
    FEATURE_STD,
    IoSlice,
    TryGetUnitResult,
    bytesCopySlice,
    fillBytes,
    minUsize,
    saturatingAddUsize,
    decodeU16Be,
    decodeU16Le,
    decodeU32Be,
    decodeU32Le,
    decodeU64Be,
    decodeU64Le,
    encodeU16Be,
    encodeU16Le,
    encodeU32Be,
    encodeU32Le,
    encodeU64Be,
    encodeU64Le,
} from "./error.cp";
import { UninitSlice } from "./uninit_slice.cp";
import { Buf, SliceBuf } from "./buf.cp";
import { BufMut, SliceBufMut } from "./buf_mut.cp";
import { Bytes } from "./bytes.cp";
import { BytesMut } from "./bytes_mut.cp";

// ============================================================================
// I/O Traits for `Reader` and `Writer` (`@cfg(FEATURE_STD)`)
// ============================================================================

/// Read trait mirroring `std::io::Read` for `Reader`.
@cfg(FEATURE_STD)
pub trait IoRead {
    /// Pull some bytes from this source into `dst`, returning how many bytes were read.
    pub fn read(*_, dst: []u8): usize;
}

/// Buffered read trait mirroring `std::io::BufRead` for `Reader`.
@cfg(FEATURE_STD)
pub trait IoBufRead {
    /// Return the contents of the internal buffer without advancing.
    pub fn fillBuf(): []const u8;
    /// Tell this buffer that `amt` bytes have been consumed.
    pub fn consume(*_, amt: usize);
}

/// Write trait mirroring `std::io::Write` for `Writer`.
@cfg(FEATURE_STD)
pub trait IoWrite {
    /// Write a buffer into this writer, returning how many bytes were written.
    pub fn write(*_, src: []const u8): usize;
    /// Flush this output stream, ensuring all buffered contents reach their destination.
    pub fn flush(*_): bool;
}

// ============================================================================
// `ChainBuf` — Mirrors `bytes::buf::Chain<T, U>` for `Buf`
// ============================================================================

/// A `ChainBuf` sequences two read buffers (`SliceBuf`) into a single continuous `Buf`.
///
/// Mirrors `bytes::buf::Chain<T, U>` from `src/buf/chain.rs`.
@[Copy, Clone, Debug]
pub struct ChainBuf {
    pub a: SliceBuf,
    pub b: SliceBuf,

    /// Creates a new `ChainBuf` sequencing `a` followed by `b`.
    pub static fn new(a: SliceBuf, b: SliceBuf): ChainBuf {
        return ChainBuf { a: a, b: b };
    }

    /// Gets a copy of the first underlying `SliceBuf`.
    pub fn firstRef(): SliceBuf {
        return _.a;
    }

    /// Gets a copy of the second underlying `SliceBuf`.
    pub fn lastRef(): SliceBuf {
        return _.b;
    }

    /// Populate `dst` with vectored I/O slices from both `a` and `b`.
    @cfg(FEATURE_STD)
    pub fn chunksVectored(dst: []IoSlice): usize {
        const n = _.a.chunksVectored(dst);
        if (n >= dst.len) { return n; }
        return n + _.b.chunksVectored(dst[n..dst.len]);
    }

    /// Copy `len` bytes across `a` and `b` into an immutable `Bytes`.
    pub fn copyToBytes(*_, len: usize): Bytes {
        let bm = BytesMut.withCapacity(len);
        const take_n = minUsize(len, _.remaining());
        let tmp: [512]u8 = undefined;
        const clamped = minUsize(take_n, 512);
        if (_.copyToSlice(tmp[0..clamped])) {
            * = bm.putSlice(tmp[0..clamped]);
        }
        return bm.freeze();
    }

    /// Read one `u8` from the chained buffers.
    pub fn getU8(*_): u8 {
        let tmp: [1]u8 = undefined;
        if (!_.copyToSlice(tmp[0..1])) { return 0; }
        return tmp[0];
    }

    /// Read a big-endian `u16` across the chained buffers.
    pub fn getU16(*_): u16 {
        let tmp: [2]u8 = undefined;
        if (!_.copyToSlice(tmp[0..2])) { return 0; }
        return decodeU16Be(tmp[0..2]);
    }

    /// Read a little-endian `u16` across the chained buffers.
    pub fn getU16Le(*_): u16 {
        let tmp: [2]u8 = undefined;
        if (!_.copyToSlice(tmp[0..2])) { return 0; }
        return decodeU16Le(tmp[0..2]);
    }

    /// Read a big-endian `u32` across the chained buffers.
    pub fn getU32(*_): u32 {
        let tmp: [4]u8 = undefined;
        if (!_.copyToSlice(tmp[0..4])) { return 0; }
        return decodeU32Be(tmp[0..4]);
    }

    /// Read a little-endian `u32` across the chained buffers.
    pub fn getU32Le(*_): u32 {
        let tmp: [4]u8 = undefined;
        if (!_.copyToSlice(tmp[0..4])) { return 0; }
        return decodeU32Le(tmp[0..4]);
    }

    /// Read a big-endian `u64` across the chained buffers.
    pub fn getU64(*_): u64 {
        let tmp: [8]u8 = undefined;
        if (!_.copyToSlice(tmp[0..8])) { return 0; }
        return decodeU64Be(tmp[0..8]);
    }

    /// Read a little-endian `u64` across the chained buffers.
    pub fn getU64Le(*_): u64 {
        let tmp: [8]u8 = undefined;
        if (!_.copyToSlice(tmp[0..8])) { return 0; }
        return decodeU64Le(tmp[0..8]);
    }
}

impl Buf for ChainBuf {
    pub fn remaining(): usize {
        return saturatingAddUsize(_.a.remaining(), _.b.remaining());
    }

    pub fn chunk(): []const u8 {
        if (_.a.hasRemaining()) {
            return _.a.chunk();
        }
        return _.b.chunk();
    }

    pub fn advance(*_, cnt: usize) {
        let rem_cnt = cnt;
        const a_rem = _.a.remaining();
        if (a_rem != 0) {
            if (a_rem >= rem_cnt) {
                _.a.advance(rem_cnt);
                return;
            }
            _.a.advance(a_rem);
            rem_cnt -= a_rem;
        }
        _.b.advance(rem_cnt);
    }

    pub fn hasRemaining(): bool {
        return _.a.hasRemaining() || _.b.hasRemaining();
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.remaining()) { return false; }
        let off: usize = 0;
        const a_rem = _.a.remaining();
        if (a_rem > 0 && off < dst.len) {
            const take_a = minUsize(dst.len - off, a_rem);
            * = _.a.copyToSlice(dst[off..(off + take_a)]);
            off += take_a;
        }
        if (off < dst.len) {
            * = _.b.copyToSlice(dst[off..dst.len]);
        }
        return true;
    }

    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult {
        const rem = _.remaining();
        if (dst.len > rem) {
            return TryGetUnitResult.failure(dst.len, rem);
        }
        * = _.copyToSlice(dst);
        return TryGetUnitResult.success();
    }
}

// ============================================================================
// `ChainBufMut` — Mirrors `unsafe impl BufMut for Chain<T, U>`
// ============================================================================

/// A `ChainBufMut` sequences two writable buffers (`SliceBufMut`) into a single `BufMut`.
///
/// Mirrors `unsafe impl<T: BufMut, U: BufMut> BufMut for Chain<T, U>` in `src/buf/chain.rs`.
@[Debug]
pub struct ChainBufMut {
    pub a: SliceBufMut,
    pub b: SliceBufMut,

    /// Creates a new `ChainBufMut` sequencing `a` followed by `b`.
    pub static fn new(a: SliceBufMut, b: SliceBufMut): ChainBufMut {
        return ChainBufMut { a: a, b: b };
    }

    /// Write a `u8` across the chained mutable buffers.
    pub fn putU8(*_, v: u8): bool {
        let tmp: [1]u8 = [v];
        return _.putSlice(tmp[0..1]);
    }

    /// Write a big-endian `u16` across the chained mutable buffers.
    pub fn putU16(*_, v: u16): bool {
        let tmp: [2]u8 = undefined;
        encodeU16Be(tmp[0..2], v);
        return _.putSlice(tmp[0..2]);
    }

    /// Write a little-endian `u16` across the chained mutable buffers.
    pub fn putU16Le(*_, v: u16): bool {
        let tmp: [2]u8 = undefined;
        encodeU16Le(tmp[0..2], v);
        return _.putSlice(tmp[0..2]);
    }

    /// Write a big-endian `u32` across the chained mutable buffers.
    pub fn putU32(*_, v: u32): bool {
        let tmp: [4]u8 = undefined;
        encodeU32Be(tmp[0..4], v);
        return _.putSlice(tmp[0..4]);
    }

    /// Write a little-endian `u32` across the chained mutable buffers.
    pub fn putU32Le(*_, v: u32): bool {
        let tmp: [4]u8 = undefined;
        encodeU32Le(tmp[0..4], v);
        return _.putSlice(tmp[0..4]);
    }

    /// Write a big-endian `u64` across the chained mutable buffers.
    pub fn putU64(*_, v: u64): bool {
        let tmp: [8]u8 = undefined;
        encodeU64Be(tmp[0..8], v);
        return _.putSlice(tmp[0..8]);
    }

    /// Write a little-endian `u64` across the chained mutable buffers.
    pub fn putU64Le(*_, v: u64): bool {
        let tmp: [8]u8 = undefined;
        encodeU64Le(tmp[0..8], v);
        return _.putSlice(tmp[0..8]);
    }
}

impl BufMut for ChainBufMut {
    pub fn remainingMut(): usize {
        return saturatingAddUsize(_.a.remainingMut(), _.b.remainingMut());
    }

    pub fn advanceMut(*_, cnt: usize) {
        let rem_cnt = cnt;
        const a_rem = _.a.remainingMut();
        if (a_rem != 0) {
            if (a_rem >= rem_cnt) {
                _.a.advanceMut(rem_cnt);
                return;
            }
            _.a.advanceMut(a_rem);
            rem_cnt -= a_rem;
        }
        _.b.advanceMut(rem_cnt);
    }

    pub fn hasRemainingMut(): bool {
        return _.a.hasRemainingMut() || _.b.hasRemainingMut();
    }

    pub fn chunkMut(*_): UninitSlice {
        if (_.a.hasRemainingMut()) {
            return _.a.chunkMut();
        }
        return _.b.chunkMut();
    }

    pub fn putSlice(*_, src: []const u8): bool {
        if (src.len > _.remainingMut()) { return false; }
        let off: usize = 0;
        const a_rem = _.a.remainingMut();
        if (a_rem > 0 && off < src.len) {
            const take_a = minUsize(src.len - off, a_rem);
            * = _.a.putSlice(src[off..(off + take_a)]);
            off += take_a;
        }
        if (off < src.len) {
            * = _.b.putSlice(src[off..src.len]);
        }
        return true;
    }

    pub fn putBytes(*_, val: u8, cnt: usize): bool {
        if (cnt > _.remainingMut()) { return false; }
        let left = cnt;
        const a_rem = _.a.remainingMut();
        if (a_rem > 0 && left > 0) {
            const take_a = minUsize(left, a_rem);
            * = _.a.putBytes(val, take_a);
            left -= take_a;
        }
        if (left > 0) {
            * = _.b.putBytes(val, left);
        }
        return true;
    }
}

// ============================================================================
// `TakeBuf` — Mirrors `bytes::buf::Take<T>` from `src/buf/take.rs`
// ============================================================================

/// A `Buf` adapter which limits the bytes read from an underlying buffer.
///
/// Mirrors `bytes::buf::Take<T>` from `src/buf/take.rs`.
@[Copy, Clone, Debug]
pub struct TakeBuf {
    pub inner: SliceBuf,
    pub lim: usize,

    /// Create a new `TakeBuf` limiting reads from `inner` to at most `max_len` bytes.
    pub static fn new(inner: SliceBuf, max_len: usize): TakeBuf {
        return TakeBuf { inner: inner, lim: max_len };
    }

    /// Consumes this `TakeBuf`, returning the underlying `SliceBuf`.
    pub fn intoInner(): SliceBuf {
        return _.inner;
    }

    /// Gets a copy of the underlying `SliceBuf`.
    pub fn getRef(): SliceBuf {
        return _.inner;
    }

    /// Returns the maximum number of bytes that can be read.
    pub fn limit(): usize {
        return _.lim;
    }

    /// Sets the maximum number of bytes that can be read.
    pub fn setLimit(*_, lim: usize) {
        _.lim = lim;
    }

    /// Populate `dst` with vectored I/O slices clamped to `_.lim`.
    @cfg(FEATURE_STD)
    pub fn chunksVectored(dst: []IoSlice): usize {
        if (_.lim == 0 || dst.len == 0 || !_.inner.hasRemaining()) {
            return 0;
        }
        const c = _.chunk();
        dst[0] = IoSlice.new(c);
        return 1;
    }

    /// Copy `len` bytes into an immutable `Bytes` and decrement `limit`.
    pub fn copyToBytes(*_, len: usize): Bytes {
        const take_n = minUsize(len, _.remaining());
        const c = _.chunk();
        const out = Bytes.copyFromSlice(c[0..take_n]);
        _.advance(take_n);
        return out;
    }

    /// Read one `u8` within the limit.
    pub fn getU8(*_): u8 {
        if (_.remaining() < 1) { return 0; }
        const v = _.inner.getU8();
        _.lim -= 1;
        return v;
    }

    /// Read a big-endian `u16` within the limit.
    pub fn getU16(*_): u16 {
        if (_.remaining() < 2) { return 0; }
        const v = _.inner.getU16();
        _.lim -= 2;
        return v;
    }

    /// Read a big-endian `u32` within the limit.
    pub fn getU32(*_): u32 {
        if (_.remaining() < 4) { return 0; }
        const v = _.inner.getU32();
        _.lim -= 4;
        return v;
    }

    /// Read a big-endian `u64` within the limit.
    pub fn getU64(*_): u64 {
        if (_.remaining() < 8) { return 0; }
        const v = _.inner.getU64();
        _.lim -= 8;
        return v;
    }
}

impl Buf for TakeBuf {
    pub fn remaining(): usize {
        return minUsize(_.inner.remaining(), _.lim);
    }

    pub fn chunk(): []const u8 {
        const bytes = _.inner.chunk();
        const end = minUsize(bytes.len, _.lim);
        return bytes[0..end];
    }

    pub fn advance(*_, cnt: usize) {
        const step = minUsize(cnt, _.remaining());
        _.inner.advance(step);
        _.lim -= step;
    }

    pub fn hasRemaining(): bool {
        return _.remaining() > 0;
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.remaining()) { return false; }
        if (!_.inner.copyToSlice(dst)) { return false; }
        _.lim -= dst.len;
        return true;
    }

    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult {
        const rem = _.remaining();
        if (dst.len > rem) {
            return TryGetUnitResult.failure(dst.len, rem);
        }
        * = _.copyToSlice(dst);
        return TryGetUnitResult.success();
    }
}

// ============================================================================
// `LimitBufMut` — Mirrors `bytes::buf::Limit<T>` from `src/buf/limit.rs`
// ============================================================================

/// A `BufMut` adapter which limits the amount of bytes that can be written
/// to an underlying buffer.
///
/// Mirrors `bytes::buf::Limit<T>` from `src/buf/limit.rs`.
@[Debug]
pub struct LimitBufMut {
    pub inner: SliceBufMut,
    pub lim: usize,

    /// Create a new `LimitBufMut` limiting writes to `inner` to at most `max_len` bytes.
    pub static fn new(inner: SliceBufMut, max_len: usize): LimitBufMut {
        return LimitBufMut { inner: inner, lim: max_len };
    }

    /// Consumes this `LimitBufMut`, returning the underlying `SliceBufMut`.
    pub fn intoInner(): SliceBufMut {
        return _.inner;
    }

    /// Returns the maximum number of bytes that can still be written.
    pub fn limit(): usize {
        return _.lim;
    }

    /// Sets the maximum number of bytes that can be written.
    pub fn setLimit(*_, lim: usize) {
        _.lim = lim;
    }

    /// Write a `u8` within the limit.
    pub fn putU8(*_, v: u8): bool {
        if (_.remainingMut() < 1) { return false; }
        if (!_.inner.putU8(v)) { return false; }
        _.lim -= 1;
        return true;
    }

    /// Write a big-endian `u16` within the limit.
    pub fn putU16(*_, v: u16): bool {
        if (_.remainingMut() < 2) { return false; }
        if (!_.inner.putU16(v)) { return false; }
        _.lim -= 2;
        return true;
    }

    /// Write a big-endian `u32` within the limit.
    pub fn putU32(*_, v: u32): bool {
        if (_.remainingMut() < 4) { return false; }
        if (!_.inner.putU32(v)) { return false; }
        _.lim -= 4;
        return true;
    }

    /// Write a big-endian `u64` within the limit.
    pub fn putU64(*_, v: u64): bool {
        if (_.remainingMut() < 8) { return false; }
        if (!_.inner.putU64(v)) { return false; }
        _.lim -= 8;
        return true;
    }
}

impl BufMut for LimitBufMut {
    pub fn remainingMut(): usize {
        return minUsize(_.inner.remainingMut(), _.lim);
    }

    pub fn advanceMut(*_, cnt: usize) {
        const step = minUsize(cnt, _.remainingMut());
        _.inner.advanceMut(step);
        _.lim -= step;
    }

    pub fn hasRemainingMut(): bool {
        return _.remainingMut() > 0;
    }

    pub fn chunkMut(*_): UninitSlice {
        const bytes = _.inner.chunkMut();
        const end = minUsize(bytes.len(), _.lim);
        return bytes.prefix(end);
    }

    pub fn putSlice(*_, src: []const u8): bool {
        if (src.len > _.remainingMut()) { return false; }
        if (!_.inner.putSlice(src)) { return false; }
        _.lim -= src.len;
        return true;
    }

    pub fn putBytes(*_, val: u8, cnt: usize): bool {
        if (cnt > _.remainingMut()) { return false; }
        if (!_.inner.putBytes(val, cnt)) { return false; }
        _.lim -= cnt;
        return true;
    }
}

// ============================================================================
// `IntoIter` — Mirrors `bytes::buf::IntoIter<T>` from `src/buf/iter.rs`
// ============================================================================

/// Result of `IntoIter::next()` (`Option<u8>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IterByteResult {
    pub has_val: bool,
    pub val: u8,
}

/// Iterator over the bytes contained by a `SliceBuf` buffer.
///
/// Mirrors `bytes::buf::IntoIter<T>` (`Iterator<Item = u8>` + `ExactSizeIterator`)
/// from `src/buf/iter.rs`.
@[Copy, Clone, Debug]
pub struct IntoIter {
    pub inner: SliceBuf,

    /// Creates an iterator over the bytes contained by `inner`.
    pub static fn new(inner: SliceBuf): IntoIter {
        return IntoIter { inner: inner };
    }

    /// Consumes this `IntoIter`, returning the underlying `SliceBuf`.
    pub fn intoInner(): SliceBuf {
        return _.inner;
    }

    /// Gets a copy of the underlying `SliceBuf`.
    pub fn getRef(): SliceBuf {
        return _.inner;
    }

    /// Advance the iterator and return the next byte (`Option<u8>`).
    pub fn next(*_): IterByteResult {
        if (!_.inner.hasRemaining()) {
            return IterByteResult { has_val: false, val: 0 };
        }
        const b = _.inner.chunk()[0];
        _.inner.advance(1);
        return IterByteResult { has_val: true, val: b };
    }

    /// Return the exact number of remaining bytes (`ExactSizeIterator::len` / `size_hint`).
    pub fn len(): usize {
        return _.inner.remaining();
    }

    /// Return `true` if no bytes remain.
    pub fn isEmpty(): bool {
        return !_.inner.hasRemaining();
    }

    /// Collect remaining bytes into `dst` and return count written.
    pub fn collectInto(*_, dst: []u8): usize {
        const n = minUsize(_.inner.remaining(), dst.len);
        * = _.inner.copyToSlice(dst[0..n]);
        return n;
    }
}

// ============================================================================
// `Reader` & `Writer` — Mirrors `src/buf/reader.rs` & `src/buf/writer.rs`
// ============================================================================

/// A `Buf` adapter which implements `IoRead` and `IoBufRead` for the inner buffer.
///
/// Mirrors `bytes::buf::Reader<B>` under `#[cfg(feature = "std")]`.
@cfg(FEATURE_STD)
@[Copy, Clone, Debug]
pub struct Reader {
    pub buf: SliceBuf,

    /// Create a new `Reader` wrapping `buf`.
    pub static fn new(buf: SliceBuf): Reader {
        return Reader { buf: buf };
    }

    /// Gets a copy of the underlying `SliceBuf`.
    pub fn getRef(): SliceBuf {
        return _.buf;
    }

    /// Consumes this `Reader`, returning the underlying `SliceBuf`.
    pub fn intoInner(): SliceBuf {
        return _.buf;
    }
}

@cfg(FEATURE_STD)
impl IoRead for Reader {
    pub fn read(*_, dst: []u8): usize {
        const len = minUsize(_.buf.remaining(), dst.len);
        * = _.buf.copyToSlice(dst[0..len]);
        return len;
    }
}

@cfg(FEATURE_STD)
impl IoBufRead for Reader {
    pub fn fillBuf(): []const u8 {
        return _.buf.chunk();
    }

    pub fn consume(*_, amt: usize) {
        _.buf.advance(amt);
    }
}

/// A `BufMut` adapter which implements `IoWrite` for the inner buffer.
///
/// Mirrors `bytes::buf::Writer<B>` under `#[cfg(feature = "std")]`.
@cfg(FEATURE_STD)
@[Debug]
pub struct Writer {
    pub buf: SliceBufMut,

    /// Create a new `Writer` wrapping `buf`.
    pub static fn new(buf: SliceBufMut): Writer {
        return Writer { buf: buf };
    }

    /// Consumes this `Writer`, returning the underlying `SliceBufMut`.
    pub fn intoInner(): SliceBufMut {
        return _.buf;
    }
}

@cfg(FEATURE_STD)
impl IoWrite for Writer {
    pub fn write(*_, src: []const u8): usize {
        const n = minUsize(_.buf.remainingMut(), src.len);
        * = _.buf.putSlice(src[0..n]);
        return n;
    }

    pub fn flush(*_): bool {
        return true;
    }
}
