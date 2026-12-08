// Regression test for packages/sval-dynamic (1:1 port of crates.io/sval_dynamic@2.22.0)

import {
    SvalValue,
    TokenBuf,
    TokenKind,
    StreamCaps,
    tokenBufStream,
    Tag,
    Label,
    Index,
    RecordField,
    MapEntry,
    SvalResult,
    DynStream,
} from "../../packages/sval/src/index.cp";
import {
    DynValue,
    DynamicStream,
    ValueVTable,
    eraseValue,
    eraseStream,
    streamDynamic,
} from "../../packages/sval-dynamic/src/index.cp";

const std = @import("std");

fn expect(cond: bool): !void {
    if (!cond) return error.TestExpectationFailed;
}

struct CustomPoint {
    x: i32,
    y: i32,
}

fn streamCustomPoint(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const pt: *const CustomPoint = unsafe { @ptrCast(@alignCast(ctx)) };
    const lbl = Label.ident("Point");
    const r1 = s.recordBegin(null, lbl, null, 2);
    if (!r1.ok) return r1;
    const fx = Label.ident("x");
    const r2 = s.recordValueBegin(null, fx);
    if (!r2.ok) return r2;
    const r3 = s.emitI32(pt.x);
    if (!r3.ok) return r3;
    const r4 = s.recordValueEnd(null, fx);
    if (!r4.ok) return r4;
    const fy = Label.ident("y");
    const r5 = s.recordValueBegin(null, fy);
    if (!r5.ok) return r5;
    const r6 = s.emitI32(pt.y);
    if (!r6.ok) return r6;
    const r7 = s.recordValueEnd(null, fy);
    if (!r7.ok) return r7;
    return s.recordEnd(null, lbl, null);
}

const CUSTOM_POINT_VTABLE: ValueVTable = ValueVTable.minimal(streamCustomPoint);

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Erase primitive SvalValue and test fast-path accessors
    const v_bool = SvalValue.makeBool(true);
    const dv_bool = eraseValue(&v_bool);
    try expect(dv_bool.toBool().? == true);
    try expect(dv_bool.toI64() == null);

    const v_i64 = SvalValue.makeI64(-42);
    const dv_i64 = eraseValue(&v_i64);
    try expect(dv_i64.toI64().? == -42);

    const v_u32 = SvalValue.makeU32(99);
    const dv_u32 = eraseValue(&v_u32);
    try expect(dv_u32.toU32().? == 99);

    const v_f64 = SvalValue.makeF64(3.5);
    const dv_f64 = eraseValue(&v_f64);
    try expect(dv_f64.toF64().? == 3.5);

    const v_text = SvalValue.makeText("hello-dynamic");
    const dv_text = eraseValue(&v_text);
    try expect(std.mem.eql(u8, dv_text.toText().?, "hello-dynamic"));

    // 2. Stream erased DynValue through erased DynamicStream into TokenBuf
    let buf = TokenBuf.init(alloc);
    defer buf.deinit();
    let sval_s = tokenBufStream(&buf, StreamCaps.full());
    let dyn_s = eraseStream(&sval_s);

    const r1 = streamDynamic(&dyn_s, dv_text);
    try expect(r1.ok);
    const s1 = buf.asSlice();
    try expect(s1.len == 3);
    try expect(s1[0].kind == TokenKind.TextBegin);
    try expect(s1[1].kind == TokenKind.TextFragment);
    try expect(std.mem.eql(u8, s1[1].text_val, "hello-dynamic"));
    try expect(s1[2].kind == TokenKind.TextEnd);

    // 3. Test valueComputed converts borrowed fragments to computed fragments
    buf.clear();
    const r2 = dyn_s.valueComputed(dv_text);
    try expect(r2.ok);
    const s2 = buf.asSlice();
    try expect(s2.len == 3);
    try expect(s2[1].kind == TokenKind.TextFragmentComputed);

    // 4. Test custom user struct via ValueVTable.minimal + ErasedValue + ErasedStream
    buf.clear();
    const pt = CustomPoint { x: 10, y: 20 };
    const dv_pt = DynValue.init(unsafe { @ptrCast(&pt) }, &CUSTOM_POINT_VTABLE);
    const erased_v = dv_pt.eraseValue();
    let erased_s = dyn_s.eraseStream();
    const r3 = streamDynamic(erased_s.unwrap(), erased_v.unwrap());
    try expect(r3.ok);
    const s3 = buf.asSlice();
    try expect(s3.len == 8);
    try expect(s3[0].kind == TokenKind.RecordBegin);
    try expect(s3[2].kind == TokenKind.I32);
    try expect(s3[2].i128_val == 10);
    try expect(s3[5].i128_val == 20);
    try expect(s3[7].kind == TokenKind.RecordEnd);

    // 5. Direct DynamicStream methods (seq, map, tuple, enum, tag)
    buf.clear();
    try expect(dyn_s.seqBegin(1).ok);
    try expect(dyn_s.seqValueBegin().ok);
    try expect(dyn_s.emitU16(7).ok);
    try expect(dyn_s.seqValueEnd().ok);
    try expect(dyn_s.seqEnd().ok);
    const s4 = buf.asSlice();
    try expect(s4.len == 5);
    try expect(s4[2].u128_val == 7);
}
