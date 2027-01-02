// Rich markup table renderers & parsers: GitHub Markdown (with `:---`, `:---:`, `---:` alignment),
// ReStructuredText Grid tables, LaTeX tabular, Org-mode, AsciiDoc, and MediaWiki tables.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { copyStruct } from "./util.cp";
import {
    AlignmentHorizontal,
    Position,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Table } from "./tables.cp";

/// GitHub-flavored Markdown table renderer and parser supporting per-column alignment markers
/// (`:---`, `:---:`, `---:`), pipe escaping (`\|`), and clean padding.
pub struct MarkdownTable {
    pub alignments: ManagedVec<AlignmentHorizontal>? = null,
    pub escape_pipes: bool = true,
    pub compact: bool = false,

    pub static fn init(): MarkdownTable {
        return MarkdownTable {};
    }

    fn ensureAlignments(*_, alloc: std.mem.Allocator): *ManagedVec<AlignmentHorizontal> {
        if (_.alignments == null) {
            _.alignments = ManagedVec<AlignmentHorizontal>.init(alloc);
        }
        return &_.alignments.?;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.alignments != null) {
            _.alignments.?.deinit();
            _.alignments = null;
        }
    }

    pub fn setAlignments(*_, alloc: std.mem.Allocator, aligns: []const AlignmentHorizontal): !*MarkdownTable {
        const al = _.ensureAlignments(alloc);
        al.clearRetainingCapacity();
        try al.appendSlice(aligns);
        return _;
    }

    pub fn setCompact(*_, on: bool): *MarkdownTable {
        _.compact = on;
        return _;
    }

    pub fn setEscapePipes(*_, on: bool): *MarkdownTable {
        _.escape_pipes = on;
        return _;
    }

    /// Renders `table` as a GFM Markdown table with aligned separator row.
    pub fn render(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let col_widths = try unsafe { alloc.alloc(usize, n_cols) };
        defer { unsafe { alloc.free(col_widths); } }
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            col_widths[c] = 3; // minimum `---` width
        }

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                const txt = table.records.getText(Position.init(r, c));
                const w = escapedPipeWidth(txt, _.escape_pipes);
                if (w > col_widths[c]) col_widths[c] = w;
            }
        }

        const align_slice: []const AlignmentHorizontal = if (al := _.alignments) al.items else &.{};
        let out = OwnedBytes.init(alloc);

        // Header row (row 0)
        try writeMarkdownRow(&out, &table.records, 0, col_widths, align_slice, _.escape_pipes, _.compact);
        try out.appendByte('\n');

        // Separator row
        try out.appendByte('|');
        c = 0;
        while (c < n_cols) {
            defer c += 1;
            const align_h: AlignmentHorizontal = if (c < align_slice.len) align_slice[c] else .Left;
            const w = col_widths[c];
            if (!_.compact) try out.appendByte(' ');
            switch (align_h) {
                .Left => {
                    try out.appendByte(':');
                    try repeatCharBuf(&out, '-', if (w > 1) w - 1 else 1);
                },
                .Right => {
                    try repeatCharBuf(&out, '-', if (w > 1) w - 1 else 1);
                    try out.appendByte(':');
                },
                .Center => {
                    try out.appendByte(':');
                    try repeatCharBuf(&out, '-', if (w > 2) w - 2 else 1);
                    try out.appendByte(':');
                },
            }
            if (!_.compact) try out.appendByte(' ');
            try out.appendByte('|');
        }

        // Body rows
        r = 1;
        while (r < n_rows) {
            defer r += 1;
            try out.appendByte('\n');
            try writeMarkdownRow(&out, &table.records, r, col_widths, align_slice, _.escape_pipes, _.compact);
        }

        return try out.toOwnedSlice();
    }

    /// Parses a GFM Markdown pipe table back into a `Table`.
    pub static fn parse(alloc: std.mem.Allocator, md_text: []const u8): !Table {
        let builder = Builder.new();
        defer builder.deinit(alloc);

        let it = std.mem.splitScalar(u8, md_text, '\n');
        let line_idx: usize = 0;
        while (raw_ln := it.next()) {
            const ln = std.mem.trim(u8, raw_ln, " \t\r");
            if (ln.len == 0) continue;
            if (isMarkdownSeparatorRow(ln)) {
                line_idx += 1;
                continue;
            }

            let trimmed = ln;
            if (trimmed.len > 0 && trimmed[0] == '|') trimmed = trimmed[1..];
            if (trimmed.len > 0 && trimmed[trimmed.len - 1] == '|') trimmed = trimmed[0..trimmed.len - 1];

            let cells = ManagedVec<[]const u8>.init(alloc);
            let cit = std.mem.splitScalar(u8, trimmed, '|');
            while (cell := cit.next()) {
                try cells.push(std.mem.trim(u8, cell, " \t"));
            }
            if (cells.items.len > 0) {
                * = try builder.pushRecord(alloc, cells.items);
            }
            line_idx += 1;
        }

        return try builder.build(alloc);
    }
}

fn escapedPipeWidth(s: []const u8, escape: bool): usize {
    let w = getLineWidth(s);
    if (escape) {
        for (ch of s) {
            if (ch == '|') w += 1;
        }
    }
    return w;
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

fn writeMarkdownRow(
    out: *OwnedBytes,
    records: *const ResizableRecords,
    row: usize,
    col_widths: []const usize,
    aligns: []const AlignmentHorizontal,
    escape_pipes: bool,
    compact: bool,
): !void {
    try out.appendByte('|');
    let c: usize = 0;
    while (c < col_widths.len) {
        defer c += 1;
        const txt = records.getText(Position.init(row, c));
        const w = escapedPipeWidth(txt, escape_pipes);
        const rem = if (col_widths[c] > w) col_widths[c] - w else 0;
        const align_h: AlignmentHorizontal = if (c < aligns.len) aligns[c] else .Left;
        const left_sp: usize = if (compact) 0 else switch (align_h) {
            .Left => 0,
            .Right => rem,
            .Center => rem / 2,
        };
        const right_sp: usize = if (compact) 0 else (rem - left_sp);

        if (!compact) try out.appendByte(' ');
        try repeatCharBuf(out, ' ', left_sp);
        if (escape_pipes) {
            for (ch of txt) {
                if (ch == '|') try out.appendByte('\\');
                if (ch == '\n') {
                    try out.appendSlice("<br>");
                } else {
                    try out.appendByte(ch);
                }
            }
        } else {
            try out.appendSlice(txt);
        }
        try repeatCharBuf(out, ' ', right_sp);
        if (!compact) try out.appendByte(' ');
        try out.appendByte('|');
    }
}

fn isMarkdownSeparatorRow(ln: []const u8): bool {
    let has_dash = false;
    for (ch of ln) {
        if (ch == '-') {
            has_dash = true;
        } else if (ch != '|' && ch != ':' && ch != ' ' && ch != '\t') {
            return false;
        }
    }
    return has_dash;
}

/// LaTeX `\begin{tabular}` table exporter supporting booktabs (`\toprule`, `\midrule`, `\bottomrule`)
/// and automatic LaTeX special character escaping.
pub struct LatexTabular {
    pub booktabs: bool = true,
    pub caption: ([]const u8)? = null,
    pub label: ([]const u8)? = null,

    pub static fn init(): LatexTabular {
        return LatexTabular {};
    }

    pub fn withBooktabs(on: bool): LatexTabular {
        let copy = copyStruct(LatexTabular, _);
        copy.booktabs = on;
        return copy;
    }

    pub fn withCaption(cap: []const u8): LatexTabular {
        let copy = copyStruct(LatexTabular, _);
        copy.caption = cap;
        return copy;
    }

    pub fn withLabel(lbl: []const u8): LatexTabular {
        let copy = copyStruct(LatexTabular, _);
        copy.label = lbl;
        return copy;
    }

    pub fn render(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);

        if (_.caption != null || _.label != null) {
            try out.appendSlice("\\begin{table}[ht]\n\\centering\n");
        }
        try out.appendSlice("\\begin{tabular}{");
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            try out.appendByte('l');
        }
        try out.appendSlice("}\n");
        try out.appendSlice(if (_.booktabs) "\\toprule\n" else "\\hline\n");

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.appendSlice(" & ");
                try appendLatexEscaped(&out, table.records.getText(Position.init(r, c)));
            }
            try out.appendSlice(" \\\\\n");
            if (r == 0 && n_rows > 1) {
                try out.appendSlice(if (_.booktabs) "\\midrule\n" else "\\hline\n");
            }
        }

        try out.appendSlice(if (_.booktabs) "\\bottomrule\n" else "\\hline\n");
        try out.appendSlice("\\end{tabular}");
        if (cap := _.caption) {
            try out.appendSlice("\n\\caption{");
            try appendLatexEscaped(&out, cap);
            try out.appendByte('}');
        }
        if (lbl := _.label) {
            try out.appendSlice("\n\\label{");
            try out.appendSlice(lbl);
            try out.appendByte('}');
        }
        if (_.caption != null || _.label != null) {
            try out.appendSlice("\n\\end{table}");
        }
        return try out.toOwnedSlice();
    }
}

fn appendLatexEscaped(out: *OwnedBytes, s: []const u8): !void {
    for (ch of s) {
        if (ch == '&' || ch == '%' || ch == '$' || ch == '#' || ch == '_' || ch == '{' || ch == '}') {
            try out.appendByte('\\');
            try out.appendByte(ch);
        } else if (ch == '\\') {
            try out.appendSlice("\\textbackslash{}");
        } else if (ch == '~') {
            try out.appendSlice("\\textasciitilde{}");
        } else if (ch == '^') {
            try out.appendSlice("\\textasciicircum{}");
        } else {
            try out.appendByte(ch);
        }
    }
}

/// Org-mode, AsciiDoc, and MediaWiki table exporters.
pub struct MarkupExporters {
    /// Renders `table` in Emacs Org-mode table syntax (`| a | b |` with `|---+---|` header rule).
    pub static fn toOrgMode(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let col_w = try unsafe { alloc.alloc(usize, n_cols) };
        defer { unsafe { alloc.free(col_w); } }
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            col_w[c] = 1;
            let r: usize = 0;
            while (r < n_rows) {
                defer r += 1;
                const w = getLineWidth(table.records.getText(Position.init(r, c)));
                if (w > col_w[c]) col_w[c] = w;
            }
        }

        let out = OwnedBytes.init(alloc);

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            if (r > 0) try out.appendByte('\n');
            try out.appendByte('|');
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                const txt = table.records.getText(Position.init(r, c));
                const w = getLineWidth(txt);
                try out.appendByte(' ');
                try out.appendSlice(txt);
                try repeatCharBuf(&out, ' ', col_w[c] - w + 1);
                try out.appendByte('|');
            }
            if (r == 0 && n_rows > 1) {
                try out.appendSlice("\n|");
                c = 0;
                while (c < n_cols) {
                    defer c += 1;
                    if (c > 0) try out.appendByte('+');
                    try repeatCharBuf(&out, '-', col_w[c] + 2);
                }
                try out.appendByte('|');
            }
        }
        return try out.toOwnedSlice();
    }

    /// Renders `table` in AsciiDoc table syntax (`|=== ... |===`).
    pub static fn toAsciiDoc(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);
        try out.appendSlice("[options=\"header\"]\n|===\n");
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.appendByte(' ');
                try out.appendSlice("| ");
                try out.appendSlice(table.records.getText(Position.init(r, c)));
            }
            try out.appendByte('\n');
        }
        try out.appendSlice("|===");
        return try out.toOwnedSlice();
    }

    /// Renders `table` in MediaWiki `wikitable` syntax.
    pub static fn toMediaWiki(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try unsafe { alloc.dupe(u8, "") };

        let out = OwnedBytes.init(alloc);
        try out.appendSlice("{| class=\"wikitable\"\n");
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            if (r > 0) try out.appendSlice("|-\n");
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const prefix: []const u8 = if (r == 0) "! " else "| ";
                try out.appendSlice(prefix);
                try out.appendSlice(table.records.getText(Position.init(r, c)));
                try out.appendByte('\n');
            }
        }
        try out.appendSlice("|}");
        return try out.toOwnedSlice();
    }
}
