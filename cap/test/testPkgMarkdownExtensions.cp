// Tests for markdown-extensions (npm/markdown-extensions@2.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { markdownExtensions, isMarkdownExtension, isMarkdownPath } from "markdown-extensions";

test("markdown-extensions: canonical list matches upstream", () => {
    expect(markdownExtensions.len).toBe(8);
    expect(std.mem.eql(u8, markdownExtensions[0], "md")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[1], "markdown")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[2], "mdown")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[3], "mkdn")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[4], "mkd")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[5], "mdwn")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[6], "mkdown")).toBe(true);
    expect(std.mem.eql(u8, markdownExtensions[7], "ron")).toBe(true);
});

test("markdown-extensions: lookup helpers handle dots, case, and paths", () => {
    expect(isMarkdownExtension("md")).toBe(true);
    expect(isMarkdownExtension(".md")).toBe(true);
    expect(isMarkdownExtension("MARKDOWN")).toBe(true);
    expect(isMarkdownExtension(".MkDn")).toBe(true);
    expect(isMarkdownExtension("ron")).toBe(true);
    expect(isMarkdownExtension("txt")).toBe(false);
    expect(isMarkdownExtension("")).toBe(false);
    expect(isMarkdownExtension(".")).toBe(false);

    expect(isMarkdownPath("README.md")).toBe(true);
    expect(isMarkdownPath("/docs/guide/intro.MARKDOWN")).toBe(true);
    expect(isMarkdownPath("notes.mkdown")).toBe(true);
    expect(isMarkdownPath("src/main.cp")).toBe(false);
    expect(isMarkdownPath("Makefile")).toBe(false);
});
