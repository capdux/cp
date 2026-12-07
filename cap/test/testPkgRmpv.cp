// cap/test/testPkgRmpv.cp — Comprehensive tests for rmpv package (crates.io/rmpv@1.3.1 1:1 port)
import { test, expect } from "cap:test";
import {
    Marker,
    Integer,
    Ordering,
    Utf8String,
    Utf8StringRef,
    Value,
    ValueRef,
    MapEntry,
    ExtValue,
    DecodeError,
    EncodeError,
    SliceReader,
    ByteWriter,
    readValue,
    readValueWithMaxDepth,
    readValueRef,
    readValueRefWithMaxDepth,
    decodeValueFromSlice,
    decodeValueStrict,
    decodeValueRefFromSlice,
    decodeValueRefStrict,
    ValueStreamDecoder,
    writeValue,
    writeValueRef,
    encodedSizeValue,
    encodedSizeValueRef,
    encodeValueToVec,
    encodeValueRefToVec,
    encodeValueToSlice,
    Timestamp,
    ArrayBuilder,
    MapBuilder,
    MapFieldReader,
    toValue,
    fromValue,
} from "rmpv";

const std = @import("std");

test("rmpv: Marker encode/decode round-trip and predicates", () => {
    const m_nil = Marker.fromU8(0xC0);
    expect(m_nil.toU8() == 0xC0).toBe(true);
    const m_fixpos = Marker.fromU8(42);
    expect(m_fixpos.toU8() == 42).toBe(true);
    expect(m_fixpos.isInt()).toBe(true);
    const m_fixneg = Marker.fromU8(0xFF);
    expect(m_fixneg.toU8() == 0xFF).toBe(true);
    expect(m_fixneg.isInt()).toBe(true);
    const m_fixstr = Marker.fromU8(0xA5);
    expect(m_fixstr.toU8() == 0xA5).toBe(true);
    expect(m_fixstr.isStr()).toBe(true);
    const m_fixarr = Marker.fromU8(0x93);
    expect(m_fixarr.toU8() == 0x93).toBe(true);
    expect(m_fixarr.isArray()).toBe(true);
    const m_fixmap = Marker.fromU8(0x82);
    expect(m_fixmap.toU8() == 0x82).toBe(true);
    expect(m_fixmap.isMap()).toBe(true);
});

test("rmpv: Integer canonicalization, predicates, and ordering", () => {
    const i_zero = Integer.fromI64(0);
    const u_zero = Integer.fromU64(0);
    expect(i_zero.eql(u_zero)).toBe(true);
    expect(i_zero.isZero()).toBe(true);
    expect(i_zero.isI64()).toBe(true);
    expect(i_zero.isU64()).toBe(true);

    const i_neg = Integer.fromI64(-100000);
    expect(i_neg.isNeg()).toBe(true);
    expect(i_neg.isI64()).toBe(true);
    expect(i_neg.isU64()).toBe(false);
    expect((i_neg.asI64() ?? 0) == -100000).toBe(true);

    const u_big = Integer.fromU64(18446744073709551615);
    expect(u_big.isU64()).toBe(true);
    expect(u_big.isI64()).toBe(false);
    expect(i_neg.cmp(i_zero) == Ordering.Less).toBe(true);
    expect(u_big.cmp(i_zero) == Ordering.Greater).toBe(true);
});

test("rmpv: Utf8String valid and invalid UTF-8 preservation", () => {
    const alloc = std.heap.page_allocator;
    let s_ok = Utf8String.fromStr(alloc, "hello 世界") catch unreachable;
    defer s_ok.deinit(alloc);
    expect(s_ok.isStr()).toBe(true);
    expect(s_ok.isErr()).toBe(false);
    expect(s_ok.eqlStr("hello 世界")).toBe(true);

    const bad_bytes: [4]u8 = [0x66, 0x6F, 0x80, 0xFF];
    let s_bad = Utf8String.fromBytes(alloc, &bad_bytes) catch unreachable;
    defer s_bad.deinit(alloc);
    expect(s_bad.isErr()).toBe(true);
    expect(s_bad.isStr()).toBe(false);
    expect(s_bad.asStr() == null).toBe(true);
    const err_info = s_bad.utf8Error().?;
    expect(err_info.validUpTo() == 2).toBe(true);
});

test("rmpv: scalar Value and ValueRef encode/decode round-trip", () => {
    const alloc = std.heap.page_allocator;
    const scalars: [17]Value = [
        Value.nil(),
        Value.fromBool(true),
        Value.fromBool(false),
        Value.fromU64(0),
        Value.fromU64(127),
        Value.fromU64(200),
        Value.fromU64(50000),
        Value.fromU64(4000000000),
        Value.fromU64(18446744073709551615),
        Value.fromI64(-1),
        Value.fromI64(-32),
        Value.fromI64(-100),
        Value.fromI64(-30000),
        Value.fromI64(-2000000000),
        Value.fromI64(-9000000000000000000),
        Value.fromF32(3.5),
        Value.fromF64(-123456.789),
    ];

    for (i of 0..scalars.len) {
        const bytes = encodeValueToVec(alloc, scalars[i]) catch unreachable;
        defer alloc.free(bytes);
        expect(bytes.len == encodedSizeValue(scalars[i])).toBe(true);

        let decoded = decodeValueStrict(alloc, bytes) catch unreachable;
        defer decoded.deinit(alloc);
        expect(decoded.eql(scalars[i])).toBe(true);

        let vref = decodeValueRefStrict(alloc, bytes) catch unreachable;
        defer vref.deinit(alloc);
        let promoted = Value.fromRef(alloc, vref) catch unreachable;
        defer promoted.deinit(alloc);
        expect(promoted.eql(scalars[i])).toBe(true);
    }
});

test("rmpv: nested Map, Array, Binary, Ext and zero-copy ValueRef", () => {
    const alloc = std.heap.page_allocator;
    let ab = ArrayBuilder.init(alloc);
    ab.pushU64(10) catch unreachable;
    ab.pushI64(-20) catch unreachable;
    ab.pushStr("cp-lang") catch unreachable;
    const bin_data: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
    ab.pushBinary(&bin_data) catch unreachable;
    const arr_val = ab.finish() catch unreachable;

    let mb = MapBuilder.init(alloc);
    mb.putStrStr("name", "rmpv") catch unreachable;
    mb.putStrU64("version", 131) catch unreachable;
    mb.putStrBool("zero_copy", true) catch unreachable;
    mb.putStrVal("items", arr_val) catch unreachable;
    const ext_bytes: [4]u8 = [1, 2, 3, 4];
    const ext_val = Value.fromExt(alloc, 42, &ext_bytes) catch unreachable;
    mb.putStrVal("custom", ext_val) catch unreachable;
    let root = mb.finish() catch unreachable;
    defer root.deinit(alloc);

    const encoded = encodeValueToVec(alloc, root) catch unreachable;
    defer alloc.free(encoded);
    expect(encoded.len == encodedSizeValue(root)).toBe(true);

    let decoded = decodeValueStrict(alloc, encoded) catch unreachable;
    defer decoded.deinit(alloc);
    expect(decoded.eql(root)).toBe(true);

    let ref_root = decodeValueRefStrict(alloc, encoded) catch unreachable;
    defer ref_root.deinit(alloc);
    const name_ref = ref_root.getKeyStr("name").?;
    expect(std.mem.eql(u8, name_ref.asStr() ?? "", "rmpv")).toBe(true);
    const items_ref = ref_root.getKeyStr("items").?;
    const item2 = items_ref.getIndex(2).?;
    expect(std.mem.eql(u8, item2.asStr() ?? "", "cp-lang")).toBe(true);
    const ext_ref = ref_root.getKeyStr("custom").?.asExt().?;
    expect(ext_ref.type_id == 42).toBe(true);
    expect(ext_ref.data.len == 4).toBe(true);

    let fixed_buf: [256]u8 = undefined;
    const slice_out = encodeValueToSlice(alloc, root, &fixed_buf) catch unreachable;
    expect(std.mem.eql(u8, slice_out, encoded)).toBe(true);

    let cloned = root.clone(alloc) catch unreachable;
    defer cloned.deinit(alloc);
    expect(cloned.eql(root)).toBe(true);

    let borrowed = root.asRef(alloc) catch unreachable;
    defer borrowed.deinit(alloc);
    expect(borrowed.eql(ref_root)).toBe(true);

    const reader = MapFieldReader.init(root) catch unreachable;
    expect(std.mem.eql(u8, reader.getStr("name") catch unreachable, "rmpv")).toBe(true);
    expect((reader.getU64("version") catch unreachable) == 131).toBe(true);
    expect(reader.getBool("zero_copy") catch unreachable).toBe(true);
});

test("rmpv: Timestamp ext (-1) 32-bit, 64-bit, and 96-bit formats", () => {
    const alloc = std.heap.page_allocator;

    const ts32 = Timestamp.init(1700000000, 0) catch unreachable;
    let v_ts32 = ts32.toValue(alloc) catch unreachable;
    defer v_ts32.deinit(alloc);
    expect(v_ts32.asExt().?.data.len == 4).toBe(true);
    expect((Timestamp.fromValue(v_ts32) catch unreachable).eql(ts32)).toBe(true);

    const ts64 = Timestamp.init(1700000000, 123456789) catch unreachable;
    let v_ts64 = ts64.toValue(alloc) catch unreachable;
    defer v_ts64.deinit(alloc);
    expect(v_ts64.asExt().?.data.len == 8).toBe(true);
    expect((Timestamp.fromValue(v_ts64) catch unreachable).eql(ts64)).toBe(true);

    const ts96 = Timestamp.init(-86400, 999999999) catch unreachable;
    let v_ts96 = ts96.toValue(alloc) catch unreachable;
    defer v_ts96.deinit(alloc);
    expect(v_ts96.asExt().?.data.len == 12).toBe(true);
    expect((Timestamp.fromValue(v_ts96) catch unreachable).eql(ts96)).toBe(true);
});

test("rmpv: depth limit, reserved marker, streaming decoder, and toValue/fromValue", () => {
    const alloc = std.heap.page_allocator;

    const nested_arr: [4]u8 = [0x91, 0x91, 0x91, 0x01];
    let rd_depth = SliceReader.init(&nested_arr);
    const depth_res = readValueWithMaxDepth(alloc, &rd_depth, 2);
    expect(depth_res == DecodeError.DepthLimitExceeded).toBe(true);

    const reserved_bytes: [1]u8 = [0xC1];
    const res_reserved = decodeValueFromSlice(alloc, &reserved_bytes);
    expect(res_reserved == DecodeError.ReservedMarker).toBe(true);

    let stream_wr = ByteWriter.init(alloc);
    defer stream_wr.deinit();
    writeValue(&stream_wr, Value.fromU64(1)) catch unreachable;
    writeValue(&stream_wr, Value.fromBool(true)) catch unreachable;
    writeValue(&stream_wr, Value.fromI64(-7)) catch unreachable;
    let stream_dec = ValueStreamDecoder.init(stream_wr.asSlice());
    let count: usize = 0;
    while (val_opt := stream_dec.nextValue(alloc) catch unreachable) {
        let v = val_opt;
        defer v.deinit(alloc);
        count += 1;
    }
    expect(count == 3).toBe(true);

    let v_num = toValue(alloc, -42 as i32) catch unreachable;
    defer v_num.deinit(alloc);
    expect((fromValue(i32, v_num) catch unreachable) == -42).toBe(true);

    let v_str = toValue(alloc, "hello") catch unreachable;
    defer v_str.deinit(alloc);
    expect(std.mem.eql(u8, fromValue([]const u8, v_str) catch unreachable, "hello")).toBe(true);
});
