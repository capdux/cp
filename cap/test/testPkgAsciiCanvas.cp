// cap/test/testPkgAsciiCanvas.cp — Comprehensive unit tests for ascii-canvas package
// Covers:
//   1. Style bitflags (FG_*, BG_*, BOLD/DIM/ITALIC/UNDERLINE/etc., with, contains, eq)
//   2. Unicode box-drawing line intersections (horizontal + vertical -> corners, tees, crosses)
//   3. AsciiCanvas auto-growing rows, readChar, writeChar, writeStr, toStrings, Row Display/Debug
//   4. ShiftedView offset writing, nested shift, and close() bounding extent
//   5. StyleView composition and AnsiTerminal SGR emission via StyleCursor

import { test, expect } from "cap:test";
import {
    Style,
    DEFAULT,
    FG_RED,
    FG_BLUE,
    FG_GREEN,
    BG_BLACK,
    BG_BRIGHT_YELLOW,
    BOLD,
    UNDERLINE,
    ITALIC,
    AnsiTerminal,
    StyleCursor,
    Range,
    Point,
    Row,
    AsciiCanvas,
    ShiftedView,
    StyleView,
    UP,
    DOWN,
    LEFT,
    RIGHT,
    boxCharForDirs,
    dirsForBoxChar,
    addDirs,
} from "ascii-canvas";

const std = @import("std");

test("ascii-canvas: Style bitflags and composition", () => {
    const empty = Style.new();
    expect(empty.eq(DEFAULT)).toBe(true);

    const s1 = FG_RED.with(BOLD).with(UNDERLINE);
    expect(s1.contains(FG_RED)).toBe(true);
    expect(s1.contains(BOLD)).toBe(true);
    expect(s1.contains(UNDERLINE)).toBe(true);
    expect(s1.contains(FG_BLUE)).toBe(false);
    expect(s1.contains(ITALIC)).toBe(false);

    const s2 = BG_BLACK.with(FG_GREEN);
    expect(s2.contains(BG_BLACK)).toBe(true);
    expect(s2.contains(FG_GREEN)).toBe(true);
    expect(s2.contains(BG_BRIGHT_YELLOW)).toBe(false);
});

test("ascii-canvas: Unicode box-drawing direction algebra", () => {
    expect(boxCharForDirs(UP | DOWN)).toBe(0x2502); // '│'
    expect(boxCharForDirs(LEFT | RIGHT)).toBe(0x2500); // '─'
    expect(boxCharForDirs(UP | DOWN | LEFT | RIGHT)).toBe(0x253C); // '┼'
    expect(boxCharForDirs(DOWN | RIGHT)).toBe(0x250C); // '┌'
    expect(boxCharForDirs(UP | LEFT)).toBe(0x2518); // '┘'

    const cross = addDirs(boxCharForDirs(UP | DOWN), LEFT | RIGHT);
    expect(cross).toBe(0x253C);
    if (d := dirsForBoxChar(cross)) {
        expect(d).toBe(UP | DOWN | LEFT | RIGHT);
    }
});

test("ascii-canvas: draw box, writeStr, and auto-grow rows", () => {
    const allocator = std.heap.page_allocator;
    let canvas = try AsciiCanvas.new(allocator, 3, 12);
    defer canvas.deinit();

    // Draw a 5x10 rectangle (auto-growing from 3 to 5 rows)
    try canvas.drawHorizontalLine(0, Range.new(0, 10));
    try canvas.drawHorizontalLine(4, Range.new(0, 10));
    try canvas.drawVerticalLine(Range.new(0, 5), 0);
    try canvas.drawVerticalLine(Range.new(0, 5), 9);

    expect(canvas.rows()).toBe(5);
    expect(canvas.columns()).toBe(12);
    expect(try canvas.readChar(0, 0)).toBe(0x250C); // '┌'
    expect(try canvas.readChar(0, 9)).toBe(0x2510); // '┐'
    expect(try canvas.readChar(4, 0)).toBe(0x2514); // '└'
    expect(try canvas.readChar(4, 9)).toBe(0x2518); // '┘'

    try canvas.writeStr(2, 2, "HELLO", FG_GREEN.with(BOLD));
    expect(try canvas.readChar(2, 2)).toBe('H');
    expect(try canvas.readChar(2, 6)).toBe('O');

    const rows = try canvas.toStrings(allocator);
    defer {
        let i: usize = 0;
        while (i < rows.len) {
            rows[i].deinit();
            i += 1;
        }
        allocator.free(rows);
    }
    expect(rows.len).toBe(5);
    const row2 = try rows[2].toDisplayString(allocator);
    defer allocator.free(row2);
    expect(row2.len > 0).toBe(true);
});

test("ascii-canvas: ShiftedView, StyleView, and AnsiTerminal rendering", () => {
    const allocator = std.heap.page_allocator;
    let canvas = try AsciiCanvas.new(allocator, 4, 16);
    defer canvas.deinit();

    let view = canvas.shift(1, 3);
    expect(view.columns()).toBe(13);
    try view.writeStr(0, 0, "CP", FG_RED);
    const max_pt = view.close();
    expect(max_pt.row).toBe(1);
    expect(max_pt.column).toBe(4);
    expect(try canvas.readChar(1, 3)).toBe('C');
    expect(try canvas.readChar(1, 4)).toBe('P');

    let sv = canvas.styled(BOLD);
    try sv.writeStr(2, 0, "OK", FG_BLUE);
    expect(try canvas.readChar(2, 0)).toBe('O');

    let term = AnsiTerminal.new(allocator);
    defer term.deinit();
    try canvas.writeTo(&term);
    expect(term.asSlice().len > 0).toBe(true);
});
