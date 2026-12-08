// Comprehensive tests for packages/tabled (crates.io/tabled@0.22.0)
const std = @import("std");
import {
    Alignment,
    AlignmentHorizontal,
    BorderColor,
    BorderSpanCorrection,
    Builder,
    Cell,
    CellOption,
    Color,
    Colorization,
    Columns,
    CompactTable,
    Concat,
    Disable,
    Dup,
    ExtendedTable,
    Extract,
    Format,
    Height,
    Highlight,
    IndexRange,
    IterTable,
    Margin,
    MarkdownTable,
    Merge,
    Modify,
    Object,
    Padding,
    Panel,
    PivotAgg,
    PivotTable,
    PoolTable,
    Remove,
    Reverse,
    Rotate,
    Rows,
    Settings,
    Shadow,
    Span,
    Split,
    Style,
    StyledPoolTable,
    Table,
    TableAssert,
    TableOption,
    TablePatch,
    TableSort,
    SortOrder,
    TableValidator,
    Theme,
    TreeTable,
    ValidationRule,
    Width,
    stripAnsiAlloc,
} from "../../packages/tabled/src/index.cp";

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERTION FAILED:\n--- actual ---\n{s}\n--- expected ---\n{s}\n--------------\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED: actual={d}, expected={d}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn testBuilderAndStyles(alloc: std.mem.Allocator): !void {
    let b = Builder.new();
    defer b.deinit(alloc);

    const h: [3][]const u8 = ["id", "lang", "year"];
    const r1: [3][]const u8 = ["1", "CP", "2026"];
    const r2: [3][]const u8 = ["2", "Rust", "2010"];
    * = try b.setHeader(alloc, &h);
    * = try b.pushRecord(alloc, &r1);
    * = try b.pushRecord(alloc, &r2);

    try assertEqUsize(b.countRecords(), 3);
    try assertEqUsize(b.countColumns(), 3);

    // ASCII style
    let tbl = try b.build(alloc);
    defer tbl.deinit(alloc);
    * = try tbl.withStyle(alloc, Style.ascii());
    const out_ascii = try tbl.toString(alloc);
    defer alloc.free(out_ascii);
    try TableAssert.uniformWidth(out_ascii);
    try TableAssert.contains(out_ascii, "+----+------+------+");
    try TableAssert.contains(out_ascii, "| id | lang | year |");
    try TableAssert.contains(out_ascii, "| 1  | CP   | 2026 |");

    // Markdown style
    * = try tbl.withStyle(alloc, Style.markdown());
    const out_md = try tbl.toString(alloc);
    defer alloc.free(out_md);
    try TableAssert.uniformWidth(out_md);
    try TableAssert.contains(out_md, "| id | lang | year |");
    try TableAssert.contains(out_md, "|----|------|------|");

    // Modern style
    * = try tbl.withStyle(alloc, Style.modern());
    const out_mod = try tbl.toString(alloc);
    defer alloc.free(out_mod);
    try TableAssert.uniformWidth(out_mod);
    try TableAssert.contains(out_mod, "┌");
    try TableAssert.contains(out_mod, "┼");
    try TableAssert.contains(out_mod, "┘");

    // Rounded style
    * = try tbl.withStyle(alloc, Style.rounded());
    const out_rnd = try tbl.toString(alloc);
    defer alloc.free(out_rnd);
    try TableAssert.uniformWidth(out_rnd);
    try TableAssert.contains(out_rnd, "╭");
    try TableAssert.contains(out_rnd, "╯");

    // Psql style
    * = try tbl.withStyle(alloc, Style.psql());
    const out_psql = try tbl.toString(alloc);
    defer alloc.free(out_psql);
    try TableAssert.uniformWidth(out_psql);
    try TableAssert.contains(out_psql, "+");

    // Empty style
    * = try tbl.withStyle(alloc, Style.empty());
    const out_empty = try tbl.toString(alloc);
    defer alloc.free(out_empty);
    try TableAssert.notContains(out_empty, "|");
    try TableAssert.notContains(out_empty, "+");
}

fn testAlignmentPaddingMargin(alloc: std.mem.Allocator): !void {
    let b = Builder.new();
    defer b.deinit(alloc);
    const r0: [2][]const u8 = ["Key", "Value"];
    const r1: [2][]const u8 = ["A", "100"];
    * = try b.pushRecord(alloc, &r0);
    * = try b.pushRecord(alloc, &r1);

    let tbl = try b.build(alloc);
    defer tbl.deinit(alloc);
    * = try tbl.withStyle(alloc, Style.ascii());
    * = try tbl.withAlignment(alloc, Alignment.right());
    * = try tbl.withPadding(alloc, Padding.new(2, 2, 0, 0));
    * = try tbl.withMargin(alloc, Margin.new(1, 1, 1, 1));

    const out = try tbl.toString(alloc);
    defer alloc.free(out);
    try TableAssert.uniformWidth(out);
    try TableAssert.contains(out, "  100  ");
}

fn testWidthAndHeight(alloc: std.mem.Allocator): !void {
    let b = Builder.new();
    defer b.deinit(alloc);
    const r0: [2][]const u8 = ["Title", "Description"];
    const r1: [2][]const u8 = ["Item", "This is a very long description that should wrap or truncate cleanly"];
    * = try b.pushRecord(alloc, &r0);
    * = try b.pushRecord(alloc, &r1);

    // Truncate
    let t_trunc = try b.build(alloc);
    defer t_trunc.deinit(alloc);
    * = try t_trunc.withWidth(alloc, Width.truncateWithSuffix(25, "..."));
    const s_trunc = try t_trunc.toString(alloc);
    defer alloc.free(s_trunc);
    try TableAssert.contains(s_trunc, "...");

    // Wrap keepWords
    let t_wrap = try b.build(alloc);
    defer t_wrap.deinit(alloc);
    * = try t_wrap.withWidth(alloc, Width.wrapKeepWords(30));
    const s_wrap = try t_wrap.toString(alloc);
    defer alloc.free(s_wrap);
    try TableAssert.uniformWidth(s_wrap);
    const total_h = try t_wrap.totalHeight(alloc);
    try assertTrue(total_h > 5);

    // Height increase
    let t_h = try b.build(alloc);
    defer t_h.deinit(alloc);
    * = try t_h.withHeight(alloc, Height.increase(10));
    const h_after = try t_h.totalHeight(alloc);
    try assertTrue(h_after >= 10);
}

fn testSpanMergeRotateReverseRemove(alloc: std.mem.Allocator): !void {
    let b = Builder.new();
    defer b.deinit(alloc);
    const r0: [3][]const u8 = ["A", "A", "B"];
    const r1: [3][]const u8 = ["1", "2", "3"];
    const r2: [3][]const u8 = ["1", "4", "5"];
    * = try b.pushRecord(alloc, &r0);
    * = try b.pushRecord(alloc, &r1);
    * = try b.pushRecord(alloc, &r2);

    // Merge horizontal + vertical + BorderSpanCorrection
    let tbl = try b.build(alloc);
    defer tbl.deinit(alloc);
    * = try tbl.withStyle(alloc, Style.modern());
    * = try tbl.with(alloc, TableOption.merge(Merge.horizontal()));
    * = try tbl.with(alloc, TableOption.merge(Merge.vertical()));
    * = try tbl.with(alloc, TableOption.borderSpanCorrection());
    const s_merged = try tbl.toString(alloc);
    defer alloc.free(s_merged);
    try TableAssert.uniformWidth(s_merged);

    // Rotate & Reverse
    let t2 = try b.build(alloc);
    defer t2.deinit(alloc);
    * = try t2.with(alloc, TableOption.rotate(.Right));
    try assertEqUsize(t2.countRows(), 3);
    try assertEqUsize(t2.countColumns(), 3);
    * = try t2.with(alloc, TableOption.reverse(Reverse.rows(0)));
    * = try t2.with(alloc, TableOption.reverse(Reverse.columns(0)));

    // Remove / Disable / Extract
    let t3 = try b.build(alloc);
    defer t3.deinit(alloc);
    * = try t3.with(alloc, TableOption.remove(Remove.row(Rows.last().toObject())));
    try assertEqUsize(t3.countRows(), 2);
    * = try t3.with(alloc, TableOption.disable(Disable.column(Columns.last().toObject())));
    try assertEqUsize(t3.countColumns(), 2);

    let t4 = try b.build(alloc);
    defer t4.deinit(alloc);
    * = try t4.with(alloc, TableOption.extract(Extract.segment(IndexRange.range(0, 2), IndexRange.range(0, 2))));
    try assertEqUsize(t4.countRows(), 2);
    try assertEqUsize(t4.countColumns(), 2);
}

fn testConcatDupSplitPanelHighlightShadowColor(alloc: std.mem.Allocator): !void {
    let b1 = Builder.new();
    defer b1.deinit(alloc);
    const a0: [2][]const u8 = ["K", "V"];
    const a1: [2][]const u8 = ["x", "1"];
    * = try b1.pushRecord(alloc, &a0);
    * = try b1.pushRecord(alloc, &a1);

    let t1 = try b1.build(alloc);
    defer t1.deinit(alloc);
    let t2 = try b1.build(alloc);
    defer t2.deinit(alloc);

    // Concat horizontal
    * = try t1.with(alloc, TableOption.concat(Concat.horizontal(&t2.records)));
    try assertEqUsize(t1.countColumns(), 4);

    // Dup
    * = try t1.with(alloc, TableOption.dup(Dup.new(Cell.new(1, 2).toObject(), Cell.new(1, 0).toObject())));
    try assertEqStr(t1.records.getText(.{ .row = 1, .col = 2 }), "x");

    // Split
    * = try t1.with(alloc, TableOption.split(Split.column(2)));
    try assertEqUsize(t1.countColumns(), 2);
    try assertEqUsize(t1.countRows(), 4);

    // Panel header & footer + Highlight + Shadow + Color
    let tp = try b1.build(alloc);
    defer tp.deinit(alloc);
    * = try tp.withStyle(alloc, Style.rounded());
    * = try tp.withPanel(alloc, Panel.header("Report Title").alignHorizontal(.Center));
    * = try tp.withPanel(alloc, Panel.footer("End").alignHorizontal(.Right));
    * = try tp.withHighlight(alloc, Highlight.color(Rows.first().toObject(), BorderColor.filled(Color.FG_CYAN)));
    * = try tp.withShadow(alloc, Shadow.new(1).setFill('░'));
    * = try tp.withModify(alloc, Modify.new(Rows.first().toObject(), CellOption.color(Color.FG_GREEN)));

    const out = try tp.toString(alloc);
    defer alloc.free(out);
    try TableAssert.contains(out, "Report Title");
    try TableAssert.contains(out, "End");
    try TableAssert.contains(out, "░");
    try TableAssert.contains(out, "\x1b[32m");
}

fn testAlternativeTablesAndAlgorithms(alloc: std.mem.Allocator): !void {
    const r0: [2][]const u8 = ["Name", "Score"];
    const r1: [2][]const u8 = ["Alice", "95"];
    const r2: [2][]const u8 = ["Bob", "82"];
    const rows: [3][]const []const u8 = [&r0, &r1, &r2];

    // CompactTable
    let ct = CompactTable.fromRows(&rows);
    * = ct.withStyle(Style.ascii());
    const ct_s = try ct.toString(alloc);
    defer alloc.free(ct_s);
    try TableAssert.contains(ct_s, "Alice");

    // IterTable
    let it = try IterTable.fromRows(alloc, &rows);
    defer it.deinit(alloc);
    * = try it.withStyle(alloc, Style.modern());
    const it_s = try it.toString(alloc);
    defer alloc.free(it_s);
    try TableAssert.contains(it_s, "Bob");

    // ExtendedTable
    let et = try ExtendedTable.fromRows(alloc, &rows);
    defer et.deinit(alloc);
    const et_s = try et.toString(alloc);
    defer alloc.free(et_s);
    try TableAssert.contains(et_s, "-[ RECORD 0 ]-");
    try TableAssert.contains(et_s, "Name  | Alice");
    try TableAssert.contains(et_s, "-[ RECORD 1 ]-");

    // PoolTable (jagged rows)
    let pt = PoolTable.empty();
    defer pt.deinit(alloc);
    const p0: [1][]const u8 = ["Banner Header"];
    const p1: [3][]const u8 = ["Col1", "Col2", "Col3"];
    const p2: [2][]const u8 = ["Left", "Right"];
    try pt.pushRow(alloc, &p0);
    try pt.pushRow(alloc, &p1);
    try pt.pushRow(alloc, &p2);
    * = pt.withStyle(Style.modern());
    const pt_s = try pt.toString(alloc);
    defer alloc.free(pt_s);
    try TableAssert.uniformWidth(pt_s);
    try TableAssert.contains(pt_s, "Banner Header");

    // TreeTable
    let tree = TreeTable.init();
    defer tree.deinit(alloc);
    const th: [2][]const u8 = ["Path", "Size"];
    * = try tree.setHeaders(alloc, &th);
    const s1: [1][]const u8 = ["4 KB"];
    const s2: [1][]const u8 = ["12 KB"];
    * = try tree.pushNode(alloc, 0, "src", &s1);
    * = try tree.pushNode(alloc, 1, "index.cp", &s2);
    let tree_tbl = try tree.build(alloc);
    defer tree_tbl.deinit(alloc);
    const tree_s = try tree_tbl.toString(alloc);
    defer alloc.free(tree_s);
    try TableAssert.contains(tree_s, "└── index.cp");

    // PivotTable
    let piv = PivotTable.init(.Sum);
    defer piv.deinit(alloc);
    * = piv.setCornerLabel("Dept").setIncludeTotals(true);
    try piv.add(alloc, "Eng", "Q1", 10.0);
    try piv.add(alloc, "Eng", "Q2", 20.0);
    let piv_tbl = try piv.build(alloc);
    defer piv_tbl.deinit(alloc);
    try assertEqUsize(piv_tbl.countRows(), 3);
    try assertEqUsize(piv_tbl.countColumns(), 4);

    // TableSort + TableValidator + TablePatch
    let base_tbl = try Table.fromRows(alloc, &rows);
    defer base_tbl.deinit(alloc);
    try TableSort.byColumnNumeric(1, .Ascending).apply(alloc, &base_tbl);
    try assertEqStr(base_tbl.records.getText(.{ .row = 1, .col = 0 }), "Bob");

    let validator = TableValidator.init();
    defer validator.deinit(alloc);
    * = try validator.addRule(alloc, ValidationRule.isInteger(1));
    let viols = try validator.validate(alloc, &base_tbl);
    defer viols.deinit(alloc);
    try assertEqUsize(viols.items.len, 0);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testBuilderAndStyles(alloc);
    try testAlignmentPaddingMargin(alloc);
    try testWidthAndHeight(alloc);
    try testSpanMergeRotateReverseRemove(alloc);
    try testConcatDupSplitPanelHighlightShadowColor(alloc);
    try testAlternativeTablesAndAlgorithms(alloc);

    std.debug.print("testPkgTabled: ALL TESTS PASSED\n", .{});
}
