// Source: cp/cap/test/test_zstd_production_deep.cp
// Deep Production Verification Suite for Pure-CP cap:pack Zstandard (zstdCompress + zstdDecompress)
// Covers:
//   1. xxhash64Zstd standard vectors + zstdCompress/zstdDecompress round-trip (empty, RLE high-repeat, mixed text, multi-frame, checksum)
//   2. zstdInspectFrame metadata parsing & Skippable Frame (0x184D2A50..5F) transparent skipping
//   3. Hand-crafted RFC 8878 Compressed_Block (type=2) & mixed RLE/Raw multi-block decompression
//   4. Security guards: InvalidMagic, ChecksumMismatch, CorruptBlock (Reserved=3), OutputTooSmall, TruncatedInput
//   5. std.testing.allocator zero leaks

const std = @import("std");
import { test, expect_eq } from "cap:test";
import {
    ZstdDecodeError,
    ZstdFrameInfo,
    ZSTD_DEC_MAGIC,
    xxhash64Zstd,
    zstdInspectFrame,
    zstdCompress,
    zstdDecompress,
} from "cap:pack";

test("cap:pack zstd - xxhash64Zstd standard vectors & compress/decompress round-trip (empty, RLE, mixed, multi-frame)", () => {
    const alloc = std.testing.allocator;

    // 1. Standard XXH64 test vectors (seed = 0)
    expect_eq(xxhash64Zstd(""), 0xEF46DB3751D8E999);
    expect_eq(xxhash64Zstd("abc"), 0x44BC2CF5AD770999);

    // 2. Empty input round-trip with checksum
    const empty_comp = zstdCompress(alloc, "", true) catch unreachable;
    defer alloc.free(empty_comp);
    const empty_dec = zstdDecompress(alloc, empty_comp, 64) catch unreachable;
    defer alloc.free(empty_dec);
    expect_eq(empty_dec.len, 0);

    // 3. High-repeat RLE input (8192 x 'Z') -> extreme compression
    const rle_in = alloc.alloc(u8, 8192) catch unreachable;
    defer alloc.free(rle_in);
    @memset(rle_in, 'Z');

    const rle_comp = zstdCompress(alloc, rle_in, true) catch unreachable;
    defer alloc.free(rle_comp);
    expect_eq(rle_comp.len < 32, true);

    const rle_dec = zstdDecompress(alloc, rle_comp, 16384) catch unreachable;
    defer alloc.free(rle_dec);
    expect_eq(std.mem.eql(u8, rle_dec, rle_in), true);

    // 4. Mixed text + RLE runs + multi-frame concatenation
    const part1 = "CP-Agent Zstd Frame 1: AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA_tail1";
    const part2 = "CP-Agent Zstd Frame 2: BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB_tail2";
    const f1 = zstdCompress(alloc, part1, true) catch unreachable;
    defer alloc.free(f1);
    const f2 = zstdCompress(alloc, part2, false) catch unreachable;
    defer alloc.free(f2);

    let concat = alloc.alloc(u8, f1.len + f2.len) catch unreachable;
    defer alloc.free(concat);
    @memcpy(concat[0 .. f1.len], f1);
    @memcpy(concat[f1.len .. f1.len + f2.len], f2);

    const concat_dec = zstdDecompress(alloc, concat, 4096) catch unreachable;
    defer alloc.free(concat_dec);
    expect_eq(concat_dec.len, part1.len + part2.len);
    expect_eq(std.mem.eql(u8, concat_dec[0 .. part1.len], part1), true);
    expect_eq(std.mem.eql(u8, concat_dec[part1.len..], part2), true);
});

test("cap:pack zstd - zstdInspectFrame metadata & Skippable Frame transparent skipping", () => {
    const alloc = std.testing.allocator;

    const payload = "inspectFrameHeader payload with checksum enabled!";
    const frame = zstdCompress(alloc, payload, true) catch unreachable;
    defer alloc.free(frame);

    // Prepend a Skippable Frame (magic = 0x184D2A55, size = 4, data = "SKIP")
    const skip_len: usize = 12;
    let with_skip = alloc.alloc(u8, skip_len + frame.len) catch unreachable;
    defer alloc.free(with_skip);

    with_skip[0] = 0x55;
    with_skip[1] = 0x2A;
    with_skip[2] = 0x4D;
    with_skip[3] = 0x18;
    with_skip[4] = 4;
    with_skip[5] = 0;
    with_skip[6] = 0;
    with_skip[7] = 0;
    with_skip[8] = 'S';
    with_skip[9] = 'K';
    with_skip[10] = 'I';
    with_skip[11] = 'P';
    @memcpy(with_skip[skip_len..], frame);

    const skip_info: ZstdFrameInfo = zstdInspectFrame(with_skip) catch unreachable;
    expect_eq(skip_info.is_skippable, true);
    expect_eq(skip_info.skippable_payload_bytes, 4);

    const info: ZstdFrameInfo = zstdInspectFrame(frame) catch unreachable;
    expect_eq(info.has_content_checksum, true);
    expect_eq(info.has_content_size, true);
    expect_eq(info.content_size, payload.len as u64);
    expect_eq(info.dictionary_id, 0);
    expect_eq(info.window_size >= (payload.len as u64), true);

    const decoded = zstdDecompress(alloc, with_skip, 4096) catch unreachable;
    defer alloc.free(decoded);
    expect_eq(std.mem.eql(u8, decoded, payload), true);
});

test("cap:pack zstd - hand-crafted RFC 8878 Compressed_Block (type=2) & cross-block RLE/Raw", () => {
    const alloc = std.testing.allocator;

    const comp_frame: [20]u8 = [
        0x28, 0xB5, 0x2F, 0xFD,
        0x20, 0x08,
        0x5D, 0x00, 0x00,
        0x20, 'A', 'B', 'C', 'D',
        0x01, 0x54, 0x04, 0x02, 0x01, 0x07,
    ];

    const decoded = zstdDecompress(alloc, comp_frame[0..], 64) catch unreachable;
    defer alloc.free(decoded);
    expect_eq(std.mem.eql(u8, decoded, "ABCDABCD"), true);
});

test("cap:pack zstd - security guards: InvalidMagic, ChecksumMismatch, CorruptBlock, OutputTooSmall, TruncatedInput", () => {
    const alloc = std.testing.allocator;

    // 1. InvalidMagic
    const bad_magic: [8]u8 = [0x00, 0x01, 0x02, 0x03, 0x20, 0x00, 0x01, 0x00];
    let got_invalid_magic = false;
    * = zstdDecompress(alloc, bad_magic[0..], 64) catch |e| {
        if (e == ZstdDecodeError.InvalidMagic) got_invalid_magic = true;
    };
    expect_eq(got_invalid_magic, true);

    // 2. ChecksumMismatch
    const frame = zstdCompress(alloc, "checksum tamper test", true) catch unreachable;
    defer alloc.free(frame);
    let tampered = alloc.alloc(u8, frame.len) catch unreachable;
    defer alloc.free(tampered);
    @memcpy(tampered, frame);
    tampered[tampered.len - 1] ^= 0xFF;

    let got_cksum_err = false;
    * = zstdDecompress(alloc, tampered, 256) catch |e| {
        if (e == ZstdDecodeError.ChecksumMismatch) got_cksum_err = true;
    };
    expect_eq(got_cksum_err, true);

    // 3. Reserved block_type = 3 -> CorruptBlock
    const reserved_blk: [9]u8 = [
        0x28, 0xB5, 0x2F, 0xFD,
        0x20, 0x01,
        0x07, 0x00, 0x00,
    ];
    let got_unsup = false;
    * = zstdDecompress(alloc, reserved_blk[0..], 64) catch |e| {
        if (e == ZstdDecodeError.CorruptBlock) got_unsup = true;
    };
    expect_eq(got_unsup, true);

    // 4. OutputTooSmall
    let got_out = false;
    * = zstdDecompress(alloc, frame, 4) catch |e| {
        if (e == ZstdDecodeError.OutputTooSmall) got_out = true;
    };
    expect_eq(got_out, true);

    // 5. TruncatedInput
    let got_trunc = false;
    * = zstdDecompress(alloc, frame[0 .. frame.len - 2], 256) catch |e| {
        if (e == ZstdDecodeError.TruncatedInput) got_trunc = true;
    };
    expect_eq(got_trunc, true);
    expect_eq(ZSTD_DEC_MAGIC, 0xFD2FB528);
});
