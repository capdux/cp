// Tests for gzip-header (crates.io/gzip-header@1.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Crc,
    CrcReader,
    SliceReader,
    FileSystemType,
    ExtraFlags,
    GzBuilder,
    GzHeader,
    readGzHeader,
    readGzHeaderFromSlice,
} from "gzip-header";

test("gzip-header: Crc checksum matches upstream vector", () => {
    let c = Crc.new();
    c.update("abcdefg12345689\n");
    expect(c.sum() == 0x141ddb83).toBe(true);
    expect(c.amtAsU32() == 16).toBe(true);
});

test("gzip-header: FileSystemType roundtrip 0..255", () => {
    let n: u8 = 0;
    while (n < 20) {
        expect(FileSystemType.fromU8(n).asU8() == n).toBe(true);
        n += 1;
    }
    expect(FileSystemType.fromU8(20) == .Unknown).toBe(true);
    expect(FileSystemType.fromU8(255) == .Unknown).toBe(true);
});

test("gzip-header: GzBuilder and readGzHeader roundtrip with and without CRC", () => {
    const alloc = std.testing.allocator;

    let b1 = GzBuilder.new();
    * = try b1.comment("Comment");
    * = try b1.filename("Filename");
    * = b1.mtime(12345);
    * = b1.os(.NTFS);
    * = b1.xfl(.FastestCompression);
    const raw1 = try b1.intoHeader(alloc);
    defer alloc.free(raw1);

    let h1 = try readGzHeaderFromSlice(alloc, raw1);
    defer h1.deinit();
    expect(std.mem.eql(u8, h1.comment().?, "Comment")).toBe(true);
    expect(std.mem.eql(u8, h1.filename().?, "Filename")).toBe(true);
    expect(h1.mtime() == 12345).toBe(true);
    expect(h1.os() == FileSystemType.NTFS.asU8()).toBe(true);
    expect(h1.xfl() == ExtraFlags.FastestCompression.asU8()).toBe(true);

    const raw2 = try b1.intoHeaderWithChecksum(alloc);
    defer alloc.free(raw2);
    let h2 = try readGzHeaderFromSlice(alloc, raw2);
    defer h2.deinit();
    expect(h1.eql(h2)).toBe(true);
});
