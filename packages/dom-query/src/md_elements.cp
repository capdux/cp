// Dedicated Markdown element builders: GFM aligned tables, reference-link collector, line buffer,
// and semantic HTML elements (<dl>/<dt>/<dd>, <figure>/<figcaption>, <details>/<summary>, <kbd>, <mark>).
// Mirrors crates.io/dom_query serializing/md/{lines,elements/{table,link,list,code,emphasis}}.rs.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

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
        let out = OwnedBytes.init(alloc);
        switch (_) {
            TableAlignment.Default => {
                let i: usize = 0;
                while (i < w) { try out.appendByte('-'); i += 1; }
            },
            TableAlignment.Left => {
                try out.appendByte(':');
                let i: usize = 1;
                while (i < w) { try out.appendByte('-'); i += 1; }
            },
            TableAlignment.Right => {
                let i: usize = 1;
                while (i < w) { try out.appendByte('-'); i += 1; }
                try out.appendByte(':');
            },
            TableAlignment.Center => {
                try out.appendByte(':');
                let i: usize = 2;
                while (i < w) { try out.appendByte('-'); i += 1; }
                try out.appendByte(':');
            },
        }
        return try out.toOwnedSlice();
    }
}

/// Escape pipes and newlines inside a GFM table cell.
pub fn escapeTableCell(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const collapsed = try collapseInlineWhitespace(alloc, trimHtmlWhitespace(raw));
    defer { unsafe { alloc.free(collapsed); } }
    let out = OwnedBytes.init(alloc);
    for (c of collapsed) {
        if (c == '|') {
            try out.appendSlice("\\|");
        } else {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

pub struct MdTableRow {
    cells: ManagedVec<[]u8>,

    pub static fn init(alloc: std.mem.Allocator): MdTableRow {
        return MdTableRow { cells: ManagedVec<[]u8>.init(alloc) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.cells.items) unsafe { alloc.free(c); }
        _.cells.deinit();
    }
}

/// Column-aligned GFM Markdown table builder with automatic padding and alignment markers.
pub struct MdTableBuilder {
    alloc: std.mem.Allocator,
    alignments: ManagedVec<TableAlignment>,
    rows: ManagedVec<MdTableRow>,

    pub static fn init(alloc: std.mem.Allocator): MdTableBuilder {
        return MdTableBuilder {
            alloc: alloc,
            alignments: ManagedVec<TableAlignment>.init(alloc),
            rows: ManagedVec<MdTableRow>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.alignments.deinit();
        for (*r of _.rows.items) r.deinit(_.alloc);
        _.rows.deinit();
    }

    pub fn setAlignment(*_, col: usize, align_val: TableAlignment): !void {
        while (_.alignments.items.len <= col) {
            try _.alignments.push(TableAlignment.Default);
        }
        _.alignments.items[col] = align_val;
    }

    pub fn addRow(*_, row: MdTableRow): !void {
        try _.rows.push(row);
    }

    pub fn maxCols(): usize {
        let m: usize = 0;
        let ri: usize = 0;
        while (ri < _.rows.items.len) {
            const r = &_.rows.items[ri];
            if (r.cells.items.len > m) m = r.cells.items.len;
            ri += 1;
        }
        return m;
    }

    /// Render the table into aligned GFM Markdown syntax.
    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        const cols = _.maxCols();
        if (_.rows.items.len == 0 || cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let widths = try unsafe { alloc.alloc(usize, cols) };
        defer { unsafe { alloc.free(widths); } }
        @memset(widths, 3);

        let wri: usize = 0;
        while (wri < _.rows.items.len) {
            const r = &_.rows.items[wri];
            let ci: usize = 0;
            while (ci < r.cells.items.len) {
                if (r.cells.items[ci].len > widths[ci]) widths[ci] = r.cells.items[ci].len;
                ci += 1;
            }
            wri += 1;
        }

        let out = OwnedBytes.init(alloc);

        let ri: usize = 0;
        while (ri < _.rows.items.len) {
            const row = &_.rows.items[ri];
            try out.appendByte('|');
            let ci: usize = 0;
            while (ci < cols) {
                const cell = if (ci < row.cells.items.len) row.cells.items[ci] else "";
                try out.appendByte(' ');
                try out.appendSlice(cell);
                let pad = if (widths[ci] > cell.len) widths[ci] - cell.len else 0;
                while (pad > 0) {
                    try out.appendByte(' ');
                    pad -= 1;
                }
                try out.appendSlice(" |");
                ci += 1;
            }
            try out.appendByte('\n');

            if (ri == 0) {
                try out.appendByte('|');
                let si: usize = 0;
                while (si < cols) {
                    const al = if (si < _.alignments.items.len) _.alignments.items[si] else TableAlignment.Default;
                    const sep = try al.separatorCell(widths[si], alloc);
                    defer { unsafe { alloc.free(sep); } }
                    try out.appendByte(' ');
                    try out.appendSlice(sep);
                    try out.appendSlice(" |");
                    si += 1;
                }
                try out.appendByte('\n');
            }
            ri += 1;
        }
        return try out.toOwnedSlice();
    }
}

/// Reference link entry collected for footer emission (`[1]: https://example.com "Title"`).
pub struct MdRefLink {
    id: usize,
    url: []u8,
    title: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (t := _.title) unsafe { alloc.free(t); }
        _.url = "";
        _.title = null;
    }
}

/// Deduplicating collector for reference-style Markdown links (`[label][1]`).
pub struct MdLinkCollector {
    alloc: std.mem.Allocator,
    links: ManagedVec<MdRefLink>,

    pub static fn init(alloc: std.mem.Allocator): MdLinkCollector {
        return MdLinkCollector { alloc: alloc, links: ManagedVec<MdRefLink>.init(alloc) };
    }

    pub fn deinit(*_) {
        for (*l of _.links.items) l.deinit(_.alloc);
        _.links.deinit();
    }

    pub fn addLink(*_, raw_url: []const u8, title_opt: ([]const u8)?): !usize {
        const formatted = try formatMdUrl(_.alloc, raw_url);
        errdefer { unsafe { _.alloc.free(formatted); } }

        // Reuse existing reference ID if URL already recorded
        for (existing of _.links.items) {
            if (std.mem.eql(u8, existing.url, formatted)) {
                unsafe { _.alloc.free(formatted); }
                return existing.id;
            }
        }

        const next_id = _.links.items.len + 1;
        let owned_title: ([]u8)? = null;
        if (t := title_opt) {
            const tr = trimHtmlWhitespace(t);
            if (tr.len > 0) owned_title = try unsafe { _.alloc.dupe(u8, tr) };
        }
        try _.links.push(MdRefLink {
            id: next_id,
            url: formatted,
            title: owned_title,
        });
        return next_id;
    }

    pub fn renderFooter(alloc: std.mem.Allocator): ![]u8 {
        if (_.links.items.len == 0) return try unsafe { alloc.dupe(u8, "") };
        let out = OwnedBytes.init(alloc);
        for (l of _.links.items) {
            const prefix = try std.fmt.allocPrint(alloc, "[{d}]: {s}", .{ l.id, l.url });
            defer { unsafe { alloc.free(prefix); } }
            try out.appendSlice(prefix);
            if (t := l.title) {
                try out.appendSlice(" \"");
                try out.appendSlice(t);
                try out.appendByte('"');
            }
            try out.appendByte('\n');
        }
        return try out.toOwnedSlice();
    }
}

/// Line-buffered Markdown writer with indentation prefix stack and blank-line coalescing.
/// Mirrors `dom_query::serializing::md::lines`.
pub struct MdLineBuffer {
    alloc: std.mem.Allocator,
    buf: OwnedBytes,
    prefixes: ManagedVec<[]const u8>,
    at_line_start: bool,
    consecutive_newlines: usize,

    pub static fn init(alloc: std.mem.Allocator): MdLineBuffer {
        return MdLineBuffer {
            alloc: alloc,
            buf: OwnedBytes.init(alloc),
            prefixes: ManagedVec<[]const u8>.init(alloc),
            at_line_start: true,
            consecutive_newlines: 0,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
        _.prefixes.deinit();
    }

    pub fn pushPrefix(*_, prefix: []const u8): !void {
        try _.prefixes.push(prefix);
    }

    pub fn popPrefix(*_) {
        if (_.prefixes.items.len > 0) * = _.prefixes.pop();
    }

    fn writePrefixes(*_): !void {
        for (p of _.prefixes.items) {
            try _.buf.appendSlice(p);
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
                try _.buf.appendByte(c);
                _.consecutive_newlines = 0;
            }
        }
    }

    pub fn newline(*_): !void {
        if (_.consecutive_newlines >= 2) return;
        try _.buf.appendByte('\n');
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
        return try _.buf.toOwnedSlice();
    }
}
