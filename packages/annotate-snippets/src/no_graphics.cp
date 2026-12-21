// Text-only / accessibility (`no_graphics`) renderer for Text-To-Speech and Braille displays.
// Ported 1:1 from annotate-snippets/src/renderer/no_graphics.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Stylesheet, appendStyleOpen, appendStyleReset } from "./stylesheet.cp";
import { Level, NOTE, HeaderView } from "./level.cp";
import {
    Report,
    Annotation,
    AnnotationKind,
    optStrEql,
    optOptStrEql,
} from "./snippet.cp";
import {
    ANONYMIZED_LINE_NUM,
    ElementStyle,
    TitleStyle,
    Hyperlink,
    normalizeWhitespace,
    strWidth,
    isAllWhitespace,
    trimWhitespace,
    trimEndNewlines,
    nthCharByteIndex,
} from "./graphics_types.cp";
import { PatchKind } from "./source_map.cp";
import {
    preprocess,
    countLines,
    PreprocessedElement,
} from "./preprocess.cp";

fn appendUsizeDecimal(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: usize): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return;
    try out.appendSlice(alloc, s);
}

/// Sort annotations by `(isPrimary desc, span.start asc)` for no-graphics output.
fn sortAnnotationsForNoGraphics(items: []Annotation) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_p: u8 = if (prev.kind.isPrimary()) 1 else 0;
            const key_p: u8 = if (key.kind.isPrimary()) 1 else 0;
            const should_swap = (prev_p < key_p) ||
                (prev_p == key_p && prev.span.start > key.span.start);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

/// Render a `Report` in text-only `no_graphics` mode (no source snippets or box-drawing art).
pub fn renderNoGraphics(
    alloc: std.mem.Allocator,
    stylesheet: Stylesheet,
    hyperlink: bool,
    anonymized_origin_line_numbers: bool,
    groups: Report,
): []u8! {
    let output: std.ArrayList(u8) = .empty;
    errdefer output.deinit(alloc);

    let prep = try preprocess(alloc, groups);
    defer prep.deinit(alloc);

    for (g_idx of 0..prep.groups.items.len) {
        const pg = &prep.groups.items[g_idx];
        const group = pg.group;

        if (t := group.title) {
            if (output.items.len > 0) {
                try output.append(alloc, '\n');
            }
            const title_style = if (t.allows_styling) TitleStyle.Secondary else TitleStyle.Primary;
            try renderTitleNoGraphics(
                alloc,
                HeaderView.fromTitle(t),
                &output,
                title_style,
                stylesheet,
                hyperlink,
            );
        }

        let has_last_sugg_path = false;
        let last_sugg_path: ([]const u8)? = null;
        let suggestion_count: usize = 0;

        const elems = pg.elements.items;
        for (e_idx of 0..elems.len) {
            const section = &elems[e_idx];
            switch (section.*) {
                .Message => |msg| {
                    has_last_sugg_path = false;
                    last_sugg_path = null;
                    if (output.items.len > 0) {
                        try output.append(alloc, '\n');
                    }
                    try renderTitleNoGraphics(
                        alloc,
                        HeaderView.fromMessage(msg.*),
                        &output,
                        TitleStyle.Message,
                        stylesheet,
                        hyperlink,
                    );
                },
                .Cause => |*cause_data| {
                    has_last_sugg_path = false;
                    last_sugg_path = null;
                    const snippet = cause_data.snippet;
                    const sm = cause_data.source_map;

                    let annotations = ManagedVec<Annotation>.init(alloc);
                    for (a_i of 0..snippet.annotations.items.len) {
                        const ann = snippet.annotations.items[a_i];
                        if (!ann.kind.isVisible()) {
                            try annotations.push(ann);
                        }
                    }
                    sortAnnotationsForNoGraphics(annotations.items);

                    if (annotations.items.len == 0) {
                        if (output.items.len > 0) {
                            try output.append(alloc, '\n');
                        }
                        try output.append(alloc, ' ');
                        try renderPath(
                            alloc,
                            &output,
                            snippet.path,
                            snippet.section,
                            snippet.line_start,
                            null,
                            anonymized_origin_line_numbers,
                        );
                    } else {
                        for (i of 0..annotations.items.len) {
                            const ann = annotations.items[i];
                            let label: ([]const u8)? = null;
                            if (lbl := ann.label) {
                                if (lbl.len > 0) label = lbl;
                            }
                            if (i > 0 && label == null) continue;

                            const locs = sm.spanToLocations(ann.span);
                            const lo = locs.start;
                            const hi = locs.end;

                            if (output.items.len > 0) {
                                try output.append(alloc, '\n');
                            }
                            const pad = if (i > 0 && snippet.path != null) "  " else " ";
                            try output.appendSlice(alloc, pad);

                            if (i == 0 && snippet.path != null) {
                                try renderPath(
                                    alloc,
                                    &output,
                                    snippet.path,
                                    snippet.section,
                                    lo.line,
                                    lo.char_col + 1,
                                    anonymized_origin_line_numbers,
                                );
                                if (lo.line != hi.line) {
                                    try output.appendSlice(alloc, " to ");
                                    try appendUsizeDecimal(alloc, &output, hi.line);
                                    try output.append(alloc, ':');
                                    try appendUsizeDecimal(alloc, &output, hi.char_col + 1);
                                }
                            } else {
                                let col: usize? = lo.char_col + 1;
                                if (line_str := sm.getLine(lo.line)) {
                                    const prefix_end = nthCharByteIndex(line_str, lo.char_col) orelse line_str.len;
                                    if (isAllWhitespace(line_str[0..prefix_end])) {
                                        col = null;
                                    }
                                }
                                try renderPath(
                                    alloc,
                                    &output,
                                    null,
                                    snippet.section,
                                    lo.line,
                                    col,
                                    anonymized_origin_line_numbers,
                                );
                                if (lo.line != hi.line) {
                                    try output.appendSlice(alloc, " to line ");
                                    try appendUsizeDecimal(alloc, &output, hi.line);
                                    let hide_hi_col = false;
                                    if (hi_line := sm.getLine(hi.line)) {
                                        if (hi.char_col <= hi_line.len) {
                                            if (isAllWhitespace(hi_line[hi.char_col..])) {
                                                hide_hi_col = true;
                                            }
                                        }
                                    }
                                    if (!hide_hi_col) {
                                        try output.appendSlice(alloc, ", column ");
                                        try appendUsizeDecimal(alloc, &output, hi.char_col + 1);
                                    }
                                }
                            }

                            if (lbl := label) {
                                try output.appendSlice(alloc, ": ");
                                try output.appendSlice(alloc, lbl);
                            }
                        }
                    }
                },
                .Suggestion => |*sugg_data| {
                    const suggestion = sugg_data.snippet;
                    const sm = sugg_data.source_map;
                    const spliced = &sugg_data.spliced_lines;

                    if (spliced.patches.items.len == 0) continue;

                    const matches_prev = optOptStrEql(
                        has_last_sugg_path,
                        last_sugg_path,
                        true,
                        suggestion.path,
                    );
                    suggestion_count = if (matches_prev) (suggestion_count + 1) else 1;

                    let matches_next = false;
                    if (e_idx + 1 < elems.len) {
                        switch (elems[e_idx + 1]) {
                            .Suggestion => |next_sugg| {
                                matches_next = optStrEql(next_sugg.snippet.path, suggestion.path);
                            },
                            else => {},
                        }
                    }

                    const fallback_primary = pg.primary_path orelse prep.report_primary_path;
                    const previous_path = if (has_last_sugg_path) last_sugg_path else fallback_primary;
                    const path_to_show: ([]const u8)? = if (!optStrEql(suggestion.path, previous_path))
                        suggestion.path
                    else
                        null;

                    let pad: []const u8 = " ";
                    if (matches_prev || matches_next) {
                        if (output.items.len > 0) {
                            try output.append(alloc, '\n');
                        }
                        try output.appendSlice(alloc, " option ");
                        try appendUsizeDecimal(alloc, &output, suggestion_count);
                        pad = "  ";
                    }

                    for (p_i of 0..spliced.patches.items.len) {
                        const patch = spliced.patches.items[p_i];
                        const locs = sm.spanToLocations(patch.span);
                        const lo = locs.start;
                        const hi = locs.end;

                        const has_replacement = trimWhitespace(patch.replacement).len > 0;
                        let is_insertion = false;
                        if (k := patch.kind) {
                            is_insertion = (k == PatchKind.Insertion);
                        }

                        if (output.items.len > 0) {
                            try output.append(alloc, '\n');
                        }
                        try output.appendSlice(alloc, pad);

                        if (has_replacement && !is_insertion) {
                            try renderPath(
                                alloc,
                                &output,
                                path_to_show,
                                suggestion.section,
                                lo.line,
                                lo.char_col + 1,
                                anonymized_origin_line_numbers,
                            );
                            if (lo.line != hi.line) {
                                try output.appendSlice(alloc, " to line ");
                                if (anonymized_origin_line_numbers) {
                                    try output.appendSlice(alloc, ANONYMIZED_LINE_NUM);
                                } else {
                                    try appendUsizeDecimal(alloc, &output, hi.line);
                                }
                                try output.appendSlice(alloc, ", column ");
                                try appendUsizeDecimal(alloc, &output, hi.char_col + 1);
                            } else {
                                try output.appendSlice(alloc, " to column ");
                                try appendUsizeDecimal(alloc, &output, hi.char_col + 1);
                            }
                        } else {
                            let col: usize? = lo.char_col + 1;
                            if (lo.line == hi.line) {
                                if (ln := sm.getLine(lo.line)) {
                                    if (lo.byte <= ln.len && hi.byte <= ln.len) {
                                        const pre = ln[0..lo.byte];
                                        const post = ln[hi.byte..];
                                        if (isAllWhitespace(pre) &&
                                            (countLines(patch.replacement) > 1 || isAllWhitespace(post)))
                                        {
                                            col = null;
                                        }
                                    }
                                }
                            }
                            try renderPath(
                                alloc,
                                &output,
                                path_to_show,
                                suggestion.section,
                                lo.line,
                                col,
                                anonymized_origin_line_numbers,
                            );
                        }

                        if (has_replacement) {
                            const action = if (is_insertion) "add" else "replace with";
                            try output.append(alloc, ' ');
                            try output.appendSlice(alloc, action);
                            try output.appendSlice(alloc, ": ");

                            const st = ElementStyle.Addition.colorSpec(NOTE, stylesheet);
                            const trimmed = trimEndNewlines(patch.replacement);
                            const norm = try normalizeWhitespace(alloc, trimmed);
                            defer { unsafe { alloc.free(norm); } }

                            try appendStyleOpen(alloc, &output, st);
                            try output.appendSlice(alloc, norm);
                            try appendStyleReset(alloc, &output, st);
                        }
                    }

                    has_last_sugg_path = true;
                    last_sugg_path = suggestion.path;
                },
                .Origin => |origin| {
                    has_last_sugg_path = false;
                    last_sugg_path = null;
                    if (output.items.len > 0) {
                        try output.append(alloc, '\n');
                    }
                    try output.append(alloc, ' ');
                    try renderPath(
                        alloc,
                        &output,
                        origin.path,
                        origin.section,
                        origin.line,
                        origin.char_column,
                        anonymized_origin_line_numbers,
                    );
                },
                .Padding => {
                    has_last_sugg_path = false;
                    last_sugg_path = null;
                },
            }
        }
    }

    return output.toOwnedSlice(alloc);
}

/// Render a diagnostic title or message line in `no_graphics` mode (`LEVEL CODE: message`).
pub fn renderTitleNoGraphics(
    alloc: std.mem.Allocator,
    title: HeaderView,
    buffer: *std.ArrayList(u8),
    title_style: TitleStyle,
    stylesheet: Stylesheet,
    hyperlink: bool,
): void! {
    let label_elem_style: ElementStyle = ElementStyle.MainHeaderMsg;
    let title_elem_style: ElementStyle = ElementStyle.NoStyle;
    switch (title_style) {
        .Primary => {
            label_elem_style = ElementStyle.fromLevel(title.level.level);
            title_elem_style = ElementStyle.MainHeaderMsg;
        },
        .Secondary => {
            label_elem_style = ElementStyle.fromLevel(title.level.level);
            title_elem_style = ElementStyle.HeaderMsg;
        },
        .Message => {
            label_elem_style = ElementStyle.MainHeaderMsg;
            title_elem_style = ElementStyle.NoStyle;
        },
    }

    const label_style = label_elem_style.colorSpec(title.level, stylesheet);
    const title_sgr = title_elem_style.colorSpec(title.level, stylesheet);

    let label_width: usize = 0;
    const level_is_visible = title.level.isNameVisible();
    if (level_is_visible || title.id != null) {
        if (title_style == TitleStyle.Message) {
            try buffer.append(alloc, ' ');
            label_width += 1;
        }

        if (level_is_visible) {
            const lvl_str = title.level.asStr();
            try appendStyleOpen(alloc, buffer, label_style);
            try buffer.appendSlice(alloc, lvl_str);
            try appendStyleReset(alloc, buffer, label_style);
            label_width += strWidth(lvl_str);
        }

        if (id_val := title.id) {
            if (id_str := id_val.id) {
                const link = if (hyperlink && id_val.url != null)
                    Hyperlink.withUrl(id_val.url.?)
                else
                    Hyperlink.none();

                if (level_is_visible) {
                    try buffer.append(alloc, ' ');
                    label_width += 1;
                }
                try appendStyleOpen(alloc, buffer, label_style);
                try link.appendOpen(alloc, buffer);
                try buffer.appendSlice(alloc, id_str);
                try link.appendClose(alloc, buffer);
                try appendStyleReset(alloc, buffer, label_style);
                label_width += strWidth(id_str);
            }
        }

        if (marker := title.footnote_marker) {
            const descr = " footnote ";
            label_width += strWidth(descr);
            try appendStyleOpen(alloc, buffer, label_style);
            try buffer.append(alloc, ' ');
            try buffer.appendSlice(alloc, descr);
            try buffer.appendSlice(alloc, marker);
            try appendStyleReset(alloc, buffer, label_style);
            label_width += strWidth(marker);
        }

        try appendStyleOpen(alloc, buffer, title_sgr);
        try buffer.appendSlice(alloc, ": ");
        try appendStyleReset(alloc, buffer, title_sgr);
        label_width += 2;
    }

    let owned_norm: ([]u8)? = null;
    defer if (buf := owned_norm) unsafe { alloc.free(buf); }

    let title_str: []const u8 = title.text;
    let body_style = title_sgr;
    if (title.allows_styling) {
        body_style = ElementStyle.NoStyle.colorSpec(title.level, stylesheet);
    } else {
        const norm = try normalizeWhitespace(alloc, title.text);
        owned_norm = norm;
        title_str = norm;
    }

    let line_idx: usize = 0;
    let rem = title_str;
    while (true) {
        const nl = std.mem.indexOfScalar(u8, rem, '\n');
        let seg: []const u8 = rem;
        if (p := nl) {
            seg = rem[0..p];
        }
        if (line_idx != 0) {
            try buffer.append(alloc, '\n');
            for (k of 0..label_width) {
                * = k;
                try buffer.append(alloc, ' ');
            }
        }
        try appendStyleOpen(alloc, buffer, body_style);
        try buffer.appendSlice(alloc, seg);
        try appendStyleReset(alloc, buffer, body_style);

        line_idx += 1;
        if (p := nl) {
            rem = rem[p + 1 ..];
        } else {
            break;
        }
    }
}

/// Format a file/section/line/column location in `no_graphics` mode (`at PATH:LL:CC` or `on line LL`).
pub fn renderPath(
    alloc: std.mem.Allocator,
    output: *std.ArrayList(u8),
    path: ([]const u8)?,
    section: ([]const u8)?,
    line: usize?,
    col: usize?,
    anonymized_origin_line_numbers: bool,
): void! {
    if (p := path) {
        try output.appendSlice(alloc, "at ");
        try output.appendSlice(alloc, p);
        if (sec := section) {
            try output.append(alloc, ':');
            try output.appendSlice(alloc, sec);
        }
        if (ln := line) {
            try output.append(alloc, ':');
            if (anonymized_origin_line_numbers) {
                try output.appendSlice(alloc, ANONYMIZED_LINE_NUM);
            } else {
                try appendUsizeDecimal(alloc, output, ln);
            }
            if (c := col) {
                try output.append(alloc, ':');
                try appendUsizeDecimal(alloc, output, c);
            }
        }
    } else if (ln := line) {
        if (sec := section) {
            try output.appendSlice(alloc, "in ");
            try output.appendSlice(alloc, sec);
            try output.appendSlice(alloc, ", ");
        }
        try output.appendSlice(alloc, "on line ");
        if (anonymized_origin_line_numbers) {
            try output.appendSlice(alloc, ANONYMIZED_LINE_NUM);
        } else {
            try appendUsizeDecimal(alloc, output, ln);
        }
        if (c := col) {
            try output.appendSlice(alloc, ", column ");
            try appendUsizeDecimal(alloc, output, c);
        }
    }
}
