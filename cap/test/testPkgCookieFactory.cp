// Tests for cookie-factory (crates.io/cookie-factory@0.3.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    GenError,
    SliceWriter,
    Cursor,
    VecWriter,
    AsyncBufWriter,
    gen,
    genSimple,
    genSliceBuf,
    genAlloc,
    bytes,
    combinator,
    sequence,
    multi,
    gen_legacy,
} from "cookie-factory";

test("cookie-factory: combinator slice, string, hex, skip, cond", () => {
    let buf: [64]u8 = undefined;
    @memset(&buf, 0);

    const out = try gen(combinator.slice("abcd"), SliceWriter.init(&buf));
    expect(out.position == 4).toBe(true);
    expect(out.write.remaining() == 60).toBe(true);
    expect(std.mem.eql(u8, buf[0..4], "abcd")).toBe(true);

    const h = try genSliceBuf(combinator.hex(@as(u32, 0x2A)), &buf);
    expect(std.mem.eql(u8, h, "2A")).toBe(true);

    const c1 = try genSliceBuf(combinator.cond(true, combinator.str("yes")), &buf);
    expect(std.mem.eql(u8, c1, "yes")).toBe(true);

    const c2 = try genSliceBuf(combinator.cond(false, combinator.str("no")), &buf);
    expect(c2.len == 0).toBe(true);

    const sk = try gen(combinator.skip(3), SliceWriter.init(&buf));
    expect(sk.position == 3).toBe(true);
    expect(sk.write.remaining() == 61).toBe(true);
});

test("cookie-factory: sequence pair, tuple, and endian bytes", () => {
    let buf: [64]u8 = undefined;
    const written = try genSliceBuf(
        sequence.tuple(.{
            combinator.str("abcd"),
            bytes.beU16(0x0020),
            bytes.leU32(0x01020304),
            bytes.beU24(0x112233),
            combinator.str("efgh"),
        }),
        &buf,
    );
    const expected: [17]u8 = [
        'a', 'b', 'c', 'd',
        0x00, 0x20,
        0x04, 0x03, 0x02, 0x01,
        0x11, 0x22, 0x33,
        'e', 'f', 'g', 'h',
    ];
    expect(std.mem.eql(u8, written, &expected)).toBe(true);

    // Pair and delimited
    const p = try genSliceBuf(
        sequence.delimited(combinator.str("["), sequence.pair(combinator.str("a"), combinator.str("b")), combinator.str("]")),
        &buf,
    );
    expect(std.mem.eql(u8, p, "[ab]")).toBe(true);
});

test("cookie-factory: multi all, separatedList, manyRef", () => {
    let buf: [64]u8 = undefined;
    const sers = [
        combinator.str("abcd"),
        combinator.str("efgh"),
        combinator.str("ijkl"),
    ];
    const r1 = try genSliceBuf(multi.all(combinator.StringSer, &sers), &buf);
    expect(std.mem.eql(u8, r1, "abcdefghijkl")).toBe(true);

    const r2 = try genSliceBuf(multi.separatedList(combinator.StringSer, combinator.str(","), &sers), &buf);
    expect(std.mem.eql(u8, r2, "abcd,efgh,ijkl")).toBe(true);

    const words: [3][]const u8 = ["one", "two", "three"];
    const r3 = try genSliceBuf(multi.separatedMany([]const u8, combinator.str("-"), &words, combinator.str), &buf);
    expect(std.mem.eql(u8, r3, "one-two-three")).toBe(true);
});

test("cookie-factory: backToTheBuffer on SliceWriter, Cursor, and VecWriter", () => {
    const WriteLenBe32 = struct {
        pub fn apply(ctx: anytype, len: u64): GenError!void {
            try bytes.beU32(@as(u32, @intCast(len))).apply(ctx);
        }
    };

    const ser = sequence.tuple(.{
        combinator.backToTheBuffer(
            4,
            combinator.measureLen(combinator.str("test")),
            WriteLenBe32 {},
        ),
        bytes.beU8(42),
    });
    const expected: [9]u8 = [0, 0, 0, 4, 't', 'e', 's', 't', 42];

    // 1. SliceWriter
    let buf1: [9]u8 = undefined;
    const w1 = try genSliceBuf(ser, &buf1);
    expect(std.mem.eql(u8, w1, &expected)).toBe(true);

    // 2. Cursor
    let buf2: [9]u8 = undefined;
    const res2 = try gen(ser, Cursor.init(&buf2));
    expect(res2.position == 9).toBe(true);
    expect(std.mem.eql(u8, res2.write.written(), &expected)).toBe(true);

    // 3. VecWriter (genAlloc)
    const alloc = std.testing.allocator;
    const out3 = try genAlloc(alloc, ser);
    defer alloc.free(out3);
    expect(std.mem.eql(u8, out3, &expected)).toBe(true);
});

test("cookie-factory: AsyncBufWriter and legacy gen helpers", () => {
    const alloc = std.testing.allocator;
    let backing: [32]u8 = undefined;
    let bw = try AsyncBufWriter(SliceWriter).withCapacity(alloc, SliceWriter.init(&backing), 16);
    defer bw.deinit();

    const res = try gen(sequence.pair(combinator.str("hello "), combinator.str("world")), bw);
    bw = res.write;
    const inner = try bw.intoInner();
    expect(inner.remaining() == 32 - 11).toBe(true);
    expect(std.mem.eql(u8, backing[0..11], "hello world")).toBe(true);

    // Legacy helpers
    let lbuf: [16]u8 = undefined;
    @memset(&lbuf, 0xFF);
    let lb = gen_legacy.LegacyBuf.init(&lbuf);
    lb = try gen_legacy.setBeU16(lb, 0xABCD);
    lb = try gen_legacy.genSlice(lb, "hi");
    lb = try gen_legacy.genAlign(lb, 8);
    expect(lb.offset == 8).toBe(true);
    expect(lbuf[0] == 0xAB && lbuf[1] == 0xCD && lbuf[2] == 'h' && lbuf[3] == 'i').toBe(true);
    expect(lbuf[4] == 0 && lbuf[7] == 0).toBe(true);

    // BufferTooSmall error
    let tiny: [2]u8 = undefined;
    const too_small = genSliceBuf(combinator.str("abcd"), &tiny);
    expect(too_small == GenError.BufferTooSmall).toBe(true);
});
