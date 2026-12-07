// Tests for bson (npm/bson@7.3.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BSON,
    BSONError,
    BSONType,
    BSONDocument,
    BSONElement,
    BSONValue,
    DocumentBuilder,
    ObjectId,
    Long,
    Decimal128,
    Binary,
    UUID,
    Int32,
    Double,
    Timestamp,
    BSONRegExp,
    BSONSymbol,
    Code,
    MinKey,
    MaxKey,
    SerializeOptions,
    DeserializeOptions,
    EJSON,
    EJSONOptions,
    parseToElements,
    OnDemandDocument,
    validateRawBSON,
    float32DotProduct,
    float32CosineSimilarity,
    encodePackedBitVector,
    decodePackedBitVector,
    packedBitHammingDistance,
    BSONStreamWriter,
    BSONStreamReader,
    encodeOpMsg,
    decodeOpMsg,
    addDecimal128,
    mulDecimal128,
    compareDecimal128,
    longGcd,
    longPow,
    longCheckedAdd,
    matchesFilter,
    applyUpdate,
    BSONSchema,
    PropertySchema,
    validateBSONSchema,
    SortKeySpec,
    sortDocuments,
    encodeCompoundIndexKey,
    AggStage,
    runAggregationPipeline,
    BSON_BINARY_SUBTYPE_DEFAULT,
    BSON_BINARY_SUBTYPE_BYTE_ARRAY,
} from "bson";

test("bson: ObjectId generation, hex roundtrip, timestamp, compare", () => {
    const alloc = std.testing.allocator;
    const oid1 = ObjectId.createFromTime(1700000000);
    expect(oid1.getTimestamp()).toBe(1700000000);

    const hex = try oid1.toHexString(alloc);
    defer alloc.free(hex);
    expect(hex.len).toBe(24);
    expect(ObjectId.isValidHex(hex)).toBe(true);
    expect(ObjectId.isValidHex("not-valid")).toBe(false);

    const oid2 = try ObjectId.createFromHexString(hex);
    expect(oid1.equals(oid2)).toBe(true);

    const g1 = ObjectId.init();
    const g2 = ObjectId.init();
    expect(g1.equals(g2)).toBe(false);
    expect(g1.compare(g2) <= 0).toBe(true);
});

test("bson: Long 64-bit arithmetic, bitwise, string radix, and byte conversions", () => {
    const alloc = std.testing.allocator;
    const a = try Long.fromString("9223372036854775800", false, 10);
    const b = Long.fromInt(7, false);
    const sum = a.add(b);
    expect(sum.equals(Long.MAX_VALUE)).toBe(true);

    const s10 = try sum.toString(alloc, 10);
    defer alloc.free(s10);
    expect(std.mem.eql(u8, s10, "9223372036854775807")).toBe(true);

    const s16 = try Long.fromInt(255, true).toString(alloc, 16);
    defer alloc.free(s16);
    expect(std.mem.eql(u8, s16, "ff")).toBe(true);

    const prod = Long.fromInt(100000, false).multiply(Long.fromInt(100000, false));
    expect(prod.toI64()).toBe(10000000000);
    expect((try prod.divide(Long.fromInt(100000, false))).toI64()).toBe(100000);
    expect(Long.ONE.divide(Long.ZERO) == BSONError.DivisionByZero).toBe(true);

    const le = prod.toBytesLE();
    const back = try Long.fromBytesLE(&le, false);
    expect(back.equals(prod)).toBe(true);
});

test("bson: Decimal128 BID parsing, formatting, rounding, NaN/Infinity", () => {
    const alloc = std.testing.allocator;
    const d1 = try Decimal128.fromString("12345.67890");
    const s1 = try d1.toString(alloc);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "12345.67890")).toBe(true);

    const d_neg = try Decimal128.fromString("-0.000123");
    const s_neg = try d_neg.toString(alloc);
    defer alloc.free(s_neg);
    expect(std.mem.eql(u8, s_neg, "-0.000123")).toBe(true);

    const d_nan = try Decimal128.fromString("NaN");
    expect(d_nan.isNaN()).toBe(true);
    const d_inf = try Decimal128.fromString("-Infinity");
    expect(d_inf.isInfinity()).toBe(true);
    expect(d_inf.isNegative()).toBe(true);

    const d_round = try Decimal128.fromStringWithRounding("1.23456789012345678901234567890123456789");
    const s_round = try d_round.toString(alloc);
    defer alloc.free(s_round);
    expect(s_round.len > 10).toBe(true);
});

test("bson: Binary, UUID v4, and Binary Vector (Float32, Int8, PackedBit)", () => {
    const alloc = std.testing.allocator;
    const u = UUID.generate();
    const u_str = try u.toHexString(alloc, true);
    defer alloc.free(u_str);
    expect(u_str.len).toBe(36);
    expect(UUID.isValid(u_str)).toBe(true);
    const u2 = try UUID.fromHexString(u_str);
    expect(u.equals(u2)).toBe(true);

    const floats: [3]f32 = [1.5, -2.25, 3.0];
    const fvec = try Binary.fromFloat32Array(alloc, &floats);
    defer alloc.free(fvec.buffer);
    const decoded_f = try fvec.toFloat32Array(alloc);
    defer alloc.free(decoded_f);
    expect(decoded_f.len).toBe(3);
    expect(decoded_f[0] == 1.5).toBe(true);
    expect(decoded_f[1] == -2.25).toBe(true);

    const i8s: [3]i8 = [-128, 0, 127];
    const ivec = try Binary.fromInt8Array(alloc, &i8s);
    defer alloc.free(ivec.buffer);
    const decoded_i = try ivec.toInt8Array(alloc);
    defer alloc.free(decoded_i);
    expect(decoded_i[0] == -128).toBe(true);
    expect(decoded_i[2] == 127).toBe(true);
});

test("bson: full BSON 1.1 serialize, deserialize, stream, on-demand parseToElements, and EJSON", () => {
    const alloc = std.testing.allocator;
    const oid = try ObjectId.createFromHexString("507f1f77bcf86cd799439011");
    const dec128 = try Decimal128.fromString("99.95");
    const bin_data: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
    const arr_vals: [3]BSONValue = [
        .{ .int32 = Int32.init(1) },
        .{ .string = "two" },
        .{ .boolean = true },
    ];

    let b = DocumentBuilder.init(alloc);
    defer b.deinit();
    * = try b.put("_id", .{ .object_id = oid });
    * = try b.put("name", .{ .string = "MongoDB" });
    * = try b.put("count", .{ .int32 = Int32.init(42) });
    * = try b.put("big", .{ .long = Long.fromBigInt(9007199254740993, false) });
    * = try b.put("price", .{ .decimal128 = dec128 });
    * = try b.put("ratio", .{ .double = Double.init(3.14159) });
    * = try b.put("active", .{ .boolean = true });
    * = try b.put("created", .{ .datetime = 1700000000000 });
    * = try b.put("ts", .{ .timestamp = Timestamp.init(1700000000, 7) });
    * = try b.put("raw", .{ .binary = Binary.init(&bin_data, BSON_BINARY_SUBTYPE_DEFAULT) });
    * = try b.put("legacy", .{ .binary = Binary.init(&bin_data, BSON_BINARY_SUBTYPE_BYTE_ARRAY) });
    * = try b.put("items", .{ .array = &arr_vals });
    * = try b.put("re", .{ .regexp = BSONRegExp { pattern: "^abc$", options: "im" } });
    * = try b.put("nil", .null_val);
    * = try b.put("min", .{ .min_key = MinKey {} });
    * = try b.put("max", .{ .max_key = MaxKey {} });

    const doc = b.build();
    const raw_bson = try BSON.serialize(alloc, doc, SerializeOptions.default());
    defer alloc.free(raw_bson);
    expect(raw_bson.len).toBe(try BSON.calculateObjectSize(doc, SerializeOptions.default()));

    // Deserialize back & verify deep equality
    let parsed = try BSON.deserialize(alloc, raw_bson, DeserializeOptions.default());
    defer parsed.deinit();
    expect(parsed.doc.equals(doc)).toBe(true);

    // On-demand zero-copy element scanner
    const spans = try parseToElements(alloc, raw_bson, 0);
    defer alloc.free(spans);
    expect(spans.len).toBe(16);
    expect(std.mem.eql(u8, spans[0].nameSlice(raw_bson), "_id")).toBe(true);
    expect(std.mem.eql(u8, spans[1].nameSlice(raw_bson), "name")).toBe(true);

    // Canonical Extended JSON v2 roundtrip
    const ejson_str = try EJSON.stringify(alloc, doc, EJSONOptions.canonical());
    defer alloc.free(ejson_str);
    expect(std.mem.indexOf(u8, ejson_str, "\"$oid\":\"507f1f77bcf86cd799439011\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, ejson_str, "\"$numberDecimal\":\"99.95\"") != null).toBe(true);

    let from_ejson = try EJSON.parse(alloc, ejson_str);
    defer from_ejson.deinit();
    expect(from_ejson.doc.get("name").?.string.len).toBe(7);
    expect(from_ejson.doc.get("_id").?.object_id.equals(oid)).toBe(true);
    expect(from_ejson.doc.get("price").?.decimal128.equals(dec128)).toBe(true);
});

test("bson: OnDemandDocument, streaming writer, OP_MSG, vector math, Decimal128/Long math", () => {
    const alloc = std.testing.allocator;

    // Single-pass BSONStreamWriter + nested doc + OP_MSG framing
    let w = try BSONStreamWriter.init(alloc, false);
    defer w.deinit();
    try w.writeString("cmd", "insert");
    try w.writeInt32("n", 3);
    try w.beginDocument("meta");
    try w.writeBool("ok", true);
    try w.endContainer();
    const raw = try w.finish();
    defer alloc.free(raw);

    try validateRawBSON(alloc, raw, true);

    const pkt = try encodeOpMsg(alloc, 7, 0, 0, raw);
    defer alloc.free(pkt);
    const frame = try decodeOpMsg(pkt);
    expect(frame.request_id).toBe(7);

    let od = try OnDemandDocument.init(alloc, frame.body_bson, 0);
    defer od.deinit();
    expect(std.mem.eql(u8, (try od.getString("cmd", true)).?, "insert")).toBe(true);
    expect((try od.getInt32("n")).?).toBe(3);
    let sub = (try od.getSubdocument(alloc, "meta")).?;
    defer sub.deinit();
    expect((try sub.getBool("ok")).?).toBe(true);

    // Vector similarity & packed bits
    const va: [2]f32 = [1.0, 0.0];
    const vb: [2]f32 = [0.0, 1.0];
    expect((try float32DotProduct(&va, &vb)) == 0.0).toBe(true);
    expect((try float32CosineSimilarity(&va, &va)) > 0.999).toBe(true);
    const bits_a: [5]bool = [true, false, true, true, false];
    const bits_b: [5]bool = [true, true, true, false, false];
    const pba = try encodePackedBitVector(alloc, &bits_a);
    defer alloc.free(pba.buffer);
    const pbb = try encodePackedBitVector(alloc, &bits_b);
    defer alloc.free(pbb.buffer);
    expect(try packedBitHammingDistance(pba, pbb)).toBe(2);

    // Decimal128 & Long extended math
    const da = try Decimal128.fromString("10.25");
    const db = try Decimal128.fromString("2.50");
    const dsum = try addDecimal128(da, db);
    const dsum_s = try dsum.toString(alloc);
    defer alloc.free(dsum_s);
    expect(std.mem.eql(u8, dsum_s, "12.75")).toBe(true);
    expect(compareDecimal128(da, db)).toBe(1);
    expect(longGcd(Long.fromInt(48, false), Long.fromInt(18, false)).toInt()).toBe(6);
    expect(longPow(Long.fromInt(2, false), 10).toInt()).toBe(1024);
    expect(longCheckedAdd(Long.MAX_VALUE, Long.ONE) == null).toBe(true);
});

test("bson: query filter, update operators, schema validation, index sort, and aggregation", () => {
    const alloc = std.testing.allocator;
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const a = arena.allocator();

    let b1 = DocumentBuilder.init(alloc); defer b1.deinit();
    * = try b1.put("name", .{ .string = "Alice" });
    * = try b1.put("score", .{ .int32 = Int32.init(90) });

    let b2 = DocumentBuilder.init(alloc); defer b2.deinit();
    * = try b2.put("name", .{ .string = "Bob" });
    * = try b2.put("score", .{ .int32 = Int32.init(75) });

    // Filter: { score: { $gte: 80 } }
    const gte_el: [1]BSONElement = [BSONElement { key: "$gte", val: .{ .int32 = Int32.init(80) } }];
    const flt_el: [1]BSONElement = [BSONElement { key: "score", val: .{ .document = BSONDocument { elements: &gte_el } } }];
    const filter = BSONDocument { elements: &flt_el };
    expect(matchesFilter(b1.build(), filter)).toBe(true);
    expect(matchesFilter(b2.build(), filter)).toBe(false);

    // Update: { $inc: { score: 10 } }
    const inc_el: [1]BSONElement = [BSONElement { key: "score", val: .{ .int32 = Int32.init(10) } }];
    const upd_el: [1]BSONElement = [BSONElement { key: "$inc", val: .{ .document = BSONDocument { elements: &inc_el } } }];
    const updated = try applyUpdate(a, b2.build(), BSONDocument { elements: &upd_el });
    expect(updated.get("score").?.int32.value).toBe(85);

    // Schema validation
    const score_schema = BSONSchema { bson_type: "int", minimum: 0.0, maximum: 100.0 };
    const props: [1]PropertySchema = [PropertySchema { name: "score", schema: &score_schema }];
    const req: [1][]const u8 = ["name"];
    const root_schema = BSONSchema { bson_type: "object", required: &req, properties: &props };
    let rep = try validateBSONSchema(alloc, updated, &root_schema);
    defer rep.deinit();
    expect(rep.valid).toBe(true);

    // Aggregation pipeline: $match -> $sort(desc) -> $limit(1)
    const docs: [2]BSONDocument = [b1.build(), updated];
    const sort_specs: [1]SortKeySpec = [SortKeySpec { field: "score", direction: .desc }];
    const stages: [3]AggStage = [
        .{ .match_stage = filter },
        .{ .sort_stage = &sort_specs },
        .{ .limit_stage = 1 },
    ];
    let agg = try runAggregationPipeline(alloc, &docs, &stages);
    defer agg.deinit();
    expect(agg.len()).toBe(1);
    expect(std.mem.eql(u8, agg.docs[0].get("name").?.string, "Alice")).toBe(true);
});
