// Source line annotation layout (`renderSourceLine`) with overlapping labels,
// multiline connectors, and long-span middle elision.
// Split from graphics.cp to keep every module cleanly under 1200 lines.

const std = @import("std");
import { Margin } from "./margin.cp";
import {
    ElementStyle,
    LineAnnotation,
    decodeUtf8At,
    isUnicodeWhitespace,
    normalizeWhitespace,
    strWidth,
    overlaps,
} from "./graphics_types.cp";
import { StyledBuffer } from "./styled_buffer.cp";
import { AnnotatedLineInfo } from "./source_map.cp";
import {
    RenderConfig,
    drawRange,
    drawColSeparatorNoSpace,
    drawColSeparatorEnd,
    drawLine,
} from "./graphics_draw.cp";

fn satSubUsize(a: usize, b: usize): usize {
    if (a > b) return a - b;
    return 0;
}

fn maxUsize(a: usize, b: usize): usize {
    if (a > b) return a;
    return b;
}

/// Active multiline depth entry tracked while rendering successive source lines.
pub struct DepthStyle {
    pub depth: usize,
    pub style: ElementStyle,
}

/// Annotation paired with its computed vertical row offset `pos`.
struct PositionedAnnotation {
    pos: usize,
    ann: LineAnnotation,
}

/// Pending buffer cell operation for simplified multiline start rendering.
struct BufferOp {
    y: usize,
    x: usize,
    ch: u21,
    style: ElementStyle,
}

/// Sort `LineAnnotation`s by descending `(start.display, start.char_col)` (stable).
fn sortAnnotationsReverseStart(items: []LineAnnotation) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const should_swap = (prev.start.display < key.start.display) ||
                (prev.start.display == key.start.display && prev.start.char_col < key.start.char_col);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

/// Sort `PositionedAnnotation`s by `(len desc, isPrimary asc)` so smaller/primary spans overwrite larger ones.
fn sortPositionedByLenDescPrimary(items: []PositionedAnnotation) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        const key_len = key.ann.len();
        const key_p: u8 = if (key.ann.isPrimary()) 1 else 0;
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_len = prev.ann.len();
            const prev_p: u8 = if (prev.ann.isPrimary()) 1 else 0;
            const should_swap = (prev_len < key_len) ||
                (prev_len == key_len && prev_p > key_p);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

/// Render one annotated source line along with its underlines, multiline connectors, and labels.
pub fn renderSourceLine(
    alloc: std.mem.Allocator,
    cfg: RenderConfig,
    line_info: *const AnnotatedLineInfo,
    buffer: *StyledBuffer,
    width_offset: usize,
    code_offset: usize,
    max_line_num_len: usize,
    margin: Margin,
    close_window: bool,
    line_numbering: bool,
): std.ArrayList(DepthStyle)! {
    const source_string = try normalizeWhitespace(alloc, line_info.line);
    defer alloc.free(source_string);

    const line_offset = buffer.numLines();
    const left = try drawLine(
        alloc,
        cfg,
        buffer,
        source_string,
        line_info.line_index,
        line_offset,
        width_offset,
        code_offset,
        max_line_num_len,
        margin,
        line_numbering,
    );

    if (line_info.annotations.items.len == 0) {
        if (close_window) {
            try drawColSeparatorEnd(cfg, buffer, line_offset + 1, satSubUsize(width_offset, 2));
        }
        return .empty;
    }

    // Simplified single-character multiline start (`/ fn foo() {`) when only whitespace precedes start.
    let buffer_ops: std.ArrayList(BufferOp) = .empty;
    defer buffer_ops.deinit(alloc);
    let short_depths: std.ArrayList(DepthStyle) = .empty;
    errdefer short_depths.deinit(alloc);

    let short_start = true;
    for (i of 0..line_info.annotations.items.len) {
        const ann = line_info.annotations.items[i];
        switch (ann.annotation_type) {
            .MultilineStart => |depth| {
                let all_ws = true;
                let taken: usize = 0;
                let pos: usize = 0;
                while (pos < source_string.len && taken < ann.start.display) {
                    const d = decodeUtf8At(source_string, pos);
                    if (!isUnicodeWhitespace(d.cp)) {
                        all_ws = false;
                        break;
                    }
                    taken += 1;
                    pos += d.len;
                }
                if (all_ws) {
                    const uline = cfg.decor_style.underline(ann.isPrimary());
                    try short_depths.append(alloc, DepthStyle { depth: depth, style: uline.style });
                    try buffer_ops.append(alloc, BufferOp {
                        y: line_offset,
                        x: width_offset + depth - 1,
                        ch: uline.multiline_whole_line,
                        style: uline.style,
                    });
                } else {
                    short_start = false;
                    break;
                }
            },
            .MultilineLine => {},
            else => {
                short_start = false;
                break;
            },
        }
    }
    if (short_start) {
        for (i of 0..buffer_ops.items.len) {
            const op = buffer_ops.items[i];
            try buffer.putc(op.y, op.x, op.ch, op.style);
        }
        return short_depths;
    }
    short_depths.deinit(alloc);

    let annotations: std.ArrayList(LineAnnotation) = .empty;
    defer annotations.deinit(alloc);
    try annotations.appendSlice(alloc, line_info.annotations.items);
    sortAnnotationsReverseStart(annotations.items);

    let overlap_flags = try alloc.alloc(bool, annotations.items.len);
    defer alloc.free(overlap_flags);
    for (i of 0..overlap_flags.len) overlap_flags[i] = false;

    let annotations_position: std.ArrayList(PositionedAnnotation) = .empty;
    defer annotations_position.deinit(alloc);

    let line_len: usize = 0;
    let p: usize = 0;
    for (i of 0..annotations.items.len) {
        const annotation = annotations.items[i];
        for (j of 0..annotations.items.len) {
            const next = annotations.items[j];
            if (overlaps(next, annotation, 0) && j > 1) {
                overlap_flags[i] = true;
                overlap_flags[j] = true;
            }
            if (overlaps(next, annotation, 0) &&
                annotation.hasLabel() &&
                j > i &&
                p == 0)
            {
                if (next.start.display == annotation.start.display &&
                    next.start.char_col == annotation.start.char_col &&
                    next.end.display == annotation.end.display &&
                    next.end.char_col == annotation.end.char_col &&
                    !next.hasLabel())
                {
                    continue;
                }
                p += 1;
                break;
            }
        }
        try annotations_position.append(alloc, PositionedAnnotation { pos: p, ann: annotation });
        for (j of (i + 1)..annotations.items.len) {
            const next = annotations.items[j];
            let l_pad: usize = 0;
            if (lbl := next.label) {
                l_pad = lbl.len + 2;
            }
            const end_le = (next.end.display < annotation.end.display) ||
                (next.end.display == annotation.end.display && next.end.char_col <= annotation.end.char_col);
            const need_new_line = (overlaps(next, annotation, l_pad) && annotation.hasLabel() && next.hasLabel()) ||
                (annotation.takesSpace() && next.hasLabel()) ||
                (annotation.hasLabel() && next.takesSpace()) ||
                (annotation.takesSpace() && next.takesSpace()) ||
                (overlaps(next, annotation, l_pad) && end_le && next.hasLabel() && p == 0);
            if (need_new_line) {
                p += 1;
                break;
            }
        }
        line_len = maxUsize(line_len, p);
    }

    if (line_len != 0) {
        line_len += 1;
    }

    // If every annotation is a MultilineLine placeholder, nothing more to draw for this line.
    let all_multiline_line = true;
    for (i of 0..line_info.annotations.items.len) {
        if (!line_info.annotations.items[i].isLine()) {
            all_multiline_line = false;
            break;
        }
    }
    if (all_multiline_line) {
        return .empty;
    }

    // Special-case when all annotations are MultilineStart: invert row positions to reduce crossings.
    let all_multiline_start = annotations_position.items.len > 0;
    let max_pos: usize = 0;
    for (i of 0..annotations_position.items.len) {
        if (!annotations_position.items[i].ann.annotation_type.isMultilineStart()) {
            all_multiline_start = false;
            break;
        }
        max_pos = maxUsize(max_pos, annotations_position.items[i].pos);
    }
    if (all_multiline_start) {
        for (i of 0..annotations_position.items.len) {
            annotations_position.items[i].pos = max_pos - annotations_position.items[i].pos;
        }
        line_len = satSubUsize(line_len, 1);
    }

    // Write gutter column separators for all annotation rows.
    for (pos_row of 0..(line_len + 1)) {
        try drawColSeparatorNoSpace(cfg, buffer, line_offset + pos_row + 1, satSubUsize(width_offset, 2));
    }
    if (close_window) {
        try drawColSeparatorEnd(cfg, buffer, line_offset + line_len + 1, satSubUsize(width_offset, 2));
    }

    // Horizontal lines for multiline starts/ends and source highlighting.
    for (i of 0..annotations_position.items.len) {
        const entry = annotations_position.items[i];
        const annotation = entry.ann;
        const underline = cfg.decor_style.underline(annotation.isPrimary());
        const pos_row = entry.pos + 1;
        switch (annotation.annotation_type) {
            .MultilineStart => |depth| {
                try drawRange(
                    buffer,
                    underline.multiline_horizontal,
                    line_offset + pos_row,
                    width_offset + depth,
                    satSubUsize(code_offset + annotation.start.display, left),
                    underline.style,
                );
            },
            .MultilineEnd => |depth| {
                try drawRange(
                    buffer,
                    underline.multiline_horizontal,
                    line_offset + pos_row,
                    width_offset + depth,
                    satSubUsize(code_offset + annotation.start.display, left),
                    underline.style,
                );
            },
            else => {
                if (annotation.highlight_source) {
                    buffer.setStyleRange(
                        line_offset,
                        satSubUsize(code_offset + annotation.start.char_col, left),
                        satSubUsize(code_offset + annotation.end.char_col, left),
                        underline.style,
                        annotation.isPrimary(),
                    );
                }
            },
        }
    }

    // Vertical connector lines for labels on lower rows and multiline gutters.
    for (i of 0..annotations_position.items.len) {
        const entry = annotations_position.items[i];
        const annotation = entry.ann;
        const underline = cfg.decor_style.underline(annotation.isPrimary());
        const pos_row = entry.pos + 1;

        if (pos_row > 1 && (annotation.hasLabel() || annotation.takesSpace())) {
            const v_ch = if (annotation.annotation_type.isMultilineLine())
                underline.multiline_vertical
            else
                underline.vertical_text_line;
            const col_x = satSubUsize(code_offset + annotation.start.display, left);
            for (pr of (line_offset + 1)..(line_offset + pos_row + 1)) {
                try buffer.putc(pr, col_x, v_ch, underline.style);
            }
            if (annotation.annotation_type.isMultilineStart()) {
                try buffer.putc(line_offset + pos_row, col_x, underline.bottom_right, underline.style);
            }
            if (annotation.annotation_type.isMultilineEnd() && annotation.hasLabel()) {
                try buffer.putc(
                    line_offset + pos_row,
                    col_x,
                    underline.multiline_bottom_right_with_text,
                    underline.style,
                );
            }
        }

        switch (annotation.annotation_type) {
            .MultilineStart => |depth| {
                try buffer.putc(line_offset + pos_row, width_offset + depth - 1, underline.top_left, underline.style);
                const start_r = line_offset + pos_row + 1;
                const end_r = line_offset + line_len + 2;
                if (start_r < end_r) {
                    for (pr of start_r..end_r) {
                        try buffer.putc(pr, width_offset + depth - 1, underline.multiline_vertical, underline.style);
                    }
                }
            },
            .MultilineEnd => |depth| {
                for (pr of line_offset..(line_offset + pos_row)) {
                    try buffer.putc(pr, width_offset + depth - 1, underline.multiline_vertical, underline.style);
                }
                try buffer.putc(line_offset + pos_row, width_offset + depth - 1, underline.bottom_left, underline.style);
            },
            else => {},
        }
    }

    // Render label text.
    for (i of 0..annotations_position.items.len) {
        const entry = annotations_position.items[i];
        const annotation = entry.ann;
        const style = if (annotation.isPrimary())
            ElementStyle.LabelPrimary
        else
            ElementStyle.LabelSecondary;

        let row_pos: usize = 0;
        let col_pos: usize = 0;
        if (entry.pos == 0) {
            row_pos = entry.pos + 1;
            if (annotation.end.display == 0) {
                col_pos = satSubUsize(annotation.end.display + 2, left);
            } else {
                col_pos = satSubUsize(annotation.end.display + 1, left);
            }
        } else {
            row_pos = entry.pos + 2;
            col_pos = satSubUsize(annotation.start.display, left);
        }

        if (lbl := annotation.label) {
            try buffer.puts(line_offset + row_pos, code_offset + col_pos, lbl, style);
        }
    }

    // Sort biggest span to smallest span so smaller/primary underlines render on top.
    sortPositionedByLenDescPrimary(annotations_position.items);

    // Draw underlines and anchor connectors.
    for (i of 0..annotations_position.items.len) {
        const entry = annotations_position.items[i];
        const annotation = entry.ann;
        const uline = cfg.decor_style.underline(annotation.isPrimary());

        if (annotation.start.display < annotation.end.display) {
            let col_p: usize = annotation.start.display;
            while (col_p < annotation.end.display) {
                try buffer.putc(
                    line_offset + 1,
                    satSubUsize(code_offset + col_p, left),
                    uline.underline,
                    uline.style,
                );
                col_p += 1;
            }
        }

        const is_ml = annotation.annotation_type.isMultilineStart() ||
            annotation.annotation_type.isMultilineEnd();
        const anchor_x = satSubUsize(code_offset + annotation.start.display, left);
        if (entry.pos == 0 && is_ml) {
            const ch = if (annotation.annotation_type.isMultilineStart())
                uline.top_right_flat
            else
                uline.multiline_end_same_line;
            try buffer.putc(line_offset + 1, anchor_x, ch, uline.style);
        } else if (entry.pos != 0 && is_ml) {
            const ch = if (annotation.annotation_type.isMultilineStart())
                uline.multiline_start_down
            else
                uline.multiline_end_up;
            try buffer.putc(line_offset + 1, anchor_x, ch, uline.style);
        } else if (entry.pos != 0 && annotation.hasLabel()) {
            try buffer.putc(line_offset + 1, anchor_x, uline.label_start, uline.style);
        }
    }

    // Trim the middle of very long non-overlapping single-line spans.
    const min_pad: usize = 5;
    const margin_str = cfg.decor_style.marginStr();
    const margin_width = strWidth(margin_str);
    for (i of 0..annotations_position.items.len) {
        if (i < overlap_flags.len && overlap_flags[i]) continue;
        const annotation = annotations_position.items[i].ann;
        if (!annotation.annotation_type.isSingleline()) continue;
        const width = satSubUsize(annotation.end.display, annotation.start.display);
        if (width > margin.term_width * 2 && width > (min_pad * 2 + margin_width)) {
            const pad = maxUsize(margin.term_width / 3, min_pad);
            const rep_start = code_offset + satSubUsize(annotation.start.display + pad, left);
            const rep_end = code_offset + satSubUsize(satSubUsize(annotation.end.display, pad), left);
            try buffer.replace(line_offset, rep_start, rep_end, margin_str);
            try buffer.replace(line_offset + 1, rep_start, rep_end, margin_str);
        }
    }

    // Collect multiline start/end depth changes for the caller.
    let result_depths: std.ArrayList(DepthStyle) = .empty;
    errdefer result_depths.deinit(alloc);
    for (i of 0..annotations_position.items.len) {
        const annotation = annotations_position.items[i].ann;
        switch (annotation.annotation_type) {
            .MultilineStart => |d| {
                const st = if (annotation.isPrimary())
                    ElementStyle.LabelPrimary
                else
                    ElementStyle.LabelSecondary;
                try result_depths.append(alloc, DepthStyle { depth: d, style: st });
            },
            .MultilineEnd => |d| {
                const st = if (annotation.isPrimary())
                    ElementStyle.LabelPrimary
                else
                    ElementStyle.LabelSecondary;
                try result_depths.append(alloc, DepthStyle { depth: d, style: st });
            },
            else => {},
        }
    }
    return result_depths;
}
