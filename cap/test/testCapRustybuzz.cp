// Integration tests for @cap/rustybuzz — native Rust HarfBuzz-compatible OpenType text shaper

const std = @import("std");
import { test, expect } from "cap:test";
import { version, shapeTsv, measure } from "@cap/rustybuzz";

fn testIo(): std.Io {
    return std.Io.Threaded.global_single_threaded.io();
}

fn main() {
    test("1. @cap/rustybuzz — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "rustybuzz-")).toBe(true);
    });

    test("2. @cap/rustybuzz — shape & measure UTF-8 text with TrueType font", () => {
        const font_bytes: []u8 = std.Io.Dir.cwd().readFileAlloc(
            testIo(),
            "/usr/share/fonts/google-noto-vf/NotoSans[wght].ttf",
            std.heap.page_allocator,
            .limited(4 * 1024 * 1024),
        ) catch unreachable;
        defer std.heap.page_allocator.free(font_bytes);

        const metrics = measure(font_bytes, 0, "Hello CP") catch unreachable;
        expect(metrics.glyph_count == 8).toBe(true);
        expect(metrics.total_x_advance > 0).toBe(true);
        expect(metrics.units_per_em > 0).toBe(true);

        const tsv = shapeTsv(std.heap.page_allocator, font_bytes, 0, "AVATAR") catch unreachable;
        defer std.heap.page_allocator.free(tsv);

        expect(tsv.len > 0).toBe(true);
        expect(std.mem.indexOf(u8, tsv, "\t") != null).toBe(true);
    });
}
