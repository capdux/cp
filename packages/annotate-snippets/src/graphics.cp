// Graphical diagnostic renderer: full message, short message, title/origin layout,
// and snippet annotation orchestration.
// Ported 1:1 from annotate-snippets/src/renderer/graphics.rs.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { HeaderView } from "./level.cp";
import {
    Report,
    Snippet,
    Origin,
    optStrEql,
    optOptStrEql,
} from "./snippet.cp";
import { Margin } from "./margin.cp";
import {
    ANONYMIZED_LINE_NUM,
    DecorStyle,
    ElementStyle,
    TitleStyle,
    Hyperlink,
    decodeUtf8At,
    isUnicodeWhitespace,
    normalizeWhitespace,
    strWidth,
    numDecimalDigits,
    trimWhitespace,
} from "./graphics_types.cp";
import { StyledBuffer } from "./styled_buffer.cp";
import {
    SourceMap,
    AnnotatedLineInfo,
} from "./source_map.cp";
import { preprocess } from "./preprocess.cp";
import {
    RenderConfig,
    drawMultilineLine,
    drawColSeparatorNoSpace,
    drawColSeparatorEnd,
    drawNoteSeparator,
    drawLineSeparator,
    drawLine,
} from "./graphics_draw.cp";
import {
    DepthStyle,
    renderSourceLine,
} from "./graphics_source_line.cp";
import {
    formatOrigin,
    emitSuggestionDefault,
} from "./graphics_suggestion.cp";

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

/// Entrypoint for graphical rendering (dispatches between short and full modes).
pub fn render(alloc: std.mem.Allocator, cfg: RenderConfig, groups: Report): []u8! {
    if (cfg.short_message) {
        return renderShortMessage(alloc, cfg, groups);
    }
    return renderFullMessage(alloc, cfg, groups);
}

/// Render a full multi-group diagnostic report with gutters, underlines, and suggestions.
pub fn renderFullMessage(alloc: std.mem.Allocator, cfg: RenderConfig, groups: Report): []u8! {
    let prep = try preprocess(alloc, groups);
    defer prep.deinit(alloc);

    const max_line_num_len = if (cfg.anonymized_snippet_line_numbers)
        ANONYMIZED_LINE_NUM.len
    else
        numDecimalDigits(prep.max_line_num);

    let out_string: std.ArrayList(u8) = .empty;
    errdefer out_string.deinit(alloc);

    const group_len = prep.groups.items.len;
    for (g of 0..group_len) {
        const pg = &prep.groups.items[g];
        const group = pg.group;
        let buffer = StyledBuffer.init(alloc);
        defer buffer.deinit();

        const level = group.primary_level;
        const elems = pg.elements.items;

        if (title := group.title) {
            const first_is_msg = elems.len > 0 && std.meta.activeTag(elems[0]) == .Message;
            const title_style = if (title.allows_styling) TitleStyle.Secondary else TitleStyle.Primary;
            const offset0 = buffer.numLines();
            try renderTitle(
                alloc,
                cfg,
                &buffer,
                HeaderView.fromTitle(title),
                max_line_num_len,
                title_style,
                first_is_msg,
                offset0,
            );
            const offset1 = buffer.numLines();
            if (first_is_msg) {
                try drawColSeparatorNoSpace(cfg, &buffer, offset1, max_line_num_len + 1);
            }
            if (elems.len == 0 && title_style == TitleStyle.Primary && g == 0 && group_len > 1) {
                try drawColSeparatorEnd(cfg, &buffer, offset1, max_line_num_len + 1);
            }
        }

        let seen_primary = false;
        let has_last_sugg_path = false;
        let last_sugg_path: ([]const u8)? = null;

        for (i of 0..elems.len) {
            const section = &elems[i];
            const has_next = (i + 1) < elems.len;
            const next_is_msg = has_next && std.meta.activeTag(elems[i + 1]) == .Message;
            const next_is_sugg = has_next && std.meta.activeTag(elems[i + 1]) == .Suggestion;
            const is_first = (i == 0);

            switch (section.*) {
                .Message => |msg| {
                    const offset = buffer.numLines();
                    try renderTitle(
                        alloc,
                        cfg,
                        &buffer,
                        HeaderView.fromMessage(msg.*),
                        max_line_num_len,
                        TitleStyle.Message,
                        has_next,
                        offset,
                    );
                },
                .Cause => |*cause_data| {
                    const cause = cause_data.snippet;
                    const is_primary = optStrEql(pg.primary_path, cause.path) && !seen_primary;
                    seen_primary = seen_primary || is_primary;

                    try renderSnippetAnnotations(
                        alloc,
                        cfg,
                        &buffer,
                        max_line_num_len,
                        cause,
                        is_primary,
                        cause_data.source_map,
                        cause_data.annotated_lines.items,
                        pg.max_depth,
                        has_next || (g == 0 && group_len > 1),
                        is_first,
                    );

                    if (g == 0) {
                        const current_line = buffer.numLines();
                        if (next_is_msg) {
                            try drawColSeparatorNoSpace(cfg, &buffer, current_line, max_line_num_len + 1);
                        } else if (!has_next && group_len > 1) {
                            try drawColSeparatorEnd(cfg, &buffer, current_line, max_line_num_len + 1);
                        }
                    }
                },
                .Suggestion => |*sugg_data| {
                    const suggestion = sugg_data.snippet;
                    const matches_prev = optOptStrEql(
                        has_last_sugg_path,
                        last_sugg_path,
                        true,
                        suggestion.path,
                    );
                    const eff_primary = pg.primary_path orelse prep.report_primary_path;
                    try emitSuggestionDefault(
                        alloc,
                        cfg,
                        &buffer,
                        suggestion,
                        &sugg_data.spliced_lines,
                        sugg_data.display_suggestion,
                        max_line_num_len,
                        sugg_data.source_map,
                        eff_primary,
                        matches_prev,
                        is_first,
                        has_next,
                    );
                    if (next_is_sugg) {
                        has_last_sugg_path = true;
                        last_sugg_path = suggestion.path;
                    } else {
                        has_last_sugg_path = false;
                        last_sugg_path = null;
                    }
                },
                .Origin => |origin| {
                    const offset = buffer.numLines();
                    const is_primary = optStrEql(pg.primary_path, origin.path) && !seen_primary;
                    seen_primary = seen_primary || is_primary;
                    try renderOrigin(
                        alloc,
                        cfg,
                        &buffer,
                        max_line_num_len,
                        origin.*,
                        is_primary,
                        is_first,
                        !has_next,
                        offset,
                    );
                    const current_line = buffer.numLines();
                    if (g == 0 && !has_next && group_len > 1) {
                        try drawColSeparatorEnd(cfg, &buffer, current_line, max_line_num_len + 1);
                    }
                },
                .Padding => {
                    const current_line = buffer.numLines();
                    if (!has_next) {
                        try drawColSeparatorEnd(cfg, &buffer, current_line, max_line_num_len + 1);
                    } else {
                        try drawColSeparatorNoSpace(cfg, &buffer, current_line, max_line_num_len + 1);
                    }
                },
            }
        }

        try buffer.render(alloc, level, cfg.stylesheet, &out_string);
        if (g + 1 != group_len) {
            try out_string.append(alloc, '\n');
        }
    }

    return out_string.toOwnedSlice(alloc);
}

/// Render a single-line abbreviated diagnostic (`path:line:col: level[code]: title: labels`).
pub fn renderShortMessage(alloc: std.mem.Allocator, cfg: RenderConfig, groups: Report): []u8! {
    let buffer = StyledBuffer.init(alloc);
    defer buffer.deinit();

    if (groups.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    const group = &groups[0];
    const title = group.title orelse return unsafe { alloc.alloc(u8, 0) };

    let labels_buf = OwnedBytes.init(alloc);

    for (i of 0..group.elements.items.len) {
        switch (group.elements.items[i]) {
            .Cause => |*cause| {
                let first_lbl = true;
                for (a_i of 0..cause.annotations.items.len) {
                    const ann = cause.annotations.items[a_i];
                    if (ann.kind.isPrimary()) {
                        if (msg := ann.label) {
                            if (trimWhitespace(msg).len > 0) {
                                if (!first_lbl) {
                                    try labels_buf.appendSlice(", ");
                                }
                                try labels_buf.appendSlice(msg);
                                first_lbl = false;
                            }
                        }
                    }
                }

                if (orig_init := cause.toOrigin()) {
                    let origin = orig_init;
                    let sm = try SourceMap.init(alloc, cause.source_text, cause.line_start);
                    defer sm.deinit();
                    let ann_res = try sm.annotatedLines(alloc, cause.annotations.items, cause.fold);
                    defer ann_res.deinit(alloc);

                    let chosen_line: (*const AnnotatedLineInfo)? = null;
                    for (l_i of 0..ann_res.lines.items.len) {
                        const l = &ann_res.lines.items[l_i];
                        for (a_j of 0..l.annotations.items.len) {
                            if (l.annotations.items[a_j].isPrimary()) {
                                chosen_line = l;
                                break;
                            }
                        }
                        if (chosen_line != null) break;
                    }
                    if (chosen_line == null) {
                        for (l_i of 0..ann_res.lines.items.len) {
                            const l = &ann_res.lines.items[l_i];
                            if (l.annotations.items.len > 0) {
                                chosen_line = l;
                                break;
                            }
                        }
                    }

                    if (pl := chosen_line) {
                        origin.line = pl.line_index;
                        if (pl.annotations.items.len > 0) {
                            let best = pl.annotations.items[0];
                            for (a_j of 1..pl.annotations.items.len) {
                                const cand = pl.annotations.items[a_j];
                                const best_p: u8 = if (best.isPrimary()) 1 else 0;
                                const cand_p: u8 = if (cand.isPrimary()) 1 else 0;
                                if (cand_p > best_p ||
                                    (cand_p == best_p && cand.start.char_col < best.start.char_col))
                                {
                                    best = cand;
                                }
                            }
                            origin.char_column = best.start.char_col + 1;
                        }
                    }

                    const orig_str = try formatOrigin(alloc, origin, cfg.anonymized_origin_line_numbers);
                    defer { unsafe { alloc.free(orig_str); } }
                    try buffer.append(0, orig_str, ElementStyle.LineAndColumn);
                    try buffer.append(0, ": ", ElementStyle.LineAndColumn);
                }
                break;
            },
            else => {},
        }
    }

    try renderTitle(
        alloc,
        cfg,
        &buffer,
        HeaderView.fromTitle(title),
        0,
        TitleStyle.Primary,
        false,
        0,
    );

    if (labels_buf.items.len > 0) {
        try buffer.append(0, ": ", ElementStyle.NoStyle);
        try buffer.append(0, labels_buf.items, ElementStyle.NoStyle);
    }

    return buffer.renderToOwned(alloc, title.level, cfg.stylesheet);
}

/// Render a title or message header into `buffer` starting at `buffer_msg_line_offset`.
pub fn renderTitle(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    title: HeaderView,
    max_line_num_len: usize,
    title_style: TitleStyle,
    is_cont: bool,
    buffer_msg_line_offset: usize,
): void! {
    let label_style: ElementStyle = ElementStyle.MainHeaderMsg;
    let title_element_style: ElementStyle = ElementStyle.NoStyle;
    switch (title_style) {
        .Primary => {
            label_style = ElementStyle.fromLevel(title.level.level);
            title_element_style = if (cfg.short_message)
                ElementStyle.NoStyle
            else
                ElementStyle.MainHeaderMsg;
        },
        .Secondary => {
            label_style = ElementStyle.fromLevel(title.level.level);
            title_element_style = ElementStyle.HeaderMsg;
        },
        .Message => {
            for (k of 0..max_line_num_len) {
                * = k;
                try buffer.append(buffer_msg_line_offset, " ", ElementStyle.NoStyle);
            }
            try drawNoteSeparator(cfg, buffer, buffer_msg_line_offset, max_line_num_len + 1, is_cont);
            label_style = ElementStyle.MainHeaderMsg;
            title_element_style = ElementStyle.NoStyle;
        },
    }

    let label_width: usize = 0;
    const level_is_visible = title.level.isNameVisible();
    if (level_is_visible || title.id != null) {
        if (level_is_visible) {
            const lvl_str = title.level.asStr();
            try buffer.append(buffer_msg_line_offset, lvl_str, label_style);
            label_width += strWidth(lvl_str);
        }

        if (id_val := title.id) {
            if (id_str := id_val.id) {
                const link = if (cfg.hyperlink && id_val.url != null)
                    Hyperlink.withUrl(id_val.url.?)
                else
                    Hyperlink.none();

                if (level_is_visible) {
                    try buffer.append(buffer_msg_line_offset, "[", label_style);
                    label_width += 1;
                }

                let open_buf: std.ArrayList(u8) = .empty;
                defer open_buf.deinit(alloc);
                try link.appendOpen(alloc, &open_buf);
                try buffer.append(buffer_msg_line_offset, open_buf.items, label_style);

                try buffer.append(buffer_msg_line_offset, id_str, label_style);

                let close_buf: std.ArrayList(u8) = .empty;
                defer close_buf.deinit(alloc);
                try link.appendClose(alloc, &close_buf);
                try buffer.append(buffer_msg_line_offset, close_buf.items, label_style);

                label_width += strWidth(id_str);

                if (level_is_visible) {
                    try buffer.append(buffer_msg_line_offset, "]", label_style);
                    label_width += 1;
                }
            }
        }

        if (marker := title.footnote_marker) {
            try buffer.append(buffer_msg_line_offset, marker, label_style);
            label_width += strWidth(marker);
        }

        try buffer.append(buffer_msg_line_offset, ": ", title_element_style);
        label_width += 2;
    }

    const pad_len = if (title_style == TitleStyle.Message)
        (max_line_num_len + 3 + label_width)
    else
        label_width;
    let padding = try unsafe { alloc.alloc(u8, pad_len) };
    defer { unsafe { alloc.free(padding); } }
    for (k of 0..pad_len) padding[k] = ' ';

    let owned_norm: ([]u8)? = null;
    defer if (buf := owned_norm) unsafe { alloc.free(buf); }

    let title_str: []const u8 = title.text;
    let body_style = title_element_style;
    if (title.allows_styling) {
        body_style = ElementStyle.NoStyle;
    } else {
        const norm = try normalizeWhitespace(alloc, title.text);
        owned_norm = norm;
        title_str = norm;
    }

    let line_i: usize = 0;
    let rem = title_str;
    while (true) {
        const nl = std.mem.indexOfScalar(u8, rem, '\n');
        let seg: []const u8 = rem;
        if (p := nl) {
            seg = rem[0..p];
        }
        if (line_i != 0) {
            try buffer.append(buffer_msg_line_offset + line_i, padding, ElementStyle.NoStyle);
            if (title_style == TitleStyle.Message &&
                is_cont &&
                cfg.decor_style == DecorStyle.Unicode)
            {
                try drawColSeparatorNoSpace(
                    cfg,
                    buffer,
                    buffer_msg_line_offset + line_i,
                    max_line_num_len + 1,
                );
            }
        }
        try buffer.append(buffer_msg_line_offset + line_i, seg, body_style);
        line_i += 1;
        if (p := nl) {
            rem = rem[p + 1 ..];
        } else {
            break;
        }
    }
}

/// Render an `Origin` header line (`--> path:line:col` or `::: path:line:col`).
pub fn renderOrigin(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    max_line_num_len: usize,
    origin: Origin,
    is_primary: bool,
    is_first: bool,
    alone: bool,
    buffer_msg_line_offset: usize,
): void! {
    if (!cfg.short_message) {
        for (k of 0..max_line_num_len) {
            * = k;
            try buffer.append(buffer_msg_line_offset, " ", ElementStyle.NoStyle);
        }
        if (is_primary) {
            try buffer.append(
                buffer_msg_line_offset,
                cfg.decor_style.fileStart(is_first, alone),
                ElementStyle.LineNumber,
            );
        } else {
            try buffer.append(
                buffer_msg_line_offset,
                cfg.decor_style.secondaryFileStart(),
                ElementStyle.LineNumber,
            );
        }
    }

    const orig_str = try formatOrigin(alloc, origin, cfg.anonymized_origin_line_numbers);
    defer { unsafe { alloc.free(orig_str); } }
    try buffer.append(buffer_msg_line_offset, orig_str, ElementStyle.LineAndColumn);
}

/// Render an entire annotated `Snippet` block into `buffer`.
pub fn renderSnippetAnnotations(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    buffer: *StyledBuffer,
    max_line_num_len: usize,
    snippet: *const Snippet,
    is_primary: bool,
    sm: SourceMap,
    annotated_lines: []const AnnotatedLineInfo,
    multiline_depth: usize,
    is_cont: bool,
    is_first: bool,
): void! {
    if (orig_init := snippet.toOrigin()) {
        let origin = orig_init;
        if (is_primary) {
            let chosen: (*const AnnotatedLineInfo)? = null;
            for (i of 0..annotated_lines.len) {
                const l = &annotated_lines[i];
                for (j of 0..l.annotations.items.len) {
                    if (l.annotations.items[j].isPrimary()) {
                        chosen = l;
                        break;
                    }
                }
                if (chosen != null) break;
            }
            if (chosen == null) {
                for (i of 0..annotated_lines.len) {
                    const l = &annotated_lines[i];
                    if (l.annotations.items.len > 0) {
                        chosen = l;
                        break;
                    }
                }
            }
            if (pl := chosen) {
                origin.line = pl.line_index;
                if (pl.annotations.items.len > 0) {
                    let best = pl.annotations.items[0];
                    for (j of 1..pl.annotations.items.len) {
                        const cand = pl.annotations.items[j];
                        const bp: u8 = if (best.isPrimary()) 1 else 0;
                        const cp: u8 = if (cand.isPrimary()) 1 else 0;
                        if (cp > bp || (cp == bp && cand.start.char_col < best.start.char_col)) {
                            best = cand;
                        }
                    }
                    origin.char_column = best.start.char_col + 1;
                }
            }
        } else {
            const offset = buffer.numLines();
            try drawColSeparatorNoSpace(cfg, buffer, offset, max_line_num_len + 1);
            let chosen: (*const AnnotatedLineInfo)? = null;
            for (i of 0..annotated_lines.len) {
                if (annotated_lines[i].annotations.items.len > 0) {
                    chosen = &annotated_lines[i];
                    break;
                }
            }
            if (chosen == null && annotated_lines.len > 0) {
                chosen = &annotated_lines[0];
            }
            if (fl := chosen) {
                origin.line = fl.line_index;
                if (fl.annotations.items.len > 0) {
                    origin.char_column = fl.annotations.items[0].start.char_col + 1;
                }
            }
        }
        const offset = buffer.numLines();
        try renderOrigin(alloc, cfg, buffer, max_line_num_len, origin, is_primary, is_first, false, offset);
        try drawColSeparatorNoSpace(cfg, buffer, offset + 1, max_line_num_len + 1);
    } else {
        const offset = buffer.numLines();
        if (is_primary) {
            if (cfg.decor_style == DecorStyle.Unicode) {
                try buffer.puts(
                    offset,
                    max_line_num_len,
                    cfg.decor_style.fileStart(is_first, false),
                    ElementStyle.LineNumber,
                );
            } else {
                try drawColSeparatorNoSpace(cfg, buffer, offset, max_line_num_len + 1);
            }
        } else {
            try drawColSeparatorNoSpace(cfg, buffer, offset, max_line_num_len + 1);
            try buffer.puts(
                offset + 1,
                max_line_num_len,
                cfg.decor_style.secondaryFileStart(),
                ElementStyle.LineNumber,
            );
        }
    }

    let multilines = ManagedVec<DepthStyle>.init(alloc);

    // Compute leading whitespace margin across non-blank annotated lines.
    const max_sentinel: usize = std.math.maxInt(usize);
    let whitespace_margin: usize = max_sentinel;
    for (i of 0..annotated_lines.len) {
        const line = annotated_lines[i].line;
        let leading_ws: usize = 0;
        let has_non_ws = false;
        let pos: usize = 0;
        while (pos < line.len) {
            const d = decodeUtf8At(line, pos);
            if (!isUnicodeWhitespace(d.cp)) {
                has_non_ws = true;
                break;
            }
            leading_ws += if (d.cp == '\t') 4 else 1;
            pos += d.len;
        }
        if (has_non_ws) {
            whitespace_margin = minUsize(whitespace_margin, leading_ws);
        }
    }
    if (whitespace_margin == max_sentinel) {
        whitespace_margin = 0;
    }

    // Compute left-most and right-most span/label margins.
    let span_left_margin: usize = max_sentinel;
    let span_right_margin: usize = 0;
    let label_right_margin: usize = 0;
    let max_line_len: usize = 0;

    for (i of 0..annotated_lines.len) {
        const line_info = &annotated_lines[i];
        max_line_len = maxUsize(max_line_len, strWidth(line_info.line));
        for (j of 0..line_info.annotations.items.len) {
            const ann = line_info.annotations.items[j];
            if (!ann.annotation_type.isMultilineLine()) {
                span_left_margin = minUsize(span_left_margin, ann.start.display);
                span_left_margin = minUsize(span_left_margin, ann.end.display);
            }
            span_right_margin = maxUsize(span_right_margin, ann.start.display);
            span_right_margin = maxUsize(span_right_margin, ann.end.display);
            let label_right: usize = 0;
            if (l := ann.label) {
                label_right = strWidth(l) + 1;
            }
            label_right_margin = maxUsize(label_right_margin, ann.end.display + label_right);
        }
    }
    if (span_left_margin == max_sentinel) {
        span_left_margin = 0;
    }

    const width_offset = 3 + max_line_num_len;
    const code_offset = if (multiline_depth == 0)
        width_offset
    else
        width_offset + multiline_depth + 1;
    const column_width = satSubUsize(cfg.term_width, code_offset);

    const margin = Margin.init(
        whitespace_margin,
        span_left_margin,
        span_right_margin,
        label_right_margin,
        column_width,
        max_line_len,
    );

    for (idx of 0..annotated_lines.len) {
        const previous_buffer_line = buffer.numLines();
        const close_window = !is_cont && (idx + 1 == annotated_lines.len);

        let depths = try renderSourceLine(
            alloc,
            cfg,
            &annotated_lines[idx],
            buffer,
            width_offset,
            code_offset,
            max_line_num_len,
            margin,
            close_window,
            snippet.line_numbering,
        );
        defer depths.deinit(alloc);

        let to_add = ManagedVec<DepthStyle>.init(alloc);

        for (d_i of 0..depths.items.len) {
            const ds = depths.items[d_i];
            let found_idx: usize? = null;
            for (m_i of 0..multilines.items.len) {
                if (multilines.items[m_i].depth == ds.depth) {
                    found_idx = m_i;
                    break;
                }
            }
            if (fi := found_idx) {
                * = multilines.swapRemove(fi);
            } else {
                let replaced = false;
                for (t_i of 0..to_add.items.len) {
                    if (to_add.items[t_i].depth == ds.depth) {
                        to_add.items[t_i].style = ds.style;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) {
                    try to_add.push(ds);
                }
            }
        }

        // Draw active multiline vertical lines across all buffer rows emitted for this source line.
        for (m_i of 0..multilines.items.len) {
            const ds = multilines.items[m_i];
            const end_buf_line = buffer.numLines();
            for (ln of previous_buffer_line..end_buf_line) {
                try drawMultilineLine(cfg, buffer, ln, width_offset, ds.depth, ds.style, false);
            }
        }

        // Handle gaps between this annotated line and the next.
        if (idx + 1 < annotated_lines.len) {
            const line_idx_delta = satSubUsize(
                annotated_lines[idx + 1].line_index,
                annotated_lines[idx].line_index,
            );
            if (line_idx_delta > 2) {
                const last_buf_line = buffer.numLines();
                try drawLineSeparator(cfg, buffer, last_buf_line, width_offset);
                for (m_i of 0..multilines.items.len) {
                    const ds = multilines.items[m_i];
                    try drawMultilineLine(cfg, buffer, last_buf_line, width_offset, ds.depth, ds.style, true);
                }
                const cur_anns = annotated_lines[idx].annotations.items;
                for (a_i of 0..cur_anns.len) {
                    const ann = cur_anns[a_i];
                    switch (ann.annotation_type) {
                        .MultilineStart => |pos_d| {
                            const st = if (ann.isPrimary())
                                ElementStyle.UnderlinePrimary
                            else
                                ElementStyle.UnderlineSecondary;
                            try drawMultilineLine(cfg, buffer, last_buf_line, width_offset, pos_d, st, true);
                        },
                        else => {},
                    }
                }
            } else if (line_idx_delta == 2) {
                const unannotated_line = sm.getLine(annotated_lines[idx].line_index + 1) orelse "";
                const norm_unann = try normalizeWhitespace(alloc, unannotated_line);
                defer { unsafe { alloc.free(norm_unann); } }
                const last_buf_line = buffer.numLines();
                * = try drawLine(
                    alloc,
                    cfg,
                    buffer,
                    norm_unann,
                    annotated_lines[idx + 1].line_index - 1,
                    last_buf_line,
                    width_offset,
                    code_offset,
                    max_line_num_len,
                    margin,
                    snippet.line_numbering,
                );
                for (m_i of 0..multilines.items.len) {
                    const ds = multilines.items[m_i];
                    try drawMultilineLine(cfg, buffer, last_buf_line, width_offset, ds.depth, ds.style, false);
                }
                const cur_anns = annotated_lines[idx].annotations.items;
                for (a_i of 0..cur_anns.len) {
                    const ann = cur_anns[a_i];
                    switch (ann.annotation_type) {
                        .MultilineStart => |pos_d| {
                            const st = if (ann.isPrimary())
                                ElementStyle.UnderlinePrimary
                            else
                                ElementStyle.UnderlineSecondary;
                            try drawMultilineLine(cfg, buffer, last_buf_line, width_offset, pos_d, st, false);
                        },
                        else => {},
                    }
                }
            }
        }

        for (t_i of 0..to_add.items.len) {
            try multilines.push(to_add.items[t_i]);
        }
    }
}
