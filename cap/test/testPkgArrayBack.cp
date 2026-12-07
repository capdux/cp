// Tests for array-back (npm/array-back@6.2.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    ArrayInput,
    arrayify,
    fromScalar,
    fromOptional,
    fromSlice,
    fromOptionalSlice,
} from "array-back";

test("array-back: arrayify handles none, single, and many", () => {
    const alloc = std.testing.allocator;
    const In = ArrayInput(i32);

    const a = try arrayify(i32, alloc, In { .none = {} });
    defer alloc.free(a);
    expect(a.len).toBe(0);

    const b = try arrayify(i32, alloc, In { .single = 42 });
    defer alloc.free(b);
    expect(b.len).toBe(1);
    expect(b[0]).toBe(42);

    const src: [3]i32 = [1, 2, 3];
    const c = try arrayify(i32, alloc, In { .many = src[0..] });
    defer alloc.free(c);
    expect(c.len).toBe(3);
    expect(c[0]).toBe(1);
    expect(c[2]).toBe(3);
});

test("array-back: convenience helpers fromScalar, fromOptional, fromSlice", () => {
    const alloc = std.testing.allocator;

    const s = try fromScalar(i32, alloc, 7);
    defer alloc.free(s);
    expect(s.len).toBe(1);
    expect(s[0]).toBe(7);

    const none_val: i32? = null;
    const o1 = try fromOptional(i32, alloc, none_val);
    defer alloc.free(o1);
    expect(o1.len).toBe(0);

    const some_val: i32? = 9;
    const o2 = try fromOptional(i32, alloc, some_val);
    defer alloc.free(o2);
    expect(o2.len).toBe(1);
    expect(o2[0]).toBe(9);

    const data: [2]u8 = [10, 20];
    const sl = try fromSlice(u8, alloc, data[0..]);
    defer alloc.free(sl);
    expect(sl.len).toBe(2);
    expect(sl[1]).toBe(20);

    const opt_sl: ([]const u8)? = null;
    const os = try fromOptionalSlice(u8, alloc, opt_sl);
    defer alloc.free(os);
    expect(os.len).toBe(0);
});
