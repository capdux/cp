// KaTeX Auto-Render Delimiter Scanner & Mixed Text/Math Renderer
// Ported from contrib/auto-render/splitAtDelimiters.ts & auto-render.ts
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { SettingsOptions } from "./settings.cp";
import { renderToString } from "./katex.cp";
import { escapeHtml } from "./utils.cp";

pub struct DelimiterPair {
    left: []const u8,
    right: []const u8,
    display: bool,
}

pub const DEFAULT_DELIMITERS: [4]DelimiterPair = [
    DelimiterPair{ left: "$$", right: "$$", display: true },
    DelimiterPair{ left: "\\[", right: "\\]", display: true },
    DelimiterPair{ left: "\\(", right: "\\)", display: false },
    DelimiterPair{ left: "$", right: "$", display: false },
];

pub enum SegmentKind {
    text,
    math,
}

pub struct MathSegment {
    kind: SegmentKind,
    data: []const u8,
    rawData: []const u8,
    display: bool = false,
}

/// Find the closing delimiter index matching `rightDelim` starting at `startIndex`,
/// respecting escaped characters `\` and nested `{...}` brace depth.
pub fn findEndOfMath(delimiter: []const u8, text: []const u8, startIndex: usize): usize? {
    let index = startIndex;
    let braceLevel: usize = 0;
    const delimLen = delimiter.len;
    if (delimLen == 0) return null;

    while (index < text.len) {
        const ch = text[index];
        if (braceLevel == 0 && index + delimLen <= text.len && std.mem.eql(u8, text[index .. index + delimLen], delimiter)) {
            return index;
        } else if (ch == '\\') {
            index += 1;
        } else if (ch == '{') {
            braceLevel += 1;
        } else if (ch == '}' && braceLevel > 0) {
            braceLevel -= 1;
        }
        index += 1;
    }
    return null;
}

/// Split a text string into alternating text and math segments for a single delimiter pair.
pub fn splitWithSingleDelimiter(
    allocator: std.mem.Allocator,
    input: []const MathSegment,
    delim: DelimiterPair,
): ![]MathSegment {
    let out = std.ArrayListUnmanaged(MathSegment).empty;
    errdefer out.deinit(allocator);

    for (seg of input) {
        if (seg.kind != .text) {
            try out.append(allocator, seg);
            continue;
        }
        const text = seg.data;
        let pos: usize = 0;

        while (pos < text.len) {
            const foundOpt = std.mem.indexOfPos(u8, text, pos, delim.left);
            if (foundOpt == null) {
                if (pos < text.len) {
                    try out.append(allocator, MathSegment{
                        kind: .text,
                        data: text[pos..],
                        rawData: text[pos..],
                        display: false,
                    });
                }
                break;
            }
            const found = foundOpt.?;
            // Skip escaped delimiter (preceded by odd number of backslashes)
            if (found > 0 && text[found - 1] == '\\' && !std.mem.startsWith(u8, delim.left, "\\")) {
                const afterLeft = found + delim.left.len;
                try out.append(allocator, MathSegment{
                    kind: .text,
                    data: text[pos..afterLeft],
                    rawData: text[pos..afterLeft],
                    display: false,
                });
                pos = afterLeft;
                continue;
            }

            const mathStart = found + delim.left.len;
            const endOpt = findEndOfMath(delim.right, text, mathStart);
            if (endOpt == null) {
                try out.append(allocator, MathSegment{
                    kind: .text,
                    data: text[pos..],
                    rawData: text[pos..],
                    display: false,
                });
                break;
            }
            const mathEnd = endOpt.?;

            if (found > pos) {
                try out.append(allocator, MathSegment{
                    kind: .text,
                    data: text[pos..found],
                    rawData: text[pos..found],
                    display: false,
                });
            }

            const rawEnd = mathEnd + delim.right.len;
            try out.append(allocator, MathSegment{
                kind: .math,
                data: text[mathStart..mathEnd],
                rawData: text[found..rawEnd],
                display: delim.display,
            });
            pos = rawEnd;
        }
    }

    return try out.toOwnedSlice(allocator);
}

/// Split a mixed prose + LaTeX string using a list of `DelimiterPair` rules.
pub fn splitAtDelimiters(
    allocator: std.mem.Allocator,
    text: []const u8,
    delimiters: []const DelimiterPair,
): ![]MathSegment {
    let current = try unsafe { allocator.alloc(MathSegment, 1) };
    current[0] = MathSegment{
        kind: .text,
        data: text,
        rawData: text,
        display: false,
    };

    for (delim of delimiters) {
        const next = try splitWithSingleDelimiter(allocator, current, delim);
        unsafe { allocator.free(current); }
        current = next;
    }
    return current;
}

/// Render all embedded LaTeX math segments in a plain text string into HTML.
pub fn renderMathInText(
    allocator: std.mem.Allocator,
    text: []const u8,
    delimiters: []const DelimiterPair,
    baseOpts: SettingsOptions,
): ![]u8 {
    const segments = try splitAtDelimiters(allocator, text, delimiters);
    defer { unsafe { allocator.free(segments); } }

    let out = OwnedBytes.init(allocator);

    for (seg of segments) {
        if (seg.kind == .text) {
            const esc = try escapeHtml(allocator, seg.data);
            defer { unsafe { allocator.free(esc); } }
            try out.appendSlice(esc);
        } else {
            const opts = SettingsOptions{
                displayMode: seg.display,
                output: baseOpts.output,
                leqno: baseOpts.leqno,
                fleqn: baseOpts.fleqn,
                throwOnError: baseOpts.throwOnError,
                errorColor: baseOpts.errorColor,
                macros: baseOpts.macros,
                minRuleThickness: baseOpts.minRuleThickness,
                colorIsTextColor: baseOpts.colorIsTextColor,
                maxSize: baseOpts.maxSize,
                maxExpand: baseOpts.maxExpand,
                strict: baseOpts.strict,
                trust: baseOpts.trust,
                globalGroup: baseOpts.globalGroup,
            };
            const rendered = try renderToString(allocator, seg.data, opts);
            defer { unsafe { allocator.free(rendered); } }
            try out.appendSlice(rendered);
        }
    }

    return try out.toOwnedSlice();
}
