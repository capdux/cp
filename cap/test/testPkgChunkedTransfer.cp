// cap/test/testPkgChunkedTransfer.cp — Comprehensive tests for chunked-transfer package
import { test, expect } from "cap:test";
import { CpVec } from "cap:collections";
import {
    ChunkedError,
    DecoderError,
    MAX_CHUNK_SIZE,
    DEFAULT_CHUNK_SIZE,
    SliceReader,
    Decoder,
    Encoder,
    encodeChunked,
    decodeChunked,
} from "chunked-transfer";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("chunked-transfer: decode basic multi-chunk stream", () => {
    const encoded = "3\r\nhel\r\nb\r\nlo world!!!\r\n0\r\n\r\n";
    let decoder = Decoder.init(encoded);
    let out: CpVec<u8> = CpVec<u8>.new();
    defer out.deinit();
    const n = decoder.readToEnd(&out) catch unreachable;
    expect(n == 14).toBe(true);
    expect(bytesEq(out.asSlice(), "hello world!!!")).toBe(true);
});

test("chunked-transfer: decode with small read buffer and chunk extensions", () => {
    const encoded = "5;ext=1;foo=bar\r\nhello\r\n6;another\r\n world\r\n0\r\n\r\n";
    let decoder = Decoder.init(encoded);
    let out: CpVec<u8> = CpVec<u8>.new();
    defer out.deinit();

    let small: [2]u8 = [0; 2];
    while (true) {
        const n = decoder.read(small[0..2]) catch unreachable;
        if (n == 0) break;
        let i: usize = 0;
        while (i < n) {
            out.push(small[i]);
            i += 1;
        }
    }
    expect(bytesEq(out.asSlice(), "hello world")).toBe(true);
});

test("chunked-transfer: encode with custom chunk size matches RFC 7230", () => {
    let enc = Encoder.withChunksSize(5);
    defer enc.deinit();
    enc.writeAll("hello world") catch unreachable;
    enc.finish() catch unreachable;

    expect(bytesEq(enc.asBytes(), "5\r\nhello\r\n5\r\n worl\r\n1\r\nd\r\n0\r\n\r\n")).toBe(true);
});

test("chunked-transfer: encode with flush_after_write", () => {
    let enc = Encoder.withFlushAfterWrite();
    defer enc.deinit();
    enc.writeAll("hi") catch unreachable;
    enc.writeAll("!") catch unreachable;
    enc.finish() catch unreachable;

    expect(bytesEq(enc.asBytes(), "2\r\nhi\r\n1\r\n!\r\n0\r\n\r\n")).toBe(true);
});

test("chunked-transfer: encodeChunked and decodeChunked roundtrip", () => {
    const payload = "The quick brown fox jumps over the lazy dog 0123456789!";
    let encoded = encodeChunked(payload, 7) catch unreachable;
    defer encoded.deinit();
    let decoded = decodeChunked(encoded.asSlice()) catch unreachable;
    defer decoded.deinit();
    expect(bytesEq(decoded.asSlice(), payload)).toBe(true);
});

test("chunked-transfer: invalid hex header returns InvalidInput", () => {
    let decoder = Decoder.init("ZZ\r\nabc\r\n0\r\n\r\n");
    let buf: [16]u8 = [0; 16];
    let failed = false;
    * = decoder.read(buf[0..16]) catch { failed = true; };
    expect(failed).toBe(true);
});
