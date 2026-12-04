// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// High-level invariant-tracked pointer (`Ptr`) and element iterator (`PtrIter`).
// Mirrors `zerocopy/src/pointer/ptr.rs`.

import {
    NonZeroUsize,
    isAlignedTo,
    copyBytes,
    zeroBytes,
    AsAddress,
} from "./util.cp";
import { DstLayout, CastType } from "./layout.cp";
import {
    AlignmentError,
    SizeError,
    ValidityError,
    CastError,
    ConvertError,
    CastResult,
    ConvertResult,
} from "./error.cp";
import {
    AliasingKind,
    AlignmentKind,
    ValidityKind,
    InvariantSet,
    Invariants,
    isSubValidity,
} from "./pointer_invariant.cp";
import { PtrInner, PtrInnerSplit } from "./pointer_inner.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Result of splitting a `Ptr` into two non-overlapping `Ptr` halves.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PtrSplit {
    /// Leading prefix pointer.
    pub left: Ptr,
    /// Trailing suffix pointer.
    pub right: Ptr,
}

/// A raw pointer with more restrictions (`zerocopy::pointer::Ptr<'a, T, I>`).
///
/// `Ptr` tracks three orthogonal safety invariants in its `invariants` bundle:
/// - **Aliasing**: `Exclusive`, `Shared`, or `Any`
/// - **Alignment**: `Aligned` or `Unaligned`
/// - **Validity**: `Valid`, `Initialized`, `AsInitialized`, or `Uninit`
///
/// All casting, splitting, reading, writing, and transmutation operations validate
/// these invariants before exposing bytes or values.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ptr {
    /// Low-level non-null pointer + layout + byte span.
    pub inner: PtrInner,
    /// Active safety invariants `(Aliasing, Alignment, Validity)`.
    pub invariants: InvariantSet,

    /// Constructs a `Ptr` from a read-only byte slice with `(Shared, Unaligned, Initialized)`.
    pub static fn fromBytes(buf: []const u8): Ptr {
        return Ptr {
            inner: PtrInner.fromConstBytes(buf),
            invariants: InvariantSet.sharedBytes(),
        };
    }

    /// Constructs a `Ptr` from a mutable byte slice with `(Exclusive, Unaligned, Initialized)`.
    pub static fn fromBytesMut(buf: []u8): Ptr {
        return Ptr {
            inner: PtrInner.fromMutBytes(buf),
            invariants: InvariantSet.exclusiveBytes(),
        };
    }

    /// Constructs a `Ptr` from an aligned shared reference view `(Shared, Aligned, Valid)`.
    pub static fn fromRefBytes(buf: []const u8, layout: DstLayout): Ptr {
        let p_inner = PtrInner.fromConstBytes(buf);
        p_inner.layout = layout;
        return Ptr {
            inner: p_inner,
            invariants: InvariantSet.sharedRef(),
        };
    }

    /// Constructs a `Ptr` from an aligned exclusive reference view `(Exclusive, Aligned, Valid)`.
    pub static fn fromMutBytes(buf: []u8, layout: DstLayout): Ptr {
        let p_inner = PtrInner.fromMutBytes(buf);
        p_inner.layout = layout;
        return Ptr {
            inner: p_inner,
            invariants: InvariantSet.exclusiveRef(),
        };
    }

    /// Constructs a `Ptr` from an uninitialized mutable buffer `(Exclusive, Unaligned, Uninit)`.
    pub static fn fromUninitBytes(buf: []u8): Ptr {
        return Ptr {
            inner: PtrInner.fromMutBytes(buf),
            invariants: InvariantSet.exclusiveUninit(),
        };
    }

    /// Constructs a dangling aligned `Ptr` for a zero-sized `layout`.
    pub static fn dangling(layout: DstLayout): Ptr {
        return Ptr {
            inner: PtrInner.dangling(layout),
            invariants: InvariantSet.sharedRef(),
        };
    }

    /// Returns the underlying `PtrInner`.
    pub fn asInner(): PtrInner {
        return _.inner;
    }

    /// Returns the active `InvariantSet`.
    pub fn getInvariants(): InvariantSet {
        return _.invariants;
    }

    /// Returns the memory address of the referent.
    pub fn address(): usize {
        return _.inner.asAddr();
    }

    /// Returns the byte length of the referent.
    pub fn byteLen(): usize {
        return _.inner.byteLen();
    }

    /// Returns the trailing slice element count.
    pub fn len(): usize {
        return _.inner.trailingSliceLen();
    }

    /// Returns `true` if `byteLen() == 0`.
    pub fn isEmpty(): bool {
        return _.inner.byteLen() == 0;
    }

    /// Returns `true` if this `Ptr` has `Exclusive` aliasing.
    pub fn isExclusive(): bool {
        return _.invariants.aliasing == AliasingKind.Exclusive;
    }

    /// Returns `true` if this `Ptr` has `Aligned` alignment invariant.
    pub fn isAlignedInvariant(): bool {
        return _.invariants.alignment == AlignmentKind.Aligned;
    }

    /// Returns `true` if the referent is guaranteed `Initialized` or `Valid`.
    pub fn isInitialized(): bool {
        return isSubValidity(_.invariants.validity, ValidityKind.Initialized);
    }

    /// Returns `true` if the referent is guaranteed bit-`Valid`.
    pub fn isValid(): bool {
        return _.invariants.validity == ValidityKind.Valid;
    }

    /// Weakens the alignment invariant to `Unaligned` (`Ptr::forget_aligned`).
    pub fn forgetAligned(): Ptr {
        return Ptr {
            inner: _.inner,
            invariants: _.invariants.forgetAligned(),
        };
    }

    /// Weakens the aliasing invariant to `Shared` (`Ptr::forget_exclusive`).
    pub fn forgetExclusive(): Ptr {
        return Ptr {
            inner: _.inner,
            invariants: _.invariants.forgetExclusive(),
        };
    }

    /// Reborrows this `Ptr` as a shared `Ptr` (`Ptr::reborrow`).
    pub fn reborrow(): Ptr {
        return _.forgetExclusive();
    }

    /// Weakens or updates validity invariant (`Ptr::recall_validity` / `Ptr::assume_validity`).
    pub fn assumeValidity(new_validity: ValidityKind): Ptr {
        return Ptr {
            inner: _.inner,
            invariants: _.invariants.withValidity(new_validity),
        };
    }

    /// Checks runtime alignment for `_.inner.layout` and upgrades the alignment invariant
    /// to `Aligned`, or returns `AlignmentError` (`Ptr::bikeshed_recall_aligned` / `try_align`).
    pub fn tryAlign(target_layout: DstLayout, dst_name: string): AlignmentError? {
        return _.inner.validateAlignment(target_layout, dst_name);
    }

    /// Returns an aligned `Ptr` if `address()` satisfies `target_layout.alignBytes()`,
    /// otherwise `null`.
    pub fn asAlignedFor(target_layout: DstLayout): Ptr? {
        if (!_.inner.isAlignedToBytes(target_layout.alignBytes())) {
            return null;
        }
        return Ptr {
            inner: _.inner,
            invariants: _.invariants.assumeAligned(),
        };
    }

    /// Exposes the referent as a read-only byte slice if `Initialized` or `Valid` (`Ptr::as_bytes`).
    pub fn asBytes(): ([]const u8)? {
        if (!_.isInitialized()) { return null; }
        return _.inner.asConstBytes();
    }

    /// Exposes the referent as a mutable byte slice if `Exclusive` and `Initialized`/`Valid`
    /// (`Ptr::as_bytes_mut`).
    pub fn asBytesMut(): ([]u8)? {
        if (!_.isExclusive() || !_.isInitialized()) { return null; }
        return _.inner.asMutBytes();
    }

    /// Zeroes all bytes in the referent and upgrades validity to `Initialized` (`Ptr::zero`).
    pub fn zero(*_): bool {
        if (!_.isExclusive()) { return false; }
        if (!_.inner.zeroAll()) { return false; }
        _.invariants = _.invariants.withValidity(ValidityKind.Initialized);
        return true;
    }

    /// Writes `src` bytes into this exclusive `Ptr` and marks it `Initialized`.
    pub fn writeBytes(*_, src: []const u8): bool {
        if (!_.isExclusive()) { return false; }
        const mut_opt = _.inner.asMutBytes();
        if (dst := mut_opt) {
            if (dst.len < src.len) { return false; }
            if (!copyBytes(dst, src)) { return false; }
            if (src.len == dst.len) {
                _.invariants = _.invariants.withValidity(ValidityKind.Initialized);
            }
            return true;
        }
        return false;
    }

    /// Reads an unaligned `u16` (native little-endian) from the front of this `Ptr`
    /// (`Ptr::read_unaligned`).
    pub fn readUnalignedU16(): u16? {
        if (!_.isInitialized()) { return null; }
        const b = _.inner.asConstBytes();
        if (b.len < 2) { return null; }
        return (b[0] as u16) | ((b[1] as u16) << 8);
    }

    /// Reads an unaligned `u32` (native little-endian) from the front of this `Ptr`.
    pub fn readUnalignedU32(): u32? {
        if (!_.isInitialized()) { return null; }
        const b = _.inner.asConstBytes();
        if (b.len < 4) { return null; }
        return (b[0] as u32)
            | ((b[1] as u32) << 8)
            | ((b[2] as u32) << 16)
            | ((b[3] as u32) << 24);
    }

    /// Reads an unaligned `u64` (native little-endian) from the front of this `Ptr`.
    pub fn readUnalignedU64(): u64? {
        if (!_.isInitialized()) { return null; }
        const b = _.inner.asConstBytes();
        if (b.len < 8) { return null; }
        let out: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out = out | ((b[i] as u64) << ((i * 8) as u6));
        }
        return out;
    }

    /// Reads an aligned `u32` (requires `Aligned` invariant or aligned address).
    pub fn readAlignedU32(): u32? {
        if (!_.inner.isAlignedToBytes(4)) { return null; }
        return _.readUnalignedU32();
    }

    /// Reads an aligned `u64` (requires `Aligned` invariant or aligned address).
    pub fn readAlignedU64(): u64? {
        if (!_.inner.isAlignedToBytes(8)) { return null; }
        return _.readUnalignedU64();
    }

    /// Casts this `Ptr` into `target_layout` with exact size and alignment checks
    /// (`Ptr::try_cast_into_no_leftover`).
    pub fn tryCastIntoNoLeftover(target_layout: DstLayout, dst_name: string): CastResult<Ptr> {
        const align_err = _.inner.validateAlignment(target_layout, dst_name);
        if (ae := align_err) {
            return CastResult<Ptr>.fromErr(CastError.Alignment { err: ae }, _);
        }
        const cast_opt = _.inner.castUnsizedExact(target_layout);
        if (cast_inner := cast_opt) {
            const out = Ptr {
                inner: cast_inner,
                invariants: _.invariants.assumeAligned(),
            };
            return CastResult<Ptr>.fromOk(out);
        }
        return CastResult<Ptr>.fromErr(
            CastError.Size { err: target_layout.makeSizeError(_.inner.byteLen(), true, dst_name) },
            _,
        );
    }

    /// Casts a prefix or suffix of this `Ptr` into `target_layout`, returning `(casted, rest)`
    /// (`Ptr::try_cast_into`).
    pub fn tryCastInto(target_layout: DstLayout, cast_type: CastType, dst_name: string): CastResult<PtrSplit> {
        const split_opt = _.inner.splitForLayout(target_layout, cast_type);
        if (sp := split_opt) {
            const target_inner = if (cast_type == CastType.Prefix) sp.left else sp.right;
            const align_err = target_inner.validateAlignment(target_layout, dst_name);
            if (ae := align_err) {
                return CastResult<PtrSplit>.fromErr(
                    CastError.Alignment { err: ae },
                    PtrSplit { left: _, right: _ },
                );
            }
            const left_ptr = Ptr {
                inner: sp.left,
                invariants: if (cast_type == CastType.Prefix) _.invariants.assumeAligned() else _.invariants.forgetAligned(),
            };
            const right_ptr = Ptr {
                inner: sp.right,
                invariants: if (cast_type == CastType.Suffix) _.invariants.assumeAligned() else _.invariants.forgetAligned(),
            };
            return CastResult<PtrSplit>.fromOk(PtrSplit { left: left_ptr, right: right_ptr });
        }
        return CastResult<PtrSplit>.fromErr(
            CastError.Size { err: target_layout.makeSizeError(_.inner.byteLen(), false, dst_name) },
            PtrSplit { left: _, right: _ },
        );
    }

    /// Splits this `Ptr` at byte offset `mid` (`Ptr::split_at`).
    pub fn splitAt(mid: usize): PtrSplit? {
        const sp_opt = _.inner.splitAtBytes(mid);
        if (sp := sp_opt) {
            return PtrSplit {
                left: Ptr { inner: sp.left, invariants: _.invariants.forgetAligned() },
                right: Ptr { inner: sp.right, invariants: _.invariants.forgetAligned() },
            };
        }
        return null;
    }

    /// Projects a field sub-`Ptr` at `field_offset` with `field_layout` (`Ptr::project`).
    pub fn project(field_offset: usize, field_layout: DstLayout): Ptr? {
        const proj_opt = _.inner.projectField(field_offset, field_layout);
        if (pi := proj_opt) {
            const aligned = pi.isAlignedToBytes(field_layout.alignBytes());
            const inv = if (aligned) _.invariants.assumeAligned() else _.invariants.forgetAligned();
            return Ptr { inner: pi, invariants: inv };
        }
        return null;
    }

    /// Creates an iterator over fixed-size chunks of `elem_layout` (`Ptr::iter`).
    pub fn iterElems(elem_layout: DstLayout): PtrIter {
        const stride = elem_layout.minSize();
        const total = if (stride == 0) 0 else (_.inner.byteLen() / stride);
        return PtrIter {
            base: _,
            elem_layout: elem_layout,
            stride: stride,
            index: 0,
            total_elems: total,
        };
    }
}

impl AsAddress for Ptr {
    fn addr(): usize {
        return _.inner.raw_addr;
    }
}

impl Invariants for Ptr {
    fn aliasingKind(): AliasingKind { return _.invariants.aliasing; }
    fn alignmentKind(): AlignmentKind { return _.invariants.alignment; }
    fn validityKind(): ValidityKind { return _.invariants.validity; }
}

/// Iterator over element sub-pointers of a slice `Ptr` (`zerocopy::pointer::PtrIter`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PtrIter {
    pub base: Ptr,
    pub elem_layout: DstLayout,
    pub stride: usize,
    pub index: usize,
    pub total_elems: usize,

    /// Returns the number of remaining elements in the iterator.
    pub fn remaining(): usize {
        if (_.index >= _.total_elems) { return 0; }
        return _.total_elems - _.index;
    }

    /// Advances the iterator and returns the next element `Ptr`, or `null` when exhausted.
    pub fn next(*_): Ptr? {
        if (_.index >= _.total_elems) { return null; }
        const off = _.index * _.stride;
        _.index = _.index + 1;
        return _.base.project(off, _.elem_layout);
    }

    /// Peeks the next element `Ptr` without advancing.
    pub fn peek(): Ptr? {
        if (_.index >= _.total_elems) { return null; }
        const off = _.index * _.stride;
        return _.base.project(off, _.elem_layout);
    }

    /// Resets the iterator back to element 0.
    pub fn reset(*_) {
        _.index = 0;
    }
}

/// Feature-gated helper indicating whether allocator-backed `Ptr` helpers are enabled.
@cfg(FEATURE_ALLOC)
pub fn ptrAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether standard library `Ptr` diagnostics are enabled.
@cfg(FEATURE_STD)
pub fn ptrStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended `Ptr` Typed Unaligned/Aligned Reads, Writes, Range Slicing & Validity Recall
// ============================================================================

/// Reads an unaligned `u128` (LE) from `ptr`.
pub fn ptrReadUnalignedU128(ptr: Ptr): u128? {
    if (!ptr.isInitialized()) { return null; }
    const b = ptr.inner.asConstBytes();
    if (b.len < 16) { return null; }
    let out: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        out = out | ((b[i] as u128) << ((i * 8) as u7));
    }
    return out;
}

/// Reads an unaligned `i16` (LE) from `ptr`.
pub fn ptrReadUnalignedI16(ptr: Ptr): i16? {
    if (raw := ptr.readUnalignedU16()) {
        const res: i16 = @bitCast(raw);
        return res;
    }
    return null;
}

/// Reads an unaligned `i32` (LE) from `ptr`.
pub fn ptrReadUnalignedI32(ptr: Ptr): i32? {
    if (raw := ptr.readUnalignedU32()) {
        const res: i32 = @bitCast(raw);
        return res;
    }
    return null;
}

/// Reads an unaligned `i64` (LE) from `ptr`.
pub fn ptrReadUnalignedI64(ptr: Ptr): i64? {
    if (raw := ptr.readUnalignedU64()) {
        const res: i64 = @bitCast(raw);
        return res;
    }
    return null;
}

/// Reads an unaligned `f32` (LE) from `ptr`.
pub fn ptrReadUnalignedF32(ptr: Ptr): f32? {
    if (raw := ptr.readUnalignedU32()) {
        const res: f32 = @bitCast(raw);
        return res;
    }
    return null;
}

/// Reads an unaligned `f64` (LE) from `ptr`.
pub fn ptrReadUnalignedF64(ptr: Ptr): f64? {
    if (raw := ptr.readUnalignedU64()) {
        const res: f64 = @bitCast(raw);
        return res;
    }
    return null;
}

/// Writes an unaligned `u16` (LE) into an exclusive `Ptr`.
pub fn ptrWriteUnalignedU16(ptr: Ptr, v: u16): bool {
    if (!ptr.isExclusive()) { return false; }
    if (dst := ptr.inner.asMutBytes()) {
        if (dst.len < 2) { return false; }
        let dst_mut = dst;
        dst_mut[0] = (v & 0xFF) as u8;
        dst_mut[1] = ((v >> 8) & 0xFF) as u8;
        return true;
    }
    return false;
}

/// Writes an unaligned `u32` (LE) into an exclusive `Ptr`.
pub fn ptrWriteUnalignedU32(ptr: Ptr, v: u32): bool {
    if (!ptr.isExclusive()) { return false; }
    if (dst := ptr.inner.asMutBytes()) {
        if (dst.len < 4) { return false; }
        let dst_mut = dst;
        dst_mut[0] = (v & 0xFF) as u8;
        dst_mut[1] = ((v >> 8) & 0xFF) as u8;
        dst_mut[2] = ((v >> 16) & 0xFF) as u8;
        dst_mut[3] = ((v >> 24) & 0xFF) as u8;
        return true;
    }
    return false;
}

/// Writes an unaligned `u64` (LE) into an exclusive `Ptr`.
pub fn ptrWriteUnalignedU64(ptr: Ptr, v: u64): bool {
    if (!ptr.isExclusive()) { return false; }
    if (dst := ptr.inner.asMutBytes()) {
        if (dst.len < 8) { return false; }
        let dst_mut = dst;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            dst_mut[i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return true;
    }
    return false;
}

/// Writes an unaligned `f32` (LE) into an exclusive `Ptr`.
pub fn ptrWriteUnalignedF32(ptr: Ptr, v: f32): bool {
    const bits: u32 = @bitCast(v);
    return ptrWriteUnalignedU32(ptr, bits);
}

/// Writes an unaligned `f64` (LE) into an exclusive `Ptr`.
pub fn ptrWriteUnalignedF64(ptr: Ptr, v: f64): bool {
    const bits: u64 = @bitCast(v);
    return ptrWriteUnalignedU64(ptr, bits);
}

/// Slices a `Ptr` to byte range `start..end`, returning `null` if out of bounds.
pub fn ptrSliceRange(ptr: Ptr, start: usize, end: usize): Ptr? {
    if (start > end || end > ptr.byteLen()) { return null; }
    const len = end - start;
    return ptr.project(start, DstLayout.forSlice(1, 1));
}

/// Copies bytes from `src` `Ptr` into exclusive `dst` `Ptr` if lengths match.
pub fn ptrCopyBytes(dst: Ptr, src: Ptr): bool {
    if (!dst.isExclusive() || !src.isInitialized()) { return false; }
    const src_b = src.inner.asConstBytes();
    if (dst_b := dst.inner.asMutBytes()) {
        if (dst_b.len != src_b.len) { return false; }
        return copyBytes(dst_b, src_b);
    }
    return false;
}

/// Swaps the byte contents of two exclusive `Ptr`s of identical length.
pub fn ptrSwapBytes(a: Ptr, b: Ptr): bool {
    if (!a.isExclusive() || !b.isExclusive()) { return false; }
    const ab_opt = a.inner.asMutBytes();
    const bb_opt = b.inner.asMutBytes();
    if (ab := ab_opt) {
        if (bb := bb_opt) {
            if (ab.len != bb.len) { return false; }
            let ab_mut = ab;
            let bb_mut = bb;
            let i: usize = 0;
            while (i < ab_mut.len) : (i += 1) {
                const tmp = ab_mut[i];
                ab_mut[i] = bb_mut[i];
                bb_mut[i] = tmp;
            }
            return true;
        }
    }
    return false;
}

/// Validates whether `ptr` holds a valid `bool` byte and upgrades validity to `Valid`.
pub fn ptrTryRecallBoolValidity(ptr: Ptr): Ptr? {
    if (!ptr.isInitialized()) { return null; }
    const b = ptr.inner.asConstBytes();
    if (b.len != 1 || (b[0] != 0 && b[0] != 1)) { return null; }
    return ptr.assumeValidity(ValidityKind.Valid);
}

/// Validates whether `ptr` holds a valid Unicode `char` and upgrades validity to `Valid`.
pub fn ptrTryRecallCharValidity(ptr: Ptr): Ptr? {
    if (cp := ptr.readUnalignedU32()) {
        if (ptr.byteLen() != 4) { return null; }
        if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) { return null; }
        return ptr.assumeValidity(ValidityKind.Valid);
    }
    return null;
}

/// Validates whether `ptr` holds a non-zero byte sequence and upgrades validity to `Valid`.
pub fn ptrTryRecallNonZeroValidity(ptr: Ptr): Ptr? {
    if (!ptr.isInitialized()) { return null; }
    const b = ptr.inner.asConstBytes();
    let i: usize = 0;
    while (i < b.len) : (i += 1) {
        if (b[i] != 0) {
            return ptr.assumeValidity(ValidityKind.Valid);
        }
    }
    return null;
}
