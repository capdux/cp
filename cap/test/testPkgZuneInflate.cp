// cap/test/testPkgZuneInflate.cp — Comprehensive tests for zune-inflate package
import { test, expect } from "cap:test";
import {
    DecodeErrorKind,
    DecodeErrorStatus,
    InflateDecodeErrors,
    InflateResult,
    DeflateOptions,
    DeflateDecoder,
    DeflateEncoder,
    DeflateEncodingStrategy,
    DeflateEncodingOptions,
    crc32,
    gzipCrc32,
    calcAdlerHash,
    inflateDeflate,
    inflateZlib,
    inflateGzip,
    inflateZlibWithOptions,
} from "zune-inflate";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("zune-inflate: RFC CRC-32 and Adler-32 checksum vectors", () => {
    // IEEE 802.3 CRC-32 of "123456789" is 0xCBF43926
    expect(gzipCrc32("123456789") == 0xCBF43926).toBe(true);
    // RFC 1950 Adler-32 of "Wikipedia" is 0x11E60398
    expect(calcAdlerHash("Wikipedia") == 0x11E60398).toBe(true);
    expect(calcAdlerHash("") == 1).toBe(true);
});

test("zune-inflate: DeflateEncoder -> DeflateDecoder stored-block roundtrip (Deflate, Zlib, Gzip)", () => {
    const payload = "Hello from CP zune-inflate! Stored block roundtrip verification.";

    let enc1 = DeflateEncoder.init(payload);
    defer enc1.deinit();
    let raw = enc1.encodeDeflateToVec();
    defer raw.deinit();
    let r1 = inflateDeflate(raw.asSlice());
    defer r1.deinit();
    expect(r1.isOk()).toBe(true);
    expect(bytesEq(r1.data.asSlice(), payload)).toBe(true);

    let enc2 = DeflateEncoder.init(payload);
    defer enc2.deinit();
    let zbuf = enc2.encodeZlib();
    defer zbuf.deinit();
    let r2 = inflateZlib(zbuf.asSlice());
    defer r2.deinit();
    expect(r2.isOk()).toBe(true);
    expect(bytesEq(r2.data.asSlice(), payload)).toBe(true);

    let enc3 = DeflateEncoder.init(payload);
    defer enc3.deinit();
    let gbuf = enc3.encodeGzip();
    defer gbuf.deinit();
    let r3 = inflateGzip(gbuf.asSlice());
    defer r3.deinit();
    expect(r3.isOk()).toBe(true);
    expect(bytesEq(r3.data.asSlice(), payload)).toBe(true);
});

test("zune-inflate: decompress authentic Huffman-compressed Deflate, Zlib, and Gzip streams", () => {
    const expected = "hello world! hello world! hello world! hello world! hello world! hello world! hello world! hello world! hello world! hello world! zune-inflate pure CP test 1234567890";

    const zlib_vec: [60]u8 = [
        120, 156, 203, 72, 205, 201, 201, 87, 40, 207, 47, 202, 73, 81, 84, 200,
        24, 8, 78, 85, 105, 94, 170, 110, 102, 94, 90, 78, 98, 73, 170, 66,
        65, 105, 81, 170, 130, 115, 128, 66, 73, 106, 113, 137, 130, 161, 145, 177,
        137, 169, 153, 185, 133, 165, 1, 0, 86, 114, 57, 145,
    ];
    let rz = inflateZlib(zlib_vec[0..60]);
    defer rz.deinit();
    expect(rz.isOk()).toBe(true);
    expect(bytesEq(rz.data.asSlice(), expected)).toBe(true);

    const raw_vec: [54]u8 = [
        203, 72, 205, 201, 201, 87, 40, 207, 47, 202, 73, 81, 84, 200,
        24, 8, 78, 85, 105, 94, 170, 110, 102, 94, 90, 78, 98, 73, 170, 66,
        65, 105, 81, 170, 130, 115, 128, 66, 73, 106, 113, 137, 130, 161, 145, 177,
        137, 169, 153, 185, 133, 165, 1, 0,
    ];
    let rd = inflateDeflate(raw_vec[0..54]);
    defer rd.deinit();
    expect(rd.isOk()).toBe(true);
    expect(bytesEq(rd.data.asSlice(), expected)).toBe(true);

    const gzip_vec: [72]u8 = [
        31, 139, 8, 0, 149, 185, 21, 107, 2, 255, 203, 72, 205, 201, 201, 87,
        40, 207, 47, 202, 73, 81, 84, 200, 24, 8, 78, 85, 105, 94, 170, 110,
        102, 94, 90, 78, 98, 73, 170, 66, 65, 105, 81, 170, 130, 115, 128, 66,
        73, 106, 113, 137, 130, 161, 145, 177, 137, 169, 153, 185, 133, 165, 1, 0,
        204, 112, 216, 251, 166, 0, 0, 0,
    ];
    let rg = inflateGzip(gzip_vec[0..72]);
    defer rg.deinit();
    expect(rg.isOk()).toBe(true);
    expect(bytesEq(rg.data.asSlice(), expected)).toBe(true);
});

test("zune-inflate: DeflateOptions limit enforcement and checksum mismatch detection", () => {
    let zlib_bad: [60]u8 = [
        120, 156, 203, 72, 205, 201, 201, 87, 40, 207, 47, 202, 73, 81, 84, 200,
        24, 8, 78, 85, 105, 94, 170, 110, 102, 94, 90, 78, 98, 73, 170, 66,
        65, 105, 81, 170, 130, 115, 128, 66, 73, 106, 113, 137, 130, 161, 145, 177,
        137, 169, 153, 185, 133, 165, 1, 0, 86, 114, 57, 144, // corrupted last Adler byte
    ];
    let r_bad = inflateZlib(zlib_bad[0..60]);
    defer r_bad.deinit();
    expect(r_bad.isErr()).toBe(true);
    expect(r_bad.status.kind == DecodeErrorKind.MismatchedAdler).toBe(true);

    // Skipping checksum verification succeeds
    const no_check = DeflateOptions.default().setConfirmChecksum(false);
    let r_skip = inflateZlibWithOptions(zlib_bad[0..60], no_check);
    defer r_skip.deinit();
    expect(r_skip.isOk()).toBe(true);

    // Output limit enforcement
    const small_limit = DeflateOptions.default().setLimit(32).setConfirmChecksum(false);
    let r_lim = inflateZlibWithOptions(zlib_bad[0..60], small_limit);
    defer r_lim.deinit();
    expect(r_lim.isErr()).toBe(true);
    expect(r_lim.status.kind == DecodeErrorKind.OutputLimitExceeded).toBe(true);
});
