// Tests for msgpackr (npm/msgpackr@2.1.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Packr,
    Unpackr,
    PackrStream,
    UnpackrStream,
    StructureScanner,
    ChunkState,
    Value,
    ValueKind,
    MapEntry,
    Timestamp,
    Options,
    FLOAT32_OPTIONS,
    NEVER,
    ALWAYS,
    DECIMAL_ROUND,
    REUSE_BUFFER_MODE,
    RESERVE_START_SPACE,
    pack,
    unpack,
    unpackMultiple,
    unpackChunk,
    encodeIter,
    decodeIter,
    roundFloat32,
    encodeFloat64Array,
    decodeFloat64Array,
    encodeInt32Array,
    decodeInt32Array,
    encodeBundledStrings,
    decodeBundledStrings,
    serializeStructures,
    deserializeStructures,
    RefTable,
    tokenName,
} from "msgpackr";

test("msgpackr: primitives, integers, floats, strings, binary, arrays, maps roundtrip", () => {
    const alloc = std.testing.allocator;

    // Nil, bool, ints, uints, float64, str, bin
    let entries = try alloc.alloc(MapEntry, 8);
    entries[0] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "nil")), val: Value.nil() };
    entries[1] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "ok")), val: Value.fromBool(true) };
    entries[2] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "neg")), val: Value.fromInt(-123456) };
    entries[3] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "big")), val: Value.fromUint(9876543210) };
    entries[4] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "pi")), val: Value.fromFloat64(3.1415926535) };
    entries[5] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "msg")), val: Value.fromStr(try alloc.dupe(u8, "hello msgpackr")) };
    entries[6] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "bin")), val: Value.fromBin(try alloc.dupe(u8, "\xde\xad\xbe\xef")) };
    entries[7] = MapEntry { key: Value.fromStr(try alloc.dupe(u8, "ts")), val: Value.fromTimestamp(Timestamp.init(1700000000, 123456789)) };

    let root = Value.fromMap(entries);
    defer root.deinit(alloc);

    const encoded = try pack(alloc, root);
    defer alloc.free(encoded);

    let decoded = try unpack(alloc, encoded);
    defer decoded.deinit(alloc);

    expect(decoded.eql(root)).toBe(true);
    expect(decoded.getField("ok").?.asBool().?).toBe(true);
    expect(decoded.getField("neg").?.asInt().? == -123456).toBe(true);
    expect(decoded.getField("big").?.asUint().? == 9876543210).toBe(true);
    expect(std.mem.eql(u8, decoded.getField("msg").?.asStr().?, "hello msgpackr")).toBe(true);
    expect(decoded.getField("ts").?.timestamp_val.seconds == 1700000000).toBe(true);
    expect(decoded.getField("ts").?.timestamp_val.nanoseconds == 123456789).toBe(true);
});

test("msgpackr: record structures, sequential Packr/Unpackr, and structure persistence", () => {
    const alloc = std.testing.allocator;

    let packer = Packr.init(alloc, Options { use_records: true, sequential: true });
    defer packer.deinit();
    let unpacker = Unpackr.init(alloc, Options { use_records: true, sequential: true });
    defer unpacker.deinit();

    // Two objects with identical keys share a single record structure definition
    let e1: [2]MapEntry = [
        MapEntry { key: Value.fromStr("id"), val: Value.fromInt(1) },
        MapEntry { key: Value.fromStr("name"), val: Value.fromStr("alice") },
    ];
    let e2: [2]MapEntry = [
        MapEntry { key: Value.fromStr("id"), val: Value.fromInt(2) },
        MapEntry { key: Value.fromStr("name"), val: Value.fromStr("bob") },
    ];

    const b1 = try packer.pack(Value.fromMap(e1[0..]), 0);
    defer alloc.free(b1);
    const b2 = try packer.pack(Value.fromMap(e2[0..]), 0);
    defer alloc.free(b2);

    // Second record is much smaller because keys are not repeated!
    expect(b2.len < b1.len).toBe(true);

    let d1 = try unpacker.unpack(b1);
    defer d1.deinit(alloc);
    let d2 = try unpacker.unpack(b2);
    defer d2.deinit(alloc);

    expect(d1.getField("id").?.asInt().? == 1).toBe(true);
    expect(std.mem.eql(u8, d1.getField("name").?.asStr().?, "alice")).toBe(true);
    expect(d2.getField("id").?.asInt().? == 2).toBe(true);
    expect(std.mem.eql(u8, d2.getField("name").?.asStr().?, "bob")).toBe(true);

    // Serialize & restore shared structures
    const saved = try serializeStructures(alloc, &packer.structures);
    defer alloc.free(saved);
    let unpacker2 = Unpackr.init(alloc, Options { use_records: true, sequential: true });
    defer unpacker2.deinit();
    const restored_count = try deserializeStructures(alloc, saved, &unpacker2.structures);
    expect(restored_count == 1).toBe(true);

    // unpacker2 can decode b2 directly without ever seeing b1!
    let d2_direct = try unpacker2.unpack(b2);
    defer d2_direct.deinit(alloc);
    expect(d2_direct.getField("id").?.asInt().? == 2).toBe(true);
    expect(std.mem.eql(u8, d2_direct.getField("name").?.asStr().?, "bob")).toBe(true);
});

test("msgpackr: streaming, fragmented chunks, StructureScanner, and iterators", () => {
    const alloc = std.testing.allocator;

    let ps = PackrStream.init(alloc, Options { use_records: false });
    defer ps.deinit();

    try ps.write(Value.fromStr("alpha"));
    try ps.write(Value.fromInt(42));
    try ps.write(Value.fromBool(false));

    const wire = ps.bytes();
    expect(wire.len > 6).toBe(true);

    // Feed 1 byte at a time into UnpackrStream to exercise StructureScanner & ChunkState
    let us = try UnpackrStream.init(alloc, Options { use_records: false });
    defer us.deinit();

    for (i of 0..wire.len) {
        * = try us.writeChunk(wire[i..i + 1]);
    }
    try us.flush();
    expect(us.count() == 3).toBe(true);

    const vals = try us.takeValues();
    defer {
        for (i of 0..vals.len) vals[i].deinit(alloc);
        alloc.free(vals);
    }
    expect(std.mem.eql(u8, vals[0].asStr().?, "alpha")).toBe(true);
    expect(vals[1].asInt().? == 42).toBe(true);
    expect(vals[2].asBool().? == false).toBe(true);

    // unpackMultiple
    const multi = try unpackMultiple(alloc, wire);
    defer {
        for (i of 0..multi.len) multi[i].deinit(alloc);
        alloc.free(multi);
    }
    expect(multi.len == 3).toBe(true);
});

test("msgpackr: more_types (BigInt, Set, RegExp, ErrorVal), TypedArray, BundledStrings, RefTable, float32", () => {
    const alloc = std.testing.allocator;

    // BigInt, RegExp, ErrorVal roundtrip
    let p = Packr.init(alloc, Options { use_records: false, more_types: true, use_bigint_extension: true });
    defer p.deinit();
    let u = Unpackr.init(alloc, Options { use_records: false, more_types: true });
    defer u.deinit();

    const big_v = Value.fromBigInt(12345678901234567890123456789);
    const big_b = try p.pack(big_v, 0);
    defer alloc.free(big_b);
    let big_d = try u.unpack(big_b);
    defer big_d.deinit(alloc);
    expect(big_d.bigint_val == 12345678901234567890123456789).toBe(true);

    const re_v = Value.fromRegExp("^[a-z]+$", "gi");
    const re_b = try p.pack(re_v, 0);
    defer alloc.free(re_b);
    let re_d = try u.unpack(re_b);
    defer re_d.deinit(alloc);
    expect(re_d.kind == ValueKind.RegExp).toBe(true);
    expect(std.mem.eql(u8, re_d.bytes_val, "^[a-z]+$")).toBe(true);
    expect(std.mem.eql(u8, re_d.regexp_flags, "gi")).toBe(true);

    // TypedArray Float64 & Int32
    const f64s: [3]f64 = [1.5, -2.25, 3.75];
    let f64_ext = try encodeFloat64Array(alloc, f64s[0..]);
    defer f64_ext.deinit(alloc);
    const f64_out = try decodeFloat64Array(alloc, f64_ext);
    defer alloc.free(f64_out);
    expect(f64_out.len == 3 && f64_out[0] == 1.5 && f64_out[2] == 3.75).toBe(true);

    const i32s: [2]i32 = [-100, 200];
    let i32_ext = try encodeInt32Array(alloc, i32s[0..]);
    defer i32_ext.deinit(alloc);
    const i32_out = try decodeInt32Array(alloc, i32_ext);
    defer alloc.free(i32_out);
    expect(i32_out.len == 2 && i32_out[0] == -100 && i32_out[1] == 200).toBe(true);

    // Bundled strings
    const strs: [2][]const u8 = ["foo", "bar-baz"];
    let bstr = try encodeBundledStrings(alloc, strs[0..]);
    defer bstr.deinit(alloc);
    const bstr_out = try decodeBundledStrings(alloc, bstr);
    defer {
        for (i of 0..bstr_out.len) alloc.free(bstr_out[i]);
        alloc.free(bstr_out);
    }
    expect(bstr_out.len == 2 && std.mem.eql(u8, bstr_out[1], "bar-baz")).toBe(true);

    // RefTable
    let rt = RefTable.init(alloc);
    defer rt.deinit();
    const ref_id = try rt.register(Value.fromInt(999));
    let ptr = try RefTable.makeRefPointer(alloc, ref_id);
    defer ptr.deinit(alloc);
    expect(rt.resolveRefPointer(ptr).?.asInt().? == 999).toBe(true);

    // Float32 rounding & tokenName
    expect(roundFloat32(1.25) == 1.25).toBe(true);
    expect(std.mem.eql(u8, tokenName(0xc0), "nil")).toBe(true);
});
