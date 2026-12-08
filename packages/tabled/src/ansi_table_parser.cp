// Rendered table parsers (ASCII, Unicode box-drawing, psql), ANSI escape balance inspector,
// and automatic column data-type inference & auto-alignment.

const std = @import("std");
import {
    ANSI_RESET,
    AlignmentHorizontal,
    Entity,
    Position,
    scanAnsiSequence,
    stripAnsiAlloc,
} from "../../papergrid/src/index.cp";
import { Builder } from "./builder.cp";
import { parseLooseFloat } from "./settings_pipeline.cp";
import { Table } from "./tables.cp";

/// Detected text table format.
pub enum DetectedTableFormat {
    AsciiBox,
    UnicodeBox,
    Markdown,
    Psql,
    Csv,
    Tsv,
    Unknown,
}

/// Parses rendered ASCII (`+---+` / `| a | b |`), Unicode (`┌───┐` / `│ a │ b │`), and `psql`
/// text tables back into structured `Table` instances.
pub struct TableParser {
    /// Detects the most likely table format of `text`.
    pub static fn detectFormat(text: []const u8): DetectedTableFormat {
        if (std.mem.indexOf(u8, text, "┌") != null || std.mem.indexOf(u8, text, "╭") != null || std.mem.indexOf(u8, text, "╔") != null) {
            return .UnicodeBox;
        }
        if (std.mem.indexOf(u8, text, "+-") != null && std.mem.indexOf(u8, text, "|") != null) {
            return .AsciiBox;
        }
        if (std.mem.indexOf(u8, text, "|-") != null || std.mem.indexOf(u8, text, "| -") != null || std.mem.indexOf(u8, text, "|:---") != null) {
            return .Markdown;
        }
        if (std.mem.indexOf(u8, text, "-+-") != null && std.mem.indexOf(u8, text, " | ") != null) {
            return .Psql;
        }
        if (std.mem.indexOfScalar(u8, text, '\t') != null) {
            return .Tsv;
        }
        if (std.mem.indexOfScalar(u8, text, ',') != null) {
            return .Csv;
        }
        return .Unknown;
    }

    /// Parses an ASCII box table (`+---+---+` / `| a | b |`) into a `Table`.
    pub static fn parseAscii(alloc: std.mem.Allocator, text: []const u8): !Table {
        const clean = try stripAnsiAlloc(alloc, text);
        defer alloc.free(clean);

        let b = Builder.new();
        defer b.deinit(alloc);

        let it = std.mem.splitScalar(u8, clean, '\n');
        while (raw_ln := it.next()) {
            const ln = std.mem.trim(u8, raw_ln, " \t\r");
            if (ln.len == 0) continue;
            if (isAsciiBorderLine(ln)) continue;

            let inner = ln;
            if (inner.len > 0 && inner[0] == '|') inner = inner[1..];
            if (inner.len > 0 && inner[inner.len - 1] == '|') inner = inner[0..inner.len - 1];

            let cells: std.ArrayList([]const u8) = .empty;
            defer cells.deinit(alloc);
            let cit = std.mem.splitScalar(u8, inner, '|');
            while (cell := cit.next()) {
                try cells.append(alloc, std.mem.trim(u8, cell, " \t"));
            }
            if (cells.items.len > 0) {
                * = try b.pushRecord(alloc, cells.items);
            }
        }

        return try b.build(alloc);
    }

    /// Parses a UTF-8 box-drawing table (`│` or `║` vertical separators) into a `Table`.
    pub static fn parseUnicodeBox(alloc: std.mem.Allocator, text: []const u8): !Table {
        const clean = try stripAnsiAlloc(alloc, text);
        defer alloc.free(clean);

        const sep: []const u8 = if (std.mem.indexOf(u8, clean, "║") != null) "║" else "│";

        let b = Builder.new();
        defer b.deinit(alloc);

        let it = std.mem.splitScalar(u8, clean, '\n');
        while (raw_ln := it.next()) {
            const ln = std.mem.trim(u8, raw_ln, " \t\r");
            if (ln.len == 0) continue;
            if (std.mem.indexOf(u8, ln, sep) == null) continue;

            let inner = ln;
            if (std.mem.startsWith(u8, inner, sep)) inner = inner[sep.len..];
            if (std.mem.endsWith(u8, inner, sep)) inner = inner[0..inner.len - sep.len];

            let cells: std.ArrayList([]const u8) = .empty;
            defer cells.deinit(alloc);
            let cit = std.mem.splitSequence(u8, inner, sep);
            while (cell := cit.next()) {
                try cells.append(alloc, std.mem.trim(u8, cell, " \t"));
            }
            if (cells.items.len > 0) {
                * = try b.pushRecord(alloc, cells.items);
            }
        }

        return try b.build(alloc);
    }
}

fn isAsciiBorderLine(ln: []const u8): bool {
    let has_border_ch = false;
    for (ch of ln) {
        if (ch == '+' || ch == '-' || ch == '=') {
            has_border_ch = true;
        } else if (ch != ' ' && ch != '\t') {
            return false;
        }
    }
    return has_border_ch;
}

/// Diagnostics for ANSI escape sequence balance across rendered table output.
pub struct AnsiInspection {
    pub total_sequences: usize = 0,
    pub reset_sequences: usize = 0,
    pub unclosed_lines: usize = 0,
    pub has_osc8_links: bool = false,

    pub fn isBalanced(): bool {
        return _.unclosed_lines == 0;
    }

    /// Inspects every line of `rendered` to verify all ANSI styles are properly closed before `\n`.
    pub static fn inspect(rendered: []const u8): AnsiInspection {
        let info = AnsiInspection {};
        let it = std.mem.splitScalar(u8, rendered, '\n');
        while (ln := it.next()) {
            let open = false;
            let i: usize = 0;
            while (i < ln.len) {
                if (ln[i] == 0x1b) {
                    const seq_len = scanAnsiSequence(ln, i);
                    if (seq_len > 0) {
                        const seq = ln[i..i + seq_len];
                        info.total_sequences += 1;
                        if (std.mem.eql(u8, seq, ANSI_RESET) || std.mem.eql(u8, seq, "\x1b[m")) {
                            info.reset_sequences += 1;
                            open = false;
                        } else if (seq.len >= 4 && seq[1] == ']' && seq[2] == '8') {
                            info.has_osc8_links = true;
                        } else {
                            open = true;
                        }
                        i += seq_len;
                        continue;
                    }
                }
                i += 1;
            }
            if (open) {
                info.unclosed_lines += 1;
            }
        }
        return info;
    }
}

/// Inferred semantic column data type.
pub enum InferredColumnType {
    Empty,
    Boolean,
    Integer,
    Float,
    Currency,
    Percent,
    IsoDate,
    String,

    /// Recommended horizontal alignment for this inferred type.
    pub fn recommendedAlignment(): AlignmentHorizontal {
        switch (_) {
            .Integer, .Float, .Currency, .Percent => return .Right,
            .Boolean, .IsoDate => return .Center,
            .Empty, .String => return .Left,
        }
    }

    pub fn name(): []const u8 {
        switch (_) {
            .Empty => return "empty",
            .Boolean => return "bool",
            .Integer => return "int",
            .Float => return "float",
            .Currency => return "currency",
            .Percent => return "percent",
            .IsoDate => return "date",
            .String => return "string",
        }
    }
}

/// Infers semantic column types from a `Table` and can automatically align columns accordingly.
pub struct ColumnSchemaInference {
    /// Classifies a single non-empty cell string.
    pub static fn classifyCell(raw: []const u8): InferredColumnType {
        const s = std.mem.trim(u8, raw, " \t\r\n");
        if (s.len == 0) return .Empty;
        if (std.ascii.eqlIgnoreCase(s, "true") || std.ascii.eqlIgnoreCase(s, "false") ||
            std.ascii.eqlIgnoreCase(s, "yes") || std.ascii.eqlIgnoreCase(s, "no"))
        {
            return .Boolean;
        }
        if (isIsoDate(s)) return .IsoDate;
        if (s[0] == '$' && parseLooseFloat(s) != null) return .Currency;
        if (s[s.len - 1] == '%' && parseLooseFloat(s) != null) return .Percent;
        if ((std.fmt.parseInt(i64, s, 10) catch null) != null) {
            return .Integer;
        }
        if ((std.fmt.parseFloat(f64, s) catch null) != null) {
            return .Float;
        }
        return .String;
    }

    /// Infers the dominant type of column `col` (skipping row 0 if `has_header`).
    pub static fn inferColumn(table: *const Table, col: usize, has_header: bool): InferredColumnType {
        if (col >= table.countColumns()) return .Empty;
        const start: usize = if (has_header) 1 else 0;
        let current: InferredColumnType = .Empty;

        let r = start;
        while (r < table.countRows()) {
            defer r += 1;
            const ct = classifyCell(table.records.getText(Position.init(r, col)));
            if (ct == .Empty) continue;
            if (current == .Empty) {
                current = ct;
            } else if (current != ct) {
                if ((current == .Integer && ct == .Float) || (current == .Float && ct == .Integer)) {
                    current = .Float;
                } else {
                    return .String;
                }
            }
        }
        return current;
    }

    /// Infers types for every column and applies recommended alignments (numbers right, bools/dates center, strings left).
    pub static fn autoAlignTable(alloc: std.mem.Allocator, table: *Table, has_header: bool): !void {
        const n_cols = table.countColumns();
        let c: usize = 0;
        while (c < n_cols) {
            defer c += 1;
            const inferred = inferColumn(table, c, has_header);
            try table.cfg.setAlignmentHorizontal(alloc, Entity.column(c), inferred.recommendedAlignment());
        }
    }
}

fn isIsoDate(s: []const u8): bool {
    if (s.len != 10) return false;
    if (s[4] != '-' || s[7] != '-') return false;
    const digit_pos: [8]usize = [0, 1, 2, 3, 5, 6, 8, 9];
    for (p of digit_pos) {
        if (s[p] < '0' || s[p] > '9') return false;
    }
    return true;
}
