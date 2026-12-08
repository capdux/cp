// Standard type streaming adapters mirroring `sval/src/value.rs` std/core impls.
// Covers numeric slices, options, results, tuples, chars, durations, and IP addresses.

import { SvalResult, svalOk } from "./result.cp";
import {
    RUST_OPTION_SOME,
    RUST_OPTION_NONE,
    RUST_UNIT,
    CONSTANT_SIZE,
    VALUE_IDENT,
    VALUE_OFFSET,
} from "./tags.cp";
import { Label, Index } from "./data.cp";
import { DynStream } from "./stream.cp";

const std = @import("std");

// ============================================================================
// Option<T> streaming helpers
// ============================================================================

pub fn streamOptionNone(s: *DynStream): SvalResult {
    return s.emitTag(RUST_OPTION_NONE, Label.ident("None"), Index.offset(0));
}

pub fn streamOptionBool(s: *DynStream, v: bool?): SvalResult {
    if (v == null) return streamOptionNone(s);
    const lbl = Label.ident("Some");
    const idx = Index.offset(1);
    const r1 = s.taggedBegin(RUST_OPTION_SOME, lbl, idx);
    if (!r1.ok) return r1;
    const r2 = s.emitBool(v.?);
    if (!r2.ok) return r2;
    return s.taggedEnd(RUST_OPTION_SOME, lbl, idx);
}

pub fn streamOptionI64(s: *DynStream, v: i64?): SvalResult {
    if (v == null) return streamOptionNone(s);
    const lbl = Label.ident("Some");
    const idx = Index.offset(1);
    const r1 = s.taggedBegin(RUST_OPTION_SOME, lbl, idx);
    if (!r1.ok) return r1;
    const r2 = s.emitI64(v.?);
    if (!r2.ok) return r2;
    return s.taggedEnd(RUST_OPTION_SOME, lbl, idx);
}

pub fn streamOptionU64(s: *DynStream, v: u64?): SvalResult {
    if (v == null) return streamOptionNone(s);
    const lbl = Label.ident("Some");
    const idx = Index.offset(1);
    const r1 = s.taggedBegin(RUST_OPTION_SOME, lbl, idx);
    if (!r1.ok) return r1;
    const r2 = s.emitU64(v.?);
    if (!r2.ok) return r2;
    return s.taggedEnd(RUST_OPTION_SOME, lbl, idx);
}

pub fn streamOptionF64(s: *DynStream, v: f64?): SvalResult {
    if (v == null) return streamOptionNone(s);
    const lbl = Label.ident("Some");
    const idx = Index.offset(1);
    const r1 = s.taggedBegin(RUST_OPTION_SOME, lbl, idx);
    if (!r1.ok) return r1;
    const r2 = s.emitF64(v.?);
    if (!r2.ok) return r2;
    return s.taggedEnd(RUST_OPTION_SOME, lbl, idx);
}

pub fn streamOptionStr(s: *DynStream, v: ([]const u8)?): SvalResult {
    if (v == null) return streamOptionNone(s);
    const lbl = Label.ident("Some");
    const idx = Index.offset(1);
    const r1 = s.taggedBegin(RUST_OPTION_SOME, lbl, idx);
    if (!r1.ok) return r1;
    const r2 = s.text(v.?);
    if (!r2.ok) return r2;
    return s.taggedEnd(RUST_OPTION_SOME, lbl, idx);
}

// ============================================================================
// Unit & Unicode Scalar (`char`)
// ============================================================================

/// Stream Rust's `()` unit type (`tags::RUST_UNIT`).
pub fn streamUnit(s: *DynStream): SvalResult {
    return s.emitTag(RUST_UNIT, null, null);
}

/// Stream a Unicode scalar value (`u21`) as UTF-8 text.
pub fn streamChar(s: *DynStream, cp: u21): SvalResult {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, buf[0..]) catch 0;
    const r1 = s.textBegin(n);
    if (!r1.ok) return r1;
    const r2 = s.textFragmentComputed(buf[0..n]);
    if (!r2.ok) return r2;
    return s.textEnd();
}

// ============================================================================
// Primitive Slice Streaming Helpers
// ============================================================================

pub fn streamBoolSlice(s: *DynStream, items: []const bool): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitBool(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamU8Slice(s: *DynStream, items: []const u8): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitU8(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamU16Slice(s: *DynStream, items: []const u16): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitU16(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamU32Slice(s: *DynStream, items: []const u32): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitU32(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamU64Slice(s: *DynStream, items: []const u64): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitU64(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamI32Slice(s: *DynStream, items: []const i32): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitI32(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamF32Slice(s: *DynStream, items: []const f32): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitF32(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

pub fn streamF64Slice(s: *DynStream, items: []const f64): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    let i: usize = 0;
    while (i < items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = s.emitF64(items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
        i += 1;
    }
    return s.seqEnd();
}

// ============================================================================
// Standard Compound Types (Duration, IPv4, Range, Result)
// ============================================================================

/// Stream a `Duration` (secs: u64, nanos: u32) as a `Duration` record (mirrors `sval` std impl).
pub fn streamDuration(s: *DynStream, secs: u64, nanos: u32): SvalResult {
    const lbl = Label.ident("Duration");
    const r0 = s.tagHint(CONSTANT_SIZE);
    if (!r0.ok) return r0;
    const r1 = s.recordBegin(null, lbl, null, 2);
    if (!r1.ok) return r1;

    const f_secs = Label.ident("secs");
    const r2 = s.recordValueBegin(null, f_secs);
    if (!r2.ok) return r2;
    const r3 = s.emitU64(secs);
    if (!r3.ok) return r3;
    const r4 = s.recordValueEnd(null, f_secs);
    if (!r4.ok) return r4;

    const f_nanos = Label.ident("nanos");
    const r5 = s.recordValueBegin(null, f_nanos);
    if (!r5.ok) return r5;
    const r6 = s.emitU32(nanos);
    if (!r6.ok) return r6;
    const r7 = s.recordValueEnd(null, f_nanos);
    if (!r7.ok) return r7;

    return s.recordEnd(null, lbl, null);
}

/// Stream an IPv4 address `[4]u8` as dotted-decimal text (mirrors `sval` std::net::Ipv4Addr).
pub fn streamIpv4(s: *DynStream, octets: [4]u8): SvalResult {
    let buf: [24]u8 = undefined;
    const text = std.fmt.bufPrint(
        buf[0..],
        "{d}.{d}.{d}.{d}",
        .{ octets[0], octets[1], octets[2], octets[3] },
    ) catch "0.0.0.0";
    const r1 = s.textBegin(text.len);
    if (!r1.ok) return r1;
    const r2 = s.textFragmentComputed(text);
    if (!r2.ok) return r2;
    return s.textEnd();
}

/// Stream a `Result<str, str>` as an enum with `Ok` / `Err` variants.
pub fn streamResultStr(s: *DynStream, is_ok: bool, text: []const u8): SvalResult {
    const enum_lbl = Label.ident("Result");
    const r1 = s.enumBegin(null, enum_lbl, null);
    if (!r1.ok) return r1;
    const v_lbl = if (is_ok) Label.ident("Ok") else Label.ident("Err");
    const v_idx = if (is_ok) Index.offset(0) else Index.offset(1);
    const r2 = s.taggedBegin(null, v_lbl, v_idx);
    if (!r2.ok) return r2;
    const r3 = s.text(text);
    if (!r3.ok) return r3;
    const r4 = s.taggedEnd(null, v_lbl, v_idx);
    if (!r4.ok) return r4;
    return s.enumEnd(null, enum_lbl, null);
}

/// Stream a 2-element `(i64, i64)` tuple.
pub fn streamTuple2I64(s: *DynStream, a: i64, b: i64): SvalResult {
    const r1 = s.tupleBegin(null, null, null, 2);
    if (!r1.ok) return r1;
    const idx0 = Index.offset(0);
    const r2 = s.tupleValueBegin(null, idx0);
    if (!r2.ok) return r2;
    const r3 = s.emitI64(a);
    if (!r3.ok) return r3;
    const r4 = s.tupleValueEnd(null, idx0);
    if (!r4.ok) return r4;
    const idx1 = Index.offset(1);
    const r5 = s.tupleValueBegin(null, idx1);
    if (!r5.ok) return r5;
    const r6 = s.emitI64(b);
    if (!r6.ok) return r6;
    const r7 = s.tupleValueEnd(null, idx1);
    if (!r7.ok) return r7;
    return s.tupleEnd(null, null, null);
}

/// Stream a 2-element `(str, str)` tuple.
pub fn streamTuple2Str(s: *DynStream, a: []const u8, b: []const u8): SvalResult {
    const r1 = s.tupleBegin(null, null, null, 2);
    if (!r1.ok) return r1;
    const idx0 = Index.offset(0);
    const r2 = s.tupleValueBegin(null, idx0);
    if (!r2.ok) return r2;
    const r3 = s.text(a);
    if (!r3.ok) return r3;
    const r4 = s.tupleValueEnd(null, idx0);
    if (!r4.ok) return r4;
    const idx1 = Index.offset(1);
    const r5 = s.tupleValueBegin(null, idx1);
    if (!r5.ok) return r5;
    const r6 = s.text(b);
    if (!r6.ok) return r6;
    const r7 = s.tupleValueEnd(null, idx1);
    if (!r7.ok) return r7;
    return s.tupleEnd(null, null, null);
}

/// Stream a half-open range `start..end` as a `Range` record.
pub fn streamRangeI64(s: *DynStream, start: i64, end_val: i64): SvalResult {
    const lbl = Label.ident("Range");
    const r1 = s.recordBegin(null, lbl, null, 2);
    if (!r1.ok) return r1;
    const f0 = Label.ident("start");
    const r2 = s.recordValueBegin(null, f0);
    if (!r2.ok) return r2;
    const r3 = s.emitI64(start);
    if (!r3.ok) return r3;
    const r4 = s.recordValueEnd(null, f0);
    if (!r4.ok) return r4;
    const f1 = Label.ident("end");
    const r5 = s.recordValueBegin(null, f1);
    if (!r5.ok) return r5;
    const r6 = s.emitI64(end_val);
    if (!r6.ok) return r6;
    const r7 = s.recordValueEnd(null, f1);
    if (!r7.ok) return r7;
    return s.recordEnd(null, lbl, null);
}
