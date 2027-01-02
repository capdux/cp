// Specialized high-level table views built on `tabled`:
// `KeyValueTable`, `CardTable`, `MatrixTable`, and `CalendarTable`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { copyStruct } from "./util.cp";
import {
    AlignmentHorizontal,
    Entity,
    HorizontalLineChar,
    Position,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { Builder } from "./builder.cp";
import { BorderColor, Color } from "./color.cp";
import { CellOption, Modify } from "./layout_ops.cp";
import { Columns, Rows } from "./object.cp";
import { Style } from "./style.cp";
import { Table, TableOption } from "./tables.cp";

/// Entry in a `KeyValueTable` (either a key-value pair or a section divider).
pub enum KvEntryKind {
    Pair,
    Section,
    Blank,
}

pub struct KvEntry {
    pub kind: KvEntryKind,
    pub key: []u8,
    pub value: []u8,
    pub indent: usize = 0,
    pub value_color: Color? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Clean 2-column aligned key-value inspector with section headers, indentation,
/// custom key-value separator (`:`, `=`, `->`), and optional box frame.
pub struct KeyValueTable {
    pub entries: ManagedVec<KvEntry>? = null,
    pub separator: []const u8 = " : ",
    pub key_color: Color? = null,
    pub section_color: Color? = Color.FG_CYAN,
    pub align_keys_right: bool = false,
    pub indent_width: usize = 2,
    pub frame_style: Style? = null,
    pub title: ([]const u8)? = null,

    pub static fn init(): KeyValueTable {
        return KeyValueTable {};
    }

    fn ensureEntries(*_, alloc: std.mem.Allocator): *ManagedVec<KvEntry> {
        if (_.entries == null) {
            _.entries = ManagedVec<KvEntry>.init(alloc);
        }
        return &_.entries.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            for (*e of _.entries.?.items) e.deinit(alloc);
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    pub fn withSeparator(*_, sep: []const u8): *KeyValueTable {
        _.separator = sep;
        return _;
    }

    pub fn withKeyColor(*_, clr: Color): *KeyValueTable {
        _.key_color = clr;
        return _;
    }

    pub fn withSectionColor(*_, clr: Color): *KeyValueTable {
        _.section_color = clr;
        return _;
    }

    pub fn alignKeysRight(*_, on: bool): *KeyValueTable {
        _.align_keys_right = on;
        return _;
    }

    pub fn withFrame(*_, s: Style): *KeyValueTable {
        _.frame_style = s;
        return _;
    }

    pub fn withTitle(*_, t: []const u8): *KeyValueTable {
        _.title = t;
        return _;
    }

    pub fn add(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !*KeyValueTable {
        try _.ensureEntries(alloc).push(KvEntry {
            .kind = .Pair,
            .key = try unsafe { alloc.dupe(u8, key) },
            .value = try unsafe { alloc.dupe(u8, value) },
            .indent = 0,
        });
        return _;
    }

    pub fn addIndented(*_, alloc: std.mem.Allocator, indent: usize, key: []const u8, value: []const u8): !*KeyValueTable {
        try _.ensureEntries(alloc).push(KvEntry {
            .kind = .Pair,
            .key = try unsafe { alloc.dupe(u8, key) },
            .value = try unsafe { alloc.dupe(u8, value) },
            .indent = indent,
        });
        return _;
    }

    pub fn addColored(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8, clr: Color): !*KeyValueTable {
        try _.ensureEntries(alloc).push(KvEntry {
            .kind = .Pair,
            .key = try unsafe { alloc.dupe(u8, key) },
            .value = try unsafe { alloc.dupe(u8, value) },
            .indent = 0,
            .value_color = clr,
        });
        return _;
    }

    pub fn addSection(*_, alloc: std.mem.Allocator, name: []const u8): !*KeyValueTable {
        try _.ensureEntries(alloc).push(KvEntry {
            .kind = .Section,
            .key = try unsafe { alloc.dupe(u8, name) },
            .value = try unsafe { alloc.dupe(u8, "") },
        });
        return _;
    }

    pub fn addBlank(*_, alloc: std.mem.Allocator): !*KeyValueTable {
        try _.ensureEntries(alloc).push(KvEntry {
            .kind = .Blank,
            .key = try unsafe { alloc.dupe(u8, "") },
            .value = try unsafe { alloc.dupe(u8, "") },
        });
        return _;
    }

    /// Renders this `KeyValueTable` into an owned UTF-8 string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        if (fs := _.frame_style) {
            let tbl = try _.toTable(alloc, fs);
            defer tbl.deinit(alloc);
            return try tbl.toString(alloc);
        }

        const entry_slice: []const KvEntry = if (es := _.entries) es.items else &.{};

        let max_key_w: usize = 0;
        for (e of entry_slice) {
            if (e.kind == .Pair) {
                const kw = e.indent * _.indent_width + getLineWidth(e.key);
                if (kw > max_key_w) max_key_w = kw;
            }
        }

        let out = OwnedBytes.init(alloc);

        let first = true;
        if (t := _.title) {
            try out.appendSlice(t);
            try out.appendByte('\n');
            try repeatCharBuf(&out, '─', getLineWidth(t));
            first = false;
        }

        for (e of entry_slice) {
            if (!first) try out.appendByte('\n');
            first = false;

            switch (e.kind) {
                .Blank => {},
                .Section => {
                    if (sc := _.section_color) try out.appendSlice(sc.getPrefix());
                    try out.appendSlice("[ ");
                    try out.appendSlice(e.key);
                    try out.appendSlice(" ]");
                    if (sc := _.section_color) try out.appendSlice(sc.getSuffix());
                },
                .Pair => {
                    const ind_sp = e.indent * _.indent_width;
                    const kw = ind_sp + getLineWidth(e.key);
                    const pad = if (max_key_w > kw) max_key_w - kw else 0;

                    if (_.align_keys_right) {
                        try repeatCharBuf(&out, ' ', pad + ind_sp);
                        if (kc := _.key_color) try out.appendSlice(kc.getPrefix());
                        try out.appendSlice(e.key);
                        if (kc := _.key_color) try out.appendSlice(kc.getSuffix());
                    } else {
                        try repeatCharBuf(&out, ' ', ind_sp);
                        if (kc := _.key_color) try out.appendSlice(kc.getPrefix());
                        try out.appendSlice(e.key);
                        if (kc := _.key_color) try out.appendSlice(kc.getSuffix());
                        try repeatCharBuf(&out, ' ', pad);
                    }

                    try out.appendSlice(_.separator);
                    if (vc := e.value_color) try out.appendSlice(vc.getPrefix());
                    try out.appendSlice(e.value);
                    if (vc := e.value_color) try out.appendSlice(vc.getSuffix());
                },
            }
        }

        return try out.toOwnedSlice();
    }

    /// Converts this `KeyValueTable` into a framed `Table`.
    pub fn toTable(alloc: std.mem.Allocator, style: Style): !Table {
        let tbl = try Table.empty(alloc);
        errdefer tbl.deinit(alloc);

        const entry_slice: []const KvEntry = if (es := _.entries) es.items else &.{};

        for (e of entry_slice) {
            const row_idx = tbl.countRows();
            switch (e.kind) {
                .Blank => {
                    const row: [2][]const u8 = ["", ""];
                    try tbl.records.pushRow(alloc, &row);
                },
                .Section => {
                    const row: [2][]const u8 = [e.key, ""];
                    try tbl.records.pushRow(alloc, &row);
                    try tbl.cfg.setColumnSpan(alloc, Position.init(row_idx, 0), 2);
                    if (sc := _.section_color) {
                        try sc.applyEntity(alloc, &tbl.cfg, Entity.row(row_idx));
                    }
                },
                .Pair => {
                    let kbuf = OwnedBytes.init(alloc);
                    try repeatCharBuf(&kbuf, ' ', e.indent * _.indent_width);
                    try kbuf.appendSlice(e.key);
                    const row: [2][]const u8 = [kbuf.items, e.value];
                    try tbl.records.pushRow(alloc, &row);
                    if (kc := _.key_color) {
                        try kc.applyEntity(alloc, &tbl.cfg, Entity.cell(row_idx, 0));
                    }
                    if (vc := e.value_color) {
                        try vc.applyEntity(alloc, &tbl.cfg, Entity.cell(row_idx, 1));
                    }
                },
            }
        }

        * = try tbl.withStyle(alloc, style);
        if (_.align_keys_right) {
            * = try tbl.withModify(alloc, Modify.new(Columns.first().toObject(), CellOption.alignment(Alignment.right())));
        }
        return tbl;
    }
}

/// Bracket style for `MatrixTable`.
pub enum MatrixBracket {
    Square,
    Paren,
    Pipe,
    DoublePipe,
    Curly,
    Boxed,
}

/// Renders a 2D numeric matrix with uniform column alignment, precision control, and mathematical brackets.
pub struct MatrixTable {
    pub rows: usize,
    pub cols: usize,
    pub data: ManagedVec<f64>,
    pub bracket: MatrixBracket = .Square,
    pub precision: usize = 2,
    pub row_labels: ManagedVec<[]u8>,
    pub col_labels: ManagedVec<[]u8>,

    pub static fn init(alloc: std.mem.Allocator, rows: usize, cols: usize, values: []const f64): !MatrixTable {
        let m = MatrixTable {
            .rows = rows,
            .cols = cols,
            .data = ManagedVec<f64>.init(alloc),
            .row_labels = ManagedVec<[]u8>.init(alloc),
            .col_labels = ManagedVec<[]u8>.init(alloc),
        };
        errdefer m.deinit(alloc);
        try m.data.reserve(rows * cols);
        let i: usize = 0;
        while (i < rows * cols) {
            defer i += 1;
            const v: f64 = if (i < values.len) values[i] else 0.0;
            try m.data.push(v);
        }
        return m;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit();
        for (s of _.row_labels.items) unsafe { alloc.free(s); }
        _.row_labels.deinit();
        for (s of _.col_labels.items) unsafe { alloc.free(s); }
        _.col_labels.deinit();
    }

    pub fn withBracket(*_, b: MatrixBracket): *MatrixTable {
        _.bracket = b;
        return _;
    }

    pub fn withPrecision(*_, p: usize): *MatrixTable {
        _.precision = p;
        return _;
    }

    pub fn setLabels(*_, alloc: std.mem.Allocator, r_labels: []const []const u8, c_labels: []const []const u8): !*MatrixTable {
        for (s of _.row_labels.items) unsafe { alloc.free(s); }
        _.row_labels.clearRetainingCapacity();
        for (s of r_labels) try _.row_labels.push(try unsafe { alloc.dupe(u8, s) });

        for (s of _.col_labels.items) unsafe { alloc.free(s); }
        _.col_labels.clearRetainingCapacity();
        for (s of c_labels) try _.col_labels.push(try unsafe { alloc.dupe(u8, s) });
        return _;
    }

    pub fn get(r: usize, c: usize): f64 {
        if (r >= _.rows || c >= _.cols) return 0.0;
        return _.data.items[r * _.cols + c];
    }

    pub fn set(*_, r: usize, c: usize, val: f64) {
        if (r < _.rows && c < _.cols) {
            _.data.items[r * _.cols + c] = val;
        }
    }

    /// Formats a float according to `_.precision` (0..4 decimal places).
    fn formatElem(alloc: std.mem.Allocator, val: f64): ![]u8 {
        if (_.precision == 0) return try std.fmt.allocPrint(alloc, "{d:.0}", .{ val });
        if (_.precision == 1) return try std.fmt.allocPrint(alloc, "{d:.1}", .{ val });
        if (_.precision == 2) return try std.fmt.allocPrint(alloc, "{d:.2}", .{ val });
        if (_.precision == 3) return try std.fmt.allocPrint(alloc, "{d:.3}", .{ val });
        return try std.fmt.allocPrint(alloc, "{d:.4}", .{ val });
    }

    /// Renders this matrix into an owned UTF-8 string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        if (_.rows == 0 || _.cols == 0) return try unsafe { alloc.dupe(u8, "[]") };

        if (_.bracket == .Boxed) {
            let tbl = try _.toTable(alloc);
            defer tbl.deinit(alloc);
            return try tbl.toString(alloc);
        }

        // Format all elements and find per-column max width
        let formatted = ManagedVec<[]u8>.init(alloc);
        defer {
            for (s of formatted.items) unsafe { alloc.free(s); }
            formatted.deinit();
        }
        let col_w = try unsafe { alloc.alloc(usize, _.cols) };
        defer { unsafe { alloc.free(col_w); } }
        @memset(col_w, 0);

        let r: usize = 0;
        while (r < _.rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < _.cols) {
                defer c += 1;
                const s = try _.formatElem(alloc, _.get(r, c));
                try formatted.push(s);
                const w = getLineWidth(s);
                if (w > col_w[c]) col_w[c] = w;
            }
        }

        let out = OwnedBytes.init(alloc);

        r = 0;
        while (r < _.rows) {
            defer r += 1;
            if (r > 0) try out.appendByte('\n');

            const is_first = r == 0;
            const is_last = r + 1 == _.rows;
            const is_single = _.rows == 1;

            try writeMatrixLeftBracket(&out, _.bracket, is_first, is_last, is_single);
            try out.appendByte(' ');

            let c: usize = 0;
            while (c < _.cols) {
                defer c += 1;
                if (c > 0) try out.appendSlice("  ");
                const s = formatted.items[r * _.cols + c];
                const w = getLineWidth(s);
                try repeatCharBuf(&out, ' ', col_w[c] - w);
                try out.appendSlice(s);
            }

            try out.appendByte(' ');
            try writeMatrixRightBracket(&out, _.bracket, is_first, is_last, is_single);
        }

        return try out.toOwnedSlice();
    }

    /// Converts this matrix (including optional row/column labels) into a standard `Table`.
    pub fn toTable(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const has_r = _.row_labels.items.len > 0;
        const has_c = _.col_labels.items.len > 0;

        if (has_c) {
            let hdr = ManagedVec<[]const u8>.init(alloc);
            if (has_r) try hdr.push("");
            let c: usize = 0;
            while (c < _.cols) {
                defer c += 1;
                const lbl = if (c < _.col_labels.items.len) _.col_labels.items[c] else "";
                try hdr.push(lbl);
            }
            * = try b.pushRecord(alloc, hdr.items);
        }

        let r: usize = 0;
        while (r < _.rows) {
            defer r += 1;
            let owned = ManagedVec<[]u8>.init(alloc);
            defer {
                for (s of owned.items) unsafe { alloc.free(s); }
                owned.deinit();
            }
            let row_slices = ManagedVec<[]const u8>.init(alloc);

            if (has_r) {
                const lbl = if (r < _.row_labels.items.len) _.row_labels.items[r] else "";
                try row_slices.push(lbl);
            }
            let c: usize = 0;
            while (c < _.cols) {
                defer c += 1;
                const s = try _.formatElem(alloc, _.get(r, c));
                try owned.push(s);
                try row_slices.push(s);
            }
            * = try b.pushRecord(alloc, row_slices.items);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, Style.rounded());
        * = try tbl.withAlignment(alloc, Alignment.right());
        return tbl;
    }
}

fn writeCharBuf(out: *OwnedBytes, c: u21): !void {
    if (c < 0x80) {
        try out.appendByte(@intCast(c));
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        try out.appendSlice("\xef\xbf\xbd");
        return;
    };
    try out.appendSlice(buf[0..len]);
}

fn repeatCharBuf(out: *OwnedBytes, c: u21, n: usize): !void {
    if (n == 0) return;
    if (c < 0x80) {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendByte(@intCast(c));
        }
        return;
    }
    let buf: [4]u8 = undefined;
    const len = std.unicode.utf8Encode(c, &buf) catch {
        let k: usize = 0;
        while (k < n) {
            defer k += 1;
            try out.appendSlice("\xef\xbf\xbd");
        }
        return;
    };
    let k: usize = 0;
    while (k < n) {
        defer k += 1;
        try out.appendSlice(buf[0..len]);
    }
}

fn writeMatrixLeftBracket(
    out: *OwnedBytes,
    bracket: MatrixBracket,
    is_first: bool,
    is_last: bool,
    is_single: bool,
): !void {
    switch (bracket) {
        .Square => {
            if (is_single) try writeCharBuf(out, '[')
            else if (is_first) try writeCharBuf(out, '┌')
            else if (is_last) try writeCharBuf(out, '└')
            else try writeCharBuf(out, '│');
        },
        .Paren => {
            if (is_single) try writeCharBuf(out, '(')
            else if (is_first) try writeCharBuf(out, '⎛')
            else if (is_last) try writeCharBuf(out, '⎝')
            else try writeCharBuf(out, '⎜');
        },
        .Pipe => try writeCharBuf(out, '│'),
        .DoublePipe => try writeCharBuf(out, '║'),
        .Curly => {
            if (is_single) try writeCharBuf(out, '{')
            else if (is_first) try writeCharBuf(out, '⎧')
            else if (is_last) try writeCharBuf(out, '⎩')
            else try writeCharBuf(out, '⎨');
        },
        .Boxed => try writeCharBuf(out, '│'),
    }
}

fn writeMatrixRightBracket(
    out: *OwnedBytes,
    bracket: MatrixBracket,
    is_first: bool,
    is_last: bool,
    is_single: bool,
): !void {
    switch (bracket) {
        .Square => {
            if (is_single) try writeCharBuf(out, ']')
            else if (is_first) try writeCharBuf(out, '┐')
            else if (is_last) try writeCharBuf(out, '┘')
            else try writeCharBuf(out, '│');
        },
        .Paren => {
            if (is_single) try writeCharBuf(out, ')')
            else if (is_first) try writeCharBuf(out, '⎞')
            else if (is_last) try writeCharBuf(out, '⎠')
            else try writeCharBuf(out, '⎟');
        },
        .Pipe => try writeCharBuf(out, '│'),
        .DoublePipe => try writeCharBuf(out, '║'),
        .Curly => {
            if (is_single) try writeCharBuf(out, '}')
            else if (is_first) try writeCharBuf(out, '⎫')
            else if (is_last) try writeCharBuf(out, '⎭')
            else try writeCharBuf(out, '⎬');
        },
        .Boxed => try writeCharBuf(out, '│'),
    }
}

/// Builds a formatted monthly calendar `Table` for `(year, month)` with optional highlighted day.
pub struct CalendarTable {
    pub year: i32,
    pub month: u8,
    pub highlight_day: u8? = null,
    pub monday_first: bool = true,
    pub style: Style = Style.rounded(),

    pub static fn init(year: i32, month: u8): CalendarTable {
        return CalendarTable {
            .year = year,
            .month = if (month < 1) 1 else if (month > 12) 12 else month,
        };
    }

    pub fn highlightDay(day: u8): CalendarTable {
        let copy = copyStruct(CalendarTable, _);
        copy.highlight_day = day;
        return copy;
    }

    pub fn sundayFirst(): CalendarTable {
        let copy = copyStruct(CalendarTable, _);
        copy.monday_first = false;
        return copy;
    }

    pub fn withStyle(s: Style): CalendarTable {
        let copy = copyStruct(CalendarTable, _);
        copy.style = s;
        return copy;
    }

    pub static fn isLeapYear(y: i32): bool {
        return (@mod(y, 4) == 0 && @mod(y, 100) != 0) || (@mod(y, 400) == 0);
    }

    pub static fn daysInMonth(y: i32, m: u8): u8 {
        switch (m) {
            1, 3, 5, 7, 8, 10, 12 => return 31,
            4, 6, 9, 11 => return 30,
            2 => return if (isLeapYear(y)) 29 else 28,
            else => return 30,
        }
    }

    /// Sakamoto's algorithm returning day of week (0 = Sunday, 1 = Monday, ..., 6 = Saturday).
    pub static fn dayOfWeek(y_in: i32, m: u8, d: u8): u8 {
        const t: [12]i32 = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
        let y = y_in;
        if (m < 3) y -= 1;
        const idx: usize = @intCast(m - 1);
        const raw = y + @divFloor(y, 4) - @divFloor(y, 100) + @divFloor(y, 400) + t[idx] + @as(i32, d);
        return @intCast(@mod(raw, 7));
    }

    /// Builds the monthly calendar as a `Table`.
    pub fn build(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const mon_hdr: [7][]const u8 = ["Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"];
        const sun_hdr: [7][]const u8 = ["Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"];
        * = try b.pushRecord(alloc, if (_.monday_first) &mon_hdr else &sun_hdr);

        const first_dow = dayOfWeek(_.year, _.month, 1);
        const start_col: usize = if (_.monday_first)
            (if (first_dow == 0) 6 else @as(usize, first_dow - 1))
        else
            @as(usize, first_dow);

        const total_days = daysInMonth(_.year, _.month);
        let highlight_pos: Position? = null;

        let day: u8 = 1;
        let week_row: usize = 1;
        while (day <= total_days) {
            let owned = ManagedVec<[]u8>.init(alloc);
            defer {
                for (s of owned.items) unsafe { alloc.free(s); }
                owned.deinit();
            }
            let row_slices: [7][]const u8 = ["", "", "", "", "", "", ""];

            let col: usize = 0;
            while (col < 7) {
                defer col += 1;
                if ((week_row == 1 && col < start_col) || day > total_days) {
                    row_slices[col] = "";
                } else {
                    const s = try std.fmt.allocPrint(alloc, "{d}", .{ day });
                    try owned.push(s);
                    row_slices[col] = s;
                    if (hd := _.highlight_day) {
                        if (hd == day) {
                            highlight_pos = Position.init(week_row, col);
                        }
                    }
                    day += 1;
                }
            }
            * = try b.pushRecord(alloc, &row_slices);
            week_row += 1;
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, _.style);
        * = try tbl.withAlignment(alloc, Alignment.right());
        if (hp := highlight_pos) {
            try Color.REVERSE.applyEntity(alloc, &tbl.cfg, Entity.cell(hp.row, hp.col));
        }
        return tbl;
    }
}
