// Integration tests for @cap/syntect — native Rust TextMate syntax highlighter

const std = @import("std");
import { test, expect } from "cap:test";
import { version, highlightHtml, listThemes } from "@cap/syntect";

fn main() {
    test("1. @cap/syntect — version & built-in themes", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "syntect-")).toBe(true);

        const themes = listThemes(std.heap.page_allocator) catch unreachable;
        defer std.heap.page_allocator.free(themes);

        expect(themes.len > 0).toBe(true);
        expect(std.mem.indexOf(u8, themes, "base16-ocean.dark") != null).toBe(true);
    });

    test("2. @cap/syntect — highlight Rust to HTML", () => {
        const rust_code = "pub fn main() { println!(\"hello cp\"); }\n";

        const html = highlightHtml(std.heap.page_allocator, rust_code, "rs", "base16-ocean.dark") catch unreachable;
        defer std.heap.page_allocator.free(html);

        expect(html.len > rust_code.len).toBe(true);
        expect(std.mem.indexOf(u8, html, "<pre") != null).toBe(true);
        expect(std.mem.indexOf(u8, html, "<span") != null).toBe(true);
        expect(std.mem.indexOf(u8, html, "hello cp") != null).toBe(true);
    });
}
