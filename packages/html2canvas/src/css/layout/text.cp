// Text layout, line breaking, grapheme segmentation & text-transform (port of css/layout/text.ts)
const std = @import("std");
import { Bounds } from "./bounds.cp";
import { TextTransform, WordBreak, OverflowWrap } from "../property_descriptors.cp";

pub struct TextBounds {
    pub text: []const u8,
    pub bounds: Bounds,
    pub owned: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.text.len > 0) {
            unsafe { alloc.free(_.text); }
            _.text = "";
            _.owned = false;
        }
    }
}

pub fn applyTextTransform(alloc: std.mem.Allocator, text: []const u8, transform: TextTransform): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, text) };
    if (transform == TextTransform.None) return out;

    if (transform == TextTransform.Uppercase) {
        let i: usize = 0;
        while (i < out.len) {
            if (out[i] >= 'a' && out[i] <= 'z') {
                out[i] -= 32;
            }
            i += 1;
        }
        return out;
    }
    if (transform == TextTransform.Lowercase) {
        let i: usize = 0;
        while (i < out.len) {
            if (out[i] >= 'A' && out[i] <= 'Z') {
                out[i] += 32;
            }
            i += 1;
        }
        return out;
    }
    // Capitalize
    let in_word = false;
    let i: usize = 0;
    while (i < out.len) {
        const c = out[i];
        const is_alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        if (is_alpha) {
            if (!in_word && c >= 'a' && c <= 'z') {
                out[i] = c - 32;
            }
            in_word = true;
        } else {
            in_word = false;
        }
        i += 1;
    }
    return out;
}

pub fn segmentGraphemes(alloc: std.mem.Allocator, text: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(text[i]) catch 1;
        const end = if (i + seq_len <= text.len) i + seq_len else text.len;
        try out.append(alloc, text[i..end]);
        i = end;
    }
    return out;
}

pub fn breakText(alloc: std.mem.Allocator, text: []const u8, word_break: WordBreak, overflow_wrap: OverflowWrap, letter_spacing: f64): !std.ArrayListUnmanaged([]const u8) {
    if (letter_spacing != 0.0 || word_break == WordBreak.BreakAll || overflow_wrap == OverflowWrap.BreakWord) {
        return try segmentGraphemes(alloc, text);
    }
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(alloc);

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        const c = text[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '-') {
            const end = i + 1;
            if (end > start) {
                try out.append(alloc, text[start..end]);
            }
            start = end;
        }
        i += 1;
    }
    if (start < text.len) {
        try out.append(alloc, text[start..]);
    }
    return out;
}

pub fn layoutTextBounds(
    alloc: std.mem.Allocator,
    raw_text: []const u8,
    container_bounds: Bounds,
    font_size: f64,
    line_height: f64,
    letter_spacing: f64,
    transform: TextTransform,
    word_break: WordBreak,
    overflow_wrap: OverflowWrap,
): !std.ArrayListUnmanaged(TextBounds) {
    let out = std.ArrayListUnmanaged(TextBounds).empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) {
            out.items[k].deinit(alloc);
            k += 1;
        }
        out.deinit(alloc);
    }

    const transformed = try applyTextTransform(alloc, raw_text, transform);
    defer { unsafe { alloc.free(transformed); } }

    let segments = try breakText(alloc, transformed, word_break, overflow_wrap, letter_spacing);
    defer segments.deinit(alloc);

    const char_w = font_size * 0.6;
    const max_w = if (container_bounds.width > 0.0) container_bounds.width else 10000.0;
    let cur_x = container_bounds.left;
    let cur_y = container_bounds.top;

    for (seg of segments.items) {
        if (seg.len == 0) continue;
        const seg_w = (seg.len as f64) * (char_w + letter_spacing);
        if (cur_x > container_bounds.left && (cur_x - container_bounds.left) + seg_w > max_w) {
            cur_x = container_bounds.left;
            cur_y += line_height;
        }
        const copy = try unsafe { alloc.dupe(u8, seg) };
        errdefer { unsafe { alloc.free(copy); } }
        try out.append(alloc, TextBounds {
            text: copy,
            bounds: Bounds.init(cur_x, cur_y, seg_w, line_height),
            owned: true,
        });
        cur_x += seg_w;
    }
    return out;
}
