// Dedicated Markdown element builders: GFM aligned tables, reference-link collector, line buffer,
// and semantic HTML elements (<dl>/<dt>/<dd>, <figure>/<figcaption>, <details>/<summary>, <kbd>, <mark>).
// Mirrors crates.io/dom_query serializing/md/{lines,elements/{table,link,list,code,emphasis}}.rs.
const std = @import("std");
import { isHtmlWhitespace, trimHtmlWhitespace } from "./entities.cp";
import { collapseInlineWhitespace, formatMdUrl } from "./md_config.cp";

/// Column alignment in a GFM Markdown table.
pub enum TableAlignment: u8 {
    Default,
    Left,
    Center,
    Right,

    pub static fn fromHtmlAttr(align_opt: ([]const u8)?): TableAlignment {
        const raw = align_opt orelse return TableAlignment.Default;
        const s = trimHtmlWhitespace(raw);
        if (std.ascii.eqlIgnoreCase(s, "left")) return TableAlignment.Left;
        if (std.ascii.eqlIgnoreCase(s, "center")) return TableAlignment.Center;
        if (std.ascii.eqlIgnoreCase(s, "right")) return TableAlignment.Right;
        return TableAlignment.Default;
    }

    pub fn separatorCell(width: usize, alloc: std.mem.Allocator): ![]u8 {
        const w = if (width < 3) 3 else width;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        switch (_) {
            TableAlignment.Default => {
                let i: usize = 0;
                while (i < w) { try out.append(alloc, '-'); i += 1; }
            },
            TableAlignment.Left => {
                try out.append(alloc, ':');
                let i: usize = 1;
                while (i < w) { try out.append(alloc, '-'); i += 1; }
            },
            TableAlignment.Right => {
                let i: usize = 1;
                while (i < w) { try out.append(alloc, '-'); i += 1; }
                try out.append(alloc, ':');
            },
            TableAlignment.Center => {
                try out.append(alloc, ':');
                let i: usize = 2;
                while (i < w) { try out.append(alloc, '-'); i += 1; }
                try out.append(alloc, ':');
            },
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Escape pipes and newlines inside a GFM table cell.
pub fn escapeTableCell(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const collapsed = try collapseInlineWhitespace(alloc, trimHtmlWhitespace(raw));
    defer alloc.free(collapsed);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of collapsed) {
        if (c == '|') {
            try out.appendSlice(alloc, "\\|");
        } else {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub struct MdTableRow {
    cells: std.ArrayListUnmanaged([]u8),

    pub static fn init(): MdTableRow {
        return MdTableRow { cells: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.cells.items) alloc.free(c);
        _.cells.deinit(alloc);
    }
}

/// Column-aligned GFM Markdown table builder with automatic padding and alignment markers.
pub struct MdTableBuilder {
    alloc: std.mem.Allocator,
    alignments: std.ArrayListUnmanaged(TableAlignment),
    rows: std.ArrayListUnmanaged(MdTableRow),

    pub static fn init(alloc: std.mem.Allocator): MdTableBuilder {
        return MdTableBuilder {
            alloc: alloc,
            alignments: .empty,
            rows: .empty,
        };
    }

    pub fn deinit(*_) {
        _.alignments.deinit(_.alloc);
        for (*r of _.rows.items) r.deinit(_.alloc);
        _.rows.deinit(_.alloc);
    }

    pub fn setAlignment(*_, col: usize, align_val: TableAlignment): !void {
        while (_.alignments.items.len <= col) {
            try _.alignments.append(_.alloc, TableAlignment.Default);
        }
        _.alignments.items[col] = align_val;
    }

    pub fn addRow(*_, row: MdTableRow): !void {
        try _.rows.append(_.alloc, row);
    }

    pub fn maxCols(): usize {
        let m: usize = 0;
        for (r of _.rows.items) {
            if (r.cells.items.len > m) m = r.cells.items.len;
        }
        return m;
    }

    /// Render the table into aligned GFM Markdown syntax.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        const cols = _.maxCols();
        if (_.rows.items.len == 0 || cols == 0) return try alloc.dupe(u8, "");

        let widths = try alloc.alloc(usize, cols);
        defer alloc.free(widths);
        @memset(widths, 3);

        for (r of _.rows.items) {
            let ci: usize = 0;
            while (ci < r.cells.items.len) {
                if (r.cells.items[ci].len > widths[ci]) widths[ci] = r.cells.items[ci].len;
                ci += 1;
            }
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let ri: usize = 0;
        while (ri < _.rows.items.len) {
            const row = &_.rows.items[ri];
            try out.append(alloc, '|');
            let ci: usize = 0;
            while (ci < cols) {
                const cell = if (ci < row.cells.items.len) row.cells.items[ci] else "";
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, cell);
                let pad = if (widths[ci] > cell.len) widths[ci] - cell.len else 0;
                while (pad > 0) {
                    try out.append(alloc, ' ');
                    pad -= 1;
                }
                try out.appendSlice(alloc, " |");
                ci += 1;
            }
            try out.append(alloc, '\n');

            if (ri == 0) {
                try out.append(alloc, '|');
                let si: usize = 0;
                while (si < cols) {
                    const al = if (si < _.alignments.items.len) _.alignments.items[si] else TableAlignment.Default;
                    const sep = try al.separatorCell(widths[si], alloc);
                    defer alloc.free(sep);
                    try out.append(alloc, ' ');
                    try out.appendSlice(alloc, sep);
                    try out.appendSlice(alloc, " |");
                    si += 1;
                }
                try out.append(alloc, '\n');
            }
            ri += 1;
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Reference link entry collected for footer emission (`[1]: https://example.com "Title"`).
pub struct MdRefLink {
    id: usize,
    url: []u8,
    title: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) alloc.free(_.url);
        if (t := _.title) alloc.free(t);
        _.url = "";
        _.title = null;
    }
}

/// Deduplicating collector for reference-style Markdown links (`[label][1]`).
pub struct MdLinkCollector {
    alloc: std.mem.Allocator,
    links: std.ArrayListUnmanaged(MdRefLink),

    pub static fn init(alloc: std.mem.Allocator): MdLinkCollector {
        return MdLinkCollector { alloc: alloc, links: .empty };
    }

    pub fn deinit(*_) {
        for (*l of _.links.items) l.deinit(_.alloc);
        _.links.deinit(_.alloc);
    }

    pub fn addLink(*_, raw_url: []const u8, title_opt: ([]const u8)?): !usize {
        const formatted = try formatMdUrl(_.alloc, raw_url);
        errdefer _.alloc.free(formatted);

        // Reuse existing reference ID if URL already recorded
        for (existing of _.links.items) {
            if (std.mem.eql(u8, existing.url, formatted)) {
                _.alloc.free(formatted);
                return existing.id;
            }
        }

        const next_id = _.links.items.len + 1;
        let owned_title: ([]u8)? = null;
        if (t := title_opt) {
            const tr = trimHtmlWhitespace(t);
            if (tr.len > 0) owned_title = try _.alloc.dupe(u8, tr);
        }
        try _.links.append(_.alloc, MdRefLink {
            id: next_id,
            url: formatted,
            title: owned_title,
        });
        return next_id;
    }

    pub fn renderFooter(alloc: std.mem.Allocator): ![]u8 {
        if (_.links.items.len == 0) return try alloc.dupe(u8, "");
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (l of _.links.items) {
            const prefix = try std.fmt.allocPrint(alloc, "[{d}]: {s}", .{ l.id, l.url });
            defer alloc.free(prefix);
            try out.appendSlice(alloc, prefix);
            if (t := l.title) {
                try out.appendSlice(alloc, " \"");
                try out.appendSlice(alloc, t);
                try out.append(alloc, '"');
            }
            try out.append(alloc, '\n');
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Line-buffered Markdown writer with indentation prefix stack and blank-line coalescing.
/// Mirrors `dom_query::serializing::md::lines`.
pub struct MdLineBuffer {
    alloc: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    prefixes: std.ArrayListUnmanaged([]const u8),
    at_line_start: bool,
    consecutive_newlines: usize,

    pub static fn init(alloc: std.mem.Allocator): MdLineBuffer {
        return MdLineBuffer {
            alloc: alloc,
            buf: .empty,
            prefixes: .empty,
            at_line_start: true,
            consecutive_newlines: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
        _.prefixes.deinit(_.alloc);
    }

    pub fn pushPrefix(*_, prefix: []const u8): !void {
        try _.prefixes.append(_.alloc, prefix);
    }

    pub fn popPrefix(*_) {
        if (_.prefixes.items.len > 0) * = _.prefixes.pop();
    }

    fn writePrefixes(*_): !void {
        for (p of _.prefixes.items) {
            try _.buf.appendSlice(_.alloc, p);
        }
    }

    pub fn writeStr(*_, s: []const u8): !void {
        for (c of s) {
            if (c == '\n') {
                try _.newline();
            } else {
                if (_.at_line_start) {
                    try _.writePrefixes();
                    _.at_line_start = false;
                }
                try _.buf.append(_.alloc, c);
                _.consecutive_newlines = 0;
            }
        }
    }

    pub fn newline(*_): !void {
        if (_.consecutive_newlines >= 2) return;
        try _.buf.append(_.alloc, '\n');
        _.at_line_start = true;
        _.consecutive_newlines += 1;
    }

    pub fn blankLine(*_): !void {
        if (_.buf.items.len == 0) return;
        while (_.consecutive_newlines < 2) {
            try _.newline();
        }
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.alloc);
    }
}
