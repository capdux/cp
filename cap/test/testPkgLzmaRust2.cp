// cap/test/testPkgLzmaRust2.cp — Comprehensive end-to-end tests for lzma-rust2 package
import {
    CheckType,
    crc32,
    crc64,
    LzmaProps,
    decodeLzma2DictSize,
    encodeLzma2DictSize,
    LzmaOptions,
    Lzma2Options,
    EncodeMode,
    MatchFinderMode,
    encodeLzmaAlloc,
    decodeLzmaAlloc,
    encodeLzma2Alloc,
    decodeLzma2Alloc,
    encodeLzma2MtAlloc,
    decodeLzma2MtAlloc,
    encodeMicroLzmaAlloc,
    DeltaCoder,
    deltaEncodeAlloc,
    deltaDecodeAlloc,
    BcjKind,
    bcjEncodeAlloc,
    bcjDecodeAlloc,
    bcj2EncodeAlloc,
    bcj2DecodeAlloc,
    WorkPoolConfig,
    WorkPool,
    LzipOptions,
    encodeLzipAlloc,
    decodeLzipAlloc,
    verifyLzipIntegrity,
    XzOptions,
    FilterConfig,
    encodeXzAlloc,
    decodeXzAlloc,
    verifyXzIntegrity,
} from "lzma-rust2";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn makeTestPayload(allocator: std.mem.Allocator, len: usize): ![]u8 {
    let out = try allocator.alloc(u8, len);
    const phrase = "The quick brown fox jumps over the lazy dog! LZMA-RUST2 CP 0123456789\n";
    let i: usize = 0;
    while (i < len) {
        if ((i / 256) % 3 == 2) {
            // Pseudo-random incompressible section
            const x: u32 = @truncate((i *% 2654435761) >> 16);
            out[i] = @truncate(x ^ (x >> 8));
        } else {
            out[i] = phrase[i % phrase.len];
        }
        i += 1;
    }
    return out;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. CRC32 / CRC64 / LzmaProps / LZMA2 dict-size codecs
    {
        assertTrue(crc32("123456789") == 0xCBF43926);
        assertTrue(crc64("123456789") == 0x995DC9BBDF1939FA);
        const props = try LzmaProps.fromByte(0x5D);
        assertTrue(props.lc == 3 and props.lp == 0 and props.pb == 2);
        assertTrue((try props.toByte()) == 0x5D);
        const dp = encodeLzma2DictSize(65536);
        assertTrue((try decodeLzma2DictSize(dp)) == 65536);
    }

    const payload = try makeTestPayload(alloc, 4096);
    defer alloc.free(payload);

    // 2. LZMA1 roundtrip (Fast + HC4 preset 1 & Normal + BT4 preset 6)
    {
        let opts_fast = LzmaOptions.withPreset(1);
        opts_fast.dict_size = 65536;
        const comp_fast = try encodeLzmaAlloc(alloc, payload, opts_fast);
        defer alloc.free(comp_fast);
        assertTrue(comp_fast.len < payload.len);
        const dec_fast = try decodeLzmaAlloc(alloc, comp_fast);
        defer alloc.free(dec_fast);
        assertTrue(std.mem.eql(u8, dec_fast, payload));

        let opts_norm = LzmaOptions.withPreset(6);
        opts_norm.dict_size = 65536;
        const comp_norm = try encodeLzmaAlloc(alloc, payload, opts_norm);
        defer alloc.free(comp_norm);
        assertTrue(comp_norm.len < payload.len);
        const dec_norm = try decodeLzmaAlloc(alloc, comp_norm);
        defer alloc.free(dec_norm);
        assertTrue(std.mem.eql(u8, dec_norm, payload));
    }

    // 3. LZMA2 single-stream & MT roundtrip + MicroLZMA
    {
        let opts = LzmaOptions.withPreset(3);
        opts.dict_size = 65536;
        const lz2_opts = Lzma2Options { lzma_options: opts, chunk_size: null };
        const comp2 = try encodeLzma2Alloc(alloc, payload, lz2_opts);
        defer alloc.free(comp2);
        assertTrue(comp2.len < payload.len);
        const dec2 = try decodeLzma2Alloc(alloc, comp2, opts.dict_size);
        defer alloc.free(dec2);
        assertTrue(std.mem.eql(u8, dec2, payload));

        const lz2_mt_opts = Lzma2Options { lzma_options: opts, chunk_size: 2048 };
        const comp2_mt = try encodeLzma2MtAlloc(alloc, payload, lz2_mt_opts, 2);
        defer alloc.free(comp2_mt);
        const dec2_mt = try decodeLzma2MtAlloc(alloc, comp2_mt, opts.dict_size, null, 2);
        defer alloc.free(dec2_mt);
        assertTrue(std.mem.eql(u8, dec2_mt, payload));

        const micro = try encodeMicroLzmaAlloc(alloc, payload, opts);
        defer alloc.free(micro);
        assertTrue(micro.len > 5 and micro.len < payload.len);
    }

    // 4. Delta filter + all 8 BCJ architectures + BCJ2 4-stream roundtrip
    {
        const d_enc = try deltaEncodeAlloc(alloc, payload, 4);
        defer alloc.free(d_enc);
        const d_dec = try deltaDecodeAlloc(alloc, d_enc, 4);
        defer alloc.free(d_dec);
        assertTrue(std.mem.eql(u8, d_dec, payload));

        const archs: [8]BcjKind = [
            BcjKind.X86,
            BcjKind.Arm,
            BcjKind.ArmThumb,
            BcjKind.Arm64,
            BcjKind.Ia64,
            BcjKind.PowerPc,
            BcjKind.Sparc,
            BcjKind.RiscV,
        ];
        const sample_code: [64]u8 = [
            0xE8, 0x10, 0x00, 0x00, 0x00, 0xE9, 0x20, 0x00,
            0x00, 0x00, 0x90, 0x90, 0x0F, 0x85, 0x30, 0x00,
            0x00, 0x00, 0x00, 0x00, 0xEB, 0x00, 0x00, 0x00,
            0x94, 0x00, 0x00, 0x04, 0x48, 0x00, 0x00, 0x11,
            0x40, 0x00, 0x00, 0x08, 0x6F, 0x00, 0x00, 0x00,
            0x55, 0x48, 0x89, 0xE5, 0xE8, 0xFF, 0xFF, 0xFF,
            0xFF, 0xC3, 0x90, 0x90, 0x00, 0x01, 0x02, 0x03,
            0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B,
        ];
        for (arch of archs) {
            const benc = try bcjEncodeAlloc(alloc, arch, 0, sample_code[0..]);
            defer alloc.free(benc);
            const bdec = try bcjDecodeAlloc(alloc, arch, 0, benc);
            defer alloc.free(bdec);
            assertTrue(std.mem.eql(u8, bdec, sample_code[0..]));
        }

        let streams = try bcj2EncodeAlloc(alloc, sample_code[0..]);
        defer streams.deinit();
        const bcj2_out = try bcj2DecodeAlloc(
            alloc,
            streams.asSlices(),
            sample_code.len,
        );
        defer alloc.free(bcj2_out);
        assertTrue(std.mem.eql(u8, bcj2_out, sample_code[0..]));
    }

    // 5. LZIP container roundtrip & integrity check
    {
        let lz_opts = LzipOptions.withPreset(3);
        lz_opts.lzma_options.dict_size = 65536;
        const lzip_bytes = try encodeLzipAlloc(alloc, payload, lz_opts);
        defer alloc.free(lzip_bytes);
        assertTrue(try verifyLzipIntegrity(alloc, lzip_bytes));
        const lzip_dec = try decodeLzipAlloc(alloc, lzip_bytes);
        defer alloc.free(lzip_dec);
        assertTrue(std.mem.eql(u8, lzip_dec, payload));
    }

    // 6. XZ container roundtrip (CRC64, CRC32, SHA256, and Delta+LZMA2 filter chain)
    {
        let xz_opts = XzOptions.withPreset(3);
        xz_opts.lzma_options.dict_size = 65536;
        xz_opts.check_type = CheckType.Crc64;
        const xz_crc64 = try encodeXzAlloc(alloc, payload, xz_opts);
        defer alloc.free(xz_crc64);
        assertTrue(try verifyXzIntegrity(alloc, xz_crc64));
        const dec_crc64 = try decodeXzAlloc(alloc, xz_crc64);
        defer alloc.free(dec_crc64);
        assertTrue(std.mem.eql(u8, dec_crc64, payload));

        let xz_sha = XzOptions.withPreset(2);
        xz_sha.lzma_options.dict_size = 65536;
        xz_sha.check_type = CheckType.Sha256;
        const xz_sha_bytes = try encodeXzAlloc(alloc, payload, xz_sha);
        defer alloc.free(xz_sha_bytes);
        const dec_sha = try decodeXzAlloc(alloc, xz_sha_bytes);
        defer alloc.free(dec_sha);
        assertTrue(std.mem.eql(u8, dec_sha, payload));

        // Delta + LZMA2 filter chain in XZ
        let xz_delta = XzOptions.withPreset(2);
        xz_delta.lzma_options.dict_size = 65536;
        xz_delta.check_type = CheckType.Crc32;
        try xz_delta.appendPreFilter(FilterConfig.delta(4));
        const xz_d_bytes = try encodeXzAlloc(alloc, payload, xz_delta);
        defer alloc.free(xz_d_bytes);
        const dec_d = try decodeXzAlloc(alloc, xz_d_bytes);
        defer alloc.free(dec_d);
        assertTrue(std.mem.eql(u8, dec_d, payload));
    }

    // 7. WorkPool ordering smoke test
    {
        let pool = try WorkPool.init(alloc, WorkPoolConfig.init(4, 8));
        defer pool.deinit();
        const s0 = (try pool.submit("block0")) orelse @panic("submit s0");
        const s1 = (try pool.submit("block1")) orelse @panic("submit s1");
        try pool.completeWork(s1, "out1", 6, 4, 0);
        try pool.completeWork(s0, "out0", 6, 4, 0);
        let r0 = (try pool.tryGetResult()) orelse @panic("missing r0");
        defer r0.deinit();
        let r1 = (try pool.tryGetResult()) orelse @panic("missing r1");
        defer r1.deinit();
        assertTrue(std.mem.eql(u8, r0.data, "out0"));
        assertTrue(std.mem.eql(u8, r1.data, "out1"));
    }

    std.debug.print("PASS testPkgLzmaRust2\n", .{});
}
