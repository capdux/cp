// Tests for uint8array-extras (npm uint8array-extras@1.6.0 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Base64Options,
    ByteSourceKind,
    ByteSource,
    isUint8Array,
    isArrayBuffer,
    assertUint8Array,
    assertUint8ArrayOrArrayBuffer,
    toUint8Array,
    concatUint8Arrays,
    areUint8ArraysEqual,
    compareUint8Arrays,
    uint8ArrayToString,
    stringToUint8Array,
    uint8ArrayToBase64,
    base64ToUint8Array,
    stringToBase64,
    base64ToString,
    uint8ArrayToHex,
    hexToUint8Array,
    getUintBE,
    indexOf,
    includes,
} from "../../packages/uint8array-extras/src/index.cp";

test("1. uint8array-extras — type guards, concat, equal & compare", () => {
    const alloc = std.heap.page_allocator;

    const s_u8 = ByteSource { kind: ByteSourceKind.Uint8Array, bytes: "abc" };
    const s_ab = ByteSource { kind: ByteSourceKind.ArrayBuffer, bytes: "def" };
    const s_other = ByteSource { kind: ByteSourceKind.Other, bytes: "" };

    expect(isUint8Array(s_u8)).toBe(true);
    expect(isUint8Array(s_ab)).toBe(false);
    expect(isArrayBuffer(s_ab)).toBe(true);
    assertUint8Array(s_u8)?;
    assertUint8ArrayOrArrayBuffer(s_ab)?;
    const raw = toUint8Array(s_ab)?;
    expect(std.mem.eql(u8, raw, "def")).toBe(true);
    expect(isUint8Array(s_other)).toBe(false);

    const parts: [3][]const u8 = ["foo", "-", "bar"];
    const joined = concatUint8Arrays(alloc, parts[0..3], null)?;
    defer alloc.free(joined);
    expect(std.mem.eql(u8, joined, "foo-bar")).toBe(true);

    expect(areUint8ArraysEqual("hello", "hello")).toBe(true);
    expect(areUint8ArraysEqual("hello", "world")).toBe(false);
    expect(areUint8ArraysEqual("hi", "h")).toBe(false);

    expect(compareUint8Arrays("abc", "abc")).toEqual(0);
    expect(compareUint8Arrays("abc", "abd")).toEqual(-1);
    expect(compareUint8Arrays("abd", "abc")).toEqual(1);
    expect(compareUint8Arrays("ab", "abc")).toEqual(-1);
    expect(compareUint8Arrays("abc", "ab")).toEqual(1);
});

test("2. uint8array-extras — Base64, Base64URL, String & Hex round-trips", () => {
    const alloc = std.heap.page_allocator;

    const bytes = stringToUint8Array(alloc, "Hello, CP!")?;
    defer alloc.free(bytes);
    const str = uint8ArrayToString(alloc, bytes)?;
    defer alloc.free(str);
    expect(std.mem.eql(u8, str, "Hello, CP!")).toBe(true);

    const b64 = stringToBase64(alloc, "Hello, CP!", Base64Options {})?;
    defer alloc.free(b64);
    expect(std.mem.eql(u8, b64, "SGVsbG8sIENQIQ==")).toBe(true);

    const decoded = base64ToString(alloc, b64)?;
    defer alloc.free(decoded);
    expect(std.mem.eql(u8, decoded, "Hello, CP!")).toBe(true);

    // URL-safe base64 (replaces +/ with -_ and strips =)
    const bin: [3]u8 = [0xFB, 0xFF, 0xBF];
    const b64url = uint8ArrayToBase64(alloc, bin[0..3], Base64Options { urlSafe: true })?;
    defer alloc.free(b64url);
    expect(std.mem.eql(u8, b64url, "-_-_")).toBe(true);

    const decBin = base64ToUint8Array(alloc, b64url)?;
    defer alloc.free(decBin);
    expect(areUint8ArraysEqual(decBin, bin[0..3])).toBe(true);

    // Hex encoding & decoding
    const sample: [4]u8 = [0xDE, 0xAD, 0xBE, 0xEF];
    const hex = uint8ArrayToHex(alloc, sample[0..4])?;
    defer alloc.free(hex);
    expect(std.mem.eql(u8, hex, "deadbeef")).toBe(true);

    const fromHex = hexToUint8Array(alloc, "DeAdBeEf")?;
    defer alloc.free(fromHex);
    expect(areUint8ArraysEqual(fromHex, sample[0..4])).toBe(true);
});

test("3. uint8array-extras — getUintBE, indexOf & includes", () => {
    const b1: [1]u8 = [0x2A];
    const b2: [2]u8 = [0x01, 0x02];
    const b3: [3]u8 = [0x01, 0x02, 0x03];
    const b4: [4]u8 = [0x01, 0x02, 0x03, 0x04];
    const b5: [5]u8 = [0x01, 0x00, 0x00, 0x00, 0x02];
    const b6: [6]u8 = [0x00, 0x01, 0x00, 0x00, 0x00, 0x03];
    const b7: [7]u8 = [0, 0, 0, 0, 0, 0, 0];

    expect(getUintBE(b1[0..1]) ?? 0).toEqual(0x2A);
    expect(getUintBE(b2[0..2]) ?? 0).toEqual(0x0102);
    expect(getUintBE(b3[0..3]) ?? 0).toEqual(0x010203);
    expect(getUintBE(b4[0..4]) ?? 0).toEqual(0x01020304);
    expect(getUintBE(b5[0..5]) ?? 0).toEqual(0x0100000002);
    expect(getUintBE(b6[0..6]) ?? 0).toEqual(0x000100000003);
    expect(getUintBE(b7[0..7]) == null).toBe(true);

    expect(indexOf("hello world", "world")).toEqual(6);
    expect(indexOf("hello world", "xyz")).toEqual(-1);
    expect(indexOf("hello", "")).toEqual(-1);
    expect(indexOf("hi", "hello")).toEqual(-1);

    expect(includes("hello world", "lo wo")).toBe(true);
    expect(includes("hello world", "nope")).toBe(false);
    expect(includes("hello", "")).toBe(false);
});
