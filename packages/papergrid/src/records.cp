// Records data structures (`StrWithWidth`, `Text`, `VecRecords`, `IterRecords`, `SliceRecords`).
// Ported from `papergrid/src/records/{mod.rs, exact_records.rs, into_records.rs, iter_records.rs, peekable_records.rs, vec_records/mod.rs, vec_records/cell.rs, vec_records/text.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Position } from "./config_types.cp";
import { countLines as utilCountLines, getLineAt, getLines, getLineWidth as utilGetLineWidth, getTextWidth } from "./util.cp";

/// A line slice paired with its pre-calculated terminal display width.
/// Mirrors `papergrid::records::vec_records::StrWithWidth`.
pub struct StrWithWidth {
    pub text: []const u8 = "",
    pub width: usize = 0,

    pub static fn init(text: []const u8, width: usize): StrWithWidth {
        return StrWithWidth {
            text: text,
            width: width,
        };
    }

    pub static fn fromStr(text: []const u8): StrWithWidth {
        return StrWithWidth {
            text: text,
            width: utilGetLineWidth(text),
        };
    }

    pub static fn empty(): StrWithWidth {
        return StrWithWidth {};
    }

    pub fn eql(other: StrWithWidth): bool {
        return _.width == other.width && std.mem.eql(u8, _.text, other.text);
    }
}

/// A `Cell` implementation that caches its display width and pre-split lines.
/// Mirrors `papergrid::records::vec_records::Text<S>`.
pub struct Text {
    pub text: []const u8 = "",
    pub owned_text: ([]u8)? = null,
    pub width: usize = 0,
    pub lines: ManagedVec<StrWithWidth> = ManagedVec<StrWithWidth>.init(std.heap.page_allocator),

    /// Creates a new `Text` cell borrowing `text`, pre-computing width and lines (if multi-line).
    pub static fn init(alloc: std.mem.Allocator, text: []const u8): !Text {
        let info = Text {
            text: text,
            owned_text: null,
            width: 0,
            lines: ManagedVec<StrWithWidth>.init(alloc),
        };
        errdefer info.deinit(alloc);

        const n_lines = utilCountLines(text);
        if (n_lines < 2) {
            info.width = utilGetLineWidth(text);
            return info;
        }

        try info.lines.reserve(n_lines);
        let it = getLines(text);
        while (ln := it.next()) {
            const lw = utilGetLineWidth(ln);
            if (lw > info.width) {
                info.width = lw;
            }
            try info.lines.push(StrWithWidth.init(ln, lw));
        }

        return info;
    }

    /// Creates a new `Text` cell owning a heap-duplicated copy of `text`.
    pub static fn initOwned(alloc: std.mem.Allocator, text: []const u8): !Text {
        const dup = try unsafe { alloc.dupe(u8, text) };
        let info = Text {
            text: dup,
            owned_text: dup,
            width: 0,
            lines: ManagedVec<StrWithWidth>.init(alloc),
        };
        errdefer info.deinit(alloc);

        const n_lines = utilCountLines(dup);
        if (n_lines < 2) {
            info.width = utilGetLineWidth(dup);
            return info;
        }

        try info.lines.reserve(n_lines);
        let it = getLines(dup);
        while (ln := it.next()) {
            const lw = utilGetLineWidth(ln);
            if (lw > info.width) {
                info.width = lw;
            }
            try info.lines.push(StrWithWidth.init(ln, lw));
        }

        return info;
    }

    /// Creates an empty `Text` cell with width 0 and 1 empty line.
    pub static fn empty(): Text {
        return Text {};
    }

    /// Creates a `Text` with exact pre-computed width and lines list.
    pub static fn exact(text: []const u8, width: usize, lines: ManagedVec<StrWithWidth>): Text {
        return Text {
            text: text,
            owned_text: null,
            width: width,
            lines: lines,
        };
    }

    /// Releases lines array and any owned text buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.lines.deinit();
        if (buf := _.owned_text) {
            unsafe { alloc.free(buf); }
            _.owned_text = null;
        }
        _.text = "";
        _.width = 0;
    }

    /// Deep-clones this `Text` cell.
    pub fn clone(alloc: std.mem.Allocator): !Text {
        if (_.owned_text != null) {
            return try Text.initOwned(alloc, _.text);
        }
        return try Text.init(alloc, _.text);
    }

    /// Returns the full underlying text slice.
    pub fn getText(): []const u8 {
        return _.text;
    }

    /// Alias for `getText()`.
    pub fn asStr(): []const u8 {
        return _.text;
    }

    /// Returns the `i`-th line slice.
    pub fn line(i: usize): []const u8 {
        if (i == 0 && _.lines.items.len == 0) {
            return _.text;
        }
        if (i < _.lines.items.len) {
            return _.lines.items[i].text;
        }
        return "";
    }

    /// Returns the number of lines in this cell (always >= 1).
    pub fn countLines(): usize {
        if (_.lines.items.len == 0) {
            return 1;
        }
        return _.lines.items.len;
    }

    /// Returns the cached maximum display width of this cell.
    pub fn getWidth(): usize {
        return _.width;
    }

    /// Returns the cached display width of the `i`-th line.
    pub fn lineWidth(i: usize): usize {
        if (i == 0 && _.lines.items.len == 0) {
            return _.width;
        }
        if (i < _.lines.items.len) {
            return _.lines.items[i].width;
        }
        return 0;
    }

    /// Replaces the text content of this cell in place, recomputing cached widths and lines.
    pub fn setText(*_, alloc: std.mem.Allocator, new_text: []const u8): !void {
        const replacement = try Text.initOwned(alloc, new_text);
        _.deinit(alloc);
        _.text = replacement.text;
        _.owned_text = replacement.owned_text;
        _.width = replacement.width;
        _.lines = replacement.lines;
    }

    /// Equality comparison by text content and cached width.
    pub fn eql(other: Text): bool {
        return _.width == other.width && std.mem.eql(u8, _.text, other.text);
    }
}

/// Allocated 2D grid of `Text` cells with cached widths and line splits.
/// Implements `Records`, `ExactRecords`, and `PeekableRecords` operations.
/// Mirrors `papergrid::records::vec_records::VecRecords<Text<String>>`.
pub struct VecRecords {
    pub data: ManagedVec<ManagedVec<Text> > = ManagedVec<ManagedVec<Text> >.init(std.heap.page_allocator),
    pub count_rows: usize = 0,
    pub count_cols: usize = 0,

    /// Creates an empty `VecRecords`.
    pub static fn empty(): VecRecords {
        return VecRecords {};
    }

    /// Creates a `VecRecords` from a 2D slice of string slices (`[]const []const u8`).
    pub static fn fromSlices(alloc: std.mem.Allocator, rows: []const []const []const u8): !VecRecords {
        let recs = VecRecords {
            data: ManagedVec<ManagedVec<Text> >.init(alloc),
            count_rows: rows.len,
            count_cols: if (rows.len > 0) rows[0].len else 0,
        };
        errdefer recs.deinit(alloc);

        try recs.data.reserve(rows.len);
        for (row_slice of rows) {
            let row_list = ManagedVec<Text>.init(alloc);
            errdefer {
                for (c of row_list.items) {
                    let mc = c;
                    mc.deinit(alloc);
                }
                row_list.deinit();
            }
            try row_list.reserve(row_slice.len);
            for (cell_str of row_slice) {
                const cell = try Text.init(alloc, cell_str);
                try row_list.push(cell);
            }
            try recs.data.push(row_list);
        }

        return recs;
    }

    /// Creates a `VecRecords` from a 2D slice of strings, owning copies of every cell string.
    pub static fn fromSlicesOwned(alloc: std.mem.Allocator, rows: []const []const []const u8): !VecRecords {
        let recs = VecRecords {
            data: ManagedVec<ManagedVec<Text> >.init(alloc),
            count_rows: rows.len,
            count_cols: if (rows.len > 0) rows[0].len else 0,
        };
        errdefer recs.deinit(alloc);

        try recs.data.reserve(rows.len);
        for (row_slice of rows) {
            let row_list = ManagedVec<Text>.init(alloc);
            errdefer {
                for (c of row_list.items) {
                    let mc = c;
                    mc.deinit(alloc);
                }
                row_list.deinit();
            }
            try row_list.reserve(row_slice.len);
            for (cell_str of row_slice) {
                const cell = try Text.initOwned(alloc, cell_str);
                try row_list.push(cell);
            }
            try recs.data.push(row_list);
        }

        return recs;
    }

    /// Creates a `VecRecords` with explicit dimensions and pre-allocated rows.
    pub static fn withSize(data: ManagedVec<ManagedVec<Text> >, count_rows: usize, count_cols: usize): VecRecords {
        return VecRecords {
            data: data,
            count_rows: count_rows,
            count_cols: count_cols,
        };
    }

    /// Releases all cell buffers and row lists.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let r: usize = 0;
        while (r < _.data.items.len) {
            defer r += 1;
            let c: usize = 0;
            while (c < _.data.items[r].items.len) {
                defer c += 1;
                _.data.items[r].items[c].deinit(alloc);
            }
            _.data.items[r].deinit();
        }
        _.data.deinit();
        _.count_rows = 0;
        _.count_cols = 0;
    }

    /// Appends a new row of borrowed strings to this `VecRecords`.
    pub fn pushRow(*_, alloc: std.mem.Allocator, row_cells: []const []const u8): !void {
        if (_.data.capacity() == 0) {
            _.data.alloc = alloc;
        }
        let row_list = ManagedVec<Text>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < row_list.items.len) {
                defer i += 1;
                row_list.items[i].deinit(alloc);
            }
            row_list.deinit();
        }
        try row_list.reserve(row_cells.len);
        for (cell_str of row_cells) {
            const cell = try Text.init(alloc, cell_str);
            try row_list.push(cell);
        }
        if (_.count_rows == 0) {
            _.count_cols = row_cells.len;
        }
        try _.data.push(row_list);
        _.count_rows += 1;
    }

    /// Appends a new row of owned strings to this `VecRecords`.
    pub fn pushRowOwned(*_, alloc: std.mem.Allocator, row_cells: []const []const u8): !void {
        if (_.data.capacity() == 0) {
            _.data.alloc = alloc;
        }
        let row_list = ManagedVec<Text>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < row_list.items.len) {
                defer i += 1;
                row_list.items[i].deinit(alloc);
            }
            row_list.deinit();
        }
        try row_list.reserve(row_cells.len);
        for (cell_str of row_cells) {
            const cell = try Text.initOwned(alloc, cell_str);
            try row_list.push(cell);
        }
        if (_.count_rows == 0) {
            _.count_cols = row_cells.len;
        }
        try _.data.push(row_list);
        _.count_rows += 1;
    }

    /// Sets the text of an existing cell at `pos`.
    pub fn setCell(*_, alloc: std.mem.Allocator, pos: Position, new_text: []const u8): !void {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return;
        }
        const replacement = try Text.initOwned(alloc, new_text);
        _.data.items[pos.row].items[pos.col].deinit(alloc);
        _.data.items[pos.row].items[pos.col] = replacement;
    }

    /// Returns the number of columns (`Records::count_columns`).
    pub fn countColumns(): usize {
        return _.count_cols;
    }

    /// Returns the exact number of rows (`ExactRecords::count_rows`).
    pub fn countRows(): usize {
        return _.count_rows;
    }

    /// Returns the hinted number of rows (`Records::hint_count_rows`).
    pub fn hintCountRows(): usize? {
        return _.count_rows;
    }

    /// Returns the full text of the cell at `pos` (`PeekableRecords::get_text`).
    pub fn getText(pos: Position): []const u8 {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return "";
        }
        return _.data.items[pos.row].items[pos.col].getText();
    }

    /// Returns the number of lines in the cell at `pos` (`PeekableRecords::count_lines`).
    pub fn countLines(pos: Position): usize {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return 1;
        }
        return _.data.items[pos.row].items[pos.col].countLines();
    }

    /// Returns the `line_idx`-th line of the cell at `pos` (`PeekableRecords::get_line`).
    pub fn getLine(pos: Position, line_idx: usize): []const u8 {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return "";
        }
        return _.data.items[pos.row].items[pos.col].line(line_idx);
    }

    /// Returns the cached display width of `line_idx` in the cell at `pos` (`PeekableRecords::get_line_width`).
    pub fn getLineWidth(pos: Position, line_idx: usize): usize {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return 0;
        }
        return _.data.items[pos.row].items[pos.col].lineWidth(line_idx);
    }

    /// Returns the cached maximum display width of the cell at `pos` (`PeekableRecords::get_width`).
    pub fn getWidth(pos: Position): usize {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return 0;
        }
        return _.data.items[pos.row].items[pos.col].getWidth();
    }

    /// Returns a copy of the `Text` cell handle at `pos`.
    pub fn getCell(pos: Position): Text? {
        if (pos.row >= _.data.items.len || pos.col >= _.data.items[pos.row].items.len) {
            return null;
        }
        return _.data.items[pos.row].items[pos.col];
    }

    /// Converts a row into an iterator over its string slices.
    pub fn rowAt(row: usize): []const Text {
        if (row >= _.data.items.len) {
            return &.{};
        }
        return _.data.items[row].items;
    }
}

/// Lightweight, non-owning row-slice records adapter.
/// Mirrors `papergrid::records::IterRecords<I>` for `&[&[&str]]`.
pub struct IterRecords {
    pub rows: []const []const []const u8,
    pub count_columns: usize,
    pub count_rows: usize? = null,

    /// Constructs a new `IterRecords` with explicit column count and optional row hint.
    pub static fn init(rows: []const []const []const u8, count_columns: usize, count_rows: usize?): IterRecords {
        return IterRecords {
            rows: rows,
            count_columns: count_columns,
            count_rows: count_rows,
        };
    }

    /// Constructs an `IterRecords` inferring column count and row hint from `rows`.
    pub static fn fromSlices(rows: []const []const []const u8): IterRecords {
        const cols = if (rows.len > 0) rows[0].len else 0;
        return IterRecords {
            rows: rows,
            count_columns: cols,
            count_rows: rows.len,
        };
    }

    pub fn countColumns(): usize {
        return _.count_columns;
    }

    pub fn hintCountRows(): usize? {
        return _.count_rows;
    }

    pub fn countRows(): usize {
        return _.rows.len;
    }

    pub fn getText(pos: Position): []const u8 {
        if (pos.row >= _.rows.len || pos.col >= _.rows[pos.row].len) {
            return "";
        }
        return _.rows[pos.row][pos.col];
    }

    pub fn countLines(pos: Position): usize {
        return utilCountLines(_.getText(pos));
    }

    pub fn getLine(pos: Position, line_idx: usize): []const u8 {
        return getLineAt(_.getText(pos), line_idx);
    }

    pub fn getLineWidth(pos: Position, line_idx: usize): usize {
        return utilGetLineWidth(_.getLine(pos, line_idx));
    }

    pub fn getWidth(pos: Position): usize {
        return getTextWidth(_.getText(pos));
    }
}
