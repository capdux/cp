// Integration tests for @cap/usvg — native Rust usvg SVG parser & simplifier

const std = @import("std");
import { test, expect } from "cap:test";
import { version, simplify, getSize } from "@cap/usvg";

fn main() {
    test("1. @cap/usvg — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "usvg-")).toBe(true);
    });

    test("2. @cap/usvg — simplify SVG shapes into resolved paths", () => {
        const raw_svg =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"120\" height=\"80\">" ++
            "<rect x=\"10\" y=\"10\" width=\"100\" height=\"60\" fill=\"red\"/>" ++
            "<circle cx=\"60\" cy=\"40\" r=\"20\" fill=\"blue\"/>" ++
            "</svg>";

        const out = simplify(std.heap.page_allocator, raw_svg) catch unreachable;
        defer std.heap.page_allocator.free(out);

        expect(out.len > 0).toBe(true);
        expect(std.mem.indexOf(u8, out, "<svg") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "<path") != null).toBe(true);
        expect(std.mem.indexOf(u8, out, "#ff0000") != null).toBe(true);
    });

    test("3. @cap/usvg — getSize resolves viewport dimensions", () => {
        const raw_svg =
            "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 240 160\" width=\"240\" height=\"160\">" ++
            "<rect width=\"240\" height=\"160\" fill=\"green\"/>" ++
            "</svg>";

        const sz = getSize(raw_svg) catch unreachable;
        expect(sz.width == 240.0).toBe(true);
        expect(sz.height == 160.0).toBe(true);
    });
}
