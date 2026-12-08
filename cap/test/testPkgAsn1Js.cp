import {
    Asn1Error,
    TagClass,
    tagClassToName,
    tagClassFromName,
    derTagToName,
    derTagFromName,
    isNumstr,
    isPrintstr,
    Reporter,
    Asn1Time,
    Asn1ValueKind,
    Asn1Value,
    DERDecoder,
    DEREncoder,
    encodeNull,
    encodeBool,
    encodeInt,
    encodeBigIntUnsigned,
    encodeBitStr,
    encodeOctStr,
    encodeStr,
    encodeObjid,
    encodeTime,
    encodeSeqParts,
    encodeExplicit,
    encodeDerToPem,
    decodePemToDer,
    PEMEncoder,
    PEMDecoder,
    SchemaFieldKind,
    SchemaField,
    define,
} from "../../packages/asn1.js/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Constants & validators
    try std.testing.expectEqualStrings("universal", tagClassToName(TagClass.Universal));
    try std.testing.expectEqual(TagClass.Context, tagClassFromName("context").?);
    try std.testing.expectEqualStrings("seq", derTagToName(0x10).?);
    try std.testing.expectEqual(@as(u32, 0x06), derTagFromName("objid").?);
    try std.testing.expect(isNumstr("123 456"));
    try std.testing.expect(!isNumstr("12a"));
    try std.testing.expect(isPrintstr("Hello-World (v1.0)"));
    try std.testing.expect(!isPrintstr("bad@char"));

    // 2. Primitive DER encode/decode round-trips
    const d_null = try encodeNull(allocator);
    defer allocator.free(d_null);
    const expected_null: [2]u8 = [0x05, 0x00];
    try std.testing.expectEqualSlices(u8, &expected_null, d_null);
    let v_null = try DERDecoder.decode(allocator, d_null);
    defer v_null.deinit(allocator);
    try std.testing.expectEqual(Asn1ValueKind.Null, v_null.kind);

    const d_bool = try encodeBool(allocator, true);
    defer allocator.free(d_bool);
    let v_bool = try DERDecoder.decode(allocator, d_bool);
    defer v_bool.deinit(allocator);
    try std.testing.expect(v_bool.bool_val);

    const d_int_pos = try encodeInt(allocator, 65537);
    defer allocator.free(d_int_pos);
    let v_int_pos = try DERDecoder.decode(allocator, d_int_pos);
    defer v_int_pos.deinit(allocator);
    try std.testing.expectEqual(@as(i64, 65537), v_int_pos.int_val);

    const d_int_neg = try encodeInt(allocator, -129);
    defer allocator.free(d_int_neg);
    let v_int_neg = try DERDecoder.decode(allocator, d_int_neg);
    defer v_int_neg.deinit(allocator);
    try std.testing.expectEqual(@as(i64, -129), v_int_neg.int_val);

    // BigInt unsigned (RSA modulus style with MSB set -> prepends 0x00)
    const big_raw: [10]u8 = [0x80, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09];
    const d_big = try encodeBigIntUnsigned(allocator, &big_raw);
    defer allocator.free(d_big);
    let v_big = try DERDecoder.decode(allocator, d_big);
    defer v_big.deinit(allocator);
    try std.testing.expectEqual(Asn1ValueKind.BigInt, v_big.kind);
    try std.testing.expectEqual(@as(u8, 0x00), v_big.bytes_val[0]);

    // OID: rsaEncryption 1.2.840.113549.1.1.1
    const rsa_oid: [7]u32 = [1, 2, 840, 113549, 1, 1, 1];
    const d_oid = try encodeObjid(allocator, &rsa_oid, false);
    defer allocator.free(d_oid);
    let v_oid = try DERDecoder.decode(allocator, d_oid);
    defer v_oid.deinit(allocator);
    try std.testing.expectEqualSlices(u32, &rsa_oid, v_oid.oid_val);

    // BitString, OctetString, UTF8String, BMPString, UTCTime
    const bs_data: [2]u8 = [0xde, 0xf0];
    const d_bs = try encodeBitStr(allocator, 4, &bs_data);
    defer allocator.free(d_bs);
    let v_bs = try DERDecoder.decode(allocator, d_bs);
    defer v_bs.deinit(allocator);
    try std.testing.expectEqual(@as(u8, 4), v_bs.unused_bits);
    try std.testing.expectEqualSlices(u8, &bs_data, v_bs.bytes_val);

    const d_oct = try encodeOctStr(allocator, "hello-oct");
    defer allocator.free(d_oct);
    const d_utf8 = try encodeStr(allocator, 0x0c, "hello-utf8");
    defer allocator.free(d_utf8);
    const d_bmp = try encodeStr(allocator, 0x1e, "ABC");
    defer allocator.free(d_bmp);
    let v_bmp = try DERDecoder.decode(allocator, d_bmp);
    defer v_bmp.deinit(allocator);
    try std.testing.expectEqualStrings("ABC", v_bmp.bytes_val);

    const t_in = Asn1Time{ year: 2026, month: 12, day: 8, hour: 7, minute: 30, second: 15, is_utc: true };
    const d_time = try encodeTime(allocator, t_in);
    defer allocator.free(d_time);
    let v_time = try DERDecoder.decode(allocator, d_time);
    defer v_time.deinit(allocator);
    try std.testing.expectEqual(@as(u16, 2026), v_time.time_val.?.year);
    try std.testing.expectEqual(@as(u8, 12), v_time.time_val.?.month);

    // 3. Constructed SEQUENCE + EXPLICIT tag + PEM round-trip
    const d_exp = try encodeExplicit(allocator, 0, d_int_pos);
    defer allocator.free(d_exp);
    const parts: [4][]const u8 = .{ d_oid, d_utf8, d_oct, d_exp };
    const seq_der = try encodeSeqParts(allocator, &parts, false);
    defer allocator.free(seq_der);

    const pem_str = try encodeDerToPem(allocator, seq_der, "PUBLIC KEY");
    defer allocator.free(pem_str);
    try std.testing.expect(std.mem.indexOf(u8, pem_str, "-----BEGIN PUBLIC KEY-----") != null);
    try std.testing.expect(std.mem.indexOf(u8, pem_str, "-----END PUBLIC KEY-----") != null);

    const der_back = try decodePemToDer(allocator, pem_str, "public key");
    defer allocator.free(der_back);
    try std.testing.expectEqualSlices(u8, seq_der, der_back);

    let pem_val = try PEMDecoder.decode(allocator, pem_str, "PUBLIC KEY");
    defer pem_val.deinit(allocator);
    try std.testing.expectEqual(Asn1ValueKind.Seq, pem_val.kind);
    try std.testing.expectEqual(@as(usize, 4), pem_val.children.len);

    // Re-encode decoded tree back to DER and verify byte-for-byte identity
    const re_der = try DEREncoder.encode(allocator, &pem_val);
    defer allocator.free(re_der);
    try std.testing.expectEqualSlices(u8, seq_der, re_der);

    const re_pem = try PEMEncoder.encode(allocator, &pem_val, "TEST");
    defer allocator.free(re_pem);
    try std.testing.expect(std.mem.indexOf(u8, re_pem, "-----BEGIN TEST-----") != null);

    // 4. Declarative Asn1Entity schema decoding + Reporter path tracking
    const schema_fields: [4]SchemaField = .{
        SchemaField{ key: "algorithm", kind: SchemaFieldKind.ObjId },
        SchemaField{ key: "label", kind: SchemaFieldKind.Utf8Str },
        SchemaField{ key: "payload", kind: SchemaFieldKind.OctStr },
        SchemaField{ key: "version", kind: SchemaFieldKind.Explicit, explicit_tag: 0, optional: true },
    };
    const entity = define("AlgorithmPacket", &schema_fields);
    let rep = Reporter.init(allocator, false);
    defer rep.deinit();
    let decoded_obj = try entity.decodeDer(allocator, seq_der, &rep);
    defer decoded_obj.deinit(allocator);
    try std.testing.expect(!rep.hasErrors());
    try std.testing.expectEqualStrings("hello-utf8", decoded_obj.get("label").?.bytes_val);
    try std.testing.expectEqualStrings("hello-oct", decoded_obj.get("payload").?.bytes_val);
    try std.testing.expectEqual(@as(i64, 65537), decoded_obj.get("version").?.children[0].int_val);

    // Missing PEM section error
    try std.testing.expectError(Asn1Error.PemSectionNotFound, decodePemToDer(allocator, "no pem here", "CERT"));
}
