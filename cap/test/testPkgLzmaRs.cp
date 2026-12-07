// Tests for lzma-rs (crates.io/lzma-rs@0.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    lzmaCompress,
    lzmaCompressWithOptions,
    lzmaDecompress,
    lzmaDecompressWithOptions,
    lzma2Compress,
    lzma2Decompress,
    xzCompress,
    xzCompressWithCheck,
    xzDecompress,
    CompressOptions,
    CompressUnpackedSize,
    DecompressOptions,
    DecompressUnpackedSize,
    CheckMethod,
    Stream,
} from "lzma-rs";

fn buildExpectedPayload(alloc: std.mem.Allocator) -> ![]u8 {
    let list = std.ArrayListUnmanaged(u8).empty;
    errdefer list.deinit(alloc);
    for (k of 0..20) {
        * = k;
        try list.appendSlice(alloc, "Hello from CP lzma-rs! ");
    }
    for (i of 0..256) {
        try list.append(alloc, @as(u8, @intCast(i)));
    }
    for (k of 0..30) {
        * = k;
        try list.appendSlice(alloc, "ABCD");
    }
    return list.toOwnedSlice(alloc);
}

// Real liblzma-compressed vectors for the 836-byte payload above (exercises LZ matches, reps, distances)
const REAL_LZMA_ALONE: [284]u8 = [
    93, 0, 0, 128, 0, 255, 255, 255, 255, 255, 255, 255, 255, 0, 36, 25, 73, 152, 111, 16,
    21, 136, 76, 137, 252, 153, 132, 8, 211, 67, 184, 222, 5, 162, 36, 26, 107, 201, 241, 31,
    52, 53, 102, 99, 96, 131, 78, 163, 82, 232, 125, 216, 117, 183, 204, 40, 198, 59, 50, 77,
    179, 52, 179, 49, 144, 38, 73, 54, 222, 31, 140, 78, 195, 203, 230, 94, 174, 196, 50, 246,
    96, 27, 185, 66, 253, 243, 108, 163, 15, 38, 70, 135, 61, 172, 212, 15, 210, 183, 23, 17,
    37, 134, 137, 236, 57, 59, 10, 87, 199, 136, 121, 109, 190, 138, 62, 103, 160, 181, 84, 115,
    78, 233, 76, 88, 48, 12, 163, 234, 100, 176, 253, 11, 151, 226, 109, 208, 222, 31, 249, 208,
    123, 226, 152, 242, 20, 162, 26, 136, 105, 82, 53, 249, 247, 253, 41, 59, 77, 10, 80, 237,
    30, 15, 9, 143, 124, 204, 62, 93, 165, 8, 92, 31, 97, 69, 6, 240, 17, 198, 213, 2,
    95, 101, 243, 6, 151, 235, 146, 161, 103, 119, 174, 102, 65, 249, 217, 24, 138, 193, 144, 39,
    34, 247, 86, 126, 114, 79, 48, 168, 211, 8, 218, 251, 53, 160, 121, 132, 254, 155, 41, 144,
    24, 8, 9, 90, 94, 54, 33, 6, 157, 207, 234, 13, 157, 219, 11, 196, 85, 129, 242, 176,
    72, 75, 101, 123, 46, 86, 157, 200, 176, 81, 198, 60, 183, 12, 233, 175, 89, 89, 98, 185,
    228, 176, 11, 183, 114, 216, 75, 1, 123, 47, 248, 238, 240, 102, 86, 5, 49, 159, 255, 255,
    220, 169, 160, 0,
];

const REAL_XZ_CRC64: [332]u8 = [
    253, 55, 122, 88, 90, 0, 0, 4, 230, 214, 180, 70, 2, 0, 33, 1, 22, 0, 0, 0,
    116, 47, 229, 163, 224, 3, 67, 1, 9, 93, 0, 36, 25, 73, 152, 111, 16, 21, 136, 76,
    137, 252, 153, 132, 8, 211, 67, 184, 222, 5, 162, 36, 26, 107, 201, 241, 31, 52, 53, 102,
    99, 96, 131, 78, 163, 82, 232, 125, 216, 117, 183, 204, 40, 198, 59, 50, 77, 179, 52, 179,
    49, 144, 38, 73, 54, 222, 31, 140, 78, 195, 203, 230, 94, 174, 196, 50, 246, 96, 27, 185,
    66, 253, 243, 108, 163, 15, 38, 70, 135, 61, 172, 212, 15, 210, 183, 23, 17, 37, 134, 137,
    236, 57, 59, 10, 87, 199, 136, 121, 109, 190, 138, 62, 103, 160, 181, 84, 115, 78, 233, 76,
    88, 48, 12, 163, 234, 100, 176, 253, 11, 151, 226, 109, 208, 222, 31, 249, 208, 123, 226, 152,
    242, 20, 162, 26, 136, 105, 82, 53, 249, 247, 253, 41, 59, 77, 10, 80, 237, 30, 15, 9,
    143, 124, 204, 62, 93, 165, 8, 92, 31, 97, 69, 6, 240, 17, 198, 213, 2, 95, 101, 243,
    6, 151, 235, 146, 161, 103, 119, 174, 102, 65, 249, 217, 24, 138, 193, 144, 39, 34, 247, 86,
    126, 114, 79, 48, 168, 211, 8, 218, 251, 53, 160, 121, 132, 254, 155, 41, 144, 24, 8, 9,
    90, 94, 54, 33, 6, 157, 207, 234, 13, 157, 219, 11, 196, 85, 129, 242, 176, 72, 75, 101,
    123, 46, 86, 157, 200, 176, 81, 198, 60, 183, 12, 233, 175, 89, 89, 98, 185, 228, 176, 11,
    183, 114, 216, 75, 1, 123, 47, 248, 238, 240, 102, 85, 183, 156, 0, 0, 0, 0, 0, 0,
    246, 19, 187, 43, 122, 44, 215, 94, 0, 1, 165, 2, 196, 6, 0, 0, 3, 2, 230, 13,
    177, 196, 103, 251, 2, 0, 0, 0, 0, 4, 89, 90,
];

const REAL_XZ_CRC32: [328]u8 = [
    253, 55, 122, 88, 90, 0, 0, 1, 105, 34, 222, 54, 2, 0, 33, 1, 22, 0, 0, 0,
    116, 47, 229, 163, 224, 3, 67, 1, 9, 93, 0, 36, 25, 73, 152, 111, 16, 21, 136, 76,
    137, 252, 153, 132, 8, 211, 67, 184, 222, 5, 162, 36, 26, 107, 201, 241, 31, 52, 53, 102,
    99, 96, 131, 78, 163, 82, 232, 125, 216, 117, 183, 204, 40, 198, 59, 50, 77, 179, 52, 179,
    49, 144, 38, 73, 54, 222, 31, 140, 78, 195, 203, 230, 94, 174, 196, 50, 246, 96, 27, 185,
    66, 253, 243, 108, 163, 15, 38, 70, 135, 61, 172, 212, 15, 210, 183, 23, 17, 37, 134, 137,
    236, 57, 59, 10, 87, 199, 136, 121, 109, 190, 138, 62, 103, 160, 181, 84, 115, 78, 233, 76,
    88, 48, 12, 163, 234, 100, 176, 253, 11, 151, 226, 109, 208, 222, 31, 249, 208, 123, 226, 152,
    242, 20, 162, 26, 136, 105, 82, 53, 249, 247, 253, 41, 59, 77, 10, 80, 237, 30, 15, 9,
    143, 124, 204, 62, 93, 165, 8, 92, 31, 97, 69, 6, 240, 17, 198, 213, 2, 95, 101, 243,
    6, 151, 235, 146, 161, 103, 119, 174, 102, 65, 249, 217, 24, 138, 193, 144, 39, 34, 247, 86,
    126, 114, 79, 48, 168, 211, 8, 218, 251, 53, 160, 121, 132, 254, 155, 41, 144, 24, 8, 9,
    90, 94, 54, 33, 6, 157, 207, 234, 13, 157, 219, 11, 196, 85, 129, 242, 176, 72, 75, 101,
    123, 46, 86, 157, 200, 176, 81, 198, 60, 183, 12, 233, 175, 89, 89, 98, 185, 228, 176, 11,
    183, 114, 216, 75, 1, 123, 47, 248, 238, 240, 102, 85, 183, 156, 0, 0, 0, 0, 0, 0,
    155, 82, 17, 221, 0, 1, 161, 2, 196, 6, 0, 0, 21, 64, 119, 150, 62, 48, 13, 139,
    2, 0, 0, 0, 0, 1, 89, 90,
];

const REAL_XZ_SHA256: [356]u8 = [
    253, 55, 122, 88, 90, 0, 0, 10, 225, 251, 12, 161, 2, 0, 33, 1, 22, 0, 0, 0,
    116, 47, 229, 163, 224, 3, 67, 1, 9, 93, 0, 36, 25, 73, 152, 111, 16, 21, 136, 76,
    137, 252, 153, 132, 8, 211, 67, 184, 222, 5, 162, 36, 26, 107, 201, 241, 31, 52, 53, 102,
    99, 96, 131, 78, 163, 82, 232, 125, 216, 117, 183, 204, 40, 198, 59, 50, 77, 179, 52, 179,
    49, 144, 38, 73, 54, 222, 31, 140, 78, 195, 203, 230, 94, 174, 196, 50, 246, 96, 27, 185,
    66, 253, 243, 108, 163, 15, 38, 70, 135, 61, 172, 212, 15, 210, 183, 23, 17, 37, 134, 137,
    236, 57, 59, 10, 87, 199, 136, 121, 109, 190, 138, 62, 103, 160, 181, 84, 115, 78, 233, 76,
    88, 48, 12, 163, 234, 100, 176, 253, 11, 151, 226, 109, 208, 222, 31, 249, 208, 123, 226, 152,
    242, 20, 162, 26, 136, 105, 82, 53, 249, 247, 253, 41, 59, 77, 10, 80, 237, 30, 15, 9,
    143, 124, 204, 62, 93, 165, 8, 92, 31, 97, 69, 6, 240, 17, 198, 213, 2, 95, 101, 243,
    6, 151, 235, 146, 161, 103, 119, 174, 102, 65, 249, 217, 24, 138, 193, 144, 39, 34, 247, 86,
    126, 114, 79, 48, 168, 211, 8, 218, 251, 53, 160, 121, 132, 254, 155, 41, 144, 24, 8, 9,
    90, 94, 54, 33, 6, 157, 207, 234, 13, 157, 219, 11, 196, 85, 129, 242, 176, 72, 75, 101,
    123, 46, 86, 157, 200, 176, 81, 198, 60, 183, 12, 233, 175, 89, 89, 98, 185, 228, 176, 11,
    183, 114, 216, 75, 1, 123, 47, 248, 238, 240, 102, 85, 183, 156, 0, 0, 0, 0, 0, 0,
    63, 58, 61, 127, 173, 129, 58, 245, 208, 152, 18, 157, 255, 254, 107, 139, 253, 118, 166, 18,
    243, 81, 128, 14, 28, 4, 121, 72, 34, 235, 169, 236, 0, 1, 189, 2, 196, 6, 0, 0,
    245, 130, 99, 226, 182, 233, 223, 28, 2, 0, 0, 0, 0, 10, 89, 90,
];

test("lzma-rs: decompress real liblzma LZMA_ALONE and XZ (CRC32/CRC64/SHA256) vectors", () => {
    const alloc = std.testing.allocator;
    const expected = try buildExpectedPayload(alloc);
    defer alloc.free(expected);

    const out_lzma = try lzmaDecompress(alloc, &REAL_LZMA_ALONE);
    defer alloc.free(out_lzma);
    expect(std.mem.eql(u8, out_lzma, expected)).toBe(true);

    const out_xz64 = try xzDecompress(alloc, &REAL_XZ_CRC64);
    defer alloc.free(out_xz64);
    expect(std.mem.eql(u8, out_xz64, expected)).toBe(true);

    const out_xz32 = try xzDecompress(alloc, &REAL_XZ_CRC32);
    defer alloc.free(out_xz32);
    expect(std.mem.eql(u8, out_xz32, expected)).toBe(true);

    const out_xzsha = try xzDecompress(alloc, &REAL_XZ_SHA256);
    defer alloc.free(out_xzsha);
    expect(std.mem.eql(u8, out_xzsha, expected)).toBe(true);
});

test("lzma-rs: LZMA compress + decompress roundtrip (EOS, explicit size, raw header)", () => {
    const alloc = std.testing.allocator;
    const msg = "The quick brown fox jumps over the lazy dog 0123456789!";

    // Default (unknown unpacked size + EOS marker)
    const c1 = try lzmaCompress(alloc, msg);
    defer alloc.free(c1);
    const d1 = try lzmaDecompress(alloc, c1);
    defer alloc.free(d1);
    expect(std.mem.eql(u8, d1, msg)).toBe(true);

    // Explicit unpacked size in header
    const comp_opts2 = CompressOptions {
        unpacked_size: CompressUnpackedSize { WriteToHeader: @as(u64, @intCast(msg.len)) },
    };
    const c2 = try lzmaCompressWithOptions(alloc, msg, &comp_opts2);
    defer alloc.free(c2);
    const d2 = try lzmaDecompress(alloc, c2);
    defer alloc.free(d2);
    expect(std.mem.eql(u8, d2, msg)).toBe(true);

    // SkipWritingToHeader + UseProvided
    const comp_opts3 = CompressOptions {
        unpacked_size: CompressUnpackedSize { SkipWritingToHeader: {} },
    };
    const c3 = try lzmaCompressWithOptions(alloc, msg, &comp_opts3);
    defer alloc.free(c3);
    const dec_opts3 = DecompressOptions {
        unpacked_size: DecompressUnpackedSize { UseProvided: @as(u64, @intCast(msg.len)) },
        memlimit: null,
        allow_incomplete: false,
    };
    const d3 = try lzmaDecompressWithOptions(alloc, c3, &dec_opts3);
    defer alloc.free(d3);
    expect(std.mem.eql(u8, d3, msg)).toBe(true);
});

test("lzma-rs: LZMA2 and XZ compress + decompress roundtrips", () => {
    const alloc = std.testing.allocator;
    const sample = "LZMA2 and XZ container roundtrip payload with checksums!";

    const c_lzma2 = try lzma2Compress(alloc, sample);
    defer alloc.free(c_lzma2);
    const d_lzma2 = try lzma2Decompress(alloc, c_lzma2);
    defer alloc.free(d_lzma2);
    expect(std.mem.eql(u8, d_lzma2, sample)).toBe(true);

    const c_xz_none = try xzCompress(alloc, sample);
    defer alloc.free(c_xz_none);
    const d_xz_none = try xzDecompress(alloc, c_xz_none);
    defer alloc.free(d_xz_none);
    expect(std.mem.eql(u8, d_xz_none, sample)).toBe(true);

    const c_xz_crc32 = try xzCompressWithCheck(alloc, sample, CheckMethod.Crc32);
    defer alloc.free(c_xz_crc32);
    const d_xz_crc32 = try xzDecompress(alloc, c_xz_crc32);
    defer alloc.free(d_xz_crc32);
    expect(std.mem.eql(u8, d_xz_crc32, sample)).toBe(true);

    const c_xz_crc64 = try xzCompressWithCheck(alloc, sample, CheckMethod.Crc64);
    defer alloc.free(c_xz_crc64);
    const d_xz_crc64 = try xzDecompress(alloc, c_xz_crc64);
    defer alloc.free(d_xz_crc64);
    expect(std.mem.eql(u8, d_xz_crc64, sample)).toBe(true);

    const c_xz_sha = try xzCompressWithCheck(alloc, sample, CheckMethod.Sha256);
    defer alloc.free(c_xz_sha);
    const d_xz_sha = try xzDecompress(alloc, c_xz_sha);
    defer alloc.free(d_xz_sha);
    expect(std.mem.eql(u8, d_xz_sha, sample)).toBe(true);
});

test("lzma-rs: streaming Stream decompressor with 1-byte and chunked writes", () => {
    const alloc = std.testing.allocator;
    const expected = try buildExpectedPayload(alloc);
    defer alloc.free(expected);

    // Feed 1 byte at a time
    let stream1 = Stream.new(alloc);
    defer stream1.deinit();
    for (i of 0..REAL_LZMA_ALONE.len) {
        * = try stream1.write(REAL_LZMA_ALONE[i .. i + 1]);
    }
    const out1 = try stream1.finish();
    defer alloc.free(out1);
    expect(std.mem.eql(u8, out1, expected)).toBe(true);

    // Feed in 7-byte chunks
    let stream7 = Stream.new(alloc);
    defer stream7.deinit();
    let offset: usize = 0;
    while (offset < REAL_LZMA_ALONE.len) {
        const end = if (offset + 7 < REAL_LZMA_ALONE.len) offset + 7 else REAL_LZMA_ALONE.len;
        * = try stream7.write(REAL_LZMA_ALONE[offset..end]);
        offset = end;
    }
    const out7 = try stream7.finish();
    defer alloc.free(out7);
    expect(std.mem.eql(u8, out7, expected)).toBe(true);
});

test("lzma-rs: corrupt XZ checksum and memlimit errors", () => {
    const alloc = std.testing.allocator;

    // Flip a byte in the CRC32 check field of REAL_XZ_CRC32
    let bad_xz = REAL_XZ_CRC32;
    bad_xz[300] ^= 0xFF;
    let xz_failed = false;
    if (res := xzDecompress(alloc, &bad_xz) catch null) {
        alloc.free(res);
    } else {
        xz_failed = true;
    }
    expect(xz_failed).toBe(true);

    // Strict memlimit too small for 836-byte payload
    const tight_opts = DecompressOptions {
        unpacked_size: DecompressUnpackedSize.defaultValue(),
        memlimit: 64,
        allow_incomplete: false,
    };
    let limit_failed = false;
    if (res := lzmaDecompressWithOptions(alloc, &REAL_LZMA_ALONE, &tight_opts) catch null) {
        alloc.free(res);
    } else {
        limit_failed = true;
    }
    expect(limit_failed).toBe(true);
});
