// cap/test/testPkgMultihash.cp — Tests for multihash package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    CODE_SHA2_256,
    CODE_SHA3_256,
    ErrorKind,
    VarintErrorKind,
    SliceReader,
    SliceWriter,
    Multihash,
    readVarintU64,
    serializeBytes,
    deserializeBytes,
    deserializeSeq,
    arbitraryFromSeed,
    arbitraryFromUnstructured,
} from "multihash";

const std = @import("std");

test("multihash: fromBytes, wrap, toBytes, encodedLen, truncate, resize", () => {
    const digest_bytes: [34]u8 = [
        0x16, 0x20, 0x64, 0x4b, 0xcc, 0x7e, 0x56, 0x43, 0x73, 0x04, 0x09, 0x99, 0xaa, 0xc8, 0x9e,
        0x76, 0x22, 0xf3, 0xca, 0x71, 0xfb, 0xa1, 0xd9, 0x72, 0xfd, 0x94, 0xa3, 0x1c, 0x3b, 0xfb,
        0xf2, 0x4e, 0x39, 0x38,
    ];
    const res = Multihash.fromBytes32(&digest_bytes);
    expect(res.ok).toBe(true);
    const mh = res.value;
    expect(mh.code() == CODE_SHA3_256).toBe(true);
    expect(mh.size() == 32).toBe(true);
    expect(std.mem.eql(u8, mh.digest(), digest_bytes[2..34])).toBe(true);
    expect(mh.encodedLen() == 34).toBe(true);

    let encoded = mh.toBytes();
    defer encoded.deinit();
    expect(std.mem.eql(u8, encoded.asSlice(), &digest_bytes)).toBe(true);

    // Truncate and resize
    const trunc = mh.truncate(16);
    expect(trunc.size() == 16).toBe(true);
    const resized_ok = trunc.resize(16);
    expect(resized_ok.ok).toBe(true);
    expect(resized_ok.value.eql(trunc)).toBe(true);

    const resized_fail = mh.resize(16);
    expect(resized_fail.ok).toBe(false);
    expect(resized_fail.err.kind == ErrorKind.InvalidSize).toBe(true);
});

test("multihash: rejects trailing bytes and non-minimal varints", () => {
    const with_extra: [5]u8 = [0x12, 0x02, 0xAA, 0xBB, 0xCC];
    const r1 = Multihash.fromBytes(&with_extra);
    expect(r1.ok).toBe(false);
    expect(r1.err.kind == ErrorKind.InvalidSize).toBe(true);

    // Non-minimal varint
    const non_min: [2]u8 = [0x80, 0x00];
    let reader = SliceReader.new(&non_min);
    const vr = readVarintU64(&reader);
    expect(vr.ok).toBe(false);
    expect(vr.err.kind == ErrorKind.Varint).toBe(true);
    expect(vr.err.varint_kind == VarintErrorKind.NotMinimal).toBe(true);
});

test("multihash: SCALE codec, serde helpers, cross-capacity equality, and arbitrary", () => {
    const mh1 = Multihash.wrap32(CODE_SHA2_256, "hello world").value;
    const mh2 = Multihash.wrap(CODE_SHA2_256, "hello world").value;
    expect(mh1.eql(mh2)).toBe(true);
    expect(mh1.hash() == mh2.hash()).toBe(true);

    // SCALE roundtrip
    let scale_buf: CpVec<u8> = CpVec<u8>.new();
    defer scale_buf.deinit();
    mh1.encodeScale(&scale_buf);
    let sr = SliceReader.new(scale_buf.asSlice());
    const dec_scale = Multihash.decodeScale(&sr, 32);
    expect(dec_scale.ok).toBe(true);
    expect(dec_scale.value.eql(mh1)).toBe(true);

    // Serde bytes roundtrip
    let ser_buf: CpVec<u8> = CpVec<u8>.new();
    defer ser_buf.deinit();
    expect(serializeBytes(mh1, &ser_buf)).toBe(true);
    const des_res = deserializeSeq(32, ser_buf.asSlice());
    expect(des_res.ok).toBe(true);
    expect(des_res.value.eql(mh1)).toBe(true);

    // Arbitrary generator
    const arb1 = arbitraryFromSeed(32, 42);
    expect(arb1.size() <= 32).toBe(true);
    const raw: [9]u8 = [2, 4, 13, 5, 6, 7, 8, 9, 6];
    const arb2 = arbitraryFromUnstructured(16, &raw);
    expect(arb2.ok).toBe(true);
});
