// cap/test/testPkgFasterHex.cp — Comprehensive tests for faster-hex package
import { test, expect } from "cap:test";
import {
    ErrorKind,
    HexError,
    CheckCase,
    hexEncode,
    hexEncodeUpper,
    hexString,
    hexStringUpper,
    hexAppend,
    hexAppendUpper,
    hexCheck,
    hexCheckWithCase,
    hexValidate,
    hexDecode,
    hexDecodeWithCase,
    hexDecodeArray,
    hexDecodeArrayWithCase,
    hexDecodeVec,
    hexDecodeVecWithCase,
    hexDecodeAppend,
    Hex,
    FormatOptions,
    Alignment,
    heaplessHexString,
    heaplessHexStringUpper,
    serialize,
    deserialize,
    deserializeBounded,
    deserializeArray,
    NoPfxLowercase,
    WithPfxUppercase,
    OptionNoPfxIgnoreCase,
} from "faster-hex";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("faster-hex: slice encode/decode roundtrip (short & SIMD lengths)", () => {
    let dst: [16]u8 = std.mem.zeroes([16]u8);
    const enc = hexEncode("hello", &dst);
    expect(enc.isOk()).toBe(true);
    expect(bytesEq(enc.unwrap(), "68656c6c6f")).toBe(true);

    let out: [8]u8 = std.mem.zeroes([8]u8);
    const dec_res = hexDecode(enc.unwrap(), &out);
    expect(dec_res.isOk()).toBe(true);
    expect(bytesEq(dec_res.unwrap(), "hello")).toBe(true);

    // Uppercase encode
    const up = hexEncodeUpper("hello", &dst);
    expect(up.isOk()).toBe(true);
    expect(bytesEq(up.unwrap(), "68656C6C6F")).toBe(true);

    // 40-byte payload exercises 32-byte + 16-byte SIMD paths
    let big_src: [40]u8 = std.mem.zeroes([40]u8);
    let i: usize = 0;
    while (i < 40) {
        big_src[i] = @as(u8, @truncate(i * 7 + 3));
        i += 1;
    }
    let big_hex: [80]u8 = std.mem.zeroes([80]u8);
    const big_enc = hexEncode(&big_src, &big_hex);
    expect(big_enc.isOk()).toBe(true);
    expect(hexCheck(big_enc.unwrap())).toBe(true);
    expect(hexValidate(big_enc.unwrap()).isOk()).toBe(true);

    let big_out: [40]u8 = std.mem.zeroes([40]u8);
    const big_dec = hexDecode(big_enc.unwrap(), &big_out);
    expect(big_dec.isOk()).toBe(true);
    expect(bytesEq(big_dec.unwrap(), &big_src)).toBe(true);
});

test("faster-hex: destination preservation and error order on invalid decode", () => {
    let sentinel: [4]u8 = [0xA5, 0xA5, 0xA5, 0xA5];
    const bad = hexDecode("00ff0g", &sentinel);
    expect(bad.isErr()).toBe(true);
    expect(bad.err.kind == ErrorKind.InvalidChar).toBe(true);
    expect(bad.err.index == 5 && bad.err.byte == 'g').toBe(true);
    // Destination must remain completely untouched
    expect(sentinel[0] == 0xA5 && sentinel[1] == 0xA5 && sentinel[2] == 0xA5).toBe(true);

    const odd = hexDecode("abc", &sentinel);
    expect(odd.isErr() && odd.err.kind == ErrorKind.OddLength).toBe(true);

    let tiny: [1]u8 = [0x5A];
    const small = hexDecode("0011", &tiny);
    expect(small.isErr() && small.err.kind == ErrorKind.OutputTooSmall && small.err.required == 2).toBe(true);
    expect(tiny[0] == 0x5A).toBe(true);
});

test("faster-hex: CheckCase, hexDecodeArray, hexDecodeVec, hexAppend, hexDecodeAppend", () => {
    const alloc = std.testing.allocator;
    expect(hexCheckWithCase("ab01", CheckCase.Lower)).toBe(true);
    expect(hexCheckWithCase("AB01", CheckCase.Lower)).toBe(false);
    expect(hexCheckWithCase("AB01", CheckCase.Upper)).toBe(true);

    const arr_res = hexDecodeArray(4, "0001aBff");
    expect(arr_res.isOk()).toBe(true);
    const arr = arr_res.unwrap();
    expect(arr[0] == 0x00 && arr[1] == 0x01 && arr[2] == 0xAB && arr[3] == 0xFF).toBe(true);

    const bad_arr = hexDecodeArrayWithCase(2, "ab01", CheckCase.Upper);
    expect(bad_arr.isErr() && bad_arr.err.kind == ErrorKind.InvalidChar).toBe(true);

    let vec_res = hexDecodeVec(alloc, "00aBff");
    defer vec_res.deinit();
    expect(vec_res.isOk()).toBe(true);
    expect(vec_res.asSlice().len == 3 && vec_res.asSlice()[1] == 0xAB).toBe(true);

    let text: std.ArrayList(u8) = .empty;
    defer text.deinit(alloc);
    text.appendSlice(alloc, "id: ") catch @panic("oom");
    const suffix = hexAppend(alloc, vec_res.asSlice(), &text);
    expect(bytesEq(suffix, "00abff")).toBe(true);
    expect(bytesEq(text.items, "id: 00abff")).toBe(true);

    let raw_buf: std.ArrayList(u8) = .empty;
    defer raw_buf.deinit(alloc);
    raw_buf.append(alloc, 0xFF) catch @panic("oom");
    const app_res = hexDecodeAppend(alloc, "aB01", &raw_buf);
    expect(app_res.isOk()).toBe(true);
    expect(raw_buf.items.len == 3 && raw_buf.items[0] == 0xFF && raw_buf.items[1] == 0xAB && raw_buf.items[2] == 0x01).toBe(true);
});

test("faster-hex: Hex, LeadingDigits, heapless, and Serde policy adapters", () => {
    const alloc = std.testing.allocator;
    const sample: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
    const h = Hex.new(&sample);

    let s1 = h.toString(alloc);
    defer s1.deinit();
    expect(bytesEq(s1.asStr(), "deadbeef")).toBe(true);

    let lead_dst: [7]u8 = std.mem.zeroes([7]u8);
    const lead_enc = h.leadingDigits(7).encodeTo(&lead_dst);
    expect(lead_enc.isOk()).toBe(true);
    expect(bytesEq(lead_enc.unwrap(), "deadbee")).toBe(true);

    let fixed_res = heaplessHexString(8, &sample);
    expect(fixed_res.isOk()).toBe(true);
    let fixed_str = fixed_res.unwrap();
    expect(bytesEq(fixed_str.asStr(), "deadbeef")).toBe(true);

    // Serde default (0x prefix, lowercase)
    let ser = serialize(alloc, &sample);
    defer ser.deinit();
    expect(bytesEq(ser.asStr(), "0xdeadbeef")).toBe(true);

    let deser = deserialize(alloc, "0xDEadBeEf");
    defer deser.deinit();
    expect(deser.isOk() && bytesEq(deser.asSlice(), &sample)).toBe(true);

    const arr_d = deserializeArray(4, "0xdeadbeef");
    expect(arr_d.isOk() && bytesEq(&arr_d.unwrap(), &sample)).toBe(true);

    let ser_up = WithPfxUppercase.serialize(alloc, &sample);
    defer ser_up.deinit();
    expect(bytesEq(ser_up.asStr(), "0xDEADBEEF")).toBe(true);

    let opt_none = OptionNoPfxIgnoreCase.deserialize(alloc, null);
    defer opt_none.deinit();
    expect(opt_none.isNone()).toBe(true);
});
