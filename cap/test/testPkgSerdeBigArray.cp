// Tests for serde-big-array (crates.io/serde-big-array@0.5.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Array,
    BigArray,
    PartiallyInitialized,
    serializeBigArray,
    deserializeBigArray,
} from "serde-big-array";

test("serde-big-array: BigArray [64]u8 JSON round-trip", () => {
    const allocator = std.testing.allocator;
    let arr: [64]u8 = undefined;
    for (i of 0..64) {
        arr[i] = @intCast(i * 3 % 251);
    }

    const encoded = try BigArray(64, u8).serializeJson(allocator, &arr);
    defer allocator.free(encoded);

    const decoded = try BigArray(64, u8).deserializeJson(allocator, encoded);
    expect(std.mem.eql(u8, &arr, &decoded));
    expect(std.mem.eql(u8, BigArray(64, u8).expecting(), "an array of length 64"));
});

test("serde-big-array: Array(48, i32) wrapper operations and JSON round-trip", () => {
    const allocator = std.testing.allocator;
    let a = Array(48, i32).splat(7);
    a.set(0, -42);
    a.set(47, 999);
    expect(a.len() == 48);
    expect(a.get(0) == -42);
    expect(a.get(47) == 999);

    const json = try a.serializeJson(allocator);
    defer allocator.free(json);

    const b = try Array(48, i32).deserializeJson(allocator, json);
    expect(a.eql(b));
});

test("serde-big-array: nested Array(4, Array(40, u8)) and error handling", () => {
    const allocator = std.testing.allocator;
    let outer = Array(4, Array(40, u8)).default();
    for (r of 0..4) {
        let row = Array(40, u8).splat(@intCast(r + 10));
        outer.set(@as(usize, @intCast(r)), row);
    }

    const encoded = try outer.serializeJson(allocator);
    defer allocator.free(encoded);

    const decoded = try Array(4, Array(40, u8)).deserializeJson(allocator, encoded);
    expect(decoded.get(0).get(0) == 10);
    expect(decoded.get(3).get(39) == 13);

    // Wrong length & non-array inputs must return errors
    expect(std.meta.isError(BigArray(4, u8).deserializeJson(allocator, "[1,2,3]")));
    expect(std.meta.isError(BigArray(4, u8).deserializeJson(allocator, "[1,2,3,4,5]")));
    expect(std.meta.isError(BigArray(4, u8).deserializeJson(allocator, "{\"a\":1}")));
});

test("serde-big-array: top-level helpers and PartiallyInitialized", () => {
    const allocator = std.testing.allocator;
    let partial = PartiallyInitialized(u16, 3).init();
    expect(!partial.isComplete());
    try partial.push(10);
    try partial.push(20);
    expect(std.meta.isError(partial.assumeInit()));
    try partial.push(30);
    expect(partial.isComplete());
    const arr = try partial.assumeInit();
    expect(arr[0] == 10 and arr[1] == 20 and arr[2] == 30);

    const json = try serializeBigArray(3, u16, allocator, &arr);
    defer allocator.free(json);
    const back = try deserializeBigArray(3, u16, allocator, json);
    expect(std.mem.eql(u16, &arr, &back));
});
