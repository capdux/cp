import {
    compress,
    compressUncompressed,
    compressBound,
    decompress,
    brotliDecompressBuffer,
    brotliDecompressedSize,
    CompressOptions,
    CompressMode,
    BrotliOutput,
    BrotliJsError,
    transformDictionaryWord,
    getDictionaryWord,
    computeLiteralContext,
    CONTEXT_UTF8,
} from "../../packages/brotli/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Compress & decompress repetitive text (quality 11 -> real RFC 7932 LZ77 + Huffman)
    const sample = "Hello Brotli in CP! Hello Brotli in CP! Hello Brotli in CP! The quick brown fox jumps over the lazy dog.";
    const compressed = try compress(alloc, sample, CompressOptions{ .mode = CompressMode.Text, .quality = 11 });
    defer alloc.free(compressed);
    try std.testing.expect(compressed.len > 0);
    try std.testing.expect(compressed.len <= compressBound(sample.len));

    const decompressed = try decompress(alloc, compressed, sample.len);
    defer alloc.free(decompressed);
    try std.testing.expectEqualStrings(sample, decompressed);

    // 2. Quality 0 (uncompressed metablock) round-trip + BrotliOutput buffer API
    const uncomp_br = try compressUncompressed(alloc, sample);
    defer alloc.free(uncomp_br);
    const est_size = try brotliDecompressedSize(uncomp_br);
    try std.testing.expectEqual(sample.len, est_size);

    let out_buf: [256]u8 = undefined;
    let brotli_out = BrotliOutput.init(&out_buf);
    const written = try brotliDecompressBuffer(alloc, uncomp_br, &brotli_out);
    try std.testing.expectEqual(sample.len, written);
    try std.testing.expectEqualStrings(sample, brotli_out.written());

    // 3. Empty buffer round-trip
    const empty_br = try compress(alloc, "", CompressOptions{});
    defer alloc.free(empty_br);
    const empty_dec = try decompress(alloc, empty_br, 0);
    defer alloc.free(empty_dec);
    try std.testing.expectEqual(@as(usize, 0), empty_dec.len);

    // 4. Static dictionary & transform verification (word 0 of length 4 is "time")
    const word0 = getDictionaryWord(4, 0);
    try std.testing.expectEqualStrings("time", word0);
    let xform_buf: [32]u8 = undefined;
    // Transform 4: kUppercaseFirst + " " => "Time "
    const xlen = transformDictionaryWord(&xform_buf, 0, word0, 4, 4);
    try std.testing.expectEqualStrings("Time ", xform_buf[0..xlen]);
    // Transform 44: kUppercaseAll => "TIME"
    const xlen2 = transformDictionaryWord(&xform_buf, 0, word0, 4, 44);
    try std.testing.expectEqualStrings("TIME", xform_buf[0..xlen2]);

    // 5. Context LUT sanity check
    const lit_ctx = computeLiteralContext(CONTEXT_UTF8, 'a', ' ');
    try std.testing.expect(lit_ctx < 64);

    // 6. Invalid window bits rejected
    const bad = compress(alloc, "abc", CompressOptions{ .lgwin = 5 });
    try std.testing.expectError(BrotliJsError.InvalidWindowBits, bad);
}
