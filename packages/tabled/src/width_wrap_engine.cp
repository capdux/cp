// Advanced ANSI-aware, CJK-aware, and word-preserving width wrapping & truncation engine,
// plus table width budgeting and column elasticity calculations.
// Ported from `tabled/src/settings/width/{wrap.rs, truncate.rs, util.rs}`.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ANSI_RESET,
    ANSIBuf,
    ANSIStr,
    Position,
    SpannedConfig,
    VecRecords,
    containsAnsi,
    getCharWidth,
    getLineWidth,
    getLines,
    scanAnsiSequence,
} from "../../papergrid/src/index.cp";
import { CompleteDimension } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Peaker } from "./peaker.cp";
import { decodeUtf8At } from "./util.cp";

/// Tracks active ANSI SGR escape sequences across wrapped line breaks so that
/// every wrapped line cleanly closes with `\x1b[0m` and reopens the active style on the next line.
pub struct AnsiWrapState {
    pub active_prefix: OwnedBytes? = null,
    pub in_osc8: bool = false,
    pub osc8_open: OwnedBytes? = null,

    pub static fn init(): AnsiWrapState {
        return AnsiWrapState {};
    }

    fn ensureActivePrefix(*_, alloc: std.mem.Allocator): *OwnedBytes {
        if (_.active_prefix == null) {
            _.active_prefix = OwnedBytes.init(alloc);
        }
        return &_.active_prefix.?;
    }

    fn ensureOsc8Open(*_, alloc: std.mem.Allocator): *OwnedBytes {
        if (_.osc8_open == null) {
            _.osc8_open = OwnedBytes.init(alloc);
        }
        return &_.osc8_open.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.active_prefix != null) {
            _.active_prefix.?.deinit();
            _.active_prefix = null;
        }
        if (_.osc8_open != null) {
            _.osc8_open.?.deinit();
            _.osc8_open = null;
        }
    }

    pub fn isActive(): bool {
        const has_pref = if (ap := _.active_prefix) ap.items.len > 0 else false;
        return has_pref || _.in_osc8;
    }

    /// Updates state when an ANSI escape sequence `seq` is encountered in the input stream.
    pub fn feedSequence(*_, alloc: std.mem.Allocator, seq: []const u8): !void {
        if (std.mem.eql(u8, seq, ANSI_RESET) || std.mem.eql(u8, seq, "\x1b[m")) {
            if (_.active_prefix != null) _.active_prefix.?.clearRetainingCapacity();
            return;
        }
        // OSC-8 hyperlink open/close (`\x1b]8;;url\x1b\\` vs `\x1b]8;;\x1b\\`)
        if (seq.len >= 5 && seq[0] == 0x1b && seq[1] == ']' && seq[2] == '8' && seq[3] == ';') {
            if (std.mem.eql(u8, seq, "\x1b]8;;\x1b\\") || std.mem.eql(u8, seq, "\x1b]8;;\x07")) {
                _.in_osc8 = false;
                if (_.osc8_open != null) _.osc8_open.?.clearRetainingCapacity();
            } else {
                _.in_osc8 = true;
                const ob = _.ensureOsc8Open(alloc);
                ob.clearRetainingCapacity();
                try ob.appendSlice(seq);
            }
            return;
        }
        try _.ensureActivePrefix(alloc).appendSlice(seq);
    }

    /// Writes closing escape sequences before a line break.
    pub fn writeLineClose(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (_.in_osc8) {
            try out.appendSlice("\x1b]8;;\x1b\\");
        }
        if (ap := _.active_prefix) {
            if (ap.items.len > 0) {
                try out.appendSlice(ANSI_RESET);
            }
        }
    }

    /// Writes reopening escape sequences at the start of the next wrapped line.
    pub fn writeLineReopen(alloc: std.mem.Allocator, out: *OwnedBytes): !void {
        * = alloc;
        if (ap := _.active_prefix) {
            if (ap.items.len > 0) {
                try out.appendSlice(ap.items);
            }
        }
        if (_.in_osc8) {
            if (ob := _.osc8_open) {
                if (ob.items.len > 0) {
                    try out.appendSlice(ob.items);
                }
            }
        }
    }

    /// Returns the last active prefix slice (useful for `suffix_try_color`).
    pub fn currentPrefix(): []const u8 {
        if (ap := _.active_prefix) return ap.items;
        return "";
    }
}

/// Wrapping mode options for `AdvancedWrap`.
pub struct WrapOptions {
    pub max_width: usize,
    pub keep_words: bool = true,
    pub break_hyphens: bool = true,
    pub trim_leading_spaces: bool = true,
    pub preserve_ansi: bool = true,

    pub static fn init(max_width: usize): WrapOptions {
        return WrapOptions { .max_width = max_width };
    }

    pub static fn hard(max_width: usize): WrapOptions {
        return WrapOptions {
            .max_width = max_width,
            .keep_words = false,
            .break_hyphens = false,
        };
    }
}

/// Returns `true` if `cp` is a CJK/fullwidth codepoint where line breaks are valid between any two characters.
pub fn isCjkBreakable(cp: u21): bool {
    if (cp >= 0x4E00 && cp <= 0x9FFF) return true; // CJK Unified Ideographs
    if (cp >= 0x3400 && cp <= 0x4DBF) return true; // CJK Extension A
    if (cp >= 0x3040 && cp <= 0x30FF) return true; // Hiragana & Katakana
    if (cp >= 0xAC00 && cp <= 0xD7AF) return true; // Hangul Syllables
    if (cp >= 0xFF01 && cp <= 0xFF60) return true; // Fullwidth Forms
    return false;
}

/// Wraps `text` with full ANSI SGR + OSC-8 hyperlink preservation, optional word-boundary
/// preservation, hyphen-splitting, and CJK character boundary handling.
pub fn wrapTextAdvanced(alloc: std.mem.Allocator, text: []const u8, opts: WrapOptions): ![]u8 {
    if (opts.max_width == 0) {
        return try unsafe { alloc.dupe(u8, "") };
    }

    let out = OwnedBytes.init(alloc);

    let it = getLines(text);
    let first_line = true;
    while (ln := it.next()) {
        if (!first_line) {
            try out.appendByte('\n');
        }
        first_line = false;

        if (getLineWidth(ln) <= opts.max_width) {
            try out.appendSlice(ln);
            continue;
        }

        if (!opts.keep_words) {
            try wrapSingleLineHardAnsi(alloc, &out, ln, opts.max_width, opts.preserve_ansi);
        } else {
            try wrapSingleLineSmartAnsi(alloc, &out, ln, opts);
        }
    }

    return try out.toOwnedSlice();
}

fn wrapSingleLineHardAnsi(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    line: []const u8,
    max_width: usize,
    preserve_ansi: bool,
): !void {
    let state = AnsiWrapState.init();
    defer state.deinit(alloc);

    let i: usize = 0;
    let cur_w: usize = 0;

    while (i < line.len) {
        if (line[i] == 0x1b) {
            const seq = scanAnsiSequence(line, i);
            if (seq > 0) {
                const slice = line[i..i + seq];
                if (preserve_ansi) {
                    try state.feedSequence(alloc, slice);
                    try out.appendSlice(slice);
                }
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(line, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);

        if (cur_w > 0 && cur_w + cw > max_width) {
            if (preserve_ansi) try state.writeLineClose(alloc, out);
            try out.appendByte('\n');
            if (preserve_ansi) try state.writeLineReopen(alloc, out);
            cur_w = 0;
        }

        try out.appendSlice(line[i..i + decoded.len]);
        cur_w += cw;
        i += decoded.len;
    }
}

fn wrapSingleLineSmartAnsi(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    line: []const u8,
    opts: WrapOptions,
): !void {
    let state = AnsiWrapState.init();
    defer state.deinit(alloc);

    let line_buf = OwnedBytes.init(alloc);

    let i: usize = 0;
    let cur_w: usize = 0;
    let last_break_buf_idx: usize? = null;
    let last_break_input_idx: usize? = null;

    while (i < line.len) {
        if (line[i] == 0x1b) {
            const seq = scanAnsiSequence(line, i);
            if (seq > 0) {
                const slice = line[i..i + seq];
                if (opts.preserve_ansi) {
                    try state.feedSequence(alloc, slice);
                    try line_buf.appendSlice(slice);
                }
                i += seq;
                continue;
            }
        }

        const decoded = decodeUtf8At(line, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);

        if (cur_w > 0 && cur_w + cw > opts.max_width) {
            if (brk_buf := last_break_buf_idx) {
                // Flush up to the last break point
                try out.appendSlice(line_buf.items[0..brk_buf]);
                if (opts.preserve_ansi) try state.writeLineClose(alloc, out);
                try out.appendByte('\n');
                if (opts.preserve_ansi) try state.writeLineReopen(alloc, out);

                line_buf.clearRetainingCapacity();
                cur_w = 0;
                last_break_buf_idx = null;
                if (brk_in := last_break_input_idx) {
                    i = brk_in;
                    last_break_input_idx = null;
                    if (opts.trim_leading_spaces) {
                        while (i < line.len && line[i] == ' ') {
                            i += 1;
                        }
                    }
                    continue;
                }
            } else {
                // No break opportunity in this word: hard break here
                try out.appendSlice(line_buf.items);
                if (opts.preserve_ansi) try state.writeLineClose(alloc, out);
                try out.appendByte('\n');
                if (opts.preserve_ansi) try state.writeLineReopen(alloc, out);

                line_buf.clearRetainingCapacity();
                cur_w = 0;
            }
        }

        // Record break points
        if (decoded.cp == ' ') {
            last_break_buf_idx = line_buf.items.len;
            last_break_input_idx = i + decoded.len;
        } else if (opts.break_hyphens && decoded.cp == '-') {
            try line_buf.appendSlice(line[i..i + decoded.len]);
            cur_w += cw;
            i += decoded.len;
            last_break_buf_idx = line_buf.items.len;
            last_break_input_idx = i;
            continue;
        } else if (isCjkBreakable(decoded.cp)) {
            try line_buf.appendSlice(line[i..i + decoded.len]);
            cur_w += cw;
            i += decoded.len;
            last_break_buf_idx = line_buf.items.len;
            last_break_input_idx = i;
            continue;
        }

        try line_buf.appendSlice(line[i..i + decoded.len]);
        cur_w += cw;
        i += decoded.len;
    }

    if (line_buf.items.len > 0) {
        try out.appendSlice(line_buf.items);
    }
}

/// Truncates `text` to `max_width` display columns, optionally inheriting the last active
/// ANSI foreground/background color onto `suffix` (`suffix_try_color` from upstream `Truncate`).
pub fn truncateTryColor(
    alloc: std.mem.Allocator,
    text: []const u8,
    max_width: usize,
    suffix: []const u8,
    try_color: bool,
): ![]u8 {
    if (getLineWidth(text) <= max_width) {
        return try unsafe { alloc.dupe(u8, text) };
    }

    const sw = getLineWidth(suffix);
    const keep_w = if (max_width > sw) max_width - sw else 0;

    let out = OwnedBytes.init(alloc);

    let state = AnsiWrapState.init();
    defer state.deinit(alloc);

    let i: usize = 0;
    let cur_w: usize = 0;

    while (i < text.len) {
        if (text[i] == 0x1b) {
            const seq = scanAnsiSequence(text, i);
            if (seq > 0) {
                const slice = text[i..i + seq];
                try state.feedSequence(alloc, slice);
                try out.appendSlice(slice);
                i += seq;
                continue;
            }
        }
        const decoded = decodeUtf8At(text, i);
        if (decoded.len == 0) break;
        const cw = getCharWidth(decoded.cp);
        if (cur_w + cw > keep_w) break;
        try out.appendSlice(text[i..i + decoded.len]);
        cur_w += cw;
        i += decoded.len;
    }

    if (suffix.len > 0) {
        if (try_color && state.isActive()) {
            // Suffix inherits currently open ANSI color, then closes it
            try out.appendSlice(suffix);
            try state.writeLineClose(alloc, &out);
        } else {
            if (state.isActive()) {
                try state.writeLineClose(alloc, &out);
            }
            try out.appendSlice(suffix);
        }
    } else if (state.isActive()) {
        try state.writeLineClose(alloc, &out);
    }

    return try out.toOwnedSlice();
}

/// Detailed breakdown of a table's horizontal space budget (borders, margins, padding, content).
pub struct TableWidthBudget {
    pub total_width: usize = 0,
    pub border_width: usize = 0,
    pub margin_width: usize = 0,
    pub padding_width: usize = 0,
    pub content_width: usize = 0,
    pub min_feasible_width: usize = 0,

    /// Analyzes the width budget of `(records, cfg)` using `dims`.
    pub static fn analyze(
        alloc: std.mem.Allocator,
        records: *const VecRecords,
        cfg: *const SpannedConfig,
    ): !TableWidthBudget {
        let dims = CompleteDimension.init();
        defer dims.deinit(alloc);
        try dims.estimate(alloc, records, cfg);

        const n_cols = records.countColumns();
        const border_w = cfg.countVertical(n_cols);
        const margin = cfg.getMargin();
        const margin_w = margin.left.size + margin.right.size;

        let pad_w: usize = 0;
        let col_sum: usize = 0;
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const p = cfg.getPadding(Position.init(0, c));
            pad_w += p.left.size + p.right.size;
            col_sum += dims.getWidth(c);
        }

        const content_w = if (col_sum > pad_w) col_sum - pad_w else 0;
        const min_w = border_w + margin_w + pad_w + n_cols;
        return TableWidthBudget {
            .total_width = border_w + margin_w + col_sum,
            .border_width = border_w,
            .margin_width = margin_w,
            .padding_width = pad_w,
            .content_width = content_w,
            .min_feasible_width = min_w,
        };
    }

    /// Returns `true` if the table can fit into `target_width` without dropping below 1 char per column.
    pub fn canFit(target_width: usize): bool {
        return target_width >= _.min_feasible_width;
    }

    /// Computes how many columns of content width must be reclaimed to fit into `target_width`.
    pub fn overflowBy(target_width: usize): usize {
        if (_.total_width <= target_width) return 0;
        return _.total_width - target_width;
    }
}

/// Proportionally scales column widths to match `target_total_content_width` while respecting
/// minimum floor widths per column.
pub fn scaleWidthsProportionally(
    alloc: std.mem.Allocator,
    widths: []const usize,
    min_widths: []const usize,
    target_sum: usize,
): ![]usize {
    let out = try unsafe { alloc.dupe(usize, widths) };
    errdefer { unsafe { alloc.free(out); } }
    if (out.len == 0) return out;

    let current_sum: usize = 0;
    for (w of out) current_sum += w;
    if (current_sum == target_sum || current_sum == 0) return out;

    if (current_sum > target_sum) {
        let excess = current_sum - target_sum;
        // First pass: proportional shrink
        let i: usize = 0;
        while (i < out.len && excess > 0) {
            defer i += 1;
            const floor = if (i < min_widths.len) min_widths[i] else 0;
            const room = if (out[i] > floor) out[i] - floor else 0;
            if (room == 0) continue;
            const share = (excess * out[i]) / current_sum;
            const cut = if (share > room) room else share;
            out[i] -= cut;
            excess -= cut;
        }
        // Second pass: peaker cleanup for rounding remainder
        if (excess > 0) {
            let p = Peaker.max(true);
            * = p.shrinkValues(out, min_widths, excess);
        }
    } else {
        let extra = target_sum - current_sum;
        let i: usize = 0;
        while (i < out.len && extra > 0) {
            defer i += 1;
            const share = (extra * out[i]) / current_sum;
            out[i] += share;
            extra -= share;
        }
        if (extra > 0) {
            let p = Peaker.min(true);
            * = p.growValues(out, extra);
        }
    }

    return out;
}
