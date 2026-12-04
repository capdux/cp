// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Low-level non-null pointer inner representation with metadata, alignment, and slice splitting.
// Mirrors `zerocopy/src/pointer/inner.rs`.

import {
    NonZeroUsize,
    ISIZE_MAX,
    isAlignedTo,
    danglingAlignedAddr,
    checkedAddUsize,
    checkedSubUsize,
    checkedMulUsize,
    AsAddress,
} from "./util.cp";
import { DstLayout, CastType, ValidatedCastMetadata } from "./layout.cp";
import { AlignmentError, SizeError, CastError } from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Result of splitting a `PtrInner` into two contiguous non-overlapping pointers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PtrInnerSplit {
    /// Leading prefix pointer.
    pub left: PtrInner,
    /// Trailing suffix pointer.
    pub right: PtrInner,
}

/// Low-level pointer representation carrying address, byte length, element count
/// metadata, and layout alignment (`zerocopy::pointer::PtrInner<'a, T>`).
///
/// Unlike `Ptr`, `PtrInner` does not enforce aliasing or validity invariants at
/// the type level; instead it encapsulates raw pointer provenance, address
/// arithmetic, alignment checks, and DST metadata conversions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PtrInner {
    /// Non-null starting memory address of the referent.
    pub raw_addr: usize,
    /// Total byte span of the referent in memory.
    pub byte_len: usize,
    /// Number of trailing slice elements (0 for sized types).
    pub elem_count: usize,
    /// Layout describing the referent type.
    pub layout: DstLayout,
    /// Backing read-only byte slice view (when created from a const slice).
    pub const_bytes: []const u8,
    /// Backing mutable byte slice view (when created from a mutable slice).
    pub mut_bytes: []u8,
    /// Whether `mut_bytes` is active and writable.
    pub has_mut: bool,

    /// Creates a `PtrInner` from a read-only byte slice `buf`.
    pub static fn fromConstBytes(buf: []const u8): PtrInner {
        unsafe {
            const a = @intFromPtr(buf.ptr);
            const empty_mut: []u8 = [];
            return PtrInner {
                raw_addr: a,
                byte_len: buf.len,
                elem_count: buf.len,
                layout: DstLayout.forSlice(1, 1),
                const_bytes: buf,
                mut_bytes: empty_mut,
                has_mut: false,
            };
        }
    }

    /// Creates a `PtrInner` from a mutable byte slice `buf`.
    pub static fn fromMutBytes(buf: []u8): PtrInner {
        unsafe {
            const a = @intFromPtr(buf.ptr);
            return PtrInner {
                raw_addr: a,
                byte_len: buf.len,
                elem_count: buf.len,
                layout: DstLayout.forSlice(1, 1),
                const_bytes: buf,
                mut_bytes: buf,
                has_mut: true,
            };
        }
    }

    /// Creates a dangling well-aligned `PtrInner` for a zero-sized `layout`.
    pub static fn dangling(layout: DstLayout): PtrInner {
        const empty_const: []const u8 = [];
        const empty_mut: []u8 = [];
        return PtrInner {
            raw_addr: danglingAlignedAddr(layout.alignBytes()),
            byte_len: 0,
            elem_count: 0,
            layout: layout,
            const_bytes: empty_const,
            mut_bytes: empty_mut,
            has_mut: false,
        };
    }

    /// Creates a `PtrInner` with explicit address, byte length, and layout (for metadata proofs).
    pub static fn fromRawParts(raw_addr: usize, byte_len: usize, elem_count: usize, layout: DstLayout): PtrInner {
        const empty_const: []const u8 = [];
        const empty_mut: []u8 = [];
        return PtrInner {
            raw_addr: raw_addr,
            byte_len: byte_len,
            elem_count: elem_count,
            layout: layout,
            const_bytes: empty_const,
            mut_bytes: empty_mut,
            has_mut: false,
        };
    }

    /// Returns the non-null memory address of this pointer.
    pub fn asAddr(): usize {
        return _.raw_addr;
    }

    /// Returns the total byte span covered by this pointer.
    pub fn byteLen(): usize {
        return _.byte_len;
    }

    /// Returns the trailing slice element count (or `byte_len` for raw byte slices).
    pub fn trailingSliceLen(): usize {
        return _.elem_count;
    }

    /// Returns `true` if this pointer backs a mutable byte region.
    pub fn isMutable(): bool {
        return _.has_mut;
    }

    /// Returns `true` if `raw_addr` is aligned to `align_bytes`.
    pub fn isAlignedToBytes(align_bytes: usize): bool {
        return isAlignedTo(_.raw_addr, align_bytes);
    }

    /// Returns `true` if `raw_addr` is aligned to `_.layout.alignBytes()`.
    pub fn isAlignedForLayout(): bool {
        return isAlignedTo(_.raw_addr, _.layout.alignBytes());
    }

    /// Returns the underlying const byte slice.
    pub fn asConstBytes(): []const u8 {
        return _.const_bytes;
    }

    /// Returns the underlying mutable byte slice if `has_mut`, else `null`.
    pub fn asMutBytes(): ([]u8)? {
        if (!_.has_mut) { return null; }
        return _.mut_bytes;
    }

    /// Validates alignment against `target_layout`, returning `AlignmentError` on mismatch.
    pub fn validateAlignment(target_layout: DstLayout, dst_name: string): AlignmentError? {
        const req = target_layout.alignBytes();
        if (isAlignedTo(_.raw_addr, req)) {
            return null;
        }
        return AlignmentError.withDst(_.raw_addr, _.byte_len, req, target_layout.minSize(), dst_name);
    }

    /// Casts this `PtrInner` to a `Sized` destination layout of exact size, returning `null`
    /// if the byte length does not match.
    pub fn castSized(target_layout: DstLayout): PtrInner? {
        if (!target_layout.isSized()) { return null; }
        const sz = target_layout.size_info.sized_size;
        if (_.byte_len != sz) { return null; }
        return PtrInner {
            raw_addr: _.raw_addr,
            byte_len: sz,
            elem_count: 0,
            layout: target_layout,
            const_bytes: _.const_bytes,
            mut_bytes: _.mut_bytes,
            has_mut: _.has_mut,
        };
    }

    /// Casts this `PtrInner` to a `SliceDst` or `Sized` destination layout using an exact match.
    pub fn castUnsizedExact(target_layout: DstLayout): PtrInner? {
        const meta = target_layout.validateExactCast(_.byte_len);
        if (!meta.ok) { return null; }
        return PtrInner {
            raw_addr: _.raw_addr,
            byte_len: meta.total_size,
            elem_count: meta.elems,
            layout: target_layout,
            const_bytes: _.const_bytes,
            mut_bytes: _.mut_bytes,
            has_mut: _.has_mut,
        };
    }

    /// Splits this `PtrInner` at byte offset `mid`, returning `(left, right)` or `null`
    /// if `mid > byte_len`.
    pub fn splitAtBytes(mid: usize): PtrInnerSplit? {
        if (mid > _.byte_len) { return null; }
        const left_const = if (_.const_bytes.len >= mid) _.const_bytes[0..mid] else _.const_bytes;
        const right_const = if (_.const_bytes.len >= mid) _.const_bytes[mid.._.const_bytes.len] else _.const_bytes;
        const empty_mut: []u8 = [];
        const left_mut = if (_.has_mut && _.mut_bytes.len >= mid) _.mut_bytes[0..mid] else empty_mut;
        const right_mut = if (_.has_mut && _.mut_bytes.len >= mid) _.mut_bytes[mid.._.mut_bytes.len] else empty_mut;

        const left = PtrInner {
            raw_addr: _.raw_addr,
            byte_len: mid,
            elem_count: mid,
            layout: DstLayout.forSlice(1, 1),
            const_bytes: left_const,
            mut_bytes: left_mut,
            has_mut: _.has_mut,
        };
        const right = PtrInner {
            raw_addr: _.raw_addr +% mid,
            byte_len: _.byte_len - mid,
            elem_count: _.byte_len - mid,
            layout: DstLayout.forSlice(1, 1),
            const_bytes: right_const,
            mut_bytes: right_mut,
            has_mut: _.has_mut,
        };
        return PtrInnerSplit { left: left, right: right };
    }

    /// Splits this `PtrInner` according to `target_layout` and `cast_type` (`Prefix` or `Suffix`).
    pub fn splitForLayout(target_layout: DstLayout, cast_type: CastType): PtrInnerSplit? {
        const meta = target_layout.validateCastAndConvertMetadata(_.raw_addr, _.byte_len, cast_type);
        if (!meta.ok) { return null; }
        const split_opt = _.splitAtBytes(meta.split_at);
        if (sp := split_opt) {
            if (cast_type == CastType.Prefix) {
                const typed_left = PtrInner {
                    raw_addr: sp.left.raw_addr,
                    byte_len: meta.total_size,
                    elem_count: meta.elems,
                    layout: target_layout,
                    const_bytes: sp.left.const_bytes,
                    mut_bytes: sp.left.mut_bytes,
                    has_mut: sp.left.has_mut,
                };
                return PtrInnerSplit { left: typed_left, right: sp.right };
            }
            const typed_right = PtrInner {
                raw_addr: sp.right.raw_addr,
                byte_len: meta.total_size,
                elem_count: meta.elems,
                layout: target_layout,
                const_bytes: sp.right.const_bytes,
                mut_bytes: sp.right.mut_bytes,
                has_mut: sp.right.has_mut,
            };
            return PtrInnerSplit { left: sp.left, right: typed_right };
        }
        return null;
    }

    /// Projects a field sub-pointer at `field_offset` with `field_layout`, returning `null`
    /// if the projected region would exceed `byte_len`.
    pub fn projectField(field_offset: usize, field_layout: DstLayout): PtrInner? {
        const field_size = field_layout.minSize();
        const end_opt = checkedAddUsize(field_offset, field_size);
        if (end_pos := end_opt) {
            if (end_pos > _.byte_len) { return null; }
            const sub_const = if (_.const_bytes.len >= end_pos) _.const_bytes[field_offset..end_pos] else _.const_bytes;
            const empty_mut: []u8 = [];
            const sub_mut = if (_.has_mut && _.mut_bytes.len >= end_pos) _.mut_bytes[field_offset..end_pos] else empty_mut;
            return PtrInner {
                raw_addr: _.raw_addr +% field_offset,
                byte_len: field_size,
                elem_count: 0,
                layout: field_layout,
                const_bytes: sub_const,
                mut_bytes: sub_mut,
                has_mut: _.has_mut,
            };
        }
        return null;
    }

    /// Reads a single byte at `index`, returning `null` if out of bounds.
    pub fn readByteAt(index: usize): u8? {
        if (index >= _.const_bytes.len) { return null; }
        return _.const_bytes[index];
    }

    /// Writes a single byte at `index` if mutable and in bounds.
    pub fn writeByteAt(*_, index: usize, value: u8): bool {
        if (!_.has_mut || index >= _.mut_bytes.len) { return false; }
        _.mut_bytes[index] = value;
        return true;
    }

    /// Zeroes all bytes covered by this pointer if mutable.
    pub fn zeroAll(*_): bool {
        if (!_.has_mut) { return false; }
        let i: usize = 0;
        while (i < _.mut_bytes.len) : (i += 1) {
            _.mut_bytes[i] = 0;
        }
        return true;
    }
}

impl AsAddress for PtrInner {
    fn addr(): usize {
        return _.raw_addr;
    }
}

/// Feature-gated helper indicating whether allocator-backed `PtrInner` helpers are active.
@cfg(FEATURE_ALLOC)
pub fn ptrInnerAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether standard library `PtrInner` diagnostics are active.
@cfg(FEATURE_STD)
pub fn ptrInnerStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended `PtrInner` Endian I/O, Alignment Seeking, and Range Operations
// ============================================================================

/// Reads a `u16` (little-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU16Le(p: PtrInner, off: usize): u16? {
    if (off + 2 > p.const_bytes.len) { return null; }
    return (p.const_bytes[off] as u16) | ((p.const_bytes[off + 1] as u16) << 8);
}

/// Reads a `u16` (big-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU16Be(p: PtrInner, off: usize): u16? {
    if (off + 2 > p.const_bytes.len) { return null; }
    return ((p.const_bytes[off] as u16) << 8) | (p.const_bytes[off + 1] as u16);
}

/// Reads a `u32` (little-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU32Le(p: PtrInner, off: usize): u32? {
    if (off + 4 > p.const_bytes.len) { return null; }
    return (p.const_bytes[off] as u32)
        | ((p.const_bytes[off + 1] as u32) << 8)
        | ((p.const_bytes[off + 2] as u32) << 16)
        | ((p.const_bytes[off + 3] as u32) << 24);
}

/// Reads a `u32` (big-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU32Be(p: PtrInner, off: usize): u32? {
    if (off + 4 > p.const_bytes.len) { return null; }
    return ((p.const_bytes[off] as u32) << 24)
        | ((p.const_bytes[off + 1] as u32) << 16)
        | ((p.const_bytes[off + 2] as u32) << 8)
        | (p.const_bytes[off + 3] as u32);
}

/// Reads a `u64` (little-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU64Le(p: PtrInner, off: usize): u64? {
    if (off + 8 > p.const_bytes.len) { return null; }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((p.const_bytes[off + i] as u64) << ((i * 8) as u6));
    }
    return v;
}

/// Reads a `u64` (big-endian) at byte offset `off` within `p`.
pub fn ptrInnerReadU64Be(p: PtrInner, off: usize): u64? {
    if (off + 8 > p.const_bytes.len) { return null; }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = (v << 8) | (p.const_bytes[off + i] as u64);
    }
    return v;
}

/// Writes a `u16` (little-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU16Le(p: PtrInner, off: usize, v: u16): bool {
    if (!p.has_mut || off + 2 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    mb[off] = (v & 0xFF) as u8;
    mb[off + 1] = ((v >> 8) & 0xFF) as u8;
    return true;
}

/// Writes a `u16` (big-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU16Be(p: PtrInner, off: usize, v: u16): bool {
    if (!p.has_mut || off + 2 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    mb[off] = ((v >> 8) & 0xFF) as u8;
    mb[off + 1] = (v & 0xFF) as u8;
    return true;
}

/// Writes a `u32` (little-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU32Le(p: PtrInner, off: usize, v: u32): bool {
    if (!p.has_mut || off + 4 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    mb[off] = (v & 0xFF) as u8;
    mb[off + 1] = ((v >> 8) & 0xFF) as u8;
    mb[off + 2] = ((v >> 16) & 0xFF) as u8;
    mb[off + 3] = ((v >> 24) & 0xFF) as u8;
    return true;
}

/// Writes a `u32` (big-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU32Be(p: PtrInner, off: usize, v: u32): bool {
    if (!p.has_mut || off + 4 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    mb[off] = ((v >> 24) & 0xFF) as u8;
    mb[off + 1] = ((v >> 16) & 0xFF) as u8;
    mb[off + 2] = ((v >> 8) & 0xFF) as u8;
    mb[off + 3] = (v & 0xFF) as u8;
    return true;
}

/// Writes a `u64` (little-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU64Le(p: PtrInner, off: usize, v: u64): bool {
    if (!p.has_mut || off + 8 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        mb[off + i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
    }
    return true;
}

/// Writes a `u64` (big-endian) at byte offset `off` within a mutable `PtrInner`.
pub fn ptrInnerWriteU64Be(p: PtrInner, off: usize, v: u64): bool {
    if (!p.has_mut || off + 8 > p.mut_bytes.len) { return false; }
    let mb = p.mut_bytes;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        mb[off + 7 - i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
    }
    return true;
}

/// Advances `p` forward by `delta` bytes, returning the shortened suffix `PtrInner` or `null`.
pub fn ptrInnerAdvance(p: PtrInner, delta: usize): PtrInner? {
    if (sp := p.splitAtBytes(delta)) {
        return sp.right;
    }
    return null;
}

/// Shrinks `p` to its first `new_len` bytes, returning `null` if `new_len > byte_len`.
pub fn ptrInnerTruncate(p: PtrInner, new_len: usize): PtrInner? {
    if (sp := p.splitAtBytes(new_len)) {
        return sp.left;
    }
    return null;
}

/// Splits `p` into an unaligned leading prefix and an aligned suffix for `align_bytes`.
pub fn ptrInnerAlignUp(p: PtrInner, align_bytes: usize): PtrInnerSplit? {
    if (align_bytes <= 1) {
        return p.splitAtBytes(0);
    }
    const rem = p.raw_addr % align_bytes;
    if (rem == 0) {
        return p.splitAtBytes(0);
    }
    const skip = align_bytes - rem;
    if (skip > p.byte_len) { return null; }
    return p.splitAtBytes(skip);
}

/// Compares the backing bytes of two `PtrInner` instances for exact equality.
pub fn ptrInnerBytesEqual(a: PtrInner, b: PtrInner): bool {
    if (a.const_bytes.len != b.const_bytes.len) { return false; }
    let i: usize = 0;
    while (i < a.const_bytes.len) : (i += 1) {
        if (a.const_bytes[i] != b.const_bytes[i]) { return false; }
    }
    return true;
}
