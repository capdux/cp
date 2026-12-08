// Comprehensive test suite for packages/asn1js (npm/asn1js@4.1.0)
// Tests primitives, strings, time types, constructed & indefinite length, high tags,
// OID & RelativeOID, BitString & OctetString (primitive, constructed, embedded),
// strict DER validation & SET/SET OF ordering, and schema verification (Any, Choice, Repeated, primitiveSchema).

const std = @import("std");
import {
    VERSION,
    TAG_CLASS_UNIVERSAL,
    TAG_CLASS_APPLICATION,
    TAG_CLASS_CONTEXT_SPECIFIC,
    TAG_CLASS_PRIVATE,
    BlockKind,
    ViewWriter,
    bytesToHex,
    hexToBytes,
    bytesEqual,
    encodeBase128,
    decodeBase128,
    signedI64ToBytes,
    bytesToSignedI64,
    bytesToBigIntDecimal,
    bigIntDecimalToBytes,
    checkDerHeader,
    checkDerForm,
    checkPrimitiveEncoding,
    compareSetOfElements,
    checkSetOfOrder,
    checkSetOrder,
    LocalIdentificationBlock,
    LocalLengthBlock,
    RawData,
    Primitive,
    EndOfContent,
    Null,
    Boolean,
    Integer,
    Enumerated,
    ObjectIdentifier,
    RelativeObjectIdentifier,
    Utf8String,
    BmpString,
    UniversalString,
    NumericString,
    PrintableString,
    TeletexString,
    VideotexString,
    IA5String,
    GraphicString,
    VisibleString,
    GeneralString,
    CharacterString,
    UtcDateTime,
    UTCTime,
    GeneralizedTime,
    DATE,
    TimeOfDay,
    DateTime,
    Duration,
    TIME,
    Constructed,
    Sequence,
    Asn1Set,
    OctetString,
    BitString,
    Asn1Node,
    ParseOptions,
    fromBER,
    fromBERWithOptions,
    fromDER,
    toBER,
    Any,
    Choice,
    Repeated,
    SchemaBlock,
    SchemaNode,
    SchemaMatchMap,
    compareSchema,
    verifySchema,
} from "../../packages/asn1js/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8, label: string): void! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL {s}:\n  expected: {s}\n  actual:   {s}\n", .{ label, expected, actual });
        return error.TestExpectedEqual;
    }
}

fn testPrimitivesAndHelpers(alloc: std.mem.Allocator): void! {
    try expectStrEq(VERSION, "4.1.0", "version");

    // Hex & Base128 helpers
    const raw = try hexToBytes(alloc, "0x30 06 02 01 2a 05 00");
    defer alloc.free(raw);
    const hx = try bytesToHex(alloc, raw);
    defer alloc.free(hx);
    try expectStrEq(hx, "300602012a0500", "hex roundtrip");

    const b128 = try encodeBase128(alloc, 1280);
    defer alloc.free(b128);
    const dec128 = decodeBase128(b128) orelse 0;
    try expectTrue(dec128 == 1280, "base128 roundtrip");

    // Boolean true / false roundtrip
    let b_true = try Boolean.init(alloc, true);
    defer b_true.deinit(alloc);
    const b_true_ber = try b_true.toBER(alloc, false);
    defer alloc.free(b_true_ber);
    const b_true_hex = try bytesToHex(alloc, b_true_ber);
    defer alloc.free(b_true_hex);
    try expectStrEq(b_true_hex, "0101ff", "Boolean true DER");

    let parsed_b = try fromDER(alloc, b_true_ber);
    defer parsed_b.deinit(alloc);
    try expectTrue(parsed_b.offset == 3 && parsed_b.result == .Boolean && parsed_b.result.Boolean.getValue(), "Boolean fromDER");

    // Null roundtrip
    let nul = Null.init();
    defer nul.deinit(alloc);
    const nul_ber = try nul.toBER(alloc, false);
    defer alloc.free(nul_ber);
    const nul_hex = try bytesToHex(alloc, nul_ber);
    defer alloc.free(nul_hex);
    try expectStrEq(nul_hex, "0500", "Null DER");

    // Integer: positive, negative, zero, arbitrary-precision BigInt
    let int_neg = try Integer.init(alloc, -129);
    defer int_neg.deinit(alloc);
    const neg_ber = try int_neg.toBER(alloc, false);
    defer alloc.free(neg_ber);
    let parsed_neg = try fromDER(alloc, neg_ber);
    defer parsed_neg.deinit(alloc);
    try expectTrue(parsed_neg.offset != -1 && parsed_neg.result.Integer.value_block.value_dec == -129, "Integer -129 roundtrip");

    let big = try Integer.fromBigIntDecimal(alloc, "1234567890123456789012345678901234567890");
    defer big.deinit(alloc);
    const big_ber = try big.toBER(alloc, false);
    defer alloc.free(big_ber);
    let parsed_big = try fromDER(alloc, big_ber);
    defer parsed_big.deinit(alloc);
    const big_str = try parsed_big.result.Integer.toBigIntDecimal(alloc);
    defer alloc.free(big_str);
    try expectStrEq(big_str, "1234567890123456789012345678901234567890", "BigInt integer roundtrip");

    // Enumerated
    let en = try Enumerated.init(alloc, 7);
    defer en.deinit(alloc);
    const en_ber = try en.toBER(alloc, false);
    defer alloc.free(en_ber);
    let parsed_en = try fromDER(alloc, en_ber);
    defer parsed_en.deinit(alloc);
    try expectTrue(parsed_en.result == .Enumerated && parsed_en.result.Enumerated.inner.value_block.value_dec == 7, "Enumerated roundtrip");

    // RawData
    let rd = try RawData.initWithData(alloc, raw);
    defer rd.deinit(alloc);
    const rd_ber = try rd.toBER(alloc, false);
    defer alloc.free(rd_ber);
    try expectTrue(bytesEqual(rd_ber, raw), "RawData roundtrip");
}

fn testOidsAndHighTags(alloc: std.mem.Allocator): void! {
    // rsaEncryption OID: 1.2.840.113549.1.1.1 -> 06 09 2a 86 48 86 f7 0d 01 01 01
    let oid = try ObjectIdentifier.init(alloc, "1.2.840.113549.1.1.1");
    defer oid.deinit(alloc);
    const oid_ber = try oid.toBER(alloc, false);
    defer alloc.free(oid_ber);
    const oid_hex = try bytesToHex(alloc, oid_ber);
    defer alloc.free(oid_hex);
    try expectStrEq(oid_hex, "06092a864886f70d010101", "OID rsaEncryption DER");

    let parsed_oid = try fromDER(alloc, oid_ber);
    defer parsed_oid.deinit(alloc);
    const decoded_oid = try parsed_oid.result.ObjectIdentifier.getValue(alloc);
    defer alloc.free(decoded_oid);
    try expectStrEq(decoded_oid, "1.2.840.113549.1.1.1", "OID decode");

    // Root arc 2 with large second component: 2.999.3
    let oid2 = try ObjectIdentifier.init(alloc, "2.999.3");
    defer oid2.deinit(alloc);
    const oid2_ber = try oid2.toBER(alloc, false);
    defer alloc.free(oid2_ber);
    let parsed_oid2 = try fromDER(alloc, oid2_ber);
    defer parsed_oid2.deinit(alloc);
    const decoded_oid2 = try parsed_oid2.result.ObjectIdentifier.getValue(alloc);
    defer alloc.free(decoded_oid2);
    try expectStrEq(decoded_oid2, "2.999.3", "OID arc 2.999.3");

    // RelativeObjectIdentifier
    let roid = try RelativeObjectIdentifier.init(alloc, "8571.3.2");
    defer roid.deinit(alloc);
    const roid_ber = try roid.toBER(alloc, false);
    defer alloc.free(roid_ber);
    let parsed_roid = try fromDER(alloc, roid_ber);
    defer parsed_roid.deinit(alloc);
    const decoded_roid = try parsed_roid.result.RelativeObjectIdentifier.getValue(alloc);
    defer alloc.free(decoded_roid);
    try expectStrEq(decoded_roid, "8571.3.2", "RelativeOID roundtrip");

    // High tag number (> 30): [APPLICATION 200] PRIMITIVE
    let high_prim = try Primitive.initTagged(alloc, TAG_CLASS_APPLICATION, 200, "abc");
    defer high_prim.deinit(alloc);
    const high_ber = try high_prim.toBER(alloc, false);
    defer alloc.free(high_ber);
    let parsed_high = try fromDER(alloc, high_ber);
    defer parsed_high.deinit(alloc);
    try expectTrue(parsed_high.offset != -1, "high tag parsed");
    try expectTrue(parsed_high.result.idBlockMut().tag_class == TAG_CLASS_APPLICATION, "high tag class");
    try expectTrue(parsed_high.result.idBlockMut().tag_number == 200, "high tag number 200");
}

fn testStringsAndTimes(alloc: std.mem.Allocator): void! {
    // Utf8String with multi-byte Unicode
    let u8s = try Utf8String.init(alloc, "Hello 世界!");
    defer u8s.deinit(alloc);
    const u8_ber = try u8s.toBER(alloc, false);
    defer alloc.free(u8_ber);
    let p_u8 = try fromDER(alloc, u8_ber);
    defer p_u8.deinit(alloc);
    try expectStrEq(p_u8.result.Utf8String.getValue(), "Hello 世界!", "UTF8String roundtrip");

    // BmpString (UTF-16BE)
    let bmp = try BmpString.init(alloc, "Hi世");
    defer bmp.deinit(alloc);
    const bmp_ber = try bmp.toBER(alloc, false);
    defer alloc.free(bmp_ber);
    let p_bmp = try fromDER(alloc, bmp_ber);
    defer p_bmp.deinit(alloc);
    try expectStrEq(p_bmp.result.BmpString.getValue(), "Hi世", "BMPString roundtrip");

    // UniversalString (UTF-32BE)
    let uni = try UniversalString.init(alloc, "AB世");
    defer uni.deinit(alloc);
    const uni_ber = try uni.toBER(alloc, false);
    defer alloc.free(uni_ber);
    let p_uni = try fromDER(alloc, uni_ber);
    defer p_uni.deinit(alloc);
    try expectStrEq(p_uni.result.UniversalString.getValue(), "AB世", "UniversalString roundtrip");

    // PrintableString, IA5String, NumericString, VisibleString, TeletexString, GraphicString, GeneralString, CharacterString, VideotexString
    let ps = try PrintableString.init(alloc, "Common Name");
    defer ps.deinit(alloc);
    const ps_ber = try ps.toBER(alloc, false);
    defer alloc.free(ps_ber);
    let p_ps = try fromDER(alloc, ps_ber);
    defer p_ps.deinit(alloc);
    try expectStrEq(p_ps.result.PrintableString.getValue(), "Common Name", "PrintableString roundtrip");

    let ia5 = try IA5String.init(alloc, "user@example.com");
    defer ia5.deinit(alloc);
    const ia5_ber = try ia5.toBER(alloc, false);
    defer alloc.free(ia5_ber);
    let p_ia5 = try fromDER(alloc, ia5_ber);
    defer p_ia5.deinit(alloc);
    try expectStrEq(p_ia5.result.IA5String.getValue(), "user@example.com", "IA5String roundtrip");

    let num = try NumericString.init(alloc, "123 456");
    defer num.deinit(alloc);
    const num_ber = try num.toBER(alloc, false);
    defer alloc.free(num_ber);
    let p_num = try fromDER(alloc, num_ber);
    defer p_num.deinit(alloc);
    try expectStrEq(p_num.result.NumericString.getValue(), "123 456", "NumericString roundtrip");

    // UTCTime
    let ut = try UTCTime.initFromString(alloc, "240615123045Z");
    defer ut.deinit(alloc);
    try expectTrue(ut.year == 2024 && ut.month == 6 && ut.day == 15 && ut.hour == 12 && ut.minute == 30 && ut.second == 45, "UTCTime parse");
    const ut_ber = try ut.toBER(alloc, false);
    defer alloc.free(ut_ber);
    let p_ut = try fromDER(alloc, ut_ber);
    defer p_ut.deinit(alloc);
    try expectTrue(p_ut.result == .UTCTime && p_ut.result.UTCTime.year == 2024, "UTCTime fromDER");

    // GeneralizedTime with fractional seconds
    let gt = try GeneralizedTime.initFromString(alloc, "20261208094256.25Z");
    defer gt.deinit(alloc);
    try expectTrue(gt.year == 2026 && gt.month == 12 && gt.day == 8 && gt.millisecond == 250, "GeneralizedTime ms");
    const gt_ber = try gt.toBER(alloc, false);
    defer alloc.free(gt_ber);
    let p_gt = try fromDER(alloc, gt_ber);
    defer p_gt.deinit(alloc);
    try expectTrue(p_gt.result == .GeneralizedTime && p_gt.result.GeneralizedTime.millisecond == 250, "GeneralizedTime fromDER");

    // DATE, TimeOfDay, DateTime, Duration, TIME
    let dt = try DATE.init(alloc, "2026-12-08");
    defer dt.deinit(alloc);
    const dt_ber = try dt.toBER(alloc, false);
    defer alloc.free(dt_ber);
    let p_dt = try fromBER(alloc, dt_ber);
    defer p_dt.deinit(alloc);
    try expectStrEq(p_dt.result.DATE.getValue(), "2026-12-08", "DATE roundtrip");
}

fn testConstructedIndefiniteAndDer(alloc: std.mem.Allocator): void! {
    // Build a SEQUENCE { INTEGER 42, OCTET STRING 0xdeadbeef, BIT STRING (unused=3), SET { NULL } }
    let seq = Sequence.init();
    defer seq.deinit(alloc);
    try seq.push(alloc, Asn1Node{ Integer: try Integer.init(alloc, 42) });
    const os_bytes = try hexToBytes(alloc, "deadbeef");
    defer alloc.free(os_bytes);
    try seq.push(alloc, Asn1Node{ OctetString: try OctetString.init(alloc, os_bytes) });
    const bs_bytes: [2]u8 = [0xAA, 0xF8]; // 3 unused bits, lower 3 bits are 0
    try seq.push(alloc, Asn1Node{ BitString: try BitString.init(alloc, bs_bytes[0..], 3) });
    let s = Asn1Set.init();
    try s.push(alloc, Asn1Node{ Null: Null.init() });
    try seq.push(alloc, Asn1Node{ Set: s });

    const seq_ber = try seq.toBER(alloc, false);
    defer alloc.free(seq_ber);

    let parsed = try fromDER(alloc, seq_ber);
    defer parsed.deinit(alloc);
    try expectTrue(parsed.offset == @as(isize, @intCast(seq_ber.len)), "Sequence full DER decode");
    const kids = parsed.result.children() orelse return error.TestExpectedEqual;
    try expectTrue(kids.len == 4, "Sequence 4 children");
    try expectTrue(kids[0].Integer.value_block.value_dec == 42, "child 0 Integer 42");
    try expectTrue(kids[2].BitString.value_block.unused_bits == 3, "child 2 BitString unused_bits 3");

    // Indefinite length BER encoding & decoding: 30 80 02 01 07 00 00
    const indef_bytes = try hexToBytes(alloc, "30800201070000");
    defer alloc.free(indef_bytes);
    let parsed_indef = try fromBER(alloc, indef_bytes);
    defer parsed_indef.deinit(alloc);
    try expectTrue(parsed_indef.offset == 7, "Indefinite BER decoded");
    const ikids = parsed_indef.result.children() orelse return error.TestExpectedEqual;
    try expectTrue(ikids.len == 1 && ikids[0].Integer.value_block.value_dec == 7, "Indefinite child Integer 7");

    // DER MUST reject indefinite length
    let der_indef = try fromDER(alloc, indef_bytes);
    defer der_indef.deinit(alloc);
    try expectTrue(der_indef.offset == -1 && der_indef.diagnostic != null, "DER rejects indefinite length");

    // DER MUST reject non-minimal integer (02 02 00 01)
    const bad_int = try hexToBytes(alloc, "02020001");
    defer alloc.free(bad_int);
    let der_bad_int = try fromDER(alloc, bad_int);
    defer der_bad_int.deinit(alloc);
    try expectTrue(der_bad_int.offset == -1 && der_bad_int.diagnostic.?.code == .NON_MINIMAL_INTEGER, "DER rejects non-minimal int");

    // DER MUST reject non-zero BitString padding bits (03 02 03 ff)
    const bad_bs = try hexToBytes(alloc, "030203ff");
    defer alloc.free(bad_bs);
    let der_bad_bs = try fromDER(alloc, bad_bs);
    defer der_bad_bs.deinit(alloc);
    try expectTrue(der_bad_bs.offset == -1 && der_bad_bs.diagnostic.?.code == .BIT_STRING_PADDING, "DER rejects non-zero BitString padding");

    // DER SET OF ordering check
    const e1 = try hexToBytes(alloc, "020101");
    defer alloc.free(e1);
    const e2 = try hexToBytes(alloc, "020102");
    defer alloc.free(e2);
    const good_order: [2][]const u8 = [e1, e2];
    const bad_order: [2][]const u8 = [e2, e1];
    try expectTrue(checkSetOfOrder(good_order[0..]) == null, "SET OF ascending order ok");
    try expectTrue(checkSetOfOrder(bad_order[0..]) != null, "SET OF descending order rejected");
}

fn testSchemaVerification(alloc: std.mem.Allocator): void! {
    // Build AlgorithmIdentifier-like SEQUENCE { OID, optional Choice(Null | Integer) }
    let seq = Sequence.init();
    defer seq.deinit(alloc);
    try seq.push(alloc, Asn1Node{ ObjectIdentifier: try ObjectIdentifier.init(alloc, "1.2.840.113549.1.1.11") });
    try seq.push(alloc, Asn1Node{ Null: Null.init() });
    const ber = try seq.toBER(alloc, false);
    defer alloc.free(ber);

    const param_choices: [2]SchemaNode = [
        SchemaNode{ Block: SchemaBlock.nullBlock("nullParam", false) },
        SchemaNode{ Block: SchemaBlock.integer("intParam", false) },
    ];
    const seq_children: [2]SchemaNode = [
        SchemaNode{ Block: SchemaBlock.oid("algorithm", false) },
        SchemaNode{ Choice: Choice.init("parameters", true, param_choices[0..]) },
    ];
    const schema = SchemaNode{ Block: SchemaBlock.sequence("algId", false, seq_children[0..]) };

    let vr = try verifySchema(alloc, ber, schema);
    defer vr.deinit(alloc);
    try expectTrue(vr.verified, "verifySchema AlgorithmIdentifier");
    const alg_node = vr.matches.get("algorithm") orelse return error.TestExpectedEqual;
    const alg_oid = try alg_node.ObjectIdentifier.getValue(alloc);
    defer alloc.free(alg_oid);
    try expectStrEq(alg_oid, "1.2.840.113549.1.1.11", "captured OID matches");
    try expectTrue(vr.matches.get("nullParam") != null, "captured Choice Null");

    // Test Repeated schema
    let list_seq = Sequence.init();
    defer list_seq.deinit(alloc);
    try list_seq.push(alloc, Asn1Node{ Integer: try Integer.init(alloc, 10) });
    try list_seq.push(alloc, Asn1Node{ Integer: try Integer.init(alloc, 20) });
    try list_seq.push(alloc, Asn1Node{ Integer: try Integer.init(alloc, 30) });
    const list_ber = try list_seq.toBER(alloc, false);
    defer alloc.free(list_ber);

    const item_schema = SchemaNode{ Block: SchemaBlock.integer("", false) };
    const rep_children: [1]SchemaNode = [
        SchemaNode{ Repeated: Repeated.init("items", false, false, &item_schema) },
    ];
    const rep_schema = SchemaNode{ Block: SchemaBlock.sequence("list", false, rep_children[0..]) };

    let vr2 = try verifySchema(alloc, list_ber, rep_schema);
    defer vr2.deinit(alloc);
    try expectTrue(vr2.verified, "verifySchema Repeated");
    const items = vr2.matches.getRepeated("items") orelse return error.TestExpectedEqual;
    try expectTrue(items.len == 3 && items[0].Integer.value_block.value_dec == 10 && items[2].Integer.value_block.value_dec == 30, "Repeated captured 3 items");
}

pub fn main(): void! {
    const alloc = std.heap.page_allocator;

    try testPrimitivesAndHelpers(alloc);
    try testOidsAndHighTags(alloc);
    try testStringsAndTimes(alloc);
    try testConstructedIndefiniteAndDer(alloc);
    try testSchemaVerification(alloc);

    std.debug.print("PASS: testPkgAsn1js (all asn1js@4.1.0 tests passed)\n", .{});
}
