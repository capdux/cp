// Tests for minipass-sized (npm/minipass-sized@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { MinipassSized, SizeError, SizedError } from "minipass-sized";

test("minipass-sized: accepts exact expected byte count", () => {
    let s = try MinipassSized.init(11, false);
    expect(try s.write("hello ")).toBe(true);
    expect(try s.write("world")).toBe(true);
    try s.end();
    expect(s.isEnded()).toBe(true);
    expect(s.found).toBe(11);
    expect(s.lastSizeError() == null).toBe(true);

    let out: [32]u8 = undefined;
    const n = s.read(&out);
    expect(out[0..n]).toBe("hello world");
});

test("minipass-sized: rejects overflow on write with SizeError", () => {
    const alloc = std.testing.allocator;
    let s = try MinipassSized.init(5, false);
    expect(try s.write("abc")).toBe(true);

    let got_bad = false;
    * = s.write("def") catch |e| {
        got_bad = e == SizedError.BadSize;
        expect(got_bad).toBe(true);
        const se = s.lastSizeError().?;
        expect(se.found).toBe(6);
        expect(se.expected).toBe(5);
        expect(se.code).toBe("EBADSIZE");
        expect(se.name).toBe("SizeError");

        const msg = try se.formatMessage(alloc);
        defer alloc.free(msg);
        expect(msg).toBe("Bad data size: expected 5 bytes, but got 6");
        return;
    };
    expect(false).toBe(true);
});

test("minipass-sized: rejects underflow on end and invalid init options", () => {
    let s = try MinipassSized.init(10, false);
    expect(try s.write("short")).toBe(true);
    let got_underflow = false;
    s.end() catch |e| {
        got_underflow = e == SizedError.BadSize;
    };
    expect(got_underflow).toBe(true);
    expect(s.lastSizeError().?.found).toBe(5);

    let got_neg = false;
    * = MinipassSized.init(-1, false) catch |e| {
        got_neg = e == SizedError.InvalidSize;
        let got_obj = false;
        * = MinipassSized.init(5, true) catch |e2| {
            got_obj = e2 == SizedError.ObjectModeNotSupported;
            expect(got_neg).toBe(true);
            expect(got_obj).toBe(true);
            return;
        };
        expect(false).toBe(true);
        return;
    };
    expect(false).toBe(true);
});
