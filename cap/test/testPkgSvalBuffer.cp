// cap/test/testPkgSvalBuffer.cp — Tests for sval-buffer package

const std = @import("std");
import { Label, Index, SvalValue, TokenKind } from "sval";
import {
    BufferErrorKind,
    TextBuf,
    BinaryBuf,
    ValueBuf,
    ValueBufWriter,
    collectValue,
    replayToTokenBuf,
    collectText,
    collectBinary,
    PartsCursor,
    inspectIsNull,
    inspectAsBool,
    inspectAsI64,
    inspectAsF64,
    inspectAsStr,
    inspectAsBinary,
    FixedByteBuf,
    validateRawParts,
    bufferedValueEql,
    formatBufferedValue,
} from "sval-buffer";

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. TextBuf: zero-copy single borrowed fragment -> owned promotion on multi-fragment
    let tb = TextBuf.init();
    defer tb.deinit(alloc);
    assertTrue(tb.pushFragment(alloc, "hello") == null);
    assertTrue(tb.asBorrowedStr() != null);
    assertTrue(!tb.isOwned());
    assertTrue(std.mem.eql(u8, tb.asStr(), "hello"));

    assertTrue(tb.pushFragment(alloc, ", world") == null);
    assertTrue(tb.asBorrowedStr() == null);
    assertTrue(tb.isOwned());
    assertTrue(std.mem.eql(u8, tb.asStr(), "hello, world"));

    // No-alloc TextBuf allows single borrowed fragment, rejects computed/second fragment
    let tb_no = TextBuf.initNoAlloc();
    defer tb_no.deinit(alloc);
    assertTrue(tb_no.pushFragment(alloc, "borrowed") == null);
    const no_err = tb_no.pushFragment(alloc, "more");
    assertTrue(no_err != null);
    assertTrue(no_err.?.kind == BufferErrorKind.NoAlloc);

    // 2. BinaryBuf: zero-copy borrowed -> owned promotion
    let bb = BinaryBuf.init();
    defer bb.deinit(alloc);
    const raw_bytes: [3]u8 = [ 0xDE, 0xAD, 0xBE ];
    assertTrue(bb.pushFragment(alloc, &raw_bytes) == null);
    assertTrue(bb.asBorrowedSlice() != null);
    assertTrue(bb.pushByte(alloc, 0xEF) == null);
    assertTrue(bb.isOwned());
    assertTrue(bb.len() == 4);
    assertTrue(bb.asSlice()[3] == 0xEF);

    // 3. ValueBuf + ValueBufWriter: nested record with text, seq, int, bool, binary
    let vb = ValueBuf.init(alloc);
    defer vb.deinit();
    let w = ValueBufWriter.init(&vb);

    assertTrue(w.recordBegin(null, Label.ident("User"), null, 3).isOk());
    assertTrue(w.recordValueBegin(null, Label.ident("name")).isOk());
    assertTrue(w.textBegin(null).isOk());
    assertTrue(w.textFragment("Alice").isOk());
    assertTrue(w.textEnd().isOk());
    assertTrue(w.recordValueEnd(null, Label.ident("name")).isOk());

    assertTrue(w.recordValueBegin(null, Label.ident("scores")).isOk());
    assertTrue(w.seqBegin(2).isOk());
    assertTrue(w.seqValueBegin().isOk());
    assertTrue(w.writeI64(100).isOk());
    assertTrue(w.seqValueEnd().isOk());
    assertTrue(w.seqValueBegin().isOk());
    assertTrue(w.writeI64(250).isOk());
    assertTrue(w.seqValueEnd().isOk());
    assertTrue(w.seqEnd().isOk());
    assertTrue(w.recordValueEnd(null, Label.ident("scores")).isOk());

    assertTrue(w.recordValueBegin(null, Label.ident("active")).isOk());
    assertTrue(w.writeBool(true).isOk());
    assertTrue(w.recordValueEnd(null, Label.ident("active")).isOk());
    assertTrue(w.recordEnd(null, Label.ident("User"), null).isOk());

    assertTrue(vb.isComplete());

    // Borrowed BufferedValue vs Owned BufferedValue
    let borrowed_val = try vb.toValue();
    defer borrowed_val.deinit(alloc);
    let owned_val = try vb.toOwnedValue();
    defer owned_val.deinit(alloc);

    assertTrue(borrowed_val.parts.borrowed_slices.items.len == 1);
    assertTrue(owned_val.parts.borrowed_slices.items.len == 0);
    assertTrue(bufferedValueEql(&borrowed_val, &owned_val));

    // Structural validation & stats
    const stats = try validateRawParts(&owned_val.parts);
    assertTrue(stats.borrowed_parts == 0);
    assertTrue(stats.owned_parts >= 1);
    assertTrue(stats.container_parts >= 6);
    assertTrue(stats.max_depth >= 4);

    // Skip-list cursor sees 1 top-level container in O(1)
    let cursor = PartsCursor.init(&owned_val.parts);
    assertTrue(cursor.countTopLevel() == 1);

    // Replay BufferedValue back to sval.TokenBuf
    let replayed = try replayToTokenBuf(alloc, &owned_val);
    defer replayed.deinit();
    assertTrue(replayed.items.items.len >= 12);
    assertTrue(replayed.items.items[0].kind == TokenKind.RecordBegin);
    assertTrue(replayed.items.items[replayed.items.items.len - 1].kind == TokenKind.RecordEnd);

    // Human-readable debug formatter
    const formatted = try formatBufferedValue(alloc, &owned_val);
    defer alloc.free(formatted);
    assertTrue(std.mem.indexOf(u8, formatted, "User{") != null);
    assertTrue(std.mem.indexOf(u8, formatted, "\"Alice\"") != null);
    assertTrue(std.mem.indexOf(u8, formatted, "[100, 250]") != null);

    // 4. Scalar collectValue + inspectors
    let v_i64 = try collectValue(alloc, SvalValue.makeI64(-42));
    defer v_i64.deinit();
    let bv_i64 = try v_i64.toValue();
    defer bv_i64.deinit(alloc);
    assertTrue(inspectAsI64(&bv_i64).? == -42);

    let v_null = try collectValue(alloc, SvalValue.makeNull());
    defer v_null.deinit();
    let bv_null = try v_null.toValue();
    defer bv_null.deinit(alloc);
    assertTrue(inspectIsNull(&bv_null));

    let v_bool = try collectValue(alloc, SvalValue.makeBool(true));
    defer v_bool.deinit();
    let bv_bool = try v_bool.toValue();
    defer bv_bool.deinit(alloc);
    assertTrue(inspectAsBool(&bv_bool).? == true);

    let v_f64 = try collectValue(alloc, SvalValue.makeF64(3.5));
    defer v_f64.deinit();
    let bv_f64 = try v_f64.toValue();
    defer bv_f64.deinit(alloc);
    assertTrue(inspectAsF64(&bv_f64).? == 3.5);

    let v_str = try collectValue(alloc, SvalValue.makeText("cp-lang"));
    defer v_str.deinit();
    let bv_str = try v_str.toValue();
    defer bv_str.deinit(alloc);
    assertTrue(std.mem.eql(u8, inspectAsStr(&bv_str).?, "cp-lang"));

    let t_col = try collectText(alloc, SvalValue.makeText("hello"));
    defer t_col.deinit(alloc);
    assertTrue(std.mem.eql(u8, t_col.asStr(), "hello"));

    let b_col = try collectBinary(alloc, SvalValue.makeBinary(&raw_bytes));
    defer b_col.deinit(alloc);
    assertTrue(b_col.len() == 3);

    // FixedByteBuf
    let fbb = FixedByteBuf.init();
    assertTrue(fbb.extendFromSlice("abc"));
    assertTrue(fbb.push('d'));
    assertTrue(std.mem.eql(u8, fbb.asSlice(), "abcd"));
    assertTrue(fbb.pop().? == 'd');
    assertTrue(Index.init(0).toUsize().? == 0);
}
