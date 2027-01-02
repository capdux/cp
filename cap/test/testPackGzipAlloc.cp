// cap/test/testPackGzipAlloc.cp
// Strict-RAII & Zero-Leak Allocator-Injectable Gzip/Zlib Inflate Verification Suite
// Covers:
//   1. inflateAlloc / inflateAllocWithLimit (empty, Stored, Deflate LZ77/RLE, 128KB large payload)
//   2. gunzipAlloc / gunzipAllocWithLimit (single member, multi-member concat, FEXTRA/FNAME/FCOMMENT/FHCRC)
//   3. max_out exact boundary & limit exceeded interception (single & multi-member)
//   4. Malformed input error paths (truncated, bad header, bad checksum, bad ISIZE, corrupted 2nd member)
//   5. Deterministic 0-byte leak verification via std.heap.DebugAllocator (same leak engine as std.testing.allocator)

import std from "std";
import { test, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import {
    gzip,
    deflate,
    deflateRaw,
    inflateAlloc,
    inflateAllocWithLimit,
    gunzipAlloc,
    gunzipAllocWithLimit,
    GzipError,
    GzipHeader,
    Crc32,
    GZIP_FEXTRA,
    GZIP_FNAME,
    GZIP_FCOMMENT,
    GZIP_FHCRC,
} from "cap:pack";

fn buildLargePayload(alloc: std.mem.Allocator, total_len: usize): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    let seed: u32 = 0x12345678;
    let i: usize = 0;
    while (i < total_len) : (i += 1) {
        const block_idx: usize = i / 256;
        if ((block_idx % 3) == 0) {
            // Highly compressible RLE run (dist == 1)
            out.appendByte('A' + ((block_idx % 26) as u8)) catch unreachable;
        } else if ((block_idx % 3) == 1) {
            // Repeating 20-byte pattern (dist >= 16 SIMD path)
            const pat = "0123456789abcdefghij";
            out.appendByte(pat[i % pat.len]) catch unreachable;
        } else {
            // Pseudo-random incompressible bytes
            seed = seed *% 1664525 +% 1013904223;
            out.appendByte(((seed >> 24) & 0xFF) as u8) catch unreachable;
        }
    }
    return out;
}

fn buildOptionalHeaderGzip(alloc: std.mem.Allocator, payload: []const u8): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    const flags: u8 = GZIP_FEXTRA | GZIP_FNAME | GZIP_FCOMMENT | GZIP_FHCRC;
    const hdr = GzipHeader{ flags: flags, mtime: 1700000000, xfl: 0, os: 3 };
    let hbuf: [10]u8 = [0; 10];
    * = hdr.write(hbuf[0..10]);
    out.appendSlice(hbuf[0..10]) catch unreachable;

    // FEXTRA: xlen=4, data="CP01"
    const extra: [6]u8 = [4, 0, 'C', 'P', '0', '1'];
    out.appendSlice(extra[0..6]) catch unreachable;

    // FNAME: "demo.txt\0"
    out.appendSlice("demo.txt") catch unreachable;
    out.appendByte(0) catch unreachable;

    // FCOMMENT: "strict-raii\0"
    out.appendSlice("strict-raii") catch unreachable;
    out.appendByte(0) catch unreachable;

    // FHCRC: low 16 bits of CRC32 of header bytes so far
    const hcrc: u16 = (Crc32.checksum(out.asSlice()) & 0xFFFF) as u16;
    out.appendByte((hcrc & 0xFF) as u8) catch unreachable;
    out.appendByte(((hcrc >> 8) & 0xFF) as u8) catch unreachable;

    // Raw deflate body
    const raw_def = deflateRaw(payload, 6);
    out.appendSlice(raw_def) catch unreachable;

    // 8-byte trailer
    let tbuf: [8]u8 = [0; 8];
    const crc = Crc32.checksum(payload);
    const isz: u32 = (payload.len & 0xFFFFFFFF) as u32;
    * = GzipHeader.writeTrailer(tbuf[0..8], crc, isz);
    out.appendSlice(tbuf[0..8]) catch unreachable;

    return out;
}

pub fn main()! {
    test("1. inflateAlloc: empty, short, Stored (level 0), Deflate RLE/SIMD & 0-byte leak", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            const z_empty = deflate("", 6);
            let out_empty = inflateAlloc(alloc, z_empty) catch unreachable;
            expect_eq(out_empty.length(), 0);

            const sample = "hello hello hello hello world! AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
            const z_stored = deflate(sample, 0);
            let out_stored = inflateAlloc(alloc, z_stored) catch unreachable;
            expect_eq(std.mem.eql(u8, out_stored.asSlice(), sample), true);

            const z_def = deflate(sample, 6);
            let out_def = inflateAlloc(alloc, z_def) catch unreachable;
            expect_eq(std.mem.eql(u8, out_def.asSlice(), sample), true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. inflateAllocWithLimit: 128KB payload, exact max_out boundary & limit interception (0B leak)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            let big = buildLargePayload(alloc, 128 * 1024);
            const z_big = deflate(big.asSlice(), 6);

            // Exact boundary must succeed
            let out_ok = inflateAllocWithLimit(alloc, z_big, big.length()) catch unreachable;
            expect_eq(out_ok.length(), big.length());
            expect_eq(std.mem.eql(u8, out_ok.asSlice(), big.asSlice()), true);

            // 1 byte below must fail with OutputLimitExceeded and leak 0 bytes
            let hit_limit: bool = false;
            const guard_limit = inflateAllocWithLimit(alloc, z_big, big.length() - 1) catch |e| {
                hit_limit = (e == GzipError.OutputLimitExceeded);
                OwnedBytes.init(alloc)
            };
            expect_eq(guard_limit.length(), 0);
            expect_eq(hit_limit, true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. inflateAlloc: malformed input error paths release memory cleanly (0B leak)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            // Truncated input
            let got_trunc: bool = false;
            const g_trunc = inflateAlloc(alloc, "abc") catch |e| {
                got_trunc = (e == GzipError.TruncatedInput);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_trunc.length(), 0);
            expect_eq(got_trunc, true);

            // Bad Zlib header
            const bad_hdr: [8]u8 = [0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06];
            let got_bad_hdr: bool = false;
            const g_bad_hdr = inflateAlloc(alloc, bad_hdr[0..]) catch |e| {
                got_bad_hdr = (e == GzipError.BadZlibHeader);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_bad_hdr.length(), 0);
            expect_eq(got_bad_hdr, true);

            // Corrupted Adler-32 checksum after valid decompression (ensures out is freed on error)
            const sample = "checksum-verify-zero-leak-payload-0123456789";
            const z_valid = deflate(sample, 6);
            let z_bad = OwnedBytes.fromSlice(alloc, z_valid) catch unreachable;
            z_bad.buf[z_bad.len - 1] ^= 0xFF;
            let got_bad_crc: bool = false;
            const g_bad_crc = inflateAlloc(alloc, z_bad.asSlice()) catch |e| {
                got_bad_crc = (e == GzipError.BadChecksum);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_bad_crc.length(), 0);
            expect_eq(got_bad_crc, true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. gunzipAlloc: single member, 128KB payload & FEXTRA/FNAME/FCOMMENT/FHCRC headers (0B leak)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            const g_empty = gzip("", 6);
            let out_empty = gunzipAlloc(alloc, g_empty) catch unreachable;
            expect_eq(out_empty.length(), 0);

            const sample = "Gzip single-member payload with Stored & Deflate verification!";
            const g_stored = gzip(sample, 0);
            let out_stored = gunzipAlloc(alloc, g_stored) catch unreachable;
            expect_eq(std.mem.eql(u8, out_stored.asSlice(), sample), true);

            let big = buildLargePayload(alloc, 128 * 1024);
            const g_big = gzip(big.asSlice(), 6);
            let out_big = gunzipAlloc(alloc, g_big) catch unreachable;
            expect_eq(out_big.length(), big.length());
            expect_eq(std.mem.eql(u8, out_big.asSlice(), big.asSlice()), true);

            let g_opt = buildOptionalHeaderGzip(alloc, sample);
            let out_opt = gunzipAlloc(alloc, g_opt.asSlice()) catch unreachable;
            expect_eq(std.mem.eql(u8, out_opt.asSlice(), sample), true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. gunzipAlloc & gunzipAllocWithLimit: multi-member concat & cumulative max_out (0B leak)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            const m1_txt = "Member-1: header chunk! ";
            const m2_txt = "";
            let m3_big = buildLargePayload(alloc, 16 * 1024);

            const g1 = gzip(m1_txt, 6);
            const g2 = gzip(m2_txt, 6);
            const g3 = gzip(m3_big.asSlice(), 6);

            let concat = OwnedBytes.init(alloc);
            concat.appendSlice(g1) catch unreachable;
            concat.appendSlice(g2) catch unreachable;
            concat.appendSlice(g3) catch unreachable;

            let expected = OwnedBytes.init(alloc);
            expected.appendSlice(m1_txt) catch unreachable;
            expected.appendSlice(m2_txt) catch unreachable;
            expected.appendSlice(m3_big.asSlice()) catch unreachable;

            let out = gunzipAlloc(alloc, concat.asSlice()) catch unreachable;
            expect_eq(out.length(), expected.length());
            expect_eq(std.mem.eql(u8, out.asSlice(), expected.asSlice()), true);

            // Exact cumulative limit succeeds
            let out_exact = gunzipAllocWithLimit(alloc, concat.asSlice(), expected.length()) catch unreachable;
            expect_eq(out_exact.length(), expected.length());

            // Cumulative limit exceeded during member 3 must fail with 0B leak
            let hit_limit: bool = false;
            const g_limit = gunzipAllocWithLimit(alloc, concat.asSlice(), m1_txt.len + 100) catch |e| {
                hit_limit = (e == GzipError.OutputLimitExceeded);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_limit.length(), 0);
            expect_eq(hit_limit, true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. gunzipAlloc: malformed inputs & corrupted 2nd member unwind with 0B leak", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .{};
        const alloc = gpa.allocator();

        {
            // Truncated
            let got_trunc: bool = false;
            const g_trunc = gunzipAlloc(alloc, "short") catch |e| {
                got_trunc = (e == GzipError.TruncatedInput);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_trunc.length(), 0);
            expect_eq(got_trunc, true);

            // Invalid magic
            let bad_magic: [20]u8 = [0; 20];
            let got_magic: bool = false;
            const g_magic = gunzipAlloc(alloc, bad_magic[0..]) catch |e| {
                got_magic = (e == GzipError.InvalidHeader);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_magic.length(), 0);
            expect_eq(got_magic, true);

            // Corrupted CRC32
            const g1 = gzip("valid-member-1-payload-for-leak-test", 6);
            let bad_crc = OwnedBytes.fromSlice(alloc, g1) catch unreachable;
            bad_crc.buf[bad_crc.len - 8] ^= 0x55;
            let got_crc: bool = false;
            const g_crc = gunzipAlloc(alloc, bad_crc.asSlice()) catch |e| {
                got_crc = (e == GzipError.BadChecksum);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_crc.length(), 0);
            expect_eq(got_crc, true);

            // Corrupted ISIZE
            let bad_isize = OwnedBytes.fromSlice(alloc, g1) catch unreachable;
            bad_isize.buf[bad_isize.len - 1] ^= 0x01;
            let got_isize: bool = false;
            const g_isize = gunzipAlloc(alloc, bad_isize.asSlice()) catch |e| {
                got_isize = (e == GzipError.BadIsize);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_isize.length(), 0);
            expect_eq(got_isize, true);

            // Valid 1st member + corrupted 2nd member -> 1st member bytes in OwnedBytes must be freed cleanly
            const g2 = gzip("second-member-will-be-corrupted", 6);
            let concat_bad = OwnedBytes.init(alloc);
            concat_bad.appendSlice(g1) catch unreachable;
            concat_bad.appendSlice(g2) catch unreachable;
            concat_bad.buf[concat_bad.len - 6] ^= 0xAA; // corrupt 2nd member CRC32
            let got_m2_err: bool = false;
            const g_m2 = gunzipAlloc(alloc, concat_bad.asSlice()) catch |e| {
                got_m2_err = (e == GzipError.BadChecksum);
                OwnedBytes.init(alloc)
            };
            expect_eq(g_m2.length(), 0);
            expect_eq(got_m2_err, true);
        }

        expect_eq(gpa.deinit() == .ok, true);
    });
}
