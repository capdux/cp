// cap/test/testPkgSerdeNanos.cp — Tests for serde-nanos package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Duration,
    SignedDuration,
    JsonSerializer,
    JsonDeserializer,
    serializeDuration,
    serializeOptionDuration,
    serializeSliceDuration,
    serializeSignedDuration,
    serializeOptionSignedDuration,
    serializeSliceSignedDuration,
    deserializeDuration,
    deserializeOptionDuration,
    deserializeVecDuration,
    deserializeSignedDuration,
    deserializeOptionSignedDuration,
    deserializeVecSignedDuration,
    toJson,
    fromJson,
} from "serde-nanos";

test("serde-nanos: Duration roundtrip", () => {
    const alloc = std.testing.allocator;
    const d = Duration.new(1, 500_000_000);
    const encoded = try toJson(alloc, d);
    defer alloc.free(encoded);
    expect(std.mem.eql(u8, encoded, "1500000000")).toBe(true);

    const decoded = try fromJson(encoded);
    expect(decoded.eql(d)).toBe(true);
    expect(decoded.asSecs()).toBe(1);
    expect(decoded.subsecNanos()).toBe(500_000_000);
});

test("serde-nanos: Option<Duration> and Vec<Duration>", () => {
    const alloc = std.testing.allocator;

    let ser_none = JsonSerializer.init(alloc);
    defer ser_none.deinit();
    try serializeOptionDuration(null, &ser_none);
    const none_str = try ser_none.toOwnedSlice();
    defer alloc.free(none_str);
    expect(std.mem.eql(u8, none_str, "null")).toBe(true);

    let de_none = JsonDeserializer.init(none_str);
    const parsed_none = try deserializeOptionDuration(&de_none);
    expect(parsed_none == null).toBe(true);

    const arr: [2]Duration = [Duration.fromMillis(10), Duration.fromMicros(250)];
    let ser_arr = JsonSerializer.init(alloc);
    defer ser_arr.deinit();
    try serializeSliceDuration(&arr, &ser_arr);
    const arr_str = try ser_arr.toOwnedSlice();
    defer alloc.free(arr_str);
    expect(std.mem.eql(u8, arr_str, "[10000000,250000]")).toBe(true);

    let de_arr = JsonDeserializer.init(arr_str);
    const parsed_arr = try deserializeVecDuration(alloc, &de_arr);
    defer alloc.free(parsed_arr);
    expect(parsed_arr.len).toBe(2);
    expect(parsed_arr[0].eql(arr[0])).toBe(true);
    expect(parsed_arr[1].eql(arr[1])).toBe(true);
});

test("serde-nanos: SignedDuration (chrono-compatible) negative values", () => {
    const alloc = std.testing.allocator;
    const neg = SignedDuration.nanoseconds(-42_000_000);
    let ser = JsonSerializer.init(alloc);
    defer ser.deinit();
    try serializeSignedDuration(neg, &ser);
    const s = try ser.toOwnedSlice();
    defer alloc.free(s);
    expect(std.mem.eql(u8, s, "-42000000")).toBe(true);

    let de = JsonDeserializer.init(s);
    const parsed = try deserializeSignedDuration(&de);
    expect(parsed.eql(neg)).toBe(true);

    const s_arr: [2]SignedDuration = [SignedDuration.nanoseconds(-5), SignedDuration.nanoseconds(10)];
    let ser2 = JsonSerializer.init(alloc);
    defer ser2.deinit();
    try serializeSliceSignedDuration(&s_arr, &ser2);
    const s2 = try ser2.toOwnedSlice();
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "[-5,10]")).toBe(true);

    let de2 = JsonDeserializer.init(s2);
    const parsed2 = try deserializeVecSignedDuration(alloc, &de2);
    defer alloc.free(parsed2);
    expect(parsed2.len).toBe(2);
    expect(parsed2[0].eql(s_arr[0])).toBe(true);
    expect(parsed2[1].eql(s_arr[1])).toBe(true);
});
