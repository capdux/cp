// cap/test/testPkgLibflate.cp — Comprehensive tests for libflate package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    calcAdler32,
    calcCrc32,
    DeflateEncodeOptions,
    deflateCompress,
    deflateCompressWithOptions,
    deflateDecompress,
    Lz77WindowSize,
    windowSizeFromU16,
    windowSizeToU16,
    ZlibCompressionLevel,
    ZlibEncoder,
    ZlibDecoder,
    zlibCompress,
    zlibDecompress,
    Os,
    ExtraSubField,
    ExtraField,
    GzipHeaderBuilder,
    GzipEncodeOptions,
    GzipEncoder,
    GzipDecoder,
    gzipCompress,
    gzipDecompress,
    gzipDecompressMulti,
    NonBlockingDeflateDecoder,
    NonBlockingZlibDecoder,
    NonBlockingGzipDecoder,
} from "libflate";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("libflate: Adler-32 and CRC-32 checksum vectors", () => {
    expect(calcCrc32("abcde") == 0x8587D865).toBe(true);
    expect(calcAdler32("abcde") == 0x05C801F0).toBe(true);
    expect(calcCrc32("123456789") == 0xCBF43926).toBe(true);
    expect(calcAdler32("Wikipedia") == 0x11E60398).toBe(true);
});

test("libflate: DEFLATE roundtrip (raw stored, fixed Huffman, dynamic Huffman)", () => {
    const alloc = std.heap.page_allocator;
    const payload = "Hello World! Hello World! Hello World! libflate pure CP DEFLATE roundtrip 1234567890!";

    // 1. Dynamic Huffman (default)
    let fin_dyn = deflateCompress(alloc, payload);
    defer fin_dyn.deinit();
    expect(fin_dyn.isOk()).toBe(true);
    let out_dyn: std.ArrayListUnmanaged(u8) = .empty;
    defer out_dyn.deinit(alloc);
    expect(deflateDecompress(alloc, fin_dyn.asSlice(), &out_dyn).isOk()).toBe(true);
    expect(bytesEq(out_dyn.items, payload)).toBe(true);

    // 2. Fixed Huffman
    let fin_fix = deflateCompressWithOptions(alloc, payload, DeflateEncodeOptions.new().fixedHuffmanCodes());
    defer fin_fix.deinit();
    expect(fin_fix.isOk()).toBe(true);
    let out_fix: std.ArrayListUnmanaged(u8) = .empty;
    defer out_fix.deinit(alloc);
    expect(deflateDecompress(alloc, fin_fix.asSlice(), &out_fix).isOk()).toBe(true);
    expect(bytesEq(out_fix.items, payload)).toBe(true);

    // 3. No compression (stored block)
    let fin_raw = deflateCompressWithOptions(alloc, payload, DeflateEncodeOptions.new().noCompression());
    defer fin_raw.deinit();
    expect(fin_raw.isOk()).toBe(true);
    let out_raw: std.ArrayListUnmanaged(u8) = .empty;
    defer out_raw.deinit(alloc);
    expect(deflateDecompress(alloc, fin_raw.asSlice(), &out_raw).isOk()).toBe(true);
    expect(bytesEq(out_raw.items, payload)).toBe(true);
});

test("libflate: ZLIB encode/decode, header inspection, and canonical vector", () => {
    const alloc = std.heap.page_allocator;
    expect(windowSizeToU16(windowSizeFromU16(15000)) == 16384).toBe(true);
    expect(windowSizeToU16(windowSizeFromU16(16385)) == 32768).toBe(true);

    const payload = "Hello World! ZLIB compression and Adler-32 checksum verification!";
    let fin = zlibCompress(alloc, payload);
    defer fin.deinit();
    expect(fin.isOk()).toBe(true);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    defer out.deinit(alloc);
    expect(zlibDecompress(alloc, fin.asSlice(), &out).isOk()).toBe(true);
    expect(bytesEq(out.items, payload)).toBe(true);

    // Upstream canonical ZLIB vector for "Hello World!"
    const vec: [20]u8 = [120, 156, 243, 72, 205, 201, 201, 87, 8, 207, 47, 202, 73, 81, 4, 0, 28, 73, 4, 62];
    const dec_res = ZlibDecoder.new(alloc, vec[0..20]);
    expect(dec_res.isOk()).toBe(true);
    let zdec = dec_res.decoder;
    defer zdec.deinit();
    expect(@intFromEnum(zdec.getHeader().compressionLevel()) == @intFromEnum(ZlibCompressionLevel.Default)).toBe(true);
    expect(@intFromEnum(zdec.getHeader().windowSize()) == @intFromEnum(Lz77WindowSize.KB32)).toBe(true);
    let vec_out: std.ArrayListUnmanaged(u8) = .empty;
    defer vec_out.deinit(alloc);
    expect(zdec.readToEnd(alloc, &vec_out).isOk()).toBe(true);
    expect(bytesEq(vec_out.items, "Hello World!")).toBe(true);
});

test("libflate: GZIP header builder (FEXTRA, FNAME, FCOMMENT, FHCRC) & MultiDecoder", () => {
    const alloc = std.heap.page_allocator;

    let hb = GzipHeaderBuilder.new(alloc);
    defer hb.deinit();
    hb.modificationTime(123456);
    hb.os(Os.ntfs());
    hb.text();
    hb.verify();
    hb.filename("hello.txt");
    hb.comment("libflate pure-CP test");
    let ef = ExtraField.new();
    const sf_id: [2]u8 = [0x41, 0x42];
    ef.push(alloc, ExtraSubField.new(alloc, sf_id, "xyz"));
    hb.extraField(ef);

    let opts = GzipEncodeOptions.new(alloc);
    defer opts.deinit();
    opts.setHeader(hb.finish());

    let enc = GzipEncoder.withOptions(alloc, &opts);
    defer enc.deinit();
    expect(enc.writeAll("Hello GZIP World!").isOk()).toBe(true);
    let fin1 = enc.finish();
    defer fin1.deinit();
    expect(fin1.isOk()).toBe(true);

    const gres = GzipDecoder.new(alloc, fin1.asSlice());
    expect(gres.isOk()).toBe(true);
    let gdec = gres.decoder;
    defer gdec.deinit();
    expect(gdec.getHeader().getModificationTime() == 123456).toBe(true);
    expect(gdec.getHeader().getOs().eql(Os.ntfs())).toBe(true);
    expect(gdec.getHeader().isText()).toBe(true);
    expect(gdec.getHeader().isVerified()).toBe(true);
    if (fn_val := gdec.getHeader().getFilename()) {
        expect(bytesEq(fn_val, "hello.txt")).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    let out1: std.ArrayListUnmanaged(u8) = .empty;
    defer out1.deinit(alloc);
    expect(gdec.readToEnd(&out1).isOk()).toBe(true);
    expect(bytesEq(out1.items, "Hello GZIP World!")).toBe(true);

    // Multi-member GZIP concatenation
    let fin2 = gzipCompress(alloc, " Second Member!");
    defer fin2.deinit();
    expect(fin2.isOk()).toBe(true);

    let combined: std.ArrayListUnmanaged(u8) = .empty;
    defer combined.deinit(alloc);
    combined.appendSlice(alloc, fin1.asSlice()) catch @panic("oom");
    combined.appendSlice(alloc, fin2.asSlice()) catch @panic("oom");

    let multi_out: std.ArrayListUnmanaged(u8) = .empty;
    defer multi_out.deinit(alloc);
    expect(gzipDecompressMulti(alloc, combined.items, &multi_out).isOk()).toBe(true);
    expect(bytesEq(multi_out.items, "Hello GZIP World! Second Member!")).toBe(true);
});

test("libflate: non-blocking transactional DEFLATE/ZLIB/GZIP byte-by-byte feeding", () => {
    const alloc = std.heap.page_allocator;
    const msg = "Incremental non-blocking streaming test for DEFLATE, ZLIB, and GZIP!";

    // Non-blocking ZLIB fed 1 byte at a time
    let zfin = zlibCompress(alloc, msg);
    defer zfin.deinit();
    const zbytes = zfin.asSlice();

    let nb_z = NonBlockingZlibDecoder.new(alloc);
    defer nb_z.deinit();
    let z_out: std.ArrayListUnmanaged(u8) = .empty;
    defer z_out.deinit(alloc);
    let tmp: [64]u8 = [0; 64];

    let idx: usize = 0;
    while (idx < zbytes.len) {
        nb_z.feed(zbytes[idx .. idx + 1]);
        idx += 1;
        while (true) {
            const rr = nb_z.read(tmp[0..64]);
            if (rr.isErr()) {
                expect(rr.err.isWouldBlock()).toBe(true);
                break;
            }
            if (rr.n == 0) break;
            z_out.appendSlice(alloc, tmp[0..rr.n]) catch @panic("oom");
        }
    }
    nb_z.setEof();
    while (true) {
        const rr = nb_z.read(tmp[0..64]);
        expect(rr.isOk()).toBe(true);
        if (rr.n == 0) break;
        z_out.appendSlice(alloc, tmp[0..rr.n]) catch @panic("oom");
    }
    expect(bytesEq(z_out.items, msg)).toBe(true);

    // Non-blocking GZIP fed in 3-byte chunks
    let gfin = gzipCompress(alloc, msg);
    defer gfin.deinit();
    const gbytes = gfin.asSlice();

    let nb_g = NonBlockingGzipDecoder.new(alloc);
    defer nb_g.deinit();
    let g_out: std.ArrayListUnmanaged(u8) = .empty;
    defer g_out.deinit(alloc);

    let gidx: usize = 0;
    while (gidx < gbytes.len) {
        const end = if (gidx + 3 < gbytes.len) gidx + 3 else gbytes.len;
        nb_g.feed(gbytes[gidx..end]);
        gidx = end;
        while (true) {
            const rr = nb_g.read(tmp[0..64]);
            if (rr.isErr()) {
                expect(rr.err.isWouldBlock()).toBe(true);
                break;
            }
            if (rr.n == 0) break;
            g_out.appendSlice(alloc, tmp[0..rr.n]) catch @panic("oom");
        }
    }
    nb_g.setEof();
    while (true) {
        const rr = nb_g.read(tmp[0..64]);
        expect(rr.isOk()).toBe(true);
        if (rr.n == 0) break;
        g_out.appendSlice(alloc, tmp[0..rr.n]) catch @panic("oom");
    }
    expect(bytesEq(g_out.items, msg)).toBe(true);

    // Non-blocking DEFLATE fromSlice
    let dfin = deflateCompress(alloc, msg);
    defer dfin.deinit();
    let nb_d = NonBlockingDeflateDecoder.fromSlice(alloc, dfin.asSlice());
    defer nb_d.deinit();
    let d_out: std.ArrayListUnmanaged(u8) = .empty;
    defer d_out.deinit(alloc);
    while (true) {
        const rr = nb_d.read(tmp[0..64]);
        expect(rr.isOk()).toBe(true);
        if (rr.n == 0) break;
        d_out.appendSlice(alloc, tmp[0..rr.n]) catch @panic("oom");
    }
    expect(bytesEq(d_out.items, msg)).toBe(true);
});
