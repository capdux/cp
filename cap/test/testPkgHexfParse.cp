// Tests for hexf-parse (crates.io/hexf-parse@0.2.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ParseHexfError,
    ParseHexfErrorKind,
    ParseHexfErrorInfo,
    errorText,
    parse,
    convertHexf32,
    convertHexf64,
    parseHexf32,
    parseHexf64,
    parse_hexf32,
    parse_hexf64,
} from "hexf-parse";

test("hexf-parse: parse valid and invalid literals", () => {
    try expect.error(ParseHexfError.Empty, parse("", false));
    try expect.error(ParseHexfError.Invalid, parse(" ", false));
    try expect.error(ParseHexfError.Invalid, parse("3.14", false));
    try expect.error(ParseHexfError.Invalid, parse("0x3.14", false));
    try expect.error(ParseHexfError.Invalid, parse(" 0x3.14p+3", false));
    try expect.error(ParseHexfError.Invalid, parse("0x3.14p+3 ", false));

    const p1 = try parse("0x3.14fp+3", false);
    try expect.eq(p1.negative, false);
    try expect.eq(p1.mantissa, @as(u64, 0x314f));
    try expect.eq(p1.exponent, @as(isize, 3 - 12));

    const p2 = try parse("+0x3.14fp+3", false);
    try expect.eq(p2.negative, false);
    try expect.eq(p2.mantissa, @as(u64, 0x314f));
    try expect.eq(p2.exponent, @as(isize, -9));

    const p3 = try parse("-0x3.14fp+3", false);
    try expect.eq(p3.negative, true);
    try expect.eq(p3.mantissa, @as(u64, 0x314f));
    try expect.eq(p3.exponent, @as(isize, -9));

    const p4 = try parse("0xAbC.p1", false);
    try expect.eq(p4.mantissa, @as(u64, 0xabc));
    try expect.eq(p4.exponent, @as(isize, 1));

    const p5 = try parse("0x.dEfP-1", false);
    try expect.eq(p5.mantissa, @as(u64, 0xdef));
    try expect.eq(p5.exponent, @as(isize, -13));

    try expect.error(ParseHexfError.Invalid, parse("0x.p1", false));
    try expect.error(ParseHexfError.Invalid, parse("0xp1", false));
    try expect.error(ParseHexfError.Invalid, parse("0x0p", false));

    const pz = try parse("0x0.p99999999999999999999999999999", false);
    try expect.eq(pz.mantissa, @as(u64, 0));
    try expect.eq(pz.exponent, @as(isize, 0));

    try expect.error(ParseHexfError.Inexact, parse("0x1.p99999999999999999999999999999", false));
    try expect.error(ParseHexfError.Inexact, parse("0x4.00000000000000000001p55", false));

    const p6 = try parse("0x4.00001000000000000000p55", false);
    try expect.eq(p6.mantissa, @as(u64, 0x400001));
    try expect.eq(p6.exponent, @as(isize, 35));
});

test("hexf-parse: underscore handling", () => {
    const pu = try parse("-0x3____.1_4___p+___5___", true);
    try expect.eq(pu.negative, true);
    try expect.eq(pu.mantissa, @as(u64, 0x314));
    try expect.eq(pu.exponent, @as(isize, -3));

    try expect.error(ParseHexfError.Invalid, parse("-_0x3.14p+5", true));
    try expect.error(ParseHexfError.Invalid, parse("0x_3.14p+5", true));
    try expect.error(ParseHexfError.Invalid, parse("0x3._14p+5", true));
    try expect.error(ParseHexfError.Invalid, parse("0x3.14p_+5", true));
    try expect.error(ParseHexfError.Invalid, parse("0x0.1_7p8", false));

    const v = try parseHexf64("0x0.1_7p8", true);
    try expect.eq(v, @as(f64, 23.0));
});

test("hexf-parse: convertHexf32 and parseHexf32", () => {
    try expect.eq(try parse_hexf32("0x1.99999ap-4", false), @as(f32, 0.1));
    try expect.eq(try convertHexf32(false, 0, 0), @as(f32, 0.0));
    try expect.eq(try convertHexf32(true, 1, 0), @as(f32, -1.0));

    // Negative zero sign bit
    const nz = try convertHexf32(true, 0, 0);
    try expect.eq(std.math.signbit(nz), true);
    const pz = try convertHexf32(false, 0, 0);
    try expect.eq(std.math.signbit(pz), false);

    // Normal truncation & max
    try expect.eq(try convertHexf32(false, 0x00ff_ffff, 0), @as(f32, 16777215.0));
    try expect.error(ParseHexfError.Inexact, convertHexf32(false, 0x01ff_ffff, 0));
    try expect.eq(try convertHexf32(false, 0x00ff_ffff, 104), std.math.floatMax(f32));
    try expect.error(ParseHexfError.Inexact, convertHexf32(false, 0x0000_0001, 128));

    // Subnormal minimum
    * = try convertHexf32(false, 1, -149);
    try expect.error(ParseHexfError.Inexact, convertHexf32(false, 1, -150));
    * = try convertHexf32(false, 0x8000_0000_0000_0000, -212);
    try expect.error(ParseHexfError.Inexact, convertHexf32(false, 0x8000_0000_0000_0000, -213));
});

test("hexf-parse: convertHexf64, parseHexf64, and error descriptions", () => {
    try expect.eq(try parse_hexf64("0x1.999999999999ap-4", false), @as(f64, 0.1));
    try expect.eq(try convertHexf64(false, 0x001f_ffff_ffff_ffff, 0), @as(f64, 9007199254740991.0));
    try expect.error(ParseHexfError.Inexact, convertHexf64(false, 0x003f_ffff_ffff_ffff, 0));
    try expect.eq(try convertHexf64(false, 0x001f_ffff_ffff_ffff, 971), std.math.floatMax(f64));
    try expect.error(ParseHexfError.Inexact, convertHexf64(false, 1, -1075));
    * = try convertHexf64(false, 1, -1074);
    try expect.error(ParseHexfError.Inexact, parseHexf64("0x.000000000000000000102", false));

    const info = ParseHexfErrorInfo.fromError(ParseHexfError.Empty);
    try expect.eq(info.kind, ParseHexfErrorKind.Empty);
    try expect.strEq(errorText(ParseHexfError.Inexact), "cannot exactly represent float in target type");
});
