// Tests for marky (npm/marky@1.3.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { PerfClock } from "cap:perf";
import { Marky, MarkyError } from "marky";

test("marky: mark, stop, sorted entries, and clear with virtual clock", () => {
    const alloc = std.testing.allocator;
    let m = Marky.initWithClock(alloc, PerfClock.virtual(1_000_000));
    defer m.deinit();

    // Advance virtual clock to t = 10ms
    m.clock.advance(10_000_000);
    try m.mark("outer");

    // Advance to t = 15ms
    m.clock.advance(5_000_000);
    try m.mark("inner");

    // Advance to t = 25ms and stop inner first
    m.clock.advance(10_000_000);
    const e_inner = try m.stop("inner");
    expect(std.mem.eql(u8, e_inner.name, "inner")).toBe(true);
    expect(std.mem.eql(u8, e_inner.entryType, "measure")).toBe(true);
    expect(e_inner.startTime == 15.0).toBe(true);
    expect(e_inner.duration == 10.0).toBe(true);

    // Advance to t = 40ms and stop outer second; entries must stay sorted by startTime
    m.clock.advance(15_000_000);
    const e_outer = try m.stop("outer");
    expect(e_outer.startTime == 10.0).toBe(true);
    expect(e_outer.duration == 30.0).toBe(true);

    const entries = m.getEntries();
    expect(entries.len).toBe(2);
    expect(std.mem.eql(u8, entries[0].name, "outer")).toBe(true);
    expect(std.mem.eql(u8, entries[1].name, "inner")).toBe(true);

    m.clear();
    expect(m.getEntries().len).toBe(0);
});

test("marky: errors on empty name and unknown mark + monotonic clock", () => {
    const alloc = std.testing.allocator;
    let m = Marky.init(alloc);
    defer m.deinit();

    let empty_err = false;
    m.mark("") catch |e| {
        empty_err = e == MarkyError.EmptyName;
    };
    expect(empty_err).toBe(true);

    let unknown_err = false;
    * = m.stop("missing") catch |e| {
        unknown_err = e == MarkyError.UnknownMark;
    };
    expect(unknown_err).toBe(true);

    try m.mark("real");
    const entry = try m.stop("real");
    expect(entry.duration >= 0.0).toBe(true);
});
