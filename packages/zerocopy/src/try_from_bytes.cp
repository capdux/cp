// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// `TryFromBytes` full conversion, prefix/suffix, and bit-validity verification suite.
// Mirrors `zerocopy/src/lib.rs` (`TryFromBytes` methods).

import {
    NonZeroU8,
    NonZeroU16,
    NonZeroU32,
    NonZeroU64,
    NonZeroU128,
    NonZeroUsize,
    NonZeroI8,
    NonZeroI16,
    NonZeroI32,
    NonZeroI64,
    NonZeroI128,
    NonZeroIsize,
    isAlignedTo,
} from "./util.cp";
import { DstLayout, CastType } from "./layout.cp";
import {
    AlignmentError,
    SizeError,
    ValidityError,
    ConvertError,
    TryReadError,
    ConvertResult,
    TryReadResult,
} from "./error.cp";

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;

/// Result pair for `try_read_from_prefix` / `try_read_from_suffix` returning value + remainder.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryReadSplit<T> {
    pub value: T,
    pub rest: []const u8,
}

pub type TryReadBoolSplit = TryReadSplit<bool>;
pub type TryReadCharSplit = TryReadSplit<u32>;

/// Result pair for `try_ref_from_prefix` / `try_ref_from_suffix` returning view slice + remainder.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryRefSplit {
    pub matched: []const u8,
    pub rest: []const u8,
    pub elems: usize,
}

/// Result pair for `try_mut_from_prefix` / `try_mut_from_suffix` returning mutable view + remainder.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TryMutSplit {
    pub matched: []u8,
    pub rest: []u8,
    pub elems: usize,
}

/// Validates whether `b` is a bit-valid `bool` (`0` or `1`).
pub fn isBitValidBool(b: u8): bool {
    return b == 0 || b == 1;
}

/// Validates whether `codepoint` is a valid Unicode scalar value for `char`.
///
/// Valid iff `codepoint <= 0x10FFFF` and not in the UTF-16 surrogate range `0xD800..=0xDFFF`.
pub fn isBitValidChar(codepoint: u32): bool {
    if (codepoint > 0x10FFFF) { return false; }
    if (codepoint >= 0xD800 && codepoint <= 0xDFFF) { return false; }
    return true;
}

/// Validates whether a 4-byte little-endian slice represents a valid `char`.
pub fn isBitValidCharBytes(buf: []const u8): bool {
    if (buf.len != 4) { return false; }
    const cp: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    return isBitValidChar(cp);
}

/// Validates whether a byte slice contains at least one non-zero byte (for `NonZero*` types).
pub fn isBitValidNonZeroBytes(buf: []const u8): bool {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] != 0) { return true; }
    }
    return false;
}

/// Fallibly reads a `bool` from an exact 1-byte slice (`bool::try_read_from_bytes`).
pub fn tryReadBoolFromBytes(buf: []const u8): TryReadResult<bool> {
    if (buf.len != 1) {
        return TryReadResult<bool>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 1, 0, true, "bool") },
            false,
        );
    }
    if (!isBitValidBool(buf[0])) {
        return TryReadResult<bool>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidBool(buf[0], 0) },
            false,
        );
    }
    return TryReadResult<bool>.fromOk(buf[0] == 1);
}

/// Fallibly reads a `bool` from the prefix of `buf` (`bool::try_read_from_prefix`).
pub fn tryReadBoolFromPrefix(buf: []const u8): TryReadResult<TryReadBoolSplit> {
    const empty: []const u8 = [];
    if (buf.len < 1) {
        return TryReadResult<TryReadBoolSplit>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 1, 0, false, "bool") },
            TryReadSplit<bool> { value: false, rest: empty },
        );
    }
    if (!isBitValidBool(buf[0])) {
        return TryReadResult<TryReadBoolSplit>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidBool(buf[0], 0) },
            TryReadSplit<bool> { value: false, rest: empty },
        );
    }
    return TryReadResult<TryReadBoolSplit>.fromOk(
        TryReadSplit<bool> { value: buf[0] == 1, rest: buf[1..buf.len] },
    );
}

/// Fallibly reads a `bool` from the suffix of `buf` (`bool::try_read_from_suffix`).
pub fn tryReadBoolFromSuffix(buf: []const u8): TryReadResult<TryReadBoolSplit> {
    const empty: []const u8 = [];
    if (buf.len < 1) {
        return TryReadResult<TryReadBoolSplit>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 1, 0, false, "bool") },
            TryReadSplit<bool> { value: false, rest: empty },
        );
    }
    const split = buf.len - 1;
    if (!isBitValidBool(buf[split])) {
        return TryReadResult<TryReadBoolSplit>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidBool(buf[split], split) },
            TryReadSplit<bool> { value: false, rest: empty },
        );
    }
    return TryReadResult<TryReadBoolSplit>.fromOk(
        TryReadSplit<bool> { value: buf[split] == 1, rest: buf[0..split] },
    );
}

/// Fallibly reads a Unicode `char` (`u32` scalar) from an exact 4-byte LE slice (`char::try_read_from_bytes`).
pub fn tryReadCharFromBytes(buf: []const u8): TryReadResult<u32> {
    if (buf.len != 4) {
        return TryReadResult<u32>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, true, "char") },
            0,
        );
    }
    const cp: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    if (!isBitValidChar(cp)) {
        return TryReadResult<u32>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidChar(cp, 0) },
            0,
        );
    }
    return TryReadResult<u32>.fromOk(cp);
}

/// Fallibly reads a Unicode `char` from the prefix of `buf` (`char::try_read_from_prefix`).
pub fn tryReadCharFromPrefix(buf: []const u8): TryReadResult<TryReadCharSplit> {
    const empty: []const u8 = [];
    if (buf.len < 4) {
        return TryReadResult<TryReadCharSplit>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, false, "char") },
            TryReadSplit<u32> { value: 0, rest: empty },
        );
    }
    const cp: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    if (!isBitValidChar(cp)) {
        return TryReadResult<TryReadCharSplit>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidChar(cp, 0) },
            TryReadSplit<u32> { value: 0, rest: empty },
        );
    }
    return TryReadResult<TryReadCharSplit>.fromOk(
        TryReadSplit<u32> { value: cp, rest: buf[4..buf.len] },
    );
}

/// Fallibly reads a Unicode `char` from the suffix of `buf` (`char::try_read_from_suffix`).
pub fn tryReadCharFromSuffix(buf: []const u8): TryReadResult<TryReadCharSplit> {
    const empty: []const u8 = [];
    if (buf.len < 4) {
        return TryReadResult<TryReadCharSplit>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, false, "char") },
            TryReadSplit<u32> { value: 0, rest: empty },
        );
    }
    const split = buf.len - 4;
    const cp: u32 = (buf[split] as u32)
        | ((buf[split + 1] as u32) << 8)
        | ((buf[split + 2] as u32) << 16)
        | ((buf[split + 3] as u32) << 24);
    if (!isBitValidChar(cp)) {
        return TryReadResult<TryReadCharSplit>.fromErr(
            TryReadError.Validity { err: ValidityError.invalidChar(cp, split) },
            TryReadSplit<u32> { value: 0, rest: empty },
        );
    }
    return TryReadResult<TryReadCharSplit>.fromOk(
        TryReadSplit<u32> { value: cp, rest: buf[0..split] },
    );
}

/// Fallibly reads a `NonZeroU8` from an exact 1-byte slice.
pub fn tryReadNonZeroU8FromBytes(buf: []const u8): TryReadResult<NonZeroU8> {
    const fallback = NonZeroU8 { value: 1 };
    if (buf.len != 1) {
        return TryReadResult<NonZeroU8>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 1, 0, true, "NonZeroU8") },
            fallback,
        );
    }
    if (nz := NonZeroU8.new(buf[0])) {
        return TryReadResult<NonZeroU8>.fromOk(nz);
    }
    return TryReadResult<NonZeroU8>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroU8", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroU16` (LE) from an exact 2-byte slice.
pub fn tryReadNonZeroU16FromBytes(buf: []const u8): TryReadResult<NonZeroU16> {
    const fallback = NonZeroU16 { value: 1 };
    if (buf.len != 2) {
        return TryReadResult<NonZeroU16>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 2, 0, true, "NonZeroU16") },
            fallback,
        );
    }
    const v: u16 = (buf[0] as u16) | ((buf[1] as u16) << 8);
    if (nz := NonZeroU16.new(v)) {
        return TryReadResult<NonZeroU16>.fromOk(nz);
    }
    return TryReadResult<NonZeroU16>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroU16", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroU32` (LE) from an exact 4-byte slice.
pub fn tryReadNonZeroU32FromBytes(buf: []const u8): TryReadResult<NonZeroU32> {
    const fallback = NonZeroU32 { value: 1 };
    if (buf.len != 4) {
        return TryReadResult<NonZeroU32>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, true, "NonZeroU32") },
            fallback,
        );
    }
    const v: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    if (nz := NonZeroU32.new(v)) {
        return TryReadResult<NonZeroU32>.fromOk(nz);
    }
    return TryReadResult<NonZeroU32>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroU32", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroU64` (LE) from an exact 8-byte slice.
pub fn tryReadNonZeroU64FromBytes(buf: []const u8): TryReadResult<NonZeroU64> {
    const fallback = NonZeroU64 { value: 1 };
    if (buf.len != 8) {
        return TryReadResult<NonZeroU64>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 8, 0, true, "NonZeroU64") },
            fallback,
        );
    }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((buf[i] as u64) << ((i * 8) as u6));
    }
    if (nz := NonZeroU64.new(v)) {
        return TryReadResult<NonZeroU64>.fromOk(nz);
    }
    return TryReadResult<NonZeroU64>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroU64", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroUsize` (LE) from an exact `@sizeOf(usize)`-byte slice.
pub fn tryReadNonZeroUsizeFromBytes(buf: []const u8): TryReadResult<NonZeroUsize> {
    const sz = @sizeOf(usize);
    const fallback = NonZeroUsize.min();
    if (buf.len != sz) {
        return TryReadResult<NonZeroUsize>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, sz, 0, true, "NonZeroUsize") },
            fallback,
        );
    }
    let v: usize = 0;
    let i: usize = 0;
    while (i < sz) : (i += 1) {
        v = v | ((buf[i] as usize) << ((i * 8) as u6));
    }
    if (nz := NonZeroUsize.new(v)) {
        return TryReadResult<NonZeroUsize>.fromOk(nz);
    }
    return TryReadResult<NonZeroUsize>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroUsize", 0) },
        fallback,
    );
}

/// Generic layout-driven `TryFromBytes::try_ref_from_bytes` check validating alignment,
/// exact size, and optional custom validity flag.
pub fn tryRefFromBytesLayout(
    buf: []const u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<[]const u8> {
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return ConvertResult<[]const u8>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                buf,
            );
        }
        const meta = layout.validateExactCast(buf.len);
        if (!meta.ok) {
            return ConvertResult<[]const u8>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, true, dst_name) },
                buf,
            );
        }
        if (!is_valid) {
            return ConvertResult<[]const u8>.fromErr(
                ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
                buf,
            );
        }
        return ConvertResult<[]const u8>.fromOk(buf);
    }
}

/// Generic layout-driven `TryFromBytes::try_mut_from_bytes` check validating alignment,
/// exact size, and bit validity on a mutable byte slice.
pub fn tryMutFromBytesLayout(
    buf: []u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<[]u8> {
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return ConvertResult<[]u8>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                buf,
            );
        }
        const meta = layout.validateExactCast(buf.len);
        if (!meta.ok) {
            return ConvertResult<[]u8>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, true, dst_name) },
                buf,
            );
        }
        if (!is_valid) {
            return ConvertResult<[]u8>.fromErr(
                ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
                buf,
            );
        }
        return ConvertResult<[]u8>.fromOk(buf);
    }
}

/// Generic layout-driven `TryFromBytes::try_ref_from_prefix` returning matched prefix + remainder.
pub fn tryRefFromPrefixLayout(
    buf: []const u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Prefix);
        if (!meta.ok) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `TryFromBytes::try_ref_from_suffix` returning matched suffix + leading rest.
pub fn tryRefFromSuffixLayout(
    buf: []const u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Suffix);
        if (!meta.ok) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(meta.split_at, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `TryFromBytes::try_mut_from_prefix` returning mutable prefix + remainder.
pub fn tryMutFromPrefixLayout(
    buf: []u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryMutSplit> {
    const empty: []u8 = [];
    const fallback = TryMutSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Prefix);
        if (!meta.ok) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryMutSplit>.fromOk(TryMutSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `TryFromBytes::try_mut_from_suffix` returning mutable suffix + leading rest.
pub fn tryMutFromSuffixLayout(
    buf: []u8,
    layout: DstLayout,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryMutSplit> {
    const empty: []u8 = [];
    const fallback = TryMutSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastAndConvertMetadata(addr, buf.len, CastType.Suffix);
        if (!meta.ok) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryMutSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(meta.split_at, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryMutSplit>.fromOk(TryMutSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: meta.elems,
        });
    }
}

/// Generic layout-driven `TryFromBytes::try_ref_from_prefix_with_elems`.
pub fn tryRefFromPrefixWithElemsLayout(
    buf: []const u8,
    layout: DstLayout,
    count: usize,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const req = layout.alignBytes();
        if (!isAlignedTo(addr, req)) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        const meta = layout.validateCastWithElems(buf.len, count, CastType.Prefix);
        if (!meta.ok) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(0, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[0..meta.split_at],
            rest: buf[meta.split_at..buf.len],
            elems: count,
        });
    }
}

/// Generic layout-driven `TryFromBytes::try_ref_from_suffix_with_elems`.
pub fn tryRefFromSuffixWithElemsLayout(
    buf: []const u8,
    layout: DstLayout,
    count: usize,
    is_valid: bool,
    dst_name: string,
): ConvertResult<TryRefSplit> {
    const empty: []const u8 = [];
    const fallback = TryRefSplit { matched: empty, rest: buf, elems: 0 };
    unsafe {
        const addr = @intFromPtr(buf.ptr);
        const meta = layout.validateCastWithElems(buf.len, count, CastType.Suffix);
        if (!meta.ok) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Size { err: layout.makeSizeError(buf.len, false, dst_name) },
                fallback,
            );
        }
        const suffix_addr = addr +% meta.split_at;
        const req = layout.alignBytes();
        if (!isAlignedTo(suffix_addr, req)) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Alignment { err: AlignmentError.withDst(suffix_addr, buf.len, req, layout.minSize(), dst_name) },
                fallback,
            );
        }
        if (!is_valid) {
            return ConvertResult<TryRefSplit>.fromErr(
                ConvertError.Validity { err: ValidityError.new(meta.split_at, 0, dst_name) },
                fallback,
            );
        }
        return ConvertResult<TryRefSplit>.fromOk(TryRefSplit {
            matched: buf[meta.split_at..buf.len],
            rest: buf[0..meta.split_at],
            elems: count,
        });
    }
}

/// Feature-gated helper indicating whether allocator-backed `TryFromBytes` helpers are active.
@cfg(FEATURE_ALLOC)
pub fn tryFromBytesAllocEnabled(): bool {
    return true;
}

/// Feature-gated helper indicating whether standard library `TryFromBytes` I/O helpers are active.
@cfg(FEATURE_STD)
pub fn tryFromBytesStdEnabled(): bool {
    return true;
}

// ============================================================================
// Extended `TryFromBytes` NonZeroI*, NonZeroU128, NPO Option, and Typed Ref/Mut Suite
// ============================================================================

/// Fallibly reads a `NonZeroU128` (LE) from an exact 16-byte slice.
pub fn tryReadNonZeroU128FromBytes(buf: []const u8): TryReadResult<NonZeroU128> {
    const fallback = NonZeroU128 { value: 1 };
    if (buf.len != 16) {
        return TryReadResult<NonZeroU128>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 16, 0, true, "NonZeroU128") },
            fallback,
        );
    }
    let v: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        v = v | ((buf[i] as u128) << ((i * 8) as u7));
    }
    if (nz := NonZeroU128.new(v)) {
        return TryReadResult<NonZeroU128>.fromOk(nz);
    }
    return TryReadResult<NonZeroU128>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroU128", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroI8` from an exact 1-byte slice.
pub fn tryReadNonZeroI8FromBytes(buf: []const u8): TryReadResult<NonZeroI8> {
    const fallback = NonZeroI8 { value: 1 };
    if (buf.len != 1) {
        return TryReadResult<NonZeroI8>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 1, 0, true, "NonZeroI8") },
            fallback,
        );
    }
    const sv: i8 = @bitCast(buf[0]);
    if (nz := NonZeroI8.new(sv)) {
        return TryReadResult<NonZeroI8>.fromOk(nz);
    }
    return TryReadResult<NonZeroI8>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroI8", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroI16` (LE) from an exact 2-byte slice.
pub fn tryReadNonZeroI16FromBytes(buf: []const u8): TryReadResult<NonZeroI16> {
    const fallback = NonZeroI16 { value: 1 };
    if (buf.len != 2) {
        return TryReadResult<NonZeroI16>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 2, 0, true, "NonZeroI16") },
            fallback,
        );
    }
    const raw: u16 = (buf[0] as u16) | ((buf[1] as u16) << 8);
    const sv: i16 = @bitCast(raw);
    if (nz := NonZeroI16.new(sv)) {
        return TryReadResult<NonZeroI16>.fromOk(nz);
    }
    return TryReadResult<NonZeroI16>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroI16", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroI32` (LE) from an exact 4-byte slice.
pub fn tryReadNonZeroI32FromBytes(buf: []const u8): TryReadResult<NonZeroI32> {
    const fallback = NonZeroI32 { value: 1 };
    if (buf.len != 4) {
        return TryReadResult<NonZeroI32>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, true, "NonZeroI32") },
            fallback,
        );
    }
    const raw: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    const sv: i32 = @bitCast(raw);
    if (nz := NonZeroI32.new(sv)) {
        return TryReadResult<NonZeroI32>.fromOk(nz);
    }
    return TryReadResult<NonZeroI32>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroI32", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroI64` (LE) from an exact 8-byte slice.
pub fn tryReadNonZeroI64FromBytes(buf: []const u8): TryReadResult<NonZeroI64> {
    const fallback = NonZeroI64 { value: 1 };
    if (buf.len != 8) {
        return TryReadResult<NonZeroI64>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 8, 0, true, "NonZeroI64") },
            fallback,
        );
    }
    let raw: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        raw = raw | ((buf[i] as u64) << ((i * 8) as u6));
    }
    const sv: i64 = @bitCast(raw);
    if (nz := NonZeroI64.new(sv)) {
        return TryReadResult<NonZeroI64>.fromOk(nz);
    }
    return TryReadResult<NonZeroI64>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroI64", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroI128` (LE) from an exact 16-byte slice.
pub fn tryReadNonZeroI128FromBytes(buf: []const u8): TryReadResult<NonZeroI128> {
    const fallback = NonZeroI128 { value: 1 };
    if (buf.len != 16) {
        return TryReadResult<NonZeroI128>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 16, 0, true, "NonZeroI128") },
            fallback,
        );
    }
    let raw: u128 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        raw = raw | ((buf[i] as u128) << ((i * 8) as u7));
    }
    const sv: i128 = @bitCast(raw);
    if (nz := NonZeroI128.new(sv)) {
        return TryReadResult<NonZeroI128>.fromOk(nz);
    }
    return TryReadResult<NonZeroI128>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroI128", 0) },
        fallback,
    );
}

/// Fallibly reads a `NonZeroIsize` (LE) from an exact `@sizeOf(isize)`-byte slice.
pub fn tryReadNonZeroIsizeFromBytes(buf: []const u8): TryReadResult<NonZeroIsize> {
    const sz = @sizeOf(isize);
    const fallback = NonZeroIsize { value: 1 };
    if (buf.len != sz) {
        return TryReadResult<NonZeroIsize>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, sz, 0, true, "NonZeroIsize") },
            fallback,
        );
    }
    let raw: usize = 0;
    let i: usize = 0;
    while (i < sz) : (i += 1) {
        raw = raw | ((buf[i] as usize) << ((i * 8) as u6));
    }
    const sv: isize = @bitCast(raw);
    if (nz := NonZeroIsize.new(sv)) {
        return TryReadResult<NonZeroIsize>.fromOk(nz);
    }
    return TryReadResult<NonZeroIsize>.fromErr(
        TryReadError.Validity { err: ValidityError.unexpectedZero("NonZeroIsize", 0) },
        fallback,
    );
}

pub type TryReadNzU16Split = TryReadSplit<NonZeroU16>;
pub type TryReadNzU32Split = TryReadSplit<NonZeroU32>;
pub type TryReadNzU64Split = TryReadSplit<NonZeroU64>;

/// Fallibly reads a `NonZeroU16` from the prefix of `buf`.
pub fn tryReadNonZeroU16FromPrefix(buf: []const u8): TryReadResult<TryReadNzU16Split> {
    const empty: []const u8 = [];
    const fallback = TryReadNzU16Split { value: NonZeroU16 { value: 1 }, rest: empty };
    if (buf.len < 2) {
        return TryReadResult<TryReadNzU16Split>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 2, 0, false, "NonZeroU16") },
            fallback,
        );
    }
    const r = tryReadNonZeroU16FromBytes(buf[0..2]);
    if (!r.ok) { return TryReadResult<TryReadNzU16Split>.fromErr(r.err, fallback); }
    return TryReadResult<TryReadNzU16Split>.fromOk(
        TryReadNzU16Split { value: r.value, rest: buf[2..buf.len] },
    );
}

/// Fallibly reads a `NonZeroU32` from the prefix of `buf`.
pub fn tryReadNonZeroU32FromPrefix(buf: []const u8): TryReadResult<TryReadNzU32Split> {
    const empty: []const u8 = [];
    const fallback = TryReadNzU32Split { value: NonZeroU32 { value: 1 }, rest: empty };
    if (buf.len < 4) {
        return TryReadResult<TryReadNzU32Split>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, false, "NonZeroU32") },
            fallback,
        );
    }
    const r = tryReadNonZeroU32FromBytes(buf[0..4]);
    if (!r.ok) { return TryReadResult<TryReadNzU32Split>.fromErr(r.err, fallback); }
    return TryReadResult<TryReadNzU32Split>.fromOk(
        TryReadNzU32Split { value: r.value, rest: buf[4..buf.len] },
    );
}

/// Fallibly reads a `NonZeroU64` from the prefix of `buf`.
pub fn tryReadNonZeroU64FromPrefix(buf: []const u8): TryReadResult<TryReadNzU64Split> {
    const empty: []const u8 = [];
    const fallback = TryReadNzU64Split { value: NonZeroU64 { value: 1 }, rest: empty };
    if (buf.len < 8) {
        return TryReadResult<TryReadNzU64Split>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 8, 0, false, "NonZeroU64") },
            fallback,
        );
    }
    const r = tryReadNonZeroU64FromBytes(buf[0..8]);
    if (!r.ok) { return TryReadResult<TryReadNzU64Split>.fromErr(r.err, fallback); }
    return TryReadResult<TryReadNzU64Split>.fromOk(
        TryReadNzU64Split { value: r.value, rest: buf[8..buf.len] },
    );
}

/// Validates every element in a byte slice as a valid `bool` (`[bool]::is_bit_valid`).
pub fn isBitValidBoolSlice(buf: []const u8): bool {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (!isBitValidBool(buf[i])) { return false; }
    }
    return true;
}

/// Validates every 4-byte LE chunk in `buf` as a valid Unicode scalar `char` (`[char]::is_bit_valid`).
pub fn isBitValidCharSlice(buf: []const u8): bool {
    if ((buf.len % 4) != 0) { return false; }
    let i: usize = 0;
    while (i < buf.len) : (i += 4) {
        if (!isBitValidCharBytes(buf[i..(i + 4)])) { return false; }
    }
    return true;
}

/// Validates every 4-byte chunk in `buf` as a valid `NonZeroU32` (`[NonZeroU32]::is_bit_valid`).
pub fn isBitValidNonZeroU32Slice(buf: []const u8): bool {
    if ((buf.len % 4) != 0) { return false; }
    let i: usize = 0;
    while (i < buf.len) : (i += 4) {
        if (!isBitValidNonZeroBytes(buf[i..(i + 4)])) { return false; }
    }
    return true;
}

/// Reads an `Option<NonZeroU32>` using null-pointer optimization (0 -> `null`, else `NonZeroU32`).
pub fn readOptionNonZeroU32(buf: []const u8): TryReadResult<NonZeroU32?> {
    if (buf.len != 4) {
        return TryReadResult<NonZeroU32?>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 4, 0, true, "Option<NonZeroU32>") },
            null,
        );
    }
    const v: u32 = (buf[0] as u32)
        | ((buf[1] as u32) << 8)
        | ((buf[2] as u32) << 16)
        | ((buf[3] as u32) << 24);
    return TryReadResult<NonZeroU32?>.fromOk(NonZeroU32.new(v));
}

/// Reads an `Option<NonZeroU64>` using null-pointer optimization (0 -> `null`, else `NonZeroU64`).
pub fn readOptionNonZeroU64(buf: []const u8): TryReadResult<NonZeroU64?> {
    if (buf.len != 8) {
        return TryReadResult<NonZeroU64?>.fromErr(
            TryReadError.Size { err: SizeError.forDst(buf.len, 8, 0, true, "Option<NonZeroU64>") },
            null,
        );
    }
    let v: u64 = 0;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        v = v | ((buf[i] as u64) << ((i * 8) as u6));
    }
    return TryReadResult<NonZeroU64?>.fromOk(NonZeroU64.new(v));
}
