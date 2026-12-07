// Source: npm/graphemer@1.4.0 (https://github.com/flmnt/graphemer, MIT) | Upstream LOC: 348 -> CP LOC: 368 (105.7%)
// Note: Reuses `unicode-segmentation` UAX #29 UCD tables instead of the 11,861-line generated JS if-tree.

const std = @import("std");
import { grapheme_category, GraphemeCat, decode_utf8_at } from "unicode-segmentation";

export { ClusterBreak, BreakType, EXTENDED_PICTOGRAPHIC } from "./boundaries.cp";
export { GraphemerHelper } from "./helper.cp";
export { GraphemerIterator, NextBreakFn } from "./iterator.cp";

import { ClusterBreak, BreakType, EXTENDED_PICTOGRAPHIC } from "./boundaries.cp";
import { GraphemerHelper } from "./helper.cp";
import { GraphemerIterator } from "./iterator.cp";

pub struct Graphemer {
    pub static fn init(): Graphemer {
        return Graphemer {};
    }

    /// Maps a Unicode scalar value to its UAX #29 `ClusterBreak` property via `unicode-segmentation`.
    pub static fn getGraphemeBreakProperty(code: u32): ClusterBreak {
        const cat = grapheme_category(code).cat;
        return switch (cat) {
            .GC_CR => .CR,
            .GC_LF => .LF,
            .GC_Control => .CONTROL,
            .GC_Extend => .EXTEND,
            .GC_Regional_Indicator => .REGIONAL_INDICATOR,
            .GC_SpacingMark => .SPACINGMARK,
            .GC_L => .L,
            .GC_V => .V,
            .GC_T => .T,
            .GC_LV => .LV,
            .GC_LVT => .LVT,
            .GC_Prepend => .PREPEND,
            .GC_ZWJ => .ZWJ,
            .GC_Any, .GC_Extended_Pictographic, .GC_InCB_Consonant => .OTHER,
        };
    }

    /// Returns `EXTENDED_PICTOGRAPHIC` if `code` has the UAX #29 Extended_Pictographic property,
    /// otherwise `ClusterBreak.OTHER` (as `u8`).
    pub static fn getEmojiProperty(code: u32): u8 {
        if (grapheme_category(code).cat == .GC_Extended_Pictographic) {
            return EXTENDED_PICTOGRAPHIC;
        }
        return @intFromEnum(ClusterBreak.OTHER);
    }

    /// Returns the UTF-8 byte offset of the next grapheme cluster break after `index`.
    pub static fn nextBreak(str: []const u8, index: usize): usize {
        if (index >= str.len) return str.len;
        const first = decode_utf8_at(str, index);
        const first_step: usize = if (first.len > 0) first.len else 1;
        if (index + first_step >= str.len) return str.len;

        const prev = Graphemer.getGraphemeBreakProperty(first.cp);
        const prev_emoji = Graphemer.getEmojiProperty(first.cp);

        let mid_buf: [64]ClusterBreak = undefined;
        let mid_emoji_buf: [64]u8 = undefined;
        let mid_len: usize = 0;

        let i: usize = index + first_step;
        while (i < str.len) {
            const cur = decode_utf8_at(str, i);
            const step: usize = if (cur.len > 0) cur.len else 1;
            const next_prop = Graphemer.getGraphemeBreakProperty(cur.cp);
            const next_emoji = Graphemer.getEmojiProperty(cur.cp);

            const decision = GraphemerHelper.shouldBreak(
                prev,
                mid_buf[0..mid_len],
                next_prop,
                prev_emoji,
                mid_emoji_buf[0..mid_len],
                next_emoji,
            );
            if (decision != .NotBreak) {
                return i;
            }
            if (mid_len < 64) {
                mid_buf[mid_len] = next_prop;
                mid_emoji_buf[mid_len] = next_emoji;
                mid_len += 1;
            }
            i += step;
        }
        return str.len;
    }

    /// Splits `str` into an owned slice of UTF-8 grapheme cluster slices.
    pub fn splitGraphemes(alloc: std.mem.Allocator, str: []const u8): ![][]const u8 {
        let res = std.ArrayList([]const u8).empty;
        errdefer res.deinit(alloc);
        let index: usize = 0;
        while (index < str.len) {
            const brk = Graphemer.nextBreak(str, index);
            try res.append(alloc, str[index..brk]);
            index = brk;
        }
        return try res.toOwnedSlice(alloc);
    }

    /// Returns a lazy `GraphemerIterator` over grapheme clusters in `str`.
    pub fn iterateGraphemes(str: []const u8): GraphemerIterator {
        return GraphemerIterator.init(str, Graphemer.nextBreak);
    }

    /// Returns the number of grapheme clusters in `str`.
    pub fn countGraphemes(str: []const u8): usize {
        let count: usize = 0;
        let index: usize = 0;
        while (index < str.len) {
            index = Graphemer.nextBreak(str, index);
            count += 1;
        }
        return count;
    }
}
