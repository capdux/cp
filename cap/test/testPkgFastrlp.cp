// cap/test/testPkgFastrlp.cp — Comprehensive tests for fastrlp package
import { test, expect } from "cap:test";
import {
    EMPTY_STRING_CODE,
    EMPTY_LIST_CODE,
    Header,
    BufMut,
    BufCursor,
    DecodeErrorKind,
    zerolessView,
    lengthOfLength,
    encodeBytes,
    encodeU8,
    encodeU16,
    encodeU32,
    encodeU64,
    encodeU128,
    encodeBool,
    encodeListBytes,
    encodeListU64,
    encodeListRaw,
    decodeHeader,
    decodeBytes,
    decodeString,
    decodeU8,
    decodeU16,
    decodeU32,
    decodeU64,
    decodeU128,
    decodeBool,
    decodeListU64,
    Rlp,
} from "fastrlp";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("fastrlp: zerolessView and lengthOfLength", () => {
    const raw: [4]u8 = [0, 0, 0x12, 0x34];
    const trimmed = zerolessView(raw[0..]);
    expect(trimmed.len == 2 && trimmed[0] == 0x12 && trimmed[1] == 0x34).toBe(true);
    expect(lengthOfLength(0) == 1).toBe(true);
    expect(lengthOfLength(55) == 1).toBe(true);
    expect(lengthOfLength(56) == 2).toBe(true);
    expect(lengthOfLength(256) == 3).toBe(true);
});

test("fastrlp: canonical integer and bool encode/decode roundtrip", () => {
    let buf = BufMut.create();
    defer buf.deinit();

    encodeU8(0, &buf);
    encodeU8(15, &buf);
    encodeU8(0x80, &buf);
    encodeU16(0x0400, &buf);
    encodeU32(0x12345678, &buf);
    encodeU64(0xdeadbeefcafebabe, &buf);
    encodeU128(1000000000000, &buf);
    encodeBool(false, &buf);
    encodeBool(true, &buf);

    let cur = BufCursor.create(buf.asSlice());
    expect(decodeU8(&cur).value == 0).toBe(true);
    expect(decodeU8(&cur).value == 15).toBe(true);
    expect(decodeU8(&cur).value == 0x80).toBe(true);
    expect(decodeU16(&cur).value == 0x0400).toBe(true);
    expect(decodeU32(&cur).value == 0x12345678).toBe(true);
    expect(decodeU64(&cur).value == 0xdeadbeefcafebabe).toBe(true);
    expect(decodeU128(&cur).value == 1000000000000).toBe(true);
    expect(decodeBool(&cur).value == false).toBe(true);
    expect(decodeBool(&cur).value == true).toBe(true);
    expect(!cur.hasRemaining()).toBe(true);
});

test("fastrlp: byte string and Rlp streaming list decoder", () => {
    let payload = BufMut.create();
    defer payload.deinit();
    encodeBytes("cat", &payload);
    encodeBytes("dog", &payload);

    let listBuf = BufMut.create();
    defer listBuf.deinit();
    encodeListRaw(payload.asSlice(), &listBuf);

    // Classic Ethereum RLP vector: ["cat", "dog"] => [0xc8, 0x83, 'c', 'a', 't', 0x83, 'd', 'o', 'g']
    const expected: [9]u8 = [0xc8, 0x83, 'c', 'a', 't', 0x83, 'd', 'o', 'g'];
    expect(bytesEq(listBuf.asSlice(), expected[0..])).toBe(true);

    let rlpRes = Rlp.create(listBuf.asSlice());
    expect(rlpRes.isOk()).toBe(true);
    const first = rlpRes.value.getNextString();
    expect(first.isOk()).toBe(true);
    if (s1 := first.value) {
        expect(bytesEq(s1, "cat")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    const second = rlpRes.value.getNextString();
    expect(second.isOk()).toBe(true);
    if (s2 := second.value) {
        expect(bytesEq(s2, "dog")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    const third = rlpRes.value.getNextString();
    expect(third.isOk() && third.value == null).toBe(true);
});

test("fastrlp: canonical decode error detection", () => {
    // Non-canonical single byte: 0x81 0x05 (should just be 0x05)
    const badSingle: [2]u8 = [0x81, 0x05];
    let c1 = BufCursor.create(badSingle[0..]);
    const r1 = decodeHeader(&c1);
    expect(r1.isErr() && r1.err.kind == DecodeErrorKind.NonCanonicalSingleByte).toBe(true);

    // Leading zero in integer: 0x82 0x00 0x01
    const badZero: [3]u8 = [0x82, 0x00, 0x01];
    let c2 = BufCursor.create(badZero[0..]);
    const r2 = decodeU64(&c2);
    expect(r2.isErr() && r2.err.kind == DecodeErrorKind.LeadingZero).toBe(true);

    // Non-canonical long length: 0xb8 0x05 ...
    const badLen: [7]u8 = [0xb8, 0x05, 1, 2, 3, 4, 5];
    let c3 = BufCursor.create(badLen[0..]);
    const r3 = decodeHeader(&c3);
    expect(r3.isErr() && r3.err.kind == DecodeErrorKind.NonCanonicalSize).toBe(true);

    // List of u64 roundtrip
    const nums: [3]u64 = [0, 42, 65536];
    let lb = BufMut.create();
    defer lb.deinit();
    encodeListU64(nums[0..], &lb);
    let c4 = BufCursor.create(lb.asSlice());
    let decRes = decodeListU64(&c4);
    defer decRes.value.deinit();
    expect(decRes.isOk()).toBe(true);
    expect(decRes.value.asSlice().len == 3).toBe(true);
    expect(decRes.value.asSlice()[1] == 42).toBe(true);
});
