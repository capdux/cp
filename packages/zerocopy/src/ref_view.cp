// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Typed zero-copy reference wrapper (`Ref<B, T>`) over immutable and mutable byte slices.
// Mirrors `zerocopy/src/ref.rs`.

import { isAlignedTo, copyBytes, zeroBytes, AsAddress } from "./util.cp";
import { DstLayout, CastType } from "./layout.cp";
import {
    AlignmentError,
    SizeError,
    CastError,
    CastResult,
} from "./error.cp";
import { ConstByteSlice, MutByteSlice } from "./byte_slice.cp";
import { Ptr } from "./pointer_ptr.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Result pair returned by `Ref.fromPrefix` / `Ref.fromPrefixWithElems`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefPrefixSplit {
    /// Typed zero-copy `Ref` over the consumed prefix.
    pub parsed: Ref,
    /// Remaining unconsumed suffix byte slice.
    pub rest: []const u8,
}

/// Result pair returned by `Ref.fromSuffix` / `Ref.fromSuffixWithElems`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefSuffixSplit {
    /// Leading unconsumed prefix byte slice.
    pub rest: []const u8,
    /// Typed zero-copy `Ref` over the consumed suffix.
    pub parsed: Ref,
}

/// Result pair returned by `RefMut.fromPrefix` / `RefMut.fromPrefixWithElems`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefMutPrefixSplit {
    /// Typed mutable zero-copy `RefMut` over the consumed prefix.
    pub parsed: RefMut,
    /// Remaining unconsumed mutable suffix byte slice.
    pub rest: []u8,
}

/// Result pair returned by `RefMut.fromSuffix` / `RefMut.fromSuffixWithElems`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefMutSuffixSplit {
    /// Leading unconsumed mutable prefix byte slice.
    pub rest: []u8,
    /// Typed mutable zero-copy `RefMut` over the consumed suffix.
    pub parsed: RefMut,
}

/// A typed immutable reference derived from a `ByteSlice` (`zerocopy::Ref<B, T>`).
///
/// `Ref` validates alignment and size against a `DstLayout` upon construction,
/// guaranteeing that subsequent typed accesses, slice views, and prefix/suffix
/// operations are zero-copy and memory-safe.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Ref {
    /// Validated backing byte slice.
    pub buf: []const u8,
    /// Validated target `DstLayout`.
    pub layout: DstLayout,
    /// Trailing slice element count (0 for sized types).
    pub elems: usize,
    /// Symbolic destination type name for diagnostics.
    pub type_name: string,

    /// Constructs a `Ref` from an exact byte slice (`Ref::from_bytes`).
    pub static fn fromBytes(buf: []const u8, layout: DstLayout, type_name: string): CastResult<Ref> {
        const empty: []const u8 = [];
        const fallback = Ref { buf: empty, layout: layout, elems: 0, type_name: type_name };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<Ref>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const meta = layout.validateExactCast(buf.len);
            if (!meta.ok) {
                return CastResult<Ref>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, true, type_name) },
                    fallback,
                );
            }
            return CastResult<Ref>.fromOk(Ref {
                buf: buf,
                layout: layout,
                elems: meta.elems,
                type_name: type_name,
            });
        }
    }

    /// Constructs a `Ref` from an exact byte slice with an explicit trailing element count
    /// (`Ref::from_bytes_with_elems`).
    pub static fn fromBytesWithElems(
        buf: []const u8,
        layout: DstLayout,
        count: usize,
        type_name: string,
    ): CastResult<Ref> {
        const empty: []const u8 = [];
        const fallback = Ref { buf: empty, layout: layout, elems: 0, type_name: type_name };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<Ref>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const sz_opt = layout.sizeForElems(count);
            if (expected_sz := sz_opt) {
                if (buf.len == expected_sz) {
                    return CastResult<Ref>.fromOk(Ref {
                        buf: buf,
                        layout: layout,
                        elems: count,
                        type_name: type_name,
                    });
                }
            }
            return CastResult<Ref>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, true, type_name) },
                fallback,
            );
        }
    }

    /// Constructs a `Ref` from the prefix of `buf` (`Ref::from_prefix`).
    pub static fn fromPrefix(
        buf: []const u8,
        layout: DstLayout,
        type_name: string,
    ): CastResult<RefPrefixSplit> {
        const empty: []const u8 = [];
        const fallback = RefPrefixSplit {
            parsed: Ref { buf: empty, layout: layout, elems: 0, type_name: type_name },
            rest: buf,
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<RefPrefixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const meta = layout.validateCastAndConvertMetadata(ptr_addr, buf.len, CastType.Prefix);
            if (!meta.ok) {
                return CastResult<RefPrefixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            return CastResult<RefPrefixSplit>.fromOk(RefPrefixSplit {
                parsed: Ref {
                    buf: buf[0..meta.split_at],
                    layout: layout,
                    elems: meta.elems,
                    type_name: type_name,
                },
                rest: buf[meta.split_at..buf.len],
            });
        }
    }

    /// Constructs a `Ref` from the suffix of `buf` (`Ref::from_suffix`).
    pub static fn fromSuffix(
        buf: []const u8,
        layout: DstLayout,
        type_name: string,
    ): CastResult<RefSuffixSplit> {
        const empty: []const u8 = [];
        const fallback = RefSuffixSplit {
            rest: buf,
            parsed: Ref { buf: empty, layout: layout, elems: 0, type_name: type_name },
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const meta = layout.validateCastAndConvertMetadata(ptr_addr, buf.len, CastType.Suffix);
            if (!meta.ok) {
                return CastResult<RefSuffixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            const suffix_addr = ptr_addr +% meta.split_at;
            const req = layout.alignBytes();
            if (!isAlignedTo(suffix_addr, req)) {
                return CastResult<RefSuffixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            return CastResult<RefSuffixSplit>.fromOk(RefSuffixSplit {
                rest: buf[0..meta.split_at],
                parsed: Ref {
                    buf: buf[meta.split_at..buf.len],
                    layout: layout,
                    elems: meta.elems,
                    type_name: type_name,
                },
            });
        }
    }

    /// Constructs a `Ref` from the prefix of `buf` with an explicit element count
    /// (`Ref::from_prefix_with_elems`).
    pub static fn fromPrefixWithElems(
        buf: []const u8,
        layout: DstLayout,
        count: usize,
        type_name: string,
    ): CastResult<RefPrefixSplit> {
        const empty: []const u8 = [];
        const fallback = RefPrefixSplit {
            parsed: Ref { buf: empty, layout: layout, elems: 0, type_name: type_name },
            rest: buf,
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<RefPrefixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const meta = layout.validateCastWithElems(buf.len, count, CastType.Prefix);
            if (!meta.ok) {
                return CastResult<RefPrefixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            return CastResult<RefPrefixSplit>.fromOk(RefPrefixSplit {
                parsed: Ref {
                    buf: buf[0..meta.split_at],
                    layout: layout,
                    elems: count,
                    type_name: type_name,
                },
                rest: buf[meta.split_at..buf.len],
            });
        }
    }

    /// Constructs a `Ref` from the suffix of `buf` with an explicit element count
    /// (`Ref::from_suffix_with_elems`).
    pub static fn fromSuffixWithElems(
        buf: []const u8,
        layout: DstLayout,
        count: usize,
        type_name: string,
    ): CastResult<RefSuffixSplit> {
        const empty: []const u8 = [];
        const fallback = RefSuffixSplit {
            rest: buf,
            parsed: Ref { buf: empty, layout: layout, elems: 0, type_name: type_name },
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const meta = layout.validateCastWithElems(buf.len, count, CastType.Suffix);
            if (!meta.ok) {
                return CastResult<RefSuffixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            const suffix_addr = ptr_addr +% meta.split_at;
            const req = layout.alignBytes();
            if (!isAlignedTo(suffix_addr, req)) {
                return CastResult<RefSuffixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            return CastResult<RefSuffixSplit>.fromOk(RefSuffixSplit {
                rest: buf[0..meta.split_at],
                parsed: Ref {
                    buf: buf[meta.split_at..buf.len],
                    layout: layout,
                    elems: count,
                    type_name: type_name,
                },
            });
        }
    }

    /// Returns the underlying immutable byte slice (`Ref::bytes`).
    pub fn bytes(): []const u8 {
        return _.buf;
    }

    /// Consumes the `Ref` and returns its underlying `ConstByteSlice` (`Ref::into_bytes`).
    pub fn intoBytes(): ConstByteSlice {
        return ConstByteSlice.new(_.buf);
    }

    /// Converts this `Ref` into an aligned `Ptr` (`Ref::as_ptr`).
    pub fn asPtr(): Ptr {
        return Ptr.fromRefBytes(_.buf, _.layout);
    }

    /// Returns the byte length of the referenced object.
    pub fn byteLen(): usize {
        return _.buf.len;
    }

    /// Returns the number of trailing slice elements (0 for sized types).
    pub fn elemCount(): usize {
        return _.elems;
    }

    /// Reads an aligned or unaligned `u16` at byte offset `off`.
    pub fn readU16At(off: usize): u16? {
        if (off + 2 > _.buf.len) { return null; }
        return (_.buf[off] as u16) | ((_.buf[off + 1] as u16) << 8);
    }

    /// Reads an aligned or unaligned `u32` at byte offset `off`.
    pub fn readU32At(off: usize): u32? {
        if (off + 4 > _.buf.len) { return null; }
        return (_.buf[off] as u32)
            | ((_.buf[off + 1] as u32) << 8)
            | ((_.buf[off + 2] as u32) << 16)
            | ((_.buf[off + 3] as u32) << 24);
    }

    /// Reads an aligned or unaligned `u64` at byte offset `off`.
    pub fn readU64At(off: usize): u64? {
        if (off + 8 > _.buf.len) { return null; }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = v | ((_.buf[off + i] as u64) << ((i * 8) as u6));
        }
        return v;
    }
}

impl AsAddress for Ref {
    fn addr(): usize {
        unsafe { return @intFromPtr(_.buf.ptr); }
    }
}

/// A typed mutable reference derived from a `ByteSliceMut` (`zerocopy::Ref<&mut [u8], T>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RefMut {
    /// Validated mutable backing byte slice.
    pub buf: []u8,
    /// Validated target `DstLayout`.
    pub layout: DstLayout,
    /// Trailing slice element count (0 for sized types).
    pub elems: usize,
    /// Symbolic destination type name for diagnostics.
    pub type_name: string,

    /// Constructs a `RefMut` from an exact mutable byte slice (`Ref::from_bytes`).
    pub static fn fromBytes(buf: []u8, layout: DstLayout, type_name: string): CastResult<RefMut> {
        const empty: []u8 = [];
        const fallback = RefMut { buf: empty, layout: layout, elems: 0, type_name: type_name };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<RefMut>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const meta = layout.validateExactCast(buf.len);
            if (!meta.ok) {
                return CastResult<RefMut>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, true, type_name) },
                    fallback,
                );
            }
            return CastResult<RefMut>.fromOk(RefMut {
                buf: buf,
                layout: layout,
                elems: meta.elems,
                type_name: type_name,
            });
        }
    }

    /// Constructs a `RefMut` from the prefix of `buf` (`Ref::from_prefix`).
    pub static fn fromPrefix(
        buf: []u8,
        layout: DstLayout,
        type_name: string,
    ): CastResult<RefMutPrefixSplit> {
        const empty: []u8 = [];
        const fallback = RefMutPrefixSplit {
            parsed: RefMut { buf: empty, layout: layout, elems: 0, type_name: type_name },
            rest: buf,
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const req = layout.alignBytes();
            if (!isAlignedTo(ptr_addr, req)) {
                return CastResult<RefMutPrefixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            const meta = layout.validateCastAndConvertMetadata(ptr_addr, buf.len, CastType.Prefix);
            if (!meta.ok) {
                return CastResult<RefMutPrefixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            return CastResult<RefMutPrefixSplit>.fromOk(RefMutPrefixSplit {
                parsed: RefMut {
                    buf: buf[0..meta.split_at],
                    layout: layout,
                    elems: meta.elems,
                    type_name: type_name,
                },
                rest: buf[meta.split_at..buf.len],
            });
        }
    }

    /// Constructs a `RefMut` from the suffix of `buf` (`Ref::from_suffix`).
    pub static fn fromSuffix(
        buf: []u8,
        layout: DstLayout,
        type_name: string,
    ): CastResult<RefMutSuffixSplit> {
        const empty: []u8 = [];
        const fallback = RefMutSuffixSplit {
            rest: buf,
            parsed: RefMut { buf: empty, layout: layout, elems: 0, type_name: type_name },
        };
        unsafe {
            const ptr_addr = @intFromPtr(buf.ptr);
            const meta = layout.validateCastAndConvertMetadata(ptr_addr, buf.len, CastType.Suffix);
            if (!meta.ok) {
                return CastResult<RefMutSuffixSplit>.fromErr(
                    CastError.Size { err: layout.makeSizeError(buf.len, false, type_name) },
                    fallback,
                );
            }
            const suffix_addr = ptr_addr +% meta.split_at;
            const req = layout.alignBytes();
            if (!isAlignedTo(suffix_addr, req)) {
                return CastResult<RefMutSuffixSplit>.fromErr(
                    CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), type_name) },
                    fallback,
                );
            }
            return CastResult<RefMutSuffixSplit>.fromOk(RefMutSuffixSplit {
                rest: buf[0..meta.split_at],
                parsed: RefMut {
                    buf: buf[meta.split_at..buf.len],
                    layout: layout,
                    elems: meta.elems,
                    type_name: type_name,
                },
            });
        }
    }

    /// Reborrows this `RefMut` as an immutable `Ref`.
    pub fn asRef(): Ref {
        return Ref {
            buf: _.buf,
            layout: _.layout,
            elems: _.elems,
            type_name: _.type_name,
        };
    }

    /// Returns the underlying immutable byte slice (`Ref::bytes`).
    pub fn bytes(): []const u8 {
        return _.buf;
    }

    /// Returns the underlying mutable byte slice (`Ref::bytes_mut`).
    pub fn bytesMut(): []u8 {
        return _.buf;
    }

    /// Consumes the `RefMut` and returns a `MutByteSlice` (`Ref::into_bytes`).
    pub fn intoBytes(): MutByteSlice {
        return MutByteSlice.new(_.buf);
    }

    /// Converts this `RefMut` into an exclusive aligned `Ptr`.
    pub fn asPtrMut(): Ptr {
        return Ptr.fromMutBytes(_.buf, _.layout);
    }

    /// Zeroes all bytes in the referenced object.
    pub fn zero(*_) {
        zeroBytes(_.buf);
    }

    /// Copies `src` bytes into the referenced object if lengths match.
    pub fn writeAll(*_, src: []const u8): bool {
        if (src.len != _.buf.len) { return false; }
        return copyBytes(_.buf, src);
    }
}

impl AsAddress for RefMut {
    fn addr(): usize {
        unsafe { return @intFromPtr(_.buf.ptr); }
    }
}

/// Feature-gated helper indicating allocator-backed `Ref` support.
@cfg(FEATURE_ALLOC)
pub fn refViewAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating standard library `Ref` support.
@cfg(FEATURE_STD)
pub fn refViewStdEnabled(): bool {
    return true;
}

// ============================================================================
// Typed Zero-Copy Slice References (`SliceRef` & `SliceRefMut`)
// Mirrors `Ref<B, [T]>` slice-specific methods in `zerocopy/src/ref.rs`.
// ============================================================================

/// Result of splitting a `SliceRef` into `(left, right)` at an element index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceRefSplit {
    pub left: SliceRef,
    pub right: SliceRef,
}

/// Result of splitting a `SliceRefMut` into `(left, right)` at an element index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceRefMutSplit {
    pub left: SliceRefMut,
    pub right: SliceRefMut,
}

/// Immutable zero-copy slice reference `Ref<&[u8], [T]>` over an aligned byte slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceRef {
    pub buf: []const u8,
    pub elem_size: usize,
    pub elem_align: usize,
    pub count: usize,
    pub type_name: string,

    /// Constructs a `SliceRef` from an exact byte slice (`Ref::<_, [T]>::from_bytes`).
    pub static fn fromBytes(
        buf: []const u8,
        elem_size: usize,
        elem_align: usize,
        type_name: string,
    ): CastResult<SliceRef> {
        const empty: []const u8 = [];
        const fallback = SliceRef {
            buf: empty,
            elem_size: elem_size,
            elem_align: elem_align,
            count: 0,
            type_name: type_name,
        };
        const layout = DstLayout.forSlice(elem_size, elem_align);
        const r = Ref.fromBytes(buf, layout, type_name);
        if (!r.ok) {
            return CastResult<SliceRef>.fromErr(r.err, fallback);
        }
        return CastResult<SliceRef>.fromOk(SliceRef {
            buf: r.value.buf,
            elem_size: elem_size,
            elem_align: elem_align,
            count: r.value.elems,
            type_name: type_name,
        });
    }

    /// Constructs a `SliceRef` from an exact byte slice with explicit element count.
    pub static fn fromBytesWithElems(
        buf: []const u8,
        elem_size: usize,
        elem_align: usize,
        expected_count: usize,
        type_name: string,
    ): CastResult<SliceRef> {
        const empty: []const u8 = [];
        const fallback = SliceRef {
            buf: empty,
            elem_size: elem_size,
            elem_align: elem_align,
            count: 0,
            type_name: type_name,
        };
        const layout = DstLayout.forSlice(elem_size, elem_align);
        const r = Ref.fromBytesWithElems(buf, layout, expected_count, type_name);
        if (!r.ok) {
            return CastResult<SliceRef>.fromErr(r.err, fallback);
        }
        return CastResult<SliceRef>.fromOk(SliceRef {
            buf: r.value.buf,
            elem_size: elem_size,
            elem_align: elem_align,
            count: expected_count,
            type_name: type_name,
        });
    }

    /// Returns the number of elements in the slice.
    pub fn len(): usize { return _.count; }

    /// Returns `true` if the slice has 0 elements.
    pub fn isEmpty(): bool { return _.count == 0; }

    /// Returns the raw backing bytes.
    pub fn bytes(): []const u8 { return _.buf; }

    /// Returns the raw bytes of element `idx`, or `null` if out of bounds.
    pub fn getElemBytes(idx: usize): ([]const u8)? {
        if (idx >= _.count) { return null; }
        const start = idx * _.elem_size;
        const end = start + _.elem_size;
        if (end > _.buf.len) { return null; }
        return _.buf[start..end];
    }

    /// Splits this `SliceRef` at element index `mid`.
    pub fn splitAt(mid: usize): SliceRefSplit? {
        if (mid > _.count) { return null; }
        const byte_mid = mid * _.elem_size;
        if (byte_mid > _.buf.len) { return null; }
        return SliceRefSplit {
            left: SliceRef {
                buf: _.buf[0..byte_mid],
                elem_size: _.elem_size,
                elem_align: _.elem_align,
                count: mid,
                type_name: _.type_name,
            },
            right: SliceRef {
                buf: _.buf[byte_mid.._.buf.len],
                elem_size: _.elem_size,
                elem_align: _.elem_align,
                count: _.count - mid,
                type_name: _.type_name,
            },
        };
    }

    /// Reads element `idx` as a little-endian `u16` (requires `elem_size == 2`).
    pub fn readU16Elem(idx: usize): u16? {
        if (_.elem_size != 2) { return null; }
        if (eb := _.getElemBytes(idx)) {
            return (eb[0] as u16) | ((eb[1] as u16) << 8);
        }
        return null;
    }

    /// Reads element `idx` as a little-endian `u32` (requires `elem_size == 4`).
    pub fn readU32Elem(idx: usize): u32? {
        if (_.elem_size != 4) { return null; }
        if (eb := _.getElemBytes(idx)) {
            return (eb[0] as u32)
                | ((eb[1] as u32) << 8)
                | ((eb[2] as u32) << 16)
                | ((eb[3] as u32) << 24);
        }
        return null;
    }

    /// Reads element `idx` as a little-endian `u64` (requires `elem_size == 8`).
    pub fn readU64Elem(idx: usize): u64? {
        if (_.elem_size != 8) { return null; }
        if (eb := _.getElemBytes(idx)) {
            let v: u64 = 0;
            let i: usize = 0;
            while (i < 8) : (i += 1) {
                v = v | ((eb[i] as u64) << ((i * 8) as u6));
            }
            return v;
        }
        return null;
    }
}

/// Mutable zero-copy slice reference `Ref<&mut [u8], [T]>` over an aligned mutable byte slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceRefMut {
    pub buf: []u8,
    pub elem_size: usize,
    pub elem_align: usize,
    pub count: usize,
    pub type_name: string,

    /// Constructs a `SliceRefMut` from an exact mutable byte slice.
    pub static fn fromBytes(
        buf: []u8,
        elem_size: usize,
        elem_align: usize,
        type_name: string,
    ): CastResult<SliceRefMut> {
        const empty: []u8 = [];
        const fallback = SliceRefMut {
            buf: empty,
            elem_size: elem_size,
            elem_align: elem_align,
            count: 0,
            type_name: type_name,
        };
        const layout = DstLayout.forSlice(elem_size, elem_align);
        const r = RefMut.fromBytes(buf, layout, type_name);
        if (!r.ok) {
            return CastResult<SliceRefMut>.fromErr(r.err, fallback);
        }
        return CastResult<SliceRefMut>.fromOk(SliceRefMut {
            buf: r.value.buf,
            elem_size: elem_size,
            elem_align: elem_align,
            count: r.value.elems,
            type_name: type_name,
        });
    }

    /// Returns the number of elements in the mutable slice.
    pub fn len(): usize { return _.count; }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.count == 0; }

    /// Reborrows as an immutable `SliceRef`.
    pub fn asSliceRef(): SliceRef {
        return SliceRef {
            buf: _.buf,
            elem_size: _.elem_size,
            elem_align: _.elem_align,
            count: _.count,
            type_name: _.type_name,
        };
    }

    /// Splits this mutable slice reference at element index `mid`.
    pub fn splitAtMut(mid: usize): SliceRefMutSplit? {
        if (mid > _.count) { return null; }
        const byte_mid = mid * _.elem_size;
        if (byte_mid > _.buf.len) { return null; }
        return SliceRefMutSplit {
            left: SliceRefMut {
                buf: _.buf[0..byte_mid],
                elem_size: _.elem_size,
                elem_align: _.elem_align,
                count: mid,
                type_name: _.type_name,
            },
            right: SliceRefMut {
                buf: _.buf[byte_mid.._.buf.len],
                elem_size: _.elem_size,
                elem_align: _.elem_align,
                count: _.count - mid,
                type_name: _.type_name,
            },
        };
    }

    /// Writes a little-endian `u32` at element `idx` (requires `elem_size == 4`).
    pub fn writeU32Elem(*_, idx: usize, v: u32): bool {
        if (_.elem_size != 4 || idx >= _.count) { return false; }
        const o = idx * 4;
        if (o + 4 > _.buf.len) { return false; }
        _.buf[o] = (v & 0xFF) as u8;
        _.buf[o + 1] = ((v >> 8) & 0xFF) as u8;
        _.buf[o + 2] = ((v >> 16) & 0xFF) as u8;
        _.buf[o + 3] = ((v >> 24) & 0xFF) as u8;
        return true;
    }

    /// Writes a little-endian `u64` at element `idx` (requires `elem_size == 8`).
    pub fn writeU64Elem(*_, idx: usize, v: u64): bool {
        if (_.elem_size != 8 || idx >= _.count) { return false; }
        const o = idx * 8;
        if (o + 8 > _.buf.len) { return false; }
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.buf[o + i] = ((v >> ((i * 8) as u6)) & 0xFF) as u8;
        }
        return true;
    }

    /// Zeroes all elements in the mutable slice.
    pub fn zeroAll(*_) {
        zeroBytes(_.buf);
    }
}
