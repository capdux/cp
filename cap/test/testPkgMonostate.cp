// Tests for monostate (crates.io/monostate@1.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON } from "cap:json";
import {
    MustBe,
    MustBeBool,
    MustBeChar,
    MustBeU8,
    MustBeU32,
    MustBeU128,
    MustBeI8,
    MustBeI32,
    MustBeI128,
    MustBePosInt,
    MustBeNegInt,
    MustBeInt,
    MustBeStr,
    ConstStr,
    Ordering,
    MonostateValue,
    FieldConstraint,
    VariantRule,
    validateJsonField,
    matchJsonObjectTag,
    discriminateJson,
    BoolVisitor,
    UnsignedVisitor,
    StrVisitor,
} from "monostate";

test("monostate: MustBeBool, MustBeChar, MustBeInt, MustBeStr JSON validation & round-trip", () => {
    const allocator = std.testing.allocator;

    // MustBeBool
    const TTrue = MustBeBool(true);
    const t_val = try TTrue.deserializeJson(allocator, "true");
    expect(t_val.value() == true);
    expect(TTrue.VALUE == true);
    expect(TTrue.validateJson(allocator, "true"));
    expect(!TTrue.validateJson(allocator, "false"));
    expect(!TTrue.validateJson(allocator, "1"));
    const t_json = try t_val.serializeJson(allocator);
    defer allocator.free(t_json);
    expect(std.mem.eql(u8, t_json, "true"));

    // MustBeInt & universal MustBe(...)
    const T200 = MustBe(200);
    const v200 = try T200.deserializeJson(allocator, "200");
    expect(v200.value() == 200);
    expect(std.meta.isError(T200.deserializeJson(allocator, "201")));
    expect(std.meta.isError(T200.deserializeJson(allocator, "\"200\"")));

    const TNeg = MustBe(-42);
    const vneg = try TNeg.deserializeJson(allocator, "-42");
    expect(vneg.value() == -42);
    expect(!TNeg.validateJson(allocator, "42"));

    const TInt = MustBeInt(-1024);
    expect(TInt.validateJson(allocator, "-1024"));
    expect(!TInt.validateJson(allocator, "1024"));

    // MustBeStr & universal MustBe("success")
    const TSuccess = MustBe("success");
    const vsucc = try TSuccess.deserializeJson(allocator, "\"success\"");
    expect(std.mem.eql(u8, vsucc.value(), "success"));
    expect(vsucc.eqlValue("success"));
    expect(!vsucc.eqlValue("error"));
    expect(vsucc.cmpValue("zzzz").isLess());
    expect(!TSuccess.validateJson(allocator, "\"error\""));
    const s_json = try vsucc.serializeJson(allocator);
    defer allocator.free(s_json);
    expect(std.mem.eql(u8, s_json, "\"success\""));

    // MustBeChar
    const TCharA = MustBeChar('A');
    const va = try TCharA.deserializeJson(allocator, "\"A\"");
    expect(va.value() == 'A');
    expect(!TCharA.validateJson(allocator, "\"AB\""));
    expect(!TCharA.validateJson(allocator, "\"B\""));
    const dbg_a = try va.debug(allocator);
    defer allocator.free(dbg_a);
    expect(std.mem.eql(u8, dbg_a, "'A'"));
});

test("monostate: numeric formatting (binary, octal, hex, exp) & u128/i128 precision", () => {
    const allocator = std.testing.allocator;
    const u = MustBeU32(255).default();

    const bin = try u.binaryAlternate(allocator);
    defer allocator.free(bin);
    expect(std.mem.eql(u8, bin, "0b11111111"));

    const oct = try u.octalAlternate(allocator);
    defer allocator.free(oct);
    expect(std.mem.eql(u8, oct, "0o377"));

    const lhex = try u.lowerHexAlternate(allocator);
    defer allocator.free(lhex);
    expect(std.mem.eql(u8, lhex, "0xff"));

    const uhex = try u.upperHex(allocator);
    defer allocator.free(uhex);
    expect(std.mem.eql(u8, uhex, "FF"));

    const lexp = try MustBeU32(1200).default().lowerExp(allocator);
    defer allocator.free(lexp);
    expect(std.mem.eql(u8, lexp, "1.2e3"));

    // Two's complement signed hex for i8(-1) == "ff"
    const neg_hex = try MustBeI8(-1).default().lowerHex(allocator);
    defer allocator.free(neg_hex);
    expect(std.mem.eql(u8, neg_hex, "ff"));

    // 128-bit integer validation beyond i64 range
    const big_u: u128 = 170141183460469231731687303715884105727;
    const TBig = MustBeU128(big_u);
    expect(TBig.validateJson(allocator, "170141183460469231731687303715884105727"));
    expect(!TBig.validateJson(allocator, "170141183460469231731687303715884105726"));
});

test("monostate: untagged JSON enum discrimination & ValidationReport diagnostics", () => {
    const allocator = std.testing.allocator;

    const ok_json = "{\"success\":true,\"data\":123}";
    const err_json = "{\"kind\":\"error\",\"code\":404,\"message\":\"not found\"}";

    expect(try matchJsonObjectTag(MustBe(true), allocator, ok_json, "success"));
    expect(!(try matchJsonObjectTag(MustBe(false), allocator, ok_json, "success")));
    expect(try matchJsonObjectTag(MustBe("error"), allocator, err_json, "kind"));
    expect(try matchJsonObjectTag(MustBe(404), allocator, err_json, "code"));

    const c_ok: [1]FieldConstraint = [ FieldConstraint.init("success", MonostateValue.fromBool(true)) ];
    const c_err: [2]FieldConstraint = [
        FieldConstraint.init("kind", MonostateValue.fromStr("error")),
        FieldConstraint.init("code", MonostateValue.fromI32(404)),
    ];
    const rules: [2]VariantRule = [
        VariantRule.init("Success", &c_ok),
        VariantRule.init("NotFoundError", &c_err),
    ];

    const m1 = try discriminateJson(allocator, ok_json, &rules);
    expect(std.mem.eql(u8, m1.?, "Success"));
    const m2 = try discriminateJson(allocator, err_json, &rules);
    expect(std.mem.eql(u8, m2.?, "NotFoundError"));
    const m3 = try discriminateJson(allocator, "{\"kind\":\"other\"}", &rules);
    expect(m3 == null);

    // Rich diagnostic report check
    let jv = try JSON.parse(allocator, "42");
    defer jv.deinit(allocator);
    let rep = try UnsignedVisitor.init(10, "u8").visitJsonReport(allocator, jv);
    defer rep.deinit(allocator);
    expect(!rep.isOk());
    expect(std.mem.eql(u8, rep.message(), "invalid value: integer `42`, expected u8 `10`"));
});
