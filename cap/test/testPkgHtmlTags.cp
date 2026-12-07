// Tests for html-tags (npm/html-tags@5.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { htmlTags, voidHtmlTags, isHtmlTag, isVoidHtmlTag } from "html-tags";

test("html-tags: counts, endpoints, and membership checks", () => {
    expect(htmlTags.len).toBe(115);
    expect(voidHtmlTags.len).toBe(13);

    expect(std.mem.eql(u8, htmlTags[0], "a")).toBe(true);
    expect(std.mem.eql(u8, htmlTags[htmlTags.len - 1], "wbr")).toBe(true);
    expect(std.mem.eql(u8, voidHtmlTags[0], "area")).toBe(true);
    expect(std.mem.eql(u8, voidHtmlTags[voidHtmlTags.len - 1], "wbr")).toBe(true);

    // Standard tags including modern HTML5 tags in v5.1.0
    expect(isHtmlTag("div")).toBe(true);
    expect(isHtmlTag("search")).toBe(true);
    expect(isHtmlTag("selectedcontent")).toBe(true);
    expect(isHtmlTag("template")).toBe(true);
    expect(isHtmlTag("not-a-tag")).toBe(false);
    expect(isHtmlTag("DIV")).toBe(false);

    // Void tags
    expect(isVoidHtmlTag("br")).toBe(true);
    expect(isVoidHtmlTag("img")).toBe(true);
    expect(isVoidHtmlTag("input")).toBe(true);
    expect(isVoidHtmlTag("div")).toBe(false);
    expect(isVoidHtmlTag("span")).toBe(false);

    // Every void tag must also be a valid HTML tag
    for (tag of voidHtmlTags) {
        expect(isHtmlTag(tag)).toBe(true);
    }
});
