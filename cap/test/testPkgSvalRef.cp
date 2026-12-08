// Regression test for packages/sval-ref (1:1 port of crates.io/sval_ref@2.22.0)

import {
    SvalValue,
    TokenBuf,
    TokenKind,
    StreamCaps,
    tokenBufStream,
    CONSTANT_SIZE,
    VALUE_OFFSET,
} from "../../packages/sval/src/index.cp";
import {
    ValueRef,
    Ref,
    OuterRefText,
    OuterRefBinary,
    streamRef,
    toRef,
    streamRefSlice,
    streamRefArray,
    streamRefTuple,
    streamRefTuple2,
    ValueRefSlice,
    ValueRefArray,
    ValueRefTuple,
} from "../../packages/sval-ref/src/index.cp";

const std = @import("std");

fn expect(cond: bool): !void {
    if (!cond) return error.TestExpectationFailed;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. toRef / Ref wrapping SvalValue + fast-path accessors
    const v_str = SvalValue.makeText("borrowed-ref");
    const r = toRef(&v_str);
    try expect(std.mem.eql(u8, r.toText().?, "borrowed-ref"));
    try expect(r.toI64() == null);
    try expect(r.inner() == &v_str);
    try expect(r.intoInner() == &v_str);

    const v_num = SvalValue.makeI32(123);
    const r_num = Ref.newBorrowed(&v_num);
    try expect(r_num.toI32().? == 123);

    // 2. streamRef preserves borrowed textFragment (not computed)
    let buf = TokenBuf.init(alloc);
    defer buf.deinit();
    let s = tokenBufStream(&buf, StreamCaps.full());

    try expect(streamRef(&s, r.asValueRef()).ok);
    const sl1 = buf.asSlice();
    try expect(sl1.len == 3);
    try expect(sl1[0].kind == TokenKind.TextBegin);
    try expect(sl1[1].kind == TokenKind.TextFragment);
    try expect(std.mem.eql(u8, sl1[1].text_val, "borrowed-ref"));
    try expect(sl1[2].kind == TokenKind.TextEnd);

    // 3. streamComputed converts to computed fragment
    buf.clear();
    try expect(r.asValueRef().streamComputed(&s).ok);
    const sl2 = buf.asSlice();
    try expect(sl2.len == 3);
    try expect(sl2[1].kind == TokenKind.TextFragmentComputed);

    // 4. OuterRefText and OuterRefBinary
    buf.clear();
    const ot = OuterRefText.init("outer-text");
    try expect(ot.streamRef(&s).ok);
    try expect(buf.asSlice().len == 3);
    try expect(buf.asSlice()[1].kind == TokenKind.TextFragment);

    buf.clear();
    const ob = OuterRefBinary.init("bin");
    try expect(ob.streamRef(&s).ok);
    try expect(buf.asSlice().len == 3);
    try expect(buf.asSlice()[1].kind == TokenKind.BinaryFragment);

    // 5. streamRefSlice, streamRefArray (CONSTANT_SIZE), streamRefTuple2 (VALUE_OFFSET)
    const items: [2]ValueRef = [r.asValueRef(), r_num.asValueRef()];
    buf.clear();
    try expect(streamRefSlice(&s, items[0..]).ok);
    const sl3 = buf.asSlice();
    try expect(sl3[0].kind == TokenKind.SeqBegin);
    try expect(sl3[0].num_entries.? == 2);
    try expect(sl3[sl3.len - 1].kind == TokenKind.SeqEnd);

    buf.clear();
    try expect(streamRefArray(&s, items[0..]).ok);
    const sl4 = buf.asSlice();
    try expect(sl4[0].kind == TokenKind.TaggedBegin);
    try expect(sl4[0].tag_val.?.eql(CONSTANT_SIZE));
    try expect(sl4[sl4.len - 1].kind == TokenKind.TaggedEnd);

    buf.clear();
    try expect(streamRefTuple2(&s, r.asValueRef(), r_num.asValueRef()).ok);
    const sl5 = buf.asSlice();
    try expect(sl5[0].kind == TokenKind.TupleBegin);
    try expect(sl5[1].kind == TokenKind.TupleValueBegin);
    try expect(sl5[1].index_val.?.toUsize().? == 0);
    try expect(sl5[1].index_val.?.tag_hint.?.eql(VALUE_OFFSET));
    try expect(sl5[sl5.len - 1].kind == TokenKind.TupleEnd);

    // 6. Nested ValueRefTuple inside ValueRefSlice
    buf.clear();
    const tup = ValueRefTuple.init(items[0..]);
    const outer_items: [1]ValueRef = [tup.asValueRef(&tup)];
    const outer = ValueRefSlice.init(outer_items[0..]);
    try expect(outer.streamRef(&s).ok);
    try expect(buf.asSlice()[0].kind == TokenKind.SeqBegin);
    try expect(buf.asSlice()[2].kind == TokenKind.TupleBegin);
}
