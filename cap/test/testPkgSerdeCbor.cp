// Tests for serde-cbor (crates.io/serde_cbor@0.11.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CborError,
    Category,
    ErrorDetail,
    classifyError,
    Value,
    MapEntry,
    Tagged,
    TAG_EPOCH_TIME,
    TAG_SELF_DESCRIBE,
    currentCborTag,
    Serializer,
    Deserializer,
    StreamDeserializer,
    SliceRead,
    VecWrite,
    toVec,
    toVecPacked,
    toVecSelfDescribed,
    toSlice,
    encodedSize,
    fromSlice,
    fromMutSlice,
    fromSliceWithScratch,
    toValue,
    fromValue,
    CanonicalOrder,
    toVecCanonical,
    validateCbor,
    isCanonical,
    toDiagnosticNotation,
    formatCborBytesDiagnostic,
    toJsonString,
} from "serde-cbor";

struct Mascot {
    name: []const u8,
    species: []const u8,
    year_of_birth: u32,
}

enum Color {
    Red,
    Green,
    Blue,
}

test("serde-cbor: primitives, integers, f16/f32/f64, strings, and RFC 7049 vectors", () => {
    const alloc = std.testing.allocator;

    // Unsigned & negative integers (RFC 7049 Appendix A)
    const b0 = try toVec(alloc, @as(u64, 0));
    defer alloc.free(b0);
    expect(b0.len).toBe(1);
    expect(b0[0]).toBe(0x00);

    const b1000 = try toVec(alloc, @as(u64, 1000));
    defer alloc.free(b1000);
    expect(std.mem.eql(u8, b1000, "\x19\x03\xe8")).toBe(true);
    expect(try fromSlice(u64, alloc, b1000)).toBe(1000);

    const bm1000 = try toVec(alloc, @as(i64, -1000));
    defer alloc.free(bm1000);
    expect(std.mem.eql(u8, bm1000, "\x39\x03\xe7")).toBe(true);
    expect(try fromSlice(i64, alloc, bm1000)).toBe(-1000);

    // IEEE-754 f16 (decoded via packages/half): 0xf9 0x3e 0x00 = 1.5, 0xf9 0x7c 0x00 = +Inf
    const f16_15: [3]u8 = [ 0xf9, 0x3e, 0x00 ];
    const decoded_15 = try fromSlice(f64, alloc, &f16_15);
    expect(decoded_15 == 1.5).toBe(true);

    const f16_inf: [3]u8 = [ 0xf9, 0x7c, 0x00 ];
    const decoded_inf = try fromSlice(f64, alloc, &f16_inf);
    expect(std.math.isPositiveInf(decoded_inf)).toBe(true);

    // Bool & optional null
    expect(try fromSlice(bool, alloc, "\xf5")).toBe(true);
    expect(try fromSlice(bool, alloc, "\xf4")).toBe(false);
    expect((try fromSlice(i32?, alloc, "\xf6")) == null).toBe(true);
    expect((try fromSlice(i32?, alloc, "\x18\x2a")).?).toBe(42);

    // Zero-heap fixed-buffer toSlice & encodedSize
    let fixed: [64]u8 = undefined;
    const written = try toSlice(&fixed, "IETF");
    expect(std.mem.eql(u8, written, "\x64IETF")).toBe(true);
    expect(try encodedSize("IETF")).toBe(5);
});

test("serde-cbor: struct roundtrip (named & packed), self-describe, and Tagged(T)", () => {
    const alloc = std.testing.allocator;

    const ferris = Mascot {
        name: "Ferris",
        species: "crab",
        year_of_birth: 2015,
    };

    // Named map encoding
    const bytes = try toVec(alloc, ferris);
    defer alloc.free(bytes);
    const decoded = try fromSlice(Mascot, alloc, bytes);
    defer alloc.free(decoded.name);
    defer alloc.free(decoded.species);
    expect(std.mem.eql(u8, decoded.name, "Ferris")).toBe(true);
    expect(std.mem.eql(u8, decoded.species, "crab")).toBe(true);
    expect(decoded.year_of_birth).toBe(2015);

    // Packed encoding (integer keys 0, 1, 2) must be smaller and still decode cleanly!
    const packed_bytes = try toVecPacked(alloc, ferris);
    defer alloc.free(packed_bytes);
    expect(packed_bytes.len < bytes.len).toBe(true);
    const decoded_packed = try fromSlice(Mascot, alloc, packed_bytes);
    defer alloc.free(decoded_packed.name);
    defer alloc.free(decoded_packed.species);
    expect(std.mem.eql(u8, decoded_packed.name, "Ferris")).toBe(true);
    expect(decoded_packed.year_of_birth).toBe(2015);

    // Self-described CBOR (0xd9 0xd9 0xf7 prefix)
    const sd_bytes = try toVecSelfDescribed(alloc, Color.Green);
    defer alloc.free(sd_bytes);
    expect(sd_bytes[0]).toBe(0xd9);
    expect(sd_bytes[1]).toBe(0xd9);
    expect(sd_bytes[2]).toBe(0xf7);
    expect(try fromSlice(Color, alloc, sd_bytes) == Color.Green).toBe(true);

    // Semantic Tagged(T)
    const ts = Tagged(u64).withTag(TAG_EPOCH_TIME, 1363896240);
    const ts_bytes = try toVec(alloc, ts);
    defer alloc.free(ts_bytes);
    const ts_dec = try fromSlice(Tagged(u64), alloc, ts_bytes);
    expect(ts_dec.hasTagValue(TAG_EPOCH_TIME)).toBe(true);
    expect(ts_dec.intoInner()).toBe(1363896240);
});

test("serde-cbor: indefinite-length strings/arrays, StreamDeserializer, Value, Canonical, Diagnostic", () => {
    const alloc = std.testing.allocator;

    // Indefinite-length text string: 0x7f "strea" "ming" 0xff
    let indef_mut: [13]u8 = [ 0x7f, 0x65, 's', 't', 'r', 'e', 'a', 0x64, 'm', 'i', 'n', 'g', 0xff ];
    const s_mut = try fromMutSlice([]u8, alloc, &indef_mut);
    defer alloc.free(s_mut);
    expect(std.mem.eql(u8, s_mut, "streaming")).toBe(true);

    // Fixed scratch buffer reader
    const indef_const: [13]u8 = [ 0x7f, 0x65, 's', 't', 'r', 'e', 'a', 0x64, 'm', 'i', 'n', 'g', 0xff ];
    let scratch: [32]u8 = undefined;
    const s_scratch = try fromSliceWithScratch([]u8, alloc, &indef_const, &scratch);
    defer alloc.free(s_scratch);
    expect(std.mem.eql(u8, s_scratch, "streaming")).toBe(true);

    // StreamDeserializer reading 3 consecutive integers
    const stream_bytes: [3]u8 = [ 0x01, 0x02, 0x03 ];
    let stream = StreamDeserializer(SliceRead, u64).init(SliceRead.init(&stream_bytes), alloc);
    defer stream.deinit();
    expect((try stream.next()).?).toBe(1);
    expect((try stream.next()).?).toBe(2);
    expect((try stream.next()).?).toBe(3);
    expect((try stream.next()) == null).toBe(true);

    // Dynamic Value + Canonical CBOR + Diagnostic Notation + JSON
    let val = try toValue(alloc, Mascot {
        name: "Tux",
        species: "penguin",
        year_of_birth: 1996,
    });
    defer val.deinit(alloc);

    const canon = try toVecCanonical(alloc, &val, CanonicalOrder.Rfc8949);
    defer alloc.free(canon);
    try validateCbor(canon, 64);
    expect(isCanonical(canon, CanonicalOrder.Rfc8949)).toBe(true);

    const diag = try formatCborBytesDiagnostic(alloc, canon);
    defer alloc.free(diag);
    expect(std.mem.indexOf(u8, diag, "\"Tux\"") != null).toBe(true);

    const json = try toJsonString(alloc, &val);
    defer alloc.free(json);
    expect(std.mem.indexOf(u8, json, "\"penguin\"") != null).toBe(true);

    // Error classification
    expect(classifyError(CborError.TrailingData) == Category.Syntax).toBe(true);
    expect(classifyError(CborError.EofWhileParsingValue) == Category.Eof).toBe(true);
    const det = ErrorDetail.scratchTooSmall(12);
    expect(det.isScratchTooSmall()).toBe(true);
    expect(det.isIo()).toBe(true);
    expect(det.byteOffset()).toBe(12);
});
