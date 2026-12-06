// Tests for vfile-location (npm vfile-location@5.0.4 1:1 port)

const std = @import("std");
import { test, expect } from "cap:test";
import {
    Location,
    Point,
    location,
} from "../../packages/vfile-location/src/index.cp";

test("1. vfile-location — LF line endings bidirectional toPoint & toOffset", () => {
    const doc = "foo\nbar\nbaz";
    let loc = Location.init(std.testing.allocator, doc);
    defer loc.deinit();

    // Line 1: "foo\n" (offsets 0..3)
    const p0 = loc.toPoint(0).?;
    expect(p0.line).toBe(1);
    expect(p0.column).toBe(1);
    expect(p0.offset).toBe(0);

    const p3 = loc.toPoint(3).?;
    expect(p3.line).toBe(1);
    expect(p3.column).toBe(4);
    expect(p3.offset).toBe(3);

    // Line 2: "bar\n" (offsets 4..7)
    const p4 = loc.toPoint(4).?;
    expect(p4.line).toBe(2);
    expect(p4.column).toBe(1);
    expect(p4.offset).toBe(4);

    // Line 3: "baz" (offsets 8..10), EOF at offset 11
    const p10 = loc.toPoint(10).?;
    expect(p10.line).toBe(3);
    expect(p10.column).toBe(3);
    expect(p10.offset).toBe(10);

    const p11 = loc.toPoint(11).?;
    expect(p11.line).toBe(3);
    expect(p11.column).toBe(4);
    expect(p11.offset).toBe(11);

    // Out-of-bounds offset returns null
    expect(loc.toPoint(12) == null).toBe(true);

    // Reverse: toOffset round-trip
    expect(loc.toOffset(Point { line: 1, column: 1 }).?).toBe(0);
    expect(loc.toOffset(Point { line: 2, column: 1 }).?).toBe(4);
    expect(loc.toOffset(Point { line: 3, column: 3 }).?).toBe(10);
    expect(loc.toOffsetLineCol(3, 4).?).toBe(11);

    // Invalid points return null
    expect(loc.toOffsetLineCol(0, 1) == null).toBe(true);
    expect(loc.toOffsetLineCol(1, 0) == null).toBe(true);
    expect(loc.toOffsetLineCol(1, 5) == null).toBe(true);
    expect(loc.toOffsetLineCol(4, 1) == null).toBe(true);
});

test("2. vfile-location — CRLF, CR, mixed line endings, trailing newline & empty doc", () => {
    // CRLF treated as single line break
    let loc_crlf = location(std.testing.allocator, "a\r\nb\rc\n");
    defer loc_crlf.deinit();

    const p_b = loc_crlf.toPoint(3).?;
    expect(p_b.line).toBe(2);
    expect(p_b.column).toBe(1);
    expect(loc_crlf.toOffsetLineCol(2, 1).?).toBe(3);

    const p_c = loc_crlf.toPoint(5).?;
    expect(p_c.line).toBe(3);
    expect(p_c.column).toBe(1);
    expect(loc_crlf.toOffsetLineCol(3, 1).?).toBe(5);

    // Trailing newline creates an empty final line at EOF offset 7
    const p_eof = loc_crlf.toPoint(7).?;
    expect(p_eof.line).toBe(4);
    expect(p_eof.column).toBe(1);
    expect(loc_crlf.toOffsetLineCol(4, 1).?).toBe(7);

    // Empty document
    let loc_empty = Location.init(std.testing.allocator, "");
    defer loc_empty.deinit();

    const p_e0 = loc_empty.toPoint(0).?;
    expect(p_e0.line).toBe(1);
    expect(p_e0.column).toBe(1);
    expect(loc_empty.toPoint(1) == null).toBe(true);
    expect(loc_empty.toOffsetLineCol(1, 1).?).toBe(0);
    expect(loc_empty.toOffsetLineCol(1, 2) == null).toBe(true);
});
