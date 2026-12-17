// Source: cp/cap/test/test_varint_leb128_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import {
    VarintError,
    zigzagEncode64,
    zigzagDecode64,
    zigzagEncode32,
    zigzagDecode32,
    encodeUleb128,
    decodeUleb128,
    encodeSleb128,
    decodeSleb128,
} from "cap:binfmt";

test("varint_leb128: DWARF official ULEB128 vector (624485 -> 0xE5 0x8E 0x26)", () => {
    let buf: [10]u8 = undefined;
    const n = encodeUleb128(624485, buf[0..]) catch unreachable;
    expect_eq(n, 3);
    expect_eq(buf[0], 0xE5);
    expect_eq(buf[1], 0x8E);
    expect_eq(buf[2], 0x26);

    const dec_res = decodeUleb128(buf[0..n]) catch unreachable;
    expect_eq(dec_res.value, 624485);
    expect_eq(dec_res.bytes_read, 3);
});

test("varint_leb128: DWARF official SLEB128 negative vector (-123456 -> 0xC0 0xBB 0x78)", () => {
    let buf: [10]u8 = undefined;
    const n = encodeSleb128(-123456, buf[0..]) catch unreachable;
    expect_eq(n, 3);
    expect_eq(buf[0], 0xC0);
    expect_eq(buf[1], 0xBB);
    expect_eq(buf[2], 0x78);

    const dec_res = decodeSleb128(buf[0..n]) catch unreachable;
    expect_eq(dec_res.value, -123456);
    expect_eq(dec_res.bytes_read, 3);
});

test("varint_leb128: ZigZag 32/64-bit roundtrip & extremes", () => {
    expect_eq(zigzagEncode64(0), 0);
    expect_eq(zigzagEncode64(-1), 1);
    expect_eq(zigzagEncode64(1), 2);
    expect_eq(zigzagEncode64(-2), 3);
    expect_eq(zigzagDecode64(zigzagEncode64(std.math.minInt(i64))), std.math.minInt(i64));
    expect_eq(zigzagDecode64(zigzagEncode64(std.math.maxInt(i64))), std.math.maxInt(i64));
    expect_eq(zigzagDecode32(zigzagEncode32(-12345)), -12345);
});

test("varint_leb128: max u64, EOF, Overflow, and BufferTooSmall guards", () => {
    let buf: [10]u8 = undefined;
    const n = encodeUleb128(std.math.maxInt(u64), buf[0..]) catch unreachable;
    expect_eq(n, 10);
    expect_eq((decodeUleb128(buf[0..n]) catch unreachable).value, std.math.maxInt(u64));

    let tiny: [1]u8 = undefined;
    let got_small = false;
    * = encodeUleb128(300, tiny[0..]) catch e => {
        if (e == VarintError.BufferTooSmall) { got_small = true; }
        0
    };
    expect_eq(got_small, true);

    const trunc: [2]u8 = [ 0x80, 0x80 ];
    let got_eof = false;
    * = decodeUleb128(trunc[0..]) catch e => {
        if (e == VarintError.UnexpectedEof) { got_eof = true; }
        .{ .value = 0, .bytes_read = 0 }
    };
    expect_eq(got_eof, true);

    const over: [10]u8 = [ 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x02 ];
    let got_over = false;
    * = decodeUleb128(over[0..]) catch e => {
        if (e == VarintError.Overflow) { got_over = true; }
        .{ .value = 0, .bytes_read = 0 }
    };
    expect_eq(got_over, true);
});

test("varint_leb128: cap.varint_leb128 dynamic mount", () => {
    let buf: [10]u8 = undefined;
    const n = cap.binfmt.encodeSleb128(-42, buf[0..]) catch unreachable;
    const res = cap.binfmt.decodeSleb128(buf[0..n]) catch unreachable;
    expect_eq(res.value, -42);
});
