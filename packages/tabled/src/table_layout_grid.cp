// Multi-table DashboardLayout, SplitPaneView, and CalloutBox framing helpers built on `tabled`.

const std = @import("std");
import {
    AlignmentHorizontal,
    BordersChar,
    getLineWidth,
    getTextDimension,
    repeatChar,
    writeChar,
} from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { GridComposer } from "./derive_assert_extended.cp";
import { Style } from "./style.cp";
import { Table } from "./tables.cp";
import { wrapText, copyStruct } from "./util.cp";

/// Severity/intent kind for `CalloutBox`.
pub enum CalloutKind {
    Note,
    Tip,
    Info,
    Warning,
    Error,
    Success,

    pub fn defaultTitle(): []const u8 {
        switch (_) {
            .Note => return "NOTE",
            .Tip => return "TIP",
            .Info => return "INFO",
            .Warning => return "WARNING",
            .Error => return "ERROR",
            .Success => return "SUCCESS",
        }
    }

    pub fn defaultColor(): Color {
        switch (_) {
            .Note => return Color.FG_WHITE,
            .Tip => return Color.FG_GREEN,
            .Info => return Color.FG_CYAN,
            .Warning => return Color.FG_YELLOW,
            .Error => return Color.FG_RED,
            .Success => return Color.FG_BRIGHT_GREEN,
        }
    }
}

/// Renders a framed text callout box with a title embedded in the top border,
/// word-wrapped body text, padding, and ANSI border color.
pub struct CalloutBox {
    pub title: []const u8,
    pub body: []const u8,
    pub max_width: usize = 60,
    pub pad_h: usize = 1,
    pub style: Style = Style.rounded(),
    pub border_color: Color? = null,
    pub title_color: Color? = null,

    pub static fn new(title: []const u8, body: []const u8): CalloutBox {
        return CalloutBox { .title = title, .body = body };
    }

    pub static fn fromKind(kind: CalloutKind, body: []const u8): CalloutBox {
        return CalloutBox {
            .title = kind.defaultTitle(),
            .body = body,
            .border_color = kind.defaultColor(),
            .title_color = kind.defaultColor(),
        };
    }

    pub fn withMaxWidth(w: usize): CalloutBox {
        let copy = copyStruct(CalloutBox, _);
        copy.max_width = if (w < 8) 8 else w;
        return copy;
    }

    pub fn withStyle(s: Style): CalloutBox {
        let copy = copyStruct(CalloutBox, _);
        copy.style = s;
        return copy;
    }

    pub fn withBorderColor(clr: Color): CalloutBox {
        let copy = copyStruct(CalloutBox, _);
        copy.border_color = clr;
        return copy;
    }

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        const inner_budget = if (_.max_width > 2 + _.pad_h * 2) _.max_width - 2 - _.pad_h * 2 else 4;
        const wrapped = try wrapText(alloc, _.body, inner_budget, true);
        defer alloc.free(wrapped);

        const dim = getTextDimension(wrapped);
        const title_w = getLineWidth(_.title);
        const min_inner = if (title_w + 4 > dim.max_width + _.pad_h * 2)
            title_w + 4
        else
            dim.max_width + _.pad_h * 2;
        const inner_w = if (min_inner < 4) 4 else min_inner;

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        const b = _.style.borders;
        const tl = b.top_left ?? '+';
        const tr = b.top_right ?? '+';
        const bl = b.bottom_left ?? '+';
        const br = b.bottom_right ?? '+';
        const hch = b.top ?? '-';
        const vch = b.left ?? '|';

        // Top border with embedded title: `╭─ TITLE ────╮`
        if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
        try writeChar(alloc, &out, tl);
        try writeChar(alloc, &out, hch);
        if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());

        if (_.title.len > 0) {
            try out.append(alloc, ' ');
            if (tc := _.title_color) try out.appendSlice(alloc, tc.getPrefix());
            try out.appendSlice(alloc, _.title);
            if (tc := _.title_color) try out.appendSlice(alloc, tc.getSuffix());
            try out.append(alloc, ' ');
            const used = 1 + title_w + 2;
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
            if (inner_w > used) try repeatChar(alloc, &out, hch, inner_w - used);
            try writeChar(alloc, &out, tr);
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());
        } else {
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
            if (inner_w > 1) try repeatChar(alloc, &out, hch, inner_w - 1);
            try writeChar(alloc, &out, tr);
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());
        }

        // Body lines
        let it = std.mem.splitScalar(u8, wrapped, '\n');
        while (ln := it.next()) {
            try out.append(alloc, '\n');
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
            try writeChar(alloc, &out, vch);
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());

            try repeatChar(alloc, &out, ' ', _.pad_h);
            try out.appendSlice(alloc, ln);
            const lw = getLineWidth(ln);
            const trailing = if (inner_w > _.pad_h + lw) inner_w - _.pad_h - lw else 0;
            try repeatChar(alloc, &out, ' ', trailing);

            if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
            try writeChar(alloc, &out, b.right ?? vch);
            if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());
        }

        // Bottom border
        try out.append(alloc, '\n');
        if (bc := _.border_color) try out.appendSlice(alloc, bc.getPrefix());
        try writeChar(alloc, &out, bl);
        try repeatChar(alloc, &out, b.bottom ?? hch, inner_w);
        try writeChar(alloc, &out, br);
        if (bc := _.border_color) try out.appendSlice(alloc, bc.getSuffix());

        return try out.toOwnedSlice(alloc);
    }
}

/// Side-by-side master/detail split pane renderer with a vertical divider line.
pub struct SplitPaneView {
    pub divider: u21 = '│',
    pub gap: usize = 1,
    pub divider_color: Color? = null,

    pub static fn init(): SplitPaneView {
        return SplitPaneView {};
    }

    pub fn withDivider(c: u21): SplitPaneView {
        let copy = copyStruct(SplitPaneView, _);
        copy.divider = c;
        return copy;
    }

    pub fn withGap(g: usize): SplitPaneView {
        let copy = copyStruct(SplitPaneView, _);
        copy.gap = g;
        return copy;
    }

    pub fn withDividerColor(clr: Color): SplitPaneView {
        let copy = copyStruct(SplitPaneView, _);
        copy.divider_color = clr;
        return copy;
    }

    /// Renders `left_block` and `right_block` side by side separated by a styled vertical divider.
    pub fn render(alloc: std.mem.Allocator, left_block: []const u8, right_block: []const u8): ![]u8 {
        const ldim = getTextDimension(left_block);
        const rdim = getTextDimension(right_block);
        const max_h = if (ldim.count_lines > rdim.count_lines) ldim.count_lines else rdim.count_lines;

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        let li: usize = 0;
        while (li < max_h) {
            defer li += 1;
            if (li > 0) try out.append(alloc, '\n');

            const l_ln = getLineByIndex(left_block, li) ?? "";
            try out.appendSlice(alloc, l_ln);
            const lw = getLineWidth(l_ln);
            if (ldim.max_width > lw) try repeatChar(alloc, &out, ' ', ldim.max_width - lw);

            try repeatChar(alloc, &out, ' ', _.gap);
            if (dc := _.divider_color) try out.appendSlice(alloc, dc.getPrefix());
            try writeChar(alloc, &out, _.divider);
            if (dc := _.divider_color) try out.appendSlice(alloc, dc.getSuffix());
            try repeatChar(alloc, &out, ' ', _.gap);

            const r_ln = getLineByIndex(right_block, li) ?? "";
            try out.appendSlice(alloc, r_ln);
            const rw = getLineWidth(r_ln);
            if (rdim.max_width > rw) try repeatChar(alloc, &out, ' ', rdim.max_width - rw);
        }

        return try out.toOwnedSlice(alloc);
    }
}

/// Multi-row dashboard composer combining rows of rendered tables/panels with
/// an optional title header bar, status footer bar, and consistent gutters.
pub struct DashboardLayout {
    pub rows: std.ArrayList(std.ArrayList([]u8)) = .empty,
    pub title: ([]const u8)? = null,
    pub footer: ([]const u8)? = null,
    pub col_gap: usize = 2,
    pub row_gap: usize = 1,

    pub static fn init(): DashboardLayout {
        return DashboardLayout {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*row of _.rows.items) {
            for (blk of row.items) alloc.free(blk);
            row.deinit(alloc);
        }
        _.rows.deinit(alloc);
    }

    pub fn setTitle(*_, t: []const u8): *DashboardLayout {
        _.title = t;
        return _;
    }

    pub fn setFooter(*_, f: []const u8): *DashboardLayout {
        _.footer = f;
        return _;
    }

    pub fn setGaps(*_, col_gap: usize, row_gap: usize): *DashboardLayout {
        _.col_gap = col_gap;
        _.row_gap = row_gap;
        return _;
    }

    /// Adds a row containing a single full-width rendered block.
    pub fn addSingleRow(*_, alloc: std.mem.Allocator, block: []const u8): !*DashboardLayout {
        let row: std.ArrayList([]u8) = .empty;
        errdefer {
            for (s of row.items) alloc.free(s);
            row.deinit(alloc);
        }
        try row.append(alloc, try alloc.dupe(u8, block));
        try _.rows.append(alloc, row);
        return _;
    }

    /// Adds a row containing multiple side-by-side rendered blocks.
    pub fn addMultiRow(*_, alloc: std.mem.Allocator, blocks: []const []const u8): !*DashboardLayout {
        let row: std.ArrayList([]u8) = .empty;
        errdefer {
            for (s of row.items) alloc.free(s);
            row.deinit(alloc);
        }
        for (b of blocks) {
            try row.append(alloc, try alloc.dupe(u8, b));
        }
        try _.rows.append(alloc, row);
        return _;
    }

    /// Renders the complete multi-panel dashboard into an owned UTF-8 string.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let row_blocks: std.ArrayList([]u8) = .empty;
        defer {
            for (s of row_blocks.items) alloc.free(s);
            row_blocks.deinit(alloc);
        }

        for (r of _.rows.items) {
            let slices: std.ArrayList([]const u8) = .empty;
            defer slices.deinit(alloc);
            for (b of r.items) try slices.append(alloc, b);
            const merged = try GridComposer.horizontal(alloc, slices.items, _.col_gap);
            try row_blocks.append(alloc, merged);
        }

        let all_slices: std.ArrayList([]const u8) = .empty;
        defer all_slices.deinit(alloc);
        if (t := _.title) try all_slices.append(alloc, t);
        for (rb of row_blocks.items) try all_slices.append(alloc, rb);
        if (f := _.footer) try all_slices.append(alloc, f);

        return try GridComposer.vertical(alloc, all_slices.items, _.row_gap, .Left);
    }
}

fn getLineByIndex(text: []const u8, target: usize): ([]const u8)? {
    let it = std.mem.splitScalar(u8, text, '\n');
    let idx: usize = 0;
    while (ln := it.next()) {
        if (idx == target) return ln;
        idx += 1;
    }
    return null;
}
