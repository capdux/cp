// Source: npm/comment-parser@1.4.11 (https://github.com/yavorskiy/comment-parser, MIT) | Upstream LOC: 1134 -> CP LOC: 1103 (97.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

export {
    BlockMarkers,
    DEFAULT_MARKERS,
    Spacing,
    ProblemCode,
    Problem,
    Tokens,
    Line,
    Spec,
    Block,
    ParseOptions,
    SplitPair,
    isSpaceChar,
    isSpaceStr,
    splitSpace,
    splitCR,
    trimStart,
    trimEnd,
    trimBoth,
    seedTokens,
    seedSpec,
    seedBlock,
    freeBlocks,
} from "./primitives.cp";

export {
    tokenizeTag,
    tokenizeType,
    tokenizeName,
    tokenizeDescription,
    joinDescriptions,
} from "./tokenizers.cp";

import {
    BlockMarkers,
    DEFAULT_MARKERS,
    Spacing,
    Tokens,
    Line,
    Spec,
    Block,
    ParseOptions,
    isSpaceStr,
    splitSpace,
    splitCR,
    trimEnd,
    seedTokens,
    seedSpec,
    seedBlock,
    countSubstring,
    hasTagPrefix,
    freeBlocks,
} from "./primitives.cp";

import {
    tokenizeTag,
    tokenizeType,
    tokenizeName,
    tokenizeDescription,
    joinDescriptions,
} from "./tokenizers.cp";

fn isEmptyComment(rest: []const u8, markers: BlockMarkers): bool {
    if (std.mem.indexOf(u8, markers.start, markers.end) != null) return false;
    if (rest.len <= 1) return false;
    if (end_rel := std.mem.indexOf(u8, rest[1..], markers.end)) {
        const end_pos = end_rel + 1;
        return end_pos < markers.start.len;
    }
    return false;
}

/// Extract raw JSDoc comment blocks from source text line by line.
fn extractRawBlocks(
    allocator: std.mem.Allocator,
    source: []const u8,
    opts: ParseOptions,
): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line)) {
    let blocks: std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line)) = .empty;
    errdefer {
        for (i of 0..blocks.items.len) blocks.items[i].deinit(allocator);
        blocks.deinit(allocator);
    }

    let current: std.ArrayListUnmanaged(Line) = .empty;
    errdefer current.deinit(allocator);
    let in_block = false;
    let line_num: usize = opts.start_line;

    let it = std.mem.splitScalar(u8, source, '\n');
    while (raw_line := it.next()) {
        let tok = seedTokens();
        const cr = splitCR(raw_line);
        tok.line_end = cr.left;
        const sp = splitSpace(cr.right);
        tok.start = sp.left;
        let rest = sp.right;

        if (
            !in_block and
            std.mem.startsWith(u8, rest, opts.markers.start) and
            !std.mem.startsWith(u8, rest, opts.markers.nostart) and
            !isEmptyComment(rest, opts.markers)
        ) {
            in_block = true;
            tok.delimiter = rest[0..opts.markers.start.len];
            rest = rest[opts.markers.start.len..];
            const pd = splitSpace(rest);
            tok.post_delimiter = pd.left;
            rest = pd.right;
        }

        if (!in_block) {
            line_num += 1;
            continue;
        }

        const trimmed_end = trimEnd(rest);
        const is_closed = std.mem.endsWith(u8, trimmed_end, opts.markers.end);

        if (
            tok.delimiter.len == 0 and
            std.mem.startsWith(u8, rest, opts.markers.delim) and
            !std.mem.startsWith(u8, rest, opts.markers.end)
        ) {
            tok.delimiter = opts.markers.delim;
            rest = rest[opts.markers.delim.len..];
            const pd = splitSpace(rest);
            tok.post_delimiter = pd.left;
            rest = pd.right;
        }

        if (is_closed) {
            const end_start = trimEnd(rest).len - opts.markers.end.len;
            tok.end = rest[end_start..];
            rest = rest[0..end_start];
        }

        tok.description = rest;
        try current.append(allocator, Line { number: line_num, source: raw_line, tokens: tok });
        line_num += 1;

        if (is_closed) {
            try blocks.append(allocator, current);
            current = .empty;
            in_block = false;
        }
    }

    current.deinit(allocator);
    return blocks;
}

/// Split a raw block's lines into section 0 (block description) + sections 1..N (individual @tags).
fn splitBlockSections(
    allocator: std.mem.Allocator,
    lines: []const Line,
    fence: []const u8,
): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line)) {
    let sections: std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line)) = .empty;
    errdefer {
        for (i of 0..sections.items.len) sections.items[i].deinit(allocator);
        sections.deinit(allocator);
    }

    try sections.append(allocator, .empty);
    let is_fenced = false;

    for (ln of lines) {
        if (!is_fenced and hasTagPrefix(ln.tokens.description)) {
            let new_sec: std.ArrayListUnmanaged(Line) = .empty;
            errdefer new_sec.deinit(allocator);
            try new_sec.append(allocator, ln);
            try sections.append(allocator, new_sec);
        } else {
            try sections.items[sections.items.len - 1].append(allocator, ln);
        }
        if (fence.len > 0 and (countSubstring(ln.tokens.description, fence) % 2) == 1) {
            is_fenced = !is_fenced;
        }
    }
    return sections;
}

/// Parse a source string containing zero or more `/** ... */` JSDoc comment blocks.
pub fn parse(allocator: std.mem.Allocator, source: []const u8, opts: ParseOptions): ![]Block {
    let raw_blocks = try extractRawBlocks(allocator, source, opts);
    defer {
        for (i of 0..raw_blocks.items.len) raw_blocks.items[i].deinit(allocator);
        raw_blocks.deinit(allocator);
    }

    let out_blocks: std.ArrayListUnmanaged(Block) = .empty;
    errdefer {
        for (i of 0..out_blocks.items.len) out_blocks.items[i].deinit(allocator);
        out_blocks.deinit(allocator);
    }

    for (raw of raw_blocks.items) {
        let block = seedBlock();
        errdefer block.deinit(allocator);

        let sections = try splitBlockSections(allocator, raw.items, opts.fence);
        defer {
            for (i of 0..sections.items.len) sections.items[i].deinit(allocator);
            sections.deinit(allocator);
        }

        // Section 0 is the block description
        if (sections.items.len > 0) {
            const desc_owned = try joinDescriptions(allocator, sections.items[0].items, opts.spacing, opts.markers);
            block.description = try block.trackOwned(allocator, desc_owned);
            for (ln of sections.items[0].items) {
                try block.source.append(allocator, ln);
            }
        }

        // Sections 1..N are @tag specs
        for (si of 1..sections.items.len) {
            let spec = seedSpec();
            errdefer spec.deinit(allocator);
            for (ln of sections.items[si].items) {
                try spec.source.append(allocator, ln);
            }

            try tokenizeTag(allocator, &spec);
            if (spec.problems.items.len == 0) try tokenizeType(allocator, &spec, opts.spacing);
            if (spec.problems.items.len == 0) try tokenizeName(allocator, &spec);
            if (spec.problems.items.len == 0) try tokenizeDescription(allocator, &spec, opts.spacing, opts.markers);

            for (ln of spec.source.items) {
                try block.source.append(allocator, ln);
            }
            for (p of spec.problems.items) {
                try block.problems.append(allocator, p);
            }
            try block.tags.append(allocator, spec);
        }

        try out_blocks.append(allocator, block);
    }

    return out_blocks.toOwnedSlice(allocator);
}

/// Join all 12 token fields of a single Line into a string.
pub fn joinTokens(allocator: std.mem.Allocator, t: Tokens): ![]u8 {
    return std.fmt.allocPrint(allocator, "{s}{s}{s}{s}{s}{s}{s}{s}{s}{s}{s}{s}", .{
        t.start,
        t.delimiter,
        t.post_delimiter,
        t.tag,
        t.post_tag,
        t.type_tok,
        t.post_type,
        t.name,
        t.post_name,
        t.description,
        t.end,
        t.line_end,
    });
}

/// Reconstruct the comment block source string from its tokenized lines.
pub fn stringify(allocator: std.mem.Allocator, block: Block): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..block.source.items.len) {
        if (i > 0) try out.appendByte('\n');
        const line_str = try joinTokens(allocator, block.source.items[i].tokens);
        defer { unsafe { allocator.free(line_str); } }
        try out.appendSlice(line_str);
    }
    return out.toOwnedSlice();
}

fn tokenFieldValue(t: Tokens, col: usize): []const u8 {
    switch (col) {
        0 => return t.start,
        1 => return t.delimiter,
        2 => return t.post_delimiter,
        3 => return t.tag,
        4 => return t.post_tag,
        5 => return t.type_tok,
        6 => return t.post_type,
        7 => return t.name,
        8 => return t.post_name,
        9 => return t.description,
        10 => return t.end,
        else => return t.line_end,
    }
}

fn formatRepr(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    if (isSpaceStr(s)) {
        return std.fmt.allocPrint(allocator, "{{{d}}}", .{s.len});
    }
    return unsafe { allocator.dupe(u8, s) };
}

fn appendPadded(allocator: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), s: []const u8, width: usize): !void {
    try buf.appendSlice(allocator, s);
    if (width > s.len) {
        for (_k of 0..(width - s.len)) {
            * = _k;
            try buf.append(allocator, ' ');
        }
    }
}

/// Render an ASCII diagnostic table of every line and token in a parsed Block.
pub fn inspect(allocator: std.mem.Allocator, block: Block): ![]u8 {
    if (block.source.items.len == 0) return unsafe { allocator.dupe(u8, "") };

    const headers: [12][]const u8 = [
        "start", "delimiter", "postDelimiter", "tag", "postTag",
        "type", "postType", "name", "postName", "description", "end", "CR",
    ];
    let widths: [12]usize = undefined;
    for (c of 0..12) widths[c] = headers[c].len;
    let line_w: usize = 4; // "line".len

    for (ln of block.source.items) {
        const num_s = try std.fmt.allocPrint(allocator, "{d}", .{ln.number});
        defer { unsafe { allocator.free(num_s); } }
        if (num_s.len > line_w) line_w = num_s.len;
        for (c of 0..12) {
            const r = try formatRepr(allocator, tokenFieldValue(ln.tokens, @as(usize, @intCast(c))));
            defer { unsafe { allocator.free(r); } }
            if (r.len > widths[c]) widths[c] = r.len;
        }
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    // Header row
    try out.append(allocator, '|');
    try appendPadded(allocator, &out, "line", line_w);
    for (c of 0..12) {
        try out.append(allocator, '|');
        try appendPadded(allocator, &out, headers[c], widths[c]);
    }
    try out.appendSlice(allocator, "|\n|");

    // Separator row
    for (_k of 0..line_w) { * = _k; try out.append(allocator, '-'); }
    for (c of 0..12) {
        try out.append(allocator, '|');
        for (_k of 0..widths[c]) { * = _k; try out.append(allocator, '-'); }
    }
    try out.append(allocator, '|');

    // Data rows
    for (ln of block.source.items) {
        try out.appendSlice(allocator, "\n|");
        const num_s = try std.fmt.allocPrint(allocator, "{d}", .{ln.number});
        defer { unsafe { allocator.free(num_s); } }
        if (line_w > num_s.len) {
            for (_k of 0..(line_w - num_s.len)) { * = _k; try out.append(allocator, ' '); }
        }
        try out.appendSlice(allocator, num_s);
        for (c of 0..12) {
            try out.append(allocator, '|');
            const r = try formatRepr(allocator, tokenFieldValue(ln.tokens, @as(usize, @intCast(c))));
            defer { unsafe { allocator.free(r); } }
            try appendPadded(allocator, &out, r, widths[c]);
        }
        try out.append(allocator, '|');
    }

    return out.toOwnedSlice(allocator);
}

fn makeSpacesOwned(allocator: std.mem.Allocator, block: *Block, count: usize): ![]const u8 {
    if (count == 0) return "";
    let buf = try unsafe { allocator.alloc(u8, count) };
    @memset(buf, ' ');
    return block.trackOwned(allocator, buf);
}

/// Transform: indent all lines in a block to the given column offset.
pub fn transformIndent(allocator: std.mem.Allocator, block: *Block, pos: usize): !void {
    let base_indent: usize = 0;
    if (block.source.items.len > 0) {
        base_indent = block.source.items[0].tokens.start.len;
    }
    for (i of 0..block.source.items.len) {
        const cur = block.source.items[i].tokens.start.len;
        const extra = if (cur > base_indent) cur - base_indent else 0;
        block.source.items[i].tokens.start = try makeSpacesOwned(allocator, block, pos + extra);
    }
}

/// Transform: set or clear `\r` line endings across all lines in a block.
pub fn transformCrlf(block: *Block, use_crlf: bool) {
    for (i of 0..block.source.items.len) {
        block.source.items[i].tokens.line_end = if (use_crlf) "\r" else "";
    }
}

/// Transform: align `@tag`, `{type}`, `name`, and `description` columns across a block.
pub fn transformAlign(allocator: std.mem.Allocator, block: *Block, markers: BlockMarkers): !void {
    let w_start: usize = 0;
    let w_tag: usize = 0;
    let w_type: usize = 0;
    let w_name: usize = 0;

    for (ln of block.source.items) {
        const t = ln.tokens;
        if (std.mem.eql(u8, t.delimiter, markers.start)) w_start = t.start.len;
        if (t.tag.len > w_tag) w_tag = t.tag.len;
        if (t.type_tok.len > w_type) w_type = t.type_tok.len;
        if (t.name.len > w_name) w_name = t.name.len;
    }

    let into_tags = false;
    for (i of 0..block.source.items.len) {
        let t = &block.source.items[i].tokens;
        if (t.tag.len > 0) into_tags = true;

        const is_empty = t.tag.len == 0 and t.name.len == 0 and t.type_tok.len == 0 and t.description.len == 0;
        if (std.mem.eql(u8, t.end, markers.end) and is_empty) {
            t.start = try makeSpacesOwned(allocator, block, w_start + 1);
            continue;
        }

        if (std.mem.eql(u8, t.delimiter, markers.start)) {
            t.start = try makeSpacesOwned(allocator, block, w_start);
        } else if (std.mem.eql(u8, t.delimiter, markers.delim)) {
            t.start = try makeSpacesOwned(allocator, block, w_start + 1);
        } else {
            t.delimiter = "";
            t.start = try makeSpacesOwned(allocator, block, w_start + 2);
        }

        if (!into_tags) {
            t.post_delimiter = if (t.description.len == 0) "" else " ";
            continue;
        }

        let no_delim = false;
        let no_tag = false;
        let no_type = false;
        let no_name = false;

        if (t.description.len == 0) {
            no_name = true;
            t.post_name = "";
            if (t.name.len == 0) {
                no_type = true;
                t.post_type = "";
                if (t.type_tok.len == 0) {
                    no_tag = true;
                    t.post_tag = "";
                    if (t.tag.len == 0) no_delim = true;
                }
            }
        }

        t.post_delimiter = if (no_delim) "" else " ";
        if (!no_tag) t.post_tag = try makeSpacesOwned(allocator, block, w_tag - t.tag.len + 1);
        if (!no_type) t.post_type = try makeSpacesOwned(allocator, block, w_type - t.type_tok.len + 1);
        if (!no_name) t.post_name = try makeSpacesOwned(allocator, block, w_name - t.name.len + 1);
    }
}
