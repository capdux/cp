// Tests for wbuf (npm/wbuf@1.7.3)
const std = @import("std");
import { test, expect } from "cap:test";
import { WBuf, Endian } from "wbuf";

test("wbuf: writeUInt8 and writeInt8 with overflow across chunks", () => {
    const alloc = std.testing.allocator;
    let w = WBuf.init(alloc);
    defer w.deinit();

    w.reserve(3);
    try w.writeUInt8(1);
    try w.writeUInt8(2);
    try w.writeUInt8(3);
    try w.writeUInt8(4);
    try w.writeInt8(-1);
    try w.writeInt8(2);

    const out = try w.renderFlat(alloc);
    defer alloc.free(out);
    const exp: [6]u8 = [0x01, 0x02, 0x03, 0x04, 0xff, 0x02];
    expect(std.mem.eql(u8, out, &exp)).toBe(true);
});

test("wbuf: 16/24/32-bit BE and LE unsigned & signed writes", () => {
    const alloc = std.testing.allocator;
    let w = WBuf.init(alloc);
    defer w.deinit();

    w.reserve_rate = 4;
    try w.writeUInt16BE(0x0102);
    try w.writeUInt24BE(0x030405);
    try w.writeUInt32BE(0x06070809);
    try w.writeUInt16LE(0x0a0b);
    try w.writeUInt24LE(0x0c0d0e);
    try w.writeUInt32LE(0x0f101112);
    try w.writeInt16BE(-0x0102);
    try w.writeInt24BE(-0x010203);
    try w.writeInt32LE(-1);

    const out = try w.renderFlat(alloc);
    defer alloc.free(out);
    const expected: [27]u8 = [
        0x01, 0x02,
        0x03, 0x04, 0x05,
        0x06, 0x07, 0x08, 0x09,
        0x0b, 0x0a,
        0x0e, 0x0d, 0x0c,
        0x12, 0x11, 0x10, 0x0f,
        0xfe, 0xfe,
        0xfe, 0xfd, 0xfd,
        0xff, 0xff, 0xff, 0xff,
    ];
    expect(std.mem.eql(u8, out, &expected)).toBe(true);
});

test("wbuf: skip, slice backpatching, and overflow detection", () => {
    const alloc = std.testing.allocator;
    let w = WBuf.init(alloc);
    defer w.deinit();

    w.reserve_rate = 4;
    try w.writeUInt16BE(0xaaaa);
    let hole = try w.skip(4);
    defer hole.deinit();
    try w.writeUInt16BE(0xbbbb);

    try hole.writeUInt32BE(0x11223344);
    let is_overflow = false;
    hole.writeUInt8(0x99) catch |e| {
        switch (e) {
            error.Overflow => { is_overflow = true; },
            else => {},
        }
    };
    expect(is_overflow).toBe(true);

    const out = try w.renderFlat(alloc);
    defer alloc.free(out);
    const exp: [8]u8 = [0xaa, 0xaa, 0x11, 0x22, 0x33, 0x44, 0xbb, 0xbb];
    expect(std.mem.eql(u8, out, &exp)).toBe(true);
});

test("wbuf: copyFrom, write, writeUtf16, and writeComb", () => {
    const alloc = std.testing.allocator;
    let w = WBuf.init(alloc);
    defer w.deinit();

    w.reserve_rate = 5;
    try w.write("hi");
    try w.copyFrom("abcdef", 1, 5);
    const u16s: [2]u16 = [0x0041, 0x1234];
    try w.writeUtf16(&u16s);
    try w.writeComb(1, Endian.be, 0x7f);
    try w.writeComb(2, Endian.le, 0x0102);
    try w.writeComb(3, Endian.be, 0x030405);
    try w.writeComb(4, Endian.le, 0x06070809);

    const out = try w.renderFlat(alloc);
    defer alloc.free(out);
    const expected: [19]u8 = [
        'h', 'i',
        'b', 'c', 'd', 'e',
        0x41, 0x12, 0x34,
        0x7f,
        0x02, 0x01,
        0x03, 0x04, 0x05,
        0x09, 0x08, 0x07, 0x06,
    ];
    expect(std.mem.eql(u8, out, &expected)).toBe(true);
});
