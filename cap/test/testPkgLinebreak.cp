// Tests for linebreak (npm/linebreak@2.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { LineBreaker, VERSION } from "linebreak";

test("linebreak: basic spaces, mandatory newlines, and CRLF", () => {
    expect(std.mem.eql(u8, VERSION, "18.0.0")).toBe(true);

    let lb = LineBreaker.init("foo bar\nbaz\r\nqux");
    const b1 = lb.nextSlice().?;
    expect(std.mem.eql(u8, b1.substring, "foo ")).toBe(true);
    expect(b1.required).toBe(false);

    const b2 = lb.nextSlice().?;
    expect(std.mem.eql(u8, b2.substring, "bar\n")).toBe(true);
    expect(b2.required).toBe(true);

    const b3 = lb.nextSlice().?;
    expect(std.mem.eql(u8, b3.substring, "baz\r\n")).toBe(true);
    expect(b3.required).toBe(true);

    const b4 = lb.nextSlice().?;
    expect(std.mem.eql(u8, b4.substring, "qux")).toBe(true);
    expect(b4.required).toBe(false);
    expect(lb.nextBreak() == null).toBe(true);
});

test("linebreak: hyphens, glue NBSP, numbers, and CJK ideographs", () => {
    // Hyphen allows break after, NBSP prevents break
    let lb1 = LineBreaker.init("well-known a\u{00A0}b");
    const s1 = lb1.nextSlice().?;
    expect(std.mem.eql(u8, s1.substring, "well-")).toBe(true);
    const s2 = lb1.nextSlice().?;
    expect(std.mem.eql(u8, s2.substring, "known ")).toBe(true);
    const s3 = lb1.nextSlice().?;
    expect(std.mem.eql(u8, s3.substring, "a\u{00A0}b")).toBe(true);
    expect(lb1.nextSlice() == null).toBe(true);

    // CJK breaks between ideographs
    let lb2 = LineBreaker.init("中文测试");
    let count: usize = 0;
    while (b := lb2.nextBreak()) {
        * = b;
        count += 1;
    }
    expect(count).toBe(4);

    // Empty string produces no breaks
    let lb3 = LineBreaker.init("");
    expect(lb3.nextBreak() == null).toBe(true);
});
