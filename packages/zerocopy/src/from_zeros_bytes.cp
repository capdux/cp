// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// `FromZeros` and `FromBytes` full conversion, prefix/suffix, zeroing, and unaligned read suite.
// Mirrors `zerocopy/src/lib.rs` (`FromZeros` & `FromBytes` methods).

import { isAlignedTo, zeroBytes, copyBytes } from "./util.cp";
import { DstLayout, CastType } from "./layout.cp";
import {
    AlignmentError,
    SizeError,
    CastError,
    AllocError,
    CastResult,
    SizeResult,
    AllocResult,
} from "./error.cp";
import { TryRefSplit, TryMutSplit } from "./try_from_bytes.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Result pair for `FromBytes::read_from_prefix` / `read_from_suffix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReadSplit<T> {
    pub value: T,
    pub rest: []const u8,
}

pub type ReadU16Split = ReadSplit<u16>;
pub type ReadU32Split = ReadSplit<u32>;
pub type ReadU64Split = ReadSplit<u64>;

/// Zeroes every byte of `dst` (`FromZeros::zero`).
pub fn zeroSlice(dst: []u8) {
    zeroBytes(dst);
}

/// Returns a zero-initialized `u8` (`u8::new_zeroed`).
pub fn newZeroedU8(): u8 { return 0; }

/// Returns a zero-initialized `u16` (`u16::new_zeroed`).
pub fn newZeroedU16(): u16 { return 0; }

/// Returns a zero-initialized `u32` (`u32::new_zeroed`).
pub fn newZeroedU32(): u32 { return 0; }

/// Returns a zero-initialized `u64` (`u64::new_zeroed`).
pub fn newZeroedU64(): u64 { return 0; }

/// Returns a zero-initialized `u128` (`u128::new_zeroed`).
pub fn newZeroedU128(): u128 { return 0; }

/// Returns a zero-initialized `i8` (`i8::new_zeroed`).
pub fn newZeroedI8(): i8 { return 0; }

/// Returns a zero-initialized `i16` (`i16::new_zeroed`).
pub fn newZeroedI16(): i16 { return 0; }

/// Returns a zero-initialized `i32` (`i32::new_zeroed`).
pub fn newZeroedI32(): i32 { return 0; }

/// Returns a zero-initialized `i64` (`i64::new_zeroed`).
pub fn newZeroedI64(): i64 { return 0; }

/// Returns a zero-initialized `i128` (`i128::new_zeroed`).
pub fn newZeroedI128(): i128 { return 0; }

/// Returns a zero-initialized `f32` (`f32::new_zeroed`).
pub fn newZeroedF32(): f32 { return 0.0; }

/// Returns a zero-initialized `f64` (`f64::new_zeroed`).
pub fn newZeroedF64(): f64 { return 0.0; }

/// Returns a zero-initialized `bool` (`bool::new_zeroed` -> `false`).
pub fn newZeroedBool(): bool { return false; }

/// Generic layout-driven `FromBytes::ref_from_bytes` (alignment + exact size check).
pub fn refFromBytesLayout(
    buf: []const u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<[]const u8> {
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return CastResult<[]const u8>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                buf,
            );
        }
        const meta = layout.validateExactCast(buf.len);
        if (!meta.ok) {
            return CastResult<[]const u8>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, true, dst_name) },
                buf,
            );
        }
        return CastResult<[]const u8>.fromOk(buf);
    }
}

/// Generic layout-driven `FromBytes::mut_from_bytes` (alignment + exact size check).
pub fn mutFromBytesLayout(
    buf: []u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<[]u8> {
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return CastResult<[]u8>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                buf,
            );
        }
        const meta = layout.validateExactCast(buf.len);
        if (!meta.ok) {
            return CastResult<[]u8>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, true, dst_name) },
                buf,
            );
        }
        return CastResult<[]u8>.fromOk(buf);
    }
}

/// Generic layout-driven `FromBytes::ref_from_prefix`.
pub fn refFromPrefixLayout(
    buf: []const u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Prefix);
        if (!meta.ok) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        return CastResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `FromBytes::ref_from_suffix`.
pub fn refFromSuffixLayout(
    buf: []const u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Suffix);
        if (!meta.ok) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        return CastResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `FromBytes::mut_from_prefix`.
pub fn mutFromPrefixLayout(
    buf: []u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<TryMutSplit> {
    const empty: []u8 = [];
    const fallback = TryMutSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return CastResult<TryMutSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Prefix);
        if (!meta.ok) {
            return CastResult<TryMutSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        return CastResult<TryMutSplit>.fromOk(TryMutSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `FromBytes::mut_from_suffix`.
pub fn mutFromSuffixLayout(
    buf: []u8,
    layout: DstLayout,
    dst_name: string,
): CastResult<TryMutSplit> {
    const empty: []u8 = [];
    const fallback = TryMutSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Suffix);
        if (!meta.ok) {
            return CastResult<TryMutSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return CastResult<TryMutSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        return CastResult<TryMutSplit>.fromOk(TryMutSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `FromBytes::ref_from_prefix_with_elems`.
pub fn refFromPrefixWithElemsLayout(
    buf: []const u8,
    layout: DstLayout,
    count: usize,
    dst_name: string,
): CastResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastWithElems(buf.len, count, CastType.Prefix);
        if (!meta.ok) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        return CastResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: count,
        });
    }
}

/// Generic layout-driven `FromBytes::ref_from_suffix_with_elems`.
pub fn refFromSuffixWithElemsLayout(
    buf: []const u8,
    layout: DstLayout,
    count: usize,
    dst_name: string,
): CastResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastWithElems(buf.len, count, CastType.Suffix);
        if (!meta.ok) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return CastResult<TryRefSplit>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        return CastResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: count,
        });
    }
}

/// Reads an unaligned `u8` from an exact 1-byte slice (`u8::read_from_bytes`).
pub fn readU8FromBytes(buf: []const u8): SizeResult<u8> {
    if (buf.len != 1) {
        return SizeResult<u8>.fromErr(SizeError.forDst(buf.len, 1, 0, true, "u8"), 0);
    }
    return SizeResult<u8>.fromOk(buf[0]);
}

/// Reads an unaligned `u16` (native LE) from an exact 2-byte slice (`u16::read_from_bytes`).
pub fn readU16FromBytes(buf: []const u8): SizeResult<u16> {
    if (buf.len != 2) {
        return SizeResult<u16>.fromErr(SizeError.forDst(buf.len, 2, 0, true, "u16"), 0);
    }
    const v: u16 = (buf[0] as u16) | ((buf[1] as u16) << 8);
    return SizeResult<u16>.fromOk(v);
}

/// Reads an unaligned `u32` (native LE) from an exact 4-byte slice (`u32::read_from_bytes`).
pub fn readU32FromBytes(buf: []const u8): SizeResult<u32> {
    if (buf.len != 4) {
        return SizeResult<u32>.fromErr(SizeError.forDst(buf.len, 4, 0, true, "u32"), 0);
    }
    const v: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    return SizeResult<u32>.fromOk(v);
}

/// Reads an unaligned `u64` (native LE) from an exact 8-byte slice (`u64::read_from_bytes`).
pub fn readU64FromBytes(buf: []const u8): SizeResult<u64> {
    if (buf.len != 8) {
        return SizeResult<u64>.fromErr(SizeError.forDst(buf.len, 8, 0, true, "u64"), 0);
    }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((buf[i] as u64) << ((i * 8) as u6));
    }
    return SizeResult<u64>.fromOk(v);
}

/// Reads an unaligned `u128` (native LE) from an exact 16-byte slice (`u128::read_from_bytes`).
pub fn readU128FromBytes(buf: []const u8): SizeResult<u128> {
    if (buf.len != 16) {
        return SizeResult<u128>.fromErr(SizeError.forDst(buf.len, 16, 0, true, "u128"), 0);
    }
    let v: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        v = v | ((buf[i] as u128) << ((i * 8) as u7));
    }
    return SizeResult<u128>.fromOk(v);
}

/// Reads an unaligned `i16` (native LE) from an exact 2-byte slice (`i16::read_from_bytes`).
pub fn readI16FromBytes(buf: []const u8): SizeResult<i16> {
    const r = readU16FromBytes(buf);
    if (!r.ok) { return SizeResult<i16>.fromErr(r.err, 0); }
    const signed_v: i16 = @bitCast(r.value);
    return SizeResult<i16>.fromOk(signed_v);
}

/// Reads an unaligned `i32` (native LE) from an exact 4-byte slice (`i32::read_from_bytes`).
pub fn readI32FromBytes(buf: []const u8): SizeResult<i32> {
    const r = readU32FromBytes(buf);
    if (!r.ok) { return SizeResult<i32>.fromErr(r.err, 0); }
    const signed_v: i32 = @bitCast(r.value);
    return SizeResult<i32>.fromOk(signed_v);
}

/// Reads an unaligned `i64` (native LE) from an exact 8-byte slice (`i64::read_from_bytes`).
pub fn readI64FromBytes(buf: []const u8): SizeResult<i64> {
    const r = readU64FromBytes(buf);
    if (!r.ok) { return SizeResult<i64>.fromErr(r.err, 0); }
    const signed_v: i64 = @bitCast(r.value);
    return SizeResult<i64>.fromOk(signed_v);
}

/// Reads an unaligned `f32` (native LE) from an exact 4-byte slice (`f32::read_from_bytes`).
pub fn readF32FromBytes(buf: []const u8): SizeResult<f32> {
    const r = readU32FromBytes(buf);
    if (!r.ok) { return SizeResult<f32>.fromErr(r.err, 0.0); }
    const fv: f32 = @bitCast(r.value);
    return SizeResult<f32>.fromOk(fv);
}

/// Reads an unaligned `f64` (native LE) from an exact 8-byte slice (`f64::read_from_bytes`).
pub fn readF64FromBytes(buf: []const u8): SizeResult<f64> {
    const r = readU64FromBytes(buf);
    if (!r.ok) { return SizeResult<f64>.fromErr(r.err, 0.0); }
    const fv: f64 = @bitCast(r.value);
    return SizeResult<f64>.fromOk(fv);
}

/// Reads an unaligned `u16` from the prefix of `buf` (`u16::read_from_prefix`).
pub fn readU16FromPrefix(buf: []const u8): SizeResult<ReadU16Split> {
    const empty: []const u8 = [];
    if (buf.len < 2) {
        return SizeResult<ReadU16Split>.fromErr(
            SizeError.forDst(buf.len, 2, 0, false, "u16"),
            ReadSplit<u16> { value: 0, rest: empty },
        );
    }
    const v: u16 = (buf[0] as u16) | ((buf[1] as u16) << 8);
    return SizeResult<ReadU16Split>.fromOk(ReadSplit<u16> { value: v, rest: buf[2..buf.len] });
}

/// Reads an unaligned `u32` from the prefix of `buf` (`u32::read_from_prefix`).
pub fn readU32FromPrefix(buf: []const u8): SizeResult<ReadU32Split> {
    const empty: []const u8 = [];
    if (buf.len < 4) {
        return SizeResult<ReadU32Split>.fromErr(
            SizeError.forDst(buf.len, 4, 0, false, "u32"),
            ReadSplit<u32> { value: 0, rest: empty },
        );
    }
    const v: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    return SizeResult<ReadU32Split>.fromOk(ReadSplit<u32> { value: v, rest: buf[4..buf.len] });
}

/// Reads an unaligned `u64` from the prefix of `buf` (`u64::read_from_prefix`).
pub fn readU64FromPrefix(buf: []const u8): SizeResult<ReadU64Split> {
    const empty: []const u8 = [];
    if (buf.len < 8) {
        return SizeResult<ReadU64Split>.fromErr(
            SizeError.forDst(buf.len, 8, 0, false, "u64"),
            ReadSplit<u64> { value: 0, rest: empty },
        );
    }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((buf[i] as u64) << ((i * 8) as u6));
    }
    return SizeResult<ReadU64Split>.fromOk(ReadSplit<u64> { value: v, rest: buf[8..buf.len] });
}

/// Reads an unaligned `u32` from the suffix of `buf` (`u32::read_from_suffix`).
pub fn readU32FromSuffix(buf: []const u8): SizeResult<ReadU32Split> {
    const empty: []const u8 = [];
    if (buf.len < 4) {
        return SizeResult<ReadU32Split>.fromErr(
            SizeError.forDst(buf.len, 4, 0, false, "u32"),
            ReadSplit<u32> { value: 0, rest: empty },
        );
    }
    const split = buf.len - 4;
    const v: u32 = (buf[split] as u32)
        | ((buf[split + 1] as u32) << 8)
        | ((buf[split + 2] as u32) << 16)
        | ((buf[split + 3] as u32) << 24);
    return SizeResult<ReadU32Split>.fromOk(ReadSplit<u32> { value: v, rest: buf[0..split] });
}

/// Reads an unaligned `u64` from the suffix of `buf` (`u64::read_from_suffix`).
pub fn readU64FromSuffix(buf: []const u8): SizeResult<ReadU64Split> {
    const empty: []const u8 = [];
    if (buf.len < 8) {
        return SizeResult<ReadU64Split>.fromErr(
            SizeError.forDst(buf.len, 8, 0, false, "u64"),
            ReadSplit<u64> { value: 0, rest: empty },
        );
    }
    const split = buf.len - 8;
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((buf[split + i] as u64) << ((i * 8) as u6));
    }
    return SizeResult<ReadU64Split>.fromOk(ReadSplit<u64> { value: v, rest: buf[0..split] });
}

/// Feature-gated helper validating heap zeroed allocation sizing (`FromZeros::try_new_box_zeroed`).
@cfg(FEATURE_ALLOC)
pub fn validateBoxZeroedLayout(layout: DstLayout, elems: usize): AllocResult<usize> {
    const sz_opt = layout.sizeForElems(elems);
    if (sz := sz_opt) {
        return AllocResult<usize>.fromOk(sz);
    }
    return AllocResult<usize>.fromErr(AllocError.withLayout(0, layout.alignBytes()), 0);
}

/// Feature-gated helper indicating whether `FromBytes::read_from_io` is enabled.
@cfg(FEATURE_STD)
pub fn fromBytesStdIoEnabled(): bool {
    return true;
}

// ============================================================================
// Extended `FromBytes` Typed Slice Views & Streaming Deserializer
// ============================================================================

pub type ReadI16Split = ReadSplit<i16>;
pub type ReadI32Split = ReadSplit<i32>;
pub type ReadI64Split = ReadSplit<i64>;
pub type ReadF32Split = ReadSplit<f32>;
pub type ReadF64Split = ReadSplit<f64>;
pub type ReadU8Split = ReadSplit<u8>;
pub type ReadU128Split = ReadSplit<u128>;

/// Reads a `u8` from the prefix of `buf`.
pub fn readU8FromPrefix(buf: []const u8): SizeResult<ReadU8Split> {
    const empty: []const u8 = [];
    if (buf.len < 1) {
        return SizeResult<ReadU8Split>.fromErr(
            SizeError.forDst(buf.len, 1, 0, false, "u8"),
            ReadU8Split { value: 0, rest: empty },
        );
    }
    return SizeResult<ReadU8Split>.fromOk(ReadU8Split { value: buf[0], rest: buf[1..buf.len] });
}

/// Reads an `i16` from the prefix of `buf`.
pub fn readI16FromPrefix(buf: []const u8): SizeResult<ReadI16Split> {
    const empty: []const u8 = [];
    const r = readU16FromPrefix(buf);
    if (!r.ok) {
        return SizeResult<ReadI16Split>.fromErr(r.err, ReadI16Split { value: 0, rest: empty });
    }
    const sv: i16 = @bitCast(r.value.value);
    return SizeResult<ReadI16Split>.fromOk(ReadI16Split { value: sv, rest: r.value.rest });
}

/// Reads an `i32` from the prefix of `buf`.
pub fn readI32FromPrefix(buf: []const u8): SizeResult<ReadI32Split> {
    const empty: []const u8 = [];
    const r = readU32FromPrefix(buf);
    if (!r.ok) {
        return SizeResult<ReadI32Split>.fromErr(r.err, ReadI32Split { value: 0, rest: empty });
    }
    const sv: i32 = @bitCast(r.value.value);
    return SizeResult<ReadI32Split>.fromOk(ReadI32Split { value: sv, rest: r.value.rest });
}

/// Reads an `i64` from the prefix of `buf`.
pub fn readI64FromPrefix(buf: []const u8): SizeResult<ReadI64Split> {
    const empty: []const u8 = [];
    const r = readU64FromPrefix(buf);
    if (!r.ok) {
        return SizeResult<ReadI64Split>.fromErr(r.err, ReadI64Split { value: 0, rest: empty });
    }
    const sv: i64 = @bitCast(r.value.value);
    return SizeResult<ReadI64Split>.fromOk(ReadI64Split { value: sv, rest: r.value.rest });
}

/// Reads an `f32` from the prefix of `buf`.
pub fn readF32FromPrefix(buf: []const u8): SizeResult<ReadF32Split> {
    const empty: []const u8 = [];
    const r = readU32FromPrefix(buf);
    if (!r.ok) {
        return SizeResult<ReadF32Split>.fromErr(r.err, ReadF32Split { value: 0.0, rest: empty });
    }
    const fv: f32 = @bitCast(r.value.value);
    return SizeResult<ReadF32Split>.fromOk(ReadF32Split { value: fv, rest: r.value.rest });
}

/// Reads an `f64` from the prefix of `buf`.
pub fn readF64FromPrefix(buf: []const u8): SizeResult<ReadF64Split> {
    const empty: []const u8 = [];
    const r = readU64FromPrefix(buf);
    if (!r.ok) {
        return SizeResult<ReadF64Split>.fromErr(r.err, ReadF64Split { value: 0.0, rest: empty });
    }
    const fv: f64 = @bitCast(r.value.value);
    return SizeResult<ReadF64Split>.fromOk(ReadF64Split { value: fv, rest: r.value.rest });
}

/// Reads a `u128` from the prefix of `buf`.
pub fn readU128FromPrefix(buf: []const u8): SizeResult<ReadU128Split> {
    const empty: []const u8 = [];
    if (buf.len < 16) {
        return SizeResult<ReadU128Split>.fromErr(
            SizeError.forDst(buf.len, 16, 0, false, "u128"),
            ReadU128Split { value: 0, rest: empty },
        );
    }
    const r = readU128FromBytes(buf[0..16]);
    if (!r.ok) {
        return SizeResult<ReadU128Split>.fromErr(r.err, ReadU128Split { value: 0, rest: empty });
    }
    return SizeResult<ReadU128Split>.fromOk(ReadU128Split { value: r.value, rest: buf[16..buf.len] });
}

/// Alignment-checked zero-copy view of `[]const u8` as `[]const u16` (`<[u16]>::ref_from_bytes`).
pub fn refFromBytesSliceU16(buf: []const u8): CastResult<[]const u16> {
    const empty: []const u16 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 2)) {
            return CastResult<[]const u16>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 2, 2, "[u16]") },
                empty,
            );
        }
        if ((buf.len % 2) != 0) {
            return CastResult<[]const u16>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 2, true, "[u16]") },
                empty,
            );
        }
        const count = buf.len / 2;
        if (count == 0) { return CastResult<[]const u16>.fromOk(empty); }
        const ptr: [*]const u16 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]const u16>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy view of `[]const u8` as `[]const u64` (`<[u64]>::ref_from_bytes`).
pub fn refFromBytesSliceU64(buf: []const u8): CastResult<[]const u64> {
    const empty: []const u64 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 8)) {
            return CastResult<[]const u64>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 8, 8, "[u64]") },
                empty,
            );
        }
        if ((buf.len % 8) != 0) {
            return CastResult<[]const u64>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 8, true, "[u64]") },
                empty,
            );
        }
        const count = buf.len / 8;
        if (count == 0) { return CastResult<[]const u64>.fromOk(empty); }
        const ptr: [*]const u64 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]const u64>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy view of `[]const u8` as `[]const f32` (`<[f32]>::ref_from_bytes`).
pub fn refFromBytesSliceF32(buf: []const u8): CastResult<[]const f32> {
    const empty: []const f32 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 4)) {
            return CastResult<[]const f32>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 4, 4, "[f32]") },
                empty,
            );
        }
        if ((buf.len % 4) != 0) {
            return CastResult<[]const f32>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 4, true, "[f32]") },
                empty,
            );
        }
        const count = buf.len / 4;
        if (count == 0) { return CastResult<[]const f32>.fromOk(empty); }
        const ptr: [*]const f32 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]const f32>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy view of `[]const u8` as `[]const f64` (`<[f64]>::ref_from_bytes`).
pub fn refFromBytesSliceF64(buf: []const u8): CastResult<[]const f64> {
    const empty: []const f64 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 8)) {
            return CastResult<[]const f64>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 8, 8, "[f64]") },
                empty,
            );
        }
        if ((buf.len % 8) != 0) {
            return CastResult<[]const f64>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 8, true, "[f64]") },
                empty,
            );
        }
        const count = buf.len / 8;
        if (count == 0) { return CastResult<[]const f64>.fromOk(empty); }
        const ptr: [*]const f64 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]const f64>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy mutable view of `[]u8` as `[]u16` (`<[u16]>::mut_from_bytes`).
pub fn mutFromBytesSliceU16(buf: []u8): CastResult<[]u16> {
    const empty: []u16 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 2)) {
            return CastResult<[]u16>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 2, 2, "[u16]") },
                empty,
            );
        }
        if ((buf.len % 2) != 0) {
            return CastResult<[]u16>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 2, true, "[u16]") },
                empty,
            );
        }
        const count = buf.len / 2;
        if (count == 0) { return CastResult<[]u16>.fromOk(empty); }
        const ptr: [*]u16 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]u16>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy mutable view of `[]u8` as `[]u32` (`<[u32]>::mut_from_bytes`).
pub fn mutFromBytesSliceU32(buf: []u8): CastResult<[]u32> {
    const empty: []u32 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 4)) {
            return CastResult<[]u32>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 4, 4, "[u32]") },
                empty,
            );
        }
        if ((buf.len % 4) != 0) {
            return CastResult<[]u32>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 4, true, "[u32]") },
                empty,
            );
        }
        const count = buf.len / 4;
        if (count == 0) { return CastResult<[]u32>.fromOk(empty); }
        const ptr: [*]u32 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]u32>.fromOk(ptr[0..count]);
    }
}

/// Alignment-checked zero-copy mutable view of `[]u8` as `[]u64` (`<[u64]>::mut_from_bytes`).
pub fn mutFromBytesSliceU64(buf: []u8): CastResult<[]u64> {
    const empty: []u64 = [];
    unsafe {
        const ptr_addr = @intFromPtr(buf.ptr);
        if (!isAlignedTo(ptr_addr, 8)) {
            return CastResult<[]u64>.fromErr(
                CastError.Alignment { err: AlignmentError.withDst(ptr_addr, buf.len, 8, 8, "[u64]") },
                empty,
            );
        }
        if ((buf.len % 8) != 0) {
            return CastResult<[]u64>.fromErr(
                CastError.Size { err: SizeError.forDst(buf.len, 0, 8, true, "[u64]") },
                empty,
            );
        }
        const count = buf.len / 8;
        if (count == 0) { return CastResult<[]u64>.fromOk(empty); }
        const ptr: [*]u64 = @ptrCast(@alignCast(buf.ptr));
        return CastResult<[]u64>.fromOk(ptr[0..count]);
    }
}

/// Sequential zero-copy byte deserializer built on `FromBytes::read_from_prefix`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteDeserializer {
    pub buf: []const u8,
    pub pos: usize,

    pub static fn new(buf: []const u8): ByteDeserializer {
        return ByteDeserializer { buf: buf, pos: 0 };
    }

    pub fn position(): usize { return _.pos; }

    pub fn remaining(): usize {
        if (_.pos >= _.buf.len) { return 0; }
        return _.buf.len - _.pos;
    }

    pub fn remainingSlice(): []const u8 {
        return _.buf[_.pos.._.buf.len];
    }

    pub fn readU8(*_): u8? {
        const r = readU8FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 1;
        return r.value.value;
    }

    pub fn readU16(*_): u16? {
        const r = readU16FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 2;
        return r.value.value;
    }

    pub fn readU32(*_): u32? {
        const r = readU32FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 4;
        return r.value.value;
    }

    pub fn readU64(*_): u64? {
        const r = readU64FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 8;
        return r.value.value;
    }

    pub fn readU128(*_): u128? {
        const r = readU128FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 16;
        return r.value.value;
    }

    pub fn readI16(*_): i16? {
        const r = readI16FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 2;
        return r.value.value;
    }

    pub fn readI32(*_): i32? {
        const r = readI32FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 4;
        return r.value.value;
    }

    pub fn readI64(*_): i64? {
        const r = readI64FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 8;
        return r.value.value;
    }

    pub fn readF32(*_): f32? {
        const r = readF32FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 4;
        return r.value.value;
    }

    pub fn readF64(*_): f64? {
        const r = readF64FromPrefix(_.buf[_.pos.._.buf.len]);
        if (!r.ok) { return null; }
        _.pos = _.pos + 8;
        return r.value.value;
    }

    pub fn readExactBytes(*_, n: usize): ([]const u8)? {
        if (_.pos + n > _.buf.len) { return null; }
        const slice = _.buf[_.pos..(_.pos + n)];
        _.pos = _.pos + n;
        return slice;
    }

    pub fn skip(*_, n: usize): bool {
        if (_.pos + n > _.buf.len) { return false; }
        _.pos = _.pos + n;
        return true;
    }
}
