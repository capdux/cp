// Multi-table DashboardLayout, SplitPaneView, and CalloutBox framing helpers built on `tabled`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    AlignmentHorizontal,
    BordersChar,
    getLineWidth,
    getTextDimension,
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
        defer { unsafe { alloc.free(wrapped); } }

        const dim = getTextDimension(wrapped);
        const title_w = getLineWidth(_.title);
        const min_inner = if (title_w + 4 > dim.max_width + _.pad_h * 2)
            title_w + 4
        else
            dim.max_width + _.pad_h * 2;
        const inner_w = if (min_inner < 4) 4 else min_inner;

        let out = OwnedBytes.init(alloc);

        const b = _.style.borders;
        const tl = b.top_left ?? '+';
        const tr = b.top_right ?? '+';
        const bl = b.bottom_left ?? '+';
        const br = b.bottom_right ?? '+';
        const hch = b.top ?? '-';
        const vch = b.left ?? '|';

        // Top border with embedded title: `╭─ TITLE ────╮`
        if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
        try writeCharBuf(&out, tl);
        try writeCharBuf(&out, hch);
        if (bc := _.border_color) try out.appendSlice(bc.getSuffix());

        if (_.title.len > 0) {
            try out.appendByte(' ');
            if (tc := _.title_color) try out.appendSlice(tc.getPrefix());
            try out.appendSlice(_.title);
            if (tc := _.title_color) try out.appendSlice(tc.getSuffix());
            try out.appendByte(' ');
            const used = 1 + title_w + 2;
            if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
            if (inner_w > used) try repeatCharBuf(&out, hch, inner_w - used);
            try writeCharBuf(&out, tr);
            if (bc := _.border_color) try out.appendSlice(bc.getSuffix());
        } else {
            if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
            if (inner_w > 1) try repeatCharBuf(&out, hch, inner_w - 1);
            try writeCharBuf(&out, tr);
            if (bc := _.border_color) try out.appendSlice(bc.getSuffix());
        }

        // Body lines
        let it = std.mem.splitScalar(u8, wrapped, '\n');
        while (ln := it.next()) {
            try out.appendByte('\n');
            if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
            try writeCharBuf(&out, vch);
            if (bc := _.border_color) try out.appendSlice(bc.getSuffix());

            try repeatCharBuf(&out, ' ', _.pad_h);
            try out.appendSlice(ln);
            const lw = getLineWidth(ln);
            const trailing = if (inner_w > _.pad_h + lw) inner_w - _.pad_h - lw else 0;
            try repeatCharBuf(&out, ' ', trailing);

            if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
            try writeCharBuf(&out, b.right ?? vch);
            if (bc := _.border_color) try out.appendSlice(bc.getSuffix());
        }

        // Bottom border
        try out.appendByte('\n');
        if (bc := _.border_color) try out.appendSlice(bc.getPrefix());
        try writeCharBuf(&out, bl);
        try repeatCharBuf(&out, b.bottom ?? hch, inner_w);
        try writeCharBuf(&out, br);
        if (bc := _.border_color) try out.appendSlice(bc.getSuffix());

        return try out.toOwnedSlice();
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

        let out = OwnedBytes.init(alloc);

        let li: usize = 0;
        while (li < max_h) {
            defer li += 1;
            if (li > 0) try out.appendByte('\n');

            const l_ln = getLineByIndex(left_block, li) ?? "";
            try out.appendSlice(l_ln);
            const lw = getLineWidth(l_ln);
            if (ldim.max_width > lw) try repeatCharBuf(&out, ' ', ldim.max_width - lw);

            try repeatCharBuf(&out, ' ', _.gap);
            if (dc := _.divider_color) try out.appendSlice(dc.getPrefix());
            try writeCharBuf(&out, _.divider);
            if (dc := _.divider_color) try out.appendSlice(dc.getSuffix());
            try repeatCharBuf(&out, ' ', _.gap);

            const r_ln = getLineByIndex(right_block, li) ?? "";
            try out.appendSlice(r_ln);
            const rw = getLineWidth(r_ln);
            if (rdim.max_width > rw) try repeatCharBuf(&out, ' ', rdim.max_width - rw);
        }

        return try out.toOwnedSlice();
    }
}

/// Multi-row dashboard composer combining rows of rendered tables/panels with
/// an optional title header bar, status footer bar, and consistent gutters.
pub struct DashboardLayout {
    pub rows: ManagedVec<ManagedVec<[]u8> >? = null,
    pub title: ([]const u8)? = null,
    pub footer: ([]const u8)? = null,
    pub col_gap: usize = 2,
    pub row_gap: usize = 1,

    pub static fn init(): DashboardLayout {
        return DashboardLayout {};
    }

    fn ensureRows(*_, alloc: std.mem.Allocator): *ManagedVec<ManagedVec<[]u8> > {
        if (_.rows == null) {
            _.rows = ManagedVec<ManagedVec<[]u8> >.init(alloc);
        }
        return &_.rows.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.rows != null) {
            for (*row of _.rows.?.items) {
                for (blk of row.items) unsafe { alloc.free(blk); }
                row.deinit();
            }
            _.rows.?.deinit();
            _.rows = null;
        }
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
        let row = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (s of row.items) unsafe { alloc.free(s); }
            row.deinit();
        }
        try row.push(try unsafe { alloc.dupe(u8, block) });
        try _.ensureRows(alloc).push(row);
        return _;
    }

    /// Adds a row containing multiple side-by-side rendered blocks.
    pub fn addMultiRow(*_, alloc: std.mem.Allocator, blocks: []const []const u8): !*DashboardLayout {
        let row = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (s of row.items) unsafe { alloc.free(s); }
            row.deinit();
        }
        for (b of blocks) {
            try row.push(try unsafe { alloc.dupe(u8, b) });
        }
        try _.ensureRows(alloc).push(row);
        return _;
    }

    /// Renders the complete multi-panel dashboard into an owned UTF-8 string.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let row_blocks = ManagedVec<[]u8>.init(alloc);
        defer {
            for (s of row_blocks.items) unsafe { alloc.free(s); }
            row_blocks.deinit();
        }

        if (rs := _.rows) {
            for (r of rs.items) {
                let slices = ManagedVec<[]const u8>.init(alloc);
                for (b of r.items) try slices.push(b);
                const merged = try GridComposer.horizontal(alloc, slices.items, _.col_gap);
                try row_blocks.push(merged);
            }
        }

        let all_slices = ManagedVec<[]const u8>.init(alloc);
        if (t := _.title) try all_slices.push(t);
        for (rb of row_blocks.items) try all_slices.push(rb);
        if (f := _.footer) try all_slices.push(f);

        return try GridComposer.vertical(alloc, all_slices.items, _.row_gap, .Left);
    }
}

fn writeCharBuf(out: *OwnedBytes, c: u21): !void {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendByte('?');
        return;
    };
    try out.appendSlice(buf[0..n]);
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    let i: usize = 0;
    while (i < n) {
        defer i += 1;
        try writeCharBuf(out, c);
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
