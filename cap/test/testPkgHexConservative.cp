// cap/test/testPkgHexConservative.cp — Comprehensive tests for hex-conservative package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Case,
    HexChar,
    Table,
    BufEncoder,
    InvalidCharError,
    OddLengthStringError,
    InvalidLengthError,
    DecodeVariableLengthBytesError,
    DecodeFixedLengthBytesError,
    HexToBytesIter,
    HexSliceToBytesIter,
    BytesToHexIter,
    Alignment,
    HexFormatOptions,
    DisplayByteSlice,
    asHex,
    toLowerHexString,
    toUpperHexString,
    HexWriter,
    decodeToVec,
    decodeToSlice,
    decodeToArray4,
    decodeToArray32,
} from "hex-conservative";

fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("hex-conservative: decodeToVec, decodeToArray4, mixed case and errors", () => {
    const alloc = std.heap.page_allocator;

    const r1 = decodeToVec(alloc, "deadbeef") catch unreachable;
    expect(r1.is_ok).toBe(true);
    defer alloc.free(r1.data);
    expect(r1.data.len == 4).toBe(true);
    expect(r1.data[0] == 0xde && r1.data[1] == 0xad && r1.data[2] == 0xbe && r1.data[3] == 0xef).toBe(true);

    const r_mixed = decodeToVec(alloc, "dEaDbEeF") catch unreachable;
    expect(r_mixed.is_ok).toBe(true);
    defer alloc.free(r_mixed.data);
    expect(sliceEq(r1.data, r_mixed.data)).toBe(true);

    const r_odd = decodeToVec(alloc, "abc") catch unreachable;
    expect(r_odd.is_ok).toBe(false);
    expect(r_odd.decode_err.isOddLength()).toBe(true);
    expect(r_odd.decode_err.odd_length.length() == 3).toBe(true);

    const r_bad = decodeToVec(alloc, "deaz") catch unreachable;
    expect(r_bad.is_ok).toBe(false);
    expect(r_bad.decode_err.isInvalidChar()).toBe(true);
    expect(r_bad.decode_err.invalid_char.invalidChar() == 'z').toBe(true);
    expect(r_bad.decode_err.invalid_char.position() == 3).toBe(true);

    const arr4 = decodeToArray4("deadbeef");
    expect(arr4.is_ok).toBe(true);
    expect(arr4.value[0] == 0xde && arr4.value[3] == 0xef).toBe(true);

    const arr_bad_len = decodeToArray4("dead");
    expect(arr_bad_len.is_ok).toBe(false);
    expect(arr_bad_len.decode_err.isInvalidLength()).toBe(true);
    expect(arr_bad_len.decode_err.invalid_length.expectedLength() == 8).toBe(true);
    expect(arr_bad_len.decode_err.invalid_length.invalidLength() == 4).toBe(true);
});

test("hex-conservative: DisplayByteSlice, padding, precision, alternate, backward", () => {
    const alloc = std.heap.page_allocator;
    const raw: [4]u8 = [ 0xde, 0xad, 0xbe, 0xef ];

    const lower = toLowerHexString(alloc, raw[0..]) catch unreachable;
    defer alloc.free(lower);
    expect(sliceEq(lower, "deadbeef")).toBe(true);

    const upper = toUpperHexString(alloc, raw[0..]) catch unreachable;
    defer alloc.free(upper);
    expect(sliceEq(upper, "DEADBEEF")).toBe(true);

    let opts = HexFormatOptions.defaultOptions();
    opts.precision = 4;
    const prec_s = asHex(raw[0..]).formatWithOptions(alloc, opts) catch unreachable;
    defer alloc.free(prec_s);
    expect(sliceEq(prec_s, "dead")).toBe(true);

    let pad_opts = HexFormatOptions.defaultOptions();
    pad_opts.width = 8;
    pad_opts.align_mode = Alignment.Right;
    pad_opts.fill = '0';
    const small: [2]u8 = [ 0xab, 0xab ];
    const padded = asHex(small[0..]).formatWithOptions(alloc, pad_opts) catch unreachable;
    defer alloc.free(padded);
    expect(sliceEq(padded, "0000abab")).toBe(true);

    const rev = asHex(raw[0..]).toBackwardHexString(alloc, Case.Lower) catch unreachable;
    defer alloc.free(rev);
    expect(sliceEq(rev, "efbeadde")).toBe(true);
});

test("hex-conservative: BufEncoder, HexWriter, iterators", () => {
    const alloc = std.heap.page_allocator;

    let enc = BufEncoder.initWithCap(4, Case.Lower).?;
    expect(enc.putByte(0xab)).toBe(true);
    expect(sliceEq(enc.asStr(), "ab")).toBe(true);
    expect(enc.spaceRemaining() == 1).toBe(true);
    expect(enc.putByte(0xcd)).toBe(true);
    expect(enc.isFull()).toBe(true);
    expect(sliceEq(enc.asStr(), "abcd")).toBe(true);
    expect(BufEncoder.initWithCap(3, Case.Lower) == null).toBe(true);

    let writer = HexWriter.init(alloc, Case.Upper);
    defer writer.deinit();
    const w_bytes: [2]u8 = [ 0xca, 0xfe ];
    const written = writer.write(w_bytes[0..]) catch unreachable;
    expect(written == 2).toBe(true);
    expect(sliceEq(writer.asStr(), "CAFE")).toBe(true);

    const created = HexSliceToBytesIter.init("01020304");
    expect(created.is_ok).toBe(true);
    let it = created.iter;
    expect(it.len() == 4).toBe(true);
    expect(it.next().?.value == 0x01).toBe(true);
    expect(it.nextBack().?.value == 0x04).toBe(true);
    expect(it.len() == 2).toBe(true);

    const e_bytes: [2]u8 = [ 0x0f, 0xa0 ];
    let enc_it = BytesToHexIter.init(e_bytes[0..], Case.Lower);
    const p1 = enc_it.next().?;
    expect(p1[0].toByte() == '0' && p1[1].toByte() == 'f').toBe(true);
    const p2 = enc_it.next().?;
    expect(p2[0].toByte() == 'a' && p2[1].toByte() == '0').toBe(true);
});
