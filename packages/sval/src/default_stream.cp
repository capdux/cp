// Default fallback implementations for `sval::Stream` data-model extensions.
// Ported 1:1 from crates.io/sval@2.22.0 src/stream.rs (`default_stream` module).

import { SvalResult, svalOk } from "./result.cp";
import { Tag, NUMBER, RUST_OPTION_NONE, RUST_UNIT } from "./tags.cp";
import { Label, Index, formatI128, formatU128, formatF32, formatF64 } from "./data.cp";
import { DynStream } from "./stream.cp";

const std = @import("std");

// ============================================================================
// Binary fallback -> Seq of u8
// ============================================================================

/// Default `binary_begin`: stream binary as a `seq` of `u8` elements.
pub fn defaultBinaryBegin(s: *DynStream, num_bytes: usize?): SvalResult {
    return s.seqBegin(num_bytes);
}

/// Default `binary_fragment`: emit each byte as a sequence element.
pub fn defaultBinaryFragment(s: *DynStream, fragment: []const u8): SvalResult {
    let i: usize = 0;
    while (i < fragment.len) {
        const r1 = s.seqValueBegin();
        if (!r1.ok) return r1;
        const r2 = s.emitU8(fragment[i]);
        if (!r2.ok) return r2;
        const r3 = s.seqValueEnd();
        if (!r3.ok) return r3;
        i += 1;
    }
    return svalOk();
}

/// Default `binary_fragment_computed`: emit each byte as a sequence element.
pub fn defaultBinaryFragmentComputed(s: *DynStream, fragment: []const u8): SvalResult {
    return defaultBinaryFragment(s, fragment);
}

/// Default `binary_end`: close the `seq`.
pub fn defaultBinaryEnd(s: *DynStream): SvalResult {
    return s.seqEnd();
}

// ============================================================================
// Integer & Float fallbacks
// ============================================================================

pub fn defaultU8(s: *DynStream, value: u8): SvalResult {
    return s.emitU16(@as(u16, value));
}

pub fn defaultU16(s: *DynStream, value: u16): SvalResult {
    return s.emitU32(@as(u32, value));
}

pub fn defaultU32(s: *DynStream, value: u32): SvalResult {
    return s.emitU64(@as(u64, value));
}

pub fn defaultU64(s: *DynStream, value: u64): SvalResult {
    if (value <= @as(u64, @intCast(std.math.maxInt(i64)))) {
        return s.emitI64(@intCast(value));
    }
    return s.emitU128(@as(u128, value));
}

pub fn defaultU128(s: *DynStream, value: u128): SvalResult {
    if (value <= @as(u128, @intCast(std.math.maxInt(i64)))) {
        return s.emitI64(@intCast(value));
    }
    let buf: [48]u8 = undefined;
    const text = formatU128(value, buf[0..]);
    return streamNumberText(s, text);
}

pub fn defaultI8(s: *DynStream, value: i8): SvalResult {
    return s.emitI16(@as(i16, value));
}

pub fn defaultI16(s: *DynStream, value: i16): SvalResult {
    return s.emitI32(@as(i32, value));
}

pub fn defaultI32(s: *DynStream, value: i32): SvalResult {
    return s.emitI64(@as(i64, value));
}

pub fn defaultI128(s: *DynStream, value: i128): SvalResult {
    if (value >= @as(i128, std.math.minInt(i64)) && value <= @as(i128, std.math.maxInt(i64))) {
        return s.emitI64(@intCast(value));
    }
    let buf: [48]u8 = undefined;
    const text = formatI128(value, buf[0..]);
    return streamNumberText(s, text);
}

pub fn defaultF32(s: *DynStream, value: f32): SvalResult {
    return s.emitF64(@floatCast(value));
}

pub fn defaultF64(s: *DynStream, value: f64): SvalResult {
    if (std.math.isNan(value) || std.math.isInf(value)) {
        return s.emitNull();
    }
    let buf: [64]u8 = undefined;
    const text = formatF64(value, buf[0..]);
    return streamNumberText(s, text);
}

/// Stream a decimal number text string wrapped in `tags::NUMBER`.
pub fn streamNumberText(s: *DynStream, text: []const u8): SvalResult {
    const r1 = s.taggedBegin(NUMBER, null, null);
    if (!r1.ok) return r1;
    const r2 = s.textBegin(text.len);
    if (!r2.ok) return r2;
    const r3 = s.textFragmentComputed(text);
    if (!r3.ok) return r3;
    const r4 = s.textEnd();
    if (!r4.ok) return r4;
    return s.taggedEnd(NUMBER, null, null);
}

// ============================================================================
// Map fallback -> Seq of 2-element Tuples
// ============================================================================

pub fn defaultMapBegin(s: *DynStream, num_entries: usize?): SvalResult {
    return s.seqBegin(num_entries);
}

pub fn defaultMapKeyBegin(s: *DynStream): SvalResult {
    const r1 = s.seqValueBegin();
    if (!r1.ok) return r1;
    const r2 = s.tupleBegin(null, null, null, 2);
    if (!r2.ok) return r2;
    return s.tupleValueBegin(null, Index.offset(0));
}

pub fn defaultMapKeyEnd(s: *DynStream): SvalResult {
    return s.tupleValueEnd(null, Index.offset(0));
}

pub fn defaultMapValueBegin(s: *DynStream): SvalResult {
    return s.tupleValueBegin(null, Index.offset(1));
}

pub fn defaultMapValueEnd(s: *DynStream): SvalResult {
    const r1 = s.tupleValueEnd(null, Index.offset(1));
    if (!r1.ok) return r1;
    const r2 = s.tupleEnd(null, null, null);
    if (!r2.ok) return r2;
    return s.seqValueEnd();
}

pub fn defaultMapEnd(s: *DynStream): SvalResult {
    return s.seqEnd();
}

// ============================================================================
// Enum / Tagged / Tag / TagHint fallbacks
// ============================================================================

pub fn defaultEnumBegin(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    return s.taggedBegin(tag, label, index);
}

pub fn defaultEnumEnd(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    return s.taggedEnd(tag, label, index);
}

pub fn defaultTaggedBegin(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    * = s;
    * = tag;
    * = label;
    * = index;
    return svalOk();
}

pub fn defaultTaggedEnd(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    * = s;
    * = tag;
    * = label;
    * = index;
    return svalOk();
}

/// Default `tag`: stream `RUST_OPTION_NONE` / `RUST_UNIT` or unlabeled tags as `null`,
/// otherwise stream the label text or index integer.
pub fn defaultTag(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    if (tag != null) {
        if (tag.?.eql(RUST_OPTION_NONE) || tag.?.eql(RUST_UNIT)) {
            return s.emitNull();
        }
    }
    if (label != null) {
        const lbl = label.?;
        const r1 = s.textBegin(lbl.asStr().len);
        if (!r1.ok) return r1;
        const r2 = s.textFragmentComputed(lbl.asStr());
        if (!r2.ok) return r2;
        return s.textEnd();
    }
    if (index != null) {
        return s.emitI128(index.?.toI128());
    }
    return s.emitNull();
}

pub fn defaultTagHint(s: *DynStream, tag: Tag): SvalResult {
    * = s;
    * = tag;
    return svalOk();
}

// ============================================================================
// Record fallback -> Map
// ============================================================================

pub fn defaultRecordBegin(s: *DynStream, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
    const r1 = s.taggedBegin(tag, label, index);
    if (!r1.ok) return r1;
    return s.mapBegin(num_entries);
}

pub fn defaultRecordValueBegin(s: *DynStream, tag: Tag?, label: Label): SvalResult {
    * = tag;
    const r1 = s.mapKeyBegin();
    if (!r1.ok) return r1;
    const lbl_str = label.asStr();
    const r2 = s.textBegin(lbl_str.len);
    if (!r2.ok) return r2;
    const r3 = s.textFragmentComputed(lbl_str);
    if (!r3.ok) return r3;
    const r4 = s.textEnd();
    if (!r4.ok) return r4;
    const r5 = s.mapKeyEnd();
    if (!r5.ok) return r5;
    return s.mapValueBegin();
}

pub fn defaultRecordValueEnd(s: *DynStream, tag: Tag?, label: Label): SvalResult {
    * = tag;
    * = label;
    return s.mapValueEnd();
}

pub fn defaultRecordEnd(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    const r1 = s.mapEnd();
    if (!r1.ok) return r1;
    return s.taggedEnd(tag, label, index);
}

// ============================================================================
// Tuple fallback -> Seq
// ============================================================================

pub fn defaultTupleBegin(s: *DynStream, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
    const r1 = s.taggedBegin(tag, label, index);
    if (!r1.ok) return r1;
    return s.seqBegin(num_entries);
}

pub fn defaultTupleValueBegin(s: *DynStream, tag: Tag?, index: Index): SvalResult {
    * = tag;
    * = index;
    return s.seqValueBegin();
}

pub fn defaultTupleValueEnd(s: *DynStream, tag: Tag?, index: Index): SvalResult {
    * = tag;
    * = index;
    return s.seqValueEnd();
}

pub fn defaultTupleEnd(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    const r1 = s.seqEnd();
    if (!r1.ok) return r1;
    return s.taggedEnd(tag, label, index);
}

// ============================================================================
// RecordTuple fallback -> Record
// ============================================================================

pub fn defaultRecordTupleBegin(s: *DynStream, tag: Tag?, label: Label?, index: Index?, num_entries: usize?): SvalResult {
    return s.recordBegin(tag, label, index, num_entries);
}

pub fn defaultRecordTupleValueBegin(s: *DynStream, tag: Tag?, label: Label, index: Index): SvalResult {
    * = index;
    return s.recordValueBegin(tag, label);
}

pub fn defaultRecordTupleValueEnd(s: *DynStream, tag: Tag?, label: Label, index: Index): SvalResult {
    * = index;
    return s.recordValueEnd(tag, label);
}

pub fn defaultRecordTupleEnd(s: *DynStream, tag: Tag?, label: Label?, index: Index?): SvalResult {
    return s.recordEnd(tag, label, index);
}
