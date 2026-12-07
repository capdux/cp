// Tests for uid (npm/uid@2.0.2)
const std = @import("std");
import { test, expect } from "cap:test";
import { uid, uidSecure, uidSingle, DEFAULT_LENGTH } from "uid";

test("uid: default, secure, and single generators produce valid IDs", () => {
    const alloc = std.testing.allocator;
    expect(DEFAULT_LENGTH).toBe(11);

    const a = try uid(alloc, 0);
    defer alloc.free(a);
    expect(a.len).toBe(11);
    for (c of a) {
        expect((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')).toBe(true);
    }

    const b = try uidSecure(alloc, 25);
    defer alloc.free(b);
    expect(b.len).toBe(25);

    const s = try uidSingle(alloc, 16);
    defer alloc.free(s);
    expect(s.len).toBe(16);
    for (c of s) {
        expect((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')).toBe(true);
    }
});
