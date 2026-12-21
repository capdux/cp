// StyleCatalog metadata, TableMetrics diagnostics, and TableConfig serialization helpers.

const std = @import("std");
import {
    AlignmentHorizontal,
    Position,
    countLines,
    getLineWidth,
} from "../../papergrid/src/index.cp";
import { Alignment, Margin, Padding } from "./alignment.cp";
import { Builder } from "./builder.cp";
import { Style } from "./style.cp";
import { StylePreset } from "./style_extended.cp";
import { Table } from "./tables.cp";

/// Metadata describing a built-in `StylePreset`.
pub struct StyleMetadata {
    pub preset: StylePreset,
    pub name: []const u8,
    pub ascii_only: bool,
    pub has_outer_frame: bool,
    pub has_inner_horizontals: bool,
    pub has_inner_verticals: bool,
    pub header_rule_only: bool,
}

/// Complete catalog of all 13 upstream `tabled` `Style` presets with queryable metadata.
pub struct StyleCatalog {
    pub const ALL_PRESETS: [13]StylePreset = [
        StylePreset.Empty,
        StylePreset.Blank,
        StylePreset.Ascii,
        StylePreset.Psql,
        StylePreset.Markdown,
        StylePreset.Modern,
        StylePreset.ModernRounded,
        StylePreset.Sharp,
        StylePreset.Rounded,
        StylePreset.Extended,
        StylePreset.Dots,
        StylePreset.ReStructuredText,
        StylePreset.AsciiRounded,
    ];

    pub static fn metadata(preset: StylePreset): StyleMetadata {
        switch (preset) {
            .Empty => return StyleMetadata { .preset = .Empty, .name = "empty", .ascii_only = true, .has_outer_frame = false, .has_inner_horizontals = false, .has_inner_verticals = false, .header_rule_only = false },
            .Blank => return StyleMetadata { .preset = .Blank, .name = "blank", .ascii_only = true, .has_outer_frame = false, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = false },
            .Ascii => return StyleMetadata { .preset = .Ascii, .name = "ascii", .ascii_only = true, .has_outer_frame = true, .has_inner_horizontals = true, .has_inner_verticals = true, .header_rule_only = false },
            .Psql => return StyleMetadata { .preset = .Psql, .name = "psql", .ascii_only = true, .has_outer_frame = false, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = true },
            .Markdown => return StyleMetadata { .preset = .Markdown, .name = "markdown", .ascii_only = true, .has_outer_frame = false, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = true },
            .Modern => return StyleMetadata { .preset = .Modern, .name = "modern", .ascii_only = false, .has_outer_frame = true, .has_inner_horizontals = true, .has_inner_verticals = true, .header_rule_only = false },
            .ModernRounded => return StyleMetadata { .preset = .ModernRounded, .name = "modern_rounded", .ascii_only = false, .has_outer_frame = true, .has_inner_horizontals = true, .has_inner_verticals = true, .header_rule_only = false },
            .Sharp => return StyleMetadata { .preset = .Sharp, .name = "sharp", .ascii_only = false, .has_outer_frame = true, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = true },
            .Rounded => return StyleMetadata { .preset = .Rounded, .name = "rounded", .ascii_only = false, .has_outer_frame = true, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = true },
            .Extended => return StyleMetadata { .preset = .Extended, .name = "extended", .ascii_only = false, .has_outer_frame = true, .has_inner_horizontals = true, .has_inner_verticals = true, .header_rule_only = false },
            .Dots => return StyleMetadata { .preset = .Dots, .name = "dots", .ascii_only = true, .has_outer_frame = true, .has_inner_horizontals = true, .has_inner_verticals = true, .header_rule_only = false },
            .ReStructuredText => return StyleMetadata { .preset = .ReStructuredText, .name = "re_structured_text", .ascii_only = true, .has_outer_frame = false, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = true },
            .AsciiRounded => return StyleMetadata { .preset = .AsciiRounded, .name = "ascii_rounded", .ascii_only = true, .has_outer_frame = true, .has_inner_horizontals = false, .has_inner_verticals = true, .header_rule_only = false },
        }
    }

    /// Builds a summary `Table` listing all 13 built-in styles and their properties.
    pub static fn buildCatalogTable(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [5][]const u8 = ["Style", "ASCII", "Frame", "Inner-H", "Header-Rule"];
        * = try b.pushRecord(alloc, &hdr);

        for (p of ALL_PRESETS) {
            const m = metadata(p);
            const row: [5][]const u8 = [
                m.name,
                if (m.ascii_only) "yes" else "utf8",
                if (m.has_outer_frame) "yes" else "no",
                if (m.has_inner_horizontals) "yes" else "no",
                if (m.header_rule_only) "yes" else "no",
            ];
            * = try b.pushRecord(alloc, &row);
        }

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, Style.rounded());
        return tbl;
    }
}

/// Detailed diagnostic metrics for any `Table`.
pub struct TableMetrics {
    pub count_rows: usize = 0,
    pub count_cols: usize = 0,
    pub total_cells: usize = 0,
    pub non_empty_cells: usize = 0,
    pub multiline_cells: usize = 0,
    pub max_cell_width: usize = 0,
    pub max_cell_lines: usize = 0,
    pub total_text_bytes: usize = 0,

    pub static fn analyze(table: *const Table): TableMetrics {
        let m = TableMetrics {
            .count_rows = table.countRows(),
            .count_cols = table.countColumns(),
            .total_cells = table.countRows() * table.countColumns(),
        };

        let r: usize = 0;
        while (r < m.count_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < m.count_cols) {
                defer c += 1;
                const pos = Position.init(r, c);
                const txt = table.records.getText(pos);
                m.total_text_bytes += txt.len;
                if (txt.len > 0) m.non_empty_cells += 1;
                const w = table.records.getWidth(pos);
                if (w > m.max_cell_width) m.max_cell_width = w;
                const l = countLines(txt);
                if (l > 1) m.multiline_cells += 1;
                if (l > m.max_cell_lines) m.max_cell_lines = l;
            }
        }
        return m;
    }

    /// Fraction of non-empty cells (`0.0..=1.0`).
    pub fn density(): f64 {
        if (_.total_cells == 0) return 0.0;
        return @as(f64, @floatFromInt(_.non_empty_cells)) / @as(f64, @floatFromInt(_.total_cells));
    }

    /// Renders a human-readable diagnostics `Table` of these metrics.
    pub fn toReportTable(alloc: std.mem.Allocator): !Table {
        let b = Builder.new();
        defer b.deinit(alloc);

        const hdr: [2][]const u8 = ["Metric", "Value"];
        * = try b.pushRecord(alloc, &hdr);

        const s_rows = try std.fmt.allocPrint(alloc, "{d}", .{ _.count_rows });
        defer { unsafe { alloc.free(s_rows); } }
        const s_cols = try std.fmt.allocPrint(alloc, "{d}", .{ _.count_cols });
        defer { unsafe { alloc.free(s_cols); } }
        const s_cells = try std.fmt.allocPrint(alloc, "{d}", .{ _.total_cells });
        defer { unsafe { alloc.free(s_cells); } }
        const s_density = try std.fmt.allocPrint(alloc, "{d:.1}%", .{ _.density() * 100.0 });
        defer { unsafe { alloc.free(s_density); } }
        const s_maxw = try std.fmt.allocPrint(alloc, "{d}", .{ _.max_cell_width });
        defer { unsafe { alloc.free(s_maxw); } }
        const s_maxl = try std.fmt.allocPrint(alloc, "{d}", .{ _.max_cell_lines });
        defer { unsafe { alloc.free(s_maxl); } }
        const s_bytes = try std.fmt.allocPrint(alloc, "{d}", .{ _.total_text_bytes });
        defer { unsafe { alloc.free(s_bytes); } }

        const r1: [2][]const u8 = ["Rows", s_rows];
        const r2: [2][]const u8 = ["Columns", s_cols];
        const r3: [2][]const u8 = ["Total Cells", s_cells];
        const r4: [2][]const u8 = ["Fill Density", s_density];
        const r5: [2][]const u8 = ["Max Cell Width", s_maxw];
        const r6: [2][]const u8 = ["Max Cell Lines", s_maxl];
        const r7: [2][]const u8 = ["Total Text Bytes", s_bytes];

        * = try b.pushRecord(alloc, &r1);
        * = try b.pushRecord(alloc, &r2);
        * = try b.pushRecord(alloc, &r3);
        * = try b.pushRecord(alloc, &r4);
        * = try b.pushRecord(alloc, &r5);
        * = try b.pushRecord(alloc, &r6);
        * = try b.pushRecord(alloc, &r7);

        let tbl = try b.build(alloc);
        errdefer tbl.deinit(alloc);
        * = try tbl.withStyle(alloc, Style.modern());
        return tbl;
    }
}

/// Declarative plain-text configuration profile that can be serialized/parsed and applied to a `Table`.
pub struct TableProfile {
    pub style_preset: StylePreset = .Ascii,
    pub pad_left: usize = 1,
    pub pad_right: usize = 1,
    pub pad_top: usize = 0,
    pub pad_bottom: usize = 0,
    pub margin_left: usize = 0,
    pub margin_right: usize = 0,
    pub margin_top: usize = 0,
    pub margin_bottom: usize = 0,
    pub align_h: AlignmentHorizontal = .Left,

    pub static fn default(): TableProfile {
        return TableProfile {};
    }

    /// Serializes this profile into `key=value` lines.
    pub fn serialize(alloc: std.mem.Allocator): ![]u8 {
        const align_str: []const u8 = switch (_.align_h) {
            .Left => "left",
            .Center => "center",
            .Right => "right",
        };
        return try std.fmt.allocPrint(
            alloc,
            "style={s}\npadding={d},{d},{d},{d}\nmargin={d},{d},{d},{d}\nalign={s}",
            .{
                _.style_preset.name(),
                _.pad_left,
                _.pad_right,
                _.pad_top,
                _.pad_bottom,
                _.margin_left,
                _.margin_right,
                _.margin_top,
                _.margin_bottom,
                align_str,
            },
        );
    }

    /// Parses a `TableProfile` from `key=value` lines.
    pub static fn parse(text: []const u8): TableProfile {
        let prof = TableProfile.default();
        let it = std.mem.splitScalar(u8, text, '\n');
        while (raw_ln := it.next()) {
            const ln = std.mem.trim(u8, raw_ln, " \t\r");
            if (ln.len == 0 || ln[0] == '#') continue;
            const eq = std.mem.indexOfScalar(u8, ln, '=') ?? continue;
            const key = std.mem.trim(u8, ln[0..eq], " \t");
            const val = std.mem.trim(u8, ln[eq + 1..], " \t");

            if (std.mem.eql(u8, key, "style")) {
                if (p := StylePreset.fromName(val)) prof.style_preset = p;
            } else if (std.mem.eql(u8, key, "align")) {
                if (std.ascii.eqlIgnoreCase(val, "left")) prof.align_h = .Left
                else if (std.ascii.eqlIgnoreCase(val, "center")) prof.align_h = .Center
                else if (std.ascii.eqlIgnoreCase(val, "right")) prof.align_h = .Right;
            } else if (std.mem.eql(u8, key, "padding")) {
                parseFourUsize(val, &prof.pad_left, &prof.pad_right, &prof.pad_top, &prof.pad_bottom);
            } else if (std.mem.eql(u8, key, "margin")) {
                parseFourUsize(val, &prof.margin_left, &prof.margin_right, &prof.margin_top, &prof.margin_bottom);
            }
        }
        return prof;
    }

    /// Applies this profile to `table`.
    pub fn apply(alloc: std.mem.Allocator, table: *Table): !void {
        * = try table.withStyle(alloc, _.style_preset.toStyle());
        * = try table.withPadding(alloc, Padding.new(_.pad_left, _.pad_right, _.pad_top, _.pad_bottom));
        * = try table.withMargin(alloc, Margin.new(_.margin_left, _.margin_right, _.margin_top, _.margin_bottom));
        * = try table.withAlignment(alloc, Alignment.horizontal(_.align_h));
    }
}

fn parseFourUsize(val: []const u8, a: *usize, b: *usize, c: *usize, d: *usize) {
    let it = std.mem.splitScalar(u8, val, ',');
    if (s := it.next()) {
        a.* = std.fmt.parseInt(usize, std.mem.trim(u8, s, " \t"), 10) catch a.*;
    }
    if (s := it.next()) {
        b.* = std.fmt.parseInt(usize, std.mem.trim(u8, s, " \t"), 10) catch b.*;
    }
    if (s := it.next()) {
        c.* = std.fmt.parseInt(usize, std.mem.trim(u8, s, " \t"), 10) catch c.*;
    }
    if (s := it.next()) {
        d.* = std.fmt.parseInt(usize, std.mem.trim(u8, s, " \t"), 10) catch d.*;
    }
}
