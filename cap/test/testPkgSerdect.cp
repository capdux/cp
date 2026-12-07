// Tests for serdect (crates.io/serdect@0.4.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SerdeCtError,
    Ordering,
    BufferSerializer,
    SliceDeserializer,
    arraySerializeHexLowerOrBin,
    arraySerializeHexUpperOrBin,
    arrayDeserializeHexOrBin,
    ArrayHexLowerOrBin,
    ArrayHexUpperOrBin,
    sliceSerializeHexLowerOrBin,
    sliceSerializeHexUpperOrBin,
    sliceDeserializeHexOrBin,
    sliceDeserializeHexOrBinVec,
    SliceHexLowerOrBin,
    SliceHexUpperOrBin,
    zeroizeBytes,
} from "serdect";

test("serdect: array hex lower/upper and binary roundtrip", () => {
    const alloc = std.testing.allocator;
    const raw: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];

    // Human-readable lowercase hex
    let ser_lo = BufferSerializer.init(alloc, true);
    defer ser_lo.deinit();
    try arraySerializeHexLowerOrBin(raw[0..], &ser_lo);
    expect(std.mem.eql(u8, ser_lo.asSlice(), "deadbeef")).toBe(true);

    // Human-readable uppercase hex
    let ser_hi = BufferSerializer.init(alloc, true);
    defer ser_hi.deinit();
    try arraySerializeHexUpperOrBin(raw[0..], &ser_hi);
    expect(std.mem.eql(u8, ser_hi.asSlice(), "DEADBEEF")).toBe(true);

    // Binary mode
    let ser_bin = BufferSerializer.init(alloc, false);
    defer ser_bin.deinit();
    try arraySerializeHexLowerOrBin(raw[0..], &ser_bin);
    expect(std.mem.eql(u8, ser_bin.asSlice(), raw[0..])).toBe(true);

    // Deserialize mixed-case hex into exact-size buffer
    const de_hex = SliceDeserializer.init("DeAdBeEf", true);
    let out: [4]u8 = [0, 0, 0, 0];
    const got = try arrayDeserializeHexOrBin(out[0..], de_hex);
    expect(std.mem.eql(u8, got, raw[0..])).toBe(true);

    // Exact length mismatch must fail
    let wrong_buf: [5]u8 = [0, 0, 0, 0, 0];
    const bad: ([]const u8)? = arrayDeserializeHexOrBin(wrong_buf[0..], de_hex) catch null;
    expect(bad == null).toBe(true);

    // ArrayHexLowerOrBin / ArrayHexUpperOrBin newtypes
    const HLo4 = ArrayHexLowerOrBin(4);
    let wrapped = HLo4.from(raw);
    let ser2 = BufferSerializer.init(alloc, true);
    defer ser2.deinit();
    try wrapped.serialize(&ser2);
    expect(std.mem.eql(u8, ser2.asSlice(), "deadbeef")).toBe(true);

    const de_bin = SliceDeserializer.init(raw[0..], false);
    const decoded = try HLo4.deserialize(de_bin);
    expect(decoded.eql(wrapped)).toBe(true);
    expect(decoded.cmp(wrapped)).toBe(Ordering.Equal);

    wrapped.zeroize();
    expect(wrapped.bytes[0]).toBe(0);
    expect(wrapped.bytes[3]).toBe(0);
});

test("serdect: slice hex/binary roundtrip, upper-bound buffer, and SliceHexOrBin", () => {
    const alloc = std.testing.allocator;
    const secret: [4]u8 = [0x2A, 0x2A, 0x01, 0xFF];

    // UpperBound allows larger buffer than decoded length
    let big_buf: [16]u8 = [0; 16];
    const de_hex = SliceDeserializer.init("2a2a01ff", true);
    const prefix = try sliceDeserializeHexOrBin(big_buf[0..], de_hex);
    expect(prefix.len).toBe(4);
    expect(prefix[0]).toBe(0x2A);
    expect(prefix[3]).toBe(0xFF);

    // Allocating deserialize_hex_or_bin_vec
    const vec_bytes = try sliceDeserializeHexOrBinVec(alloc, de_hex);
    defer alloc.free(vec_bytes);
    expect(std.mem.eql(u8, vec_bytes, secret[0..])).toBe(true);

    // SliceHexUpperOrBin roundtrip
    let s_hi = try SliceHexUpperOrBin.fromSlice(alloc, secret[0..]);
    defer s_hi.deinit();
    let ser = BufferSerializer.init(alloc, true);
    defer ser.deinit();
    try s_hi.serialize(&ser);
    expect(std.mem.eql(u8, ser.asSlice(), "2A2A01FF")).toBe(true);

    const de2 = SliceDeserializer.init(ser.asSlice(), true);
    let s_lo = try SliceHexLowerOrBin.deserialize(alloc, de2);
    defer s_lo.deinit();
    expect(std.mem.eql(u8, s_lo.asRef(), secret[0..])).toBe(true);

    let tmp: [4]u8 = [1, 2, 3, 4];
    zeroizeBytes(tmp[0..]);
    expect(tmp[0] == 0 && tmp[3] == 0).toBe(true);
});
