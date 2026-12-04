// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::bytes — Zero-copy immutable `Bytes` container with vtable/storage modes
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/bytes.rs`.

import {
    FEATURE_STD,
    IoSlice,
    Ordering,
    SliceRange,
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
    eqSlices,
    cmpSlices,
    fnv1aHashBytes,
    minUsize,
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
import { Buf } from "./buf.cp";

/// Maximum inline byte buffer size for owned `Bytes` values created via `copyFromSlice`.
pub const BYTES_INLINE_CAP: usize = 512;

/// Backing storage classification mirroring `bytes::Bytes` vtable kinds
/// (`STATIC_VTABLE`, `PROMOTABLE_EVEN_VTABLE`, `SHARED_VTABLE`, `OWNED_VTABLE`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BytesStorageKind {
    /// Static/borrowed slice view (`Bytes::from_static`).
    Static,
    /// Inline owned byte buffer (`Bytes::copy_from_slice` / frozen `BytesMut`).
    Inline,
    /// Shared reference-counted backing buffer (`SHARED_VTABLE`).
    Shared,
    /// Custom owner backing (`Bytes::from_owner`).
    Owned,
}

/// Vtable descriptor mirroring `bytes::Vtable` from `src/bytes.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BytesVtable {
    pub kind: BytesStorageKind,
    pub supports_unique_check: bool,
    pub supports_to_mut: bool,

    /// Vtable for static slices (`STATIC_VTABLE`).
    pub static fn staticVtable(): BytesVtable {
        return BytesVtable {
            kind: BytesStorageKind.Static,
            supports_unique_check: false,
            supports_to_mut: false,
        };
    }

    /// Vtable for inline owned buffers.
    pub static fn inlineVtable(): BytesVtable {
        return BytesVtable {
            kind: BytesStorageKind.Inline,
            supports_unique_check: true,
            supports_to_mut: true,
        };
    }

    /// Vtable for shared ref-counted buffers (`SHARED_VTABLE`).
    pub static fn sharedVtable(): BytesVtable {
        return BytesVtable {
            kind: BytesStorageKind.Shared,
            supports_unique_check: true,
            supports_to_mut: true,
        };
    }

    /// Vtable for custom-owner buffers (`OWNED_VTABLE`).
    pub static fn ownedVtable(): BytesVtable {
        return BytesVtable {
            kind: BytesStorageKind.Owned,
            supports_unique_check: false,
            supports_to_mut: false,
        };
    }
}

/// A cheaply cloneable and sliceable chunk of contiguous memory.
///
/// `Bytes` is an efficient container for storing and operating on contiguous
/// slices of memory. It is intended for use primarily in networking code, but
/// could have applications elsewhere as well.
///
/// `Bytes` values facilitate zero-copy network programming by allowing multiple
/// `Bytes` objects to point to the same underlying memory.
///
/// Mirrors `bytes::Bytes` from `src/bytes.rs`.
pub struct Bytes {
    pub storage_kind: BytesStorageKind,
    pub static_data: []const u8,
    pub inline_buf: [512]u8,
    pub start: usize,
    pub end: usize,
    pub ref_cnt: u32,

    /// Creates a new empty `Bytes`.
    ///
    /// This will not allocate and the returned `Bytes` handle will be empty.
    pub static fn new(): Bytes {
        const empty_str: string = "";
        return Bytes {
            storage_kind: BytesStorageKind.Static,
            static_data: empty_str,
            inline_buf: undefined,
            start: 0,
            end: 0,
            ref_cnt: 1,
        };
    }

    /// Creates a new `Bytes` instance from a static slice without copying.
    ///
    /// Mirrors `Bytes::from_static(&'static [u8])`.
    pub static fn fromStatic(data: []const u8): Bytes {
        return Bytes {
            storage_kind: BytesStorageKind.Static,
            static_data: data,
            inline_buf: undefined,
            start: 0,
            end: data.len,
            ref_cnt: 1,
        };
    }

    /// Creates a new `Bytes` instance from a static string slice.
    ///
    /// Mirrors `impl From<&'static str> for Bytes`.
    pub static fn fromStr(s: string): Bytes {
        return Bytes.fromStatic(s);
    }

    /// Creates a new `Bytes` instance by copying `data` into an owned inline buffer.
    ///
    /// If `data.len > BYTES_INLINE_CAP`, falls back to referencing `data` directly.
    /// Mirrors `Bytes::copy_from_slice(&[u8])`.
    pub static fn copyFromSlice(data: []const u8): Bytes {
        if (data.len == 0) {
            return Bytes.new();
        }
        if (data.len > BYTES_INLINE_CAP) {
            return Bytes.fromStatic(data);
        }
        let b = Bytes {
            storage_kind: BytesStorageKind.Inline,
            static_data: data,
            inline_buf: undefined,
            start: 0,
            end: data.len,
            ref_cnt: 1,
        };
        bytesCopySlice(b.inline_buf[0..data.len], data, data.len);
        return b;
    }

    /// Creates a new `Bytes` instance with `Owned` storage mode mirroring `Bytes::from_owner`.
    pub static fn fromOwner(data: []const u8): Bytes {
        return Bytes {
            storage_kind: BytesStorageKind.Owned,
            static_data: data,
            inline_buf: undefined,
            start: 0,
            end: data.len,
            ref_cnt: 1,
        };
    }

    /// Return the vtable metadata for this `Bytes` instance.
    pub fn vtable(): BytesVtable {
        if (_.storage_kind == BytesStorageKind.Static) {
            return BytesVtable.staticVtable();
        }
        if (_.storage_kind == BytesStorageKind.Inline) {
            return BytesVtable.inlineVtable();
        }
        if (_.storage_kind == BytesStorageKind.Shared) {
            return BytesVtable.sharedVtable();
        }
        return BytesVtable.ownedVtable();
    }

    /// Returns the number of bytes contained in this `Bytes`.
    pub fn len(): usize {
        if (_.end <= _.start) { return 0; }
        return _.end - _.start;
    }

    /// Returns `true` if the `Bytes` has a length of 0.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns `true` if this is the only reference to the underlying data.
    ///
    /// Mirrors `Bytes::is_unique(&self) -> bool`.
    pub fn isUnique(): bool {
        if (_.storage_kind == BytesStorageKind.Static || _.storage_kind == BytesStorageKind.Owned) {
            return false;
        }
        return _.ref_cnt <= 1;
    }

    /// Returns a contiguous slice of the bytes contained in this `Bytes`.
    pub fn asSlice(): []const u8 {
        if (_.storage_kind == BytesStorageKind.Inline) {
            return _.inline_buf[_.start.._.end];
        }
        return _.static_data[_.start.._.end];
    }

    /// Read a byte at index `idx`, returning `0` if out of bounds.
    pub fn byteAt(idx: usize): u8 {
        const s = _.asSlice();
        if (idx >= s.len) { return 0; }
        return s[idx];
    }

    /// Returns a slice of `self` for the half-open range `[begin, end)`.
    ///
    /// Mirrors `Bytes::slice(range)`.
    pub fn slice(begin: usize, end: usize): Bytes {
        return _.sliceRange(SliceRange.range(begin, end));
    }

    /// Returns a slice of `self` for the provided generalized `SliceRange`.
    ///
    /// Mirrors `Bytes::slice(&self, range: impl RangeBounds<usize>) -> Self`.
    pub fn sliceRange(r: SliceRange): Bytes {
        const cur_len = _.len();
        const res = r.resolve(cur_len);
        if (!res.ok || res.begin == res.end) {
            return Bytes.new();
        }
        let out = Bytes {
            storage_kind: _.storage_kind,
            static_data: _.static_data,
            inline_buf: _.inline_buf,
            start: _.start + res.begin,
            end: _.start + res.end,
            ref_cnt: _.ref_cnt + 1,
        };
        return out;
    }

    /// Splits the bytes into two at the given index `at`.
    ///
    /// Afterwards `self` contains elements `[0, at)`, and the returned `Bytes`
    /// contains elements `[at, len)`.
    ///
    /// Mirrors `Bytes::split_off(&mut self, at: usize) -> Self`.
    pub fn splitOff(*_, at: usize): Bytes {
        const cur_len = _.len();
        if (at >= cur_len) {
            return Bytes.new();
        }
        if (at == 0) {
            let ret = Bytes {
                storage_kind: _.storage_kind,
                static_data: _.static_data,
                inline_buf: _.inline_buf,
                start: _.start,
                end: _.end,
                ref_cnt: _.ref_cnt,
            };
            _.end = _.start;
            return ret;
        }
        let ret = Bytes {
            storage_kind: _.storage_kind,
            static_data: _.static_data,
            inline_buf: _.inline_buf,
            start: _.start + at,
            end: _.end,
            ref_cnt: _.ref_cnt + 1,
        };
        _.end = _.start + at;
        return ret;
    }

    /// Splits the bytes into two at the given index `at`.
    ///
    /// Afterwards `self` contains elements `[at, len)`, and the returned `Bytes`
    /// contains elements `[0, at)`.
    ///
    /// Mirrors `Bytes::split_to(&mut self, at: usize) -> Self`.
    pub fn splitTo(*_, at: usize): Bytes {
        const cur_len = _.len();
        if (at == 0) {
            return Bytes.new();
        }
        const split_at = minUsize(at, cur_len);
        let ret = Bytes {
            storage_kind: _.storage_kind,
            static_data: _.static_data,
            inline_buf: _.inline_buf,
            start: _.start,
            end: _.start + split_at,
            ref_cnt: _.ref_cnt + 1,
        };
        _.start += split_at;
        return ret;
    }

    /// Shortens the buffer, keeping the first `new_len` bytes and dropping the rest.
    ///
    /// Mirrors `Bytes::truncate(&mut self, len: usize)`.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len()) {
            _.end = _.start + new_len;
        }
    }

    /// Clears the buffer, removing all data.
    ///
    /// Mirrors `Bytes::clear(&mut self)`.
    pub fn clear(*_) {
        _.end = _.start;
    }

    /// Shallow-clone this `Bytes` handle (incrementing logical refcount).
    pub fn cloneBytes(): Bytes {
        return Bytes {
            storage_kind: _.storage_kind,
            static_data: _.static_data,
            inline_buf: _.inline_buf,
            start: _.start,
            end: _.end,
            ref_cnt: _.ref_cnt + 1,
        };
    }

    /// Copy the first `n` bytes as a new `Bytes` and advance `self` by `n`.
    ///
    /// Mirrors `Buf::copy_to_bytes(&mut self, len: usize) -> Bytes`.
    pub fn copyToBytes(*_, n: usize): Bytes {
        return _.splitTo(n);
    }

    /// Compare two `Bytes` values for bytewise equality (`PartialEq`).
    pub fn eqBytes(other: Bytes): bool {
        return eqSlices(_.asSlice(), other.asSlice());
    }

    /// Compare this `Bytes` with a byte slice (`PartialEq<[u8]>`).
    pub fn eqSlice(other: []const u8): bool {
        return eqSlices(_.asSlice(), other);
    }

    /// Lexicographically compare two `Bytes` values (`Ord`).
    pub fn cmpBytes(other: Bytes): Ordering {
        return cmpSlices(_.asSlice(), other.asSlice());
    }

    /// Lexicographically compare this `Bytes` with a byte slice (`PartialOrd<[u8]>`).
    pub fn cmpSlice(other: []const u8): Ordering {
        return cmpSlices(_.asSlice(), other);
    }

    /// Compute the 64-bit FNV-1a hash of the bytes (`Hash`).
    pub fn hashBytes(): u64 {
        return fnv1aHashBytes(_.asSlice());
    }

    /// Return `true` if this `Bytes` starts with `prefix`.
    pub fn startsWith(prefix: []const u8): bool {
        const s = _.asSlice();
        if (prefix.len > s.len) { return false; }
        return eqSlices(s[0..prefix.len], prefix);
    }

    /// Return `true` if this `Bytes` ends with `suffix`.
    pub fn endsWith(suffix: []const u8): bool {
        const s = _.asSlice();
        if (suffix.len > s.len) { return false; }
        return eqSlices(s[(s.len - suffix.len)..s.len], suffix);
    }

    /// Populate `dst` with vectored I/O slices mirroring `Buf::chunks_vectored`.
    @cfg(FEATURE_STD)
    pub fn chunksVectored(dst: []IoSlice): usize {
        if (dst.len == 0 || _.isEmpty()) { return 0; }
        dst[0] = IoSlice.new(_.asSlice());
        return 1;
    }

    // ------------------------------------------------------------------------
    // Primitive `Buf` `get_*` / `try_get_*` readers on `Bytes`
    // ------------------------------------------------------------------------

    pub fn tryGetU8(*_): TryGetU8Result {
        const rem = _.len();
        if (rem < 1) { return TryGetU8Result.failure(1, rem); }
        const s = _.asSlice();
        const v = s[0];
        _.start += 1;
        return TryGetU8Result.success(v);
    }

    pub fn tryGetI8(*_): TryGetI8Result {
        const r = _.tryGetU8();
        if (!r.ok) { return TryGetI8Result.failure(r.err.requested, r.err.available); }
        const v: i8 = @bitCast(r.val);
        return TryGetI8Result.success(v);
    }

    pub fn tryGetU16(*_): TryGetU16Result {
        const rem = _.len();
        if (rem < 2) { return TryGetU16Result.failure(2, rem); }
        const s = _.asSlice();
        const v = decodeU16Be(s[0..2]);
        _.start += 2;
        return TryGetU16Result.success(v);
    }

    pub fn tryGetU16Le(*_): TryGetU16Result {
        const rem = _.len();
        if (rem < 2) { return TryGetU16Result.failure(2, rem); }
        const s = _.asSlice();
        const v = decodeU16Le(s[0..2]);
        _.start += 2;
        return TryGetU16Result.success(v);
    }

    pub fn tryGetU16Ne(*_): TryGetU16Result {
        const rem = _.len();
        if (rem < 2) { return TryGetU16Result.failure(2, rem); }
        const s = _.asSlice();
        const v = decodeU16Ne(s[0..2]);
        _.start += 2;
        return TryGetU16Result.success(v);
    }

    pub fn tryGetI16(*_): TryGetI16Result {
        const r = _.tryGetU16();
        if (!r.ok) { return TryGetI16Result.failure(r.err.requested, r.err.available); }
        const v: i16 = @bitCast(r.val);
        return TryGetI16Result.success(v);
    }

    pub fn tryGetI16Le(*_): TryGetI16Result {
        const r = _.tryGetU16Le();
        if (!r.ok) { return TryGetI16Result.failure(r.err.requested, r.err.available); }
        const v: i16 = @bitCast(r.val);
        return TryGetI16Result.success(v);
    }

    pub fn tryGetU32(*_): TryGetU32Result {
        const rem = _.len();
        if (rem < 4) { return TryGetU32Result.failure(4, rem); }
        const s = _.asSlice();
        const v = decodeU32Be(s[0..4]);
        _.start += 4;
        return TryGetU32Result.success(v);
    }

    pub fn tryGetU32Le(*_): TryGetU32Result {
        const rem = _.len();
        if (rem < 4) { return TryGetU32Result.failure(4, rem); }
        const s = _.asSlice();
        const v = decodeU32Le(s[0..4]);
        _.start += 4;
        return TryGetU32Result.success(v);
    }

    pub fn tryGetU32Ne(*_): TryGetU32Result {
        const rem = _.len();
        if (rem < 4) { return TryGetU32Result.failure(4, rem); }
        const s = _.asSlice();
        const v = decodeU32Ne(s[0..4]);
        _.start += 4;
        return TryGetU32Result.success(v);
    }

    pub fn tryGetI32(*_): TryGetI32Result {
        const r = _.tryGetU32();
        if (!r.ok) { return TryGetI32Result.failure(r.err.requested, r.err.available); }
        const v: i32 = @bitCast(r.val);
        return TryGetI32Result.success(v);
    }

    pub fn tryGetI32Le(*_): TryGetI32Result {
        const r = _.tryGetU32Le();
        if (!r.ok) { return TryGetI32Result.failure(r.err.requested, r.err.available); }
        const v: i32 = @bitCast(r.val);
        return TryGetI32Result.success(v);
    }

    pub fn tryGetU64(*_): TryGetU64Result {
        const rem = _.len();
        if (rem < 8) { return TryGetU64Result.failure(8, rem); }
        const s = _.asSlice();
        const v = decodeU64Be(s[0..8]);
        _.start += 8;
        return TryGetU64Result.success(v);
    }

    pub fn tryGetU64Le(*_): TryGetU64Result {
        const rem = _.len();
        if (rem < 8) { return TryGetU64Result.failure(8, rem); }
        const s = _.asSlice();
        const v = decodeU64Le(s[0..8]);
        _.start += 8;
        return TryGetU64Result.success(v);
    }

    pub fn tryGetU64Ne(*_): TryGetU64Result {
        const rem = _.len();
        if (rem < 8) { return TryGetU64Result.failure(8, rem); }
        const s = _.asSlice();
        const v = decodeU64Ne(s[0..8]);
        _.start += 8;
        return TryGetU64Result.success(v);
    }

    pub fn tryGetI64(*_): TryGetI64Result {
        const r = _.tryGetU64();
        if (!r.ok) { return TryGetI64Result.failure(r.err.requested, r.err.available); }
        const v: i64 = @bitCast(r.val);
        return TryGetI64Result.success(v);
    }

    pub fn tryGetI64Le(*_): TryGetI64Result {
        const r = _.tryGetU64Le();
        if (!r.ok) { return TryGetI64Result.failure(r.err.requested, r.err.available); }
        const v: i64 = @bitCast(r.val);
        return TryGetI64Result.success(v);
    }

    pub fn tryGetU128(*_): TryGetU128Result {
        const rem = _.len();
        if (rem < 16) { return TryGetU128Result.failure(16, rem); }
        const s = _.asSlice();
        const v = decodeU128Be(s[0..16]);
        _.start += 16;
        return TryGetU128Result.success(v);
    }

    pub fn tryGetU128Le(*_): TryGetU128Result {
        const rem = _.len();
        if (rem < 16) { return TryGetU128Result.failure(16, rem); }
        const s = _.asSlice();
        const v = decodeU128Le(s[0..16]);
        _.start += 16;
        return TryGetU128Result.success(v);
    }

    pub fn tryGetI128(*_): TryGetI128Result {
        const r = _.tryGetU128();
        if (!r.ok) { return TryGetI128Result.failure(r.err.requested, r.err.available); }
        const v: i128 = @bitCast(r.val);
        return TryGetI128Result.success(v);
    }

    pub fn tryGetF32(*_): TryGetF32Result {
        const r = _.tryGetU32();
        if (!r.ok) { return TryGetF32Result.failure(r.err.requested, r.err.available); }
        return TryGetF32Result.success(f32FromBits(r.val));
    }

    pub fn tryGetF32Le(*_): TryGetF32Result {
        const r = _.tryGetU32Le();
        if (!r.ok) { return TryGetF32Result.failure(r.err.requested, r.err.available); }
        return TryGetF32Result.success(f32FromBits(r.val));
    }

    pub fn tryGetF64(*_): TryGetF64Result {
        const r = _.tryGetU64();
        if (!r.ok) { return TryGetF64Result.failure(r.err.requested, r.err.available); }
        return TryGetF64Result.success(f64FromBits(r.val));
    }

    pub fn tryGetF64Le(*_): TryGetF64Result {
        const r = _.tryGetU64Le();
        if (!r.ok) { return TryGetF64Result.failure(r.err.requested, r.err.available); }
        return TryGetF64Result.success(f64FromBits(r.val));
    }

    pub fn getU8(*_): u8 { const r = _.tryGetU8(); return if (r.ok) r.val else 0; }
    pub fn getI8(*_): i8 { const r = _.tryGetI8(); return if (r.ok) r.val else 0; }
    pub fn getU16(*_): u16 { const r = _.tryGetU16(); return if (r.ok) r.val else 0; }
    pub fn getU16Le(*_): u16 { const r = _.tryGetU16Le(); return if (r.ok) r.val else 0; }
    pub fn getU16Ne(*_): u16 { const r = _.tryGetU16Ne(); return if (r.ok) r.val else 0; }
    pub fn getI16(*_): i16 { const r = _.tryGetI16(); return if (r.ok) r.val else 0; }
    pub fn getI16Le(*_): i16 { const r = _.tryGetI16Le(); return if (r.ok) r.val else 0; }
    pub fn getU32(*_): u32 { const r = _.tryGetU32(); return if (r.ok) r.val else 0; }
    pub fn getU32Le(*_): u32 { const r = _.tryGetU32Le(); return if (r.ok) r.val else 0; }
    pub fn getU32Ne(*_): u32 { const r = _.tryGetU32Ne(); return if (r.ok) r.val else 0; }
    pub fn getI32(*_): i32 { const r = _.tryGetI32(); return if (r.ok) r.val else 0; }
    pub fn getI32Le(*_): i32 { const r = _.tryGetI32Le(); return if (r.ok) r.val else 0; }
    pub fn getU64(*_): u64 { const r = _.tryGetU64(); return if (r.ok) r.val else 0; }
    pub fn getU64Le(*_): u64 { const r = _.tryGetU64Le(); return if (r.ok) r.val else 0; }
    pub fn getU64Ne(*_): u64 { const r = _.tryGetU64Ne(); return if (r.ok) r.val else 0; }
    pub fn getI64(*_): i64 { const r = _.tryGetI64(); return if (r.ok) r.val else 0; }
    pub fn getI64Le(*_): i64 { const r = _.tryGetI64Le(); return if (r.ok) r.val else 0; }
    pub fn getU128(*_): u128 { const r = _.tryGetU128(); return if (r.ok) r.val else 0; }
    pub fn getU128Le(*_): u128 { const r = _.tryGetU128Le(); return if (r.ok) r.val else 0; }
    pub fn getI128(*_): i128 { const r = _.tryGetI128(); return if (r.ok) r.val else 0; }
    pub fn getF32(*_): f32 { const r = _.tryGetF32(); return if (r.ok) r.val else 0.0; }
    pub fn getF32Le(*_): f32 { const r = _.tryGetF32Le(); return if (r.ok) r.val else 0.0; }
    pub fn getF64(*_): f64 { const r = _.tryGetF64(); return if (r.ok) r.val else 0.0; }
    pub fn getF64Le(*_): f64 { const r = _.tryGetF64Le(); return if (r.ok) r.val else 0.0; }
}

impl Buf for Bytes {
    pub fn remaining(): usize {
        return _.len();
    }

    pub fn chunk(): []const u8 {
        return _.asSlice();
    }

    pub fn advance(*_, cnt: usize) {
        const step = minUsize(cnt, _.len());
        _.start += step;
    }

    pub fn hasRemaining(): bool {
        return _.len() > 0;
    }

    pub fn copyToSlice(*_, dst: []u8): bool {
        if (dst.len > _.len()) { return false; }
        const s = _.asSlice();
        bytesCopySlice(dst, s[0..dst.len], dst.len);
        _.start += dst.len;
        return true;
    }

    pub fn tryCopyToSlice(*_, dst: []u8): TryGetUnitResult {
        const rem = _.len();
        if (dst.len > rem) {
            return TryGetUnitResult.failure(dst.len, rem);
        }
        const s = _.asSlice();
        bytesCopySlice(dst, s[0..dst.len], dst.len);
        _.start += dst.len;
        return TryGetUnitResult.success();
    }
}
