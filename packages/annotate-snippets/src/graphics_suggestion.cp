// Origin formatting and code suggestion emission (`emitSuggestionDefault`).
// Split from graphics.cp to keep every module cleanly under 1200 lines.

const std = @import("std");
import {
    Snippet,
    Origin,
    Span,
    optStrEql,
} from "./snippet.cp";
import {
    ANONYMIZED_LINE_NUM,
    ElementStyle,
    normalizeWhitespace,
    strWidth,
    trimWhitespace,
    trimStartWhitespace,
} from "./graphics_types.cp";
import { StyledBuffer } from "./styled_buffer.cp";
import {
    SourceMap,
    SplicedLines,
    SubstitutionHighlight,
    PatchKind,
} from "./source_map.cp";
import {
    countLines,
    DisplaySuggestion,
} from "./preprocess.cp";
import {
    RenderConfig,
    maybeAnonymized,
    drawColSeparatorNoSpace,
    drawColSeparatorStart,
    drawColSeparatorEnd,
    drawCodeLine,
} from "./graphics_draw.cp";

fn satSubUsize(a: usize, b: usize): usize {
    if (a > b) return a - b;
    return 0;
}

fn minUsize(a: usize, b: usize): usize {
    if (a < b) return a;
    return b;
}

fn maxUsize(a: usize, b: usize): usize {
    if (a > b) return a;
    return b;
}

/// Pending unhighlighted line buffered for folding inside `emitSuggestionDefault`.
struct UnhighlightedLine {
    line_pos: usize,
    line_text: []const u8,
}

/// Entry tracking cumulative display-width shifts from previous patches on a line.
struct PatchOffset {
    span_end: usize,
    delta: isize,
}

/// Format an `Origin` into `path[:section][:line[:col]]`.
pub fn formatOrigin(
    alloc: std.mem.Allocator,
    origin: Origin,
    anonymized_origin_line_numbers: bool,
): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    if (p := origin.path) {
        try out.appendSlice(alloc, p);
    }
    if (sec := origin.section) {
        if (out.items.len > 0) {
            try out.append(alloc, ':');
        }
        try out.appendSlice(alloc, sec);
    }
    if (ln := origin.line) {
        try out.append(alloc, ':');
        if (anonymized_origin_line_numbers) {
            try out.appendSlice(alloc, ANONYMIZED_LINE_NUM);
        } else {
            let tmp: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "{d}", .{ln}) catch "";
            try out.appendSlice(alloc, s);
        }
        if (col := origin.char_column) {
            try out.append(alloc, ':');
            let tmp: [32]u8 = undefined;
            const s = std.fmt.bufPrint(&tmp, "{d}", .{col}) catch "";
            try out.appendSlice(alloc, s);
        }
    }

    return out.toOwnedSlice(alloc);
}

/// Split `s` into logical lines matching Rust's `str::lines()` (handles `\n` and `\r\n`).
fn collectLines(alloc: std.mem.Allocator, s: []const u8): std.ArrayList([]const u8)! {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(alloc);
    let pos: usize = 0;
    while (pos < s.len) {
        if (nl := std.mem.indexOfScalarPos(u8, s, pos, '\n')) {
            const end = if (nl > pos && s[nl - 1] == '\r') (nl - 1) else nl;
            try out.append(alloc, s[pos..end]);
            pos = nl + 1;
        } else {
            try out.append(alloc, s[pos..]);
            break;
        }
    }
    return out;
}

/// Emit a code suggestion (`Patch` snippet) into `buffer`.
pub fn emitSuggestionDefault(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    suggestion: *const Snippet,
    spliced_lines: *const SplicedLines,
    show_code_change: DisplaySuggestion,
    max_line_num_len: usize,
    sm: SourceMap,
    primary_path: ([]const u8)?,
    matches_previous_suggestion: bool,
    is_first: bool,
    is_cont: bool,
): void! {
    const buffer_offset = buffer.numLines();
    let row_num = buffer_offset + (if (!matches_previous_suggestion) @as(usize, 1) else @as(usize, 0));
    const is_multiline = countLines(spliced_lines.complete) > 1;

    if (!optStrEql(suggestion.path, primary_path) &&
        !matches_previous_suggestion &&
        suggestion.toOrigin() != null)
    {
        let origin = suggestion.toOrigin().?;
        const locs = sm.spanToLocations(spliced_lines.patches.items[0].span);
        const loc = locs.start;
        for (k of 0..max_line_num_len) {
            * = k;
            try buffer.append(row_num - 1, " ", ElementStyle.NoStyle);
        }
        const arrow = cfg.decor_style.fileStart(is_first, false);
        try buffer.append(row_num - 1, arrow, ElementStyle.LineNumber);
        origin.line = loc.line;
        origin.char_column = loc.char_col + 1;
        const msg = try formatOrigin(alloc, origin, cfg.anonymized_origin_line_numbers);
        defer alloc.free(msg);
        try buffer.append(row_num - 1, msg, ElementStyle.LineAndColumn);

        try drawColSeparatorNoSpace(cfg, buffer, row_num, max_line_num_len + 1);
        row_num += 1;
    } else if (matches_previous_suggestion) {
        try buffer.puts(
            row_num - 1,
            max_line_num_len + 1,
            cfg.decor_style.multiSuggestionSeparator(),
            ElementStyle.LineNumber,
        );
    } else {
        try drawColSeparatorStart(cfg, buffer, row_num - 1, max_line_num_len + 1);
    }

    if (show_code_change == DisplaySuggestion.Diff) {
        row_num += 1;
    }

    let lo = spliced_lines.patches.items[0].span.start;
    let hi = spliced_lines.patches.items[0].span.end;
    for (p_i of 1..spliced_lines.patches.items.len) {
        lo = minUsize(lo, spliced_lines.patches.items[p_i].span.start);
        hi = maxUsize(hi, spliced_lines.patches.items[p_i].span.end);
    }

    let file_lines = try sm.spanToLines(alloc, Span.init(lo, hi));
    defer file_lines.deinit(alloc);

    const span_locs = if (suggestion.fold)
        sm.spanToLocations(spliced_lines.patches.items[0].original_span)
    else
        sm.spanToLocations(Span.init(0, sm.source_text.len));
    const line_start = span_locs.start;
    const line_end = span_locs.end;

    let complete_lines = try collectLines(alloc, spliced_lines.complete);
    defer complete_lines.deinit(alloc);

    if (complete_lines.items.len == 0) {
        let ln = line_start.line;
        while (ln <= line_end.line) {
            const target_row = row_num - 1 + (ln - line_start.line);
            const ln_str = try maybeAnonymized(alloc, cfg, ln, max_line_num_len, suggestion.line_numbering);
            defer alloc.free(ln_str);
            try buffer.puts(target_row, 0, ln_str, ElementStyle.LineNumber);
            try buffer.puts(target_row, max_line_num_len + 1, "- ", ElementStyle.Removal);
            const orig_ln = sm.getLine(ln) orelse "";
            const norm = try normalizeWhitespace(alloc, orig_ln);
            defer alloc.free(norm);
            try buffer.puts(target_row, max_line_num_len + 3, norm, ElementStyle.Removal);
            ln += 1;
        }
        row_num += satSubUsize(line_end.line, line_start.line);
    }

    const zip_len = minUsize(complete_lines.items.len, spliced_lines.highlights.items.len);
    let unhighlighted_lines: std.ArrayList(UnhighlightedLine) = .empty;
    defer unhighlighted_lines.deinit(alloc);

    const empty_hl: [0]SubstitutionHighlight = [];
    const empty_rep: [0]std.ArrayList(SubstitutionHighlight) = [];

    for (line_pos of 0..zip_len) {
        const line_text = complete_lines.items[line_pos];
        const highlight_parts = spliced_lines.highlights.items[line_pos].items;

        if (highlight_parts.len == 0 && suggestion.fold) {
            try unhighlighted_lines.append(alloc, UnhighlightedLine {
                line_pos: line_pos,
                line_text: line_text,
            });
            continue;
        }

        if (unhighlighted_lines.items.len > 0 && unhighlighted_lines.items.len <= 3) {
            for (u_i of 0..unhighlighted_lines.items.len) {
                const u = unhighlighted_lines.items[u_i];
                try drawCodeLine(
                    alloc,
                    cfg,
                    buffer,
                    &row_num,
                    &empty_hl,
                    &empty_rep,
                    u.line_pos + line_start.line,
                    u.line_text,
                    show_code_change,
                    max_line_num_len,
                    file_lines.items,
                    is_multiline,
                    suggestion.line_numbering,
                );
            }
            unhighlighted_lines.clearRetainingCapacity();
        } else if (unhighlighted_lines.items.len > 3) {
            const first_u = unhighlighted_lines.items[0];
            const last_u = unhighlighted_lines.items[unhighlighted_lines.items.len - 1];
            unhighlighted_lines.clearRetainingCapacity();

            try drawCodeLine(
                alloc,
                cfg,
                buffer,
                &row_num,
                &empty_hl,
                &empty_rep,
                first_u.line_pos + line_start.line,
                first_u.line_text,
                show_code_change,
                max_line_num_len,
                file_lines.items,
                is_multiline,
                suggestion.line_numbering,
            );

            const placeholder = cfg.decor_style.marginStr();
            const pad_w = strWidth(placeholder);
            try buffer.puts(
                row_num,
                satSubUsize(max_line_num_len, pad_w),
                placeholder,
                ElementStyle.LineNumber,
            );
            row_num += 1;

            try drawCodeLine(
                alloc,
                cfg,
                buffer,
                &row_num,
                &empty_hl,
                &empty_rep,
                last_u.line_pos + line_start.line,
                last_u.line_text,
                show_code_change,
                max_line_num_len,
                file_lines.items,
                is_multiline,
                suggestion.line_numbering,
            );
        }

        try drawCodeLine(
            alloc,
            cfg,
            buffer,
            &row_num,
            highlight_parts,
            spliced_lines.replaced_highlights.items,
            line_pos + line_start.line,
            line_text,
            show_code_change,
            max_line_num_len,
            file_lines.items,
            is_multiline,
            suggestion.line_numbering,
        );
    }

    // Draw suggestion underlines (`+` for insertion, `~`/`±` for replacement).
    let offsets: std.ArrayList(PatchOffset) = .empty;
    defer offsets.deinit(alloc);

    if (show_code_change == DisplaySuggestion.Diff ||
        show_code_change == DisplaySuggestion.Underline ||
        show_code_change == DisplaySuggestion.Add)
    {
        for (p_i of 0..spliced_lines.patches.items.len) {
            const part = spliced_lines.patches.items[p_i];
            const span_locs_p = sm.spanToLocations(part.span);
            const span_start_pos = span_locs_p.start.display;
            const span_end_pos = span_locs_p.end.display;

            const is_ws_add = trimWhitespace(part.replacement).len == 0;
            const start_trim = if (is_ws_add)
                @as(usize, 0)
            else
                satSubUsize(part.replacement.len, trimStartWhitespace(part.replacement).len);
            const sub_len = strWidth(if (is_ws_add) part.replacement else trimWhitespace(part.replacement));

            let offset: isize = 0;
            for (o_i of 0..offsets.items.len) {
                if (span_start_pos >= offsets.items[o_i].span_end) {
                    offset += offsets.items[o_i].delta;
                }
            }

            const u_start: isize = @as(isize, @intCast(span_start_pos + start_trim)) + offset;
            const u_end: isize = @as(isize, @intCast(span_start_pos + start_trim + sub_len)) + offset;
            const pad_col: isize = @intCast(max_line_num_len + 3);

            if (show_code_change == DisplaySuggestion.Underline && u_start >= 0 && u_end > u_start) {
                let is_ins = false;
                if (k := part.kind) {
                    is_ins = (k == PatchKind.Insertion);
                }
                const u_ch: u21 = if (is_ins) '+' else cfg.decor_style.diffChar();
                let cur_p = u_start;
                while (cur_p < u_end) {
                    const col_u: usize = @intCast(pad_col + cur_p);
                    try buffer.putc(row_num, col_u, u_ch, ElementStyle.Addition);
                    cur_p += 1;
                }
            }

            const full_sub_len: isize = @intCast(strWidth(part.replacement));
            const snippet_len: isize = @as(isize, @intCast(span_end_pos)) - @as(isize, @intCast(span_start_pos));
            try offsets.append(alloc, PatchOffset {
                span_end: span_end_pos,
                delta: full_sub_len - snippet_len,
            });
        }
        row_num += 1;
    }

    if (zip_len < complete_lines.items.len) {
        const placeholder = cfg.decor_style.marginStr();
        const pad_w = strWidth(placeholder);
        try buffer.puts(
            row_num,
            satSubUsize(max_line_num_len, pad_w),
            placeholder,
            ElementStyle.LineNumber,
        );
    } else {
        const row = if (show_code_change == DisplaySuggestion.None)
            row_num
        else
            satSubUsize(row_num, 1);
        if (is_cont) {
            try drawColSeparatorNoSpace(cfg, buffer, row, max_line_num_len + 1);
        } else {
            try drawColSeparatorEnd(cfg, buffer, row, max_line_num_len + 1);
        }
    }
}
