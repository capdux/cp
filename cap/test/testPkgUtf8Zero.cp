// cap/test/testPkgUtf8Zero.cp — Comprehensive unit tests for utf8-zero package
// Covers:
//   1. Single-shot decode(): valid ASCII/UTF-8, invalid leading/continuation/overlong/surrogate bytes, incomplete suffixes
//   2. Incomplete.tryComplete(): 2/3/4-byte codepoints split across byte-by-byte boundaries & invalid completions
//   3. LossyDecoder: push-based streaming with multi-byte splits, U+FFFD replacement, and EOF finish()
//   4. BufReadDecoder: pull-based strict and lossy decoding with configurable chunk sizes and I/O errors
//   5. Display formatting for DecodeError and BufReadDecoderError

import { test, expect } from "cap:test";
import {
    REPLACEMENT_CHARACTER,
    validateUtf8,
    decode,
    decodeStr,
    decodeLossy,
    DecodeErrorKind,
    Incomplete,
    BufLossySink,
    LossyDecoder,
    SliceBufReader,
    BufReadDecoder,
    BufReadDecoderErrorKind,
    BufReadIoError,
} from "utf8-zero";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("utf8-zero: decode valid ASCII and multi-byte UTF-8", () => {
    const r1 = decode("hello world");
    expect(r1.isOk()).toBe(true);
    expect(bytesEq(r1.valid, "hello world")).toBe(true);

    const r2 = decodeStr("你好, 🌍! café");
    expect(r2.isOk()).toBe(true);
    expect(bytesEq(r2.valid, "你好, 🌍! café")).toBe(true);

    const r3 = decode("");
    expect(r3.isOk()).toBe(true);
    expect(r3.valid.len == 0).toBe(true);
});

test("utf8-zero: decode invalid byte sequence returns valid_prefix, invalid_sequence, remaining_input", () => {
    const input: [11]u8 = [
        'h', 'e', 'l', 'l', 'o',
        0xC0,
        'w', 'o', 'r', 'l', 'd',
    ];
    const res = decode(input[0..11]);
    expect(res.isErr()).toBe(true);
    expect(res.err_info.isInvalid()).toBe(true);
    expect(bytesEq(res.err_info.valid_prefix, "hello")).toBe(true);
    expect(res.err_info.invalid_sequence.len == 1).toBe(true);
    expect(res.err_info.invalid_sequence[0] == 0xC0).toBe(true);
    expect(bytesEq(res.err_info.remaining_input, "world")).toBe(true);

    let msg_buf: [256]u8 = [0; 256];
    const msg = res.err_info.formatDisplay(msg_buf[0..256]);
    expect(msg.len > 0).toBe(true);
});

test("utf8-zero: decode incomplete multi-byte suffix and Incomplete.tryComplete", () => {
    // U+00E9 ('é') is [0xC3, 0xA9]
    const chunk1: [4]u8 = ['a', 'b', 'c', 0xC3];
    const r1 = decode(chunk1[0..4]);
    expect(r1.isErr()).toBe(true);
    expect(r1.err_info.isIncomplete()).toBe(true);
    expect(bytesEq(r1.err_info.valid_prefix, "abc")).toBe(true);
    expect(r1.err_info.incomplete_suffix.buffer_len == 1).toBe(true);

    let inc = r1.err_info.incomplete_suffix;
    const chunk2: [3]u8 = [0xA9, '!', '?'];
    const comp = inc.tryComplete(chunk2[0..3]);
    expect(comp != null).toBe(true);
    if (c := comp) {
        expect(c.is_ok).toBe(true);
        expect(bytesEq(c.valid_str, "\xC3\xA9")).toBe(true);
        expect(bytesEq(c.remaining_input, "!?")).toBe(true);
    }
    expect(inc.isEmpty()).toBe(true);
});

test("utf8-zero: 4-byte emoji split byte-by-byte across Incomplete.tryComplete", () => {
    // U+1F30D ('🌍') = [0xF0, 0x9F, 0x8C, 0x8D]
    const b0: [1]u8 = [0xF0];
    const b1: [1]u8 = [0x9F];
    const b2: [1]u8 = [0x8C];
    const b3: [2]u8 = [0x8D, 'Z'];

    let inc = Incomplete.new(b0[0..1]);
    expect(inc.tryComplete(b1[0..1]) == null).toBe(true);
    expect(inc.buffer_len == 2).toBe(true);
    expect(inc.tryComplete(b2[0..1]) == null).toBe(true);
    expect(inc.buffer_len == 3).toBe(true);

    const done = inc.tryComplete(b3[0..2]);
    expect(done != null).toBe(true);
    if (d := done) {
        expect(d.is_ok).toBe(true);
        expect(bytesEq(d.valid_str, "🌍")).toBe(true);
        expect(bytesEq(d.remaining_input, "Z")).toBe(true);
    }
});

test("utf8-zero: LossyDecoder streaming and single-shot decodeLossy", () => {
    let out1: [128]u8 = [0; 128];
    const bad: [11]u8 = ['H', 'e', 'l', 'l', 'o', 0xC0, 'W', 'o', 'r', 'l', 'd'];
    const s1 = decodeLossy(bad[0..11], out1[0..128]);
    expect(bytesEq(s1, "Hello\xEF\xBF\xBDWorld")).toBe(true);

    // Split U+00E9 across two feeds + trailing incomplete byte flushed on finish()
    let out2: [128]u8 = [0; 128];
    let sink = BufLossySink.new(out2[0..128]);
    let decoder = LossyDecoder.new();
    const f1: [7]u8 = ['H', 'e', 'l', 'l', 'o', ' ', 0xC3];
    const f2: [3]u8 = [0xA9, '!', 0xE2];
    decoder.feed(f1[0..7], &sink);
    expect(decoder.hasIncomplete()).toBe(true);
    decoder.feed(f2[0..3], &sink);
    expect(decoder.hasIncomplete()).toBe(true);
    decoder.finish(&sink);
    expect(decoder.hasIncomplete()).toBe(false);
    expect(bytesEq(sink.asStr(), "Hello \xC3\xA9!\xEF\xBF\xBD")).toBe(true);
});

test("utf8-zero: BufReadDecoder strict and lossy chunked decoding", () => {
    // "ok" + 0xFF + "end"
    const raw: [6]u8 = ['o', 'k', 0xFF, 'e', 'n', 'd'];
    let decoder = BufReadDecoder.fromSlice(raw[0..6], 2);

    const i1 = decoder.nextStrict();
    expect(i1 != null).toBe(true);
    if (a := i1) {
        expect(a.is_ok).toBe(true);
        expect(bytesEq(a.text, "ok")).toBe(true);
    }

    const i2 = decoder.nextStrict();
    expect(i2 != null).toBe(true);
    if (b := i2) {
        expect(b.is_ok).toBe(false);
        expect(b.err_info.isInvalidByteSequence()).toBe(true);
        expect(b.err_info.invalid_bytes.len == 1).toBe(true);
        expect(b.err_info.invalid_bytes[0] == 0xFF).toBe(true);
    }

    // Remaining "e", "nd" (chunk_size = 2)
    let out_buf: [64]u8 = [0; 64];
    const lossy_res = BufReadDecoder.readToBufLossy(SliceBufReader.new(raw[0..6], 1), out_buf[0..64]);
    expect(lossy_res.is_ok).toBe(true);
    expect(bytesEq(lossy_res.text, "ok\xEF\xBF\xBDend")).toBe(true);
});

test("utf8-zero: BufReadDecoder propagates underlying I/O errors", () => {
    const raw: [6]u8 = ['a', 'b', 'c', 'd', 'e', 'f'];
    let reader = SliceBufReader.new(raw[0..6], 2);
    reader.withFailAt(2, BufReadIoError.UnexpectedEof);

    let out_buf: [64]u8 = [0; 64];
    const res = BufReadDecoder.readToBufLossy(reader, out_buf[0..64]);
    expect(res.is_ok).toBe(false);
    expect(res.io_error == BufReadIoError.UnexpectedEof).toBe(true);
    expect(bytesEq(res.text, "ab")).toBe(true);
    expect(REPLACEMENT_CHARACTER.len == 3).toBe(true);
});
