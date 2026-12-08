// cap/test/testPkgSerdeTest.cp — Comprehensive unit tests for serde-test package
import { test, expect } from "cap:test";
import {
    Token,
    tokenEql,
    tokensEql,
    formatToken,
    formatTokensAlloc,
    TokenBuilder,
    SerdeTestError,
    SerdeError,
    Serializer,
    TokenRecorder,
    Deserializer,
    ConfigureMode,
    Readable,
    Compact,
    readable,
    compact,
    SerBool,
    SerI32,
    SerU64,
    SerF64,
    SerChar,
    SerStr,
    SerBytes,
    SerUnit,
    AdaptiveValue,
    checkTokens,
    checkSerTokens,
    checkSerTokensError,
    checkDeTokens,
    checkDeTokensError,
    assertTokens,
    assertSerTokens,
    assertDeTokens,
    assertTokensReadable,
    assertTokensCompact,
    diffTokens,
    formatTokenDiff,
    validateTokenStream,
} from "serde-test";

const std = @import("std");

struct Point {
    x: i32;
    y: i32;

    pub fn serialize(ser: *Serializer): !void {
        let st = try ser.serializeStruct("Point", 2);
        try st.serializeFieldKey("x");
        try ser.serializeI32(_.x);
        try st.serializeFieldKey("y");
        try ser.serializeI32(_.y);
        try st.end();
    }

    pub static fn deserialize(de: *Deserializer): !Point {
        let map = try de.deserializeStruct("Point");
        let x: i32 = 0;
        let y: i32 = 0;
        while (key := try map.nextKeyStr()) {
            if (std.mem.eql(u8, key, "x")) {
                x = try de.deserializeI32();
            } else if (std.mem.eql(u8, key, "y")) {
                y = try de.deserializeI32();
            } else {
                try de.skipValue();
            }
        }
        try map.finish();
        return Point{ .x = x, .y = y };
    }

    pub fn eql(other: Point): bool {
        return _.x == other.x and _.y == other.y;
    }
}

struct FailingSer {
    pub fn serialize(ser: *Serializer): !void {
        * = _;
        try ser.serializeI32(1);
        return ser.recordCustomError("boom during serialize");
    }
}

struct FailingDe {
    pub static fn deserialize(de: *Deserializer): !FailingDe {
        const v = try de.deserializeI32();
        if (v < 0) {
            return de.failCustom("negative not allowed");
        }
        return FailingDe{};
    }
}

test("serde-test: primitive tokens, equality, and formatting", () => {
    const t1 = Token.tokI32(42);
    const t2 = Token.tokI32(42);
    const t3 = Token.tokI32(99);
    expect(tokenEql(t1, t2)).toBe(true);
    expect(tokenEql(t1, t3)).toBe(false);
    expect(t1.isPrimitive()).toBe(true);
    expect(Token.tokSeq(3).isContainerStart()).toBe(true);
    expect(Token.tokSeqEnd().isContainerEnd()).toBe(true);

    let buf: [128]u8 = undefined;
    expect(std.mem.eql(u8, formatToken(Token.tokBool(true), &buf), "Bool(true)")).toBe(true);
    expect(std.mem.eql(u8, formatToken(Token.tokStr("hi"), &buf), "Str(\"hi\")")).toBe(true);

    const alloc = std.testing.allocator;
    const toks: [2]Token = [Token.tokBool(true), Token.tokI32(-7)];
    const formatted = try formatTokensAlloc(alloc, &toks);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "[Bool(true), I32(-7)]")).toBe(true);
});

test("serde-test: assertTokens for primitives and structs", () => {
    const tBool: [1]Token = [Token.tokBool(true)];
    const tI32: [1]Token = [Token.tokI32(-123)];
    const tU64: [1]Token = [Token.tokU64(999999)];
    const tF64: [1]Token = [Token.tokF64(3.5)];
    const tChar: [1]Token = [Token.tokChar('Z')];
    const tStr: [1]Token = [Token.tokStr("hello")];
    const tBytes: [1]Token = [Token.tokBytes("abc")];
    const tUnit: [1]Token = [Token.tokUnit()];
    try assertTokens(SerBool, SerBool{ .v = true }, &tBool);
    try assertTokens(SerI32, SerI32{ .v = -123 }, &tI32);
    try assertTokens(SerU64, SerU64{ .v = 999999 }, &tU64);
    try assertTokens(SerF64, SerF64{ .v = 3.5 }, &tF64);
    try assertTokens(SerChar, SerChar{ .v = 'Z' }, &tChar);
    try assertTokens(SerStr, SerStr{ .v = "hello" }, &tStr);
    try assertTokens(SerBytes, SerBytes{ .v = "abc" }, &tBytes);
    try assertTokens(SerUnit, SerUnit{}, &tUnit);

    const p = Point{ .x = 10, .y = 20 };
    const ptTokens: [6]Token = [
        Token.tokStruct("Point", 2),
        Token.tokStr("x"),
        Token.tokI32(10),
        Token.tokStr("y"),
        Token.tokI32(20),
        Token.tokStructEnd(),
    ];
    try assertTokens(Point, p, &ptTokens);
});

test("serde-test: Readable and Compact configure modes", () => {
    const valR = AdaptiveValue{ .id = 0, .label = "human" };
    const tHuman: [1]Token = [Token.tokStr("human")];
    try assertTokensReadable(AdaptiveValue, valR, &tHuman);
    try assertTokens(Readable(AdaptiveValue), readable(valR), &tHuman);

    const valC = AdaptiveValue{ .id = 77, .label = "" };
    const tCompact: [1]Token = [Token.tokU32(77)];
    try assertTokensCompact(AdaptiveValue, valC, &tCompact);
    try assertTokens(Compact(AdaptiveValue), compact(valC), &tCompact);
});

test("serde-test: error assertions, enum access, and skipValue", () => {
    const tOne: [1]Token = [Token.tokI32(1)];
    const serErr = checkSerTokensError(FailingSer, FailingSer{}, &tOne, "boom during serialize");
    expect(serErr.ok).toBe(true);

    const tNeg: [1]Token = [Token.tokI32(-5)];
    const deErr = checkDeTokensError(FailingDe, &tNeg, "negative not allowed");
    expect(deErr.ok).toBe(true);

    // Test Deserializer enum access and skipValue
    const enumTokens: [4]Token = [
        Token.tokTupleVariant("MyEnum", "Pair", 2),
        Token.tokU8(1),
        Token.tokU8(2),
        Token.tokTupleVariantEnd(),
    ];
    let de = Deserializer.init(&enumTokens);
    let ea = try de.deserializeEnum("MyEnum");
    expect(std.mem.eql(u8, ea.variant, "Pair")).toBe(true);
    let seq = try ea.tupleVariant();
    expect(try seq.hasNext()).toBe(true);
    expect(try de.deserializeU8()).toBe(@as(u8, 1));
    expect(try de.deserializeU8()).toBe(@as(u8, 2));
    expect(try seq.hasNext()).toBe(false);
    try seq.finish();
    expect(de.isFinished()).toBe(true);

    // Test skipValue on nested map
    const nested: [8]Token = [
        Token.tokMap(1),
        Token.tokStr("k"),
        Token.tokSeq(2),
        Token.tokI32(1),
        Token.tokI32(2),
        Token.tokSeqEnd(),
        Token.tokMapEnd(),
        Token.tokBool(false),
    ];
    let de2 = Deserializer.init(&nested);
    try de2.skipValue();
    expect(try de2.deserializeBool()).toBe(false);
    expect(de2.isFinished()).toBe(true);
});

test("serde-test: TokenBuilder, TokenRecorder, diffTokens, and validateTokenStream", () => {
    const alloc = std.testing.allocator;
    let tb = TokenBuilder.init(alloc);
    defer tb.deinit();
    try tb.pushSeq(2);
    try tb.pushI32(10);
    try tb.pushI32(20);
    try tb.pushSeqEnd();

    let rec = TokenRecorder.init(alloc);
    defer rec.deinit();
    try rec.serializeSeqStart(2);
    try rec.serializeI32(10);
    try rec.serializeI32(20);
    try rec.serializeSeqEnd();

    expect(tokensEql(tb.slice(), rec.slice())).toBe(true);
    const diff = diffTokens(tb.slice(), rec.slice());
    expect(diff.equal).toBe(true);

    const valid = try validateTokenStream(alloc, tb.slice());
    expect(valid.ok).toBe(true);

    const bad: [3]Token = [Token.tokSeq(1), Token.tokI32(1), Token.tokMapEnd()];
    const invalid = try validateTokenStream(alloc, &bad);
    expect(invalid.ok).toBe(false);

    let dbuf: [256]u8 = undefined;
    const msg = formatTokenDiff(tb.slice(), &bad, &dbuf);
    expect(msg.len > 0).toBe(true);
});
