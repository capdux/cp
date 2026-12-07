// Tests for index-to-position (npm index-to-position@1.2.0 1:1 port)

import { test, expect } from "cap:test";
import {
    Options,
    Position,
    IndexToPositionError,
    getOffsets,
    getPosition,
    indexToPosition,
} from "../../packages/index-to-position/src/index.cp";

test("1. index-to-position — 0-based default indexing across lines", () => {
    const text = "foo\nbar\nbaz";
    const p0 = try indexToPosition(text, 0, Options{});
    expect(p0.line).toBe(@as(usize, 0));
    expect(p0.column).toBe(@as(usize, 0));

    const p3 = try indexToPosition(text, 3, Options{});
    expect(p3.line).toBe(@as(usize, 0));
    expect(p3.column).toBe(@as(usize, 3));

    const p4 = try indexToPosition(text, 4, Options{});
    expect(p4.line).toBe(@as(usize, 1));
    expect(p4.column).toBe(@as(usize, 0));

    const p8 = try indexToPosition(text, 8, Options{});
    expect(p8.line).toBe(@as(usize, 2));
    expect(p8.column).toBe(@as(usize, 0));

    const pEnd = try indexToPosition(text, @as(i64, @intCast(text.len)), Options{});
    expect(pEnd.line).toBe(@as(usize, 2));
    expect(pEnd.column).toBe(@as(usize, 3));
});

test("2. index-to-position — oneBased, oneBasedLine, oneBasedColumn options", () => {
    const text = "abc\ndef";
    const p1 = try indexToPosition(text, 5, Options{ .oneBased = true });
    expect(p1.line).toBe(@as(usize, 2));
    expect(p1.column).toBe(@as(usize, 2));

    const p2 = try indexToPosition(text, 5, Options{ .oneBased = true, .oneBasedColumn = false });
    expect(p2.line).toBe(@as(usize, 2));
    expect(p2.column).toBe(@as(usize, 1));

    const p3 = try indexToPosition(text, 5, Options{ .oneBasedLine = true });
    expect(p3.line).toBe(@as(usize, 2));
    expect(p3.column).toBe(@as(usize, 1));

    const off = getOffsets(Options{ .oneBased = false, .oneBasedColumn = true });
    expect(off.lineOffset).toBe(@as(usize, 0));
    expect(off.columnOffset).toBe(@as(usize, 1));
});

test("3. index-to-position — out of bounds & empty string", () => {
    const emptyPos = try indexToPosition("", 0, Options{});
    expect(emptyPos.line).toBe(@as(usize, 0));
    expect(emptyPos.column).toBe(@as(usize, 0));

    let negFailed = false;
    * = indexToPosition("abc", -1, Options{}) catch {
        negFailed = true;
    };
    expect(negFailed).toBe(true);

    let highFailed = false;
    * = indexToPosition("abc", 4, Options{}) catch {
        highFailed = true;
    };
    expect(highFailed).toBe(true);

    const direct = getPosition("a\nb\nc", 2, Options{});
    expect(direct.line).toBe(@as(usize, 1));
    expect(direct.column).toBe(@as(usize, 0));
});
