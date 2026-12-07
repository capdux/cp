// Tests for asn1 (npm/asn1@0.2.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { Ber, BerReader, BerWriter, BerType, Asn1Error } from "asn1";

test("asn1: BER write & read roundtrip for primitives, OID, and nested sequences", () => {
    const alloc = std.testing.allocator;
    let w = try BerWriter.init(alloc);
    defer w.deinit();

    try w.startSequence();
    try w.writeInt(42);
    try w.writeInt(-129);
    try w.writeBoolean(true);
    try w.writeBoolean(false);
    try w.writeEnumeration(3);
    try w.writeString("hello asn1");
    try w.writeOID("1.2.840.113549.1.1");
    try w.writeNull();

    // Nested sequence with context tag
    try w.startSequenceTag(BerType.Context | BerType.Constructor | 0);
    const items: [2][]const u8 = [ "alpha", "beta" ];
    try w.writeStringArray(items[0..]);
    try w.endSequence();

    try w.endSequence();

    const encoded = try w.buffer();
    let r = BerReader.init(encoded);

    const outer_tag = try r.readSequenceTag(BerType.Sequence | BerType.Constructor);
    expect(outer_tag != null).toBe(true);
    expect(r.length() > 0).toBe(true);

    expect((try r.readInt()).? == 42).toBe(true);
    expect((try r.readInt()).? == -129).toBe(true);
    expect((try r.readBoolean()).? == true).toBe(true);
    expect((try r.readBoolean()).? == false).toBe(true);
    expect((try r.readEnumeration()).? == 3).toBe(true);
    expect(std.mem.eql(u8, (try r.readOctetString()).?, "hello asn1")).toBe(true);

    const oid = (try r.readOID(alloc, BerType.OID)).?;
    defer alloc.free(oid);
    expect(std.mem.eql(u8, oid, "1.2.840.113549.1.1")).toBe(true);

    // Null tag 0x05 + length 0x00
    expect(r.readByte(false).? == BerType.Null).toBe(true);
    expect(r.readByte(false).? == 0x00).toBe(true);

    // Nested sequence
    const inner_tag = try r.readSequenceTag(BerType.Context | BerType.Constructor | 0);
    expect(inner_tag != null).toBe(true);
    expect(std.mem.eql(u8, (try r.readOctetString()).?, "alpha")).toBe(true);
    expect(std.mem.eql(u8, (try r.readOctetString()).?, "beta")).toBe(true);
    expect(r.remain() == 0).toBe(true);
});

test("asn1: long length encoding (> 127 bytes) and unended sequence error", () => {
    const alloc = std.testing.allocator;
    let w = try BerWriter.init(alloc);
    defer w.deinit();

    let payload: [300]u8 = undefined;
    @memset(payload[0..], 'A');

    try w.startSequence();
    try w.writeBuffer(payload[0..], BerType.OctetString);
    // Unended sequence should fail buffer()
    const err_res = w.buffer();
    expect(std.meta.isError(err_res)).toBe(true);

    try w.endSequence();
    const encoded = try w.buffer();
    let r = BerReader.init(encoded);
    expect((try r.readSequence()).? == (BerType.Sequence | BerType.Constructor)).toBe(true);
    const decoded = (try r.readOctetString()).?;
    expect(decoded.len == 300).toBe(true);
    expect(decoded[0] == 'A' && decoded[299] == 'A').toBe(true);
});
