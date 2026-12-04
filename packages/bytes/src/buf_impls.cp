// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::buf_impls — `CursorBuf` (`std::io::Cursor`), `VecDequeBuf` (`vec_deque.rs`),
// and `DerefBuf` (migrated `deref_forward_buf!` macro from `buf_impl.rs`).
// 1:1 parity port of crates.io `bytes` v1.11.1 `buf_impl.rs` + `vec_deque.rs`.

import {
    FEATURE_STD,
    IoSlice,
    TryGetUnitResult,
    TryGetU8Result,
    TryGetI8Result,
    TryGetU16Result,
    TryGetI16Result,
    TryGetU32Result,
    TryGetI32Result,
    TryGetU64Result,
    TryGetI64Result,
    TryGetU128Result,
    TryGetI128Result,
    TryGetF32Result,
    TryGetF64Result,
    bytesCopySlice,
    minUsize,
    minU64Usize,
    saturatingSubUsizeU64,
    signExtend,
    decodeU16Be,
    decodeU16Le,
    decodeU16Ne,
    decodeU32Be,
    decodeU32Le,
    decodeU32Ne,
    decodeU64Be,
    decodeU64Le,
    decodeU64Ne,
    decodeU128Be,
    decodeU128Le,
    decodeU128Ne,
    f32FromBits,
    f64FromBits,
} from "./error.cp";
import { Buf, SliceBuf } from "./buf.cp";

// ============================================================================
// `CursorBuf` — Mirrors `impl<T: AsRef<[u8]>> Buf for std::io::Cursor<T>`
// ============================================================================

/// Seekable byte cursor mirroring `std::io::Cursor<&[u8]>` under `@cfg(FEATURE_STD)`.
@cfg(FEATURE_STD)
@[Copy, Clone, Debug]
pub struct CursorBuf {
    pub inner: []const u8,
    pub pos: u64,

    /// Create a new `CursorBuf` positioned at byte 0.
    pub static fn new(inner: []const u8): CursorBuf {
        return CursorBuf { inner: inner, pos: 0 };
    }

    /// Return the current 64-bit cursor position.
    pub fn position(): u64 {
        return _.pos;
    }

    /// Set the 64-bit cursor position.
    pub fn setPosition(*_, pos: u64) {
        _.pos = pos;
    }

    /// Return a reference to the underlying slice.
    pub fn getRef(): []const u8 {
        return _.inner;
    }

    /// Populate `dst` with vectored I/O slices mirroring `Buf::chunks_vectored`.
    pub fn chunksVectored(dst: []IoSlice): usize {
        if (dst.len == 0 || !_.hasRemaining()) {
            return 0;
        }
        dst[0] = IoSlice.new(_.chunk());
        return 1;
    }

    /// Read a `u8` at cursor position.
    pub fn getU8(*_): u8 {
        const c = _.chunk();
        if (c.len < 1) { return 0; }
        const v = c[0];
        _.advance(1);
        return v;
    }

    /// Read a big-endian `u16` at cursor position.
    pub fn getU16(*_): u16 {
        const c = _.chunk();
        if (c.len < 2) { return 0; }
        const v = decodeU16Be(c[0..2]);
        _.advance(2);
        return v;
    }

    /// Read a little-endian `u16` at cursor position.
    pub fn getU16Le(*_): u16 {
        const c = _.chunk();
        if (c.len < 2) { return 0; }
        const v = decodeU16Le(c[0..2]);
        _.advance(2);
        return v;
    }

    /// Read a big-endian `u32` at cursor position.
    pub fn getU32(*_): u32 {
        const c = _.chunk();
        if (c.len < 4) { return 0; }
        const v = decodeU32Be(c[0..4]);
        _.advance(4);
        return v;
    }

    /// Read a little-endian `u32` at cursor position.
    pub fn getU32Le(*_): u32 {
        const c = _.chunk();
        if (c.len < 4) { return 0; }
        const v = decodeU32Le(c[0..4]);
        _.advance(4);
        return v;
    }

    /// Read a big-endian `u64` at cursor position.
    pub fn getU64(*_): u64 {
        const c = _.chunk();
        if (c.len < 8) { return 0; }
        const v = decodeU64Be(c[0..8]);
        _.advance(8);
        return v;
    }

    /// Read a little-endian `u64` at cursor position.
    pub fn getU64Le(*_): u64 {
        const c = _.chunk();
        if (c.len < 8) { return 0; }
        const v = decodeU64Le(c[0..8]);
        _.advance(8);
        return v;
    }
}

@cfg(FEATURE_STD)
impl Buf for CursorBuf {
    pub fn remaining(): usize {
        return saturatingSubUsizeU64(_.inner.len, _.pos);
    }

    pub fn chunk(): []const u8 {
        const offset = minU64Usize(_.pos, _.inner.len);
        return _.inner[offset.._.inner.len];
    }

    pub fn advance(*_, cnt: usize) {
        const rem = _.remaining();
        const step = minUsize(cnt, rem);
        _.pos = _.pos + (step as u64);
    }

    pub fn hasRemaining(): bool {
        return _.remaining() > 0;
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.remaining()) { return false; }
        const c = _.chunk();
        bytesCopySlice(dst, c[0..dst.len], dst.len);
        _.advance(dst.len);
        return true;
    }

    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult {
        const rem = _.remaining();
        if (dst.len > rem) {
            return TryGetUnitResult.failure(dst.len, rem);
        }
        const c = _.chunk();
        bytesCopySlice(dst, c[0..dst.len], dst.len);
        _.advance(dst.len);
        return TryGetUnitResult.success();
    }
}

// ============================================================================
// `VecDequeBuf` — Two-Slice Ring Buffer (migrates `src/buf/vec_deque.rs`)
// ============================================================================

/// Non-contiguous two-slice ring buffer implementing `Buf`, mirroring
/// `impl Buf for alloc::collections::VecDeque<u8>` from `src/buf/vec_deque.rs`.
///
/// Represents a ring buffer whose readable bytes may wrap around into a `front`
/// slice followed by a `back` slice.
@[Copy, Clone, Debug]
pub struct VecDequeBuf {
    pub front: []const u8,
    pub back: []const u8,
    pub front_pos: usize,
    pub back_pos: usize,

    /// Construct a `VecDequeBuf` from its two ring slices `(front, back)`.
    pub static fn fromSlices(front: []const u8, back: []const u8): VecDequeBuf {
        return VecDequeBuf {
            front: front,
            back: back,
            front_pos: 0,
            back_pos: 0,
        };
    }

    /// Return the remaining bytes in the front segment.
    pub fn frontRemaining(): usize {
        if (_.front_pos >= _.front.len) { return 0; }
        return _.front.len - _.front_pos;
    }

    /// Return the remaining bytes in the back segment.
    pub fn backRemaining(): usize {
        if (_.back_pos >= _.back.len) { return 0; }
        return _.back.len - _.back_pos;
    }

    /// Populate `dst` with up to 2 `IoSlice` segments mirroring `VecDeque::chunks_vectored`.
    @cfg(FEATURE_STD)
    pub fn chunksVectored(dst: []IoSlice): usize {
        if (dst.len == 0) { return 0; }
        let written: usize = 0;
        const f_rem = _.frontRemaining();
        if (f_rem > 0) {
            dst[written] = IoSlice.new(_.front[_.front_pos.._.front.len]);
            written += 1;
        }
        if (written < dst.len) {
            const b_rem = _.backRemaining();
            if (b_rem > 0) {
                dst[written] = IoSlice.new(_.back[_.back_pos.._.back.len]);
                written += 1;
            }
        }
        return written;
    }

    /// Read a `u8` across the two ring segments.
    pub fn getU8(*_): u8 {
        let tmp: [1]u8 = undefined;
        if (!_.copyToSlice(tmp[0..1])) { return 0; }
        return tmp[0];
    }

    /// Read a big-endian `u16` across the two ring segments.
    pub fn getU16(*_): u16 {
        let tmp: [2]u8 = undefined;
        if (!_.copyToSlice(tmp[0..2])) { return 0; }
        return decodeU16Be(tmp[0..2]);
    }

    /// Read a little-endian `u16` across the two ring segments.
    pub fn getU16Le(*_): u16 {
        let tmp: [2]u8 = undefined;
        if (!_.copyToSlice(tmp[0..2])) { return 0; }
        return decodeU16Le(tmp[0..2]);
    }

    /// Read a big-endian `u32` across the two ring segments.
    pub fn getU32(*_): u32 {
        let tmp: [4]u8 = undefined;
        if (!_.copyToSlice(tmp[0..4])) { return 0; }
        return decodeU32Be(tmp[0..4]);
    }

    /// Read a little-endian `u32` across the two ring segments.
    pub fn getU32Le(*_): u32 {
        let tmp: [4]u8 = undefined;
        if (!_.copyToSlice(tmp[0..4])) { return 0; }
        return decodeU32Le(tmp[0..4]);
    }

    /// Read a big-endian `u64` across the two ring segments.
    pub fn getU64(*_): u64 {
        let tmp: [8]u8 = undefined;
        if (!_.copyToSlice(tmp[0..8])) { return 0; }
        return decodeU64Be(tmp[0..8]);
    }

    /// Read a little-endian `u64` across the two ring segments.
    pub fn getU64Le(*_): u64 {
        let tmp: [8]u8 = undefined;
        if (!_.copyToSlice(tmp[0..8])) { return 0; }
        return decodeU64Le(tmp[0..8]);
    }
}

impl Buf for VecDequeBuf {
    pub fn remaining(): usize {
        return _.frontRemaining() + _.backRemaining();
    }

    pub fn chunk(): []const u8 {
        if (_.frontRemaining() > 0) {
            return _.front[_.front_pos.._.front.len];
        }
        if (_.backRemaining() > 0) {
            return _.back[_.back_pos.._.back.len];
        }
        return _.front[_.front.len.._.front.len];
    }

    pub fn advance(*_, cnt: usize) {
        let rem_cnt = cnt;
        const f_rem = _.frontRemaining();
        if (f_rem > 0) {
            const take_f = minUsize(rem_cnt, f_rem);
            _.front_pos += take_f;
            rem_cnt -= take_f;
        }
        if (rem_cnt > 0) {
            const b_rem = _.backRemaining();
            const take_b = minUsize(rem_cnt, b_rem);
            _.back_pos += take_b;
        }
    }

    pub fn hasRemaining(): bool {
        return _.remaining() > 0;
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.remaining()) { return false; }
        let off: usize = 0;
        const f_rem = _.frontRemaining();
        if (f_rem > 0 && off < dst.len) {
            const take_f = minUsize(dst.len - off, f_rem);
            bytesCopySlice(dst[off..(off + take_f)], _.front[_.front_pos..(_.front_pos + take_f)], take_f);
            _.front_pos += take_f;
            off += take_f;
        }
        if (off < dst.len) {
            const need = dst.len - off;
            bytesCopySlice(dst[off..dst.len], _.back[_.back_pos..(_.back_pos + need)], need);
            _.back_pos += need;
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
// `DerefBuf` — Migrates `deref_forward_buf!` macro from `buf_impl.rs`
// (Rust `impl<T: Buf> Buf for &mut T` and `impl<T: Buf> Buf for Box<T>`)
// ============================================================================

/// Forwarding `Buf` wrapper migrating Rust's `deref_forward_buf!` macro
/// (`impl Buf for &mut T` and `impl Buf for Box<T>`).
///
/// Forwards every `Buf` trait method and every `get_*` / `try_get_*` primitive
/// method to the wrapped `SliceBuf` inner cursor.
@[Copy, Clone, Debug]
pub struct DerefBuf {
    pub inner: SliceBuf,

    /// Wrap an inner `SliceBuf`.
    pub static fn new(inner: SliceBuf): DerefBuf {
        return DerefBuf { inner: inner };
    }

    /// Unwrap and return the inner `SliceBuf`.
    pub fn intoInner(): SliceBuf {
        return _.inner;
    }

    @cfg(FEATURE_STD)
    pub fn chunksVectored(dst: []IoSlice): usize {
        return _.inner.chunksVectored(dst);
    }

    pub fn getU8(*_): u8 { return _.inner.getU8(); }
    pub fn getI8(*_): i8 { return _.inner.getI8(); }
    pub fn getU16(*_): u16 { return _.inner.getU16(); }
    pub fn getU16Le(*_): u16 { return _.inner.getU16Le(); }
    pub fn getU16Ne(*_): u16 { return _.inner.getU16Ne(); }
    pub fn getI16(*_): i16 { return _.inner.getI16(); }
    pub fn getI16Le(*_): i16 { return _.inner.getI16Le(); }
    pub fn getI16Ne(*_): i16 { return _.inner.getI16Ne(); }
    pub fn getU32(*_): u32 { return _.inner.getU32(); }
    pub fn getU32Le(*_): u32 { return _.inner.getU32Le(); }
    pub fn getU32Ne(*_): u32 { return _.inner.getU32Ne(); }
    pub fn getI32(*_): i32 { return _.inner.getI32(); }
    pub fn getI32Le(*_): i32 { return _.inner.getI32Le(); }
    pub fn getI32Ne(*_): i32 { return _.inner.getI32Ne(); }
    pub fn getU64(*_): u64 { return _.inner.getU64(); }
    pub fn getU64Le(*_): u64 { return _.inner.getU64Le(); }
    pub fn getU64Ne(*_): u64 { return _.inner.getU64Ne(); }
    pub fn getI64(*_): i64 { return _.inner.getI64(); }
    pub fn getI64Le(*_): i64 { return _.inner.getI64Le(); }
    pub fn getI64Ne(*_): i64 { return _.inner.getI64Ne(); }
    pub fn getU128(*_): u128 { return _.inner.getU128(); }
    pub fn getU128Le(*_): u128 { return _.inner.getU128Le(); }
    pub fn getU128Ne(*_): u128 { return _.inner.getU128Ne(); }
    pub fn getI128(*_): i128 { return _.inner.getI128(); }
    pub fn getI128Le(*_): i128 { return _.inner.getI128Le(); }
    pub fn getI128Ne(*_): i128 { return _.inner.getI128Ne(); }
    pub fn getUint(*_, nbytes: usize): u64 { return _.inner.getUint(nbytes); }
    pub fn getUintLe(*_, nbytes: usize): u64 { return _.inner.getUintLe(nbytes); }
    pub fn getUintNe(*_, nbytes: usize): u64 { return _.inner.getUintNe(nbytes); }
    pub fn getInt(*_, nbytes: usize): i64 { return _.inner.getInt(nbytes); }
    pub fn getIntLe(*_, nbytes: usize): i64 { return _.inner.getIntLe(nbytes); }
    pub fn getIntNe(*_, nbytes: usize): i64 { return _.inner.getIntNe(nbytes); }
    pub fn getF32(*_): f32 { return _.inner.getF32(); }
    pub fn getF32Le(*_): f32 { return _.inner.getF32Le(); }
    pub fn getF32Ne(*_): f32 { return _.inner.getF32Ne(); }
    pub fn getF64(*_): f64 { return _.inner.getF64(); }
    pub fn getF64Le(*_): f64 { return _.inner.getF64Le(); }
    pub fn getF64Ne(*_): f64 { return _.inner.getF64Ne(); }

    pub fn tryGetU8(*_): TryGetU8Result { return _.inner.tryGetU8(); }
    pub fn tryGetI8(*_): TryGetI8Result { return _.inner.tryGetI8(); }
    pub fn tryGetU16(*_): TryGetU16Result { return _.inner.tryGetU16(); }
    pub fn tryGetU16Le(*_): TryGetU16Result { return _.inner.tryGetU16Le(); }
    pub fn tryGetU16Ne(*_): TryGetU16Result { return _.inner.tryGetU16Ne(); }
    pub fn tryGetI16(*_): TryGetI16Result { return _.inner.tryGetI16(); }
    pub fn tryGetI16Le(*_): TryGetI16Result { return _.inner.tryGetI16Le(); }
    pub fn tryGetI16Ne(*_): TryGetI16Result { return _.inner.tryGetI16Ne(); }
    pub fn tryGetU32(*_): TryGetU32Result { return _.inner.tryGetU32(); }
    pub fn tryGetU32Le(*_): TryGetU32Result { return _.inner.tryGetU32Le(); }
    pub fn tryGetU32Ne(*_): TryGetU32Result { return _.inner.tryGetU32Ne(); }
    pub fn tryGetI32(*_): TryGetI32Result { return _.inner.tryGetI32(); }
    pub fn tryGetI32Le(*_): TryGetI32Result { return _.inner.tryGetI32Le(); }
    pub fn tryGetI32Ne(*_): TryGetI32Result { return _.inner.tryGetI32Ne(); }
    pub fn tryGetU64(*_): TryGetU64Result { return _.inner.tryGetU64(); }
    pub fn tryGetU64Le(*_): TryGetU64Result { return _.inner.tryGetU64Le(); }
    pub fn tryGetU64Ne(*_): TryGetU64Result { return _.inner.tryGetU64Ne(); }
    pub fn tryGetI64(*_): TryGetI64Result { return _.inner.tryGetI64(); }
    pub fn tryGetI64Le(*_): TryGetI64Result { return _.inner.tryGetI64Le(); }
    pub fn tryGetI64Ne(*_): TryGetI64Result { return _.inner.tryGetI64Ne(); }
    pub fn tryGetU128(*_): TryGetU128Result { return _.inner.tryGetU128(); }
    pub fn tryGetU128Le(*_): TryGetU128Result { return _.inner.tryGetU128Le(); }
    pub fn tryGetU128Ne(*_): TryGetU128Result { return _.inner.tryGetU128Ne(); }
    pub fn tryGetI128(*_): TryGetI128Result { return _.inner.tryGetI128(); }
    pub fn tryGetI128Le(*_): TryGetI128Result { return _.inner.tryGetI128Le(); }
    pub fn tryGetI128Ne(*_): TryGetI128Result { return _.inner.tryGetI128Ne(); }
    pub fn tryGetUint(*_, nbytes: usize): TryGetU64Result { return _.inner.tryGetUint(nbytes); }
    pub fn tryGetUintLe(*_, nbytes: usize): TryGetU64Result { return _.inner.tryGetUintLe(nbytes); }
    pub fn tryGetUintNe(*_, nbytes: usize): TryGetU64Result { return _.inner.tryGetUintNe(nbytes); }
    pub fn tryGetInt(*_, nbytes: usize): TryGetI64Result { return _.inner.tryGetInt(nbytes); }
    pub fn tryGetIntLe(*_, nbytes: usize): TryGetI64Result { return _.inner.tryGetIntLe(nbytes); }
    pub fn tryGetIntNe(*_, nbytes: usize): TryGetI64Result { return _.inner.tryGetIntNe(nbytes); }
    pub fn tryGetF32(*_): TryGetF32Result { return _.inner.tryGetF32(); }
    pub fn tryGetF32Le(*_): TryGetF32Result { return _.inner.tryGetF32Le(); }
    pub fn tryGetF32Ne(*_): TryGetF32Result { return _.inner.tryGetF32Ne(); }
    pub fn tryGetF64(*_): TryGetF64Result { return _.inner.tryGetF64(); }
    pub fn tryGetF64Le(*_): TryGetF64Result { return _.inner.tryGetF64Le(); }
    pub fn tryGetF64Ne(*_): TryGetF64Result { return _.inner.tryGetF64Ne(); }
}

impl Buf for DerefBuf {
    pub fn remaining(): usize { return _.inner.remaining(); }
    pub fn chunk(): []const u8 { return _.inner.chunk(); }
    pub fn advance(*_, cnt: usize) { _.inner.advance(cnt); }
    pub fn hasRemaining(): bool { return _.inner.hasRemaining(); }
    pub fn copyToSlice(*_, dst: []u8): bool { return _.inner.copyToSlice(dst); }
    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult { return _.inner.tryCopyToSlice(dst); }
}
