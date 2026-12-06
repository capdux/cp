// cap/test/testPkgDeflate64.cp — Comprehensive tests for deflate64 package
import { test, expect } from "cap:test";
import {
    InflaterManaged,
    Deflate64Decoder,
    decodeAll,
    fletcher32Checksum,
    HuffmanTree,
    BitsBuffer,
    InputBuffer,
    OutputWindow,
    WINDOW_SIZE,
} from "deflate64";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("deflate64: uncompressed stored block decompression", () => {
    const alloc = std.testing.allocator;
    // BFINAL=1, BTYPE=00 (0x01), LEN=5 (0x05, 0x00), NLEN=~5 (0xFA, 0xFF), payload="Hello"
    const stored: [10]u8 = [0x01, 0x05, 0x00, 0xFA, 0xFF, 0x48, 0x65, 0x6C, 0x6C, 0x6F];
    let decoded = decodeAll(alloc, &stored) catch @panic("decode failed");
    defer decoded.deinit();
    expect(bytesEq(decoded.asSlice(), "Hello")).toBe(true);
});

test("deflate64: static Huffman block decompression", () => {
    const alloc = std.testing.allocator;
    // Standard RFC 1951 static-Huffman-encoded "Hello, Deflate64!" (BFINAL=1, BTYPE=01)
    // "Hello" static Huffman stream: 0xF3, 0x48, 0xCD, 0xC9, 0xC9, 0x07, 0x00
    const static_hello: [7]u8 = [0xF3, 0x48, 0xCD, 0xC9, 0xC9, 0x07, 0x00];
    let decoded = decodeAll(alloc, &static_hello) catch @panic("static decode failed");
    defer decoded.deinit();
    expect(bytesEq(decoded.asSlice(), "Hello")).toBe(true);
});

test("deflate64: streaming InflaterManaged byte-by-byte and checkpoint roundtrip", () => {
    const alloc = std.testing.allocator;
    // Two stored blocks: "ABC" (BFINAL=0) + "DEFG" (BFINAL=1)
    const stream: [17]u8 = [
        0x00, 0x03, 0x00, 0xFC, 0xFF, 0x41, 0x42, 0x43,
        0x01, 0x04, 0x00, 0xFB, 0xFF, 0x44, 0x45, 0x46, 0x47,
    ];

    let inf = InflaterManaged.newHeap(alloc) catch @panic("oom");
    defer alloc.destroy(inf);

    let out_buf: [16]u8 = std.mem.zeroes([16]u8);
    // Feed first block (8 bytes)
    const r1 = inf.inflate(stream[0..8], out_buf[0..3]);
    expect(!r1.data_error).toBe(true);
    expect(r1.bytes_written == 3).toBe(true);
    expect(bytesEq(out_buf[0..3], "ABC")).toBe(true);

    // Save checkpoint after first block
    const maybe_ck = inf.checkpoint(alloc);
    expect(maybe_ck != null).toBe(true);
    let ck = maybe_ck.?;
    defer ck.deinit();

    // Restore into a fresh inflater and decode remaining stream
    let inf2 = InflaterManaged.newHeap(alloc) catch @panic("oom");
    defer alloc.destroy(inf2);
    const maybe_pos = inf2.restoreFromCheckpoint(ck.asSlice());
    expect(maybe_pos != null).toBe(true);
    const pos = maybe_pos.?;
    expect(pos.output_bytes_already_returned == 3).toBe(true);

    const skip: usize = @as(usize, @intCast(pos.input_bytes_to_skip));
    const r2 = inf2.inflate(stream[skip..], out_buf[3..16]);
    expect(!r2.data_error).toBe(true);
    expect(r2.bytes_written == 4).toBe(true);
    expect(bytesEq(out_buf[0..7], "ABCDEFG")).toBe(true);
    expect(inf2.finished()).toBe(true);
});

test("deflate64: Fletcher-32 checksum and corrupted block error detection", () => {
    const alloc = std.testing.allocator;
    expect(fletcher32Checksum("abc") != 0).toBe(true);

    // Corrupted stored block (NLEN does not match ~LEN)
    const bad: [5]u8 = [0x01, 0x05, 0x00, 0x00, 0x00];
    let inf = InflaterManaged.newHeap(alloc) catch @panic("oom");
    defer alloc.destroy(inf);
    let out: [16]u8 = std.mem.zeroes([16]u8);
    const res = inf.inflate(&bad, &out);
    expect(res.data_error).toBe(true);
    expect(inf.errored()).toBe(true);
});
