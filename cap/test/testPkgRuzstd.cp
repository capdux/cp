// Comprehensive tests for packages/ruzstd (crates.io/ruzstd@0.9.1)
const std = @import("std");
import {
    ZSTD_MAGIC_NUMBER,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
    LiteralsSectionHeader,
    SymbolCompressionMode,
    SequencesHeader,
    llToCode,
    mlToCode,
    ofToCode,
    BitReader,
    BitReaderReversed,
    BitWriter,
    FseTable,
    FseDecoder,
    FseEncodeTable,
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    HuffmanTable,
    HuffmanEncodeTable,
    RingBuffer,
    DecodeBuffer,
    ZstdDictionary,
    FrequencyTable,
    trainRawDictionary,
    FrameHeader,
    isZstdFrame,
    isSkippableFrame,
    FrameDecoder,
    StreamingDecoder,
    decompressToVec,
    CompressionLevel,
    FrameCompressor,
    compressToVec,
    writeSkippableFrame,
    compress,
    decompress,
    writeNCount,
    validateFseTable,
    compressAdaptive,
    MatchFinderConfig,
    CoverParams,
    trainCoverContent,
    buildFormattedDictionary,
    compressWithDict,
    decompressWithDict,
    SeekableArchiveWriter,
    SeekableArchiveReader,
    verifyZstdStream,
    CircularWindowBuffer,
    BlockDecodingStrategy,
    IncrementalBlockDecoder,
    decodeWindowDescriptor,
    encodeWindowDescriptorExact,
    estimateDecompressedSize,
    countFrames,
    CompressionProfileKind,
    CompressionProfile,
    PipelineCompressor,
    compressWithProfile,
} from "../../packages/ruzstd/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) { return error.TestAssertionFailed; }
}

fn assertEqBytes(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT BYTES FAILED: actual.len={d} expected.len={d}\n", .{ actual.len, expected.len });
        return error.TestAssertionFailed;
    }
}

fn testBitIoAndHeaders(alloc: std.mem.Allocator): !void {
    // Forward BitReader + BitWriter
    let bw = BitWriter.init();
    defer bw.deinit(alloc);
    try bw.writeBits(alloc, 0b101, 3);
    try bw.writeBits(alloc, 0xAB, 8);
    try bw.writeBits(alloc, 0b11001, 5);
    try bw.finishAligned(alloc);

    let br = BitReader.init(bw.asSlice());
    try assertTrue((try br.getBits(3)) == 0b101);
    try assertTrue((try br.getBits(8)) == 0xAB);
    try assertTrue((try br.getBits(5)) == 0b11001);

    // Reverse BitReaderReversed + finishWithSentinel
    let rbw = BitWriter.init();
    defer rbw.deinit(alloc);
    try rbw.writeBits(alloc, 0b1010, 4);
    try rbw.writeBits(alloc, 0b110, 3);
    try rbw.finishWithSentinel(alloc);

    let rbr = try BitReaderReversed.init(rbw.asSlice());
    try assertTrue((try rbr.getBits(3)) == 0b110);
    try assertTrue((try rbr.getBits(4)) == 0b1010);
    try assertTrue(rbr.bitsRemaining() == 0);

    // BlockHeader round-trip
    const bh = BlockHeader { last_block: true, block_type: BlockType.compressed, content_size: 4096 };
    const enc = bh.encode();
    const decoder = try BlockHeader.parse(&enc);
    try assertTrue(decoder.last_block and decoder.block_type == BlockType.compressed and decoder.content_size == 4096);

    // Sequence code mappings
    try assertTrue(llToCode(0) == 0 and llToCode(15) == 15 and llToCode(16) == 16 and llToCode(64) == 25);
    try assertTrue(mlToCode(3) == 0 and mlToCode(34) == 31 and mlToCode(35) == 32);
    try assertTrue(ofToCode(1) == 0 and ofToCode(2) == 1 and ofToCode(8) == 3);
}

fn testFseAndHuff0RoundTrip(alloc: std.mem.Allocator): !void {
    // FSE encode -> decode round-trip with predefined LL distribution
    let fse_dec_tbl = FseTable.empty();
    defer fse_dec_tbl.deinit(alloc);
    try fse_dec_tbl.buildPredefinedLL(alloc);

    let fse_enc_tbl = FseEncodeTable.empty();
    defer fse_enc_tbl.deinit(alloc);
    try fse_enc_tbl.buildFromDistribution(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG);

    const syms: [6]u8 = [0, 3, 5, 1, 12, 2];
    let bw = BitWriter.init();
    defer bw.deinit(alloc);
    let st = fse_enc_tbl.initState(syms[5]);
    let idx: usize = 5;
    while (idx > 0) {
        idx -= 1;
        st = try fse_enc_tbl.encodeSymbol(alloc, st, syms[idx], &bw);
    }
    try fse_enc_tbl.flushState(alloc, st, &bw);
    try bw.finishWithSentinel(alloc);

    let br = try BitReaderReversed.init(bw.asSlice());
    let decoder = try FseDecoder.init(&fse_dec_tbl, &br);
    let i: usize = 0;
    while (i < 6) {
        const got = decoder.peekSymbol(&fse_dec_tbl);
        try assertTrue(got == syms[i]);
        if (i + 1 < 6) {
            try decoder.updateState(&fse_dec_tbl, &br);
        }
        i += 1;
    }

    // Huff0 encode -> decode round-trip (4 symbols: weights [2, 2, 2] -> last deduced as 2, max_bits=3)
    const partial_w: [3]u8 = [2, 2, 2];
    let huf_dec = HuffmanTable.empty();
    defer huf_dec.deinit(alloc);
    try huf_dec.buildFromWeights(alloc, &partial_w);
    try assertTrue(huf_dec.max_num_bits == 3 and huf_dec.num_symbols == 4);

    const full_w: [4]u8 = [2, 2, 2, 2];
    const huf_enc = try HuffmanEncodeTable.buildFromWeights(&full_w, 3);
    const sample_syms: [8]u8 = [0, 1, 2, 3, 3, 2, 1, 0];
    let encoded_huf = std.ArrayListUnmanaged(u8).empty;
    defer encoded_huf.deinit(alloc);
    try huf_enc.encodeSingleStream(alloc, &sample_syms, &encoded_huf);

    let decoded_huf = std.ArrayListUnmanaged(u8).empty;
    defer decoded_huf.deinit(alloc);
    try huf_dec.decodeSingleStream(alloc, encoded_huf.items, &decoded_huf);
    try assertEqBytes(decoded_huf.items, &sample_syms);
}

fn testCompressionAndDecompressionRoundTrips(alloc: std.mem.Allocator): !void {
    // 1. Empty input
    const c_empty = try compress(alloc, "");
    defer alloc.free(c_empty);
    try assertTrue(isZstdFrame(c_empty));
    const d_empty = try decompress(alloc, c_empty);
    defer alloc.free(d_empty);
    try assertEqBytes(d_empty, "");

    // 2. RLE input (all identical bytes -> 1-byte RLE block!)
    let rle_in = try alloc.alloc(u8, 4096);
    defer alloc.free(rle_in);
    @memset(rle_in, 'Z');
    const c_rle = try compress(alloc, rle_in);
    defer alloc.free(c_rle);
    try assertTrue(c_rle.len < 32); // massive compression via RLE block
    const d_rle = try decompress(alloc, c_rle);
    defer alloc.free(d_rle);
    try assertEqBytes(d_rle, rle_in);

    // 3. Repetitive text (triggers LZ77 compressed block with FSE sequences!)
    let text_buf = std.ArrayListUnmanaged(u8).empty;
    defer text_buf.deinit(alloc);
    let rep: usize = 0;
    while (rep < 80) {
        try text_buf.appendSlice(alloc, "The quick brown fox jumps over the lazy dog. Zstandard RFC 8878 compression! ");
        rep += 1;
    }
    const c_text = try compressToVec(alloc, text_buf.items, CompressionLevel.default_level);
    defer alloc.free(c_text);
    try assertTrue(c_text.len < text_buf.items.len / 4); // real LZ77 + FSE compression!
    const d_text = try decompress(alloc, c_text);
    defer alloc.free(d_text);
    try assertEqBytes(d_text, text_buf.items);

    // 4. Uncompressed level round-trip
    const short_msg = "Hello, ruzstd in pure CP!";
    const c_raw = try compressToVec(alloc, short_msg, CompressionLevel.uncompressed);
    defer alloc.free(c_raw);
    const d_raw = try decompress(alloc, c_raw);
    defer alloc.free(d_raw);
    try assertEqBytes(d_raw, short_msg);

    // 5. Skippable frame + standard frame concatenation + StreamingDecoder
    const skip = try writeSkippableFrame(alloc, 3, "custom-metadata");
    defer alloc.free(skip);
    try assertTrue(isSkippableFrame(skip));

    let concat = std.ArrayListUnmanaged(u8).empty;
    defer concat.deinit(alloc);
    try concat.appendSlice(alloc, skip);
    try concat.appendSlice(alloc, c_raw);
    try concat.appendSlice(alloc, c_text);

    let stream = StreamingDecoder.init(concat.items);
    defer stream.deinit(alloc);
    let streamed_out = std.ArrayListUnmanaged(u8).empty;
    defer streamed_out.deinit(alloc);
    let chunk: [64]u8 = undefined;
    while (true) {
        const n = try stream.read(alloc, &chunk);
        if (n == 0) { break; }
        try streamed_out.appendSlice(alloc, chunk[0..n]);
    }
    try assertTrue(streamed_out.items.len == short_msg.len + text_buf.items.len);
    try assertEqBytes(streamed_out.items[0..short_msg.len], short_msg);
    try assertEqBytes(streamed_out.items[short_msg.len..], text_buf.items);

    // 6. Checksum corruption detection
    let corrupted = try alloc.dupe(u8, c_text);
    defer alloc.free(corrupted);
    corrupted[corrupted.len - 1] ^= 0xFF;
    let bad_dec = FrameDecoder.init();
    defer bad_dec.deinit(alloc);
    let got_err = false;
    * = bad_dec.decodeFrame(alloc, corrupted) catch {
        got_err = true;
    };
    try assertTrue(got_err);
}

fn testRingBufferAndDictionary(alloc: std.mem.Allocator): !void {
    let rb = RingBuffer.init(1024);
    defer rb.deinit(alloc);
    try rb.pushBytes(alloc, "abc");
    // Overlapping repeat offset: offset=3, len=9 -> "abcabcabcabc"
    try rb.repeatOffset(alloc, 3, 9, "");
    try assertEqBytes(rb.asSlice(), "abcabcabcabc");

    const samples: [2][]const u8 = [
        "{\"type\":\"event\",\"status\":\"ok\",\"payload\":\"hello\"}",
        "{\"type\":\"event\",\"status\":\"err\",\"payload\":\"world\"}",
    ];
    const dict_bytes = try trainRawDictionary(alloc, &samples, 64, 16);
    defer alloc.free(dict_bytes);
    try assertTrue(dict_bytes.len > 0 and dict_bytes.len <= 64);

    let dict = try ZstdDictionary.parse(alloc, dict_bytes);
    defer dict.deinit(alloc);
    try assertTrue(!dict.is_formatted and dict.contentSlice().len == dict_bytes.len);

    let ft = FrequencyTable.empty();
    ft.addSample(samples[0]);
    try assertTrue(ft.distinctSymbols() > 10);
}

fn testAdvancedModules(alloc: std.mem.Allocator): !void {
    // 1. writeNCount -> FseTable.buildFromHeader -> validateFseTable round-trip
    let ncount_buf = std.ArrayListUnmanaged(u8).empty;
    defer ncount_buf.deinit(alloc);
    try writeNCount(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG, &ncount_buf);
    let parsed_fse = FseTable.empty();
    defer parsed_fse.deinit(alloc);
    * = try parsed_fse.buildFromHeader(alloc, ncount_buf.items, 35, 9);
    const vrep = validateFseTable(&parsed_fse);
    try assertTrue(vrep.valid and vrep.accuracy_log == PREDEFINED_LL_ACCURACY_LOG);

    // 2. Adaptive compressor + OptimalParser pipeline + FrameVerifier
    let payload = std.ArrayListUnmanaged(u8).empty;
    defer payload.deinit(alloc);
    let k: usize = 0;
    while (k < 60) {
        try payload.appendSlice(alloc, "record_id=12345 status=ACTIVE region=us-west-2 message=hello_zstd_pipeline\n");
        k += 1;
    }

    const c_adapt = try compressAdaptive(alloc, payload.items, MatchFinderConfig.balanced());
    defer alloc.free(c_adapt);
    try assertTrue(c_adapt.len < payload.items.len / 4);
    const d_adapt = try decompress(alloc, c_adapt);
    defer alloc.free(d_adapt);
    try assertEqBytes(d_adapt, payload.items);

    const c_best = try compressWithProfile(alloc, payload.items, CompressionProfileKind.best);
    defer alloc.free(c_best);
    try assertTrue(c_best.len < payload.items.len / 4);
    const d_best = try decompress(alloc, c_best);
    defer alloc.free(d_best);
    try assertEqBytes(d_best, payload.items);

    let v_stream = try verifyZstdStream(alloc, c_best);
    defer v_stream.deinit(alloc);
    try assertTrue(v_stream.valid and v_stream.frame_count == 1 and v_stream.checksum_verified);
    try assertTrue(v_stream.total_decompressed_bytes == payload.items.len);

    // 3. COVER dictionary training + formatted 0xEC30A437 dictionary + DictCompressor round-trip
    const corpus: [3][]const u8 = [
        "{\"service\":\"auth\",\"region\":\"us-east-1\",\"event\":\"login_success\",\"user\":\"alice\"}",
        "{\"service\":\"auth\",\"region\":\"us-east-1\",\"event\":\"login_success\",\"user\":\"bob\"}",
        "{\"service\":\"auth\",\"region\":\"us-east-1\",\"event\":\"token_refresh\",\"user\":\"carol\"}",
    ];
    const cover_raw = try trainCoverContent(alloc, &corpus, CoverParams.default(128));
    defer alloc.free(cover_raw);
    const fmt_dict = try buildFormattedDictionary(alloc, 0x12345, cover_raw);
    defer alloc.free(fmt_dict);

    let parsed_dict = try ZstdDictionary.parse(alloc, fmt_dict);
    defer parsed_dict.deinit(alloc);
    try assertTrue(parsed_dict.is_formatted and parsed_dict.dictId() == 0x12345);

    const dict_comp = try compressWithDict(alloc, corpus[0], fmt_dict);
    defer alloc.free(dict_comp);
    const dict_decomp = try decompressWithDict(alloc, dict_comp, fmt_dict);
    defer alloc.free(dict_decomp);
    try assertEqBytes(dict_decomp, corpus[0]);

    // 4. Seekable Archive Writer & Random-Access Reader
    let sw = SeekableArchiveWriter.init(1024, CompressionLevel.default_level, true);
    defer sw.deinit(alloc);
    try sw.write(alloc, payload.items);
    const archive = try sw.finish(alloc);
    defer alloc.free(archive);
    try assertTrue(sw.frameCount() >= 4);

    let sr = try SeekableArchiveReader.open(alloc, archive);
    defer sr.deinit(alloc);
    try assertTrue(sr.totalDecompressedSize() == payload.items.len);
    const slice_mid = try sr.readRange(alloc, 1000, 300);
    defer alloc.free(slice_mid);
    try assertEqBytes(slice_mid, payload.items[1000..1300]);

    // 5. CircularWindowBuffer + IncrementalBlockDecoder + WindowDescriptor + FrameCounts
    let cwb = try CircularWindowBuffer.init(alloc, 64);
    defer cwb.deinit(alloc);
    cwb.pushSlice("abcd");
    try cwb.copyMatch(4, 8);
    const snap = try cwb.snapshotRecent(alloc, 12);
    defer alloc.free(snap);
    try assertEqBytes(snap, "abcdabcdabcd");

    let inc = IncrementalBlockDecoder.init(c_best);
    defer inc.deinit(alloc);
    * = try inc.readHeader();
    const finished = try inc.decodeBlocks(alloc, BlockDecodingStrategy.all());
    try assertTrue(finished and inc.isDone());

    const wd = encodeWindowDescriptorExact(65536);
    try assertTrue(decodeWindowDescriptor(wd) >= 65536);

    const est = try estimateDecompressedSize(c_best);
    try assertTrue(est.? == payload.items.len);
    const fc = try countFrames(archive);
    try assertTrue(fc.standard_frames >= 4 and fc.skippable_frames == 1);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testBitIoAndHeaders(alloc);
    try testFseAndHuff0RoundTrip(alloc);
    try testCompressionAndDecompressionRoundTrips(alloc);
    try testRingBufferAndDictionary(alloc);
    try testAdvancedModules(alloc);
    std.debug.print("testPkgRuzstd: ALL PASSED\n", .{});
}
