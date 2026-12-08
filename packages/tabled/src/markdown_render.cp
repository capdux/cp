// Rich markup table renderers & parsers: GitHub Markdown (with `:---`, `:---:`, `---:` alignment),
// ReStructuredText Grid tables, LaTeX tabular, Org-mode, AsciiDoc, and MediaWiki tables.

const std = @import("std");
import { copyStruct } from "./util.cp";
import {
    AlignmentHorizontal,
    Position,
    getLineWidth,
    repeatChar,
} from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Table } from "./tables.cp";

/// GitHub-flavored Markdown table renderer and parser supporting per-column alignment markers
/// (`:---`, `:---:`, `---:`), pipe escaping (`\|`), and clean padding.
pub struct MarkdownTable {
    pub alignments: std.ArrayList(AlignmentHorizontal) = .empty,
    pub escape_pipes: bool = true,
    pub compact: bool = false,

    pub static fn init(): MarkdownTable {
        return MarkdownTable {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.alignments.deinit(alloc);
    }

    pub fn setAlignments(*_, alloc: std.mem.Allocator, aligns: []const AlignmentHorizontal): !*MarkdownTable {
        _.alignments.clearRetainingCapacity();
        try _.alignments.appendSlice(alloc, aligns);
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
        if (n_rows == 0 || n_cols == 0) return try alloc.dupe(u8, "");

        let col_widths = try alloc.alloc(usize, n_cols);
        defer alloc.free(col_widths);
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

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        // Header row (row 0)
        try writeMarkdownRow(alloc, &out, &table.records, 0, col_widths, _.alignments.items, _.escape_pipes, _.compact);
        try out.append(alloc, '\n');

        // Separator row
        try out.append(alloc, '|');
        c = 0;
        while (c < n_cols) {
            defer c += 1;
            const align_h: AlignmentHorizontal = if (c < _.alignments.items.len) _.alignments.items[c] else .Left;
            const w = col_widths[c];
            if (!_.compact) try out.append(alloc, ' ');
            switch (align_h) {
                .Left => {
                    try out.append(alloc, ':');
                    try repeatChar(alloc, &out, '-', if (w > 1) w - 1 else 1);
                },
                .Right => {
                    try repeatChar(alloc, &out, '-', if (w > 1) w - 1 else 1);
                    try out.append(alloc, ':');
                },
                .Center => {
                    try out.append(alloc, ':');
                    try repeatChar(alloc, &out, '-', if (w > 2) w - 2 else 1);
                    try out.append(alloc, ':');
                },
            }
            if (!_.compact) try out.append(alloc, ' ');
            try out.append(alloc, '|');
        }

        // Body rows
        r = 1;
        while (r < n_rows) {
            defer r += 1;
            try out.append(alloc, '\n');
            try writeMarkdownRow(alloc, &out, &table.records, r, col_widths, _.alignments.items, _.escape_pipes, _.compact);
        }

        return try out.toOwnedSlice(alloc);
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

            let cells: std.ArrayList([]const u8) = .empty;
            defer cells.deinit(alloc);
            let cit = std.mem.splitScalar(u8, trimmed, '|');
            while (cell := cit.next()) {
                try cells.append(alloc, std.mem.trim(u8, cell, " \t"));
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

fn writeMarkdownRow(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    records: *const ResizableRecords,
    row: usize,
    col_widths: []const usize,
    aligns: []const AlignmentHorizontal,
    escape_pipes: bool,
    compact: bool,
): !void {
    try out.append(alloc, '|');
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

        if (!compact) try out.append(alloc, ' ');
        try repeatChar(alloc, out, ' ', left_sp);
        if (escape_pipes) {
            for (ch of txt) {
                if (ch == '|') try out.append(alloc, '\\');
                if (ch == '\n') {
                    try out.appendSlice(alloc, "<br>");
                } else {
                    try out.append(alloc, ch);
                }
            }
        } else {
            try out.appendSlice(alloc, txt);
        }
        try repeatChar(alloc, out, ' ', right_sp);
        if (!compact) try out.append(alloc, ' ');
        try out.append(alloc, '|');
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
        if (n_rows == 0 || n_cols == 0) return try alloc.dupe(u8, "");

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        if (_.caption != null || _.label != null) {
            try out.appendSlice(alloc, "\\begin{table}[ht]\n\\centering\n");
        }
        try out.appendSlice(alloc, "\\begin{tabular}{");
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            try out.append(alloc, 'l');
        }
        try out.appendSlice(alloc, "}\n");
        try out.appendSlice(alloc, if (_.booktabs) "\\toprule\n" else "\\hline\n");

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.appendSlice(alloc, " & ");
                try appendLatexEscaped(alloc, &out, table.records.getText(Position.init(r, c)));
            }
            try out.appendSlice(alloc, " \\\\\n");
            if (r == 0 && n_rows > 1) {
                try out.appendSlice(alloc, if (_.booktabs) "\\midrule\n" else "\\hline\n");
            }
        }

        try out.appendSlice(alloc, if (_.booktabs) "\\bottomrule\n" else "\\hline\n");
        try out.appendSlice(alloc, "\\end{tabular}");
        if (cap := _.caption) {
            try out.appendSlice(alloc, "\n\\caption{");
            try appendLatexEscaped(alloc, &out, cap);
            try out.append(alloc, '}');
        }
        if (lbl := _.label) {
            try out.appendSlice(alloc, "\n\\label{");
            try out.appendSlice(alloc, lbl);
            try out.append(alloc, '}');
        }
        if (_.caption != null || _.label != null) {
            try out.appendSlice(alloc, "\n\\end{table}");
        }
        return try out.toOwnedSlice(alloc);
    }
}

fn appendLatexEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    for (ch of s) {
        if (ch == '&' || ch == '%' || ch == '$' || ch == '#' || ch == '_' || ch == '{' || ch == '}') {
            try out.append(alloc, '\\');
            try out.append(alloc, ch);
        } else if (ch == '\\') {
            try out.appendSlice(alloc, "\\textbackslash{}");
        } else if (ch == '~') {
            try out.appendSlice(alloc, "\\textasciitilde{}");
        } else if (ch == '^') {
            try out.appendSlice(alloc, "\\textasciicircum{}");
        } else {
            try out.append(alloc, ch);
        }
    }
}

/// Org-mode, AsciiDoc, and MediaWiki table exporters.
pub struct MarkupExporters {
    /// Renders `table` in Emacs Org-mode table syntax (`| a | b |` with `|---+---|` header rule).
    pub static fn toOrgMode(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try alloc.dupe(u8, "");

        let col_w = try alloc.alloc(usize, n_cols);
        defer alloc.free(col_w);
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

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            if (r > 0) try out.append(alloc, '\n');
            try out.append(alloc, '|');
            c = 0;
            while (c < n_cols) {
                defer c += 1;
                const txt = table.records.getText(Position.init(r, c));
                const w = getLineWidth(txt);
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, txt);
                try repeatChar(alloc, &out, ' ', col_w[c] - w + 1);
                try out.append(alloc, '|');
            }
            if (r == 0 && n_rows > 1) {
                try out.appendSlice(alloc, "\n|");
                c = 0;
                while (c < n_cols) {
                    defer c += 1;
                    if (c > 0) try out.append(alloc, '+');
                    try repeatChar(alloc, &out, '-', col_w[c] + 2);
                }
                try out.append(alloc, '|');
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Renders `table` in AsciiDoc table syntax (`|=== ... |===`).
    pub static fn toAsciiDoc(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try alloc.dupe(u8, "");

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "[options=\"header\"]\n|===\n");
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                if (c > 0) try out.append(alloc, ' ');
                try out.appendSlice(alloc, "| ");
                try out.appendSlice(alloc, table.records.getText(Position.init(r, c)));
            }
            try out.append(alloc, '\n');
        }
        try out.appendSlice(alloc, "|===");
        return try out.toOwnedSlice(alloc);
    }

    /// Renders `table` in MediaWiki `wikitable` syntax.
    pub static fn toMediaWiki(alloc: std.mem.Allocator, table: *const Table): ![]u8 {
        const n_rows = table.countRows();
        const n_cols = table.countColumns();
        if (n_rows == 0 || n_cols == 0) return try alloc.dupe(u8, "");

        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{| class=\"wikitable\"\n");
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            if (r > 0) try out.appendSlice(alloc, "|-\n");
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                const prefix: []const u8 = if (r == 0) "! " else "| ";
                try out.appendSlice(alloc, prefix);
                try out.appendSlice(alloc, table.records.getText(Position.init(r, c)));
                try out.append(alloc, '\n');
            }
        }
        try out.appendSlice(alloc, "|}");
        return try out.toOwnedSlice(alloc);
    }
}
