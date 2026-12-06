// Integration tests for @cap/oxipng — native Rust oxipng C-ABI + cap:task multi-threaded plugin

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    optimize,
    DEFAULT_LEVEL,
    oxipngPlugin,
} from "@cap/oxipng";
import { src } from "cap:task";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

fn crc32Update(crc_in: u32, data: []const u8): u32 {
    let crc = crc_in;
    for (b of data) {
        crc ^= @as(u32, b);
        let bit: usize = 0;
        while (bit < 8) : (bit += 1) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc = crc >> 1;
            }
        }
    }
    return crc;
}

fn adler32(data: []const u8): u32 {
    let a: u32 = 1;
    let b: u32 = 0;
    for (byte of data) {
        a = (a + @as(u32, byte)) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

fn appendU32Be(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, val: u32): void! {
    const bytes: [4]u8 = [
        @truncate((val >> 24) & 0xFF),
        @truncate((val >> 16) & 0xFF),
        @truncate((val >> 8) & 0xFF),
        @truncate(val & 0xFF),
    ];
    buf.appendSlice(alloc, bytes[0..])?;
}

fn appendChunk(
    buf: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
    chunk_type: []const u8,
    data: []const u8,
): void! {
    appendU32Be(buf, alloc, @intCast(data.len))?;
    buf.appendSlice(alloc, chunk_type)?;
    buf.appendSlice(alloc, data)?;
    let crc = crc32Update(0xFFFFFFFF, chunk_type);
    crc = crc32Update(crc, data) ^ 0xFFFFFFFF;
    appendU32Be(buf, alloc, crc)?;
}

/// Build a valid uncompressed 16x16 RGB PNG in memory (~840 bytes).
fn makeUncompressedPng(alloc: std.mem.Allocator): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    // PNG signature
    const sig: [8]u8 = [0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A];
    out.appendSlice(alloc, sig[0..])?;

    // IHDR: 16x16, 8-bit RGB (color_type=2)
    const ihdr: [13]u8 = [
        0, 0, 0, 16,
        0, 0, 0, 16,
        8, 2, 0, 0, 0,
    ];
    appendChunk(&out, alloc, "IHDR", ihdr[0..])?;

    // Raw scanlines: 16 rows * (1 filter byte + 16 * 3 RGB bytes) = 784 bytes
    const raw_len: usize = 16 * (1 + 16 * 3);
    let raw = alloc.alloc(u8, raw_len)?;
    defer alloc.free(raw);
    let y: usize = 0;
    while (y < 16) : (y += 1) {
        const row_off = y * 49;
        raw[row_off] = 0; // filter None
        let x: usize = 0;
        while (x < 16) : (x += 1) {
            raw[row_off + 1 + x * 3 + 0] = 0x33;
            raw[row_off + 1 + x * 3 + 1] = 0x66;
            raw[row_off + 1 + x * 3 + 2] = 0xFF;
        }
    }

    // Zlib stream with uncompressed DEFLATE stored block
    let zlib: std.ArrayList(u8) = .empty;
    defer zlib.deinit(alloc);
    const zlib_hdr: [2]u8 = [0x78, 0x01];
    zlib.appendSlice(alloc, zlib_hdr[0..])?;
    const len_u16: u16 = @intCast(raw_len);
    const nlen_u16: u16 = ~len_u16;
    const block_hdr: [5]u8 = [
        0x01,
        @truncate(len_u16 & 0xFF),
        @truncate((len_u16 >> 8) & 0xFF),
        @truncate(nlen_u16 & 0xFF),
        @truncate((nlen_u16 >> 8) & 0xFF),
    ];
    zlib.appendSlice(alloc, block_hdr[0..])?;
    zlib.appendSlice(alloc, raw)?;
    appendU32Be(&zlib, alloc, adler32(raw))?;

    appendChunk(&out, alloc, "IDAT", zlib.items)?;
    appendChunk(&out, alloc, "IEND", "")?;

    return out.toOwnedSlice(alloc);
}

test("1. @cap/oxipng — version and lossless PNG optimization", () => {
    const ver = version();
    expect(std.mem.startsWith(u8, ver, "oxipng-")).toBe(true);

    const alloc = std.heap.page_allocator;
    const raw_png = makeUncompressedPng(alloc)?;
    defer alloc.free(raw_png);

    const opt_png = optimize(alloc, raw_png, DEFAULT_LEVEL)?;
    defer alloc.free(opt_png);

    expect(opt_png.len > 8).toBe(true);
    expect(opt_png.len <= raw_png.len).toBe(true);
    // Valid PNG magic header: \x89PNG
    expect(opt_png[0]).toEqual(0x89);
    expect(opt_png[1]).toEqual('P');
    expect(opt_png[2]).toEqual('N');
    expect(opt_png[3]).toEqual('G');
});

test("2. @cap/oxipng + cap:task — 4-thread parallel PNG optimization pipeline", () => {
    const alloc = std.heap.page_allocator;
    const io = testIo();
    const cwd = std.Io.Dir.cwd();

    const dir = "temp/test_pkg_oxipng_mt";
    cwd.deleteTree(io, dir) catch {};
    cwd.createDirPath(io, "temp/test_pkg_oxipng_mt/src")?;
    defer cwd.deleteTree(io, dir) catch {};

    const raw_png = makeUncompressedPng(alloc)?;
    defer alloc.free(raw_png);

    const paths: [4][]const u8 = [
        "temp/test_pkg_oxipng_mt/src/a.png",
        "temp/test_pkg_oxipng_mt/src/b.png",
        "temp/test_pkg_oxipng_mt/src/c.png",
        "temp/test_pkg_oxipng_mt/src/d.png",
    ];
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        let f = cwd.createFile(io, paths[i], .{})?;
        f.writeStreamingAll(io, raw_png)?;
        f.close(io);
    }

    let pipe = src(alloc, "temp/test_pkg_oxipng_mt/src/*.png")?;
    defer pipe.deinit();

    * = pipe.usePlugin(oxipngPlugin(), 4)?;
    * = pipe.dest("temp/test_pkg_oxipng_mt/dist")?;
    expect(pipe.written_count).toEqual(4);

    const out_a = cwd.readFileAlloc(io, "temp/test_pkg_oxipng_mt/dist/a.png", alloc, .limited(64 * 1024))?;
    defer alloc.free(out_a);
    expect(out_a.len > 8).toBe(true);
    expect(out_a.len <= raw_png.len).toBe(true);
    expect(out_a[0]).toEqual(0x89);
    expect(out_a[1]).toEqual('P');
    expect(out_a[2]).toEqual('N');
    expect(out_a[3]).toEqual('G');
});
