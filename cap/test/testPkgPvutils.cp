// Tests for pvutils (npm/pvutils@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ParamEntry,
    BufferCheckState,
    getUTCDate,
    getParametersValue,
    bufferToHexCodes,
    checkBufferParams,
    utilFromBase,
    utilToBase,
    utilConcatBuf,
    utilDecodeTC,
    utilEncodeTC,
    isEqualBuffer,
    padNumber,
    toBase64,
    fromBase64,
    nearestPowerOf2,
    clearProps,
} from "pvutils";

test("pvutils: hex, base64, padding, UTC & buffer checks", () => {
    const alloc = std.testing.allocator;

    expect(getUTCDate(1000, -60)).toBe(-3599000);

    const params: [2]ParamEntry = [
        ParamEntry { key: "a", value: "1" },
        ParamEntry { key: "b", value: "2" },
    ];
    expect(std.mem.eql(u8, getParametersValue(&params, "b", "x"), "2")).toBe(true);
    expect(std.mem.eql(u8, getParametersValue(&params, "c", "x"), "x")).toBe(true);

    const raw: [4]u8 = [0x01, 0xAB, 0x00, 0xFF];
    const hex1 = try bufferToHexCodes(alloc, &raw, 0, null, false);
    defer alloc.free(hex1);
    expect(std.mem.eql(u8, hex1, "01AB00FF")).toBe(true);

    const hex2 = try bufferToHexCodes(alloc, &raw, 1, 2, true);
    defer alloc.free(hex2);
    expect(std.mem.eql(u8, hex2, "AB 00")).toBe(true);

    let st = BufferCheckState {};
    expect(checkBufferParams(&st, &raw, 0, 4)).toBe(true);
    expect(checkBufferParams(&st, &raw, 2, 5)).toBe(false);
    expect(st.err_msg.len > 0).toBe(true);

    const padded = try padNumber(alloc, 42, 5);
    defer alloc.free(padded);
    expect(std.mem.eql(u8, padded, "00042")).toBe(true);

    const b64 = try toBase64(alloc, "hello", false, false, false);
    defer alloc.free(b64);
    expect(std.mem.eql(u8, b64, "aGVsbG8=")).toBe(true);

    const decoded = try fromBase64(alloc, b64, false, false);
    defer alloc.free(decoded);
    expect(isEqualBuffer(decoded, "hello")).toBe(true);

    expect(nearestPowerOf2(8)).toBe(3);
    expect(nearestPowerOf2(15)).toBe(4);
});

test("pvutils: base conversion, two's complement, concat & clearProps", () => {
    const alloc = std.testing.allocator;

    const b_arr = try utilToBase(alloc, 0x010203, 8, -1);
    defer alloc.free(b_arr);
    expect(b_arr.len).toBe(3);
    expect(utilFromBase(b_arr, 8)).toBe(0x010203);

    let warns = std.ArrayList([]const u8).empty;
    defer warns.deinit(alloc);
    const enc_pos = try utilEncodeTC(alloc, 128);
    defer alloc.free(enc_pos);
    expect(enc_pos.len).toBe(2);
    expect(enc_pos[0]).toBe(0x00);
    expect(enc_pos[1]).toBe(0x80);
    expect(try utilDecodeTC(alloc, enc_pos, &warns)).toBe(128);

    const enc_neg = try utilEncodeTC(alloc, -129);
    defer alloc.free(enc_neg);
    expect(try utilDecodeTC(alloc, enc_neg, &warns)).toBe(-129);

    const parts: [2][]const u8 = ["ab", "cde"];
    const joined = try utilConcatBuf(alloc, &parts);
    defer alloc.free(joined);
    expect(isEqualBuffer(joined, "abcde")).toBe(true);

    let list = std.ArrayList(ParamEntry).empty;
    defer list.deinit(alloc);
    try list.append(alloc, ParamEntry { key: "k1", value: "v1" });
    try list.append(alloc, ParamEntry { key: "k2", value: "v2" });
    const drop: [1][]const u8 = ["k1"];
    clearProps(&list, &drop);
    expect(list.items.len).toBe(1);
    expect(std.mem.eql(u8, list.items[0].key, "k2")).toBe(true);
});
