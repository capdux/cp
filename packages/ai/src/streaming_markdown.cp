// Streaming Markdown & Artifact / Code-Block Extractor
// Incrementally parses fenced code blocks, headings, and XML-like <artifact> / <thinking>
// sections emitted by LLMs in streaming UI applications.

import { strEq } from "cap:ascii";
import { trimWhitespace, startsWith } from "./util.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct ExtractedCodeBlock {
    language: string = "",
    code: string = "",
}

pub fn extractMarkdownCodeBlocks(allocator: std.mem.Allocator, markdown: string): ![]ExtractedCodeBlock {
    let out = std.ArrayListUnmanaged(ExtractedCodeBlock).empty;
    errdefer out.deinit(allocator);

    let in_fence: bool = false;
    let cur_lang: string = "";
    let code_buf = OwnedBytes.init(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= markdown.len) {
        if (i == markdown.len || markdown[i] == '\n') {
            let raw_line = markdown[start..i];
            let trimmed = trimWhitespace(raw_line);
            if (startsWith(trimmed, "```")) {
                if (!in_fence) {
                    in_fence = true;
                    cur_lang = trimWhitespace(trimmed[3..]);
                    code_buf.clearRetainingCapacity();
                } else {
                    in_fence = false;
                    try out.append(allocator, ExtractedCodeBlock{
                        language: cur_lang,
                        code: try unsafe { allocator.dupe(u8, code_buf.items) },
                    });
                    cur_lang = "";
                    code_buf.clearRetainingCapacity();
                }
            } else if (in_fence) {
                if (code_buf.items.len > 0) try code_buf.appendByte('\n');
                try code_buf.appendSlice(raw_line);
            }
            start = i + 1;
        }
        i += 1;
    }

    if (in_fence && code_buf.items.len > 0) {
        try out.append(allocator, ExtractedCodeBlock{
            language: cur_lang,
            code: try unsafe { allocator.dupe(u8, code_buf.items) },
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub struct ExtractedXmlBlock {
    tag: string = "",
    content: string = "",
}

pub fn extractXmlTaggedBlocks(
    allocator: std.mem.Allocator,
    input: string,
    tag_name: string
): ![]ExtractedXmlBlock {
    let open_tag = try std.fmt.allocPrint(allocator, "<{s}>", .{tag_name});
    defer { unsafe { allocator.free(open_tag); } }
    let close_tag = try std.fmt.allocPrint(allocator, "</{s}>", .{tag_name});
    defer { unsafe { allocator.free(close_tag); } }

    let out = std.ArrayListUnmanaged(ExtractedXmlBlock).empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        let op = std.mem.indexOfPos(u8, input, pos, open_tag) orelse break;
        let body_start = op + open_tag.len;
        let cp = std.mem.indexOfPos(u8, input, body_start, close_tag) orelse {
            try out.append(allocator, ExtractedXmlBlock{
                tag: tag_name,
                content: trimWhitespace(input[body_start..]),
            });
            break;
        };
        try out.append(allocator, ExtractedXmlBlock{
            tag: tag_name,
            content: trimWhitespace(input[body_start..cp]),
        });
        pos = cp + close_tag.len;
    }
    return try out.toOwnedSlice(allocator);
}

pub struct MarkdownHeading {
    level: u8 = 1,
    text: string = "",
}

pub fn extractMarkdownHeadings(allocator: std.mem.Allocator, markdown: string): ![]MarkdownHeading {
    let out = std.ArrayListUnmanaged(MarkdownHeading).empty;
    errdefer out.deinit(allocator);

    let in_fence: bool = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= markdown.len) {
        if (i == markdown.len || markdown[i] == '\n') {
            let line = trimWhitespace(markdown[start..i]);
            if (startsWith(line, "```")) {
                in_fence = !in_fence;
            } else if (!in_fence && line.len > 1 && line[0] == '#') {
                let lvl: u8 = 0;
                while (lvl < 6 && lvl < line.len && line[lvl] == '#') {
                    lvl += 1;
                }
                if (lvl < line.len && line[lvl] == ' ') {
                    try out.append(allocator, MarkdownHeading{
                        level: lvl,
                        text: trimWhitespace(line[lvl + 1 ..]),
                    });
                }
            }
            start = i + 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
