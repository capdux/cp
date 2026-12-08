// Comprehensive tests for packages/papergrid (crates.io/papergrid@0.18.0)
const std = @import("std");
import {
    ANSIStr,
    ANSIBuf,
    parseAnsiColorSlices,
    containsAnsi,
    getLineWidth,
    getTextWidth,
    getTextDimension,
    countLines,
    countTabs,
    replaceTab,
    NoColors,
    ColorMap,
    EntityColorMap,
    AlignmentHorizontal,
    AlignmentVertical,
    Position,
    Entity,
    Indent,
    Offset,
    SidesIndent,
    SidesOffset,
    SidesOptAnsiBuf,
    BorderChar,
    BordersChar,
    asciiBorders,
    modernBorders,
    HorizontalLineChar,
    VerticalLineChar,
    CompactConfig,
    EntityMap,
    GridShape,
    SpannedConfig,
    Text,
    VecRecords,
    IterRecords,
    CompactGridDimension,
    IterGridDimension,
    PeekableGridDimension,
    CompactGrid,
    PeekableGrid,
    IterGrid,
    StringTypewriter,
    RecordingTypewriter,
    WritableGrid,
} from "../../packages/papergrid/src/index.cp";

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
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn testAnsiAndUtil(alloc: std.mem.Allocator): !void {
    const red = ANSIStr.withReset("\x1b[31m");
    try assertTrue(!red.isEmpty());
    try assertEqStr(red.getPrefix(), "\x1b[31m");
    try assertEqStr(red.getSuffix(), "\x1b[0m");

    let owned = try ANSIBuf.fromAnsiStr(alloc, red);
    defer owned.deinit(alloc);
    try assertTrue(owned.eqlStr(red));

    const parsed_opt = parseAnsiColorSlices("\x1b[34mhello world\x1b[0m");
    try assertTrue(parsed_opt != null);
    if (p := parsed_opt) {
        try assertEqStr(p.getPrefix(), "\x1b[34m");
        try assertEqStr(p.getSuffix(), "\x1b[0m");
    }

    try assertTrue(containsAnsi("\x1b[34mhi\x1b[0m"));
    try assertTrue(!containsAnsi("plain text"));

    // Display widths: plain, ANSI, OSC-8 link, multi-line
    try assertEqUsize(getLineWidth("hello"), 5);
    try assertEqUsize(getLineWidth("\x1b[34mhello world\x1b[0m"), 11);
    try assertEqUsize(getLineWidth("\x1b[34m\x1b[34m0\x1b[0m"), 1);
    try assertEqUsize(getLineWidth("\x1b]8;;file:///home/test.zip\x1b\\test.zip\x1b]8;;\x1b\\"), 8);
    try assertEqUsize(getTextWidth("\x1b[34mhello\x1b[0m\n\x1b[34mworld!\x1b[0m"), 6);

    try assertEqUsize(countLines(""), 1);
    try assertEqUsize(countLines("abc"), 1);
    try assertEqUsize(countLines("abc\n"), 2);
    try assertEqUsize(countLines("a\nb\nc"), 3);
    try assertEqUsize(countTabs("a\tb\tc"), 2);

    const dim = getTextDimension("now is the time\nfor all good men\n");
    try assertEqUsize(dim.count_lines, 3);
    try assertEqUsize(dim.max_width, 16);

    const t1 = try replaceTab(alloc, "123\tabc", 3);
    defer alloc.free(t1);
    try assertEqStr(t1, "123   abc");

    const t2 = try replaceTab(alloc, "123\tabc", 0);
    defer alloc.free(t2);
    try assertEqStr(t2, "123abc");

    const t3 = try replaceTab(alloc, "123\\tabc", 3);
    defer alloc.free(t3);
    try assertEqStr(t3, "123\\tabc");
}

fn testConfigTypesAndEntityMap(alloc: std.mem.Allocator): !void {
    const p = Position.init(3, 3);
    try assertTrue(p.hasIntersection(p));
    try assertTrue(p.hasIntersection(Position.init(1, 1)));
    try assertTrue(!p.hasIntersection(Position.init(4, 4)));
    try assertTrue(p.hasCoverage(Position.init(1, 1)));
    try assertTrue(!p.hasCoverage(p));
    try assertTrue(Position.init(1, 2).order(Position.init(2, 1)) == .lt);

    // Entity iterator
    let it = Entity.global().iter(2, 3);
    let count: usize = 0;
    while (pos := it.next()) {
        * = pos;
        count += 1;
    }
    try assertEqUsize(count, 6);

    // EntityMap precedence: Cell > Column > Row > Global
    let emap = EntityMap(usize).init(10);
    defer emap.deinit(alloc);
    try assertTrue(emap.isEmpty());
    try assertEqUsize(emap.get(Position.init(0, 0)), 10);

    try emap.insert(alloc, Entity.row(1), 20);
    try emap.insert(alloc, Entity.column(2), 30);
    try emap.insert(alloc, Entity.cell(1, 2), 40);

    try assertEqUsize(emap.get(Position.init(0, 0)), 10);
    try assertEqUsize(emap.get(Position.init(1, 0)), 20);
    try assertEqUsize(emap.get(Position.init(0, 2)), 30);
    try assertEqUsize(emap.get(Position.init(1, 2)), 40);

    emap.remove(alloc, Entity.cell(1, 2));
    try assertEqUsize(emap.get(Position.init(1, 2)), 30);

    // Offset
    const off_s = Offset.fromSigned(2);
    const off_e = Offset.fromSigned(-3);
    try assertTrue(off_s.eql(Offset.start(2)));
    try assertTrue(off_e.eql(Offset.end(3)));
}

fn testCompactGrid(alloc: std.mem.Allocator): !void {
    const row0: [2][]const u8 = .{ "Hello", "World" };
    const row1: [2][]const u8 = .{ "Hi", "CP" };
    const rows: [2][]const []const u8 = .{ &row0, &row1 };
    const records = IterRecords.init(&rows, 2, 2);

    const cfg = CompactConfig.init()
        .setBorders(asciiBorders())
        .setPadding(SidesIndent.zero())
        .setAlignmentHorizontal(AlignmentHorizontal.Left);

    let dims = CompactGridDimension.init();
    defer dims.deinit(alloc);
    try dims.estimate(alloc, records, cfg);

    try assertEqUsize(dims.getWidth(0), 5);
    try assertEqUsize(dims.getWidth(1), 5);

    const grid = CompactGrid.init(records, cfg, dims.view(), NoColors.init().view());
    const rendered = try grid.toString(alloc);
    defer alloc.free(rendered);

    const expected =
        "+-----+-----+\n" ++
        "|Hello|World|\n" ++
        "+-----+-----+\n" ++
        "|Hi   |CP   |\n" ++
        "+-----+-----+";
    try assertEqStr(rendered, expected);
}

fn testIterGridBasicAndSpanned(alloc: std.mem.Allocator): !void {
    const row0: [2][]const u8 = .{ "Hello", "World" };
    const row1: [2][]const u8 = .{ "Hi", "World" };
    const rows: [2][]const []const u8 = .{ &row0, &row1 };
    const records = IterRecords.init(&rows, 2, 2);

    let cfg = SpannedConfig.init();
    defer cfg.deinit(alloc);
    cfg.setBorders(asciiBorders());

    let dims = IterGridDimension.init();
    defer dims.deinit(alloc);
    try dims.estimate(alloc, records, &cfg);

    const grid = IterGrid.init(records, &cfg, dims.view(), NoColors.init().view());
    const rendered = try grid.toString(alloc);
    defer alloc.free(rendered);

    const expected =
        "+-----+-----+\n" ++
        "|Hello|World|\n" ++
        "+-----+-----+\n" ++
        "|Hi   |World|\n" ++
        "+-----+-----+";
    try assertEqStr(rendered, expected);

    // Now test column span on row 0
    const srow0: [2][]const u8 = .{ "Header Span", "" };
    const srow1: [2][]const u8 = .{ "A", "B" };
    const srows: [2][]const []const u8 = .{ &srow0, &srow1 };
    const srecords = IterRecords.init(&srows, 2, 2);

    let scfg = SpannedConfig.init();
    defer scfg.deinit(alloc);
    scfg.setBorders(asciiBorders());
    try scfg.setColumnSpan(alloc, Position.init(0, 0), 2);
    try scfg.setAlignmentHorizontal(alloc, Entity.cell(0, 0), AlignmentHorizontal.Center);

    let sdims = IterGridDimension.init();
    defer sdims.deinit(alloc);
    try sdims.estimate(alloc, srecords, &scfg);

    const sgrid = IterGrid.init(srecords, &scfg, sdims.view(), NoColors.init().view());
    const srendered = try sgrid.toString(alloc);
    defer alloc.free(srendered);

    try assertTrue(std.mem.indexOf(u8, srendered, "|Header Span|") != null);
    try assertTrue(std.mem.indexOf(u8, srendered, "|A") != null);
}

fn testPeekableAndWritableGrid(alloc: std.mem.Allocator): !void {
    const r0: [2][]const u8 = .{ "Name", "Value" };
    const r1: [2][]const u8 = .{ "Alpha\nLine2", "42" };
    const r2: [2][]const u8 = .{ "Beta", "100" };
    const rows: [3][]const []const u8 = .{ &r0, &r1, &r2 };

    let recs = try VecRecords.fromSlices(alloc, &rows);
    defer recs.deinit(alloc);

    try assertEqUsize(recs.countRows(), 3);
    try assertEqUsize(recs.countColumns(), 2);
    try assertEqUsize(recs.countLines(Position.init(1, 0)), 2);
    try assertEqUsize(recs.getWidth(Position.init(1, 0)), 5);

    let cfg = SpannedConfig.init();
    defer cfg.deinit(alloc);
    cfg.setBorders(asciiBorders());
    try cfg.setPadding(alloc, Entity.global(), SidesIndent.init(Indent.spaced(1), Indent.spaced(1), Indent.zero(), Indent.zero()));
    try cfg.setAlignmentHorizontal(alloc, Entity.column(1), AlignmentHorizontal.Right);
    try cfg.setAlignmentVertical(alloc, Entity.row(1), AlignmentVertical.Center);

    let dims = PeekableGridDimension.init();
    defer dims.deinit(alloc);
    try dims.estimate(alloc, &recs, &cfg);

    const pgrid = PeekableGrid.init(&recs, &cfg, dims.view(), NoColors.init().view());
    const pout = try pgrid.toString(alloc);
    defer alloc.free(pout);

    const expected =
        "+-------+-------+\n" ++
        "| Name  | Value |\n" ++
        "+-------+-------+\n" ++
        "| Alpha |    42 |\n" ++
        "| Line2 |       |\n" ++
        "+-------+-------+\n" ++
        "| Beta  |   100 |\n" ++
        "+-------+-------+";
    try assertEqStr(pout, expected);

    // WritableGrid must produce identical output and invoke Typewriter callbacks
    let rec_tw = RecordingTypewriter.init();
    defer rec_tw.deinit(alloc);
    const wgrid = WritableGrid.init(&recs, &cfg, dims.view(), NoColors.init().view());
    try wgrid.build(alloc, rec_tw.typewriter());

    try assertEqStr(rec_tw.items(), pout);
    try assertEqUsize(rec_tw.start_calls, 1);
    try assertEqUsize(rec_tw.finish_calls, 1);
    try assertTrue(rec_tw.reset_calls > 0);
    try assertTrue(rec_tw.write_str_calls > 0);

    // Test styled path with colors, margins, justification, and row span
    let colors = ColorMap.init();
    defer colors.deinit(alloc);
    try colors.insertStr(alloc, Position.init(0, 0), "\x1b[32m", "\x1b[0m");

    let cfg2 = SpannedConfig.init();
    defer cfg2.deinit(alloc);
    cfg2.setBorders(modernBorders());
    cfg2.setMargin(SidesIndent.init(Indent.spaced(1), Indent.spaced(1), Indent.zero(), Indent.zero()));
    try cfg2.setRowSpan(alloc, Position.init(1, 1), 2);
    try cfg2.setJustification(alloc, Entity.global(), '.');

    let dims2 = PeekableGridDimension.init();
    defer dims2.deinit(alloc);
    try dims2.estimate(alloc, &recs, &cfg2);

    const pgrid2 = PeekableGrid.init(&recs, &cfg2, dims2.view(), colors.view());
    const pout2 = try pgrid2.toString(alloc);
    defer alloc.free(pout2);

    const wgrid2 = WritableGrid.init(&recs, &cfg2, dims2.view(), colors.view());
    const wout2 = try wgrid2.toString(alloc);
    defer alloc.free(wout2);

    try assertEqStr(wout2, pout2);
    try assertTrue(std.mem.indexOf(u8, pout2, "\x1b[32mName\x1b[0m") != null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testAnsiAndUtil(alloc);
    try testConfigTypesAndEntityMap(alloc);
    try testCompactGrid(alloc);
    try testIterGridBasicAndSpanned(alloc);
    try testPeekableAndWritableGrid(alloc);
    std.debug.print("testPkgPapergrid: ALL TESTS PASSED\n", .{});
}
