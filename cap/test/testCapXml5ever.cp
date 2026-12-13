// Integration tests for @cap/xml5ever — native Rust Servo XML5 streaming parser

const std = @import("std");
import { test, expect } from "cap:test";
import { version, tokenize, extractText } from "@cap/xml5ever";

fn main() {
    test("1. @cap/xml5ever — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "xml5ever-")).toBe(true);
    });

    test("2. @cap/xml5ever — tokenize XML elements, attributes & comments", () => {
        const xml = "<?xml version=\"1.0\"?><book id=\"42\"><!-- note --><title>CP Guide</title><br/></book>";

        const tokens = tokenize(std.heap.page_allocator, xml) catch unreachable;
        defer std.heap.page_allocator.free(tokens);

        expect(std.mem.indexOf(u8, tokens, "START book id=\"42\"") != null).toBe(true);
        expect(std.mem.indexOf(u8, tokens, "COMMENT  note ") != null).toBe(true);
        expect(std.mem.indexOf(u8, tokens, "START title") != null).toBe(true);
        expect(std.mem.indexOf(u8, tokens, "TEXT CP Guide") != null).toBe(true);
        expect(std.mem.indexOf(u8, tokens, "EMPTY br") != null).toBe(true);
        expect(std.mem.indexOf(u8, tokens, "END book") != null).toBe(true);
    });

    test("3. @cap/xml5ever — extractText concatenates character data", () => {
        const xml = "<root><a>Hello </a><b>XML5</b>!</root>";

        const text = extractText(std.heap.page_allocator, xml) catch unreachable;
        defer std.heap.page_allocator.free(text);

        expect(std.mem.eql(u8, text, "Hello XML5!")).toBe(true);
    });
}
