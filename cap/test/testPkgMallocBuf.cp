// Tests for malloc-buf (crates.io/malloc_buf@1.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Malloc,
    MallocSlice,
    MallocStr,
    DUMMY_PTR_ADDR,
    validateUtf8,
} from "malloc-buf";

test("malloc-buf: null 0-length slice and non-empty slice", () => {
    const alloc = std.testing.allocator;

    let empty = MallocSlice<u32>.fromArray(null, 0, null);
    defer empty.deinit();
    expect(empty.len() == 0).toBe(true);
    expect(empty.isEmpty()).toBe(true);
    expect(empty.deref().len == 0).toBe(true);
    expect(DUMMY_PTR_ADDR == 1).toBe(true);

    const src: [3]i32 = [1, 2, 3];
    let buf = try MallocSlice<i32>.fromSliceAlloc(alloc, src[0..3]);
    defer buf.deinit();
    expect(buf.len() == 3).toBe(true);
    expect(buf.deref()[0] == 1).toBe(true);
    expect(buf.deref()[1] == 2).toBe(true);
    expect(buf.deref()[2] == 3).toBe(true);
});

test("malloc-buf: single value and C string", () => {
    const alloc = std.testing.allocator;

    let m = try Malloc<i32>.fromAlloc(alloc, 42);
    defer m.deinit();
    expect(m.get() == 42).toBe(true);

    let s = try MallocStr.fromCStrAlloc(alloc, "hey\x00ignored");
    defer s.deinit();
    expect(std.mem.eql(u8, s.deref(), "hey")).toBe(true);
    expect(s.len() == 3).toBe(true);

    expect(validateUtf8("hello")).toBe(true);
    const bad: [2]u8 = [0xFF, 0xFE];
    expect(validateUtf8(bad[0..2])).toBe(false);
});
