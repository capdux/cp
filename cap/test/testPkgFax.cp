// Tests for fax (crates.io/fax@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Color,
    Bits,
    Mode,
    VecWriter,
    ByteReader,
    sliceReader,
    blackDecode,
    whiteDecode,
    blackEncode,
    whiteEncode,
    modeDecode,
    modeEncode,
    decodeG3Lines,
    decodeG4Lines,
    Encoder,
    pels,
    wrapTiff,
} from "fax";

fn bitsToBytes(alloc: std.mem.Allocator, bits: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let cur: u8 = 0;
    let count: u8 = 0;
    for (i of 0..bits.len) {
        cur = (cur << 1) | (bits[i] & 1);
        count += 1;
        if (count == 8) {
            try out.append(alloc, cur);
            cur = 0;
            count = 0;
        }
    }
    if (count > 0) {
        const shift: u3 = @intCast(8 - count);
        cur = cur << shift;
        try out.append(alloc, cur);
    }
    return out.toOwnedSlice(alloc);
}

test("fax: BitReader peek/consume and Huffman black/white/mode tables", () => {
    const buf: [2]u8 = [0b0000_1101, 0b1010_0000];
    let reader = sliceReader(&buf);
    expect(blackDecode(&reader).? == 42).toBe(true);

    // Peek > 16 returns null; consume saturates cleanly
    const buf2: [3]u8 = [0xFF, 0xFF, 0xFF];
    let r2 = sliceReader(&buf2);
    expect(r2.peek(17) == null).toBe(true);
    expect(r2.peek(16) != null).toBe(true);
    r2.consume(200);
    expect(r2.peek(1) == null).toBe(true);

    // Mode encode/decode roundtrip
    expect(modeEncode(Mode { Pass: {} }).?.eql(Bits.new(1, 4))).toBe(true);
    expect(modeEncode(Mode { Vertical: 0 }).?.eql(Bits.new(1, 1))).toBe(true);
    expect(whiteEncode(8).?.eql(Bits.new(0b10011, 5))).toBe(true);
    expect(blackEncode(4).?.eql(Bits.new(0b011, 3))).toBe(true);
});

test("fax: Group 3 decode mixed line and fill bits before EOL", () => {
    const alloc = std.testing.allocator;
    const eol: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1];

    // Width 16: 4 white (1011), 4 black (011), 8 white (10011) + 3 fill zeros + EOL + 5 RTC EOLs
    let bits = std.ArrayList(u8).empty;
    defer bits.deinit(alloc);
    try bits.appendSlice(alloc, &eol);
    const b_w4: [4]u8 = [1, 0, 1, 1];
    const b_b4: [3]u8 = [0, 1, 1];
    const b_w8: [5]u8 = [1, 0, 0, 1, 1];
    const b_fill: [3]u8 = [0, 0, 0];
    try bits.appendSlice(alloc, &b_w4);
    try bits.appendSlice(alloc, &b_b4);
    try bits.appendSlice(alloc, &b_w8);
    try bits.appendSlice(alloc, &b_fill); // 3 fill bits
    try bits.appendSlice(alloc, &eol);
    for (k of 0..5) {
        * = k;
        try bits.appendSlice(alloc, &eol);
    }

    const encoded = try bitsToBytes(alloc, bits.items);
    defer alloc.free(encoded);

    let lines = try decodeG3Lines(alloc, encoded);
    defer {
        for (i of 0..lines.items.len) {
            alloc.free(lines.items[i]);
        }
        lines.deinit(alloc);
    }

    expect(lines.items.len == 1).toBe(true);
    expect(lines.items[0].len == 3).toBe(true);
    expect(lines.items[0][0] == 4).toBe(true);
    expect(lines.items[0][1] == 8).toBe(true);
    expect(lines.items[0][2] == 16).toBe(true);
});

test("fax: Group 4 encode -> decode roundtrip and TIFF wrap", () => {
    const alloc = std.testing.allocator;
    const width: u32 = 32;
    const height: u32 = 4;

    // 4 distinct scanlines (white, striped, shifted, inverted)
    let row0: [32]Color = undefined;
    let row1: [32]Color = undefined;
    let row2: [32]Color = undefined;
    let row3: [32]Color = undefined;
    for (i of 0..32) {
        row0[i] = Color.White;
        row1[i] = if (i >= 5 and i < 15) Color.Black else Color.White;
        row2[i] = if (i >= 6 and i < 14) Color.Black else Color.White;
        row3[i] = if ((i % 4) < 2) Color.Black else Color.White;
    }

    let enc = Encoder.new(alloc);
    defer enc.deinit();
    try enc.encodeLine(&row0, width);
    try enc.encodeLine(&row1, width);
    try enc.encodeLine(&row2, width);
    try enc.encodeLine(&row3, width);
    const g4_bytes = try enc.finish();
    defer alloc.free(g4_bytes);

    let decoded = try decodeG4Lines(alloc, g4_bytes, width, height);
    defer {
        for (i of 0..decoded.items.len) {
            alloc.free(decoded.items[i]);
        }
        decoded.deinit(alloc);
    }

    expect(decoded.items.len == 4).toBe(true);

    // Verify every single pixel matches via pels()
    const rows: [4][]const Color = [&row0, &row1, &row2, &row3];
    for (r of 0..4) {
        let it = pels(decoded.items[r], width);
        for (x of 0..32) {
            const c = it.next().?;
            expect(c == rows[r][x]).toBe(true);
        }
        expect(it.next() == null).toBe(true);
    }

    // Verify TIFF wrapper
    const tiff_bytes = try wrapTiff(alloc, g4_bytes, width, height);
    defer alloc.free(tiff_bytes);
    expect(tiff_bytes[0] == 73 and tiff_bytes[1] == 73 and tiff_bytes[2] == 42 and tiff_bytes[3] == 0).toBe(true);
    expect(tiff_bytes.len == 162 + g4_bytes.len).toBe(true);
});
