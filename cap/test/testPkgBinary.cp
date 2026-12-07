// Tests for binary (npm/binary@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    VarTag,
    VarValue,
    Vars,
    BinaryParser,
    BinaryStream,
    parse,
    stream,
} from "binary";

fn onTapSub(p: *BinaryParser, _: *Vars, _: usize) {
    * = p.word8("x").word16be("y");
}

fn onPeekHdr(p: *BinaryParser, _: *Vars, _: usize) {
    * = p.word16be("peeked");
}

fn onLoopRead(p: *BinaryParser, v: *Vars, end_flag: *bool, ctx: usize) {
    if (p.eof()) {
        end_flag.* = true;
        return;
    }
    * = p.word8("cur");
    if (cur := v.getUint("cur")) {
        unsafe {
            let sum: *u64 = @ptrFromInt(ctx);
            sum.* += cur;
        }
    }
}

test("binary: word8/16/32/64 unsigned and signed le/be", () => {
    const alloc = std.testing.allocator;
    const raw: [24]u8 = [
        0xFE,                                           // word8 / word8s (-2)
        0x01, 0x02,                                     // word16be = 0x0102
        0x01, 0x02,                                     // word16le = 0x0201
        0xFF, 0xFE,                                     // word16bs = -2
        0x00, 0x01, 0x02, 0x03,                         // word32be = 0x00010203
        0xFD, 0xFF, 0xFF, 0xFF,                         // word32ls = -3
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, // word64be = 256
        0x7F,                                           // trailing byte
    ];
    let p = try parse(alloc, &raw);
    defer p.deinit();

    * = p.word8s("a")
        .word16be("b")
        .word16le("c")
        .word16bs("d")
        .word32be("e")
        .word32ls("f")
        .word64be("g")
        .word8u("h")
        .word16be("missing");

    expect(p.vars.getInt("a").?).toBe(-2);
    expect(p.vars.getUint("b").?).toBe(0x0102);
    expect(p.vars.getUint("c").?).toBe(0x0201);
    expect(p.vars.getInt("d").?).toBe(-2);
    expect(p.vars.getUint("e").?).toBe(0x00010203);
    expect(p.vars.getInt("f").?).toBe(-3);
    expect(p.vars.getUint("g").?).toBe(256);
    expect(p.vars.getUint("h").?).toBe(0x7F);
    expect(p.vars.get("missing").?.isNull()).toBe(true);
    expect(p.eof()).toBe(true);
});

test("binary: buffer, bufferByVar, skip, scan, peek, into, dotted vars", () => {
    const alloc = std.testing.allocator;
    const raw = "\x00\x05hello\x99\x99key=val\r\n\x07\x00\x09";
    let p = try parse(alloc, raw);
    defer p.deinit();

    * = p.peek(onPeekHdr, 0)
        .word16be("len")
        .bufferByVar("msg", "len")
        .skip(2)
        .scan("line", "\r\n")
        .into("sub", onTapSub, 0);

    expect(p.vars.getUint("peeked").?).toBe(5);
    expect(p.vars.getUint("len").?).toBe(5);
    expect(std.mem.eql(u8, p.vars.getBuffer("msg").?, "hello")).toBe(true);
    expect(std.mem.eql(u8, p.vars.getBuffer("line").?, "key=val")).toBe(true);
    expect(p.vars.getUint("sub.x").?).toBe(7);
    expect(p.vars.getUint("sub.y").?).toBe(9);
    expect(p.eof()).toBe(true);

    * = p.flush();
    expect(p.vars.count()).toBe(0);
});

test("binary: loop and stream chunk accumulation", () => {
    const alloc = std.testing.allocator;
    let s = stream(alloc);
    defer s.deinit();

    const c1: [3]u8 = [10, 20, 30];
    const c2: [2]u8 = [40, 50];
    try s.write(&c1);
    try s.write(&c2);
    s.end();
    expect(s.ended).toBe(true);
    expect(s.length()).toBe(5);

    let p = try s.toParser();
    defer p.deinit();

    let total: u64 = 0;
    const ctx = unsafe { @intFromPtr(&total) };
    * = p.loop(onLoopRead, ctx);
    expect(total).toBe(150);
    expect(p.eof()).toBe(true);
});
