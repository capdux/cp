// cap/test/testPkgSvalJson.cp — Tests for sval-json package
import {
    Label,
    Index,
    SvalValue,
    RecordField,
    MapEntry,
    TokenBuf,
    StreamCaps,
    tokenBufStream,
    streamDuration,
} from "sval";
import {
    JSON_VALUE,
    JSON_TEXT,
    JSON_NUMBER,
    JsonStr,
    JsonFormatter,
    streamToString,
    streamToBuf,
    streamTokensToString,
    streamJsonStr,
} from "sval-json";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    let buf: [512]u8 = undefined;

    // 1. Primitives & string escaping
    const r_null = streamToBuf(alloc, SvalValue.makeNull(), buf[0..]);
    assertTrue(r_null.ok && std.mem.eql(u8, r_null.data, "null"));

    const r_bool = streamToBuf(alloc, SvalValue.makeBool(true), buf[0..]);
    assertTrue(r_bool.ok && std.mem.eql(u8, r_bool.data, "true"));

    const r_str = streamToBuf(alloc, SvalValue.makeText("hi \"json\"\n\t\\"), buf[0..]);
    assertTrue(r_str.ok && std.mem.eql(u8, r_str.data, "\"hi \\\"json\\\"\\n\\t\\\\\""));

    // 2. Arbitrary NUMBER normalization (leading zeroes, +, -0.5, NaN -> null)
    const r_num1 = streamToBuf(alloc, SvalValue.makeNumber("+0042"), buf[0..]);
    assertTrue(r_num1.ok && std.mem.eql(u8, r_num1.data, "42"));

    const r_num2 = streamToBuf(alloc, SvalValue.makeNumber("-.5"), buf[0..]);
    assertTrue(r_num2.ok && std.mem.eql(u8, r_num2.data, "-0.5"));

    const r_num3 = streamToBuf(alloc, SvalValue.makeNumber("000"), buf[0..]);
    assertTrue(r_num3.ok && std.mem.eql(u8, r_num3.data, "0"));

    const r_nan = streamToBuf(alloc, SvalValue.makeNumber("NaN"), buf[0..]);
    assertTrue(r_nan.ok && std.mem.eql(u8, r_nan.data, "null"));

    // 3. Record serialization
    const v_name = SvalValue.makeText("cp-lang");
    const v_ver = SvalValue.makeI64(2);
    const fields: [2]RecordField = [
        RecordField { tag: null, label: Label.ident("name"), value: &v_name },
        RecordField { tag: null, label: Label.ident("ver"), value: &v_ver },
    ];
    const rec = SvalValue.makeRecord(Label.ident("Pkg"), fields[0..]);
    let owned = streamToString(alloc, rec);
    defer owned.deinit();
    assertTrue(owned.ok && std.mem.eql(u8, owned.asStr(), "{\"name\":\"cp-lang\",\"ver\":2}"));

    // 4. Sequence & binary fallback to JSON array of u8
    const b_arr: [3]u8 = [1, 2, 3];
    const r_bin = streamToBuf(alloc, SvalValue.makeBinary(b_arr[0..]), buf[0..]);
    assertTrue(r_bin.ok && std.mem.eql(u8, r_bin.data, "[1,2,3]"));

    // 5. JsonStr raw embedded JSON
    let jf = JsonFormatter.init(alloc);
    defer jf.deinit();
    let jds = jf.asStream();
    assertTrue(streamJsonStr(&jds, "{\"raw\":true}").ok);
    assertTrue(std.mem.eql(u8, jf.asStr(), "{\"raw\":true}"));

    // 6. Option Some / None
    const inner = SvalValue.makeI64(7);
    const r_some = streamToBuf(alloc, SvalValue.makeSome(&inner), buf[0..]);
    assertTrue(r_some.ok && std.mem.eql(u8, r_some.data, "7"));
    const r_none = streamToBuf(alloc, SvalValue.makeNone(), buf[0..]);
    assertTrue(r_none.ok && std.mem.eql(u8, r_none.data, "null"));

    // 7. TokenBuf -> streamTokensToString (Duration record)
    let tb = TokenBuf.init(alloc);
    defer tb.deinit();
    let tbs = tokenBufStream(&tb, StreamCaps.full());
    assertTrue(streamDuration(&tbs, 5, 100).ok);
    let dur_json = streamTokensToString(alloc, tb.asSlice());
    defer dur_json.deinit();
    assertTrue(dur_json.ok && std.mem.eql(u8, dur_json.asStr(), "{\"secs\":5,\"nanos\":100}"));

    // 8. Non-string map key rejection (seq as key)
    const bad_key_items: [1]SvalValue = [SvalValue.makeI64(1)];
    const bad_key = SvalValue.makeSeq(bad_key_items[0..]);
    const bad_val = SvalValue.makeI64(2);
    const bad_entries: [1]MapEntry = [MapEntry { key: &bad_key, value: &bad_val }];
    const r_bad = streamToBuf(alloc, SvalValue.makeMap(bad_entries[0..]), buf[0..]);
    assertTrue(!r_bad.ok && r_bad.err.isInvalidKey());

    * = JSON_VALUE;
    * = JSON_TEXT;
    * = JSON_NUMBER;
    * = JsonStr.init("{}");
    * = Index.offset(0);

    std.debug.print("testPkgSvalJson: ALL PASS\n", .{});
}
