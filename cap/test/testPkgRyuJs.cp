// cap/test/testPkgRyuJs.cp — Comprehensive tests for ryu-js package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Buffer,
    format64,
    format32,
    format64ToFixed,
    MAX_BUFFER_SIZE,
    NAN_STR,
    INFINITY_STR,
    NEG_INFINITY_STR,
    computePow5,
    computeInvPow5,
    DOUBLE_POW5_SPLIT,
    DOUBLE_POW5_INV_SPLIT,
    ParseError,
    parseErrorMessage,
    s2d,
    s2f,
} from "ryu-js";

fn strEq(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

test("ryu-js: Buffer.formatF64 ECMAScript Number::toString cases", () => {
    let buf = Buffer.new();
    expect(strEq(buf.formatF64(0.0), "0")).toBe(true);
    expect(strEq(buf.formatF64(-0.0), "0")).toBe(true);
    expect(strEq(buf.formatF64(1.234), "1.234")).toBe(true);
    expect(strEq(buf.formatF64(-1.234), "-1.234")).toBe(true);
    expect(strEq(buf.formatF64(1e20), "100000000000000000000")).toBe(true);
    expect(strEq(buf.formatF64(1e21), "1e+21")).toBe(true);
    expect(strEq(buf.formatF64(1e-6), "0.000001")).toBe(true);
    expect(strEq(buf.formatF64(1e-7), "1e-7")).toBe(true);

    const nan_val = std.math.nan(f64);
    const inf_val = std.math.inf(f64);
    expect(strEq(buf.formatF64(nan_val), NAN_STR)).toBe(true);
    expect(strEq(buf.formatF64(inf_val), INFINITY_STR)).toBe(true);
    expect(strEq(buf.formatF64(-inf_val), NEG_INFINITY_STR)).toBe(true);
});

test("ryu-js: Buffer.formatF32 and raw format32/format64", () => {
    let buf = Buffer.new();
    expect(strEq(buf.formatF32(0.0), "0")).toBe(true);
    expect(strEq(buf.formatF32(1.5), "1.5")).toBe(true);
    expect(strEq(buf.format(f64, 42.25), "42.25")).toBe(true);
    expect(strEq(buf.formatFinite(f32, 3.25), "3.25")).toBe(true);

    let raw_buf: [32]u8 = undefined;
    const n64 = format64(12345.6789, raw_buf[0..]);
    expect(strEq(raw_buf[0..n64], "12345.6789")).toBe(true);
    const n32 = format32(2.5, raw_buf[0..]);
    expect(strEq(raw_buf[0..n32], "2.5")).toBe(true);
});

test("ryu-js: Buffer.formatToFixed ECMAScript Number.prototype.toFixed", () => {
    let buf = Buffer.new();
    expect(MAX_BUFFER_SIZE == 132).toBe(true);
    expect(strEq(buf.formatToFixed(0.0, 0), "0")).toBe(true);
    expect(strEq(buf.formatToFixed(0.0, 3), "0.000")).toBe(true);
    expect(strEq(buf.formatToFixed(1.235, 2), "1.24")).toBe(true);
    expect(strEq(buf.formatToFixed(9.99, 1), "10.0")).toBe(true);
    expect(strEq(buf.formatToFixed(1e21, 2), "1e+21")).toBe(true);
    expect(strEq(buf.formatToFixed(std.math.inf(f64), 2), "Infinity")).toBe(true);

    let raw_fixed: [132]u8 = undefined;
    const nf = format64ToFixed(-12.345, 2, raw_fixed[0..]);
    expect(strEq(raw_fixed[0..nf], "-12.35")).toBe(true);
});

test("ryu-js: small-table pow5 parity and s2d / s2f parsing", () => {
    const p5 = computePow5(10);
    expect(p5.lo == DOUBLE_POW5_SPLIT[10].lo and p5.hi == DOUBLE_POW5_SPLIT[10].hi).toBe(true);
    const ip5 = computeInvPow5(10);
    expect(ip5.lo == DOUBLE_POW5_INV_SPLIT[10].lo and ip5.hi == DOUBLE_POW5_INV_SPLIT[10].hi).toBe(true);

    const r64 = s2d("1.234e2");
    expect(r64.ok and r64.value == 123.4).toBe(true);
    const r32 = s2f("-0.5");
    expect(r32.ok and r32.value == -0.5).toBe(true);

    const r_err = s2d("");
    expect(!r_err.ok and r_err.err_kind == ParseError.InputTooShort).toBe(true);
    expect(strEq(parseErrorMessage(ParseError.MalformedInput), "malformed input")).toBe(true);
});
